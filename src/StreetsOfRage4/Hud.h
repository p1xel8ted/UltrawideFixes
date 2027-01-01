#pragma once
#include <atomic>

// The HUD is one 1920x1080 layout. A wider HUD moves its left and right groups out and leaves the
// middle alone, so nothing is stretched.

// Every HUD and menu piece passes here once its place on screen is known.
static Target PiecePlace{ "HUD piece position",
    "48 89 0E 48 8D 4E 08 F3 0F 10 01 F3 0F 10 49 04 48 8B 57 10 F3 0F 10 52 18 48 8D 57 50" };
static Target GroupType{ "HUD group type",
    "41 56 57 56 55 53 48 83 EC 20 48 8B F2 48 85 C9 74 0E 48 8D 15 ? ? ? ? 48 39 11 74 02 33 C9 48 85 C9 75 04 33 FF EB 04 48 8B 79 58" };
static Target PlayerRow{ "player bars in a row",
    "E8 ? ? ? ? 0F 28 C6 F3 0F 59 46 08 F3 0F 58 06 F3 0F 11 06 FF C3 48 8B 47 18 39 58 08 7F" };
static Target PlayerArrow{ "arrows over the players",
    "E8 ? ? ? ? FF C3 48 8B 4F 18 39 59 08 0F 8F ? ? ? ? 0F 28 B4 24 A0 01 00 00" };

// Unused player slots on character select wait just outside a 16:9 screen.
static Target ParkedSlot{ "unused player slot",
    "48 FF E0 F3 0F 10 05 ? ? ? ? 48 83 C4 28 5B 5D 5E 5F C3" };

static std::atomic<float> g_hudAspect{ NativeAspect };      // 0 = the full window
static BYTE* g_groupType;
static BYTE* g_rowReturn;
static BYTE* g_arrowReturn;
static const float* g_parkedPlace;
static std::atomic<float> g_hudMoved{ -1 };

static BYTE* Parent(BYTE* piece) { return *(BYTE**)(piece + 0x18); }

static bool Named(BYTE* piece, const wchar_t* start)
{
    BYTE* text = *(BYTE**)(*(BYTE**)(piece + 0x10) + 8);
    int length = (int)wcslen(start);
    return text && *(int*)(text + 8) >= length && wmemcmp((wchar_t*)(text + 12), start, length) == 0;
}

// The main HUD is the only layout that starts with the online delay.
static bool IsHud(BYTE* group)
{
    if (!group || *(BYTE**)group != g_groupType) return false;
    BYTE* pieces = *(BYTE**)(group + 0x58);
    if (!pieces || *(int*)(pieces + 8) < 1) return false;
    BYTE* first = *(BYTE**)(pieces + 0x10);
    return first && Named(first, L"ping_text");
}

static float HudMove()
{
    float aspect = g_hudAspect;
    float width = aspect > 0 ? g_target.h * aspect : g_target.w;
    if (width > g_target.w) width = g_target.w;
    float move = (width - g_area.w) * 0.5f;
    return move > 1.0f ? move : 0;
}

static void OnPiecePlace(safetyhook::Context& ctx)
{
    if (!OtherShape()) return;
    BYTE* piece = (BYTE*)ctx.rdi;
    float* place = (float*)ctx.rsi;
    BYTE* from = *(BYTE**)(ctx.rsp + 0x188);

    // These are worked out from the corner of the picture instead of the corner of the 16:9 area.
    if (from == g_arrowReturn)
    {
        place[0] += g_area.x;
        place[1] += g_area.y;
        return;
    }
    float move = HudMove();
    if (move == 0)
    {
        g_hudMoved = 0.0f;
        return;
    }
    if (from == g_rowReturn)
    {
        // The row's own code still has its player number in rbx and its list in the saved rdi.
        BYTE* row = *(BYTE**)(ctx.rsp + 0x158);
        if (!IsHud(Parent(*(BYTE**)(row + 0x10)))) return;
        int last = *(int*)(*(BYTE**)(row + 0x18) + 8) - 1;
        place[0] += last > 0 ? move * (2.0f * (int)ctx.rbx / last - 1.0f) : -move;
        g_hudMoved = move;
        return;
    }
    BYTE* group = Parent(piece);
    if (!group) return;
    if (IsHud(group))
    {
        float x = *(float*)(*(BYTE**)(piece + 0x10) + 0x20);
        float y = *(float*)(*(BYTE**)(piece + 0x10) + 0x24);
        if (x > 1600.0f) place[0] += move;
        else if (x < 200.0f && y > 1.0f && !Named(piece, L"Player ")) place[0] -= move;
    }
    // The best combo sits under the first player's bar.
    else if (Named(group, L"Player HUD") && IsHud(Parent(group))) place[0] -= move;
}

static void OnParkedSlot(safetyhook::Context& ctx)
{
    if (!OtherShape()) return;
    // Load the game's own value here and carry on after the instruction that does.
    ctx.xmm0.f32[0] = *g_parkedPlace + (g_target.w - g_area.w) * 0.5f * 1920.0f / g_area.w;
    ctx.rip = (uintptr_t)(ParkedSlot.at + 11);
}

static void ReadHudWidth(const char* ini)
{
    static float last = -1;
    char text[32];
    GetPrivateProfileStringA("Display", "HUDAspect", "16:9", text, sizeof(text), ini);
    float w = 0, h = 0, aspect = NativeAspect;
    if (_stricmp(text, "Auto") == 0) aspect = 0;
    else if (sscanf_s(text, "%f:%f", &w, &h) == 2 && h > 0 && w / h >= NativeAspect - 0.01f && w / h < 20.0f) aspect = w / h;
    else Log("HUDAspect=%s is not Auto or a shape of 16:9 or wider, using 16:9", text);
    if (aspect != last) Log("HUD width: %s", aspect == 0 ? "Auto, the full window" : text);
    last = aspect;
    g_hudAspect = aspect;
}

static void ReportHud()
{
    static float last = -1;
    float move = g_hudMoved;
    if (move < 0 || move == last) return;
    last = move;
    if (move == 0) Log("HUD kept in the 16:9 area of the %.0fx%.0f window", g_target.w, g_target.h);
    else Log("HUD side groups moved out by %.0f pixels in the %.0fx%.0f window", move, g_target.w, g_target.h);
}

static NativeMidHook g_piecePlace, g_parkedSlot;

static void InstallHud()
{
    g_groupType = AddressIn(GroupType, 21, 8);
    if (Found(PlayerRow)) g_rowReturn = PlayerRow.at + 5;
    if (Found(PlayerArrow)) g_arrowReturn = PlayerArrow.at + 5;
    NativeMidChange place{ g_piecePlace, PiecePlace, 3, OnPiecePlace };
    InstallFeature("HUD width", {
        Require("group type", g_groupType != nullptr), Require("player bars", g_rowReturn != nullptr),
        Require("player arrows", g_arrowReturn != nullptr), Inside(place) });

    // Read before the hook goes in, since it replaces the instruction that holds this address.
    g_parkedPlace = (const float*)AddressIn(ParkedSlot, 7, 4);
    NativeMidChange parked{ g_parkedSlot, ParkedSlot, 3, OnParkedSlot };
    InstallFeature("Unused player slots off screen", { Require("place of an unused slot", g_parkedPlace != nullptr), Inside(parked) });
}
