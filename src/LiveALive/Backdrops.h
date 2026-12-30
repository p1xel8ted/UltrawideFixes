#pragma once

// Menu backdrops are drawn for a 1920x1080 page. These stretch them to the edges of the screen
// and leave the text and buttons where they are.

// Which way a picture grows. Up and Left keep the opposite edge where the game put it.
// Unclip stops a panel cutting its contents off. Its width is the clipping mode the game uses.
enum class Grow : BYTE { None, Both, Left, Right, Up, Down, Sheet, Unclip, Heading };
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
// Chapter Select
static const Piece selectPieces[] =
{
    { ":.0.0.0", "RICImage", Grow::Both, 1920, Grow::Down, 200 },
    { ":.0.0.6.0", "RICImage", Grow::Both, 1920, Grow::Down, 669 },
    { ":.0.0.6.1", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 669 },
    { ":.0.0.6.2", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 669 },
    { ":.0.0.6.3", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 669 },
    { ":.0.0.6.4", "RICRetainerBox", Grow::Both, 1920, Grow::Down, 669 },
    // Chapter name, its underline and the progress lines below it
    { ":.0.0.2.0.0.0", "RICImage", Grow::Heading, 600 },
    { ":.0.0.2.0.0.1", "RICImage", Grow::Left, 433 },
    { ":.0.0.1.0:.0.0", "RICImage", Grow::Left, 476 },
    { ":.0.0.1.0:.0.1", "RICImage", Grow::Left, 476 },
    { ":.0.0.1.1:.0.0", "RICImage", Grow::Left, 476 },
    { ":.0.0.1.1:.0.1", "RICImage", Grow::Left, 476 },
    // Title and bottom bars
    { ":.0.0.9:.0.0", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.9:.0.1", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.7:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.8:.0.1.0", "RICImage", Grow::Right, 260 },
};
// The final chapter's hero select
static const Piece heroPieces[] =
{
    { ":.0.0.2.2", "RICImage", Grow::Left, 433 },
    { ":.0.0.3.0:.0.0", "RICImage", Grow::Left, 476 },
    { ":.0.0.3.0:.0.1", "RICImage", Grow::Left, 476 },
    { ":.0.0.3.1:.0.0", "RICImage", Grow::Left, 476 },
    { ":.0.0.3.1:.0.1", "RICImage", Grow::Left, 476 },
    // Title and bottom bars
    { ":.0.0.6:.0.0", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.6:.0.1", "RICImage", Grow::Left, 560, Grow::Up, 112 },
    { ":.0.0.5:.0.0", "RICImage", Grow::Left, 883 },
    { ":.0.0.4:.0.1.0", "RICImage", Grow::Right, 260 },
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
                !Named(type, "ScaleBox") && !Named(type, "VerticalBox")) return nullptr;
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
    // A mirrored picture turns over its pivot, so the same edge is held from further in.
    if (scaleX != 1 && next[0] < 0 && pivotX != .5f) next[2] = pivotX > .5f ? 1 / (1 - next[0]) : next[0] / (next[0] - 1);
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
        else if (piece.x == Grow::Heading)
        {
            // Keep the pale part under the chapter name as the strip fades into the scenery.
            px = .8f;
            sx += side / (piece.width * px);
        }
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

static thread_local int pauseIndex = -1, saveIndex = -1, loadIndex = -1, titleIndex = -1, titleSettingsIndex = -1,
    selectIndex = -1, selectSettingsIndex = -1, heroIndex = -1;

static thread_local float lastSide = 0, lastRise = 0;

// side and rise are how far the screen reaches past the 1920x1080 page on each side.
static void SpreadMenus(float side, float rise)
{
    if (!Found(rootWidget) || !Found(childAt) || !Found(translate) || !Found(setPivot) || !Found(setClipping)) return;
    static thread_local BYTE* last[20]{};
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
        { LivePanel(selectIndex, "WB_Scenario_Select_C"), "Chapter Select", selectPieces, _countof(selectPieces) },
        { LivePanel(heroIndex, "WB_Scenario_LastTop_C"), "Final chapter hero select", heroPieces, _countof(heroPieces) },
        // Laid out like the title's settings.
        { LivePanel(selectSettingsIndex, "WB_ScenarioSelect_OptionMenu_C"), "Chapter Select settings", titleSettingsPieces, _countof(titleSettingsPieces) },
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

// The final chapter's hero select has its own sky: a plain fill, cloud, and shading along the bottom.
static void SpreadLastSky(BYTE* panel, float side, float rise)
{
    BYTE* page = *reinterpret_cast<BYTE**>(panel + 0x570);
    if (!page || !Named(page, "WB_ScenarioSelect_3DBackground_Last_C") || !Found(setPivot)) return;
    struct Size { int x, y; };
    Size& size = *reinterpret_cast<Size*>(panel + 0x488);
    const Size next = { int(ceilf(1920 + 2 * side)), int(ceilf(1080 + 2 * rise)) };
    const float wide = next.x / 1920.f, tall = next.y / 1080.f;
    int found = 0;
    for (const char* path : { ":.1", ":.2", ":.3" })
    {
        BYTE* layer = Step(page, path);
        if (!layer) continue;
        ++found;
        // The cloud hangs from the top. The shading stands on the bottom, and one of the two is drawn upside down.
        const float pivot = path[2] == '2' ? 0 : path[2] == '1' ? 1 / (1 + tall) : 1;
        Stretch(layer, wide, tall, 0, pivot);
    }
    if (size.x == next.x && size.y == next.y) return;
    Log("Final chapter sky panel %dx%d to %dx%d, %d of 3 layers found.", size.x, size.y, next.x, next.y, found);
    size = next;
}

// The sky behind Chapter Select is one picture on a panel that ends just past 16:9. Widen the panel and put a
// mirrored copy on each side. All three share the game's own material, so they change chapter together.
static thread_local int skyIndex = -1;
static bool WidenSky(float side, float rise)
{
    BYTE* actor = LivePanel(skyIndex, "BP_ScenarioSelect_3DBackground", "BP_ScenarioSelect_3DBackground_C");
    if (!actor || !Found(rootWidget) || !Found(childAt) || !Found(translate)) return false;
    BYTE* panel = *reinterpret_cast<BYTE**>(actor + 0x228);
    BYTE* page = *reinterpret_cast<BYTE**>(actor + 0x238);
    if (!panel || !page || !Named(*reinterpret_cast<BYTE**>(panel + 16), "WidgetComponent") ||
        !Named(page, "WB_ScenarioSelect_3DBackground_C")) return false;
    // The final chapter's sky loads a little after the page, so keep looking until it is there.
    static thread_local int lastSkyIndex = -1;
    static thread_local ULONGLONG nextLook = 0;
    if (GetTickCount64() >= nextLook && !LivePanel(lastSkyIndex, "BP_ScenarioSelect_3DBackground_Last", "BP_ScenarioSelect_3DBackground_Last_C"))
    {
        nextLook = GetTickCount64() + 1000;
        lastSkyIndex = -1;
        for (int i = 0; i < *objectCount && lastSkyIndex < 0; ++i)
        {
            if (LivePanel(i, "BP_ScenarioSelect_3DBackground_Last", "BP_ScenarioSelect_3DBackground_Last_C")) lastSkyIndex = i;
        }
        if (lastSkyIndex >= 0) Log("Chapter Select sky: final chapter sky found.");
    }
    // The final chapter picks its hero in front of a different sky.
    BYTE* lastSky = LivePanel(lastSkyIndex, "BP_ScenarioSelect_3DBackground_Last", "BP_ScenarioSelect_3DBackground_Last_C");
    BYTE* lastPanel = lastSky ? *reinterpret_cast<BYTE**>(lastSky + 0x220) : nullptr;
    if (lastPanel && Named(*reinterpret_cast<BYTE**>(lastPanel + 16), "WidgetComponent")) SpreadLastSky(lastPanel, side, rise);
    BYTE* canvas = reinterpret_cast<BYTE*(*)(BYTE*)>(rootWidget.at)(page);
    if (!canvas || !Named(*reinterpret_cast<BYTE**>(canvas + 16), "CanvasPanel")) return false;
    BYTE* picture = reinterpret_cast<BYTE*(*)(BYTE*, int)>(childAt.at)(canvas, 0);
    if (!picture || !Named(picture, "Image_Merged") || !Named(*reinterpret_cast<BYTE**>(picture + 16), "Image")) return false;

    static BYTE *imageClass, *library, *spawn, *add, *setSize, *setOrder, *setMaterial;
    static bool searched;
    if (!searched)
    {
        searched = true;
        for (int i = 0; i < *objectCount; ++i)
        {
            BYTE* chunk = (*chunks)[i >> 16];
            BYTE* item = chunk ? chunk + (i & 65535) * 24 : nullptr;
            // Skip objects being deleted. Engine classes are marked as permanent, so LivePanel's test would miss them.
            BYTE* each = item && !(*reinterpret_cast<unsigned*>(item + 8) & 0x30000000) ? *reinterpret_cast<BYTE**>(item) : nullptr;
            BYTE* owner = each ? *reinterpret_cast<BYTE**>(each + 32) : nullptr;
            BYTE* type = each ? *reinterpret_cast<BYTE**>(each + 16) : nullptr;
            if (!owner || !type) continue;
            if (Named(each, "Default__GameplayStatics")) library = each;
            else if (Named(type, "Class") && Named(each, "Image")) imageClass = each;
            else if (!Named(type, "Function")) continue;
            else if (Named(owner, "GameplayStatics") && Named(each, "SpawnObject")) spawn = each;
            else if (Named(owner, "CanvasPanel") && Named(each, "AddChildToCanvas")) add = each;
            else if (Named(owner, "CanvasPanelSlot") && Named(each, "SetSize")) setSize = each;
            else if (Named(owner, "CanvasPanelSlot") && Named(each, "SetZOrder")) setOrder = each;
            else if (Named(owner, "Image") && Named(each, "SetBrushFromMaterial")) setMaterial = each;
        }
        if (!imageClass || !library || !spawn || !add || !setSize || !setOrder || !setMaterial)
            Log("Chapter Select sky: engine functions not found (%d%d%d%d%d%d%d). Keeping it at 16:9.", !!imageClass,
                !!library, !!spawn, !!add, !!setSize, !!setOrder, !!setMaterial);
    }
    if (!imageClass || !library || !spawn || !add || !setSize || !setOrder || !setMaterial) return false;

    static thread_local int wings[2] = { -1, -1 }, wingPage = -1;
    const int pageIndex = *reinterpret_cast<int*>(page + 12);
    BYTE* owner = *reinterpret_cast<BYTE**>(picture + 32);
    if (!owner) return false;
    const auto copyOnPage = [&](int index) -> BYTE*
    {
        BYTE* image = LivePanel(index, "Image");
        return image && *reinterpret_cast<BYTE**>(image + 32) == owner ? image : nullptr;
    };
    // A tall window needs the centre picture resized even before either side has been created.
    if (side > 0 && (pageIndex != wingPage || !copyOnPage(wings[0]) || !copyOnPage(wings[1])))
    {
        if (pageIndex != wingPage) wings[0] = wings[1] = -1;
        wingPage = pageIndex;
        for (int& wing : wings)
        {
            if (copyOnPage(wing)) continue;
            wing = -1;
            struct { BYTE *type, *owner, *made; } make = { imageClass, owner, nullptr };
            processEvent(library, spawn, &make);
            if (!make.made) return false;
            struct { BYTE *child, *slot; } place = { make.made, nullptr };
            processEvent(canvas, add, &place);
            if (!place.slot) return false;
            Translation size = { 1920, 1080 };
            processEvent(place.slot, setSize, &size);
            // Below the page's own blur.
            int order = -1;
            processEvent(place.slot, setOrder, &order);
            wing = *reinterpret_cast<int*>(make.made + 12);
        }
        Log("Chapter Select sky: mirrored copy added on each side.");
    }
    // Taller screens see over the top of the panel, so enlarge the picture there.
    const float zoom = 1 + 2 * rise / 1080;
    struct Size { int x, y; };
    const Size next = { int(ceilf(1920 * zoom + 2 * side)), int(ceilf(1080 * zoom)) };
    const Translation middle = { (next.x - 1920) * .5f, (next.y - 1080) * .5f };
    const auto put = [&](BYTE* image, float flip, float x)
    {
        const Translation place = { middle.x + x * zoom, middle.y }, scale = { flip * zoom, zoom };
        const Translation now = *reinterpret_cast<Translation*>(image + 0x90);
        Translation& drawn = *reinterpret_cast<Translation*>(image + 0x98);
        if (now.x == place.x && now.y == place.y && drawn.x == scale.x && drawn.y == scale.y) return;
        drawn = scale;
        reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(image, place);
    };
    put(picture, 1, 0);
    for (int i = 0; i < 2; ++i)
    {
        BYTE* wing = copyOnPage(wings[i]);
        if (!wing && side == 0) continue;
        if (!wing) return false;
        BYTE* material = *reinterpret_cast<BYTE**>(picture + 0x150);
        if (material && *reinterpret_cast<BYTE**>(wing + 0x150) != material) processEvent(wing, setMaterial, &material);
        put(wing, -1, i ? 1920.f : -1920.f);
    }
    Size& size = *reinterpret_cast<Size*>(panel + 0x488);
    if (size.x != next.x || size.y != next.y)
    {
        Log("Chapter Select sky panel %dx%d to %dx%d.", size.x, size.y, next.x, next.y);
        size = next;
    }
    return true;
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
// Returns true when a circle that has stopped moving must be drawn again for a new window shape.
static bool FitCircle(BYTE* wipe)
{
    static thread_local float asked, fitted = 1;
    float& start = *reinterpret_cast<float*>(wipe + 0x2a4);
    float& goal = *reinterpret_cast<float*>(wipe + 0x2a8);
    const bool fresh = goal != circleGoal;
    if (!fresh && fitted == wipeScale) return false;
    if (fresh) asked = goal;
    else if (start > 0 && start < 1) start *= fitted / wipeScale;
    fitted = wipeScale;
    const bool held = asked > 0 && asked < 1;
    if (held) goal = asked / wipeScale;
    circleGoal = goal;
    if (held) Log("Circle wipe size %.3f changed to %.3f.", asked, goal);
    if (fresh || !held || wipe[0x298]) return false;
    // The game only writes the size while the circle moves. Give it the last step again.
    *reinterpret_cast<float*>(wipe + 0x2a0) = *reinterpret_cast<float*>(wipe + 0x29c);
    wipe[0x298] = 1;
    return true;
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
        LivePanel(skipFadeIndex, "WB_EventSkipFade_C"), LivePanel(selectIndex, "WB_Scenario_Select_C"),
        LivePanel(heroIndex, "WB_Scenario_LastTop_C"),
        LivePanel(selectSettingsIndex, "WB_ScenarioSelect_OptionMenu_C"), LivePanel(loadScreenIndex, "WB_Loading_C") })
    {
        BYTE* clip = OnScreen(widget) ? LayerClip(widget) : nullptr;
        if (!clip || (open ? *clip != 3 : clip != opened || *clip)) continue;
        *clip = open ? 0 : 3;
        opened = open ? clip : nullptr;
        Log(open ? "Interface edges opened for a full-screen picture." : "Interface edges closed again.");
    }
}
