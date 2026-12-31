// Loads the fix and passes controller calls on to Windows.
// Steam has already loaded winmm.dll and version.dll by the time the game wants them, so the usual loader names
// never get used here. The general ASI loader can't take this name: SDL asks for XInput functions by number, and
// that loader has other functions at those numbers.
#include <windows.h>
#include <stdio.h>

static HMODULE g_self;

static FARPROC Real(WORD number)
{
    static const HMODULE windows = []
    {
        wchar_t path[MAX_PATH];
        const UINT length = GetSystemDirectoryW(path, MAX_PATH);
        if (!length || length > MAX_PATH - 16) return HMODULE();
        wcscat_s(path, L"\\xinput1_4.dll");
        return LoadLibraryW(path);
    }();
    return windows ? GetProcAddress(windows, MAKEINTRESOURCEA(number)) : nullptr;
}

// Every XInput function takes eight or fewer whole-number or pointer arguments.
template <WORD Number>
static UINT_PTR WINAPI Pass(UINT_PTR a, UINT_PTR b, UINT_PTR c, UINT_PTR d, UINT_PTR e, UINT_PTR f, UINT_PTR g, UINT_PTR h)
{
    using Call = UINT_PTR(WINAPI*)(UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
    static const Call call = reinterpret_cast<Call>(Real(Number));
    return call ? call(a, b, c, d, e, f, g, h) : ERROR_DEVICE_NOT_CONNECTED;
}

#define PASS(number) extern "C" UINT_PTR WINAPI X##number(UINT_PTR a, UINT_PTR b, UINT_PTR c, UINT_PTR d, \
    UINT_PTR e, UINT_PTR f, UINT_PTR g, UINT_PTR h) { return Pass<number>(a, b, c, d, e, f, g, h); }
PASS(2) PASS(3) PASS(4) PASS(5) PASS(7) PASS(8) PASS(10)
PASS(100) PASS(101) PASS(102) PASS(103) PASS(104) PASS(108) PASS(109)

static DWORD WINAPI LoadFixes(void*)
{
    wchar_t folder[MAX_PATH];
    const DWORD length = GetModuleFileNameW(g_self, folder, MAX_PATH);
    if (!length || length == MAX_PATH) return 0;
    *(wcsrchr(folder, L'\\') + 1) = 0;
    wchar_t path[MAX_PATH];
    if (swprintf_s(path, L"%s*.asi", folder) < 0) return 0;
    WIN32_FIND_DATAW file;
    const HANDLE find = FindFirstFileW(path, &file);
    if (find == INVALID_HANDLE_VALUE) return 0;
    do
    {
        if (swprintf_s(path, L"%s%s", folder, file.cFileName) > 0) LoadLibraryW(path);
    } while (FindNextFileW(find, &file));
    FindClose(find);
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = module;
        DisableThreadLibraryCalls(module);
        // Stay loaded: the game frees XInput when controllers are switched off.
        HMODULE keep;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&DllMain), &keep);
        if (const HANDLE thread = CreateThread(nullptr, 0, LoadFixes, nullptr, 0, nullptr)) CloseHandle(thread);
    }
    return TRUE;
}
