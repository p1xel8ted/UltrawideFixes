// Run Checks.ps1 beside this file with PowerShell 7.
#include <cassert>
#include "../dllmain.cpp"

static bool Near(float a, float b) { return fabsf(a - b) < .05f; }

// A small copy of the game's name table and the classes and widgets the layout code looks at.
alignas(8) static BYTE nameBlock[4096], table[16 + 8];
static int nameEnd = 2;

static unsigned AddName(const char* text)
{
    const int length = (int)strlen(text), at = nameEnd;
    *reinterpret_cast<unsigned short*>(nameBlock + at) = (unsigned short)(length << 6);
    memcpy(nameBlock + at + 2, text, length);
    nameEnd = (at + 2 + length + 1) & ~1;
    return at / 2;
}

struct Object
{
    alignas(8) BYTE data[0x400]{};
    Object(const char* name = nullptr, BYTE* type = nullptr)
    {
        if (name) At<unsigned>(data, 0x18) = AddName(name);
        At<BYTE*>(data, 0x10) = type;
    }
};

static BYTE leaf[] = { 0xC2, 0, 0 }, branch[] = { 0x40, 0x55 };
static void *holders[73], *leaves[73], *branches[73];
alignas(8) static BYTE counter[16];

struct Widget
{
    alignas(8) BYTE data[0x400]{};
    Widget(void** kind, BYTE* parent, BYTE* user = nullptr)
    {
        At<void**>(data, 0) = kind;
        At<BYTE*>(data, 0x40) = parent;
        At<BYTE*>(data, 0x48) = counter;
        At<BYTE*>(data, 0x350) = user;
    }
};

static Geometry Box(float left, float top, float width, float height, float scale)
{
    Geometry at{};
    at.width = width / scale;
    at.height = height / scale;
    at.scale = scale;
    at.left = at.moveX = left;
    at.top = at.moveY = top;
    at.matrix[0] = at.matrix[3] = scale;
    return at;
}

static bool Covers(const Geometry& at, float left, float right, float top, float bottom)
{
    const Span span(at);
    return Near(span.left, left) && Near(span.right, right) && Near(span.top, top) && Near(span.bottom, bottom);
}

// Lays out one widget and gives back where it ended up.
static Geometry Lay(BYTE* panel, Geometry panelAt, BYTE* child, Geometry childAt, bool row = false)
{
    static ArrangedList list;
    list = {};
    list.count = 2;
    list.Items()[0] = { panelAt, child, nullptr };
    list.Items()[1] = { childAt, child, nullptr };
    if (row) PlaceRow(panel, panelAt, &list, 1);
    else Place(panel, panelAt, &list, 1);
    assert(!memcmp(&list.Items()[0].at, &panelAt, sizeof(panelAt)));    // laid out by somebody else, never touched
    return list.Items()[1].at;
}

static void CheckAngles()
{
    // Same height as the 16:9 picture, more at the sides. Narrower screens keep the width.
    assert(Near(FittedAngle(90, wide, wide, 100), 90));
    assert(Near(FittedAngle(90, wide, 1.6f, 100), 90));
    assert(Near(tanf(FittedAngle(90, wide, 3200 / 600.f, 100) * halfDegrees), 3));
    assert(FittedAngle(90, wide, wide, 200) > 90 && FittedAngle(90, wide, wide, 50) < 90);
    assert(FittedAngle(170, wide, 5.33f, 200) < 180);
}

static float* FakeSize(BYTE*, float* size)
{
    size[0] = 3840;
    size[1] = 2160;
    return size;
}

// As the game works it out for something in the middle of the End Turn button, given its place on the whole screen.
static Point seen;
static void FakeDistance(BYTE*, BYTE* widget, Point pointer, Point* middle, float* distance)
{
    if (!widget) return;
    const float scale = min(screenWidth / 3840.f, screenHeight / 2160.f);
    *middle = { seen.x - (screenWidth / scale - 3840) * .5f, seen.y - (screenHeight / scale - 2160) * .5f };
    *distance = hypotf(pointer.x - middle->x, pointer.y - middle->y);
}

static void CheckDetails()
{
    distanceTo = &FakeDistance;
    BYTE widget;
    struct { int width, height, hud; float inset; } const cases[] = { { 1920, 1080, 1, 0 }, { 1920, 1200, 1, 0 }, { 1920, 1200, 0, 0 },
        { 3200, 600, 1, 3840 }, { 3200, 600, 0, 0 }, { 3200, 600, 2, 3240 }, { 3440, 1440, 1, 660 } };
    for (const auto& one : cases)
    {
        screenWidth = one.width;
        screenHeight = one.height;
        settings.hud = one.hud;
        seen = { 5000, 1700 };
        Point middle{};
        float distance = 0;
        // The pointer sits on it, measured inside the HUD.
        DistanceTo(nullptr, &widget, { seen.x - one.inset, seen.y }, &middle, &distance);
        assert(fabsf(middle.x - seen.x + one.inset) < .1f && Near(middle.y, seen.y) && distance < .2f);
        middle = { 7, 8 };
        DistanceTo(nullptr, nullptr, {}, &middle, &distance);
        assert(middle.x == 7 && middle.y == 8);
    }
    settings.hud = 1;

    // Item buttons go by the menu width instead.
    Object buttonClass("WBP_ItemBtnMini_C"), button(nullptr, buttonClass.data);
    screenWidth = 3200;
    screenHeight = 600;
    settings.ui = 0;
    Point middle{};
    float distance = 0;
    DistanceTo(button.data, &widget, seen, &middle, &distance);
    assert(fabsf(middle.x - seen.x) < .1f && distance < .2f);
    settings.ui = 1;

    // Enemies past the old edge of the screen give details once the HUD reaches them.
    Object sceneClass("WBP_Battle_HUD_EnemyStatusScene_C"), scene(nullptr, sceneClass.data), odd(nullptr, sceneClass.data);
    Point &limit = At<Point>(scene.data, 0x3F8), &other = At<Point>(odd.data, 0x3F8);
    limit = { 3840, 2160 };
    DistanceTo(scene.data, &widget, seen, &middle, &distance);
    assert(limit.x == 3840 && limit.y == 2160);
    settings.hud = 0;
    DistanceTo(scene.data, &widget, seen, &middle, &distance);
    assert(Near(limit.x, 11520) && Near(limit.y, 2160));
    other = { 5, 6 };
    DistanceTo(odd.data, &widget, seen, &middle, &distance);
    assert(other.x == 5 && other.y == 6);
    settings.hud = 1;
    screenWidth = 1920;
    screenHeight = 1200;
    DistanceTo(scene.data, &widget, seen, &middle, &distance);
    assert(Near(limit.x, 3840) && Near(limit.y, 2400));
}

// The game gives the character's place on the whole screen.
static Point character;
static float* FakePlace(void*, float* place, const float*, const float*)
{
    place[0] = character.x;
    place[1] = character.y;
    return place;
}

static void CheckDamage()
{
    float place[2];
    placeDamage = &FakePlace;
    character = { 5760, 1080 };
    screenWidth = 3200;
    screenHeight = 600;
    assert(PlaceDamage(nullptr, place, nullptr, nullptr) == place && Near(place[0], 1920) && Near(place[1], 1080));
    character = { 1920, 1200 };
    screenWidth = 1920;
    screenHeight = 1200;
    PlaceDamage(nullptr, place, nullptr, nullptr);
    assert(Near(place[0], 1920) && Near(place[1], 1080));
    screenHeight = 1080;
    PlaceDamage(nullptr, place, nullptr, nullptr);
    assert(Near(place[0], 1920) && Near(place[1], 1200));
}

static Point asked;
static void FakeEvent(BYTE*, BYTE*, void* values) { if (values) asked = *static_cast<Point*>(values); }

static void CheckPicking()
{
    sendEvent = &FakeEvent;
    Object pick("ConfirmTargetDistance"), other("OnSomethingElse");
    At<WORD>(pick.data, 0xB6) = At<WORD>(other.data, 0xB6) = sizeof(Point);
    screenWidth = 3200;
    screenHeight = 600;
    for (int hud : { 1, 0 })
    {
        // Pixel 1000, 300 as the HUD counts it.
        settings.hud = hud;
        const Point at = { (1000 - settings.Inset(false)) * 3.6f, 1080 };
        Point pointer = at;
        SendEvent(nullptr, pick.data, &pointer);
        assert(Near(asked.x, 1200) && Near(asked.y, 1080) && pointer.x == at.x && pointer.y == at.y);
        SendEvent(nullptr, other.data, &pointer);
        assert(asked.x == at.x && asked.y == at.y);
    }
    settings.hud = 1;
    SendEvent(nullptr, pick.data, nullptr);
    screenWidth = 1920;
    screenHeight = 1200;
    Point low = { 1920, 1200 };
    SendEvent(nullptr, pick.data, &low);
    assert(Near(asked.x, 1920) && Near(asked.y, 1080));
    screenHeight = 1080;
    SendEvent(nullptr, pick.data, &low);
    assert(Near(asked.x, 1920) && Near(asked.y, 1200));
}

static int Let(BYTE* script, int at, float value)
{
    script[at] = 0x0F;
    script[at + 18] = 0x1E;
    memcpy(script + at + 19, &value, 4);
    return at + 23;
}

static void CheckPrompts()
{
    BYTE script[96]{}, twice[96]{};
    int end = Let(script, Let(script, 0, 0), 1.77778f);
    Object other("CanInteract"), check("IsIconInScreen"), base("PlayerController"), type("BP_HXPlayerController_C");
    At<BYTE*>(other.data, 0x28) = check.data;
    At<BYTE*>(check.data, 0x60) = script;
    At<int>(check.data, 0x68) = end;
    At<BYTE*>(base.data, 0x48) = other.data;
    At<BYTE*>(type.data, 0x40) = base.data;
    Object player(nullptr, type.data), second(nullptr, type.data);
    float* const shape = reinterpret_cast<float*>(script + 23 + 19);
    screenWidth = 3200;
    screenHeight = 600;
    WidenPrompts(player.data);
    assert(Near(*shape, 1.77778f));
    promptsReady = true;
    WidenPrompts(nullptr);
    WidenPrompts(player.data);
    assert(Near(*shape, 5.3333f));
    screenHeight = 2000;
    WidenPrompts(second.data);
    assert(Near(*shape, 1.6f));
    // Two numbers that could be it: neither is touched.
    end = Let(twice, Let(twice, 0, 1.77778f), 2);
    At<BYTE*>(check.data, 0x60) = twice;
    At<int>(check.data, 0x68) = end;
    WidenPrompts(player.data);
    assert(*reinterpret_cast<float*>(twice + 19) == 1.77778f && Near(*shape, 1.6f));
    promptsReady = false;
}

static void CheckLayout()
{
    holderTable = holders;
    At<int>(counter, 8) = 1;
    for (int i = 0; i < 73; ++i)
    {
        leaves[i] = leaf;
        holders[i] = branches[i] = branch;
    }
    Object hudClass("RecFieldHUD"), menuClass("WBP_Mainmenu_NEW_C"), markClass("WBP_TargetSelect_C"), filmClass("WBP_EventManaWidget_C");
    Object hud(nullptr, hudClass.data), menu(nullptr, menuClass.data), mark(nullptr, markClass.data), film(nullptr, filmClass.data);
    Widget root(branches, nullptr);
    Widget hudScreen(holders, root.data, hud.data), menuScreen(holders, root.data, menu.data);
    Widget markScreen(holders, root.data, mark.data), filmScreen(holders, root.data, film.data);
    Widget panel(branches, menuScreen.data), picture(leaves, panel.data), button(leaves, panel.data), group(branches, panel.data);
    Widget inner(holders, panel.data, mark.data);

    screenWidth = 3200;
    screenHeight = 600;
    const float side = (3200 - 600 * wide) / 2, scale = 600 / 2160.f;
    const Geometry full = Box(0, 0, 3200, 600, scale), middle = Box(side, 0, 3200 - side * 2, 600, scale);

    // Screens the game puts up.
    assert(Covers(Lay(root.data, full, menuScreen.data, full), side, 3200 - side, 0, 600));
    assert(Covers(Lay(root.data, full, hudScreen.data, full), side, 3200 - side, 0, 600));
    assert(Covers(Lay(root.data, full, markScreen.data, full), 0, 3200, 0, 600));
    assert(Covers(Lay(root.data, full, filmScreen.data, full), side, 3200 - side, 0, 600));
    settings.ui = 0;
    assert(Covers(Lay(root.data, full, menuScreen.data, full), 0, 3200, 0, 600));
    assert(Covers(Lay(root.data, full, hudScreen.data, full), side, 3200 - side, 0, 600));
    assert(Covers(Lay(root.data, full, filmScreen.data, full), side, 3200 - side, 0, 600));
    settings.ui = 1;
    const Geometry popup = Box(100, 50, 300, 100, scale);
    assert(Covers(Lay(root.data, full, menuScreen.data, popup), 100, 400, 50, 150));

    // Inside a centred menu: backgrounds reach the edges, buttons and groups stay.
    At<BYTE>(panel.data, 0x3C) = 1;
    assert(Covers(Lay(panel.data, middle, picture.data, middle), 0, 3200, 0, 600));
    assert(At<BYTE>(panel.data, 0x3C) == 0);
    assert(Covers(Lay(panel.data, middle, group.data, middle), side, 3200 - side, 0, 600));
    const Geometry key = Box(side + 40, 500, 60, 60, scale);
    assert(Covers(Lay(panel.data, middle, button.data, key), side + 40, side + 100, 500, 560));
    // A mirrored background covers the same place.
    Geometry flipped = middle;
    flipped.matrix[0] = -scale;
    flipped.moveX = 3200 - side;
    assert(Covers(Lay(panel.data, middle, picture.data, flipped), 0, 3200, 0, 600));
    // Markers were worked out for the whole screen, so they go back there.
    assert(Covers(Lay(panel.data, middle, inner.data, middle), 0, 3200, 0, 600));
    assert(Covers(Lay(panel.data, middle, inner.data, key), 40, 100, 500, 560));

    // Damage numbers get the middle 16:9, whatever the HUD width.
    placeDamage = reinterpret_cast<DamagePlaceFn>(1);
    Object numberClass("WBP_Battle_HUD_DamageNum_C"), numbers(nullptr, numberClass.data);
    Widget wideHud(holders, root.data, hud.data), hudPanel(branches, wideHud.data), numberScreen(holders, hudPanel.data, numbers.data);
    Widget numberPanel(branches, numberScreen.data);
    assert(Covers(Lay(hudPanel.data, middle, numberScreen.data, middle), side, 3200 - side, 0, 600));
    assert(Covers(Lay(hudPanel.data, full, numberScreen.data, full), side, 3200 - side, 0, 600));
    assert(Covers(Lay(numberPanel.data, full, picture.data, middle), side, 3200 - side, 0, 600));

    // A flash over a status icon is given its place in the HUD, but starts from the middle of the screen.
    Object flashClass("WBP_Battle_HUD_BuffDebuffAnim_FlashEffect_C"), flash(nullptr, flashClass.data);
    Widget flashScreen(holders, root.data, flash.data);
    assert(Covers(Lay(root.data, full, flashScreen.data, full), 0, 3200, 0, 600));
    settings.hud = 0;
    assert(Covers(Lay(root.data, full, flashScreen.data, full), -side, 3200 - side, 0, 600));
    settings.hud = 1;

    // A background in two halves, but not a row of text or anything that holds a button.
    const float half = 300 * wide;
    assert(Covers(Lay(panel.data, middle, picture.data, Box(side, 0, half, 600, scale), true), 0, 1600, 0, 600));
    assert(Covers(Lay(panel.data, middle, picture.data, Box(1600, 0, half, 600, scale), true), 1600, 3200, 0, 600));
    assert(Covers(Lay(panel.data, middle, picture.data, Box(side, 0, half, 60, scale), true), side, 1600, 0, 60));
    assert(Covers(Lay(panel.data, middle, group.data, Box(side, 0, half, 600, scale), true), side, 1600, 0, 600));
    // The shade behind conversations is a thin strip above a tall one. A line of text on its own is left alone.
    const Geometry strips = Box(side, 361, 600 * wide, 239, scale), line = Box(side, 361, 600 * wide, 28, scale);
    assert(Covers(Lay(panel.data, strips, picture.data, line, true), 0, 3200, 361, 389));
    assert(Covers(Lay(panel.data, strips, picture.data, Box(side, 389, 600 * wide, 211, scale), true), 0, 3200, 389, 600));
    assert(Covers(Lay(panel.data, line, picture.data, line, true), side, 3200 - side, 361, 389));
    // The thin strip is the same picture turned upside down, which leaves a rounding error in its angle.
    Geometry turned = line;
    turned.matrix[0] = turned.matrix[3] = scale * cosf(3.14159265f);
    turned.matrix[1] = scale * sinf(3.14159265f);
    turned.matrix[2] = -turned.matrix[1];
    turned.moveX = 3200 - side;
    turned.moveY = 389;
    assert(turned.matrix[1] != 0 && Covers(Lay(panel.data, strips, picture.data, turned, true), 0, 3200, 361, 389));

    // The title screen stays in the middle at every menu width, so its badge stays by the logo.
    Object titleClass("WBP_RecGameTitle_C"), titleObject(nullptr, titleClass.data);
    Widget titleScreen(holders, root.data, titleObject.data);
    settings.ui = 0;
    assert(Covers(Lay(root.data, full, titleScreen.data, full), side, 3200 - side, 0, 600));
    // So does the falling satellite drawing. At any other width the game puts it off to the right.
    Object crashClass("WBP_UI_Twice_SatelliteCrash_Spine_C"), crash(nullptr, crashClass.data);
    Widget crashScreen(holders, root.data, crash.data);
    assert(Covers(Lay(root.data, full, crashScreen.data, full), side, 3200 - side, 0, 600));
    settings.ui = 1;

    // The battle results: shading on the right in a row, a picture in two corners, a title cut off at the edge.
    Object resultClass("WBP_RecBattleResult_NEW_C"), result(nullptr, resultClass.data);
    Widget resultScreen(holders, root.data, result.data), resultPanel(branches, resultScreen.data);
    const Geometry shade = Box(1500, 0, 1700 - side, 600, scale), corner = Box(3200 - side - 280, 0, 280, 280, scale);
    assert(Covers(Lay(root.data, full, resultScreen.data, full), side, 3200 - side, 0, 600));
    assert(Covers(Lay(resultPanel.data, shade, picture.data, Box(3200 - side - 190, 0, 190, 600, scale), true), 3200 - side - 190, 3200, 0, 600));
    assert(Covers(Lay(resultPanel.data, middle, picture.data, corner), 2920, 3200, 0, 280));
    assert(Covers(Lay(resultPanel.data, middle, picture.data, Box(side, 530, 70, 70, scale)), 0, 70, 530, 600));
    assert(Covers(Lay(panel.data, middle, picture.data, corner), 3200 - side - 280, 3200 - side, 0, 280));
    At<BYTE>(resultPanel.data, 0x3C) = At<BYTE>(panel.data, 0x3C) = 1;
    const Geometry right = Box(1600, 0, half, 300, scale);
    Lay(resultPanel.data, right, group.data, key);
    Lay(panel.data, right, group.data, key);
    assert(!At<BYTE>(resultPanel.data, 0x3C) && At<BYTE>(panel.data, 0x3C) == 1);

    // Enemy markers use the whole screen, whatever the HUD width.
    float size[2];
    hudSize = &FakeSize;
    assert(HudSize(nullptr, size) == size && Near(size[0], 11520) && Near(size[1], 2160));
    settings.hud = 0;
    assert(HudSize(nullptr, size) == size && Near(size[0], 3840));
    settings.hud = 1;

    // 16:10 has room above and below instead.
    screenWidth = 1920;
    screenHeight = 1200;
    const Geometry tall = Box(0, 0, 1920, 1200, .5f), box = Box(0, 60, 1920, 1080, .5f);
    assert(Covers(Lay(root.data, tall, menuScreen.data, tall), 0, 1920, 0, 1200));
    assert(Covers(Lay(root.data, tall, filmScreen.data, tall), 0, 1920, 60, 1140));
    assert(Covers(Lay(panel.data, tall, picture.data, box), 0, 1920, 0, 1200));
    assert(Covers(Lay(hudPanel.data, tall, numberScreen.data, tall), 0, 1920, 60, 1140));
    assert(Covers(Lay(root.data, tall, flashScreen.data, tall), 0, 1920, -60, 1140));
    // Layers of a 16:9 background that only come up to one end of it.
    const Geometry upper = Box(0, 60, 1920, 800, .5f), lower = Box(0, 700, 1920, 440, .5f);
    assert(At<BYTE>(panel.data, 0x3C) == 1);
    assert(Covers(Lay(panel.data, box, picture.data, upper), 0, 1920, 0, 860));
    assert(Covers(Lay(panel.data, box, picture.data, lower), 0, 1920, 700, 1200));
    assert(!At<BYTE>(panel.data, 0x3C));
    assert(Covers(Lay(panel.data, tall, picture.data, upper), 0, 1920, 60, 860));
    assert(Covers(Lay(panel.data, box, picture.data, Box(0, 60, 960, 1080, .5f), true), 0, 960, 0, 1200));
    assert(Covers(Lay(resultPanel.data, box, picture.data, Box(1800, 60, 120, 120, .5f)), 1800, 1920, 0, 120));

    // Nothing changes at 16:9.
    screenHeight = 1080;
    const Geometry stock = Box(0, 0, 1920, 1080, .5f);
    assert(Covers(Lay(root.data, stock, menuScreen.data, stock), 0, 1920, 0, 1080));
    assert(Covers(Lay(root.data, stock, filmScreen.data, stock), 0, 1920, 0, 1080));
}

struct Painted { Geometry at; float part[4], red; BYTE* filling; bool partUsed; };
static std::vector<Painted> painted;
static int FakePaint(BYTE* picture, void*, const Geometry* at, void*, void*, int layer, void*, bool)
{
    const Brush brush{ At<BYTE*>(picture, brushAt) };
    Painted one = { *at, {}, brush.Color()[0], brush.data, brush.PartUsed() != 0 };
    memcpy(one.part, brush.Part(), sizeof(one.part));
    painted.push_back(one);
    return layer;
}

static void CheckVideos()
{
    paintPicture = &FakePaint;
    brushAt = 0x258;
    alignas(8) BYTE alpha[0x80]{}, other[0x80]{}, filling[Brush::Size]{};
    At<unsigned>(alpha, 0x28) = AddName("Alpha");
    At<int>(alpha, 0x4C) = 0x328;
    At<unsigned>(other, 0x28) = AddName("Opening");
    At<BYTE*>(other, 0x20) = alpha;
    Object filmClass("WBP_EventManaWidget_C"), film(nullptr, filmClass.data);
    Object stillClass("WBP_EventScreenWidget_C"), still(nullptr, stillClass.data);
    At<BYTE*>(filmClass.data, 0x50) = other;
    Widget root(branches, nullptr), filmScreen(holders, root.data, film.data), stillScreen(holders, root.data, still.data);
    Widget panel(branches, filmScreen.data), picture(leaves, panel.data), stillPanel(branches, stillScreen.data);
    const Brush own{ filling };
    own.Style() = Brush::Plain;
    own.Color()[0] = own.Color()[3] = 1;
    At<BYTE*>(picture.data, brushAt) = filling;

    const auto show = [&](BYTE* holder, const Geometry& at)
    {
        static ArrangedList list;
        list = {};
        list.count = 1;
        list.Items()[0] = { at, picture.data, nullptr };
        Place(holder, at, &list, 0);
        painted.clear();
        assert(PaintPicture(picture.data, nullptr, &at, nullptr, nullptr, 7, nullptr, true) == 7);
        assert(At<BYTE*>(picture.data, brushAt) == filling && !own.PartUsed() && !painted[0].partUsed && painted[0].filling == filling);
        assert(own.Color()[0] == 1 && own.Color()[3] == 1 && painted[0].red == 1);
    };

    screenWidth = 3200;
    screenHeight = 600;
    const float side = (3200 - 600 * wide) / 2;
    const Geometry middle = Box(side, 0, 600 * wide, 600, 600 / 2160.f), box = Box(0, 60, 1920, 1080, .5f);
    show(panel.data, middle);
    assert(painted.size() == 3 && Covers(painted[1].at, 0, side, 0, 600) && Covers(painted[2].at, 3200 - side, 3200, 0, 600));
    for (int i : { 1, 2 })
    {
        const Brush black{ painted[i].filling };
        assert(black.data != filling && !painted[i].partUsed && black.Color()[0] == 0 && black.Color()[3] == 1);
    }
    // Drawn again without being laid out: nothing is added.
    painted.clear();
    PaintPicture(picture.data, nullptr, &middle, nullptr, nullptr, 7, nullptr, true);
    assert(painted.size() == 1);

    // See-through videos carry on the line at their edge.
    film.data[0x328] = 1;
    show(panel.data, middle);
    assert(painted.size() == 3 && painted[1].filling == filling && painted[1].partUsed && painted[2].partUsed && painted[1].red == 0);
    assert(painted[1].part[0] == painted[1].part[2] && painted[1].part[0] < .01f && painted[1].part[1] == 0 && painted[1].part[3] == 1);
    assert(painted[2].part[0] == painted[2].part[2] && painted[2].part[0] > .99f);
    screenWidth = 1920;
    screenHeight = 1200;
    show(panel.data, box);
    assert(painted.size() == 3 && Covers(painted[1].at, 0, 1920, 0, 60) && Covers(painted[2].at, 0, 1920, 1140, 1200));
    assert(painted[1].part[1] == painted[1].part[3] && painted[1].part[2] == 1 && painted[2].part[1] > .99f);

    // Still pictures, fillings of another sort and 16:9 screens are left alone.
    show(stillPanel.data, box);
    assert(painted.size() == 1);
    own.Style() = 1;
    show(panel.data, box);
    assert(painted.size() == 1);
    own.Style() = Brush::Plain;
    At<int>(picture.data, brushAt + 0x18) = 1;
    show(panel.data, box);
    assert(painted.size() == 1);
    At<int>(picture.data, brushAt + 0x18) = 0;
    screenHeight = 1080;
    show(panel.data, Box(0, 0, 1920, 1080, .5f));
    assert(painted.size() == 1);
}

static void CheckTitle()
{
    Object sheetClass("BP_Gradient_C"), otherClass("StaticMeshActor"), title("MAP_GameFlow_Title"), field("MAP_Field");
    At<int>(sheetClass.data, 0x58) = Sheet::Size;
    Object sheetActor(nullptr, sheetClass.data), other(nullptr, otherClass.data), level, camera;
    BYTE* actors[] = { other.data, nullptr, sheetActor.data };
    At<BYTE**>(level.data, 0x98) = actors;
    At<int>(level.data, 0xA0) = 3;
    At<BYTE*>(camera.data, 0x20) = level.data;
    const Sheet sheet{ sheetActor.data };
    sheet.Type() = 1;
    sheet.Length() = 13.8f;
    sheet.Width() = 19.8f;
    sheet.Shading() = 2.5f;

    ExtendTitle(nullptr);
    At<BYTE*>(level.data, 0x20) = field.data;
    ExtendTitle(camera.data);
    assert(Near(sheet.Length(), 13.8f) && sheet.Shift() == 0);
    At<BYTE*>(level.data, 0x20) = title.data;
    for (int i = 0; i < 2; ++i)
    {
        ExtendTitle(camera.data);
        assert(Near(sheet.Length(), 55.2f) && Near(sheet.Width(), 79.2f) && Near(sheet.Shading(), 10));
        // The old end of the sheet keeps the shading it had.
        assert(Near((.5f + .5f / 4 + sheet.Shift()) * sheet.Shading(), 2.5f));
        assert(Near((.5f - .5f / 4 + sheet.Shift()) * sheet.Shading(), 0));
    }
}

static int askedMode;
static bool available;
static void FakeChange(int, int, int mode) { askedMode = mode; }
static bool FakeSizes(SizeList*) { return available; }
static void FakeGrow(SizeList* list, int capacity, int) { list->data = (Size*)realloc(list->data, capacity * sizeof(Size)); }

static void CheckDisplay()
{
    changeSize = &FakeChange;
    for (int mode : { 0, 1, 2 })
    {
        ChangeSize(1920, 1080, mode);
        assert(askedMode == (mode ? mode : 1));
    }

    getSizes = &FakeSizes;
    listGrowth.at = reinterpret_cast<BYTE*>(&FakeGrow);
    SizeList list = { (Size*)malloc(sizeof(Size)), 1, 1 };
    list.data[0] = { 1, 1 };
    available = false;
    assert(!GetSizes(&list) && list.count == 1);
    available = true;
    assert(GetSizes(&list) && list.count == 2 && list.capacity == 5 && list.data[0].width == 1 && list.data[1].width > 1);
    assert(GetSizes(&list) && list.count == 2);
    free(list.data);
}

int main()
{
    At<BYTE*>(table, 16) = nameBlock;
    names = table;
    CheckAngles();
    CheckLayout();
    CheckVideos();
    CheckDetails();
    CheckDamage();
    CheckPicking();
    CheckPrompts();
    CheckTitle();
    CheckDisplay();
    puts("Fate/EXTRA Record camera angles, layout, sides of videos, battle details, title screen, window modes and size list, damage numbers, enemy picking and interact key checks passed.");
}
