// Disposable host for the generated starter. Never switch the input desktop.
#include "../NativeDisplay.h"
#include <cassert>
#include <cstdio>
#include <string>

static_assert(sizeof(void*) * 8 == EXPECT_BITS, "Wrong host architecture");

static std::string readings()
{
    FILE* file = _wfsopen(L"Scratch\\bin\\Scratch.Ultrawide.log", L"r", _SH_DENYNO);
    assert(file);
    std::string result;
    char line[1024];
    while (fgets(line, sizeof(line), file))
    {
        const char* display = strstr(line, "] Window display ");
        if (display) result += strstr(line, "display unknown") ? '?' : display[strlen("] Window display ")];
    }
    fclose(file);
    return result;
}

static void expect(const std::string& wanted)
{
    for (int i = 0; i < 80; ++i)
    {
        if (readings() == wanted) return;
        Sleep(50);
    }
    fprintf(stderr, "Expected '%s', saw '%s'\n", wanted.c_str(), readings().c_str());
    exit(1);
}

static HWND makeWindow(DWORD style = 0, HWND owner = nullptr)
{
    HWND w = CreateWindowExW(style | WS_EX_NOACTIVATE, L"Static", L"Test", WS_POPUP | WS_VISIBLE,
                            20, 20, 320, 180, owner, nullptr, nullptr, nullptr);
    assert(w);
    return w;
}

static BOOL CALLBACK otherDisplay(HMONITOR screen, HDC, LPRECT bounds, LPARAM data)
{
    auto& target = *reinterpret_cast<POINT*>(data);
    if (screen == MonitorFromPoint({20, 20}, MONITOR_DEFAULTTONULL)
        || bounds->right - bounds->left < 360 || bounds->bottom - bounds->top < 220) return TRUE;
    target = {bounds->left + 20, bounds->top + 20};
    return FALSE;
}

static void exercise(const wchar_t* desktop)
{
    wchar_t actual[128]{};
    DWORD bytes;
    assert(GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, actual, sizeof(actual), &bytes));
    assert(wcscmp(actual, desktop) == 0);
    HWND tool = makeWindow(WS_EX_TOOLWINDOW);
    HWND owned = makeWindow(0, tool);
    HWND empty = makeWindow();
    assert(SetWindowPos(empty, nullptr, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER));
    assert(!NativeDisplay::gameWindow(GetDesktopWindow(), nullptr));
    assert(!NativeDisplay::findGameWindow(nullptr));
    HMODULE module = LoadLibraryW(L".\\Scratch\\bin\\Scratch.Ultrawide.asi");
    assert(module);
    auto finish = reinterpret_cast<int (*)(const char*)>(GetProcAddress(module, "Finish"));
    assert(finish && !finish("monitor"));
    expect("?");
    HWND game = makeWindow();
    assert(NativeDisplay::findGameWindow(L"STATIC") == game && !NativeDisplay::findGameWindow(L"OtherClass"));
    assert(NativeDisplay::findGameWindow(nullptr) == game && MonitorFromWindow(game, MONITOR_DEFAULTTONULL));
    std::string seen = "?1";
    expect(seen);
    Sleep(1150);
    assert(readings() == seen);
    POINT target{20,20};
    EnumDisplayMonitors(nullptr, nullptr, otherDisplay, reinterpret_cast<LPARAM>(&target));
    if (target.x != 20 || target.y != 20)
    {
        const UINT flags = SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE;
        RECT before{}, after{};
        assert(GetClientRect(game, &before));
        assert(SetWindowPos(game, nullptr, target.x, target.y, 0, 0, flags));
        expect(seen += '2');
        assert(GetClientRect(game, &after) && EqualRect(&before, &after));
        assert(SetWindowPos(game, nullptr, 20, 20, 0, 0, flags));
        expect(seen += '1');
        fprintf(stderr, "PASS unchanged client %ldx%ld on two displays\n", before.right, before.bottom);
    }
    else fprintf(stderr, "No second suitable display for the move check\n");
    HWND second = makeWindow();
    assert(!NativeDisplay::findGameWindow(L"Static"));
    expect(seen += '?');
    DestroyWindow(game);
    expect(seen += '1');
    ShowWindow(second, SW_SHOWMINNOACTIVE);
    expect(seen += '?');
    ShowWindow(second, SW_RESTORE);
    expect(seen += '1');
    assert(FreeLibrary(module));
    for (int i = 0; i < 240 && GetModuleHandleW(L"Scratch.Ultrawide.asi"); ++i) Sleep(50);
    assert(!GetModuleHandleW(L"Scratch.Ultrawide.asi"));
    DestroyWindow(second);
    DestroyWindow(empty);
    DestroyWindow(owned);
    DestroyWindow(tool);
    Sleep(1100);
    assert(readings() == seen);
    fprintf(stderr, "PASS %zu-bit automatic monitor, repeated, ambiguous, replaced, minimized, restored and unloaded\n",
           sizeof(void*) * 8);
}

int wmain(int argc, wchar_t** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    if (argc == 2)
    {
        FILE* output;
        freopen_s(&output, "MonitorHost.txt", "w", stderr);
        exercise(argv[1]);
        return 0;
    }
    wchar_t name[64]{}, command[128]{}, exe[MAX_PATH]{};
    swprintf_s(name, L"NativeMonitor-%lu", GetCurrentProcessId());
    swprintf_s(command, L"MonitorHost.exe %s", name);
    assert(GetModuleFileNameW(nullptr, exe, MAX_PATH));
    HDESK desktop = CreateDesktopW(name, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    assert(desktop);
    STARTUPINFOW startup{sizeof(startup)};
    startup.lpDesktop = name;
    PROCESS_INFORMATION child{};
    assert(CreateProcessW(exe, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child));
    DWORD status = 1;
    if (WaitForSingleObject(child.hProcess, 30000) == WAIT_OBJECT_0)
        GetExitCodeProcess(child.hProcess, &status);
    else
        TerminateProcess(child.hProcess, 1);
    CloseHandle(child.hProcess);
    CloseHandle(child.hThread);
    CloseDesktop(desktop);
    return static_cast<int>(status);
}
