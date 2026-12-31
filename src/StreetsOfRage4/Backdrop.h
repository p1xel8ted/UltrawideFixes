#pragma once
#include <set>
#include <unordered_map>
#include <vector>

// Menus, loading pictures and story panels are drawn as plain sprites inside the 16:9 area. When
// one of them covers that area from side to side, carry it on beside the original: mirrored when it
// is scenery or a soft backdrop, blurred and darkened when it is a finished picture with a logo,
// people or a map on it, since those would show up twice.
// This works on the game's graphics library, below the C# code.

struct SpriteCorner { float x, y, z; unsigned colour; float u, v; };
struct Sprite { SpriteCorner corner[4]; };      // top left, top right, bottom left, bottom right
struct VertexSource { void* buffer; int stride, elementCount; void* elements; int offset, frequency; };

typedef void (*SetVertexDataFn)(void*, void*, int, void*, int, int, int, int);
typedef void (*BindVerticesFn)(void*, VertexSource*, int, unsigned char, int);
typedef void (*DrawIndexedFn)(void*, int, int, int, int, int, int, void*, int);
typedef void* (*NewVertexBufferFn)(void*, unsigned char, int, int);
typedef void (*DestroyDeviceFn)(void*);
typedef void* (*NewTextureFn)(void*, int, int, int, int, unsigned char);
typedef void (*DropTextureFn)(void*, void*);
typedef void (*UseTextureFn)(void*, int, void*, void*);
typedef void (*SetBlendFn)(void*, int*);
typedef void (*SetClipFn)(void*, RECT*);        // left, top, width, height
struct ViewArea { int x, y, w, h; float nearest, farthest; };
typedef void (*SetViewFn)(void*, ViewArea*);
struct DrawTarget { BYTE type; int width, height, levels, samples; void* texture; void* buffer; };
typedef void (*SetTargetsFn)(void*, DrawTarget*, int, void*, int, unsigned char);
struct Sampling { int filter, acrossX, acrossY, acrossZ; float bias; int anisotropy, level; };

static SetVertexDataFn g_setVertexData;
static BindVerticesFn g_bindVertices;
static DrawIndexedFn g_drawIndexed;
static DestroyDeviceFn g_destroyDevice;
static NewVertexBufferFn g_newVertexBuffer;
static NewTextureFn g_newTexture;
static DropTextureFn g_dropTexture;
static UseTextureFn g_useTexture;
static SetBlendFn g_setBlend;
static SetClipFn g_setClip;
static SetViewFn g_setView;
static SetTargetsFn g_setTargets;
static RECT g_clip;                              // the clip in use

struct TextureSize { int w, h; };
static std::unordered_map<void*, TextureSize> g_textures;
static SRWLOCK g_textureLock = SRWLOCK_INIT;    // pictures can be loaded on another thread
static void* g_texture;
static Sampling g_sampling;
static ViewArea g_view;
static bool g_viewKnown;                         // the scenery uses the drawing area too
static DrawTarget g_targets[4];                  // what the game is drawing to, none for the window
static int g_targetCount;
static void* g_depth;
static int g_depthFormat;
struct BlendState { int part[12]; };             // [0] and [1] are the source and destination colour
static BlendState g_blend;

struct WideSprite { int index; Sprite sprite; };
static const int BatchSprites = 2048;
static const int SideSprites = 1024;
static std::vector<WideSprite> g_wide;
static void* g_spriteBuffer;
static VertexSource g_source;
static int g_sourceCount;
static void* g_sideBuffer;
static void* g_sideDevice;
static int g_sideNext;

static bool CoversWidth(const Sprite& s)
{
    const SpriteCorner& a = s.corner[0];
    const SpriteCorner& b = s.corner[1];
    const SpriteCorner& c = s.corner[2];
    if (fabsf(a.y - b.y) > 0.5f || fabsf(a.x - c.x) > 0.5f || b.x <= a.x || c.y <= a.y) return false;
    return a.x <= g_area.x + 2 && b.x >= g_area.x + g_area.w - 2;
}

// The people on the title screen, one 2005x1400 cut-out that is taller than the screen.
static bool TitleArt(const Sprite& s)
{
    float width = s.corner[1].x - s.corner[0].x, height = s.corner[2].y - s.corner[0].y;
    return height > g_area.h * 1.2f && height < g_area.h * 1.45f && fabsf(width / height - 2005.0f / 1400.0f) < 0.005f;
}

// The cut-out starts a little left of a 16:9 screen, so its straight edge shows on a wider one. Start it
// behind the dark menu strip instead.
static void TrimTitleArt(Sprite& s)
{
    float from = g_area.x + 94.0f * g_area.w / 1920.0f;
    float left = s.corner[0].x, right = s.corner[1].x;
    if (g_target.w <= g_area.w + 1.5f || left >= from) return;
    float part = min((from - left) / (right - left), 1.0f);
    for (int i = 0; i < 4; i += 2)
    {
        s.corner[i].x += (s.corner[i + 1].x - s.corner[i].x) * part;
        s.corner[i].u += (s.corner[i + 1].u - s.corner[i].u) * part;
    }
}

// Menus keep people and panels they aren't showing just outside a 16:9 screen. Tall pieces fade as
// they leave that area, so they don't appear at the sides.
static void HideParkedPiece(Sprite& s)
{
    float left = s.corner[0].x, right = left, top = s.corner[0].y, bottom = top;
    for (const SpriteCorner& corner : s.corner)
    {
        left = min(left, corner.x);
        right = max(right, corner.x);
        top = min(top, corner.y);
        bottom = max(bottom, corner.y);
    }
    if (g_target.w <= g_area.w + 1.5f || bottom - top < g_area.h * 0.4f || right <= left) return;
    float shown = (min(right, g_area.x + g_area.w) - max(left, g_area.x)) / (right - left);
    float strength = max(0.0f, min(shown / 0.3f, 1.0f));
    if (strength >= 1.0f) return;
    for (SpriteCorner& corner : s.corner)
    {
        BYTE* parts = (BYTE*)&corner.colour;
        for (int i = 0; i < 4; i++) parts[i] = (BYTE)(parts[i] * strength);
    }
}

// Dark strips behind menus run from the top to the bottom of a 16:9 screen. Take them to the window's
// own edges on a taller one.
static void StretchStrip(Sprite& s)
{
    if (g_target.h <= g_area.h + 1.5f || fabsf(s.corner[0].y - s.corner[1].y) > 0.5f
        || fabsf(s.corner[0].x - s.corner[2].x) > 0.5f || s.corner[1].x - s.corner[0].x > g_area.w * 0.5f
        || fabsf(s.corner[0].y - g_area.y) > 2 || fabsf(s.corner[2].y - g_area.y - g_area.h) > 2) return;
    s.corner[0].y = s.corner[1].y = 0;
    s.corner[2].y = s.corner[3].y = g_target.h;
}

static void SetVertexData(void* device, void* buffer, int offset, void* data, int count, int size, int stride, int options)
{
    const int bytes = sizeof(Sprite);
    if (size == 1 && stride == 1 && data && count > 0 && count % bytes == 0 && offset % bytes == 0
        && offset + count <= BatchSprites * bytes)
    {
        if (buffer != g_spriteBuffer || !offset || options == 1) g_wide.clear();
        g_spriteBuffer = buffer;
        if (OtherShape())
        {
            Sprite* sprites = (Sprite*)data;
            for (int i = 0; i < count / bytes; i++)
            {
                if (TitleArt(sprites[i])) TrimTitleArt(sprites[i]);
                else if (!CoversWidth(sprites[i]))
                {
                    HideParkedPiece(sprites[i]);
                    StretchStrip(sprites[i]);
                }
                else g_wide.push_back({ offset / bytes + i, sprites[i] });
            }
        }
    }
    g_setVertexData(device, buffer, offset, data, count, size, stride, options);
}

static void BindVertices(void* device, VertexSource* sources, int count, unsigned char updated, int baseVertex)
{
    g_sourceCount = count;
    if (count == 1 && sources) g_source = *sources;
    g_bindVertices(device, sources, count, updated, baseVertex);
}

static void Flip(Sprite& s, bool sideways)
{
    std::swap(s.corner[0].u, s.corner[sideways ? 1 : 2].u);
    std::swap(s.corner[0].v, s.corner[sideways ? 1 : 2].v);
    std::swap(s.corner[sideways ? 2 : 1].u, s.corner[3].u);
    std::swap(s.corner[sideways ? 2 : 1].v, s.corner[3].v);
}

static void Move(Sprite& s, float x, float y)
{
    for (SpriteCorner& corner : s.corner)
    {
        corner.x += x;
        corner.y += y;
    }
}

static void AddSides(const Sprite& s, std::vector<Sprite>& sides)
{
    float left = s.corner[0].x, right = s.corner[1].x, top = s.corner[0].y, bottom = s.corner[2].y;
    float width = right - left, height = bottom - top;
    size_t first = sides.size();
    for (int step = 1; step <= 8 && left - (step - 1) * width > 0.5f; step++)
    {
        Sprite copy = s;
        if (step & 1) Flip(copy, true);
        Move(copy, -step * width, 0);
        sides.push_back(copy);
    }
    for (int step = 1; step <= 8 && right + (step - 1) * width < g_target.w - 0.5f; step++)
    {
        Sprite copy = s;
        if (step & 1) Flip(copy, true);
        Move(copy, step * width, 0);
        sides.push_back(copy);
    }
    // Only a picture that reaches the top and bottom of the area is carried on above and below.
    if (top > g_area.y + 2 || bottom < g_area.y + g_area.h - 2) return;
    std::vector<Sprite> row(sides.begin() + first, sides.end());
    row.push_back(s);
    for (const Sprite& from : row)
    {
        if (top > 0.5f)
        {
            Sprite copy = from;
            Flip(copy, false);
            Move(copy, 0, -height);
            sides.push_back(copy);
        }
        if (bottom < g_target.h - 0.5f)
        {
            Sprite copy = from;
            Flip(copy, false);
            Move(copy, 0, height);
            sides.push_back(copy);
        }
    }
}

static unsigned Shade(unsigned colour, float light, float alpha, bool premultiplied)
{
    float rgb = light * (premultiplied ? alpha : 1.0f);
    unsigned result = (unsigned)((colour >> 24) * alpha + 0.5f) << 24;
    for (int shift = 0; shift < 24; shift += 8)
    {
        result |= (unsigned)(((colour >> shift) & 255) * rgb + 0.5f) << shift;
    }
    return result;
}

static bool DrawSprites(void* device, const Sprite* sprites, int count, int type, void* indices, int indexSize)
{
    if (g_sideDevice != device)
    {
        g_sideDevice = device;
        g_sideBuffer = g_newVertexBuffer(device, 1, 1, SideSprites * sizeof(Sprite));
        g_sideNext = 0;
    }
    if (!g_sideBuffer) return false;
    bool restart = !g_sideNext || g_sideNext + count > SideSprites;
    if (restart) g_sideNext = 0;
    g_setVertexData(device, g_sideBuffer, g_sideNext * sizeof(Sprite), (void*)sprites, count * sizeof(Sprite),
        1, 1, restart ? 1 : 2);
    VertexSource side = g_source;
    side.buffer = g_sideBuffer;
    g_bindVertices(device, &side, 1, 1, g_sideNext * 4);
    g_drawIndexed(device, type, g_sideNext * 4, 0, count * 4, 0, count * 2, indices, indexSize);
    g_sideNext += count;
    return true;
}

// The picture is made small in steps, then softened. Each step mixes four samples.
static const TextureSize SoftSizes[] = { { 480, 270 }, { 120, 68 }, { 120, 68 } };
static void* g_soft[3];
static void* g_softDevice;
static Sampling g_softSampling{ 0, 1, 1, 1, 0, 4, 0 };

static void* Soften(void* device, const Sprite& s, int type, void* indices, int indexSize)
{
    if (g_softDevice != device)
    {
        g_softDevice = device;
        for (int i = 0; i < 3; i++) g_soft[i] = g_newTexture(device, 0, SoftSizes[i].w, SoftSizes[i].h, 1, 1);
        Log("Small pictures for the blurred sides: %s", g_soft[0] && g_soft[1] && g_soft[2] ? "made" : "could not be made");
    }
    if (!g_soft[0] || !g_soft[1] || !g_soft[2] || !g_view.w) return nullptr;

    BlendState mix = g_blend;
    mix.part[0] = mix.part[3] = 0;
    mix.part[1] = mix.part[4] = 5;
    g_setBlend(device, mix.part);

    static const struct { int from, to; float reach; } steps[] =
        { { -1, 0, 1 }, { 0, 1, 1 }, { 1, 2, 0.5f }, { 2, 1, 1.5f }, { 1, 2, 2.5f } };
    for (auto& step : steps)
    {
        TextureSize size = SoftSizes[step.to];
        // The first two steps read the bigger picture, so their samples sit inside one small pixel.
        float reachX = (step.to == 2 || step.from == 2 ? step.reach : 0.25f) / size.w;
        float reachY = (step.to == 2 || step.from == 2 ? step.reach : 0.25f) / size.h;
        float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
        if (step.from < 0)
        {
            u0 = s.corner[0].u; v0 = s.corner[0].v;
            u1 = s.corner[3].u; v1 = s.corner[3].v;
        }
        Sprite copies[4];
        for (int copy = 0; copy < 4; copy++)
        {
            unsigned part = 255 / (copy + 1);
            for (int i = 0; i < 4; i++)
            {
                SpriteCorner& c = copies[copy].corner[i];
                c.x = i & 1 ? g_target.w : 0;
                c.y = i & 2 ? g_target.h : 0;
                c.z = 0;
                c.colour = part * 0x01010101u;
                c.u = u0 + (u1 - u0) * ((i & 1) + (copy & 1 ? reachX : -reachX));
                c.v = v0 + (v1 - v0) * ((i >> 1) + (copy & 2 ? reachY : -reachY));
            }
        }
        DrawTarget target{ 0, size.w, size.h, 1, 0, g_soft[step.to], nullptr };
        ViewArea view{ 0, 0, size.w, size.h, 0, 1 };
        RECT clip{ 0, 0, size.w, size.h };
        g_useTexture(device, 0, step.from < 0 ? g_texture : g_soft[step.from], &g_softSampling);
        g_setTargets(device, &target, 1, nullptr, 0, 0);
        g_setView(device, &view);
        g_setClip(device, &clip);
        DrawSprites(device, copies, 4, type, indices, indexSize);
    }

    g_setTargets(device, g_targetCount ? g_targets : nullptr, g_targetCount, g_depth, g_depthFormat, 1);
    g_setView(device, &g_view);
    g_setClip(device, &g_clip);
    g_setBlend(device, g_blend.part);
    return g_soft[2];
}

// Fills one strip with the softened picture turned over at the shared edge. The far edge is darker.
static void AddBlur(const Sprite& s, std::vector<Sprite>& sides, int side)
{
    const SpriteCorner& a = s.corner[0];
    const SpriteCorner& d = s.corner[3];
    float width = d.x - a.x, height = d.y - a.y;

    float x0 = a.x, x1 = d.x, y0 = a.y, y1 = d.y;
    if (side == 0) { x0 = 0; x1 = a.x; }
    if (side == 1) { x0 = d.x; x1 = g_target.w; }
    if (side == 2) { y0 = 0; y1 = a.y; }
    if (side == 3) { y0 = d.y; y1 = g_target.h; }
    Sprite piece = s;
    for (int i = 0; i < 4; i++)
    {
        SpriteCorner& c = piece.corner[i];
        c.x = i & 1 ? x1 : x0;
        c.y = i & 2 ? y1 : y0;
        float u = fabsf((c.x - (side == 1 ? d.x : a.x)) / width), v = fabsf((c.y - (side == 3 ? d.y : a.y)) / height);
        c.u = min(side == 1 ? 1 - u : u, 1.0f);
        c.v = min(side == 3 ? 1 - v : v, 1.0f);
        bool outer = side == 0 ? !(i & 1) : side == 1 ? (i & 1) != 0 : side == 2 ? !(i & 2) : (i & 2) != 0;
        c.colour = Shade(a.colour, outer ? 0.35f : 1.0f, 1.0f, g_blend.part[0] != 4);
    }
    sides.push_back(piece);
}

static bool Opaque() { return g_blend.part[0] == 0 && g_blend.part[1] == 1; }

// True for a finished picture or a video: a large image that fills the 16:9 area. The soft menu
// backdrops come from small images, and the bands behind menus are not as tall.
static bool FinishedPicture(const Sprite& s, TextureSize size)
{
    float height = s.corner[2].y - s.corner[0].y;
    float used = size.w * fabsf(s.corner[1].u - s.corner[0].u);
    bool mixes = (g_blend.part[0] == 0 || g_blend.part[0] == 4) && g_blend.part[1] == 5;
    return (mixes || Opaque()) && used >= 1000 && height >= g_area.h * 0.5f;
}

static void AddBeside(const Sprite& s, std::vector<Sprite>& sides, std::vector<Sprite>& blurred)
{
    TextureSize size{};
    AcquireSRWLockShared(&g_textureLock);
    auto known = g_textures.find(g_texture);
    if (known != g_textures.end()) size = known->second;
    ReleaseSRWLockShared(&g_textureLock);

    size_t before = sides.size() + blurred.size();
    bool blur = FinishedPicture(s, size);
    if (blur)
    {
        if (s.corner[0].x > 0.5f) AddBlur(s, blurred, 0);
        if (s.corner[1].x < g_target.w - 0.5f) AddBlur(s, blurred, 1);
        bool tall = s.corner[0].y <= g_area.y + 2 && s.corner[2].y >= g_area.y + g_area.h - 2;
        if (tall && s.corner[0].y > 0.5f) AddBlur(s, blurred, 2);
        if (tall && s.corner[2].y < g_target.h - 0.5f) AddBlur(s, blurred, 3);
    }
    else AddSides(s, sides);

    static std::set<std::pair<int, int>> seen;
    if (sides.size() + blurred.size() > before && seen.size() < 60 && seen.insert({ size.w * 2 + blur, size.h }).second)
    {
        Log("Picture from a %dx%d image at %.0f,%.0f to %.0f,%.0f carried on past the 16:9 area: %s (blend %d,%d)",
            size.w, size.h, s.corner[0].x, s.corner[0].y, s.corner[3].x, s.corner[3].y,
            blur ? "blurred" : "mirrored", g_blend.part[0], g_blend.part[1]);
    }
}

static void DrawIndexed(void* device, int type, int baseVertex, int minVertex, int vertices, int startIndex,
    int primitives, void* indices, int indexSize)
{
    if (!g_wide.empty() && type == 0 && !startIndex && g_sourceCount == 1 && g_source.buffer == g_spriteBuffer
        && g_source.stride == sizeof(SpriteCorner) && vertices == primitives * 2 && baseVertex % 4 == 0)
    {
        int from = baseVertex / 4, to = from + primitives / 2;
        static std::vector<Sprite> sides, blurred;
        sides.clear();
        bool drawn = false;
        for (const WideSprite& wide : g_wide)
        {
            if (wide.index < from || wide.index >= to) continue;
            blurred.clear();
            AddBeside(wide.sprite, sides, blurred);
            if (blurred.empty()) continue;
            drawn = true;
            if (void* soft = Soften(device, wide.sprite, type, indices, indexSize))
            {
                g_useTexture(device, 0, soft, &g_softSampling);
                DrawSprites(device, blurred.data(), (int)blurred.size(), type, indices, indexSize);
            }
            g_useTexture(device, 0, g_texture, &g_sampling);
        }
        int count = (int)min(sides.size(), (size_t)SideSprites);
        if (count) drawn |= DrawSprites(device, sides.data(), count, type, indices, indexSize);
        if (drawn) g_bindVertices(device, &g_source, 1, 1, baseVertex);
    }
    g_drawIndexed(device, type, baseVertex, minVertex, vertices, startIndex, primitives, indices, indexSize);
}

static void* NewTexture(void* device, int format, int width, int height, int levels, unsigned char target)
{
    void* texture = g_newTexture(device, format, width, height, levels, target);
    AcquireSRWLockExclusive(&g_textureLock);
    g_textures[texture] = { width, height };
    ReleaseSRWLockExclusive(&g_textureLock);
    return texture;
}

static void DropTexture(void* device, void* texture)
{
    AcquireSRWLockExclusive(&g_textureLock);
    g_textures.erase(texture);
    ReleaseSRWLockExclusive(&g_textureLock);
    g_dropTexture(device, texture);
}

static void UseTexture(void* device, int slot, void* texture, void* sampler)
{
    if (slot == 0)
    {
        g_texture = texture;
        if (sampler) g_sampling = *(Sampling*)sampler;
    }
    g_useTexture(device, slot, texture, sampler);
}

static void SetBlend(void* device, int* state)
{
    if (state) memcpy(&g_blend, state, sizeof(g_blend));
    g_setBlend(device, state);
}

static void SetView(void* device, ViewArea* view)
{
    if (view) g_view = *view;
    g_setView(device, view);
}

static void SetTargets(void* device, DrawTarget* targets, int count, void* depth, int depthFormat, unsigned char keep)
{
    g_targetCount = targets ? min(max(count, 0), 4) : 0;
    if (g_targetCount) memcpy(g_targets, targets, g_targetCount * sizeof(DrawTarget));
    g_depth = depth;
    g_depthFormat = depthFormat;
    g_setTargets(device, targets, count, depth, depthFormat, keep);
}

// Full-size menus are cut off at the edge of the 16:9 area. Open that up and leave smaller clips alone.
static void SetClip(void* device, RECT* clip)
{
    if (clip) g_clip = *clip;
    if (!clip || !OtherShape())
    {
        g_setClip(device, clip);
        return;
    }
    RECT open = *clip;
    if (clip->left > 0 && clip->left <= g_area.x + 2 && clip->left + clip->right >= g_area.x + g_area.w - 2)
    {
        open.left = 0;
        open.right = (LONG)g_target.w;
    }
    if (clip->top > 0 && clip->top <= g_area.y + 2 && clip->top + clip->bottom >= g_area.y + g_area.h - 2)
    {
        open.top = 0;
        open.bottom = (LONG)g_target.h;
    }
    static bool logged;
    if (!logged && memcmp(&open, clip, sizeof(open)))
    {
        logged = true;
        Log("Menu clip %ld,%ld %ldx%ld opened to %ld,%ld %ldx%ld", clip->left, clip->top, clip->right, clip->bottom,
            open.left, open.top, open.right, open.bottom);
    }
    g_clip = open;
    g_setClip(device, &open);
}

static void DestroyDevice(void* device)
{
    if (device == g_sideDevice) g_sideDevice = nullptr;
    if (device == g_softDevice) g_softDevice = nullptr;
    g_targetCount = 0;
    g_depth = nullptr;
    g_wide.clear();
    g_destroyDevice(device);
}

static void InstallBackdrops()
{
    HMODULE library = GetModuleHandleA("FNA3D.dll");
    Target set{ "FNA3D_SetVertexBufferData" }, bind{ "FNA3D_ApplyVertexBufferBindings" },
        draw{ "FNA3D_DrawIndexedPrimitives" }, destroy{ "FNA3D_DestroyDevice" },
        texture{ "FNA3D_CreateTexture2D" }, drop{ "FNA3D_AddDisposeTexture" }, use{ "FNA3D_VerifySampler" },
        blend{ "FNA3D_SetBlendState" }, clip{ "FNA3D_SetScissorRect" },
        view{ "FNA3D_SetViewport" }, targets{ "FNA3D_SetRenderTargets" };
    for (Target* target : { &set, &bind, &draw, &destroy, &texture, &drop, &use, &blend, &clip, &view, &targets })
    {
        target->at = library ? (BYTE*)GetProcAddress(library, target->name) : nullptr;
        target->matches = target->at ? 1 : 0;
    }
    g_newVertexBuffer = library ? (NewVertexBufferFn)GetProcAddress(library, "FNA3D_GenVertexBuffer") : nullptr;
    InstallFeature("Menus drawn past the 16:9 area", { Detour(clip, &SetClip, &g_setClip) });
    if (!g_setClip && library) g_setClip = (SetClipFn)GetProcAddress(library, "FNA3D_SetScissorRect");
    g_viewKnown = InstallFeature("Drawing area in use", { Detour(view, &SetView, &g_setView) });
    InstallFeature("Backgrounds beside the 16:9 area", {
        Require("FNA3D_GenVertexBuffer", g_newVertexBuffer != nullptr), Require("drawing area", g_viewKnown),
        Detour(destroy, &DestroyDevice, &g_destroyDevice),
        Detour(texture, &NewTexture, &g_newTexture),
        Detour(drop, &DropTexture, &g_dropTexture),
        Detour(use, &UseTexture, &g_useTexture),
        Detour(blend, &SetBlend, &g_setBlend),
        Detour(targets, &SetTargets, &g_setTargets),
        Detour(set, &SetVertexData, &g_setVertexData),
        Detour(bind, &BindVertices, &g_bindVertices),
        Detour(draw, &DrawIndexed, &g_drawIndexed) });
}
