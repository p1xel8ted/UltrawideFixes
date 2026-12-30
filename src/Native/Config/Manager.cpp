// The settings window owns its swap chain and input. No game renderer or window procedure is replaced.
#include "Panel.h"
#include "../NativeDisplay.h"
#include <atomic>
#include <d3d11.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>

#pragma comment(lib, "shell32.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace NativeConfig
{
    using Microsoft::WRL::ComPtr;

    static std::atomic<DWORD> menuThread{0};
    bool IsMenuThread() { return menuThread.load() == GetCurrentThreadId(); }

    struct Surface
    {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<IDXGISwapChain> chain;
        ComPtr<ID3D11RenderTargetView> target;
        bool win32 = false, dx = false;
        bool closing = false;
        int grip = 0;

        bool init(HWND window)
        {
            DXGI_SWAP_CHAIN_DESC desc{};
            desc.BufferCount = 2;
            desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.OutputWindow = window;
            desc.SampleDesc.Count = 1;
            desc.Windowed = TRUE;
            HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                D3D11_SDK_VERSION, &desc, &chain, &device, nullptr, &context);
            if (FAILED(hr) || !resize()) return false;
            ComPtr<IDXGIFactory> factory;
            if (SUCCEEDED(chain->GetParent(IID_PPV_ARGS(&factory))))
                factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
            if (!CreateContext()) return false;
            // The shared ImGui build has its default shell functions disabled.
            GetPlatformIO().Platform_OpenInShellFn = [](ImGuiContext*, const char* url) {
                return !strcmp(url, Website) &&
                    reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr, "open", Website, nullptr, nullptr, SW_SHOWNORMAL)) > 32;
            };
            win32 = ImGui_ImplWin32_Init(window);
            dx = win32 && ImGui_ImplDX11_Init(device.Get(), context.Get());
            return dx && ImGui_ImplDX11_CreateDeviceObjects();
        }

        bool resize()
        {
            if (target)
            {
                context->OMSetRenderTargets(0, nullptr, nullptr);
                target.Reset();
                if (FAILED(chain->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0))) return false;
            }
            ComPtr<ID3D11Texture2D> buffer;
            return SUCCEEDED(chain->GetBuffer(0, IID_PPV_ARGS(&buffer))) &&
                   SUCCEEDED(device->CreateRenderTargetView(buffer.Get(), nullptr, &target));
        }

        void begin()
        {
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
        }

        void render()
        {
            Render();
            context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
            const float clear[4] = {0.068f,0.087f,0.115f,1};
            context->ClearRenderTargetView(target.Get(), clear);
            ImGui_ImplDX11_RenderDrawData(GetDrawData());
        }

        ~Surface()
        {
            if (dx) ImGui_ImplDX11_Shutdown();
            if (win32) ImGui_ImplWin32_Shutdown();
            if (GetCurrentContext()) DestroyContext();
        }
    };

    static LRESULT CALLBACK WindowProc(HWND window, UINT msg, WPARAM w, LPARAM l)
    {
        auto* surface = reinterpret_cast<Surface*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (surface)
        {
            if (msg == WM_CLOSE || msg == WM_DESTROY ||
                (msg == WM_KEYDOWN && w == VK_F5 && !(l & (1L << 30))))
            {
                surface->closing = true;
                return 0;
            }
            if (msg == WM_SIZE && w != SIZE_MINIMIZED && surface->target && !surface->resize())
                surface->closing = true;
            if (msg == WM_NCHITTEST)
            {
                POINT pt{short(LOWORD(l)), short(HIWORD(l))};
                RECT client{};
                ScreenToClient(window, &pt);
                GetClientRect(window, &client);
                if (pt.y < surface->grip && pt.x < client.right - 2*surface->grip) return HTCAPTION;
            }
            if (surface->win32 && ImGui_ImplWin32_WndProcHandler(window, msg, w, l)) return TRUE;
        }
        return DefWindowProcW(window, msg, w, l);
    }

    struct Window
    {
        HMODULE module{};
        ATOM atom{};
        HWND handle{};

        bool create(HMODULE instance, HWND owner, int x, int y, int width, int height)
        {
            module = instance;
            WNDCLASSW wc{};
            wc.hInstance = module;
            wc.lpfnWndProc = WindowProc;
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            wc.lpszClassName = L"UltrawideFix.Settings";
            atom = RegisterClassW(&wc);
            if (!atom) return false;
            handle = CreateWindowExW(WS_EX_TOOLWINDOW, MAKEINTRESOURCEW(atom), L"Ultrawide settings",
                WS_POPUP, x, y, width, height, owner, nullptr, module, nullptr);
            return handle != nullptr;
        }

        ~Window()
        {
            if (handle && IsWindow(handle))
            {
                SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
                DestroyWindow(handle);
            }
            if (atom) UnregisterClassW(MAKEINTRESOURCEW(atom), module);
        }
    };

    static bool bounds(HWND owner, RECT& r)
    {
        if (!NativeDisplay::gameWindow(owner, nullptr) || IsIconic(owner) || !GetClientRect(owner, &r))
            return false;
        MapWindowPoints(owner, nullptr, reinterpret_cast<POINT*>(&r), 2);
        MONITORINFO info{sizeof(info)};
        return GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &info) &&
               IntersectRect(&r, &r, &info.rcMonitor) && r.right-r.left >= 300 && r.bottom-r.top >= 200;
    }

    static bool Show(HMODULE module, HWND owner, const wchar_t* ini)
    {
        RECT rect{};
        if (!bounds(owner, rect) || GetForegroundWindow() != owner) return true;
        Model model(ini, Settings);
        const int width = rect.right - rect.left, height = rect.bottom - rect.top;
        float scale = std::min({ImGui_ImplWin32_GetDpiScaleForHwnd(owner), width / 430.f, height / 310.f});
        int w = std::min(width, int(548*scale));
        int h = std::min(height, int(820*scale));
        Surface surface;
        Window window;
        if (!window.create(module, owner, rect.left+(width-w)/2, rect.top+(height-h)/2, w, h)) return false;
        HWND hwnd = window.handle;
        if (!surface.init(hwnd)) return false;
        Panel panel(model, scale);
        surface.grip = int(73 * scale);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&surface));
        // Measure actual wrapped text at this DPI before showing the window.
        surface.begin();
        NewFrame();
        panel.draw();
        EndFrame();
        h = std::min(h, panel.height);
        SetWindowPos(hwnd, nullptr, rect.left+(width-w)/2, rect.top+(height-h)/2,
                     w, h, SWP_NOACTIVATE | SWP_NOZORDER);
        if (surface.closing) return false;
        if (GetForegroundWindow() != owner) return true;
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        while (!surface.closing)
        {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (surface.closing || GetForegroundWindow() != hwnd || !IsWindow(hwnd)) break;
            RECT next{};
            if (!bounds(owner, next)) break;
            if (!EqualRect(&next, &rect))
            {
                rect = next;
                int cx = std::min(w, int(rect.right - rect.left)), cy = std::min(h, int(rect.bottom - rect.top));
                SetWindowPos(hwnd, nullptr, (rect.left+rect.right-cx)/2, (rect.top+rect.bottom-cy)/2,
                    cx, cy, SWP_NOACTIVATE | SWP_NOZORDER);
                if (surface.closing) break;
            }
            surface.begin();
            NewFrame();
            if (panel.draw()) surface.closing = true;
            surface.render();
            if (FAILED(surface.chain->Present(0, 0))) return false;
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 24, QS_ALLINPUT);
        }
        if (GetForegroundWindow() == hwnd && NativeDisplay::gameWindow(owner, nullptr))
            SetForegroundWindow(owner);
        return true;
    }

    using Logger = void (*)(const char*, ...);

    struct Listener
    {
        HMODULE module{};
        PTP_TIMER timer{};
        Logger log{};
        bool held = false;
        std::atomic<bool> open{false};
        SRWLOCK lock = SRWLOCK_INIT;

        ~Listener()
        {
            if (!timer) return;
            SetThreadpoolTimer(timer, nullptr, 0, 0);
            WaitForThreadpoolTimerCallbacks(timer, TRUE);
            CloseThreadpoolTimer(timer);
        }
    };
    static Listener listener;

    static DWORD WINAPI Run(void* owner)
    {
        auto module = listener.module;
        menuThread = GetCurrentThreadId();
        wchar_t path[MAX_PATH]{};
        DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
        HMODULE runtime = LoadLibraryExW(L"d3d11.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        HMODULE compiler = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        bool ok = false;
        if (runtime && compiler && n > 4 && n < MAX_PATH)
        {
            wcscpy_s(path + n - 4, 5, L".ini");
            try { ok = Show(module, static_cast<HWND>(owner), path); }
            catch (...) { ok = false; }
        }
        if (!ok) listener.log("Settings window unavailable. Edit the INI file instead.");
        if (compiler) FreeLibrary(compiler);
        if (runtime) FreeLibrary(runtime);
        menuThread = 0;
        listener.open = false;
        FreeLibraryAndExitThread(module, 0);
    }

    static void CALLBACK Tick(PTP_CALLBACK_INSTANCE, void*, PTP_TIMER)
    {
        if (!TryAcquireSRWLockExclusive(&listener.lock)) return;
        const bool down = (GetAsyncKeyState(VK_F5) & 0x8000) != 0;
        const bool pressed = down && !listener.held;
        listener.held = down;
        ReleaseSRWLockExclusive(&listener.lock);
        if (!pressed || listener.open) return;
        HWND owner = GetForegroundWindow();
        if (!NativeDisplay::gameWindow(owner, nullptr) || IsIconic(owner) || listener.open.exchange(true)) return;
        // Keep the ASI loaded only while the popup owns callbacks and graphics resources.
        HMODULE module{};
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&Run), &module))
        {
            auto thread = CreateThread(nullptr, 0, Run, owner, 0, nullptr);
            if (thread) { CloseHandle(thread); return; }
            FreeLibrary(module);
        }
        listener.open = false;
    }

    void Start(HMODULE module, Logger log)
    {
        if (listener.timer) return;
        listener.module = module;
        listener.log = log;
        TP_CALLBACK_ENVIRON env{};
        InitializeThreadpoolEnvironment(&env);
        SetThreadpoolCallbackLibrary(&env, module);
        listener.timer = CreateThreadpoolTimer(Tick, nullptr, &env);
        DestroyThreadpoolEnvironment(&env);
        if (!listener.timer) { log("Settings shortcut unavailable"); return; }
        LARGE_INTEGER delay{};
        delay.QuadPart = -500LL * 10000;
        FILETIME due{delay.LowPart, static_cast<DWORD>(delay.HighPart)};
        SetThreadpoolTimer(listener.timer, &due, 25, 0);
        log("Ultrawide settings: F5");
    }
}
