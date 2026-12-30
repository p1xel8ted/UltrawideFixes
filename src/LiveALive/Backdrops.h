#pragma once

// Menu backdrops are drawn for a 1920x1080 page. These stretch them to the edges of the screen
// and leave the text and buttons where they are.

// Which way a picture grows. Up and Left keep the opposite edge where the game put it.
// Unclip stops a panel cutting its contents off. Its width is the clipping mode the game uses.
enum class Grow : BYTE { None, Both, Left, Right, Up, Down, Sheet, Unclip };
struct Piece { const char* path; const char* type; Grow x; float width; Grow y; float height; };

// A digit is a child's position in its panel. A colon steps into another menu's own tree.
static const Piece pausePieces[] =
{
    { ":.0", "SizeBox", Grow::Unclip, 1 },
    { ":.0.0.0.1:.0", "SizeBox", Grow::Unclip, 1 },
    { ":.0.0.0.4:.0", "SizeBox", Grow::Unclip, 1 },
    { ":.0.0.0.4:.0.0.1", "CanvasPanel", Grow::Unclip, 3 },
    { ":.0.0.0.2.0:.0.0", "Overlay", Grow::Unclip, 1 },
    // Main menu
    { ":.0.0.0.1:.0.0.0.0", "RICRetainerBox", Grow::Left, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1:.0.0.0.1", "RICRetainerBox", Grow::Left, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1:.0.0.0.2", "RICRetainerBox", Grow::Left, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1:.0.0.0.3", "RICRetainerBox", Grow::Left, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1:.0.0.3.0", "RICRetainerBox", Grow::Left, 1440, Grow::Both, 1080 },
    // Equipment
    { ":.0.0.0.2.0:.0.0.0", "RICRetainerBox", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.2.0:.0.2", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.2.0:.0.3", "RICImage", Grow::Both, 1920, Grow::Down, 400 },
    { ":.0.0.0.2.0:.0.4", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 500 },
    // Inventory
    { ":.0.0.0.2.1:.0", "BackgroundBlur", Grow::Both, 1920, Grow::Up, 565 },
    { ":.0.0.0.2.1:.1.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.0.2.1:.1.1.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    // Abilities
    { ":.0.0.0.2.2:.0", "BackgroundBlur", Grow::Both, 1920, Grow::Up, 620 },
    { ":.0.0.0.2.2:.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.0.0.0.2.2:.1.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.0.2.2:.1.1.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    // Formation
    { ":.0.0.0.2.3:.0", "BackgroundBlur", Grow::Both, 1920, Grow::Up, 700 },
    { ":.0.0.0.2.3:.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 400 },
    { ":.0.0.0.2.3:.1.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.0.2.3:.1.1.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    // Settings
    { ":.0.0.0.2.4:.0.0.1.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.0.2.4:.0.0.1.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.0.0.0.4:.0.0.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.4:.0.0.1.0.0", "RICImage", Grow::Both, 1920, Grow::Down, 971 },
    { ":.0.0.0.4:.0.0.1.0.1", "RICImage", Grow::Both, 1920 },
    // Title and bottom bars
    { ":.0.0.0.3:.0.0", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.0.3:.0.1", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.0.5:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.0.6:.0.1.0", "RICImage", Grow::Right, 260 },
};
static const Piece savePieces[] =
{
    { ":.0.0.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.0.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.1.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.1.1.0", "RICImage", Grow::Left, 900, Grow::Up, 110 },
    { ":.0.0.1.2", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 556 },
    { ":.0.0.1.3:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.1.4:.0.1.0", "RICImage", Grow::Right, 260 },
};
static const Piece loadingPieces[] =
{
    { ":.0.0.2", "Overlay", Grow::Unclip, 1 },
    { ":.0.0.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.2.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.2.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.0.0.6", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    // Tip title
    { ":.0.0.5.0.0", "RICImage", Grow::Left, 1400 },
};

static const Piece jukeboxPieces[] =
{
    { ":.0.0.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.0.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.1.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1.1.1.0", "RICImage", Grow::Left, 900, Grow::Up, 110 },
    { ":.0.0.1.2.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.1.2.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.0.0.2:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.3:.0.1.0", "RICImage", Grow::Right, 260 },
};
static const Piece titleSettingsPieces[] =
{
    { ":.0.0.0", "CanvasPanel", Grow::Unclip, 3 },
    { ":.0.0.0.1", "Overlay", Grow::Unclip, 3 },
    { ":.0.0.0.4:.0", "SizeBox", Grow::Unclip, 1 },
    { ":.0.0.0.4:.0.0.1", "CanvasPanel", Grow::Unclip, 3 },
    { ":.0.0.0.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1.0.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.1.0.1.0", "RICImage", Grow::Left, 900, Grow::Up, 110 },
    { ":.0.0.0.2.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.0.0.0.2.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.0.0.0.4:.0.0.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.0.4:.0.0.1.0.0", "RICImage", Grow::Both, 1920, Grow::Down, 971 },
    { ":.0.0.0.4:.0.0.1.0.1", "RICImage", Grow::Both, 1920 },
    { ":.0.0.0.5:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.0.6:.0.1.0", "RICImage", Grow::Right, 260 },
};
static const Piece namePieces[] =
{
    { ":.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.1", "RICImage", Grow::Both, 3000 },
    { ":.2", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.3.0", "RICImage", Grow::Both, 1920, Grow::Down, 470 },
    { ":.3.1", "RICImage", Grow::Both, 1920, Grow::Down, 450 },
    { ":.4.0", "RICImage", Grow::Left, 883 },
    { ":.7:.0.1.0", "RICImage", Grow::Right, 260 },
};
static const Piece fadePieces[] =
{
    { ":.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
};
static const Piece cardPieces[] =
{
    { ":.0.0.0", "RICImage", Grow::Both, 1920, Grow::Both, 1080 },
    { ":.0.0.1", "RICImage", Grow::Both, 1920, Grow::Both, 600 },
};
static const Piece promptPieces[] =
{
    { ":.0", "BackgroundBlur", Grow::Both, 1920, Grow::Both, 1080 },
};
// The white sheet, once in the menu and once on a plane behind the characters.
static const Piece sheetPieces[] =
{
    { ":.0.0.0.0", "RICImage", Grow::Sheet, 2600, Grow::Sheet, 1100 },
    { ":.0.0.0.2", "RICImage", Grow::Sheet, 2600, Grow::Sheet, 1100 },
};

static BYTE* Step(BYTE* widget, const char* path)
{
    for (; widget && *path; ++path)
    {
        const BYTE* type = *reinterpret_cast<BYTE**>(widget + 16);
        if (*path == ':')
        {
            if (!NameStarts(type, "WB_")) return nullptr;
            widget = reinterpret_cast<BYTE*(*)(BYTE*)>(rootWidget.at)(widget);
        }
        else if (*path != '.')
        {
            if (!Named(type, "CanvasPanel") && !Named(type, "Overlay") && !Named(type, "SizeBox") &&
                !Named(type, "ScaleBox")) return nullptr;
            widget = reinterpret_cast<BYTE*(*)(BYTE*, int)>(childAt.at)(widget, *path - '0');
        }
    }
    return widget;
}

// Menu animations write these values too. Anything we did not write ourselves is the game's own.
static float Keep(float& game, float& written, float current)
{
    if (current != written) game = current;
    return game;
}
struct Stretched { int index; unsigned used; float game[4], written[4]; };
static thread_local Stretched stretched[128];
static thread_local int stretchedCount;
static thread_local unsigned stretchedUse;

static bool Stretch(BYTE* widget, float scaleX, float scaleY, float pivotX, float pivotY)
{
    const int index = *reinterpret_cast<int*>(widget + 12);
    Stretched* kept = nullptr;
    for (int i = 0; i < stretchedCount && !kept; ++i)
    {
        if (stretched[i].index == index) kept = &stretched[i];
    }
    const float current[4] = { *reinterpret_cast<float*>(widget + 0x98), *reinterpret_cast<float*>(widget + 0x9c),
        *reinterpret_cast<float*>(widget + 0xac), *reinterpret_cast<float*>(widget + 0xb0) };
    if (!kept)
    {
        if (scaleX == 1 && scaleY == 1) return true;
        // Pieces on live menus are looked up every frame, so the oldest one belongs to a menu that is gone.
        if (stretchedCount < _countof(stretched)) { kept = &stretched[stretchedCount++]; }
        else
        {
            kept = stretched;
            for (Stretched& each : stretched)
            {
                if (each.used < kept->used) kept = &each;
            }
        }
        kept->index = index;
        memcpy(kept->game, current, sizeof(current));
        memcpy(kept->written, current, sizeof(current));
    }
    kept->used = ++stretchedUse;
    float next[4];
    for (int i = 0; i < 4; ++i) next[i] = Keep(kept->game[i], kept->written[i], current[i]);
    next[0] *= scaleX;
    next[1] *= scaleY;
    if (scaleX != 1) next[2] = pivotX;
    if (scaleY != 1) next[3] = pivotY;
    memcpy(kept->written, next, sizeof(next));
    if (next[2] != current[2] || next[3] != current[3])
        reinterpret_cast<void(*)(BYTE*, Translation)>(setPivot.at)(widget, { next[2], next[3] });
    if (next[0] != current[0] || next[1] != current[1])
    {
        *reinterpret_cast<Translation*>(widget + 0x98) = { next[0], next[1] };
        // Setting the offset also hands the new scale to the drawn widget.
        reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(widget, *reinterpret_cast<Translation*>(widget + 0x90));
    }
    return true;
}

static int Spread(BYTE* menu, const Piece* pieces, int count, float side, float rise)
{
    int found = 0;
    for (int i = 0; i < count; ++i)
    {
        const Piece& piece = pieces[i];
        BYTE* widget = Step(menu, piece.path);
        if (!widget || !NameStarts(*reinterpret_cast<BYTE**>(widget + 16), piece.type)) continue;
        ++found;
        if (piece.x == Grow::Unclip)
        {
            const BYTE clip = side > 0 || rise > 0 ? 0 : BYTE(piece.width);
            if (widget[0xc2] != clip) reinterpret_cast<void(*)(BYTE*, BYTE)>(setClipping.at)(widget, clip);
            continue;
        }
        // Slanted ends need up to 260 more to clear the corner. Taller sheets lean further out too.
        const float slant = min(side, 260.f);
        float sx = 1, sy = 1, px = .5f, py = .5f;
        if (piece.x == Grow::Both) sx += (2 * side + rise) / piece.width;
        else if (piece.x == Grow::Left || piece.x == Grow::Right)
        {
            sx += (side + slant) / piece.width;
            px = piece.x == Grow::Left ? 1.f : 0.f;
        }
        if (piece.y == Grow::Both) sy += 2 * rise / piece.height;
        else if (piece.y == Grow::Up || piece.y == Grow::Down)
        {
            sy += rise / piece.height;
            py = piece.y == Grow::Up ? 1.f : 0.f;
        }
        if (piece.x == Grow::Sheet)
        {
            // The main menu shows the sheet's slanted right edge, so only its left side grows there.
            // The other pages slide the panel 900 or more to the right, and then both sides grow.
            const BYTE* panel = Step(menu, ":.0.0");
            if (!panel) continue;
            const auto& offset = *reinterpret_cast<const Translation*>(panel + 0x90);
            sx += 2 * (side + rise) / piece.width;
            sy += 2 * rise / piece.height;
            px = 1 - .5f * max(0.f, min(1.f, offset.x / 900));
            // Pages that lower the sheet show its top edge.
            py = .5f - .5f * max(0.f, min(1.f, offset.y / 500));
        }
        Stretch(widget, sx, sy, px, py);
    }
    return found;
}

static thread_local int pauseIndex = -1, saveIndex = -1, loadIndex = -1, titleIndex = -1, titleSettingsIndex = -1;

// side and rise are how far the screen reaches past the 1920x1080 page on each side.
static void SpreadMenus(float side, float rise)
{
    if (!Found(rootWidget) || !Found(childAt) || !Found(translate) || !Found(setPivot) || !Found(setClipping)) return;
    static thread_local float lastSide = 0, lastRise = 0;
    static thread_local BYTE* last[17]{};
    const bool changed = side != lastSide || rise != lastRise;
    const struct { BYTE* panel; const char* label; const Piece* pieces; int count; } menus[] =
    {
        { LivePanel(pauseIndex, "WB_Menu_Root_C"), "Pause menu", pausePieces, _countof(pausePieces) },
        { LivePanel(saveIndex, "WB_Save_Root_C"), "Save", savePieces, _countof(savePieces) },
        { LivePanel(loadIndex, "WB_Load_Root_C"), "Load", savePieces, _countof(savePieces) },
        { LivePanel(titleSettingsIndex, "WB_Title_OptionMenu_C"), "Title settings", titleSettingsPieces, _countof(titleSettingsPieces) },
        { LivePanel(nameIndex, "WB_EnterName_PC_C"), "Name entry", namePieces, _countof(namePieces) },
        { LivePanel(fadeIndex, "WB_Fade_C"), "Fade", fadePieces, _countof(fadePieces) },
        { LivePanel(skipFadeIndex, "WB_EventSkipFade_C"), "Scene skip fade", fadePieces, _countof(fadePieces) },
        { LivePanel(yesNoIndex, "WB_YesNoDialogMenu_C"), "Yes or no prompt", promptPieces, _countof(promptPieces) },
        { LivePanel(confirmIndex, "WB_ConfirmDialogMenu_C"), "Confirm prompt", promptPieces, _countof(promptPieces) },
        { LivePanel(cardIndex, "WB_ScenarioTitle_C"), "Chapter title card", cardPieces, _countof(cardPieces) },
        { LivePanel(jukeboxIndex, "WB_SoundRoom_Root_C"), "Jukebox", jukeboxPieces, _countof(jukeboxPieces) },
        // The demo save import page is laid out like Save.
        { LivePanel(importIndex, "WB_TrialData_Root_C"), "Demo save import", savePieces, _countof(savePieces) },
        { LivePanel(loadingIndex, "WB_LoadingDialogMenu_C"), "Loading box", promptPieces, _countof(promptPieces) },
        { LivePanel(systemLoadingIndex, "WB_SystemLoadingDialogMenu_C"), "System loading box", promptPieces, _countof(promptPieces) },
        { LivePanel(savingIndex, "WB_SavingDialogMenu_C"), "Saving box", promptPieces, _countof(promptPieces) },
        { LivePanel(migratingIndex, "WB_MigratingDialogMenu_C"), "Save transfer box", promptPieces, _countof(promptPieces) },
        { LivePanel(loadScreenIndex, "WB_Loading_C"), "Loading screen", loadingPieces, _countof(loadingPieces) },
    };
    for (int i = 0; i < _countof(menus); ++i)
    {
        BYTE* panel = menus[i].panel;
        if (!panel) continue;
        int found = Spread(panel, menus[i].pieces, menus[i].count, side, rise), total = menus[i].count;
        if (!i)
        {
            total += _countof(sheetPieces);
            if (BYTE* sheet = Step(panel, ":.0.0.0.0")) found += Spread(sheet, sheetPieces, _countof(sheetPieces), side, rise);
        }
        if (changed || last[i] != panel)
            Log("%s backdrops: %d of %d pieces found, 1920x1080 page extended by %.0f each side and %.0f above and below.",
                menus[i].label, found, total, side, rise);
        last[i] = panel;
    }
    lastSide = side;
    lastRise = rise;
}

// The title and its settings are placed from the top left of a 1920x1080 page.
// Move them to the middle when that page is the whole screen.
static void CentreTitle(float side, float rise)
{
    if (!Found(translate)) return;
    for (BYTE* page : { LivePanel(titleIndex, "WB_Title_C"), LivePanel(titleSettingsIndex, "WB_Title_OptionMenu_C") })
    {
        if (!page) continue;
        const Translation before = *reinterpret_cast<const Translation*>(page + 0x90);
        if (before.x == side && before.y == rise) continue;
        reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(page, { side, rise });
        Log("Title page moved from %.0f,%.0f to %.0f,%.0f.", before.x, before.y, side, rise);
    }
}

// The pause menu's 3D camera has the sheet on a plane that takes its size from the page.
static void SpreadPlane(BYTE* camera, float side, float rise)
{
    if (!Found(rootWidget) || !Found(childAt) || !Found(translate) || !Found(setPivot) ||
        !Named(*reinterpret_cast<BYTE**>(camera + 16), "BP_MainMenuCamera_C")) return;
    BYTE* plane = *reinterpret_cast<BYTE**>(camera + 0x278);
    BYTE* sheet = *reinterpret_cast<BYTE**>(camera + 0x288);
    if (!plane || !sheet || !Named(*reinterpret_cast<BYTE**>(plane + 16), "WidgetComponent") ||
        !Named(*reinterpret_cast<BYTE**>(sheet + 16), "WB_Menu_BG_C")) return;
    struct Size { int x, y; };
    Size& size = *reinterpret_cast<Size*>(plane + 0x488);
    BYTE& automatic = plane[0x4a8];
    // A little spare hides the plane's own border, which shows at the left of the screen even at 16:9.
    const Size next = { 1920 + 2 * int(side + 80), 1080 + 2 * int(rise + 20) };
    const int found = Spread(sheet, sheetPieces, _countof(sheetPieces), side, rise);
    if (!automatic && size.x == next.x && size.y == next.y) return;
    Log("Menu plane %dx%d%s to %dx%d, %d of %d sheets found.", size.x, size.y, automatic ? " automatic" : "",
        next.x, next.y, found, int(_countof(sheetPieces)));
    size = next;
    automatic = false;
}

// The battle and circle wipes are drawn for a 16:9 page. Enlarge them evenly around their own
// centre until they cover the screen, so the shapes keep their proportions.
static thread_local float wipeScale = 1, circleGoal = -1;

static void CoverScreen(BYTE* wipe, int imageAt, int centreAt, float side, float rise, const char* label)
{
    if (!wipe || !Found(rootWidget) || !Found(content) || !Found(setPivot) || !Found(translate)) return;
    BYTE* image = *reinterpret_cast<BYTE**>(wipe + imageAt);
    BYTE* values = *reinterpret_cast<BYTE**>(wipe + 0x278);
    BYTE* page = reinterpret_cast<BYTE*(*)(BYTE*)>(rootWidget.at)(wipe);
    if (!image || !values || !page || !Named(*reinterpret_cast<BYTE**>(image + 16), "Image") ||
        !Named(*reinterpret_cast<BYTE**>(page + 16), "ScaleBox")) return;
    page = reinterpret_cast<BYTE*(*)(BYTE*)>(content.at)(page);
    if (!page || !Named(*reinterpret_cast<BYTE**>(page + 16), "SizeBox")) return;
    Translation centre = *reinterpret_cast<Translation*>(values + centreAt);
    // The game leaves this at zero until it has placed the wipe.
    if (!(centre.x > 0 || centre.y > 0)) centre = { .5f, .5f };
    centre = { min(1.f, max(0.f, centre.x)), min(1.f, max(0.f, centre.y)) };
    const float scale = 1 + max(side / 960, rise / 540);
    const float before = *reinterpret_cast<float*>(image + 0x98);
    Stretch(image, scale, scale, centre.x, centre.y);
    const float after = *reinterpret_cast<float*>(image + 0x98);
    if (after != before) Log("%s scaled from %.2f to %.2f to cover the screen.", label, before, after);
    const Translation move = { (centre.x - .5f) * 2 * side, (centre.y - .5f) * 2 * rise };
    const Translation now = *reinterpret_cast<Translation*>(page + 0x90);
    if (move.x == now.x && move.y == now.y) return;
    reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(page, move);
}

// Divide the size of a held circle by the same amount, so it opens as far as it does at 16:9.
// A fully open circle keeps its size and clears the whole screen.
static void FitCircle(BYTE* wipe)
{
    float& goal = *reinterpret_cast<float*>(wipe + 0x2a8);
    if (goal == circleGoal) return;
    const float asked = goal;
    if (goal > 0 && goal < 1) goal /= wipeScale;
    circleGoal = goal;
    if (goal != asked) Log("Circle wipe size %.3f changed to %.3f.", asked, goal);
}

// The clip mode of the layer that holds the player's widgets, found from a widget on it.
static BYTE* LayerClip(BYTE* widget)
{
    if (!widget) return nullptr;
    BYTE* drawn = *reinterpret_cast<BYTE**>(widget + 0xe8);
    BYTE* count = *reinterpret_cast<BYTE**>(widget + 0xf0);
    for (int i = 0; i < 2; ++i)
    {
        if (!drawn || !count || *reinterpret_cast<int*>(count + 8) <= 0) return nullptr;
        count = *reinterpret_cast<BYTE**>(drawn + 0x48);
        drawn = *reinterpret_cast<BYTE**>(drawn + 0x40);
    }
    if (!drawn || !count || *reinterpret_cast<int*>(count + 8) <= 0) return nullptr;
    BYTE* clip = drawn + 0x3c;
    return *clip == 3 || *clip == 0 ? clip : nullptr;
}

// Speech bubbles and name entry keep the player's layer at 16:9, which would cut wipes, fades and backdrops off
// at the sides. Only that layer clips, so only close what was opened here.
static void OpenLayer(bool open)
{
    static thread_local BYTE* opened;
    for (BYTE* widget : { LivePanel(circleIndex, "WB_CircleWipe_C"), LivePanel(encounterIndex, "WB_Encount_C"),
        LivePanel(fieldIndex, "WB_FieldMainWidget_C"), LivePanel(battleIndex, "WB_BattleMain_C"),
        LivePanel(nameIndex, "WB_EnterName_PC_C"), LivePanel(fadeIndex, "WB_Fade_C"),
        LivePanel(skipFadeIndex, "WB_EventSkipFade_C") })
    {
        BYTE* clip = OnScreen(widget) ? LayerClip(widget) : nullptr;
        if (!clip || (open ? *clip != 3 : clip != opened || *clip)) continue;
        *clip = open ? 0 : 3;
        opened = open ? clip : nullptr;
        Log(open ? "Interface edges opened for a full-screen picture." : "Interface edges closed again.");
    }
}
