#pragma once
#include <atomic>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#pragma comment(lib, "d3dcompiler.lib")

// Stage selection uses a camera, while the main menu uses layered pictures.
// Both reach the same viewport after the game has applied its own fades.
namespace MenuBlur
{
using Microsoft::WRL::ComPtr;
static Target Output = { "menu viewport output", "48 89 5C 24 ? 48 89 74 24 ? 89 54 24 ? 57 48 83 EC 30 48 8B B1 C0 00 00 00 48 8B F9 B3 01" };
static Target Swap = { "menu swap chain", "48 8B 4F ? 45 33 C0 48 8B 01 FF 50 40 8B E8 48 85 F6" };
static bool (*output)(BYTE*, int);
enum class Scene { Other, Menu, Mission, Collection };
static std::atomic<Scene> current{ Scene::Other };

static bool Eligible(const wchar_t* map)
{
    return !_wcsicmp(map, L"Collection") || !_wcsicmp(map, L"Mission") ||
           !_wcsicmp(map, L"Title") || !_wcsicmp(map, L"CharaSelect") ||
           !_wcsicmp(map, L"Versus") || !_wcsicmp(map, L"StoryRoot");
}

static void Map(const wchar_t* map)
{
    const Scene scene = !Eligible(map) ? Scene::Other : !_wcsicmp(map, L"Collection") ? Scene::Collection :
                        !_wcsicmp(map, L"Mission") ? Scene::Mission : Scene::Menu;
    current.store(scene, std::memory_order_relaxed);
}

// The expensive filtering runs on a small fixed grid. Each point sees a broad
// patch of colour, so text, portraits and the cursor lose their outlines.
// Alpha records what was in the margins before we drew anything.
static const char shaders[] = R"(
Texture2D picture : register(t0);
SamplerState linearClamp : register(s0);
cbuffer Layout { float side, extent, bleed, mode; };
static const float Room = 1, Letterbox = 2;

struct Point { float4 pos : SV_Position; float2 uv : TEXCOORD0; nointerpolation float2 gaps : TEXCOORD1; };
Point vertex(uint id)
{
    Point v;
    v.uv = float2((id << 1) & 2, id & 2);
    v.pos = float4(v.uv * float2(2,-2) + float2(-1,1), 0, 1);
    v.gaps = 0;
    return v;
}

// The Collection camera moves when opening a profile. A missing wall can
// have a coloured overlay, but unlike the room it has no vertical detail.
bool wall(int x, int h)
{
    float3 lo = 1, hi = 0;
    [loop] for (int i=1; i<48; i+=2)
    {
        float3 c = picture.Load(int3(x, i*h/48, 0)).rgb;
        lo = min(lo, c);
        hi = max(hi, c);
    }
    return any(hi-lo > .009);
}
int gap(bool right, int h)
{
    int stepSize = max(1, int(side)/64);
    int lo = 0;
    [loop] for (int x=0; x<int(side); x+=stepSize)
    {
        if (wall(right ? int(extent)-1-x : x, h))
        {
            int hi = x;
            [loop] while (lo < hi)
            {
                int mid = (lo+hi)/2;
                if (wall(right ? int(extent)-1-mid : mid, h)) hi = mid;
                else lo = mid+1;
            }
            return lo;
        }
        lo = x+1;
    }
    return 0;
}

// On 16:10 the menu picture starts abruptly below the upper bar. Stage
// selection fades to black above the lower bar. The main menu draws a
// little smoke and a few sparks outside its picture.
bool letterboxed(int w, int h)
{
    int edge = 0, occupied = 0;
    int band = int(side);
    [loop] for (int i=1; i<48; i+=2)
    {
        int x = i*w/48;
        float3 above = picture.Load(int3(x, band-3, 0)).rgb;
        float3 inside = picture.Load(int3(x, band+2, 0)).rgb;
        if (any(inside-above > .022)) ++edge;
        [unroll] for (int j=1; j<6; j+=2)
        {
            int y = j*band/6;
            if (any(picture.Load(int3(x,y,0)).rgb > .012) ||
                any(picture.Load(int3(x,h-1-y,0)).rgb > .125)) ++occupied;
        }
    }
    return edge >= 5 && occupied <= 3;
}

Point grid(uint id : SV_VertexID)
{
    Point v = vertex(id);
    if (mode != 0)
    {
        uint w,h;
        picture.GetDimensions(w,h);
        if (mode == Room) v.gaps = float2(gap(false,h),gap(true,h));
        else v.gaps.x = letterboxed(w,h) ? 1 : 0;
    }
    return v;
}

float4 colours(Point p) : SV_Target
{
    float2 gaps = mode == Room ? p.gaps : float2(side,side);
    float3 colour = 0;
    float sum = 0;
    [loop] for (int y=-5; y<=5; y++)
    [loop] for (int x=-5; x<=5; x++)
    {
        float2 d = float2(x,y);
        float weight = exp2(-.14 * dot(d,d));
        float2 uv = saturate(p.uv + d * float2(.0065, .014));
        if (mode == Letterbox) uv.y = lerp(side / extent, 1-side / extent, uv.y);
        else uv.x = lerp(gaps.x / extent, 1-gaps.y / extent, uv.x);
        colour += weight * picture.SampleLevel(linearClamp, uv, 0).rgb;
        sum += weight;
    }
    if (mode == Letterbox) return float4(colour / sum, p.gaps.x);
    if (mode == Room) return float4(colour / sum, p.uv.x < .5 ? gaps.x : gaps.y);
    float u = p.uv.x * (1-bleed) * side / extent;
    float3 a = picture.SampleLevel(linearClamp, float2(u,p.uv.y), 0).rgb;
    float3 b = picture.SampleLevel(linearClamp, float2(1-u,p.uv.y), 0).rgb;
    float3 outside = max(a,b);
    return float4(colour / sum, max(outside.r, max(outside.g, outside.b)));
}

// Check both margins and both edges of the art on this frame, on the GPU.
// This also rejects a logo or loading indicator on an otherwise black screen.
Point sides(uint id : SV_VertexID)
{
    Point v = vertex(id);
    if (mode != 0)
    {
        v.gaps = float2(picture.Load(int3(0,0,0)).a, picture.Load(int3(127,0,0)).a);
        if (!any(v.gaps)) v.pos.xy = 0;
        return v;
    }
    float2 edge = 0;
    float outside = 0;
    [loop] for (int y=3; y<72; y+=6)
    {
        float3 a = picture.Load(int3(3,y,0)).rgb;
        float3 b = picture.Load(int3(124,y,0)).rgb;
        edge += float2(dot(a, float3(.3,.5,.2)), dot(b, float3(.3,.5,.2)));
        [unroll] for (int x=4; x<128; x+=10)
            outside += picture.Load(int3(x,y,0)).a;
    }
    if (outside > .36 || min(edge.x,edge.y) < .023) v.pos.xy = 0;
    return v;
}

float4 extend(Point p) : SV_Target
{
    float reach = side / extent;
    if (mode == Letterbox)
    {
        bool top = p.pos.y < side;
        float offset = (top ? 1-p.uv.y : p.uv.y) * reach;
        float2 uv = float2(p.uv.x, top ? .014+offset : .986-offset);
        float3 tint = picture.SampleLevel(linearClamp, uv, 0).rgb * .65;
        // Carry some colour across the dark fade behind the stage hints.
        if (!top) tint = max(tint, picture.SampleLevel(linearClamp, float2(uv.x,.8-offset), 0).rgb * .28);
        return float4(tint, 1);
    }
    bool first = p.pos.x < side;
    float distance = first ? 1-p.uv.x : p.uv.x;
    if (mode == Room)
    {
        float margin = first ? p.gaps.x : p.gaps.y;
        float inside = margin - (first ? p.pos.x : extent-p.pos.x);
        clip(inside);
        distance = inside / max(1,margin);
        reach = margin / extent;
    }
    float u = .014 + distance * reach;
    if (!first) u = 1-u;
    float y = .5 + (p.uv.y-.5) * (1-2*reach);
    float3 colour = picture.SampleLevel(linearClamp, float2(u,y), 0).rgb;
    return float4(colour * .65, 1);
}
)";

struct Renderer
{
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> commands;
    ComPtr<ID3D11VertexShader> grid, sides;
    ComPtr<ID3D11PixelShader> colours, extend;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11BlendState> brighter;
    ComPtr<ID3D11RenderTargetView> thumbnail;
    ComPtr<ID3D11ShaderResourceView> blurred, source;
    ComPtr<ID3D11Texture2D> copy;
    ComPtr<ID3D11Buffer> layout;
    bool ready = false;

    bool Create(ID3D11Device* d)
    {
        device = d;
        if (FAILED(d->CreateDeferredContext(0, &commands))) return false;
        auto shader = [&](const char* entry, auto& result, auto create, const char* profile) {
            ComPtr<ID3DBlob> code, error;
            if (FAILED(D3DCompile(shaders, sizeof(shaders)-1, "MVCI_MenuBlur", nullptr, nullptr, entry, profile,
                                  D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &error)))
            {
                Log("Menu blur: could not compile %s (%s)", entry, error ? (const char*)error->GetBufferPointer() : "no details");
                return false;
            }
            return SUCCEEDED((d->*create)(code->GetBufferPointer(), code->GetBufferSize(), nullptr, result.GetAddressOf()));
        };
        if (!shader("grid", grid, &ID3D11Device::CreateVertexShader, "vs_4_0") ||
            !shader("sides", sides, &ID3D11Device::CreateVertexShader, "vs_4_0") ||
            !shader("colours", colours, &ID3D11Device::CreatePixelShader, "ps_4_0") ||
            !shader("extend", extend, &ID3D11Device::CreatePixelShader, "ps_4_0")) return false;

        // Keep the main menu's bright particles in front of the 16:10 fill.
        D3D11_BLEND_DESC blend{};
        auto& target = blend.RenderTarget[0];
        target.BlendEnable = TRUE;
        target.SrcBlend = target.DestBlend = D3D11_BLEND_ONE;
        target.BlendOp = D3D11_BLEND_OP_MAX;
        target.SrcBlendAlpha = D3D11_BLEND_ZERO;
        target.DestBlendAlpha = D3D11_BLEND_ONE;
        target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(d->CreateBlendState(&blend, &brighter)))
            Log("Menu blur: 16:10 blend unavailable");

        D3D11_SAMPLER_DESC sample{};
        sample.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sample.AddressU = sample.AddressV = sample.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sample.ComparisonFunc = D3D11_COMPARISON_NEVER;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = 128;
        desc.Height = 72;
        desc.SampleDesc.Count = desc.ArraySize = desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> texture;
        D3D11_BUFFER_DESC constants{};
        constants.ByteWidth = 16;
        constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(d->CreateBuffer(&constants, nullptr, &layout)) &&
               SUCCEEDED(d->CreateSamplerState(&sample, &sampler)) &&
               SUCCEEDED(d->CreateTexture2D(&desc, nullptr, &texture)) &&
               SUCCEEDED(d->CreateRenderTargetView(texture.Get(), nullptr, &thumbnail)) &&
               SUCCEEDED(d->CreateShaderResourceView(texture.Get(), nullptr, &blurred));
    }

    // Some swap chains only allow a render target. Reuse a readable copy for
    // those, but never keep a reference to a swap-chain buffer across frames.
    bool Readable(ID3D11Texture2D* target, const D3D11_TEXTURE2D_DESC& desc, ComPtr<ID3D11ShaderResourceView>& view)
    {
        if ((desc.BindFlags & D3D11_BIND_SHADER_RESOURCE) &&
            SUCCEEDED(device->CreateShaderResourceView(target, nullptr, &view))) return true;

        D3D11_TEXTURE2D_DESC old{};
        if (copy) copy->GetDesc(&old);
        if (desc.Width != old.Width || desc.Height != old.Height || desc.Format != old.Format)
        {
            source.Reset();
            copy.Reset();
            D3D11_TEXTURE2D_DESC next = desc;
            next.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            next.MiscFlags = 0;
            if (FAILED(device->CreateTexture2D(&next, nullptr, &copy)) ||
                FAILED(device->CreateShaderResourceView(copy.Get(), nullptr, &source))) return false;
        }
        if (!source) return false;
        commands->CopyResource(copy.Get(), target);
        view = source;
        return true;
    }
};

static bool Letterbox(Scene kind, UINT width, UINT height)
{
    return kind == Scene::Menu && width * 10 == height * 16;
}

static bool Draw(ID3D11Texture2D* target, Scene kind = Scene::Menu)
{
    D3D11_TEXTURE2D_DESC desc{};
    target->GetDesc(&desc);
    const bool tall = Letterbox(kind, desc.Width, desc.Height);
    if (desc.SampleDesc.Count != 1 || desc.ArraySize != 1 || desc.MipLevels != 1 ||
        (!tall && desc.Width * 9 <= desc.Height * 16) || !(desc.BindFlags & D3D11_BIND_RENDER_TARGET)) return false;
    // Mission already blurs a short strip of its background outside the UI.
    const bool mission = kind == Scene::Mission;
    const UINT side = tall ? desc.Height / 20 : (desc.Width * 9 - desc.Height * 16 + (mission ? 9 : 0)) / 18;
    if (side < (tall ? 3u : 2u)) return false;
    const bool room = kind == Scene::Collection;
    if (room && desc.Width * 9 <= desc.Height * 32) return false;
    const float bleed = mission ? fminf(1, .12f*desc.Height/side) : 0;
    const UINT extent = tall ? desc.Height : desc.Width;
    const float layout[] = { float(side), float(extent), bleed, tall ? 2.f : room ? 1.f : 0.f };

    ComPtr<ID3D11Device> device;
    target->GetDevice(&device);
    static Renderer renderer;
    auto& r = renderer;
    if (r.device.Get() != device.Get())
    {
        r = {};
        r.ready = r.Create(device.Get());
        Log("Menu blur: D3D11 filters %s", r.ready ? "ready" : "unavailable, leaving sides alone");
    }
    if (!r.ready || (tall && !r.brighter)) return false;
    ComPtr<ID3D11RenderTargetView> screen;
    ComPtr<ID3D11ShaderResourceView> input;
    if (FAILED(device->CreateRenderTargetView(target, nullptr, &screen)) ||
        !r.Readable(target, desc, input)) return false;

    auto* c = r.commands.Get();
    c->UpdateSubresource(r.layout.Get(), 0, nullptr, layout, 0, 0);
    c->VSSetConstantBuffers(0, 1, r.layout.GetAddressOf());
    c->PSSetConstantBuffers(0, 1, r.layout.GetAddressOf());
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->PSSetSamplers(0, 1, r.sampler.GetAddressOf());
    c->VSSetShader(r.grid.Get(), nullptr, 0);
    c->PSSetShader(r.colours.Get(), nullptr, 0);
    c->VSSetShaderResources(0, 1, input.GetAddressOf());
    c->PSSetShaderResources(0, 1, input.GetAddressOf());
    c->OMSetRenderTargets(1, r.thumbnail.GetAddressOf(), nullptr);
    D3D11_VIEWPORT grid{ 0, 0, 128, 72, 0, 1 };
    c->RSSetViewports(1, &grid);
    c->Draw(3, 0);

    // Each viewport clips its triangle to just one margin. No write, even a
    // filtered copy, is allowed in the middle of the picture.
    c->OMSetRenderTargets(0, nullptr, nullptr);
    c->PSSetShaderResources(0, 1, r.blurred.GetAddressOf());
    c->VSSetShaderResources(0, 1, r.blurred.GetAddressOf());
    c->OMSetRenderTargets(1, screen.GetAddressOf(), nullptr);
    c->VSSetShader(r.sides.Get(), nullptr, 0);
    c->PSSetShader(r.extend.Get(), nullptr, 0);
    if (tall) c->OMSetBlendState(r.brighter.Get(), nullptr, 0xffffffff);
    auto drawSide = [&](UINT start) {
        D3D11_VIEWPORT strip = tall ? D3D11_VIEWPORT{ 0, float(start), float(desc.Width), float(side), 0, 1 }
                                   : D3D11_VIEWPORT{ float(start), 0, float(side), float(desc.Height), 0, 1 };
        c->RSSetViewports(1, &strip);
        c->Draw(3, 0);
    };
    drawSide(0);
    drawSide(extent - side);

    ComPtr<ID3D11CommandList> list;
    if (FAILED(c->FinishCommandList(FALSE, &list))) return false;
    ComPtr<ID3D11DeviceContext> immediate;
    device->GetImmediateContext(&immediate);
    immediate->ExecuteCommandList(list.Get(), TRUE);
    return true;
}

static bool OutputHook(BYTE* viewport, int interval)
{
    auto kind = current.load(std::memory_order_relaxed);
    HWND game = g_window;
    if (kind != Scene::Other && game && *(HWND*)(viewport + 0x40) == game &&
        !*(void**)(viewport + 0xC0) &&
        (g_windowWidth * 9 > g_windowHeight * 16 || Letterbox(kind, g_windowWidth, g_windowHeight)))
    {
        auto* chain = *(IDXGISwapChain**)(viewport + 0x60);
        DXGI_SWAP_CHAIN_DESC desc{};
        ComPtr<ID3D11Texture2D> buffer;
        if (chain && SUCCEEDED(chain->GetDesc(&desc)) && desc.OutputWindow == game &&
            SUCCEEDED(chain->GetBuffer(0, IID_PPV_ARGS(&buffer))))
        {
            bool drew = Draw(buffer.Get(), kind);
            static UINT width, height;
            static Scene last;
            if (last != kind || desc.BufferDesc.Width != width || desc.BufferDesc.Height != height)
            {
                last = kind;
                width = desc.BufferDesc.Width;
                height = desc.BufferDesc.Height;
                Log("Menu blur: %ux%u, %s", width, height, drew ? "checking the margins on the GPU" : "no extension");
            }
        }
    }
    return output(viewport, interval);
}

static void Install()
{
    // Both windowed presentation paths call this function. Its own call to
    // IDXGISwapChain::Present identifies the chain field independently.
    InstallFeature("Menu blur", {
        Require(Swap),
        Require("viewport swap chain", Found(Output) && Found(Swap) &&
            Swap.at == Output.at + 0xA3 && Swap.at[3] == 0x60),
        Detour(Output, &OutputHook, &output)
    });
}
}
