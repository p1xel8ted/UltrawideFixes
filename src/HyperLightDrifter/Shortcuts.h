#pragma once
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")

// Ctrl is also a hard-coded sword input. Right Alt can send Ctrl on AltGr
// layouts. Pass the game's key messages through unchanged, including repeats.
struct Shortcut
{
    int key;
    bool alt;
};

static Shortcut ChooseShortcut(const bool (&used)[256], int primary, int alternate, int fallback)
{
    if (!used[VK_MENU] && !used[VK_LMENU])
    {
        if (!used[primary]) return { primary, true };
        if (!used[alternate]) return { alternate, true };
    }
    return { used[fallback] ? 0 : fallback, false };
}

struct KeyInput
{
    bool down[256]{};
    unsigned presses[256]{};

    void Message(UINT msg, WPARAM key, LPARAM data)
    {
        if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !key))
        {
            *this = {};
            return;
        }
        bool pressed = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
        if (key >= 256 || (!pressed && msg != WM_KEYUP && msg != WM_SYSKEYUP)) return;
        if (key == VK_MENU) key = (data & (1 << 24)) ? VK_RMENU : VK_LMENU;
        bool repeat = down[key] || (data & (1 << 30));
        down[key] = pressed;
        if (!pressed || repeat || down[VK_RMENU] || down[VK_CONTROL] || down[VK_LCONTROL] ||
            down[VK_RCONTROL] || down[VK_SHIFT] || down[VK_LSHIFT] || down[VK_RSHIFT] ||
            down[VK_LWIN] || down[VK_RWIN] || down[VK_F2]) return;
        if (down[VK_LMENU] ? (key == 'U' || key == 'I' || key == 'Y' || key == 'O')
                           : (key == VK_F6 || key == VK_F7))
            ++presses[key];
    }
};

static KeyInput g_keys;
static bool g_keysReady, g_editing;
static int *g_menuState, *g_nameEntry, *g_setControl;

static void CheckEditing(void* self)
{
    if (!g_keysReady) return;
    using Field = RValue* (*)(void*, int);
    auto read = (*(Field**)self)[1];
    auto state = read(self, *g_menuState);
    auto active = [&](int* id)
    {
        auto value = read(self, *id);
        return value && state && state->kind == KindReal && value->kind == KindReal && state->real == value->real;
    };
    g_editing = g_editing || active(g_nameEntry) || active(g_setControl);
}

static LRESULT CALLBACK OnKey(HWND w, UINT msg, WPARAM key, LPARAM data, UINT_PTR id, DWORD_PTR)
{
    if (msg == WM_NCDESTROY)
    {
        RemoveWindowSubclass(w, OnKey, id);
        g_keys = {};
    }
    else if (msg == WM_KILLFOCUS || msg == WM_ACTIVATEAPP || (msg >= WM_KEYFIRST && msg <= WM_KEYLAST))
    {
        if (msg == WM_KILLFOCUS || msg == WM_ACTIVATEAPP || (GetFocus() == w && GetActiveWindow() == w))
            g_keys.Message(msg, key, data);
    }
    return DefSubclassProc(w, msg, key, data);
}

static void UpdateShortcuts(HWND w, double clientAspect)
{
    static HWND attached;
    if (!g_keysReady) return;
    if (attached != w)
    {
        if (!SetWindowSubclass(w, OnKey, (UINT_PTR)OnKey, 0))
        {
            Log("Could not attach aspect shortcuts. INI changes still apply.");
            g_keysReady = false;
            return;
        }
        attached = w;
        Log("Aspect keys attached (active %d, focus %d).", GetActiveWindow() == w, GetFocus() == w);
    }
    bool editing = g_editing;
    g_editing = false;
    static ULONGLONG next;
    auto now = GetTickCount64();
    bool pressed = g_keys.presses['U'] || g_keys.presses['I'] || g_keys.presses['Y'] ||
        g_keys.presses['O'] || g_keys.presses[VK_F6] || g_keys.presses[VK_F7];
    if (!pressed && now < next) return;
    next = now + 1000;
    bool used[256];
    if (ReadBindings(used))
    {
        static int lastHud = -1, lastUi = -1;
        auto apply = [&](Panel& p, Shortcut button, int& last)
        {
            if (!p.installed) return;
            if (button.key != last)
            {
                last = button.key;
                if (!last) Log("%s: all shortcuts bound by game.", p.key);
                else if (button.alt) Log("%s: Left Alt+%c.", p.key, last);
                else Log("%s: F%d.", p.key, last - VK_F1 + 1);
            }
            if (!editing && last && g_keys.presses[last] && GetActiveWindow() == w && GetFocus() == w)
            {
                p.Read();
                for (unsigned i = 0; i < g_keys.presses[last]; ++i) p.Cycle(clientAspect);
            }
        };
        apply(g_hud, ChooseShortcut(used, 'U', 'Y', VK_F6), lastHud);
        apply(g_ui, ChooseShortcut(used, 'I', 'O', VK_F7), lastUi);
    }
    else if (pressed) Log("Aspect shortcut ignored: cannot read active game bindings.");
    memset(g_keys.presses, 0, sizeof(g_keys.presses));
}
