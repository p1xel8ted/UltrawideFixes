// Use the production window and software renderer. The HWND stays hidden.
#include "../Config/Manager.cpp"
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
    bool fit = !height;
    if (fit) height = 1000;
    assert(window.create(GetModuleHandleW(nullptr), nullptr, 0, 0, width, height));
    assert(!IsWindowVisible(window.handle));
    assert(surface.init(window.handle));
    SetWindowLongPtrW(window.handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&surface));
    Model model(L".\\preview.ini", Settings);
    Panel panel(model, float(atof(argv[4])));
    auto frame = [&] {
        surface.begin();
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
    if (argc > 5 && !strcmp(argv[5], "test"))
    {
        assert(model.fields.size() == 1 && model.fields[0].spec.kind == Kind::Boolean);
        auto& field = model.fields[0];
        model.reset();
        auto key = [&](ImGuiKey code) {
            GetIO().AddKeyEvent(code, true);
            frame();
            GetIO().AddKeyEvent(code, false);
            frame();
            frame();
        };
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
