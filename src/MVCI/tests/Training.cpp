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
    {{}, "CanvasPanel_Menu0"}, {{}, "CanvasPanel_Sub"}, {{}, "WD_OptionListCursor"}, {{}, "Footer"}
};
struct Object { BYTE pad[16]; BYTE* type; int name; };
struct Anchors { float left, top, right, bottom; };
struct Slot
{
    Object object;
    BYTE pad[0x30 - sizeof(Object)];
    BYTE* child;
    BYTE gap[8];
    Anchors anchors;
    int writes;
};
static_assert(offsetof(Object, name) == 0x18 && offsetof(Slot, child) == 0x30);
static_assert(offsetof(Slot, anchors) == 0x40 && offsetof(Slot, writes) == 0x50);

static Object types[3];
struct Group
{
    alignas(8) BYTE widget[0x198]{}, tree[0x30]{}, root[0x128]{};
    Object children[4]{};
    Slot slots[4]{};
    BYTE* entries[4]{};

    Group()
    {
        *(BYTE**)(widget + 0x10) = (BYTE*)&types[0];
        *(BYTE**)(widget + 0x190) = tree;
        *(BYTE**)(tree + 0x28) = root;
        *(BYTE**)(root + 0x10) = (BYTE*)&types[1];
        *(BYTE***)(root + 0x118) = entries;
        for (int i = 0; i < 4; ++i)
        {
            children[i].name = 3 + i;
            slots[i].object.type = (BYTE*)&types[2];
            slots[i].child = (BYTE*)&children[i];
        }
    }
};

static bool Near(float a, float b) { return fabsf(a - b) < 0.00001f; }

struct Layout
{
    float left, right; // root in client pixels
    float inset[3];    // child anchors relative to root width
    int writes;
};

static Layout Place(Group& group, int width, int missing, bool setter)
{
    g_windowWidth = width;
    g_windowHeight = 1080;
    SetSlotAnchors.at = setter ? (BYTE*)&MockSetter : nullptr;
    SetSlotAnchors.matches = setter ? 1 : 0;
    int count = 0;
    for (int i : { 3, 2, 0, 1 })
    {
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
        RequireTest(Near(a.left, a.right) && a.top == 0 && a.bottom == 0, "child extent");
        if (i == missing || i == 3) RequireTest(!slot.writes, "absent control or footer written");
        if (i < 3) result.inset[i] = a.left;
        result.writes += slot.writes;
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

static int differences;

static void Check(Group& reused, int width, int missing = -1, bool setter = true)
{
    Group rebuilt;
    Layout actual = Place(reused, width, missing, setter);
    Layout fresh = Place(rebuilt, width, missing, setter);
    bool complete = missing == -1 && setter;
    float edge = (width - 1920) / 2.f; // fixed 1080p reference
    float left = complete ? 0 : edge;
    printf("%dx1080 %s%s root reused=[%.1f,%.1f] fresh=[%.1f,%.1f] writes=%d/%d\n", width,
        missing >= 0 ? "missing " : "",
        !setter ? "no setter" : complete ? "complete" : names[3 + missing].text,
        actual.left, actual.right, fresh.left, fresh.right, actual.writes, fresh.writes);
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
    for (int i = 0; i < 3; ++i) types[i].name = i;
    g_menuAnchors = [](BYTE*, float* a) {
        a[0] = a[1] = 0;
        a[2] = a[3] = 1;
        return a;
    };
    RequireTest(((BYTE*)&MockSetter)[31] == offsetof(Slot, anchors), "mock setter offset");

    puts("Anchor geometry only. Values are reused/fresh. No rendering or hit testing.");
    Group normal;
    for (int width : { 1920, 5760, 1920 }) Check(normal, width);
    puts("PASS complete resize and fresh controls");
    for (int missing : { 0, 1, 2, -1 })
    {
        Group group;
        Check(group, 5760);
        for (int width : { 5760, 3840, 1920, 5760 }) Check(group, width, missing, missing != -1);
        for (int width : { 5760, 1920, 5760 }) Check(group, width);
    }
    Group mixed;
    Check(mixed, 5760);
    puts("Mixed lifetime control: rebuild only the cursor slot, retain Menu0 and omit Sub");
    Slot* cursor = new (&mixed.slots[2]) Slot{};
    cursor->object.type = (BYTE*)&types[2];
    cursor->child = (BYTE*)&mixed.children[2];
    Check(mixed, 5760, 1);
    Check(mixed, 5760);
    Check(mixed, 1920);
    printf("PASS root bounds, no subset writes and recovery. Fallback differences: %d\n", differences);
    if (selfTest) puts("Self-test reports fallback differences without requiring or rejecting them.");
    else puts(differences ? "FAIL reused and fresh fallback anchors differ" : "PASS fallback parity");
    return !selfTest && differences ? 2 : 0;
}
