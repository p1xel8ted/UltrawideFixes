#pragma once
#include <windows.h>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <share.h>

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

static void Log(const char* format, ...)
{
    FILE* file = g_sessionLog;
    if (!file && (!g_logPath[0] || fopen_s(&file, g_logPath, "a") != 0)) return;

    static const ULONGLONG started = GetTickCount64();
    _lock_file(file);
    fprintf(file, "[%6.1f] ", (GetTickCount64() - started) / 1000.0);
    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fflush(file);
    _unlock_file(file);
    if (!g_sessionLog) fclose(file);
}

// Used when the normal log is unavailable. Only the latest one is kept.
static FILE* OpenSecondLog(const wchar_t* path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes != INVALID_FILE_ATTRIBUTES
        && (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return nullptr;
    return _wfsopen(path, L"wN", _SH_DENYWR);
}

// Even one loaded graphics library cannot identify the active renderer.
static void LogGraphicsLibraries()
{
    static LONG logged;
    if (InterlockedExchange(&logged, 1)) return;

    bool steam = GetModuleHandleA("steam_api64.dll") || GetModuleHandleA("steam_api.dll");
    static const char* const graphics[] = { "d3d8.dll", "d3d9.dll", "d3d10.dll", "d3d11.dll", "d3d12.dll",
        "ddraw.dll", "vulkan-1.dll", "opengl32.dll" };
    char loaded[256] = {};
    for (const char* library : graphics)
    {
        if (!GetModuleHandleA(library)) continue;
        if (*loaded) strcat_s(loaded, ", ");
        strcat_s(loaded, library);
    }
    Log("Steam: %s. Graphics libraries loaded: %s", steam ? "yes" : "no", *loaded ? loaded : "none");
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
        if (!(InterlockedOr(&reported, flag) & flag)) Log("Loader: %ls", actual + (leaf - path));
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
    if (g_sessionLog) LogLocalLoaders();
#ifdef NATIVE_CONFIG_MANAGER
    if (startSettings) NativeConfig::Start(module, Log);
#else
    (void)startSettings;
#endif
    return true;
}
