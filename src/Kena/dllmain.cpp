#include <windows.h>
#include <cwchar>
#include <cmath>
#include <intrin.h>
#include <initializer_list>
#include "../MVCI/minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"

static NativeDisplay::MonitorTimer monitor;

#define FIX_VERSION "0.1.1"

// UMochiGameInstance::AddToUIViewport passes the widget, border request and Z order here.
// The viewport registers the new slot in WantsBlackBordersSlots only when the request is true.
static Target Add = { "add widget to UI viewport", "40 55 53 56 57 41 56 48 8D AC 24 ? ? ? ? 48 81 EC A0 01 00 00 48 C7 45 90 FE FF FF FF 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 8B F1 41 0F B6 F0" };
static Target Objects = { "viewport object lookup", "41 8B 41 ? 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 C1 F9 10 48 63 D1 48 8B 0D ? ? ? ? 4C 8B 04 D1 48 98 48 8D 0C 40 49 8D 04 C8 EB 02 33 C0 8B 40 08 C1 E8 1D A8 01 0F 85 ? ? ? ? 48 8B D7 49 8B C9 E8 ? ? ? ? 84 C0 75 ? 48 8B D7 48 8B 8B" };
static Target Name = { "widget names", "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 20 8B 01 48 8B DA 8B F8 44 0F B7 C0 C1 EF 10 48 8B F1" };
static Target Anchors = { "canvas slot anchors", "48 83 EC 58 48 C7 44 24 20 FE FF FF FF 0F 10 02 0F 11 41 ? 48 8B 49 ? 48 85 C9 74 ? 0F 11 44 24 28 C6 44 24 38 01 33 C0 48 89 44 24 40 89 44 24 48 48 8D 51 48 41 B1 01" };
static Target Layout = { "viewport slot layout", "48 8B F8 0F 28 05 ? ? ? ? 66 0F 7F 45 B0 48 8D 55 B0 48 8B C8 E8 ? ? ? ? 0F 57 C0 0F 29 45 C0" };
static Target Projection = { "camera viewport", "48 8B C4 55 56 57 48 8D 68 D8 48 81 EC 10 01 00 00 F6 41 ? 01 49 8B F1" };
static Target Dimensions = { "viewport dimensions", "45 8B B1 ? ? ? ? 45 2B B1 ? ? ? ? 4C 89 BC 24 ? ? ? ? 45 8B B9 ? ? ? ? 45 2B B9 ? ? ? ?" };
static Target Movies = { "startup movie setup", "48 8B C4 55 57 41 54 41 56 41 57 48 8D 68 A1 48 81 EC B0 00 00 00 48 C7 45 B7 FE FF FF FF 48 89 58 18 48 89 70 20 4C 8B E1 48 83 B9 ? ? ? ? 00 0F 85 ? ? ? ? 83 B9 ? ? ? ? 00 0F 8F" };
static Target MovieList = { "startup movie list", "4C 8D 05 ? ? ? ? 48 8D 15 ? ? ? ? 48 8B 0D ? ? ? ? E8 ? ? ? ? 44 39 7D ? 0F 85", false, nullptr, 0, L"StartupMovies", 3 };
static Target Mode = { "window mode setting", "39 91 ? ? ? ? 74 ? 85 D2 74 ? 83 FA 01 74 ? C7 81 ? ? ? ? 02 00 00 00 E9 ? ? ? ? C7 81 ? ? ? ? 01 00 00 00" };
static Target Geometry = { "cached widget geometry", "40 57 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 8D 54 24 28 E8 ? ? ? ? 90 48 8B 4C 24 28 48 85 C9 74 44 E8 ? ? ? ? 48 8B F8" };
static Target ProcessEvent = { "ProcessEvent", "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC F0 00 00 00 48 8D 6C 24 30 48 C7 45 08 FE FF FF FF 48 89 9D 18 01 00 00 48 8B 05 ? ? ? ? 48 33 C5" };
static Target Finish = { "final post-processing", "40 57 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 6C 24 58 48 89 74 24 60 0F 29 74 24 30 48 8B D9 48 81 C1 ? ? ? ? E8 ? ? ? ? 48 8B C8" };
static Target PlayerCall = { "player view", "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF ? ? ? ? 7E ? 49 8B F5 48 8B 87" };
static Target* const Targets[] = { &ProcessEvent, &Finish, &PlayerCall, &Add, &Objects, &Name, &Anchors, &Layout, &Projection, &Dimensions, &Movies, &MovieList, &Mode, &Geometry };

struct Bounds { float left, top, right, bottom; };
struct Text { wchar_t* data; int length, capacity; };
struct Slots { BYTE** data; int count, capacity; };
static void (*addWidget)(BYTE*, BYTE*, bool, int);
static void (*project)(BYTE*, BYTE, void*, BYTE*);
static void (*setMode)(BYTE*, int);
static void (*startup)(void*);
static BYTE*** chunks;
static int* count;
static int indexOffset, rectOffset, anchorOffset;
static DWORD uiThread;
static int width, height;
static float vertical = 1;
static bool enableConsole;
static char ini[MAX_PATH];
static int hud = 16, ui = 16;
static int fovPercent = 100;
static bool ReadDisplay()
{
    char raw[32];
    GetPrivateProfileStringA("Display", "FOVMultiplier", "1.00", raw, sizeof(raw), ini);
    char* end;
    double factor = strtod(raw, &end);
    if (end == raw || *end || !std::isfinite(factor)) { factor = 1.0; }
    int percent = int(max(0.5, min(2.0, factor)) * 100 + 0.5);
    if (percent != fovPercent)
    {
        fovPercent = percent;
        Log("Gameplay FOV multiplier %.2f.", percent / 100.0);
    }
    static char previous[2][32];
    bool changed = false;
    for (int i = 0; i < 2; i++)
    {
        char value[32];
        const char* key = i ? "UIAspect" : "HUDAspect";
        GetPrivateProfileStringA("Display", key, "16:9", value, sizeof(value), ini);
        if (!_stricmp(previous[i], value)) { continue; }
        strcpy_s(previous[i], value);
        int choice = !_stricmp(value, "Full") ? -1 : !strcmp(value, "32:9") ? 32 :
            !strcmp(value, "21:9") ? 21 : !strcmp(value, "16:9") ? 16 : 0;
        (i ? ui : hud) = choice;
        Log("%s is %s. Using %s.", key, value, choice ? value : "the full width");
        changed = true;
    }
    return changed;
}

// Full is an alias for Auto. Skip any preset that fills the current window.
static const char* NextWidth(int current, int w, int h)
{
    if (w <= 0 || h <= 0 || w * 9 <= h * 16) { return nullptr; }
    if (current <= 0 || current * h >= w * 9) { return "16:9"; }
    for (int preset : { 21, 32 })
    {
        if (preset > current && preset * h < w * 9)
        {
            return preset == 21 ? "21:9" : "32:9";
        }
    }
    return "Auto";
}

// Kena saves remaps in the Settings struct. Recheck on a shortcut press so a
// later rebind takes priority. Left Ctrl is already Dodge in DefaultInput.ini.
static const wchar_t* GameKey(WPARAM vk)
{
    switch (vk)
    {
    case 'U': return L"U";
    case 'I': return L"I";
    case VK_OEM_PLUS: return L"Equals";
    case VK_OEM_MINUS: return L"Hyphen";
    case VK_ADD: return L"Add";
    case VK_SUBTRACT: return L"Subtract";
    case VK_NUMPAD0: return L"NumPadZero";
    default: return nullptr;
    }
}

static bool BoundByGame(const wchar_t* key)
{
    wchar_t path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, _countof(path));
    constexpr wchar_t suffix[] = L"\\Kena\\Saved\\Config\\WindowsNoEditor\\GameUserSettings.ini";
    if (!n || n + _countof(suffix) > _countof(path)) { return true; }
    wcscat_s(path, suffix);
    static wchar_t settings[32768];
    DWORD length = GetPrivateProfileStringW(L"/Script/Kena.MochiGameUserSettings", L"Settings",
        L"", settings, _countof(settings), path);
    if (length >= _countof(settings) - 1) { return true; }
    for (const wchar_t* p = settings; (p = wcsstr(p, L"Key=")) != nullptr; )
    {
        p += 4;
        size_t len = wcscspn(p, L",)");
        if ((len == wcslen(key) && !_wcsnicmp(p, key, len)) ||
            (len == 12 && !_wcsnicmp(p, L"RightControl", len))) { return true; }
    }
    return false;
}

static bool widthsDirty;
static LRESULT CALLBACK AspectKeys(int code, WPARAM operation, LPARAM data)
{
    if (code == HC_ACTION && operation == PM_REMOVE)
    {
        const MSG& msg = *reinterpret_cast<const MSG*>(data);
        // Keypad 0 reports non-extended Insert with Num Lock off. Dedicated Insert is extended.
        const bool keypadInsert = msg.wParam == VK_INSERT && ((msg.lParam >> 16) & 0x1ff) == 0x52;
        const WPARAM vk = keypadInsert ? VK_NUMPAD0 : msg.wParam;
        if (msg.message == WM_KEYDOWN && GameKey(vk) &&
            !(msg.lParam & (1L << 30)) && msg.hwnd && msg.hwnd == GetForegroundWindow() &&
            (GetKeyState(VK_RCONTROL) & 0x8000) && !(GetKeyState(VK_LCONTROL) & 0x8000) &&
            !(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) &&
            !(GetKeyState(VK_LWIN) & 0x8000) && !(GetKeyState(VK_RWIN) & 0x8000))
        {
            RECT r{};
            GetClientRect(msg.hwnd, &r);
            const bool menus = msg.wParam == 'I';
            bool camera = !menus && msg.wParam != 'U';
            const char* key = camera ? "FOVMultiplier" : menus ? "UIAspect" : "HUDAspect";
            widthsDirty |= ReadDisplay();
            char value[16];
            const char* next;
            if (camera)
            {
                int delta = msg.wParam == VK_ADD || msg.wParam == VK_OEM_PLUS ? 5 : -5;
                int target = vk == VK_NUMPAD0 ? 100 : max(50, min(200, fovPercent + delta));
                sprintf_s(value, "%d.%02d", target / 100, target % 100);
                next = value;
            }
            else { next = NextWidth(menus ? ui : hud, r.right, r.bottom); }
            if (!next)
            {
                Log("No wider %s layout fits at %ldx%ld. Keeping the current setting.", key, r.right, r.bottom);
            }
            else if (BoundByGame(GameKey(vk)) || (keypadInsert && BoundByGame(L"Insert")))
            {
                Log("Right Ctrl+%ls skipped because of a conflicting binding or unreadable settings.", GameKey(vk));
            }
            else if (WritePrivateProfileStringA("Display", key, next, ini))
            {
                widthsDirty |= ReadDisplay();
                Log("Right Ctrl+%ls saved %s=%s at %ldx%ld.", GameKey(vk), key, next, r.right, r.bottom);
            }
            else
            {
                Log("Could not save %s=%s (Windows error %lu).", key, next, GetLastError());
            }
        }
    }
    return CallNextHookEx(nullptr, code, operation, data);
}

static float Scale(int choice)
{
    float maximum = max(1.0f, width * 9.0f / (height * 16.0f));
    // Match the shortcut boundary even when a saved preset is only one pixel too wide.
    return choice >= 16 && 1LL * choice * height <= 9LL * width ? choice / 16.0f : maximum;
}

// These links are in the reflected UE 4.27 widget classes. Validate the actual blueprint
// hierarchy before touching a slot. Only the root blur and its two controls need moving.
static BYTE* Link(BYTE* p, int offset)
{
    return p ? *reinterpret_cast<BYTE**>(p + offset) : nullptr;
}

static bool Is(BYTE* widget, const wchar_t* expected)
{
    BYTE* type = Link(widget, 0x10);
    if (!type) { return false; }
    wchar_t buf[1024] = {};
    Text text{buf, 0, _countof(buf)};
    reinterpret_cast<void(*)(BYTE*, Text*)>(Name.at)(type + 0x18, &text);
    return wcscmp(buf, expected) == 0;
}

static Slots Children(BYTE* panel)
{
    return *reinterpret_cast<Slots*>(panel + 0x108);
}

static bool Matches(BYTE* slot, const Bounds& bounds)
{
    // Unreal can normalise a centred -0.0 anchor to +0.0.
    const auto& actual = *reinterpret_cast<const Bounds*>(slot + anchorOffset);
    return actual.left == bounds.left && actual.top == bounds.top &&
        actual.right == bounds.right && actual.bottom == bounds.bottom;
}

static void Place(BYTE* slot, const Bounds& bounds)
{
    reinterpret_cast<void(*)(BYTE*, const Bounds*)>(Anchors.at)(slot, &bounds);
}

// WBP_PauseMenu has a BackgroundBlur root. Dim and Vignette already stretch to its edges.
// Undo the extra width for the button box and Back prompt, keeping their authored offsets.
static bool Fit(BYTE* menu, bool apply)
{
    BYTE* blur = Link(Link(menu, 0x1d8), 0x28);
    if (!Is(blur, L"BackgroundBlur")) { return false; }
    Slots contents = Children(blur);
    if (contents.count != 1 || !contents.data) { return false; }
    BYTE* canvas = Link(contents.data[0], 0x30);
    if (!Is(canvas, L"CanvasPanel")) { return false; }
    Slots slots = Children(canvas);
    if (slots.count != 4 || !slots.data) { return false; }
    BYTE* buttons = nullptr;
    BYTE* back = nullptr;
    for (int i = 0; i < slots.count; i++)
    {
        BYTE* slot = slots.data[i];
        if (!Is(slot, L"CanvasPanelSlot")) { return false; }
        BYTE* child = Link(slot, 0x30);
        if (Is(child, L"SizeBox")) { buttons = slot; }
        else if (Is(child, L"WBP_PromptBar_C")) { back = slot; }
        else if (!Is(child, L"Image")) { return false; }
    }
    if (!buttons || !back) { return false; }
    if (!apply) { return true; }
    BYTE* root = Link(menu, 0x28);
    if (!Is(root, L"CanvasPanelSlot")) { return false; }
    float scale = Scale(-1);
    float extra = (scale - 1) * 0.5f;
    float inset = (1 - Scale(ui) / scale) * 0.5f;
    float margin = (vertical - 1) * 0.5f;
    float bottom = 1 - margin / vertical;
    Bounds full{-extra, -margin, 1 + extra, 1 + margin};
    Bounds left{inset, bottom, inset, bottom};
    Bounds right{1 - inset, bottom, 1 - inset, bottom};
    Place(root, full);
    Place(buttons, left);
    Place(back, right);
    bool ok = Matches(root, full) && Matches(buttons, left) && Matches(back, right);
    Log("At %dx%d the pause canvas changed from 0..1 to %.4f..%.4f. Buttons and Back moved from 0 and 1 to %.4f and %.4f. Slot readback %s.",
        width, height, full.left, full.right, inset, right.left, ok ? "matched" : "failed");
    return ok;
}

enum class Kind { Pause, Hud, Title, Panel, Options, Movie };
struct Widget { BYTE* object; int index; Kind kind; };
static Widget tracked[20];
static Widget sequence, movie, intro, loading, photo;
static Widget controller;

static bool Alive(const Widget& widget)
{
    int index = widget.index;
    if (!widget.object || index < 0 || index >= *count || !*chunks) { return false; }
    BYTE* chunk = (*chunks)[index >> 16];
    BYTE* item = chunk ? chunk + 24 * (index & 65535) : nullptr;
    return item && Link(item, 0) == widget.object && !(item[11] & 0x30);
}

static bool Attached(const Widget& widget)
{
    return Alive(widget) && Link(widget.object, 0x28);
}

// UUIViewport and the HUD are created with a game instance or player as outer.
// Resolve the local controller on widget creation, never by scanning the world.
static BYTE* ControllerFor(BYTE* widget)
{
    for (BYTE* owner = Link(widget, 0x20); owner; owner = Link(owner, 0x20))
    {
        if (Is(owner, L"BP_KenaController_C")) { return owner; }
        if (!Is(owner, L"BP_MochiGameInstance_C")) { continue; }
        const Slots& players = *reinterpret_cast<Slots*>(owner + 0x38);
        if (players.count != 1 || !players.data || !Is(players.data[0], L"LocalPlayer")) { break; }
        BYTE* pc = Link(players.data[0], 0x30);
        if (Is(pc, L"BP_KenaController_C")) { return pc; }
    }
    return nullptr;
}

#include "Console.h"

// Each journal page paints its own background. Move only the controls, keeping
// their authored offsets and leaving the map and its markers in one coordinate space.
static void JournalControls(BYTE* page, float inset)
{
    BYTE* root = Link(Link(page, 0x1d8), 0x28);
    if (!Is(root, L"CanvasPanel")) return;
    Slots children = Children(root);
    if (!children.data || children.count < 1 || children.count > 16) return;
    for (int i = 0; i < children.count; ++i)
    {
        BYTE* slot = children.data[i];
        if (!Is(slot, L"CanvasPanelSlot")) continue;
        BYTE* child = Link(slot, 0x30);
        Bounds bounds = *reinterpret_cast<Bounds*>(slot + anchorOffset);
        if (Named(child, L"TitleButtonsHBox") || Named(child, L"WBP_CurrentObjective"))
            bounds.left = bounds.right = inset;
        else if (Named(child, L"ResourcesHBox") || Named(child, L"PromptBar") ||
            (Is(page, L"WBP_Charms_C") && Named(child, L"ScaleBox_1")) ||
            (Is(page, L"WBP_SpiritMasks_C") && Named(child, L"HorizontalBox_0")))
            bounds.left = bounds.right = 1 - inset;
        else if (Named(child, L"PersistentElements") ||
            (Is(page, L"WBP_KenaUpgrades_C") && Named(child, L"HorizontalBox_0")) ||
            (Is(page, L"WBP_Charms_C") && Named(child, L"CanvasPanel_1")))
        {
            bounds.left = inset;
            bounds.right = 1 - inset;
        }
        else continue;
        Place(slot, bounds);
    }
}

static void Apply(const Widget& widget)
{
    if (width <= 0 || height <= 0 || !Attached(widget)) { return; }
    BYTE* obj = widget.object;
    BYTE* root = Link(obj, 0x28);
    if (!Is(root, L"CanvasPanelSlot")) { return; }
    if (widget.kind == Kind::Pause)
    {
        Fit(obj, true);
        return;
    }
    bool gameplay = widget.kind == Kind::Hud;
    float scale = Scale(gameplay ? hud : widget.kind == Kind::Title ? ui : -1);
    float extra = (scale - 1) * 0.5f;
    const bool options = widget.kind == Kind::Options;
    float margin = (widget.kind == Kind::Panel || widget.kind == Kind::Movie || options) ? (vertical - 1) * 0.5f : 0;
    Bounds full{-extra, -margin, 1 + extra, 1 + margin};
    if (options)
    {
        // SettingsBorder holds the stretched fog and vignette. The centre column
        // is fixed-size. Keep the right-anchored Back prompt inside the chosen UI.
        BYTE* prompt = Link(obj, 0x380);
        if (!Is(prompt, L"WBP_PromptBar_C") || !Is(Link(prompt, 0x28), L"CanvasPanelSlot"))
        {
            Log("Options prompt layout changed. Keeping the original menu.");
            return;
        }
        BYTE* slot = Link(prompt, 0x28);
        float right = 0.5f + 0.5f * Scale(ui) / scale;
        float bottom = 1 - margin / vertical;
        Bounds back{right, bottom, right, bottom};
        Place(root, full);
        Place(slot, back);
        Log("Options at %dx%d: background %.4f..%.4f, prompt %.4f. Readback %s.",
            width, height, full.left, full.right, right,
            Matches(root, full) && Matches(slot, back) ? "matched" : "failed");
        return;
    }
    Place(root, full);
    if (widget.kind == Kind::Panel && Is(obj, L"WBP_Journal_C"))
    {
        float inset = (1 - Scale(ui) / scale) * 0.5f;
        JournalControls(obj, inset);
        for (int offset : {0x308, 0x310, 0x318, 0x320})
        {
            BYTE* page = Link(obj, offset);
            if (Is(page, L"WBP_Charms_C") || Is(page, L"WBP_KenaUpgrades_C") ||
                Is(page, L"WBP_SpiritMasks_C") || Is(page, L"WBP_WorldMapUpdated_C"))
                JournalControls(page, inset);
        }
    }
    Log("At %dx%d the %s canvas changed from 0..1 to %.4f..%.4f. Readback %s.", width, height,
        gameplay ? "HUD" : widget.kind == Kind::Title ? "title" : widget.kind == Kind::Movie ? "movie" : "menu background",
        full.left, full.right, Matches(root, full) ? "matched" : "failed");
}


static void AddWidget(BYTE* viewport, BYTE* widget, bool borders, int z)
{
    if (!uiThread)
    {
        uiThread = GetCurrentThreadId();
        if (SetWindowsHookExW(WH_GETMESSAGE, AspectKeys, nullptr, uiThread))
        {
            Log("Right Ctrl with U/I cycles HUD/UI, +/- adjusts gameplay FOV and Numpad 0 resets it. Left Ctrl remains Dodge.");
        }
        else
        {
            Log("Aspect shortcuts are off. Could not watch game thread %lu (Windows error %lu).", uiThread, GetLastError());
        }
    }
    bool pause = Is(widget, L"WBP_PauseMenu_C");
    bool gameplay = Is(widget, L"WBP_Kena_GameplayWidget_C");
    bool title = Is(widget, L"WBP_MainMenu_C");
    bool options = Is(widget, L"WBP_Settings_C");
    Widget marker{widget, *reinterpret_cast<int*>(widget + indexOffset), Kind::Panel};
    if (Is(widget, L"WBP_Kena_CutsceneWidget_C")) { sequence = marker; }
    if (gameplay || sequence.object == widget)
    {
        BYTE* pc = ControllerFor(widget);
        if (!pc) { pc = ControllerFor(viewport); }
        controller = {pc, pc ? *reinterpret_cast<int*>(pc + indexOffset) : -1, Kind::Hud};
        Log("Gameplay camera controller %s.", pc ? "resolved" : "unavailable, using widget state");
    }
    bool video = Is(widget, L"WBP_FullscreenVideo_C");
    if (video) { movie = {widget, marker.index, Kind::Movie}; }
    if (Is(widget, L"WBP_IntroCinematicPlayer_C")) { intro = marker; }
    if (Is(widget, L"WBP_LoadingScreen_C")) { loading = marker; }
    // The photo pawn adds this root to the viewport. Its prompt bar is a child.
    if (Is(widget, L"UI_PM_Root_C")) { photo = marker; }
    // These panels have full-size backgrounds and a fixed-width centre column.
    bool panel = Is(widget, L"WBP_Journal_C") || Is(widget, L"WBP_LoadMenu_C") || Is(widget, L"WBP_ManualSave_C") ||
        Is(widget, L"WBP_ChooseDifficulty_C") || Is(widget, L"WBP_MochiMessageBox_C");
    bool adjust = video || panel || options || (pause && width > 0 && height > 0 && Fit(widget, false));
    BYTE* type = Link(widget, 0x10);
    if (type)
    {
        wchar_t buf[1024] = {};
        Text text{buf, 0, _countof(buf)};
        reinterpret_cast<void(*)(BYTE*, Text*)>(Name.at)(type + 0x18, &text);
        Log("Adding %ls at layer %d. Borders %d to %d. Layout %s.", buf, z, borders, adjust ? 0 : borders,
            adjust ? "full background" : gameplay ? "HUD" : title ? "title" : "unchanged");
    }
    if (enableConsole && Found(ProcessEvent) && (title || gameplay || pause))
    {
        BYTE* pc = ControllerFor(widget);
        EnsureConsole(pc ? pc : ControllerFor(viewport));
    }
    if (pause)
    {
        Log("Pause menu requested borders=%d at %dx%d. %s.", borders, width, height,
            adjust ? "Using the full background and centred controls" : "Unexpected layout or size, keeping the game layout");
    }
    addWidget(viewport, widget, adjust ? false : borders, z);
    // The ScaleBox fits the complete movie and keeps the original black backing.
    // Give it the whole window even when the menus are set to 16:9.
    if (video)
    {
        Apply(movie);
        return;
    }
    if (!adjust && !gameplay && !title) { return; }
    Widget* available = nullptr;
    for (Widget& entry : tracked)
    {
        if (entry.object == widget) { available = &entry; break; }
        if (!available && !Attached(entry)) { available = &entry; }
    }
    if (available)
    {
        *available = { widget, *reinterpret_cast<int*>(widget + indexOffset),
            pause ? Kind::Pause : gameplay ? Kind::Hud : title ? Kind::Title :
            options ? Kind::Options : Kind::Panel };
        Apply(*available);
    }
    else
    {
        Log("All %zu menu slots are in use. Keeping the original anchors.", _countof(tracked));
    }
}

// The parent can stay at 16:9 when resizing to 16:10, even though a fresh start
// uses the full height. Read its last Slate layout again after the resize.
static bool MeasureParent()
{
    if (!Found(Geometry) || width <= 0 || height <= 0) { return false; }
    for (const Widget& entry : tracked)
    {
        if (!Attached(entry)) { continue; }
        BYTE* parent = Link(Link(entry.object, 0x28), 0x28);
        if (!parent) { continue; }
        const float* size = reinterpret_cast<const float*(*)(BYTE*)>(Geometry.at)(parent);
        if (!size || !(size[0] > 0 && size[1] > 0)) { continue; }
        float shape = size[0] / size[1];
        if (!(shape >= 0.5f && shape < 8)) { continue; }
        float required = min(shape, 16.0f / 9) * height / width;
        float scale = max(1.0f, required);
        if (fabsf(scale - vertical) < 0.0005f) { return false; }
        Log("UI parent is %.1fx%.1f at %dx%d. Background height scale changed from %.4f to %.4f.",
            size[0], size[1], width, height, vertical, scale);
        vertical = scale;
        return true;
    }
    return false;
}

// UE 4.27 builds a fresh projection matrix immediately before ViewRect and
// ConstrainedViewRect. Never write back into the camera or its cached FOV.
static void Camera(BYTE* view, BYTE* data, const RECT& full, bool resized)
{
    if (rectOffset != 0x90 || view[0x34] != 0) { return; }
    // The skip prompt stays attached after the opening sequence. The controller
    // releases its cinematic requests after Pulse, then blends back to the pawn.
    bool scene = Attached(sequence);
    if (Alive(controller))
    {
        BYTE* pc = controller.object;
        BYTE* manager = Link(pc, 0x2c0);
        BYTE* pawn = Link(pc, 0x258);
        scene = pc[0x6cc] || *reinterpret_cast<int*>(pc + 0x6d8) > 0 ||
            (scene && (!pawn || Link(manager, 0xea0) != pawn));
    }
    const bool photoMode = Attached(photo);
    bool play = false, blocked = Attached(movie) || Attached(intro) || Attached(loading);
    for (const Widget& widget : tracked)
    {
        if (!Attached(widget)) { continue; }
        if (widget.kind == Kind::Hud) { play = true; }
        else { blocked = true; }
    }
    auto& rect = *reinterpret_cast<RECT*>(data + rectOffset + sizeof(RECT));
    float* matrix = reinterpret_cast<float*>(data + rectOffset - 16 * sizeof(float));
    float& x = matrix[0];
    float& y = matrix[5];
    if (!(x > 0 && y > 0 && matrix[11] == 1 && matrix[15] == 0)) { return; }
    const float originalY = y;
    const int w = rect.right - rect.left, h = rect.bottom - rect.top;
    const bool constrained = (view[0x30] & 1) != 0;
    const char* mode = "native";
    static float photoZoom, photoScale;
    static bool resizingPhoto;
    if (!photoMode || blocked || constrained)
    {
        photoZoom = photoScale = 0;
        resizingPhoto = false;
    }
    if (photoMode)
    {
        // The photo pawn keeps horizontal FOV fixed. Use its current zoom at
        // 16:9 as the vertical reference, even when gameplay FOV is customised.
        mode = "photo";
        if (!blocked && !constrained && w == width && h == height && h > 0 &&
            fabsf(y / x - float(w) / h) <= 2.0f / h)
        {
            // During a resize Kena can reuse the old vertical scale for several
            // projections. Keep the previous zoom until the camera catches up.
            resizingPhoto = (resized || resizingPhoto) && photoZoom > 0 &&
                fabsf(y - photoScale) < 0.00001f && fabsf(x - photoZoom) > 0.00001f;
            if (!resizingPhoto) { photoZoom = x; }
            photoScale = y;
            if (w * 9 > h * 16 || resizingPhoto)
            {
                y = photoZoom * min(float(w) / h, 16.0f / 9.0f);
                x = y * h / w;
                mode = resizingPhoto ? "photo resize" : "photo expanded";
            }
        }
    }
    else if (!blocked && scene && constrained && w > 0 && h > 0 &&
        w < width && h == height && rect.top == full.top &&
        abs((rect.left - full.left) - (full.right - rect.right)) <= 1 &&
        fabsf(y / x - float(w) / h) <= 2.0f / h)
    {
        // Expand only centred side bars. Keep vertical framing and lens shift.
        x = y * height / width;
        matrix[8] *= float(w) / width;
        rect = full;
        mode = "expanded sequence";
    }
    else if (!blocked && play && !scene && !constrained)
    {
        mode = "gameplay";
        if (fovPercent != 100)
        {
            float half = atanf(1.0f / y) * (fovPercent / 100.0f);
            y = 1.0f / tanf(min(half, 1.5271631f)); // 175 degrees maximum
            x *= y / originalY;
        }
    }
    static const char* previous;
    static int lastPercent;
    static bool lastScene, lastConstraint;
    if (resized || mode != previous || lastPercent != fovPercent || lastScene != scene || lastConstraint != constrained)
    {
        Log("Camera %s at %dx%d. Sequence %d, constrained %d, input %dx%d, vertical scale %.5f to %.5f, FOV %d%%.",
            mode, width, height, scene, constrained, w, h, originalY, y, fovPercent);
        previous = mode;
        lastScene = scene;
        lastConstraint = constrained;
        lastPercent = fovPercent;
    }
}

static void Project(BYTE* view, BYTE axis, void* viewport, BYTE* data)
{
    project(view, axis, viewport, data);
    if (uiThread && uiThread != GetCurrentThreadId()) { return; }
    RECT r = *reinterpret_cast<RECT*>(data + rectOffset);
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) { return; }
    static ULONGLONG next;
    bool changed = widthsDirty;
    widthsDirty = false;
    if (GetTickCount64() >= next)
    {
        next = GetTickCount64() + 500;
        changed |= ReadDisplay();
    }
    bool resized = w != width || h != height;
    width = w;
    height = h;
    Camera(view, data, r, resized);
    static NativeDisplay::Diagnostics display;
    static HWND window;
    if (resized || !IsWindow(window)) { window = NativeDisplay::findGameWindow(L"UnrealWindow"); }
    NativeDisplay::Frame frame{};
    RECT client{};
    if (window && GetClientRect(window, &client))
    {
        frame.client = {0, 0, double(client.right), double(client.bottom)};
    }
    const RECT& actual = rectOffset == 0x90 ? *reinterpret_cast<RECT*>(data + rectOffset + sizeof(RECT)) : r;
    frame.viewport = {double(actual.left), double(actual.top), double(actual.right - actual.left), double(actual.bottom - actual.top)};
    display.report(frame, Log);
    if (resized || width * 9 < height * 16 || vertical > 1) { changed |= MeasureParent(); }
    if (!resized && !changed) { return; }
    if (Attached(movie)) { Apply(movie); }
    Log("The game renders %dx%d with axis setting %u.", w, h, axis);
    for (Widget& entry : tracked)
    {
        if (Attached(entry)) { Apply(entry); }
        else { entry = {}; }
    }
}

static void SetMode(BYTE* settings, int mode)
{
    int applied = mode == 0 ? 1 : mode;
    Log("The game requested window mode %d. Applying %d (1 borderless, 2 windowed).", mode, applied);
    setMode(settings, applied);
}

static void Startup(void*)
{
    Log("Skipped startup movie setup. Level movies are unchanged.");
}

// Kena 2.08 blends a new FPostProcessSettings per view. Verify the base and
// both quality overrides in EndFinalPostprocessSettings before touching it.
static constexpr int Blend = 0xe70, Fringe = Blend + 0x214, Vignette = Blend + 0x400;
static bool LensLayout()
{
    return Found(Finish) && ReadableImageRange(Finish.at - g_base, 0x199) &&
        !memcmp(Finish.at + 0x90, "\x89\xB3", 2) && *reinterpret_cast<int*>(Finish.at + 0x92) == Fringe &&
        !memcmp(Finish.at + 0xdf, "\x89\xB3", 2) && *reinterpret_cast<int*>(Finish.at + 0xe1) == Vignette &&
        !memcmp(Finish.at + 0x192, "\x48\x8D\x93", 3) && *reinterpret_cast<int*>(Finish.at + 0x195) == Blend;
}

static int LensSettings()
{
    return (GetPrivateProfileIntA("Post-Processing", "DisableChromaticAberration", 1, ini) ? 1 : 0) |
        (GetPrivateProfileIntA("Post-Processing", "DisableVignette", 1, ini) ? 2 : 0);
}

static void ApplyLens(BYTE* view, int settings)
{
    if (!view || (uintptr_t(view) & 3)) return;
    float& fringe = *reinterpret_cast<float*>(view + Fringe);
    float& vignette = *reinterpret_cast<float*>(view + Vignette);
    if (!std::isfinite(fringe) || !std::isfinite(vignette)) return;
    static thread_local int last = -1;
    const int state = settings | (fringe > 0 ? 4 : 0) | (vignette > 0 ? 8 : 0);
    float originalFringe = fringe, originalVignette = vignette;
    if (settings & 1) { fringe = 0; }
    if (settings & 2) { vignette = 0; }
    if (last != state)
    {
        Log("Player view: DisableChromaticAberration=%d (%.4f to %.4f), DisableVignette=%d (%.4f to %.4f).",
            settings & 1, originalFringe, fringe, settings >> 1, originalVignette, vignette);
        last = state;
    }
}

static void (*finishView)(BYTE*, void*);
static void FinishView(BYTE* view, void* context)
{
    finishView(view, context);
    // Other callers render captures and previews.
    if (_ReturnAddress() != PlayerCall.at + 13) return;
    static thread_local ULONGLONG next;
    static thread_local int settings;
    if (GetTickCount64() >= next)
    {
        next = GetTickCount64() + 500;
        settings = LensSettings();
    }
    ApplyLens(view, settings);
}

static bool Find()
{
    FindTargets(Targets, _countof(Targets));
    if (!Found(Add) && !Found(Projection) && !Found(Finish) && !Found(Movies) && !Found(Mode)) return false;
    LogTargets(Targets, _countof(Targets));
    InstallFeature("Borderless", { Detour(Mode, &SetMode, &setMode) });
    InstallFeature("Startup movie skip", { Require("startup list", Found(Movies) && Found(MovieList) &&
        MovieList.at > Movies.at && MovieList.at - Movies.at < 512), Detour(Movies, &Startup, &startup) });
    InstallFeature("Player lens", { Require("player call", CallsTarget(PlayerCall, 9, Finish)),
        Require("lens layout", LensLayout()), Detour(Finish, &FinishView, &finishView) });

    if (Found(Add) && Found(Name) && Found(Objects) && Found(Projection) && Found(Dimensions) &&
        CallsTarget(Layout, 23, Anchors) &&
        Objects.at > Add.at && Objects.at - Add.at < 256)
    {
        chunks = reinterpret_cast<BYTE***>(AddressIn(Objects, 34));
        count = reinterpret_cast<int*>(AddressIn(Objects, 6));
        indexOffset = Objects.at[3];
        rectOffset = *reinterpret_cast<int*>(Dimensions.at + 10);
        anchorOffset = Anchors.at[19];
        if (chunks && count && reinterpret_cast<BYTE*>(count) == reinterpret_cast<BYTE*>(chunks) + 20 &&
            indexOffset == 12 && anchorOffset >= 0x38 && anchorOffset <= 0x58 &&
            rectOffset >= 0x80 && rectOffset <= 0xc0 && *reinterpret_cast<int*>(Dimensions.at + 3) == rectOffset + 8 &&
            (rectOffset % 4 == 0) && (anchorOffset % 4 == 0))
        {
            InstallFeature("Camera and widget layout", { Detour(Projection, &Project, &project),
                Detour(Add, &AddWidget, &addWidget) });
            return true;
        }
    }
    Log("Camera, widgets and console unavailable because the viewport layout checks failed.");
    return true;
}

static DWORD WINAPI Install(void* arg)
{
    HMODULE module = static_cast<HMODULE>(arg);
    char path[MAX_PATH]{};
    if (!StartLog(module)) return 0;
    if (GetModuleFileNameA(module, path, MAX_PATH) >= MAX_PATH) return 0;
    char* separator = strrchr(path, '\\');
    if (!separator || separator - path + sizeof("\\Kena.Ultrawide.ini") > sizeof(ini)) return 0;
    *separator = 0;
    sprintf_s(ini, "%s\\Kena.Ultrawide.ini", path);
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    enableConsole = GetPrivateProfileIntA("General", "EnableConsole", 1, ini) != 0;
    Log("Kena: Bridge of Spirits ultrawide fix " FIX_VERSION ", built " __DATE__ " " __TIME__ ". Tested game version 2.08.");
    Log("Kena.Ultrawide.ini %s. EnableConsole=%d. Startup movie skip automatic.",
        GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES ? "missing, using defaults" : "found", enableConsole);
    const int lens = LensSettings();
    Log("DisableChromaticAberration=%d, DisableVignette=%d. FPS limit and VSync use Kena's settings.", lens & 1, lens >> 1);
    ReadDisplay();
    Log("Starting gameplay FOV multiplier %.2f.", fovPercent / 100.0);
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start(module, L"UnrealWindow", Log);
    MH_STATUS status = MH_Initialize();
    if (status == MH_OK) { WaitForGameCode(Find, Targets, _countof(Targets)); }
    else { Log("MinHook failed to start (%s). No changes applied.", MH_StatusToString(status)); }
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) monitor.stop();
    if (reason != DLL_PROCESS_ATTACH) { return TRUE; }
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (_stricmp(FileName(path), "Kena-Win64-Shipping.exe")) { return FALSE; }
    DisableThreadLibraryCalls(module);
    HANDLE thread = CreateThread(nullptr, 0, Install, module, 0, nullptr);
    if (!thread) return FALSE;
    CloseHandle(thread);
    return TRUE;
}
