#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <intrin.h>
#include "Projection.h"
#include "MeterLayout.h"
#include "SelectionArt.h"
#include "Backdrops.h"
#include "HomeScreen.h"
#include "FighterBounds.h"
#include "AssistView.h"
#include "Interpolation.h"
#include "PostProcessing.h"
#include "Console.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")

static HWND window;
using GetProjectionData = bool (*)(void*, void*, Lion::Projection*, int);
static GetProjectionData original;
static void** stock;
static void* localTable[117];

static void FitViewport(BYTE* player)
{
    if (!LionUI::enabled) return;
    __try
    {
        Objects::Look(player);
        PostProcessing::Update(player);
        Console::Update(player);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool warned;
        if (!warned) Log("Effects and console: one update was cut short by a level change.");
        warned = true;
    }
}

// Some menus stop the 3D view while they are open. Their backgrounds still need fitting.
static void FitMenu(void* player)
{
    RECT client{};
    if (IsIconic(window) || !GetClientRect(window, &client)) return;
    NativeDisplay::Frame frame{};
    frame.client = { 0, 0, double(client.right), double(client.bottom) };
    Backdrops::Fit(static_cast<BYTE*>(player), frame);
}

static bool Project(void* player, void* viewport, Lion::Projection* data, int stereo)
{
    // Only CalcSceneViewInitOptions. Widget sizing also queries the local
    // player's projection and must still see the original 16:9 rectangle.
    const bool scene = _ReturnAddress() == g_base + 0x39BDC77;
    Interpolation::scene = scene;
    const bool success = original(player, viewport, data, stereo);
    Interpolation::scene = false;
    static thread_local ULONGLONG drawn;
    if (!scene)
    {
        if (drawn && GetTickCount64() - drawn > 100) FitMenu(player);
        return success;
    }
    drawn = GetTickCount64();
    AssistView::Reset();
    if (!success || !data) return success;
    static thread_local NativeDisplay::WindowMonitor monitor;
    monitor.report(window, Log);
    MovementSettings::Poll(window);
    MotionSettings::Poll();
    Options::Poll();
    FitViewport(static_cast<BYTE*>(player));
    if (IsIconic(window)) return success;
    RECT client{};
    if (!GetClientRect(window, &client) || client.right != data->full.right ||
        client.bottom != data->full.bottom) return success;

    const auto before = data->constrained;
    const bool changed = Lion::Expand(*data);
    const auto& after = data->constrained;
    static thread_local NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.client = { 0, 0, double(client.right), double(client.bottom) };
    frame.viewport = { double(after.left), double(after.top), after.width(), after.height() };
    FighterBounds::Update(static_cast<BYTE*>(player), changed ? client.right : 0, client.bottom);
    AssistView::Update(static_cast<BYTE*>(player), changed ? client.right : 0, client.bottom);
    Interpolation::Draw();
    Meters::Fit(static_cast<BYTE*>(player), frame);
    Selection::Fit(static_cast<BYTE*>(player), frame, SelectionArt::Fit);
    Backdrops::Fit(static_cast<BYTE*>(player), frame);
    HomeScreen::Fit(static_cast<BYTE*>(player), frame);
    static thread_local bool expanded;
    if (display.report(frame, Log) || expanded != changed)
    {
        expanded = changed;
        Log("View %.0fx%.0f -> %.0fx%.0f (%s), perspective %.6f/%.6f, ortho %.6f/%.6f",
            before.width(), before.height(), after.width(), after.height(), changed ? "expanded" : "stock",
            data->perspective[0][0], data->perspective[1][1], data->ortho[0][0], data->ortho[1][1]);
    }
    return success;
}

// Follow the current world's player. No references to the old world,
// viewport, or player survive a map change.
static BYTE* Pointer(BYTE* owner, size_t offset)
{
    if (!owner || (uintptr_t)owner % 8) return nullptr;
    return *(BYTE* volatile*)(owner + offset);
}

static bool FollowPlayer(bool restore = false)
{
    __try
    {
        BYTE* world = Pointer(g_base, 0xB1DDC68);
        BYTE* instance = Pointer(world, 0x1D8);
        BYTE* players = Pointer(instance, 0x38);
        if (!players || *(int*)(instance + 0x40) != 1 ||
            *(int*)(instance + 0x44) < 1 || *(int*)(instance + 0x44) > 64) return false;
        BYTE* player = Pointer(players, 0);
        auto expected = restore ? localTable : stock;
        if (Pointer(player, 0) != (BYTE*)expected || !Pointer(player, 0x30) ||
            Pointer(Pointer(player, 0x78), 0x80) != instance ||
            (*(DWORD*)(player + 8) & (0x10 | 0x20 | 0x8000 | 0x10000))) return false;
        if (Pointer(g_base, 0xB1DDC68) != world || Pointer(instance, 0x38) != players ||
            Pointer(players, 0) != player) return false;
        if (InterlockedCompareExchangePointer((void**)player, restore ? stock : localTable, expected) == expected)
        {
            Log(restore ? "Local player restored" : "Local player ready");
            return true;
        }
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        // The map was torn down during lookup.
    }
    return false;
}

static bool Install(void*)
{
    for (int i = 0; i < 600 && IsWindow(window); ++i)
    {
        if (FollowPlayer()) return true;
        Sleep(100);
    }
    return false;
}
static bool Remove(void*)
{
    if (!FollowPlayer(true)) return false;
    AssistView::Reset();
    return true;
}

static bool Offline()
{
    int count = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return false;
    bool offline = false;
    for (int i = 1; i < count; ++i)
    {
        if (!_wcsicmp(args[i], L"-disconnectedsupport-enable")) offline = true;
    }
    LocalFree(args);
    return offline;
}

static bool MatchingGame(char (&verifiedHash)[65])
{
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    auto name = wcsrchr(path, L'\\');
    if (!name || _wcsicmp(name + 1, L"Lion-Win64-Shipping.exe")) return false;

    FILE* file = _wfsopen(path, L"rb", _SH_DENYNO);
    if (!file) return false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    BYTE digest[32], bytes[65536];
    DWORD size = sizeof(digest);
    bool ok = CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)
        && CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash);
    while (ok)
    {
        size_t n = fread(bytes, 1, sizeof(bytes), file);
        if (!n) break;
        ok = CryptHashData(hash, bytes, DWORD(n), 0);
    }
    constexpr BYTE expected[] = {
        0x9D,0x31,0xF4,0x62,0x5E,0x33,0xB5,0xDB,0x30,0x74,0x2A,0xFD,0xB8,0xB8,0xBA,0xDE,
        0xAD,0x66,0xD4,0xC7,0x66,0x6A,0x11,0x3A,0x9C,0x87,0xFC,0x47,0x2D,0x75,0x36,0xDE
    };
    ok = ok && feof(file) && !ferror(file) && CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0)
         && size == sizeof(expected) && !memcmp(digest, expected, size);
    if (ok)
    {
        for (size_t i = 0; i < sizeof(digest); ++i)
            sprintf_s(verifiedHash + i * 2, 65 - i * 2, "%02x", unsigned(digest[i]));
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    fclose(file);
    return ok;
}

static bool ProjectionCode(BYTE* at)
{
    // The original .text section has the code flag only. Its live pages
    // acquire execute permission as the game starts.
    MEMORY_BASIC_INFORMATION page{};
    if (!VirtualQuery(at, &page, sizeof(page)) || page.AllocationBase != g_base ||
        !(page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ||
        at + 32 > static_cast<BYTE*>(page.BaseAddress) + page.RegionSize) return false;
    auto headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(headers);
    for (int i = 0; i < headers->FileHeader.NumberOfSections; ++i, ++section)
    {
        auto start = g_base + section->VirtualAddress;
        if ((section->Characteristics & IMAGE_SCN_CNT_CODE) && !memcmp(section->Name, ".text\0\0\0", 8) &&
            at >= start && at + 32 <= start + section->Misc.VirtualSize) return true;
    }
    return false;
}

static BOOL CALLBACK FindWindowForGame(HWND candidate, LPARAM)
{
    DWORD pid = 0;
    wchar_t type[64];
    GetWindowThreadProcessId(candidate, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(candidate) ||
        !GetClassNameW(candidate, type, _countof(type)) || wcscmp(type, L"UnrealWindow")) return TRUE;
    window = candidate;
    return FALSE;
}

static DWORD WINAPI Start(void* module)
{
    if (!Offline() || !StartLog((HMODULE)module, false)) return 0;
    g_base = (BYTE*)GetModuleHandleW(nullptr);
    Log("2XKO Offline 0.1.2 Release " __DATE__ " " __TIME__);
    LogGameAndSystem();
    char verifiedHash[65]{};
    if (!MatchingGame(verifiedHash))
    {
        Log("Expected 2XKO 1.3.3. No changes made.");
        return 0;
    }

    Log("Verified the original Windows 1.3.3 game and offline mode.");
#ifdef NATIVE_CONFIG_MANAGER
    NativeConfig::Start((HMODULE)module, Log);
#endif
    // The shipping .text section isn't readable as a whole. Locate the
    // two adjacent unwind records in .pdata, then check the live function
    // only after the game has made it executable in normal rendering.
    Target unwind{ "LocalPlayer projection unwind records",
        "E0 51 9C 03 CF 53 9C 03 ? ? ? ? CF 53 9C 03 FA 54 9C 03 94 3A 77 0A", true };
    char pattern[32];
    auto address = (uintptr_t)(g_base + 0x39C51E0);
    for (int i = 0; i < 8; ++i)
    {
        sprintf_s(pattern + i * 3, sizeof(pattern) - i * 3, "%02X ", unsigned(address >> (8*i)) & 255);
    }
    Target callback{ "LocalPlayer projection callback", pattern, true };
    Target* targets[] = { &unwind, &callback };
    FindTargets(targets, _countof(targets));
    LogTargets(targets, _countof(targets));
    if (!Found(unwind) || !Found(callback)) return 0;
    DWORD rva;
    memcpy(&rva, unwind.at, sizeof(rva));
    Target entry{ "ULocalPlayer::GetProjectionData",
        "40 55 56 57 41 54 41 56 41 57 48 8D AC 24 F8 F3 FF FF 48 81 EC 08 0D 00 00 44 0F 29 8C 24 E0 0C" };
    for (int i = 0; i < 600; ++i)
    {
        Sleep(100);
        if (!window) EnumWindows(FindWindowForGame, 0);
        if (!window || !ReadableImageRange(rva, 32)) continue;
        if (!ProjectionCode(g_base + rva)) continue;
        CountMatches(entry, g_base + rva, g_base + rva + 32);
        break;
    }
    LogWhatIsLoaded();
    if (!Found(entry))
    {
        Log("No matching live projection entry. No changes made.");
        return 0;
    }
    original = (GetProjectionData)entry.at;
    stock = (void**)(callback.at - 0x370);
    // Verify the other two entries used in the local player's view path.
    const bool layout = ((uintptr_t)stock % sizeof(void*) == 0)
        && ReadableImageRange((BYTE*)stock - g_base, sizeof(localTable))
        && stock[0x268/8] == g_base + 0x13C0A50 && stock[0x2D0/8] == g_base + 0x39C88A0;
    if (layout)
    {
        memcpy(localTable, stock, sizeof(localTable));
        localTable[0x370/8] = (void*)Project;
        localTable[0x2D0/8] = (void*)Interpolation::View;
        LionUI::enabled = LionUI::slots.bind(entry, [&](BYTE* at, const char* moduleName, const char* hash) {
            return !_stricmp(moduleName, "Lion-Win64-Shipping.exe") && !_stricmp(hash, verifiedHash) &&
                at == g_base + 0x39C51E0 && at == stock[0x370/8] && ProjectionCode(at) &&
                ReadableImageRange(0xAFA0800, 16);
        }, Log);
    }
    MovementSettings::Init(static_cast<HMODULE>(module));
    if (!InstallFeature("Fighter and stage framing", {
        Require(unwind), Require(entry), Require(callback), Require("LocalPlayer layout", layout),
        NativeChange{ "Projection callback", true, nullptr, Install, Remove }
    })) return 0;
    while (IsWindow(window))
    {
        Sleep(500);
        FollowPlayer();
    }
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        HANDLE thread = CreateThread(nullptr, 0, Start, module, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
