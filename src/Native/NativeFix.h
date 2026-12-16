// Shared by the native (.asi) fixes: the log, finding game code by its bytes, hooks, and the lines
// every log starts with. Include it after MinHook.h. A fix sets g_base and g_logPath first.
#pragma once
#include <windows.h>
#include <psapi.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static BYTE* g_base;
static DWORD g_imageSize;
static char g_logPath[MAX_PATH];

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%6.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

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
    // Optional UTF-16 string referenced by a RIP-relative instruction in this pattern.
    const wchar_t* referencedText;
    int displacement;
};

static void CountMatches(Target& target, BYTE* from, BYTE* to)
{
    BYTE bytes[128];
    bool any[128];
    int length = 0;
    for (const char* text = target.bytes; *text != '\0' && length < 128; length++)
    {
        any[length] = *text == '?';
        bytes[length] = any[length] ? 0 : (BYTE)strtoul(text, nullptr, 16);
        while (*text != '\0' && *text != ' ') text++;
        while (*text == ' ') text++;
    }

    for (BYTE* at = from; at + length <= to; at++)
    {
        at = (BYTE*)memchr(at, bytes[0], to - length - at + 1);
        if (at == nullptr) return;

        int same = 1;
        while (same < length && (any[same] || at[same] == bytes[same])) same++;
        if (same < length) continue;
#ifdef _WIN64
        if (target.referencedText != nullptr)
        {
            int offset = target.displacement;
            if (offset < 0 || offset + 4 > length) continue;
            LONGLONG rva = (at - g_base) + offset + 4 + (LONGLONG)*(int*)(at + offset);
            size_t bytesNeeded = (wcslen(target.referencedText) + 1) * sizeof(wchar_t);
            if (rva < 0 || rva + bytesNeeded > g_imageSize ||
                memcmp(g_base + rva, target.referencedText, bytesNeeded) != 0) continue;
        }
#endif

        target.matches++;
        target.at = at;
    }
}

// Looks through the game for every target, counting how often each one turns up.
static void FindTargets(Target* const* targets, size_t count)
{
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
    g_imageSize = headers->OptionalHeader.SizeOfImage;
    for (size_t t = 0; t < count; t++)
    {
        targets[t]->matches = 0;
    }

    for (int i = 0; i < headers->FileHeader.NumberOfSections; i++, section++)
    {
        bool code = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        bool data = !code && (section->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) != 0
            && (section->Characteristics & IMAGE_SCN_MEM_DISCARDABLE) == 0;
        BYTE* from = g_base + section->VirtualAddress;
        for (size_t t = 0; t < count; t++)
        {
            if (targets[t]->inData ? data : code)
            {
                CountMatches(*targets[t], from, from + section->Misc.VirtualSize);
            }
        }
    }
}

static bool Found(const Target& target)
{
    return target.matches == 1;
}

// One line per target: where it was found, or how many times its bytes turned up.
static void LogTargets(Target* const* targets, size_t count)
{
    for (size_t t = 0; t < count; t++)
    {
        const Target& target = *targets[t];
        if (Found(target)) Log("Found \"%s\" at +0x%llX", target.name, (unsigned long long)(target.at - g_base));
        else Log("Not found: \"%s\" (%d matches, exactly 1 needed)", target.name, target.matches);
    }
}

template <typename Fn>
static bool Hook(const Target& target, Fn hook, Fn* original)
{
    if (!Found(target)) return false;

    MH_STATUS status = MH_CreateHook(target.at, (void*)hook, (void**)original);
    if (status == MH_OK) status = MH_EnableHook(target.at);
    Log("Hook on \"%s\" at +0x%llX: %s", target.name, (unsigned long long)(target.at - g_base), status == MH_OK ? "set" : MH_StatusToString(status));
    return status == MH_OK;
}

// The address an instruction in a found target refers to. offset is where the instruction's 4
// address bytes start, counted from the target; they must be the instruction's last bytes.
static BYTE* AddressIn(const Target& target, int offset)
{
    if (!Found(target)) return nullptr;

#ifdef _WIN64
    BYTE* address = target.at + offset + 4 + *(int*)(target.at + offset);
#else
    BYTE* address = *(BYTE**)(target.at + offset);
#endif
    if (address < g_base || address >= g_base + g_imageSize)
    {
        Log("\"%s\": the address read from the code is outside the game, not used", target.name);
        return nullptr;
    }

    Log("\"%s\" points to +0x%llX", target.name, (unsigned long long)(address - g_base));
    return address;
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
        "d3d9.dll", "d3d11.dll", "dxgi.dll", "xinput1_3.dll" };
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
