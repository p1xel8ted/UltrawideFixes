#pragma once

static int *g_difficulty, *g_panelHeight, *g_options, *g_selection, *g_useMouse, *g_menuViewY, *g_menuX, *g_load;
static int* g_rowPages[8];

static bool ResolvePanelInput()
{
    g_difficulty = FindVariable("S_NEWGAMEMENU");
    g_panelHeight = FindVariable("smallMenuBGHei");
    g_options = FindVariable("optionArray");
    g_selection = FindVariable("selected");
    g_useMouse = FindVariable("useMouse");
    g_menuViewY = FindVariable("YView_0");
    g_menuX = FindVariable("mx");
    g_load = FindVariable("S_LOADGAME");
    const char* names[] = { "S_TITLE", "S_INGAME", "S_SETTINGSANDCONTROLS", "S_CONTROLMODETYPES",
                            "S_BOSSRUSHMENU", "S_NEWGAME", "S_SETTINGS", "S_COOPCONTROLS" };
    static_assert(_countof(names) == _countof(g_rowPages));
    for (int i = 0; i < _countof(names); ++i)
        if (!(g_rowPages[i] = FindVariable(names[i]))) return false;
    return g_menuState && g_difficulty && g_panelHeight && g_options && g_selection &&
        g_useMouse && g_menuViewY && g_menuX && g_load;
}

static bool g_panelReady;
static EventFn g_menuSelect;
static BuiltinFn g_checkPressed;
static BuiltinFn g_mousePressed;
static int *g_quitTitle, *g_replace, *g_selectedSave;
static void *g_pendingName, *g_confirmName;
static void* g_rowMenu;
static bool g_isLoad;
static double g_hitHeight;

static RValue* MenuField(void* self, int* id)
{
    using Read = RValue* (*)(void*, int);
    return self && id ? (*(Read**)self)[1](self, *id) : nullptr;
}

static bool MenuActive(void* self, int* id)
{
    auto state = MenuField(self, g_menuState);
    auto page = MenuField(self, id);
    return state && page && state->kind == KindReal && page->kind == KindReal && state->real == page->real;
}

// The difficulty panel draws all four rows. End Step centers just the
// unlocked rows in it. Keep their top edge where Draw puts it.
static double DifficultyHeight(double height, int count)
{
    return height == 200 && (count == 2 || count == 3) ? height - (4 - count) * 49 : height;
}

static void BeginPanelInput(void* self)
{
    if (!g_panelReady) return;
    auto height = MenuField(self, g_panelHeight);
    if (!height || height->kind != KindReal || height->real != 200) return;
    g_isLoad = MenuActive(self, g_load);
    if (MenuActive(self, g_difficulty))
    {
        auto rows = MenuField(self, g_options);
        if (!rows || (rows->kind & 0xffffff) != 2 || !rows->pointer) return;
        height->real = DifficultyHeight(height->real, g_bindingCount(rows->pointer));
    }
    else if (!g_isLoad)
    {
        bool panel = false;
        for (auto page : g_rowPages)
            if (MenuActive(self, page)) { panel = true; break; }
        if (!panel) return;
    }
    g_rowMenu = self;
    g_hitHeight = height->real;
}

// End Step clamps the pointer to a row even in the margins. The load
// screen also has an action column to the right of the four saves.
static bool OutsideRows(double x, double y, double height, bool load)
{
    double bottom = height == 200 && !load ? 234 : 35 + height - 2;
    return x < 128 || (load ? x > 400 : x >= 352) || y < 35 || y >= bottom;
}

// The load menu keeps the chosen save separately from the hovered row.
// DrawMenuSelectButton uses this rectangle just below the four rows.
static bool OnLoadSelect(double x, double y, double slot)
{
    return x >= 128 && x <= 184 && y >= 236 && y <= 254 &&
           slot >= 0 && slot < 4 && slot == std::floor(slot);
}

static bool LeftPressed(void* self, void* other)
{
    if (!g_mousePressed) return false;
    RValue pressed{}, left{ 1 };
    g_mousePressed(&pressed, self, other, 1, &left);
    return (pressed.kind == KindReal || pressed.kind == 13) && pressed.real == 1;
}

static void CheckPanelPointer(double mouseY)
{
    if (!g_rowMenu) return;
    auto x = MenuField(g_rowMenu, g_menuX);
    double y = mouseY - GlobalReal(g_menuViewY);
    if (!x || x->kind != KindReal || !std::isfinite(y) || !OutsideRows(x->real, y, g_hitHeight, g_isLoad)) return;
    auto mouse = MenuField(g_rowMenu, g_useMouse);
    auto selected = MenuField(g_rowMenu, g_selection);
    auto height = MenuField(g_rowMenu, g_panelHeight);
    if (!mouse || (mouse->kind != KindReal && mouse->kind != 13) || mouse->real != 1 ||
        !selected || selected->kind != KindReal || !height || height->kind != KindReal) return;
    selected->real = -999999;
    if (g_isLoad)
    {
        auto slot = MenuField(g_rowMenu, g_selectedSave);
        if (slot && slot->kind == KindReal && OnLoadSelect(x->real, y, slot->real) && LeftPressed(g_rowMenu, g_rowMenu))
            selected->real = slot->real;
    }
    // The game skips row selection when my > smallMenuY + smallMenuBGHei.
    g_hitHeight = height->real = y - 36;
}

static void EndPanelInput()
{
    if (!g_rowMenu) return;
    auto height = MenuField(g_rowMenu, g_panelHeight);
    if (height && height->kind == KindReal && height->real == g_hitHeight) height->real = 200;
    g_rowMenu = nullptr;
}

static void MenuSelectHook(void* self, void* other)
{
    // A confirmation has no rows. End Step treats a click anywhere as Yes.
    // The drawn button dispatches its own event after checking the hitbox.
    if (g_inMenus == 2 && (MenuActive(self, g_quitTitle) || MenuActive(self, g_replace)) && LeftPressed(self, other))
        return;
    // Name entry ignores this event and checks Enter in the next Step.
    if (MenuActive(self, g_nameEntry)) g_pendingName = self;
    g_menuSelect(self, other);
}

static void CheckPressedHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    g_checkPressed(result, self, other, argc, args);
    if (g_confirmName && self == g_confirmName && argc == 1 && args && args->kind == KindReal &&
        args->real == VK_RETURN && MenuActive(self, g_nameEntry))
    {
        *result = RValue{ 1 };
        g_confirmName = nullptr;
    }
}
