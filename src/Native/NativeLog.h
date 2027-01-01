#pragma once
#include <windows.h>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <share.h>
#include <bcrypt.h>
#include <psapi.h>
#include <deque>
#include <mutex>
#include <string>
#include "NativeModuleInfo.h"
#pragma comment(lib, "bcrypt.lib")

// Standalone tests use a scratch path without loading an ASI. Game fixes call StartLog.
static char g_logPath[MAX_PATH];
static FILE* g_sessionLog;

// A busy file or failed move returns null and leaves both logs alone.
static FILE* OpenSessionLog(const wchar_t* path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes != INVALID_FILE_ATTRIBUTES)
    {
        if (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) return nullptr;
        wchar_t previous[MAX_PATH];
        if (wcslen(path) + 4 >= MAX_PATH) return nullptr;
        wcscpy_s(previous, path);
        wcscat_s(previous, L".bak");
        DWORD backup = GetFileAttributesW(previous);
        if (backup == INVALID_FILE_ATTRIBUTES)
        {
            if (GetLastError() != ERROR_FILE_NOT_FOUND) return nullptr;
        }
        else if (backup & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) return nullptr;
        if (!MoveFileExW(path, previous, MOVEFILE_REPLACE_EXISTING)) return nullptr;
    }

    // Exclusive creation also covers a competing launch between move and open.
    // Keep the stream open (readers allowed, no writers or renames) until unload.
    return _wfsopen(path, L"wxN", _SH_DENYWR);
}

// Section changes and their lines share the stream lock. Scratch log users that
// don't call StartLog keep the original line-only format.
static bool g_sectionedLog;
static volatile LONG g_startupComplete;

static void BeginLogSection(FILE* file, const char* section)
{
    static const char* previous;
    if (!g_sectionedLog || (previous && !strcmp(previous, section))) return;
    fprintf(file, "%s=== %s ===\n", previous ? "\n" : "", section);
    previous = section; // Section names are string literals.
}

static double LogSeconds()
{
    static const ULONGLONG started = GetTickCount64();
    return (GetTickCount64() - started) / 1000.0;
}

static void WriteLogLine(const char* section, const char* format, va_list args)
{
    FILE* file = g_sessionLog;
    if (!file && (!g_logPath[0] || fopen_s(&file, g_logPath, "a") != 0)) return;
    _lock_file(file);
    BeginLogSection(file, section);
    fprintf(file, "[%6.1f] ", LogSeconds());
    vfprintf(file, format, args);
    fputc('\n', file);
    fflush(file);
    _unlock_file(file);
    if (!g_sessionLog) fclose(file);
}

static void Log(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    WriteLogLine(g_startupComplete ? "Fix activity" : "Startup", format, args);
    va_end(args);
}

static void LogInSection(const char* section, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    WriteLogLine(section, format, args);
    va_end(args);
}

static void LogGroup(const char* section, const std::vector<std::string>& lines)
{
    if (lines.empty() || !g_sessionLog) return;
    _lock_file(g_sessionLog);
    BeginLogSection(g_sessionLog, section);
    const double seconds = LogSeconds();
    for (const auto& line : lines)
        fprintf(g_sessionLog, "[%6.1f] %s\n", seconds, line.c_str());
    fflush(g_sessionLog);
    _unlock_file(g_sessionLog);
}

// Used when the normal log is unavailable. Only the latest one is kept.
static FILE* OpenSecondLog(const wchar_t* path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes != INVALID_FILE_ATTRIBUTES
        && (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return nullptr;
    return _wfsopen(path, L"wN", _SH_DENYWR);
}

// Hold a reference until the worker releases it with FreeLibraryAndExitThread.
static bool StartLogWorker(LPTHREAD_START_ROUTINE work)
{
    HMODULE owner;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(work), &owner))
        return false;
    HANDLE thread = CreateThread(nullptr, 0, work, owner, 0, nullptr);
    if (!thread)
    {
        FreeLibrary(owner);
        return false;
    }
    CloseHandle(thread);
    return true;
}

namespace NativeFileHashes
{
    static bool Compute(const wchar_t* path, char (&hex)[65])
    {
        HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;

        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        BYTE buffer[65536], digest[32];
        bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
                  BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
        while (ok)
        {
            DWORD count;
            ok = ReadFile(file, buffer, sizeof(buffer), &count, nullptr) != FALSE;
            if (!ok || !count) break;
            ok = BCryptHashData(hash, buffer, count, 0) >= 0;
        }
        if (ok) ok = BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0;
        if (hash) BCryptDestroyHash(hash);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        CloseHandle(file);
        if (!ok) return false;

        const char digits[] = "0123456789abcdef";
        for (size_t i = 0; i < sizeof(digest); ++i)
        {
            hex[2*i] = digits[digest[i] >> 4];
            hex[2*i+1] = digits[digest[i] & 15];
        }
        hex[64] = 0;
        return true;
    }

    // Paths stay in the deque for deduplication. Appending keeps the worker's path valid.
    static std::deque<std::wstring> paths;
    static std::mutex mutex;
    static size_t next;
    static bool running;

    static bool collecting;
    static void Report(std::vector<std::string>& lines, const wchar_t* path, const char* result)
    {
        const wchar_t* leaf = wcsrchr(path, L'\\');
        char name[MAX_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, leaf ? leaf + 1 : path, -1, name, sizeof(name), nullptr, nullptr))
        {
            NativeModuleInfo::Details info(path);
            lines.push_back(std::string("File: ") + name + " | location=" + NativeModuleInfo::Location(path) +
                            " | product=" + info.product + " | version=" + info.version);
            lines.push_back(std::string("SHA-256 ") + name + ": " + result);
        }
    }

    static void Drain(bool available)
    {
        std::vector<std::string> lines;
        for (;;)
        {
            const wchar_t* path;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (next == paths.size() || collecting)
                {
                    LogGroup("File details and SHA-256", lines);
                    running = false;
                    return;
                }
                path = paths[next++].c_str();
            }
            char hex[65];
            Report(lines, path, available && Compute(path, hex) ? hex : "unavailable");
        }
    }

    static DWORD WINAPI Run(void* owner)
    {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        Drain(true);
        FreeLibraryAndExitThread(static_cast<HMODULE>(owner), 0);
    }

    // Queue paths throughout a scan, then start one batch after the summary.
    static void Queue(const wchar_t* path)
    {
        if (!g_sessionLog) return;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (path)
            {
                for (const auto& seen : paths)
                    if (!_wcsicmp(seen.c_str(), path)) return;
                paths.emplace_back(path);
            }
            else collecting = false;
            if (collecting || running || next == paths.size()) return;
            running = true;
        }
        if (!StartLogWorker(Run)) Drain(false);
    }

    static void Module(HMODULE module)
    {
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
        if (length && length < MAX_PATH) Queue(path);
    }
}

namespace NativeGraphicsMods
{
    // Identify renamed proxies by paired exports without calling into them.
    static const char* Identify(HMODULE module, const wchar_t* name)
    {
        if (GetProcAddress(module, "ReShadeRegisterAddon") && GetProcAddress(module, "ReShadeUnregisterAddon"))
            return "ReShade loaded";
        if (GetProcAddress(module, "SK_GetDLLRole") && GetProcAddress(module, "SK_GetCommandProcessor"))
            return "Special K loaded";
        if (!_wcsicmp(name, L"SpecialK32.dll") || !_wcsicmp(name, L"SpecialK64.dll") || !_wcsicmp(name, L"SpecialK.dll"))
            return "Possible Special K (filename)";
        const wchar_t* ext = wcsrchr(name, L'.');
        if (!ext) return nullptr;
        bool addon = !_wcsicmp(ext, L".addon") || !_wcsicmp(ext, L".addon32") || !_wcsicmp(ext, L".addon64");
        if (!addon && _wcsicmp(ext, L".dll") && _wcsicmp(ext, L".asi")) return nullptr;
        if (!_wcsnicmp(name, L"renodx", 6) && wcschr(L".-_ ", name[6]))
            return "RenoDX loaded (filename)";
        if (addon) return "ReShade add-on loaded (extension)";
        if (!_wcsicmp(name, L"ReShade.dll") || !_wcsicmp(name, L"ReShade32.dll") || !_wcsicmp(name, L"ReShade64.dll"))
            return "Possible ReShade (filename)";
        return nullptr;
    }

    static HMODULE fix;
    static void Snapshot(std::deque<std::wstring>& reported, std::vector<std::string>& lines)
    {
        HMODULE modules[1024];
        DWORD bytes;
        if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &bytes)) return;
        for (size_t i = 0; i < _countof(modules) && i < bytes / sizeof(HMODULE); ++i)
        {
            // A library can unload between enumeration and the export checks.
            HMODULE module;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                    reinterpret_cast<LPCWSTR>(modules[i]), &module)) continue;
            wchar_t path[MAX_PATH];
            DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
            const wchar_t* slash = length && length < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
            bool skip = !slash || module == fix || module == GetModuleHandleW(nullptr);
            for (const auto& previous : reported)
                if (!skip && !_wcsicmp(previous.c_str(), path)) { skip = true; break; }
            const char* label = skip ? nullptr : Identify(module, slash + 1);
            FreeLibrary(module);
            if (skip) continue;
            reported.emplace_back(path);
            char name[MAX_PATH * 4];
            if (!WideCharToMultiByte(CP_UTF8, 0, slash + 1, -1, name, sizeof(name), nullptr, nullptr)) continue;
            if (label) lines.push_back(std::string(label) + ": " + name);
            else
            {
                const char* match = NativeModuleInfo::Match(name, "");
                if (strcmp(NativeModuleInfo::Location(path), "system") || match)
                {
                    NativeModuleInfo::Details info(path);
                    match = NativeModuleInfo::Match(name, info.product);
                }
                const wchar_t* ext = wcsrchr(slash + 1, L'.');
                if (!match && (!ext || _wcsicmp(ext, L".asi"))) continue;
                if (match && strcmp(match, "Graphics library") && strcmp(match, "Steam API"))
                    lines.push_back(std::string("Module match (") + match + "): " + name);
            }
            NativeFileHashes::Queue(path);
        }
    }

    static volatile LONG snapshots;
    static DWORD WINAPI Run(void* owner)
    {
        {
            std::deque<std::wstring> reported;
            const ULONGLONG started = GetTickCount64();
            for (DWORD delay : { 0u, 2000u, 10000u })
            {
                const ULONGLONG elapsed = GetTickCount64() - started;
                if (elapsed < delay) Sleep(delay - static_cast<DWORD>(elapsed));
                {
                    std::lock_guard<std::mutex> lock(NativeFileHashes::mutex);
                    NativeFileHashes::collecting = true;
                }
                std::vector<std::string> lines;
                Snapshot(reported, lines);
                // Let the startup thread finish its header, without depending on
                // a window callback in fixes that report graphics later.
                while (!delay && !g_startupComplete && GetTickCount64() - started < 200) Sleep(5);
                LogGroup(delay ? "New modules" : "Detected tools and mods", lines);
                NativeFileHashes::Queue(nullptr);
                InterlockedIncrement(&snapshots);
            }
        }
        FreeLibraryAndExitThread(static_cast<HMODULE>(owner), 0);
    }
}

// Even one loaded graphics library cannot identify the active renderer.
static void LogGraphicsLibraries()
{
    static LONG logged;
    if (InterlockedExchange(&logged, 1)) return;

    HMODULE steam = GetModuleHandleA("steam_api64.dll");
    if (!steam) steam = GetModuleHandleA("steam_api.dll");
    if (steam) NativeFileHashes::Module(steam);
    static const char* const graphics[] = { "d3d8.dll", "d3d9.dll", "d3d10.dll", "d3d11.dll", "d3d12.dll",
        "ddraw.dll", "vulkan-1.dll", "opengl32.dll" };
    char loaded[256] = {};
    for (const char* library : graphics)
    {
        HMODULE module = GetModuleHandleA(library);
        if (!module) continue;
        NativeFileHashes::Module(module);
        if (*loaded) strcat_s(loaded, ", ");
        strcat_s(loaded, library);
    }
    InterlockedExchange(&g_startupComplete, 1);
    LogInSection("Graphics and loaded mods", "Steam: %s. Graphics libraries loaded: %s", steam ? "yes" : "no", *loaded ? loaded : "none");
}

// Only query already loaded modules. An identically named system DLL is common.
// Some fixes check again after the window opens, when more DLLs may have loaded.
static void LogLocalLoaders()
{
    static const wchar_t* const loaders[] = { L"winmm.dll", L"dinput8.dll", L"version.dll", L"dsound.dll", L"winhttp.dll", L"wininet.dll",
        L"d3d8.dll", L"d3d9.dll", L"d3d10.dll", L"d3d11.dll", L"d3d12.dll", L"ddraw.dll", L"dxgi.dll", L"opengl32.dll", L"xinput1_3.dll", L"xinput1_4.dll",
        L"dinput.dll", L"xinput1_1.dll", L"xinput1_2.dll", L"xinput9_1_0.dll", L"xinputuap.dll" };
    static_assert(_countof(loaders) <= sizeof(LONG) * CHAR_BIT, "One reporting bit per loader");
    static volatile LONG reported;
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return;
    wchar_t* leaf = wcsrchr(path, L'\\');
    if (!leaf) return;
    ++leaf;
    for (unsigned i = 0; i < _countof(loaders); ++i)
    {
        if (leaf - path + wcslen(loaders[i]) >= MAX_PATH) continue;
        wcscpy_s(leaf, MAX_PATH - (leaf - path), loaders[i]);
        HMODULE module = GetModuleHandleW(path);
        if (!module) continue;
        wchar_t actual[MAX_PATH];
        DWORD size = GetModuleFileNameW(module, actual, MAX_PATH);
        if (!size || size >= MAX_PATH || _wcsicmp(path, actual) != 0) continue;
        LONG flag = 1L << i;
        if (!(InterlockedOr(&reported, flag) & flag))
        {
            Log("Loader: %ls", actual + (leaf - path));
            NativeFileHashes::Queue(actual);
        }
    }
}

#ifdef NATIVE_CONFIG_MANAGER
namespace NativeConfig
{
    void Start(HMODULE module, void (*logger)(const char*, ...));
    bool IsMenuThread();
}
#endif

// Call once on the startup thread. Reject an invalid module, but let the fix
// continue if the log is unavailable.
static bool StartLog(HMODULE module, bool startSettings = true)
{
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
    if (!module || length <= 4 || length >= MAX_PATH || _wcsicmp(path + length - 4, L".asi")) return false;
    if (path[length - 5] == L'\\' || path[length - 5] == L'/') return false;
    wcscpy_s(path + length - 4, 5, L".log");

    g_logPath[0] = 0;
    g_sessionLog = OpenSessionLog(path);
    if (!g_sessionLog && length + 2 < MAX_PATH)
    {
        wcscpy_s(path + length - 4, 7, L"-2.log");
        g_sessionLog = OpenSecondLog(path);
    }
    if (g_sessionLog)
    {
        g_sectionedLog = true;
        NativeFileHashes::collecting = true;
        LogLocalLoaders();
        NativeFileHashes::Module(module);
        NativeFileHashes::Module(nullptr); // Game executable
        NativeGraphicsMods::fix = module;
        if (!StartLogWorker(NativeGraphicsMods::Run)) NativeFileHashes::Queue(nullptr);
    }
#ifdef NATIVE_CONFIG_MANAGER
    if (startSettings) NativeConfig::Start(module, Log);
#else
    (void)startSettings;
#endif
    return true;
}
