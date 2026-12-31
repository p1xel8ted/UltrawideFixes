#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <vector>
#pragma comment(lib, "d3d11.lib")

static void RunMenuBlurTests()
{
    using Microsoft::WRL::ComPtr;
    for (auto map : { L"Title", L"CharaSelect", L"Versus" }) assert(MenuBlur::Eligible(map));
    for (auto map : { L"", L"012", L"MoviePlay", L"Init" }) assert(!MenuBlur::Eligible(map));

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    auto check = [](HRESULT result) { assert(SUCCEEDED(result)); };
    check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &device, nullptr, &context));

    enum Scene { Menu, FullWidth, Fade, Loading, Collection, Profile, TallMenu, TallStage, OpenBottom };
    auto run = [&](UINT width, UINT height, Scene scene) {
        const UINT side = width > height * 16 / 9 ? (width - height * 16 / 9) / 2 : 0;
        const UINT band = height > width * 9 / 16 ? (height - width * 9 / 16) / 2 : 0;
        const bool room = scene == Collection || scene == Profile;
        const UINT left = room ? width / (scene == Profile ? 10 : 7) : 0;
        const UINT right = scene == Collection ? width / 8 : 0;
        std::vector<UINT> pixels(width * height, room ? 0xff08080e : 0xff000000);
        for (UINT y = 0; y < height; ++y)
        for (UINT x = 0; x < width; ++x)
        {
            UINT& pixel = pixels[y * width + x];
            if (scene == Loading && x / 16 == width / 32 && y / 12 == height / 24)
                pixel = 0xffffffff;
            if (room && x >= left && x < width - right)
                pixel = y < height/3 ? 0xff306090 : 0xff3c7299;
            if (scene == TallMenu || scene == TallStage || scene == OpenBottom)
            {
                if (y >= band && y < (scene == OpenBottom ? height : height-band))
                    pixel = y < height/2 ? 0xffda6040 : 0xff4070da;
                if (scene == TallStage && y >= height*4/5) pixel = 0xff000000;
                if (scene == TallMenu && y >= height-band) pixel = 0xff080a10;
                if (scene == TallMenu && y == band/2 && x == width/2) pixel = 0xffffffff;
            }
            if (scene == FullWidth || (scene == Menu && x >= side && x < width - side))
            {
                // Fine white strokes on two distinct colours must lose their sharp edges in the sides.
                pixel = x < width / 2 ? 0xffda6040 : 0xff4070da;
                if (x % 15 < 3 && y % 24 < 16) pixel = 0xffffffff;
            }
        }

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> target, copy;
        D3D11_SUBRESOURCE_DATA data{ pixels.data(), width * 4, 0 };
        check(device->CreateTexture2D(&desc, &data, &target));
        ComPtr<ID3D11RenderTargetView> view;
        check(device->CreateRenderTargetView(target.Get(), nullptr, &view));
        context->OMSetRenderTargets(1, view.GetAddressOf(), nullptr);
        D3D11_VIEWPORT before{ 3, 5, 240, 180, .25f, .75f }, after{};
        context->RSSetViewports(1, &before);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP);
        MenuBlur::Draw(target.Get(), room ? MenuBlur::Scene::Collection : MenuBlur::Scene::Menu);

        UINT count = 1;
        D3D11_PRIMITIVE_TOPOLOGY topology{};
        ComPtr<ID3D11RenderTargetView> bound;
        context->OMGetRenderTargets(1, &bound, nullptr);
        context->RSGetViewports(&count, &after);
        context->IAGetPrimitiveTopology(&topology);
        assert(bound.Get() == view.Get() && count == 1 && !memcmp(&before, &after, sizeof before));
        assert(topology == D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP);
        context->OMSetRenderTargets(0, nullptr, nullptr);

        desc.BindFlags = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        check(device->CreateTexture2D(&desc, nullptr, &copy));
        context->CopyResource(copy.Get(), target.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped));
        const UINT margin = scene == Menu ? side : 0;
        for (UINT y = 0; y < height; ++y)
        {
            const BYTE* row = (const BYTE*)mapped.pData + y * mapped.RowPitch;
            if (room)
            {
                // Moving the camera in the Library exposes monitors all the way to the right.
                const UINT* actual = (const UINT*)row;
                const UINT* original = pixels.data() + width * y;
                assert(!memcmp(actual + left, original + left, (width-left-right)*4));
                assert(actual[0] != original[0] && actual[left-1] != original[left-1]);
                if (right) assert(actual[width-right] != original[width-right] && actual[width-1] != original[width-1]);
                continue;
            }
            if ((scene == TallMenu || scene == TallStage) && width*10 == height*16 &&
                (y < band || y >= height-band))
            {
                for (UINT x = 0; x < width; ++x)
                {
                    const BYTE* p = row + 4*x;
                    if (pixels[width*y+x] == 0xffffffff) assert(((const UINT*)row)[x] == 0xffffffff);
                    else assert(y < band ? p[2] > p[0] : p[0] > p[2]);
                }
                continue;
            }
            assert(!memcmp(row + margin * 4, pixels.data() + width * y + margin, (width - 2 * margin) * 4));
            if (!margin || y < height / 4 || y >= height * 3 / 4) continue;
            for (UINT start : { 0u, width - margin })
            {
                const BYTE* nearEdge = row + 4 * (start ? start + 2 : margin - 3);
                assert(start ? nearEdge[0] > nearEdge[2] : nearEdge[2] > nearEdge[0]);
                for (UINT x = start + 2; x + 2 < start + margin; ++x)
                {
                    const BYTE* p = row + x * 4;
                    assert(p[0] + p[1] + p[2] > 12);
                    for (int c = 0; c < 3; ++c) assert(abs(p[c] - p[c - 4]) < 36);
                }
            }
        }
        context->Unmap(copy.Get(), 0);
    };
    run(960, 540, Menu);
    run(864, 540, Menu);
    run(864, 540, TallMenu);
    run(864, 540, TallStage);
    run(864, 540, OpenBottom);
    run(864, 540, Loading);
    run(864, 540, Fade);
    run(720, 540, TallMenu);
    run(1280, 540, Menu);
    run(1921, 540, Menu);
    run(1440, 270, Menu);
    run(1440, 270, FullWidth);
    run(1440, 270, Fade);
    run(1440, 270, Loading);
    run(1440, 270, Collection);
    run(1440, 270, Profile);
    run(1280, 540, Menu);
    puts("Menu blur: map selection, WARP pixels, 16:10 bands, odd width, resize, loading and context state passed");
}
