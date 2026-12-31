// Compile the actual menu hook into a console test. No DLL load, game or hook installation.
#include "../dllmain.cpp"
#include <cstddef>
#include <new>

extern "C" void MockSetter(BYTE*, const float*);

static void RequireTest(bool ok, const char* message)
{
    if (ok) return;
    fprintf(stderr, "FAIL: %s\n", message);
    exit(1);
}

// Minimal UE 4.15 objects for ObjectName, ClassName and the widget tree walk.
struct Name { BYTE pad[16]; char text[48]; };
static Name names[] = {
    {{}, "WD_PauseMenu_Training_C"}, {{}, "CanvasPanel"}, {{}, "CanvasPanelSlot"},
    {{}, "CanvasPanel_Menu0"}, {{}, "CanvasPanel_Sub"}, {{}, "WD_OptionListCursor"}, {{}, "Footer"},
    {{}, "WD_CommandList_C"}, {{}, "CanvasPanel_PageNavi"}, {{}, "WD_KeyConfBranch_C"},
    {{}, "WD_KeyboardConf_C"}, {{}, "WD_OptionListCursor_C"},
    {{}, "WD_KeyboardConfMain_C"}, {{}, "WD_KeyConfMain_C"}, {{}, "WD_KeyboardConfMain"}, {{}, "WD_KeyConfMain"},
    {{}, "Image"}, {{}, "Image_BG"}, {{}, "BackgroundBlur"},
    {{}, "WD_PauseMenu_Versus_C"}, {{}, "WD_PauseMenu_Arcade_C"}, {{}, "WD_PauseMenu_Unknown_C"},
    {{}, "WD_PauseCommon_C"}, {{}, "WD_PauseCommon"}, {{}, "CanvasPanel_Footer"},
    {{}, "WD_CollectionTop_C"}, {{}, "WD_ArtTop_New_C"}, {{}, "WD_MovisTop_C"},
    {{}, "WD_DBTop_C"}, {{}, "WD_VoiceTop_C"}, {{}, "WD_BgmTop_C"},
    {{}, "CanvasPanel_Menu1"}, {{}, "CanvasPanel_List"}, {{}, "WD_CollectCursor_C"}, {{}, "WD_CollectCursor"},
    {{}, "CanvasPanelBox"}, {{}, "WD_ArtCursor_C"}, {{}, "DW_ArtCursor"}, {{}, "WD_ArtDetail_C"}, {{}, "WD_ArtDetail"},
    {{}, "Image_ListBG"}, {{}, "WD_DB_ChaList_C"}, {{}, "WD_ChaList_DB"}
};
enum { PanelClass = 1, MenuName = 3, CursorName = 5, CommandListName = 7, PageNaviName, KeyBranchName, KeyboardName,
    CursorClass, KeyboardMainClass, KeyMainClass, KeyboardMainName, KeyMainName, ImageClass, BackgroundName, BlurClass,
    VersusClass, ArcadeClass, UnknownPauseClass, CommonClass, CommonName, FooterName,
    CollectionClass, ArtClass, MoviesClass, DatabaseClass, VoiceClass, BgmClass,
    CollectionMenuName, ListName, CollectCursorClass, CollectCursorName, ArtBoxName, ArtCursorClass, ArtCursorName,
    ArtDetailClass, ArtDetailName, ListBgName, DbListClass, DbListName };
struct Object { BYTE pad[16]; BYTE* type; int name; };
struct Anchors { float left, top, right, bottom; };
struct Child
{
    Object object;
    BYTE pad[0x30 - sizeof(Object)];
    BYTE* slot;
    BYTE gap[0xb0 - 0x38];
    float translationX;
};
struct Slate { BYTE pad[0x80]; Anchors anchors; };
struct Slot
{
    Object object;
    BYTE pad[0x28 - sizeof(Object)];
    BYTE* parent;
    BYTE* child;
    float x, y, width, height;
    Anchors anchors;
    int writes;
    BYTE gap2[12];
    Slate* live;
};
static_assert(offsetof(Slot, live) == 0x68 && offsetof(Slate, anchors) == 0x80);
static_assert(offsetof(Object, name) == 0x18 && offsetof(Slot, child) == 0x30);
static_assert(offsetof(Slot, anchors) == 0x48 && offsetof(Slot, writes) == 0x58);
static_assert(offsetof(Slot, width) == 0x40 && offsetof(Child, translationX) == 0xb0);

static Object types[_countof(names)];
struct Group
{
    alignas(8) BYTE widget[0x230]{}, tree[0x30]{}, root[0x128]{};
    Child children[5]{};
    Slot slots[5]{};
    Slate live[5]{};
    BYTE* entries[5]{};

    explicit Group(int type = 0)
    {
        *(BYTE**)(widget + 0x10) = (BYTE*)&types[type];
        *(BYTE**)(widget + 0x190) = tree;
        *(BYTE**)(tree + 0x28) = root;
        *(BYTE**)(root + 0x10) = (BYTE*)&types[1];
        *(BYTE***)(root + 0x118) = entries;
        *(int*)(root + 0x124) = _countof(entries);
        slots[0].width = 1920;
        for (int i = 0; i < _countof(entries); ++i)
        {
            children[i].object.type = (BYTE*)&types[i == 2 ? CursorClass : 1];
            children[i].object.name = 3 + i;
            slots[i].parent = root;
            slots[i].live = &live[i];
            children[i].slot = (BYTE*)&slots[i];
            slots[i].object.type = (BYTE*)&types[2];
            slots[i].child = (BYTE*)&children[i];
        }
    }

    void SetChild(int i, int cls, int name, float x, float y, float w, float h, Anchors anchors = {})
    {
        children[i].object.type = (BYTE*)&types[cls];
        children[i].object.name = name;
        Slot& slot = slots[i];
        slot.x = x;
        slot.y = y;
        slot.width = w;
        slot.height = h;
        slot.anchors = live[i].anchors = anchors;
        entries[i] = (BYTE*)&slot;
        *(int*)(root + 0x120) = i + 1;
    }
};

static bool Near(float a, float b) { return fabsf(a - b) < 0.00001f; }

struct Layout
{
    float left, right; // root in client pixels
    float inset[3];    // child anchors relative to root width
    int writes, restores;
};

static Layout Place(Group& group, int width, int missing, bool setter, int height = 1080)
{
    g_windowWidth = width;
    g_windowHeight = height;
    SetSlotAnchors.at = setter ? (BYTE*)&MockSetter : nullptr;
    SetSlotAnchors.matches = setter ? 1 : 0;
    float before[4]{};
    int count = 0;
    for (int i : { 3, 2, 0, 1 })
    {
        before[i] = group.slots[i].anchors.left;
        group.slots[i].writes = 0;
        if (i != missing) group.entries[count++] = (BYTE*)&group.slots[i];
    }
    *(int*)(group.root + 0x120) = count;
    float root[4]{};
    RequireTest(MenuAnchorsHook(group.widget, root) == root, "anchor return");
    RequireTest(root[1] == 0 && root[3] == 1, "vertical root bounds");
    Layout result{ root[0] * width, root[2] * width };
    for (int i = 0; i < 4; ++i)
    {
        const Slot& slot = group.slots[i];
        const Anchors& a = slot.anchors;
        if (slot.live) RequireTest(!memcmp(&a, &slot.live->anchors, sizeof(a)), "Slate disagrees with saved anchors");
        RequireTest(Near(a.left, a.right) && a.top == 0 && a.bottom == 0, "child extent");
        if (i == missing || i == 3) RequireTest(!slot.writes, "absent control or footer written");
        if (i < 3) result.inset[i] = a.left;
        if ((missing >= 0 || !setter) && i != missing && i < 3 && before[i] != 0)
        {
            RequireTest(slot.writes == 1 && a.left == 0, "retained inset not restored exactly once");
            ++result.restores;
        }
        else result.writes += slot.writes;
    }
    return result;
}

enum Issue { Residue = 1, SplitCursor = 2, SplitPanels = 4, SubsetWrite = 8 };

static int Detect(const Layout& actual, const Layout& fresh, int missing)
{
    int issues = actual.writes ? SubsetWrite : 0;
    for (int i = 0; i < 3; ++i)
    {
        if (i == missing) continue;
        if (!Near(actual.inset[i], fresh.inset[i])) issues |= Residue;
        if (i < 2 && missing != 2 && !Near(actual.inset[i], actual.inset[2])) issues |= SplitCursor;
    }
    if (missing != 0 && missing != 1 && !Near(actual.inset[0], actual.inset[1])) issues |= SplitPanels;
    return issues;
}

static void Controls()
{
    Layout clean{ 1920, 3840 };
    Layout fault = clean;
    RequireTest(!Detect(clean, clean, 1), "clean fallback flagged");
    fault.inset[0] = fault.inset[2] = 1.f / 3;
    RequireTest(Detect(fault, clean, 1) == Residue, "shared residual inset missed");
    fault.inset[2] = 0;
    RequireTest(Detect(fault, clean, 1) == (Residue | SplitCursor), "split cursor missed");
    RequireTest(Detect(fault, clean, 2) == (Residue | SplitPanels), "split panels missed");
    RequireTest(!Detect(fault, clean, 0), "absent control flagged");
    fault = clean;
    fault.writes = 1;
    RequireTest(Detect(fault, clean, 1) == SubsetWrite, "subset write missed");
    puts("PASS detector controls: clean, stale, split cursor, split panels, absent, subset write");
}

static void Adverse()
{
    Group group;
    Place(group, 5760, -1, false);
    SetSlotAnchors.at = (BYTE*)&MockSetter;
    SetSlotAnchors.matches = 2;
    RequireTest(!PlaceTrainingControls(group.widget, .25f), "ambiguous setter accepted");
    BYTE invalid[32]{};
    SetSlotAnchors.matches = 1;
    SetSlotAnchors.at = invalid;
    RequireTest(!PlaceTrainingControls(group.widget, .25f), "invalid displacement accepted");
    for (const Slot& slot : group.slots) RequireTest(!slot.writes, "invalid target wrote");

    group.slots[1].live = nullptr;
    Place(group, 5760, -1, true);
    group.children[1].slot = nullptr;
    Layout detached = Place(group, 3840, -1, true);
    RequireTest(Near(detached.left, 960) && detached.writes == 2 && !group.slots[1].writes &&
        !detached.inset[0] && !detached.inset[2], "detached child rollback");
    group.children[1].slot = (BYTE*)&group.slots[1];
    Place(group, 5760, -1, true);
    group.slots[1].parent = nullptr;
    RequireTest(!PlaceTrainingControls(group.widget, .25f) && !group.slots[1].writes, "wrong parent");
    group.slots[1].parent = group.root;
    Place(group, 5760, -1, true);
    group.slots[1].anchors = { .1f, 0, .1f, 0 };
    Layout changed = Place(group, 3840, -1, true);
    RequireTest(Near(changed.left, 960) && !group.slots[1].writes && Near(changed.inset[1], .1f) &&
        !changed.inset[0] && !changed.inset[2], "later game write overwritten");
    group.slots[1].anchors = {};
    RequireTest(Place(group, 3840, -1, true).writes == 3, "recovery after game reset");
    group.children[3].object.name = 3;
    Layout duplicate = Place(group, 3840, -1, true);
    RequireTest(Near(duplicate.left, 960) && duplicate.writes == 3 &&
        !duplicate.inset[0] && !duplicate.inset[1] && !duplicate.inset[2], "duplicate group");
    group.children[3].object.name = 6;
    Place(group, 5760, -1, true);
    group.entries[0] = (BYTE*)&group.slots[0];
    *(int*)(group.root + 0x120) = 1;
    RequireTest(!PlaceTrainingControls(group.widget, .25f) && !group.slots[0].anchors.left &&
        group.slots[1].anchors.left && group.slots[2].anchors.left, "single retained control");
    RequireTest(Place(group, 3840, -1, true).writes == 3, "recovery after single control");
    Group unrelated;
    static Object other{};
    other.name = 6;
    *(BYTE**)(unrelated.widget + 0x10) = (BYTE*)&other;
    Layout menu = Place(unrelated, 3840, -1, true);
    RequireTest(!menu.writes && Near(menu.left, 960) && Near(menu.right, 2880), "unrelated menu");
    puts("PASS ambiguous/invalid setter, detached child, parent, later writes, duplicate, single, recovery and unrelated menu");
}

static void RestoreChecks()
{
    MenuSetter saved{ (BYTE*)&MockSetter };
    NativePattern pattern;
    RequireTest(!ParsePattern(SetSlotAnchors, pattern) && pattern.length == sizeof(saved.entry), "setter signature length");
    memcpy(saved.entry, saved.at, sizeof(saved.entry));
    RequireTest(saved.ForRestore() == saved.at, "unchanged setter rejected");
    saved.entry[0] ^= 1;
    RequireTest(!saved.ForRestore(), "changed setter accepted");
    static BYTE data[sizeof(saved.entry)];
    memcpy(data, saved.entry, sizeof(data));
    saved.at = data;
    RequireTest(!saved.ForRestore(), "data accepted as a setter");

    Group group;
    Place(group, 5760, -1, true);
    for (Slot& slot : group.slots) slot.writes = 0;
    SetSlotAnchors.at = nullptr;
    SetSlotAnchors.matches = 2;
    RequireTest(!PlaceTrainingControls(group.widget, .25f), "ambiguous lookup after placement");
    for (const Slot& slot : group.slots) RequireTest(!slot.writes, "ambiguous lookup wrote");

    // Only the first panel is still attached and holds our original inset.
    group.slots[1].anchors = group.live[1].anchors = { .1f, 0, .1f, 0 };
    group.children[2].slot = nullptr;
    SetSlotAnchors.matches = 0;
    RequireTest(!PlaceTrainingControls(group.widget, .25f), "lookup loss kept full root");
    RequireTest(group.slots[0].writes == 1 && !group.slots[0].anchors.left && !group.live[0].anchors.left &&
        !group.slots[1].writes && Near(group.slots[1].anchors.left, .1f) &&
        !group.slots[2].writes && Near(group.slots[2].anchors.left, 1.f / 3), "restored unowned control");
    puts("PASS setter validation and rollback with changed and detached controls");
}

static void CheckTrainingSlide()
{
    Group training;
    // The game's own translation covers one 1920-unit panel. The anchors cover
    // the remaining distance to the edge for both panels and the cursor.
    auto check = [&](int width, int height, float slide, float expectedX) {
        training.children[0].translationX = slide;
        Layout result = Place(training, width, -1, true, height);
        RequireTest(result.left == 0 && result.right == width, "Training backdrop moved with slide");
        for (float inset : result.inset)
            RequireTest(fabsf(inset * width - expectedX) < .01f, "Training panel or cursor slide");
        RequireTest(training.children[0].translationX == slide, "game animation overwritten");
    };
    check(5760, 1080, 0, 1920);
    check(5760, 1080, 960, 2880);
    check(5760, 1080, 1920, 3840);
    check(2560, 1080, 1920, 640);
    check(1920, 1080, 1920, 0);
    check(1920, 1200, 960, 0);
    check(1920, 1200, 0, 0);
    check(5760, 1080, -1920, 0);
    check(5760, 1080, 1921, 1920);
    training.slots[0].width = 0;
    check(5760, 1080, 960, 1920);
    training.slots[0].width = 1920;
    check(5760, 1080, 0, 1920);
    puts("PASS Training slide, resize and return");
}

static void CheckMatchPause(int type)
{
    // Direct children and authored offsets from pause31/run-102608. Only Versus has the last canvas.
    enum { Common, Footer, Menu, Cursor, Extra };
    const bool versus = type == VersusClass;
    const int count = versus ? 5 : 4;
    Group group(type);
    group.SetChild(Common, CommonClass, CommonName, 0, 0, 0, 0, { 0, 0, 1, 1 });
    group.SetChild(Footer, PanelClass, FooterName, -960, 914, 1920, 130, { .5f, 0, .5f, 0 });
    group.SetChild(Menu, PanelClass, MenuName, 0, 158, 1920, 756);
    group.SetChild(Cursor, CursorClass, CursorName, 104, 166, 100, 30);
    if (versus) group.SetChild(Extra, PanelClass, PanelClass, 0, 0, 1920, 1080);

    auto check = [&](int width, int height, float edge, float slide = 0, bool fallback = false,
                     int missing = -1, bool setter = true) {
        g_windowWidth = width;
        g_windowHeight = height;
        SetSlotAnchors.at = setter ? (BYTE*)&MockSetter : nullptr;
        SetSlotAnchors.matches = setter ? 1 : 0;
        group.children[Menu].translationX = slide;
        Slot before[5];
        int attached = 0;
        for (int i = 0; i < count; ++i)
        {
            before[i] = group.slots[i];
            group.slots[i].writes = 0;
            if (i != missing) group.entries[attached++] = (BYTE*)&group.slots[i];
        }
        *(int*)(group.root + 0x120) = attached;
        float root[4]{};
        float side = fallback ? edge / width : 0;
        RequireTest(MenuAnchorsHook(group.widget, root) == root && Near(root[0], side) && !root[1] &&
            Near(root[2], 1 - side) && root[3] == 1, "match pause shading bounds");
        RequireTest(group.children[Menu].translationX == slide, "match slide overwritten");
        for (int i = 0; i < count; ++i)
        {
            const Slot& slot = group.slots[i];
            Anchors expected = before[i].anchors;
            bool move = i >= Menu && i != missing;
            if (move)
            {
                float x = fallback ? 0 : edge;
                if (i != Extra) x += x * slide / 1920;
                expected = { x / width, 0, x / width, 0 };
            }
            const Anchors& a = slot.anchors;
            RequireTest(Near(a.left, expected.left) && Near(a.right, expected.right) &&
                a.top == expected.top && a.bottom == expected.bottom &&
                !memcmp(&a, &slot.live->anchors, sizeof(a)), "match child placement or Slate mismatch");
            RequireTest(!memcmp(&before[i].x, &slot.x, 4 * sizeof(float)), "match offsets overwritten");
            RequireTest(slot.writes == (move && !Near(before[i].anchors.left, expected.left)),
                "match unchanged, missing or detached slot written");
        }
    };

    // An identical tree under a different class must keep the regular 16:9 menu area.
    *(BYTE**)(group.widget + 0x10) = (BYTE*)&types[UnknownPauseClass];
    check(5760, 1080, 1920, 0, true);
    *(BYTE**)(group.widget + 0x10) = (BYTE*)&types[type];
    check(5760, 1080, 1920, 0, true, -1, false);
    check(1920, 1200, 0);
    check(1920, 1080, 0);
    check(2560, 1080, 320);
    check(3840, 1080, 960);
    check(5760, 1080, 1920);
    group.slots[Cursor].x = 74;
    group.slots[Cursor].y = 208;
    check(5760, 1080, 1920, 1920);
    group.slots[Cursor].x = versus ? 630.9f : 644.2f;
    group.slots[Cursor].y = 166;
    check(5760, 1080, 1920, versus ? 354.8f : 365.4f);
    group.slots[Cursor].x = 104;
    check(5760, 1080, 1920);
    check(5760, 1080, 1920, -1920);
    check(5760, 1080, 1920);
    check(3840, 1080, 960);
    check(2560, 1080, 320);
    check(1920, 1080, 0);
    check(1920, 1200, 0);
    check(5760, 1080, 1920);
    for (int missing = 0; missing < count; ++missing)
    {
        if (missing == Footer) continue;
        check(3840, 1080, 960, 0, true, missing);
        check(2560, 1080, 320);
        check(5760, 1080, 1920);
    }
    check(5760, 1080, 1920, 0, true, -1, false);
    group.slots[Common].x = 1;
    check(5760, 1080, 1920, 0, true);
    group.slots[Common].x = 0;
    group.slots[Common].anchors.right = group.live[Common].anchors.right = .5f;
    check(5760, 1080, 1920, 0, true);
    group.slots[Common].anchors.right = group.live[Common].anchors.right = 1;
    if (versus)
    {
        group.slots[Extra].width = 960;
        check(5760, 1080, 1920, 0, true);
        group.slots[Extra].width = 1920;
    }
    check(5760, 1080, 1920);
    check(1920, 1200, 0);
    printf("PASS %s shading, slide, resize, fallback and recovery\n", names[type].text);
}

static void Submenus()
{
    Group list(CommandListName);
    list.children[0].object.name = PageNaviName;
    Layout wide = Place(list, 5760, -1, true);
    RequireTest(wide.left == 0 && wide.right == 5760 && wide.writes == 1 &&
        Near(wide.inset[0], 1.f / 3) && !wide.inset[1] && !wide.inset[2], "Command List root and page arrows");
    RequireTest(!Place(list, 5760, -1, true).writes, "stationary arrows rewritten");
    Layout resized = Place(list, 2560, -1, true);
    RequireTest(!resized.left && resized.right == 2560 && Near(resized.inset[0], .125f), "resized arrows");
    auto fitted = [](const Layout& a) {
        return fabsf(a.left - 1920) < .01f && fabsf(a.right - 3840) < .01f && !a.writes;
    };
    Layout lost = Place(list, 5760, -1, false);
    RequireTest(fitted(lost) && lost.restores == 1 && !lost.inset[0], "Command List setter loss");
    RequireTest(fitted(Place(list, 5760, 0, true)), "missing arrows");
    list.slots[0].parent = nullptr;
    RequireTest(fitted(Place(list, 5760, -1, true)), "wrong arrow parent");
    list.slots[0].parent = list.root;
    list.children[0].object.type = (BYTE*)&types[CursorClass];
    RequireTest(fitted(Place(list, 5760, -1, true)), "wrong arrow panel class");
    list.children[0].object.type = (BYTE*)&types[1];
    RequireTest(Near(Place(list, 5760, -1, true).inset[0], 1.f / 3), "arrow recovery");
    RequireTest(!Place(list, 1920, -1, true).inset[0], "arrows retained wide inset at 16:9");
    Layout tall = Place(list, 1920, -1, true, 1200);
    // The arrow centres are 120 and 1800 units across a 1920 x 1080 panel.
    float left = tall.inset[0] * 1920 + 120 * (1200.f / 1080);
    float right = tall.inset[0] * 1920 + 1800 * (1200.f / 1080);
    RequireTest(!tall.left && tall.right == 1920 && left > 22 && right < 1898 &&
        fabsf(left + right - 1920) < .01f, "Command List arrows clipped at 16:10");
    Layout tallLost = Place(list, 1920, -1, false, 1200);
    RequireTest(!tallLost.left && tallLost.right == 1920 && tallLost.restores == 1 && !tallLost.inset[0],
        "Command List narrow fallback changed the backdrop or retained a negative inset");
    RequireTest(Near(Place(list, 5760, -1, true).inset[0], 1.f / 3), "arrows after tall fallback");

    Group branch(KeyBranchName);
    Layout backdrop = Place(branch, 5760, -1, true);
    RequireTest(!backdrop.left && backdrop.right == 5760 && !backdrop.writes, "Controller Settings backdrop");
    auto original = g_menuAnchors;
    g_menuAnchors = [](BYTE*, float* a) {
        a[0] = a[1] = a[2] = a[3] = 0;
        return a;
    };
    Group keyboard(KeyboardName), unrelated(6);
    *(float*)(keyboard.widget + 0x1f0) = 50;
    for (int width : { 5760, 2560, 1920, 5760 })
    {
        g_windowWidth = width;
        float a[4]{};
        MenuAnchorsHook(keyboard.widget, a);
        RequireTest(fabsf(a[0] * width - (width - 1920) / 2.f) < .01f && a[0] == a[2] &&
            !a[1] && !a[3] && *(float*)(keyboard.widget + 0x1f0) == 50, "keyboard placement");
        MenuAnchorsHook(unrelated.widget, a);
        RequireTest(!a[0] && !a[1] && !a[2] && !a[3], "unrelated corner widget moved");
    }
    g_menuAnchors = original;
    puts("PASS Command List backdrop, arrows and fallback, Controller Settings backdrop and keyboard placement");
}

static void CheckControllerShading()
{
    Group branch(KeyBranchName), keyboard(KeyboardMainClass), pad(KeyMainClass);
    Group* panels[] = { &keyboard, &pad };
    const Anchors full{ 0, 0, 1, 1 };
    // The branch contains two full-size panels. Each owns a fixed image and a stretched blur.
    *(int*)(branch.root + 0x120) = 2;
    for (int i = 0; i < 2; ++i)
    {
        Group& panel = *panels[i];
        Slot& slot = branch.slots[i];
        branch.entries[i] = (BYTE*)&slot;
        slot.width = 0;
        slot.anchors = branch.live[i].anchors = full;
        slot.child = panel.widget;
        *(BYTE**)(panel.widget + 0x30) = (BYTE*)&slot;
        *(int*)(panel.widget + 0x18) = i ? KeyMainName : KeyboardMainName;
        panel.widget[0x91] = i ? 2 : 0;
        *(int*)(panel.root + 0x120) = 2;
        panel.entries[0] = (BYTE*)&panel.slots[0];
        panel.entries[1] = (BYTE*)&panel.slots[1];
        panel.children[0].object.type = (BYTE*)&types[ImageClass];
        panel.children[0].object.name = BackgroundName;
        panel.slots[0].height = 1080;
        panel.children[1].object.type = (BYTE*)&types[BlurClass];
        panel.children[1].object.name = BlurClass;
        panel.slots[1].anchors = panel.live[1].anchors = full;
    }
    SetSlotAnchors.at = (BYTE*)&MockSetter;
    SetSlotAnchors.matches = 1;
    auto check = [&](int width, int height, float keyboardRight, float padRight) {
        g_windowWidth = width;
        g_windowHeight = height;
        float root[4]{};
        float expected[] = { keyboardRight, padRight };
        float before[] = { keyboard.slots[0].anchors.right, pad.slots[0].anchors.right };
        MenuAnchorsHook(branch.widget, root);
        RequireTest(!memcmp(root, &full, sizeof(full)), "Controller Settings branch narrowed");
        for (int i = 0; i < 2; ++i)
        {
            Group& panel = *panels[i];
            Slot& image = panel.slots[0];
            const Anchors& a = image.anchors;
            RequireTest(!a.left && !a.top && !a.bottom && Near(a.right, expected[i]) &&
                !memcmp(&a, &panel.live[0].anchors, sizeof(a)), "controller background anchors");
            RequireTest(image.writes == !Near(before[i], expected[i]), "controller background write count");
            image.writes = 0;
            for (Slot* other : { &branch.slots[i], &panel.slots[1] })
            {
                RequireTest(!other->writes && !memcmp(&other->anchors, &full, sizeof(full)) &&
                    !memcmp(&other->live->anchors, &full, sizeof(full)), "controller parent or blur changed");
            }
        }
    };
    check(5760, 1080, 4.f / 3, 4.f / 3);
    keyboard.widget[0x91] = 2;
    pad.widget[0x91] = 0;
    check(2560, 1080, 1.75f, 1.75f);
    check(2560, 1080, 1.75f, 1.75f);
    check(1920, 1080, 0, 0);
    check(5760, 1080, 4.f / 3, 4.f / 3);
    check(1920, 1200, 0, 0);

    keyboard.children[0].slot = nullptr;
    *(BYTE**)(pad.widget + 0x10) = (BYTE*)&types[KeyboardName];
    check(5760, 1080, 0, 0);
    keyboard.children[0].slot = (BYTE*)&keyboard.slots[0];
    *(BYTE**)(pad.widget + 0x10) = (BYTE*)&types[KeyMainClass];
    keyboard.children[0].object.type = (BYTE*)&types[BlurClass];
    *(BYTE**)(pad.widget + 0x30) = nullptr;
    check(5760, 1080, 0, 0);
    keyboard.children[0].object.type = (BYTE*)&types[ImageClass];
    *(BYTE**)(pad.widget + 0x30) = (BYTE*)&branch.slots[1];
    keyboard.slots[0].width = 960;
    pad.slots[0].height = 540;
    check(5760, 1080, 0, 0);
    keyboard.slots[0].width = 1920;
    pad.slots[0].height = 1080;
    check(5760, 1080, 4.f / 3, 4.f / 3);
    keyboard.slots[0].anchors.right = keyboard.live[0].anchors.right = .5f;
    check(2560, 1080, .5f, 1.75f);
    check(1920, 1080, .5f, 0);
    puts("PASS Controller Settings nested shading, resize, ownership and independent restoration");
}

static void CheckCollection(int type)
{
    // Representative slots from blur31/run-110052. The database blur and Art tint already stretch.
    const bool top = type == CollectionClass, art = type == ArtClass, database = type == DatabaseClass;
    const Anchors full{ 0, 0, 1, 1 }, detail{ .5f, 0, .5f, 0 };
    Group page(type), list(DbListClass);
    if (art)
    {
        page.SetChild(0, PanelClass, ArtBoxName, 100, 200, 1720, 880);
        page.SetChild(1, ArtCursorClass, ArtCursorName, 84, 184, 400, 290);
        page.SetChild(2, ImageClass, BackgroundName, 0, 0, 0, 0, full);
    }
    else
    {
        page.SetChild(0, PanelClass, type == VoiceClass ? ListName : CollectionMenuName,
            90, top ? 212.f : 250.f, top ? 1134.f : 1000.f, 708);
        page.SetChild(1, CollectCursorClass, CollectCursorName, 24, top ? 200.f : 239.f, top ? 710.f : 100.f, top ? 84.f : 30.f);
        page.SetChild(2, ImageClass, ListBgName, -68, -66, 884, 1220);
    }
    if (top)
    {
        page.SetChild(3, DbListClass, DbListName, 0, 0, 1920, 1080);
        page.slots[3].child = list.widget;
        *(BYTE**)(list.widget + 0x30) = page.entries[3];
        *(int*)(list.widget + 0x18) = DbListName;
        list.SetChild(0, PanelClass, ListName, 90, 250, 598, 708);
        list.SetChild(1, ImageClass, ListBgName, -68, -66, 884, 1220);
    }
    else if (database) page.SetChild(3, BlurClass, BlurClass, 0, 0, 0, 0, full);
    else page.SetChild(3, BlurClass, BlurClass, 0, 0, 1920, 1080);
    constexpr float artOffset = -960.9609375f;
    if (art) page.SetChild(4, ArtDetailClass, ArtDetailName, artOffset, 0, 1920, 1080, detail);

    auto check = [&](int width, bool setter = true) {
        g_windowWidth = width;
        g_windowHeight = 1080;
        SetSlotAnchors.at = setter ? (BYTE*)&MockSetter : nullptr;
        SetSlotAnchors.matches = setter ? 1 : 0;
        float root[4]{};
        MenuAnchorsHook(page.widget, root);
        float edge = (width - 1920) / 2.f;
        float side = setter ? edge / width : 0;
        float fallback = setter ? 0 : edge / width;
        RequireTest(Near(root[0], fallback) && !root[1] && Near(root[2], 1 - fallback) && root[3] == 1,
            "Collection parent bounds");
        auto expect = [](const Slot& slot, Anchors expected) {
            const Anchors& a = slot.anchors;
            RequireTest(Near(a.left, expected.left) && a.top == expected.top && Near(a.right, expected.right) &&
                a.bottom == expected.bottom && !memcmp(&a, &slot.live->anchors, sizeof(a)), "Collection child anchors");
        };
        // Stretched slots treat width as a right margin. Keep the list's right edge 816 units into the menu.
        Anchors centred{ side, 0, side, 0 };
        Anchors band{ 0, 0, side ? (edge + 816 + 884) / width : 0, 0 };
        Anchors stretched{ 0, 0, side ? 1 + 1920.f / width : 0, 0 };
        expect(page.slots[0], centred);
        expect(page.slots[1], centred);
        expect(page.slots[2], art ? full : band);
        expect(page.slots[3], database ? full : stretched);
        if (art) expect(page.slots[4], side ? Anchors{ -artOffset / width, 0, stretched.right, 0 } : detail);
        if (top)
        {
            expect(list.slots[0], centred);
            expect(list.slots[1], band);
        }
        RequireTest(!(art && page.slots[2].writes) && !(database && page.slots[3].writes),
            "Collection existing stretch overwritten");
    };
    check(5760, false);
    for (int width : { 1920, 2560, 3840, 5760, 2560 }) check(width);
    check(5760, false);
    check(5760);
    check(1920);
    printf("PASS %s shading, controls, resize and setter recovery\n", names[type].text);
}

static int differences;

static void Check(Group& reused, int width, int missing = -1, bool setter = true)
{
    Group rebuilt;
    Layout actual = Place(reused, width, missing, setter);
    Layout fresh = Place(rebuilt, width, missing, setter);
    bool complete = missing == -1 && setter;
    float edge = (width - 1920) / 2.f; // fixed 1080p reference
    float left = complete ? 0 : edge;
    printf("%dx1080 %s%s root reused=[%.1f,%.1f] fresh=[%.1f,%.1f] writes=%d/%d restores=%d/%d\n", width,
        missing >= 0 ? "missing " : "",
        !setter ? "no setter" : complete ? "complete" : names[3 + missing].text,
        actual.left, actual.right, fresh.left, fresh.right, actual.writes, fresh.writes, actual.restores, fresh.restores);
    for (const Layout* layout : { &actual, &fresh })
    {
        RequireTest(fabsf(layout->left - left) < .01f && fabsf(layout->right - (width - left)) < .01f,
            "root shading bounds");
    }
    for (int i = 0; i < 3; ++i)
    {
        if (i == missing) continue;
        float x = actual.left + actual.inset[i] * (actual.right - actual.left);
        float baseline = fresh.left + fresh.inset[i] * (fresh.right - fresh.left);
        printf("  %s inset=%.6f/%.6f anchorX=%.1f/%.1f delta=%+.1f px\n",
            names[3 + i].text, actual.inset[i], fresh.inset[i], x, baseline, x - baseline);
        RequireTest(fabsf(baseline - edge) < .01f, "fresh child anchor");
        if (complete) RequireTest(Near(actual.inset[i], fresh.inset[i]), "complete group or recovery");
    }
    if (complete) return;
    int issues = Detect(actual, fresh, missing);
    RequireTest(!fresh.writes && !(issues & SubsetWrite), "subset write on failure");
    if (issues)
    {
        ++differences;
        printf("  DIFFERENCE residual=%d splitCursor=%d splitPanels=%d\n",
            !!(issues & Residue), !!(issues & SplitCursor), !!(issues & SplitPanels));
    }
}

int main(int argc, char** argv)
{
    bool selfTest = argc == 2 && !strcmp(argv[1], "--self-test");
    if (selfTest) Controls();
    strcpy_s(g_logPath, "fixture.log");
    BYTE* entries[_countof(names)];
    for (int i = 0; i < _countof(names); ++i) entries[i] = (BYTE*)&names[i];
    BYTE** chunks[] = { entries };
    BYTE*** list = chunks;
    g_nameList = (BYTE*)&list;
    for (int i = 0; i < _countof(types); ++i) types[i].name = i;
    g_menuAnchors = [](BYTE*, float* a) {
        a[0] = a[1] = 0;
        a[2] = a[3] = 1;
        return a;
    };
    RequireTest(((BYTE*)&MockSetter)[31] == offsetof(Slot, anchors), "mock setter offset");

    puts("Anchor geometry only. Values are reused/fresh. No rendering or hit testing.");
    puts("Setter unavailable from startup");
    Group unavailable;
    for (int width : { 5760, 3840, 1920, 5760 }) Check(unavailable, width, -1, false);
    Adverse();
    RestoreChecks();
    Group normal;
    for (int width : { 1920, 5760, 1920 }) Check(normal, width);
    puts("PASS complete resize and fresh controls");
    // Losing the discovery result after a wide fit must also undo the old inset.
    puts("Setter lookup lost after successful placement");
    Group retained;
    Check(retained, 5760);
    for (int width : { 5760, 3840, 1920, 5760 }) Check(retained, width, -1, false);
    for (int width : { 5760, 1920, 5760 }) Check(retained, width);
    for (int missing : { 0, 1, 2 })
    {
        Group group;
        Check(group, 5760);
        for (int width : { 5760, 3840, 1920, 5760 }) Check(group, width, missing);
        for (int width : { 5760, 1920, 5760 }) Check(group, width);
    }
    Group changing;
    Check(changing, 5760);
    Check(changing, 3840, 1);
    Check(changing, 5760, 0);
    Check(changing, 5760, 2);
    Check(changing, 3840);
    Check(changing, 3840);
    Group mixed;
    Check(mixed, 5760);
    puts("Mixed lifetime control: rebuild only the cursor slot, retain Menu0 and omit Sub");
    Slot* cursor = new (&mixed.slots[2]) Slot{};
    cursor->object.type = (BYTE*)&types[2];
    mixed.live[2] = {};
    cursor->live = &mixed.live[2];
    cursor->parent = mixed.root;
    cursor->child = (BYTE*)&mixed.children[2];
    Check(mixed, 5760, 1);
    Check(mixed, 5760);
    Check(mixed, 1920);
    CheckTrainingSlide();
    CheckMatchPause(VersusClass);
    CheckMatchPause(ArcadeClass);
    Submenus();
    CheckControllerShading();
    for (int type : { CollectionClass, ArtClass, MoviesClass, DatabaseClass, VoiceClass, BgmClass }) CheckCollection(type);
    printf("PASS root bounds, no subset writes and recovery. Fallback differences: %d\n", differences);
    if (selfTest) puts("Self-test reports fallback differences without requiring or rejecting them.");
    else puts(differences ? "FAIL reused and fresh fallback anchors differ" : "PASS fallback parity");
    return !selfTest && differences ? 2 : 0;
}
