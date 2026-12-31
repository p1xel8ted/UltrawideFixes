// Use the production window and software renderer. The HWND stays hidden.
#include "../Config/Manager.cpp"
#include <imgui_internal.h>
#include <cassert>
#include <cstdio>

using namespace NativeConfig;

static void snapshot(Surface& surface, const char* path)
{
    ComPtr<ID3D11Texture2D> back, copy;
    assert(SUCCEEDED(surface.chain->GetBuffer(0, IID_PPV_ARGS(&back))));
    D3D11_TEXTURE2D_DESC d{};
    back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = d.MiscFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    assert(SUCCEEDED(surface.device->CreateTexture2D(&d, nullptr, &copy)));
    surface.context->CopyResource(copy.Get(), back.Get());
    D3D11_MAPPED_SUBRESOURCE pixels{};
    assert(SUCCEEDED(surface.context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &pixels)));
    BITMAPINFOHEADER h{sizeof(h), LONG(d.Width), -LONG(d.Height), 1, 32, BI_RGB};
    DWORD offset = sizeof(BITMAPFILEHEADER) + sizeof(h);
    BITMAPFILEHEADER file{0x4d42, offset + d.Width*d.Height*4, 0, 0, offset};
    FILE* out = nullptr;
    assert(!fopen_s(&out, path, "wb"));
    fwrite(&file, sizeof(file), 1, out);
    fwrite(&h, sizeof(h), 1, out);
    std::vector<BYTE> row(d.Width*4);
    for (unsigned y = 0; y < d.Height; ++y)
    {
        memcpy(row.data(), static_cast<BYTE*>(pixels.pData) + pixels.RowPitch*y, row.size());
        for (unsigned i = 0; i < row.size(); i += 4) std::swap(row[i], row[i+2]);
        fwrite(row.data(), row.size(), 1, out);
    }
    fclose(out);
    surface.context->Unmap(copy.Get(), 0);
}

int main(int argc, char** argv)
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    assert(argc >= 5);
    Surface surface;
    Window window;
    int width = atoi(argv[2]), height = atoi(argv[3]);
    const SIZE client{width, height};
    float scale = float(atof(argv[4]));
    const bool mvci = argc > 5 && !strcmp(argv[5], "mvci");
    const bool layouts = argc > 5 && !strcmp(argv[5], "layouts");
    if (mvci || layouts)
    {
        PanelSize dimensions(width, height, scale);
        width = dimensions.width;
        height = dimensions.height;
        scale = dimensions.scale;
    }
    bool fit = !height;
    if (fit) height = 1000;
    assert(window.create(GetModuleHandleW(nullptr), nullptr, 0, 0, width, height));
    assert(!IsWindowVisible(window.handle));
    assert(surface.init(window.handle));
    SetWindowLongPtrW(window.handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&surface));
    Model model(L".\\preview.ini", Settings);
    Panel panel(model, scale);
    panel.client = client;
    auto& io = GetIO();
    ImVec2 mouse{-FLT_MAX, -FLT_MAX};
    auto frame = [&] {
        surface.begin();
        io.DeltaTime = 1.f / 30;
        if (mouse.x >= 0) io.AddMousePosEvent(mouse.x, mouse.y);
        NewFrame();
        auto close = panel.draw();
        surface.render();
        return close;
    };
    if (fit)
    {
        assert(!frame());
        height = panel.height;
        assert(SetWindowPos(window.handle, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE));
        assert(!surface.closing);
    }
    for (int i = 0; i < 4; ++i) assert(!frame());
    if (argc > 5 && !strcmp(argv[5], "tab"))
    {
        GetIO().AddKeyEvent(ImGuiKey_Tab, true);
        frame();
        GetIO().AddKeyEvent(ImGuiKey_Tab, false);
        frame();
    }
    assert(GetDrawData()->TotalVtxCount > 100);
    snapshot(surface, argv[1]);
    auto key = [&](ImGuiKey code) {
        GetIO().AddKeyEvent(code, true);
        frame();
        GetIO().AddKeyEvent(code, false);
        frame();
        frame();
    };
    auto helpVisible = [&] {
        for (auto* window : GetCurrentContext()->Windows)
        {
            if (!window->Active || window->Hidden || !(window->Flags & ImGuiWindowFlags_Tooltip)) continue;
            assert(window->Pos.x >= 0 && window->Pos.y >= 0);
            assert(window->Pos.x + window->Size.x <= width + 1);
            assert(window->Pos.y + window->Size.y <= height + 1);
            return true;
        }
        return false;
    };
    if (mvci)
    {
        assert(model.fields.size() == 9);
        key(ImGuiKey_Tab);
        key(ImGuiKey_Tab);
        frame();
        assert(helpVisible());
        snapshot(surface, "keyboard.bmp");
        key(ImGuiKey_Space);
        assert(model.restart() && !GetPrivateProfileIntW(L"Display", L"MonitorResolution", 1, model.file.c_str()));
        snapshot(surface, "pending.bmp");
        key(ImGuiKey_Space);
        assert(!model.restart() && GetPrivateProfileIntW(L"Display", L"MonitorResolution", 0, model.file.c_str()));
        for (size_t i = 1; i < model.fields.size(); ++i)
        {
            key(ImGuiKey_Tab);
            for (int n = 0; n < 5; ++n) frame();
            assert(helpVisible());
            if (i == 5) assert(model.blockedBy(model.fields[i]));
            if (i == 6)
            {
                snapshot(surface, "motion.bmp");
                assert(!model.blockedBy(model.fields[7]) && !model.blockedBy(model.fields[8]));
                key(ImGuiKey_Space);
                assert(!GetPrivateProfileIntW(L"Experimental", L"VisualInterpolation", 1, model.file.c_str()));
                assert(model.blockedBy(model.fields[8]));
            }
        }
        // The last two focus stops explain locked settings. Enable their
        // parent, then edit the newly available frame limit with the keyboard.
        auto& limit = model.fields[7];
        assert(model.blockedBy(limit));
        io.AddKeyEvent(ImGuiMod_Shift, true);
        key(ImGuiKey_Tab);
        key(ImGuiKey_Tab);
        io.AddKeyEvent(ImGuiMod_Shift, false);
        key(ImGuiKey_Space);
        assert(!model.blockedBy(limit) && !model.restart());
        key(ImGuiKey_Tab);
        if (!limit.editing) key(ImGuiKey_Enter);
        assert(limit.editing);
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        key(ImGuiKey_A);
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
        io.AddInputCharactersUTF8("120");
        frame();
        key(ImGuiKey_Enter);
        assert(GetPrivateProfileIntW(L"Experimental", L"BattleFPS", 0, model.file.c_str()) == 120);
        assert(!model.restart());
        key(ImGuiKey_Tab);
        key(ImGuiKey_Tab);
        key(ImGuiKey_Enter);
        assert(panel.confirming);
        assert(model.save(model.fields[0], "0"));
        mouse = {50*scale, height - 40*scale};
        frame();
        io.AddMouseButtonEvent(0, true);
        frame();
        io.AddMouseButtonEvent(0, false);
        frame();
        frame();
        assert(!panel.confirming && !model.restart());
        assert(!model.blockedBy(limit) && !strcmp(limit.value, "Unlimited"));
        assert(GetPrivateProfileIntW(L"Experimental", L"VisualInterpolation", 0, model.file.c_str()));
        mouse = {100*scale, 140*scale};
        for (int i = 0; i < 10; ++i) frame();
        io.AddMouseWheelEvent(0, 20);
        for (int i = 0; i < 20; ++i) frame();
        assert(helpVisible());
        snapshot(surface, "hover.bmp");
        io.AddMouseWheelEvent(0, -20);
        for (int i = 0; i < 5; ++i) frame();
        snapshot(surface, "scroll.bmp");
        bool scrolled = false;
        for (auto* win : GetCurrentContext()->Windows)
            if (win->Active && (win->Flags & ImGuiWindowFlags_ChildWindow) && win->Scroll.y > 0)
                scrolled = true;
        assert(scrolled);
        puts("MVCI focus, help, persistence, revert, dependencies, reset and scrolling passed");
    }
    if (layouts)
    {
        auto& f = model.fields[0];
        assert(!strcmp(f.value, "16:9"));
        key(ImGuiKey_Tab);
        key(ImGuiKey_Tab);
        frame();
        assert(helpVisible());
        snapshot(surface, "keyboard.bmp");
        key(ImGuiKey_Enter);
        key(ImGuiKey_UpArrow);
        key(ImGuiKey_Enter);
        assert(!strcmp(f.value, "Auto") && !model.restart());
        assert(io.DisplaySize.x == width && io.DisplaySize.y == height);
        snapshot(surface, "auto.bmp");
        model.reset();
        assert(!strcmp(f.value, "16:9"));
        if (f.spec.kind == Kind::Width)
        {
            // End selects the widest visible choice, even when the saved one is wider.
            const struct { SIZE client; const char* widest; } cases[] = {
                {{3200, 600}, "32:9"}, {{1280, 800}, "Auto"}, {{3440, 1440}, "21:9"}
            };
            for (const auto& [size, widest] : cases)
            {
                std::string saved = f.value;
                panel.client = size;
                frame();
                assert(saved == f.value);
                key(ImGuiKey_Enter);
                key(ImGuiKey_End);
                key(ImGuiKey_Enter);
                assert(!strcmp(f.value, widest));
            }
            panel.client = client;
            model.reset();
            puts("Client width filtering and keyboard selection passed");
        }
        for (float dpi : {1.f, 1.5f, 2.f, 1.f})
        {
            PanelSize resized(1920, 1080, dpi);
            panel.setScale(resized.scale);
            width = resized.width;
            height = resized.height;
            assert(SetWindowPos(window.handle, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE));
            for (int i = 0; i < 4; ++i) assert(!frame());
            assert(io.DisplaySize.x == width && io.DisplaySize.y == height);
            assert(GetStyle().WindowPadding.x == 22 * dpi);
            assert(helpVisible());
        }
        puts("Layout focus, Auto selection, independent size, 16:9 reset and DPI changes passed");
    }
    if (argc > 5 && !strcmp(argv[5], "test"))
    {
        assert(model.fields.size() == 1 && model.fields[0].spec.kind == Kind::Boolean);
        auto& field = model.fields[0];
        model.reset();
        key(ImGuiKey_Tab);
        key(ImGuiKey_Tab);
        key(ImGuiKey_Space);
        snapshot(surface, "focused.bmp");
        assert(!strcmp(field.value, "0"));
        assert(GetPrivateProfileIntW(L"Configuration manager", L"ShowDescriptions", 1, model.file.c_str()) == 0);
        key(ImGuiKey_Tab);
        static int links = 0;
        assert(GetPlatformIO().Platform_OpenInShellFn);
        GetPlatformIO().Platform_OpenInShellFn = [](ImGuiContext*, const char* url) {
            assert(!strcmp(url, "https://p1xel8ted.github.io/"));
            ++links;
            return true;
        };
        key(ImGuiKey_Tab);
        key(ImGuiKey_Enter);
        assert(links == 1 && !panel.confirming && !strcmp(field.value, "0"));
        GetIO().AddKeyEvent(ImGuiMod_Shift, true);
        key(ImGuiKey_Tab);
        GetIO().AddKeyEvent(ImGuiMod_Shift, false);
        key(ImGuiKey_Enter);
        assert(panel.confirming);
        key(ImGuiKey_Escape);
        assert(!panel.confirming && !strcmp(field.value, "0"));
        model.reset();
        assert(!strcmp(field.value, "1"));
        puts("Keyboard focus, toggle, persistence and reset cancellation passed");
    }
    SendMessageW(window.handle, WM_KEYDOWN, VK_F5, 1L << 30);
    assert(!surface.closing);
    SendMessageW(window.handle, WM_KEYDOWN, VK_F5, 0);
    assert(surface.closing);
    printf("Settings rendered (%zu-bit) %dx%d, %d vertices, F5 repeat ignored and close passed\n",
        sizeof(void*) * 8, width, height, GetDrawData()->TotalVtxCount);
}
