// Shared by the native (.asi) fixes: the log, finding game code by its bytes, hooks, and the lines
// every log starts with. Include it after MinHook.h. Set g_base and call StartLog first.
#pragma once
#include <windows.h>
#include <psapi.h>
#include "NativeLog.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static BYTE* g_base;
static DWORD g_imageSize;
static const char* FileName(const char* path)
{
    const char* slash = strrchr(path, '\\');
    return slash != nullptr ? slash + 1 : path;
}

// A place in the game, found by the bytes it starts with. "?" stands for a byte that changes from
// build to build. It only counts when the bytes turn up exactly once. inData is for text and other
// data; everything else is looked for in the game's code.
struct Target
{
    const char* name;
    const char* bytes;
    bool inData;
    BYTE* at;
    int matches;
    // Optional UTF-16 string referenced by an x64 RIP-relative or x86 absolute operand.
    const wchar_t* referencedText;
    int displacement;
    const char* error;
    unsigned rejectedReferences;
};

struct NativePattern
{
    BYTE bytes[128];
    bool any[128];
    int length = 0;
    int anchor = -1;
};

static int HexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static const char* ParsePattern(const Target& target, NativePattern& pattern)
{
    const char* p = target.bytes;
    if (!p) return "missing pattern";
    while (*p)
    {
        p += strspn(p, " \t\r\n");
        if (!*p) break;
        if (pattern.length == _countof(pattern.bytes)) return "pattern exceeds 128 bytes";
        int i = pattern.length++;
        pattern.any[i] = *p == '?';
        if (pattern.any[i])
        {
            ++p;
            if (*p == '?') ++p;
        }
        else
        {
            int high = HexDigit(*p++);
            int low = HexDigit(*p);
            if (high < 0 || low < 0) return "expected two hex digits or a wildcard";
            ++p;
            pattern.bytes[i] = (BYTE)(high * 16 + low);
            if (pattern.anchor < 0) pattern.anchor = i;
        }
        if (*p && !strchr(" \t\r\n", *p)) return "missing token separator";
    }
    if (!pattern.length) return "empty pattern";
    if (pattern.anchor < 0) return "pattern has no fixed byte";
    if (target.referencedText && (target.displacement < 0 || target.displacement > pattern.length - 4))
        return "text operand outside pattern";
    return nullptr;
}

// A reference can land in a gap or discarded page even inside SizeOfImage.
static bool ReadableImageRange(LONGLONG rva, size_t size)
{
    if (!g_base || rva < 0 || rva >= g_imageSize || !size || size > g_imageSize - (DWORD)rva) return false;
    BYTE* p = g_base + rva;
    while (size)
    {
        MEMORY_BASIC_INFORMATION page;
        if (!VirtualQuery(p, &page, sizeof(page)) || page.State != MEM_COMMIT ||
            (page.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || page.Protect == PAGE_EXECUTE) return false;
        size_t available = page.RegionSize - (p - (BYTE*)page.BaseAddress);
        if (size <= available) return true;
        p += available;
        size -= available;
    }
    return true;
}

// The four-byte operand ends the instruction. x86 stores an absolute address, x64 a signed displacement.
static BYTE* NativeReference(BYTE* start, int offset, size_t size)
{
    ULONG_PTR startRva = (ULONG_PTR)start - (ULONG_PTR)g_base;
    if (offset < 0 || startRva >= g_imageSize) return nullptr;
    LONGLONG operand = (LONGLONG)startRva + offset;
    if (!ReadableImageRange(operand, 4)) return nullptr;
#ifdef _WIN64
    LONG delta;
    memcpy(&delta, g_base + operand, 4);
    LONGLONG rva = operand + 4 + delta;
#else
    DWORD absolute;
    memcpy(&absolute, g_base + operand, 4);
    LONGLONG rva = (LONGLONG)absolute - (ULONG_PTR)g_base;
#endif
    return ReadableImageRange(rva, size) ? g_base + rva : nullptr;
}

static void ScanPattern(Target& target, const NativePattern& pattern, BYTE* from, BYTE* to)
{
    if (!from || to < from || to - from < pattern.length) return;
    BYTE* next = from + pattern.anchor;
    BYTE* end = to - (pattern.length - 1 - pattern.anchor);
    while (next < end)
    {
        BYTE* hit = (BYTE*)memchr(next, pattern.bytes[pattern.anchor], end - next);
        if (!hit) break;
        next = hit + 1;
        BYTE* at = hit - pattern.anchor;
        int i = pattern.anchor + 1;
        while (i < pattern.length && (pattern.any[i] || at[i] == pattern.bytes[i])) ++i;
        if (i != pattern.length) continue;
        if (target.referencedText)
        {
            size_t size = (wcslen(target.referencedText) + 1) * sizeof(wchar_t);
            BYTE* text = NativeReference(at, target.displacement, size);
            if (!text || memcmp(text, target.referencedText, size))
            {
                ++target.rejectedReferences;
                continue;
            }
        }
        ++target.matches;
        target.at = at;
    }
}

// Range callers may walk backwards from the last hit. Only Found authorises use as a target.
static inline void CountMatches(Target& target, BYTE* from, BYTE* to)
{
    NativePattern pattern;
    target.error = ParsePattern(target, pattern);
    if (target.error || !target.matches)
    {
        target.at = nullptr;
        target.matches = 0;
        target.rejectedReferences = 0;
    }
    if (!target.error) ScanPattern(target, pattern, from, to);
}

static bool Found(const Target& target)
{
    return !target.error && target.matches == 1 && target.at;
}

static void FindTargets(Target* const* targets, size_t count)
{
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    g_imageSize = headers->OptionalHeader.SizeOfImage;
    for (size_t t = 0; t < count; ++t)
    {
        Target& target = *targets[t];
        target.at = nullptr;
        target.matches = 0;
        target.rejectedReferences = 0;
        NativePattern pattern;
        target.error = ParsePattern(target, pattern);
        if (target.error) continue;

        IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
        for (int i = 0; i < headers->FileHeader.NumberOfSections; ++i, ++section)
        {
            DWORD flags = section->Characteristics;
            bool code = (flags & IMAGE_SCN_MEM_EXECUTE) != 0;
            bool data = !code && (flags & IMAGE_SCN_CNT_INITIALIZED_DATA) && !(flags & IMAGE_SCN_MEM_DISCARDABLE);
            if (!(target.inData ? data : code)) continue;
            DWORD size = section->Misc.VirtualSize;
            if (!size) continue;
            if (!ReadableImageRange(section->VirtualAddress, size))
            {
                target.error = "cannot verify uniqueness in unreadable section";
                break;
            }
            BYTE* from = g_base + section->VirtualAddress;
            ScanPattern(target, pattern, from, from + size);
        }
        if (!Found(target)) target.at = nullptr;
    }
}

static void LogTargets(Target* const* targets, size_t count)
{
    for (size_t t = 0; t < count; t++)
    {
        const Target& target = *targets[t];
        if (target.error) Log("Rejected \"%s\": %s", target.name, target.error);
        else if (Found(target)) Log("Found \"%s\" at +0x%llX (1 match)", target.name, (unsigned long long)(target.at - g_base));
        else Log("Not found: \"%s\" (%d matches, exactly 1 needed)", target.name, target.matches);
        if (target.rejectedReferences)
            Log("\"%s\": %u invalid or different text references", target.name, target.rejectedReferences);
    }
}

#include "NativeFeature.h"

// Pass the complete size of the data that will be read.
static BYTE* AddressIn(const Target& target, int offset, size_t size = 1)
{
    if (!Found(target)) return nullptr;
    NativePattern pattern;
    BYTE* address = nullptr;
    if (!ParsePattern(target, pattern) && offset >= 0 && offset <= pattern.length - 4)
        address = NativeReference(target.at, offset, size);
    if (!address)
    {
        Log("\"%s\": invalid operand at %d or unreadable destination (%zu bytes)", target.name, offset, size);
        return nullptr;
    }
    Log("\"%s\" points to +0x%llX", target.name, (unsigned long long)(address - g_base));
    return address;
}

// The offset names the four-byte operand, just as in AddressIn. A direct E8 call
// uses a signed relative displacement on both x86 and x64.
static inline bool CallsTarget(const Target& caller, int offset, const Target& callee)
{
    NativePattern source, destination;
    if (!Found(caller) || !Found(callee) || caller.inData || callee.inData ||
        ParsePattern(caller, source) || ParsePattern(callee, destination) ||
        offset < 1 || offset > source.length - 4)
    {
        Log("Cannot verify call from \"%s\" at %d to \"%s\": missing code or invalid offset",
            caller.name, offset, callee.name);
        return false;
    }
    ULONG_PTR start = (ULONG_PTR)caller.at - (ULONG_PTR)g_base;
    if (start >= g_imageSize || !ReadableImageRange(start, source.length) || caller.at[offset - 1] != 0xE8)
    {
        Log("\"%s\" at %d: unreadable or missing direct call to \"%s\"", caller.name, offset, callee.name);
        return false;
    }
    LONG delta;
    memcpy(&delta, caller.at + offset, sizeof(delta));
    LONGLONG rva = (LONGLONG)start + offset + 4 + delta;
    bool match = ReadableImageRange(rva, destination.length) && g_base + rva == callee.at;
    Log("\"%s\" at %d: %s \"%s\"", caller.name, offset, match ? "calls" : "does not call", callee.name);
    return match;
}

// What a log needs to say about the game and the PC it ran on. No names or folders. Call it from a
// thread of the fix's own, not while the fix is being loaded.
static void LogGameAndSystem()
{
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    WIN32_FILE_ATTRIBUTE_DATA file = {};
    GetFileAttributesExA(exe, GetFileExInfoStandard, &file);
    char version[32] = "none";
    BYTE info[4096];
    VS_FIXEDFILEINFO* fixed = nullptr;
    UINT size = 0;
    if (GetFileVersionInfoA(exe, 0, sizeof(info), info) && VerQueryValueA(info, "\\", (void**)&fixed, &size))
    {
        sprintf_s(version, "%u.%u.%u.%u", HIWORD(fixed->dwFileVersionMS), LOWORD(fixed->dwFileVersionMS),
            HIWORD(fixed->dwFileVersionLS), LOWORD(fixed->dwFileVersionLS));
    }

    Log("Game: %s, file version %s, %lu bytes, built %08lX", FileName(exe), version, file.nFileSizeLow, headers->FileHeader.TimeDateStamp);

    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    typedef const char* (*WineVersionFn)();
    typedef LONG (WINAPI* WindowsVersionFn)(OSVERSIONINFOW* version);
    WineVersionFn wine = (WineVersionFn)GetProcAddress(ntdll, "wine_get_version");
    WindowsVersionFn windows = (WindowsVersionFn)GetProcAddress(ntdll, "RtlGetVersion");
    OSVERSIONINFOW os = { sizeof(os) };
    if (wine != nullptr)
    {
        Log("System: Wine %s", wine());
    }
    else if (windows != nullptr && windows(&os) == 0)
    {
        Log("System: Windows %lu.%lu build %lu", os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber);
    }

    DISPLAY_DEVICEA card = { sizeof(card) };
    for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &card, 0); i++)
    {
        if (card.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
        {
            Log("Graphics card: %s", card.DeviceString);
        }
    }

    DEVMODEA mode = {};
    mode.dmSize = sizeof(mode);
    EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode);
    Log("Main monitor: %lux%lu at %lu Hz, %d monitors", mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency,
        GetSystemMetrics(SM_CMONITORS));
}

// Once the game's window is up: where the game came from, how it draws, the loader and other mods.
static void LogWhatIsLoaded()
{
    char folder[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    size_t folderLength = strlen(folder);

    bool steam = GetModuleHandleA("steam_api64.dll") != nullptr || GetModuleHandleA("steam_api.dll") != nullptr;
    Log("Steam: %s. Draws with:%s%s%s%s%s", steam ? "yes" : "no", GetModuleHandleA("d3d9.dll") != nullptr ? " Direct3D 9" : "",
        GetModuleHandleA("d3d11.dll") != nullptr ? " Direct3D 11" : "", GetModuleHandleA("d3d12.dll") != nullptr ? " Direct3D 12" : "",
        GetModuleHandleA("vulkan-1.dll") != nullptr ? " Vulkan" : "", GetModuleHandleA("opengl32.dll") != nullptr ? " OpenGL" : "");

    static const char* const loaders[] = { "winmm.dll", "dinput8.dll", "version.dll", "dsound.dll", "winhttp.dll", "wininet.dll",
        "d3d8.dll", "d3d9.dll", "d3d11.dll", "d3d12.dll", "ddraw.dll", "dxgi.dll", "opengl32.dll", "xinput1_3.dll", "xinput1_4.dll" };
    HMODULE modules[1024];
    DWORD bytes = 0;
    if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &bytes)) return;

    for (DWORD i = 0; i < min(bytes / sizeof(HMODULE), _countof(modules)); i++)
    {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(modules[i], path, MAX_PATH);
        const char* name = FileName(path);
        size_t length = strlen(name);
        bool beside = _strnicmp(path, folder, folderLength) == 0 && path + folderLength + 1 == name;
        if (length > 4 && _stricmp(name + length - 4, ".asi") == 0)
        {
            Log("Mod loaded: %s", name);
        }

        for (const char* loader : loaders)
        {
            if (beside && _stricmp(name, loader) == 0)
            {
                Log("Loader: %s", name);
            }
        }
    }
}

// Steam's wrapper unpacks the game's code as the game starts. findGameCode looks for the fix's
// targets, sets the fix up and says whether it could. Until it can, it is tried again each quarter
// second as the game asks for the time, for a minute. targets are listed in the log if it never can.
typedef bool (*FindGameCodeFn)();
typedef void (WINAPI* GetTimeFn)(LPFILETIME time);
static FindGameCodeFn g_findGameCode;
static Target* const* g_waitTargets;
static size_t g_waitTargetCount;
static GetTimeFn g_getTime;
static volatile bool g_gameCodeFound;

static void WINAPI GetTimeHook(LPFILETIME time)
{
    static ULONGLONG lastTry;
    static int tries;
    static volatile LONG looking;
    ULONGLONG now = GetTickCount64();
    if (!g_gameCodeFound && tries < 240 && now - lastTry >= 250 && InterlockedExchange(&looking, 1) == 0)
    {
        lastTry = now;
        tries++;
        if (g_findGameCode())
        {
            g_gameCodeFound = true;
            Log("The game's code was readable on try %d", tries);
        }
        else if (tries == 240)
        {
            Log("The fix is off: the game's code was still not readable, or not as expected, after %d tries. Nothing in the game was changed", tries);
            LogTargets(g_waitTargets, g_waitTargetCount);
        }

        looking = 0;
    }

    g_getTime(time);
}

static void WaitForGameCode(FindGameCodeFn findGameCode, Target* const* targets, size_t count)
{
    // Already readable when the exe has no wrapper.
    if (findGameCode())
    {
        g_gameCodeFound = true;
        Log("The game's code was readable straight away");
        return;
    }

    g_findGameCode = findGameCode;
    g_waitTargets = targets;
    g_waitTargetCount = count;
    void* getTime = (void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetSystemTimeAsFileTime");
    if (getTime == nullptr || MH_CreateHook(getTime, (void*)&GetTimeHook, (void**)&g_getTime) != MH_OK || MH_EnableHook(getTime) != MH_OK)
    {
        Log("The fix is off: could not wait for the game's code. Nothing in the game was changed");
        return;
    }

    Log("Waiting for the game's code to be unpacked");
}
