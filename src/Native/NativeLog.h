#pragma once
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <share.h>

// Standalone tests use a scratch path without loading an ASI. Game fixes call StartLog.
static char g_logPath[MAX_PATH];
static FILE* g_sessionLog;

// A busy file or failed move disables output for this launch.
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

// Call once on the startup thread. Reject an invalid module, but let the fix
// continue if the log is unavailable.
static bool StartLog(HMODULE module)
{
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
    if (!module || length <= 4 || length >= MAX_PATH || _wcsicmp(path + length - 4, L".asi")) return false;
    if (path[length - 5] == L'\\' || path[length - 5] == L'/') return false;
    wcscpy_s(path + length - 4, 5, L".log");

    g_logPath[0] = 0;
    g_sessionLog = OpenSessionLog(path);
    return true;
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
