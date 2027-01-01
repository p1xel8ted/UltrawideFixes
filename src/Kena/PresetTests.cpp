// Compile the actual reader, projection callback and widget layout into an offline executable.
#include "dllmain.cpp"

static int failures;
static void Check(bool ok, const char* reason)
{
    if (!ok) { printf("FAIL %s\n", reason); ++failures; }
}

// Supply only the engine objects and callbacks used by Attached, Is and Place.
struct Item { BYTE* object; BYTE flags[16]; };
struct Slot { BYTE padding[0x10]; BYTE* type; BYTE gap[0x20]; Bounds anchors; };
struct Object { BYTE padding[0x28]; BYTE* slot; };
static Slot slots[2];

static void SlotName(BYTE*, Text* text)
{
    wcscpy_s(text->data, text->capacity, L"CanvasPanelSlot");
}

static void SetAnchors(BYTE* slot, const Bounds* anchors)
{
    reinterpret_cast<Slot*>(slot)->anchors = *anchors;
}

static bool Saved(const char* key, const char* expected)
{
    char value[32];
    GetPrivateProfileStringA("Display", key, "", value, sizeof(value), ini);
    return !strcmp(value, expected);
}

static void Frame(const char* test, int w, float expectedHud, float expectedTitle)
{
    RECT client{0, 0, w, 1440};
    struct ProjectionData { BYTE padding[0x80]; RECT viewport; } data{{}, client};
    rectOffset = offsetof(ProjectionData, viewport);
    for (Slot& slot : slots) { slot.anchors = {}; }
    BYTE view[0x35]{};
    view[0x34] = 1; // Skip camera adjustments.
    Project(view, 0, nullptr, reinterpret_cast<BYTE*>(&data));
    const RECT& r = data.viewport;
    printf("%s client=%ldx%ld viewport=%ldx%ld HUD=%.7f title=%.7f\n", test,
        client.right, client.bottom, r.right, r.bottom,
        slots[0].anchors.right - slots[0].anchors.left, slots[1].anchors.right - slots[1].anchors.left);
    for (int i = 0; i < 2; ++i)
    {
        const Bounds& b = slots[i].anchors;
        float expected = i ? expectedTitle : expectedHud;
        Check(fabsf(b.right - b.left - expected) < 0.00001f && fabsf(b.left + b.right - 1) < 0.00001f,
            i ? "title anchors" : "HUD anchors");
    }
}

static void Select(const char* key, const char* value)
{
    Check(WritePrivateProfileStringA("Display", key, value, ini), "save preset");
    widthsDirty |= ReadDisplay();
}

static void MovieFrames()
{
    Widget title = tracked[1];
    tracked[1] = {};
    movie = {title.object, title.index, Kind::Movie};
    hud = ui = 16;
    width = 3200;
    height = 600;
    vertical = 1;
    Apply(movie);
    Check(Matches(Link(movie.object, 0x28), {-1, 0, 2, 1}), "movie fills 48:9 with centred menus");
    width = 1920;
    height = 1200;
    vertical = 1200.f / 1080;
    Apply(movie);
    const auto& bounds = slots[1].anchors;
    Check(bounds.left == 0 && bounds.right == 1 && fabsf(bounds.top + bounds.bottom - 1) < 0.00001f &&
        fabsf(bounds.bottom - bounds.top - vertical) < 0.00001f, "movie fills 16:10 after resize");
    vertical = 1;
    height = 1080;
    Apply(movie);
    Check(Matches(Link(movie.object, 0x28), {0, 0, 1, 1}), "movie returns to 16:9");
    movie = {};
    tracked[1] = title;
}

static void PhotoFrames()
{
    // In photo mode the gameplay HUD stays attached underneath the photo UI.
    photo = tracked[1];
    tracked[1] = {};
    rectOffset = 0x90;
    BYTE view[0x35]{};
    struct ProjectionData { BYTE pad[0x50]; float matrix[16]; RECT full, rect; } data{};
    static_assert(offsetof(ProjectionData, full) == 0x90);
    auto frame = [&](int w, int h, float zoom, bool resized = true)
    {
        width = w;
        height = h;
        data.rect = data.full = {0, 0, w, h};
        data.matrix[0] = zoom;
        data.matrix[5] = zoom * w / h;
        data.matrix[11] = 1;
        Camera(view, reinterpret_cast<BYTE*>(&data), data.full, resized);
    };
    for (int percent : {100, 135})
    {
        fovPercent = percent;
        for (float zoom : {1.111111f, 2.0f})
        {
            for (int w : {1920, 2520, 3840, 5760, 1920})
            {
                frame(w, 1080, zoom);
                Check(fabsf(data.matrix[5] - zoom * 16 / 9) < 0.00001f &&
                    fabsf(data.matrix[0] * w / 1080 - data.matrix[5]) < 0.00001f, "photo zoom and aspect");
            }
            frame(1920, 1200, zoom);
            Check(fabsf(data.matrix[5] - zoom * 1.6f) < 0.00001f, "photo keeps narrow framing");
        }
    }
    frame(1920, 1200, 1);
    frame(3200, 600, 1.6f * 600 / 3200);
    Check(fabsf(data.matrix[5] - 16.f / 9) < 0.00001f, "photo resize with stale vertical scale");
    frame(3200, 600, 1.6f * 600 / 3200, false);
    Check(fabsf(data.matrix[5] - 16.f / 9) < 0.00001f, "repeat projection during photo resize");
    frame(3200, 600, 1, false);
    Check(fabsf(data.matrix[5] - 16.f / 9) < 0.00001f, "photo settled after resize");
    frame(3200, 600, 2, false);
    Check(fabsf(data.matrix[5] - 32.f / 9) < 0.00001f, "photo zoom after resize");
    view[0x30] = 1;
    frame(3200, 600, 1);
    Check(data.matrix[0] == 1, "leave constrained photo views alone");
    view[0x30] = 0;
    Widget root = photo;
    photo = {};
    frame(3200, 600, 1);
    Check(data.matrix[5] < 3200.f / 600 && data.matrix[5] > 0, "gameplay FOV resumes on photo exit");
    tracked[1] = root;
    fovPercent = 100;
}

int main()
{
    DWORD length = GetFullPathNameA("presets.ini", MAX_PATH, ini, nullptr);
    if (!length || length >= MAX_PATH || !Saved("HUDAspect", "16:9") || !Saved("UIAspect", "16:9"))
    {
        puts("FAIL shipped HUDAspect and UIAspect must both be 16:9");
        return 1;
    }
    strcpy_s(g_logPath, "presets.log");
    Check(LensSettings() == 3 && GetPrivateProfileIntA("General", "EnableConsole", 0, ini) == 1, "shipped Unreal defaults");
    for (int mask = 0; mask < 4; ++mask)
    {
        WritePrivateProfileStringA("Post-Processing", "DisableChromaticAberration", mask & 1 ? nullptr : "0", ini);
        WritePrivateProfileStringA("Post-Processing", "DisableVignette", mask & 2 ? nullptr : "0", ini);
        Check(LensSettings() == mask, "missing and saved lens values");
        alignas(float) BYTE view[Vignette + 8]{};
        float& fringe = *reinterpret_cast<float*>(view + Fringe);
        float& vignette = *reinterpret_cast<float*>(view + Vignette);
        fringe = 0.15f;
        vignette = 0.5f;
        view[Vignette + 4] = 123;
        ApplyLens(view, mask);
        Check(fringe == (mask & 1 ? 0 : 0.15f) && vignette == (mask & 2 ? 0 : 0.5f) &&
            view[Vignette + 4] == 123, "independent lens settings");
    }
    project = [](BYTE*, BYTE, void*, BYTE*) {};
    Name.at = reinterpret_cast<BYTE*>(SlotName);
    Anchors.at = reinterpret_cast<BYTE*>(SetAnchors);
    anchorOffset = offsetof(Slot, anchors);
    Object objects[2]{};
    Item items[2]{};
    BYTE* chunk = reinterpret_cast<BYTE*>(items);
    BYTE** table = &chunk;
    chunks = &table;
    int size = 2;
    count = &size;
    for (int i = 0; i < size; ++i)
    {
        slots[i].type = objects[i].padding;
        objects[i].slot = reinterpret_cast<BYTE*>(&slots[i]);
        items[i].object = reinterpret_cast<BYTE*>(&objects[i]);
        tracked[i] = {items[i].object, i, i ? Kind::Title : Kind::Hud};
    }

    MovieFrames();
    PhotoFrames();
    hud = ui = -1; // Force the first Project call to read both shipped defaults.
    Frame("shipped 16:9", 5120, 1, 1);
    Check(hud == 16 && ui == 16, "read both 16:9 defaults");
    for (int w : {5119, 5120, 5121})
    {
        const char* next = NextWidth(21, w, 1440);
        Check(next && !strcmp(next, w == 5121 ? "32:9" : "Auto"), "shortcut after 21:9");
    }
    for (int choice : {0, -1, 32})
        Check(!strcmp(NextWidth(choice, 5120, 1440), "16:9"), "shortcut from full width");
    for (const char* key : {"HUDAspect", "UIAspect"})
    {
        printf("Testing %s\n", key);
        bool title = !strcmp(key, "UIAspect");
        auto frame = [title](const char* test, int w, float expected) {
            Frame(test, w, title ? 1 : expected, title ? expected : 1);
        };
        Select(key, "32:9");
        frame("32:9 exact", 5120, 2);
        frame("32:9 shrink", 5119, 5119.f / 2560);
        bool retained = Saved(key, "32:9") && (title ? ui : hud) == 32;
        printf("%s retained 32:9 in memory and on disk: %s\n", key, retained ? "yes" : "no");
        Check(retained, "saved 32:9 after shrink");
        frame("32:9 restore", 5120, 2);
        Check(Saved(key, "32:9"), "saved 32:9 after restore");
        frame("32:9 wider", 5121, 2);
        Select(key, "Full");
        frame("Full", 5119, 5119.0f / 2560);
        Select(key, "21:9");
        frame("21:9 exact", 3360, 1.3125f);
        frame("21:9 shrink", 3359, 3359.f / 2560);
        frame("21:9 restore", 3360, 1.3125f);
        Select(key, "16:9");
        frame("16:9", 5120, 1);
        Check((title ? ui : hud) == 16, "read fixed 16:9");
        Select(key, "Auto");
        for (int width : {3440, 5120, 7680, 3440})
            frame("Auto", width, width / 2560.f);
        Check((title ? ui : hud) == 0, "return to Auto");
        Select(key, "16:9");
    }
    printf("Kena preset failures: %d\n", failures);
    return failures ? 1 : 0;
}
