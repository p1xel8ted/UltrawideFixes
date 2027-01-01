#pragma once

// The game lays its menus and HUD out in a 16:10 box in the middle of the window. The box is opened to
// the whole window, and each page inside it gets the chosen width. That leaves dimming, fades and
// pop-up shading free to cover everything.

static const float GameShape = 1.6f;
// Every canvas is 1200 units tall on a window wider than 16:10.
static const float CanvasHeight = 1200;

static int g_screenWidth;
static int g_screenHeight;
static float g_shape = GameShape;
static bool g_wide;
static bool g_layoutOn;

struct Point
{
    float x;
    float y;
};

struct Edges
{
    float left;
    float bottom;
    float right;
    float top;
};

struct Colour
{
    float red;
    float green;
    float blue;
    float alpha;
};

// Pictures that fill their page. extra is what the game already adds to their width. tiled ones are filled from
// their left end each time the page opens, so they are only moved while it is closed.
struct Backdrop
{
    const char* page;
    const char* path;
    float extra;
    bool tiled;
};

static const Backdrop Backdrops[] = {
    { "View - MenuBackground", "Fader" },
    { "View - MenuBanner", "Banner" },
    { "View - Collections", "MegaSealFader (Portrait)" },
    { "View - Secrets", "DevilEffect/DevilBackground" },
    { "View - Secrets", "DevilEffect/DevilPattern" },
    { "View - StageSelection", "MusicFader" },
    { "View - StageSelection", "RandomizeOptionsFader" },
    { "View - AdventuresSelection", "AscensionPopup" },
    { "View - TPCredits", "Rotator/Overlay" },
    { "View - TPCredits", "Rotator/GalaxyOverlay", 600 },
    { "View - TPCredits", "Rotator/VideoBackground" },
    { "View - TPCredits", "Rotator/Flash" },
    { "View - OnlineErrors", "Fader" },
    { "View - Main Game", "Image - SceneTransition" },
    { "View - Level Up", "RED FADEY" },
    { "View - Paused", "Fade" },
    { "View - Game Over", "WhiteFlash" },
    { "View - ArcanaMainSelection", "BlackFader" },
    { "View - ArcanaMainSelection", "DarkanaEffects" },
    { "View - SurvarrochiSelection", "BlackFader" },
    { "View - SurvarrochiSelection", "DarkanaEffects" },
    { "View - CharacterFound", "Fader" },
    { "View - Merchant", "Fader" },
    { "View - Merchant", "Windows", 0, true },
    { "View - Healer", "Windows (1)", 0, true },
    { "View - Director", "Windows (1)", 0, true },
    { "View - Piano", "Overlay" },
    { "View - FinalCredits", "Overlay" },
    { "View - FinalFireworks", "BGFader" },
    { "View - FinalFireworks", "FGFAder" },
    { "YellowSignManager", "Blackout" },
};

// The game places these by distance from one edge of a 1920 wide page, whichever side they are on.
// from is the edge they are measured from and side is where they belong: 0 left, 0.5 middle, 1 right.
struct Placed
{
    const char* page;
    const char* path;
    float from;
    float side;
};

static const float GameWidth = 1920;

static const Placed PlacedItems[] = {
    { "View - Main Menu", "VersionText", 0.5f, 1 },
    { "View - CharacterSelection", "StatsPanel", 0.5f, 0 },
    { "View - CharacterSelection", "ConfirmButton", 0, 1 },
    { "View - CharacterSelection", "BuyButton", 0, 1 },
    { "View - CharacterSelection", "StartButton", 0, 1 },
    { "View - CharacterSelection", "CharacterStageCompletion", 0.5f, 1 },
    { "View - CharacterSelection", "CharacterFilterSelectPanel/CharacterFilterButton", 0.5f, 1 },
    { "View - CharacterSelection", "CharacterFilterSelectPanel/CanvasGroup/PanelsLayoutGroup", 0.5f, 1 },
    { "View - Achievements", "HidePanel", 0.5f, 0 },
    { "View - Collections", "FilterPanel", 0, 1 },
    { "View - Collections", "Panel Panel", 0, 0.5f },
    { "View - OnlineLobby", "StatsPanel", 0.5f, 0 },
    { "View - OnlineLobby", "Collection Button", 0.5f, 1 },
    { "View - OnlineLobby", "Unlocks Button", 0.5f, 1 },
    { "View - OnlineLobby", "PowerUps Button", 0.5f, 1 },
    { "View - OnlineLobby", "BuyButton", 0, 1 },
    { "View - OnlineLobby", "StartButton", 0, 1 },
    { "View - OnlineLobby", "ConfirmButton", 0, 1 },
    { "View - OnlineLobby", "SelectStageButton", 0, 1 },
    { "View - OnlineLobby", "Stage", 0, 1 },
    { "View - OnlineLobby", "LatencyBox", 0.5f, 1 },
    { "View - OnlineLobby", "CharacterFilterSelectPanel/CharacterFilterButton", 0.5f, 1 },
    { "View - OnlineLobby", "CharacterFilterSelectPanel/CanvasGroup/PanelsLayoutGroup", 0.5f, 1 },
    { "View - StageSelection", "SelectButton", 0, 1 },
    { "View - StageSelection", "ConfirmButton", 0, 1 },
    { "View - StageSelection", "Music Selection", 0, 1 },
    { "View - StageSelection", "MusicButton_Mobile", 0, 1 },
    { "View - StageSelection", "RandomizeButton_Mobile", 0, 1 },
    { "View - StageSelection", "RelicsPanel", 0.5f, 0 },
    { "View - AdventuresSelection", "StartButton", 0, 1 },
    { "View - AdventuresSelection", "InfoPanel", 0.5f, 1 },
    { "View - AdventuresSelection", "AscensionPanel", 0.5f, 0 },
    { "View - AdventuresSelection", "PortraitInfoPanel", 0, 0.5f },
    { "View - Level Up", "Left", 0.5f, 0 },
    { "View - Level Up", "FullscreenStatsButton", 0.5f, 0 },
    { "View - Level Up", "RerollButton", 0, 1 },
    { "View - Level Up", "SkipButton", 0, 1 },
    { "View - Level Up", "BanishButton", 0, 1 },
    { "View - Level Up", "CancelButton", 0, 1 },
    { "View - Level Up", "PassButton", 0, 1 },
    { "View - Level Up", "LIMITBREAK_random_once", 0, 1 },
    { "View - Level Up", "LIMITBREAK_random_always", 0, 1 },
    { "View - Level Up", "BanishedWeapons", 0, 0.5f },
    { "View - Level Up", "MobileEquipmentContainer (1)", 0, 0.5f },
    { "View - Paused", "Left", 0.5f, 0 },
    { "View - Paused", "CharacterCards", 0, 1 },
    { "View - Paused", "Arcanas", 0, 1 },
    { "View - Paused", "MobileEquipmentContainer", 0, 0.5f },
    { "View - Paused", "MapGroup/Map", 0, 0.5f },
    { "View - Paused", "MapGroup/ButtonContainer", 0, 0.5f },
    { "View - Paused", "Grimoire/Panel - Grimoire", 0, 0.5f },
    { "View - Paused", "Grimoire/Container - No Map", 0, 0.5f },
    { "View - Paused", "Grimoire/Container - Has Map/OptionsButton", 0, 0.5f },
    { "View - Paused", "Grimoire/Container - Has Map/ResumeButton", 0, 0.5f },
    { "View - ArcanaMainSelection", "TitlePanel", 0, 0.5f },
    { "View - ArcanaMainSelection", "StripContainer", 0, 0.5f },
    { "View - ArcanaMainSelection", "Equipment-Stats", 0.5f, 0 },
    { "View - ArcanaMainSelection", "ArcanaContainer", 0, 1 },
    { "View - SurvarrochiSelection", "TitlePanel", 0, 0.5f },
    { "View - SurvarrochiSelection", "StripContainer", 0, 0.5f },
    { "View - SurvarrochiSelection", "Equipment-Stats", 0.5f, 0 },
    { "View - SurvarrochiSelection", "Survarot-info-risk", 0.5f, 1 },
    { "View - SurvarrochiSelection", "Survarot-info-edition", 0.5f, 1 },
    { "View - SurvarrochiSelection", "MainSelection/SkipButton", 0.5f, 1 },
    { "View - Piano", "Piano", 0, 0.5f },
};

// One panel in the middle and nothing at the sides, so a wider page would only push the panel off centre.
static const char* const GameWidthPages[] = {
    "View - Game Over",
    "View - Healer",
    "View - Director",
    "View - WeaponSelection",
    "View - TP_WeaponSelection",
    "View - Item Selection",
    "View - LevelBonusSelection",
};

static const MethodInfo* g_destroyNow;
static const MethodInfo* g_getClip;
static const MethodInfo* g_getTexture;
static const MethodInfo* g_setTexture;
static Il2CppObject* g_videoType;
static Il2CppObject* g_rawImageType;
static bool g_adventureArtOn;
static const MethodInfo* g_getTransform;
static const MethodInfo* g_getGameObject;
static const MethodInfo* g_getComponent;
static const MethodInfo* g_getName;
static const MethodInfo* g_setName;
static const MethodInfo* g_childCount;
static const MethodInfo* g_getChild;
static const MethodInfo* g_isEnabled;
static const MethodInfo* g_setEnabled;
static const MethodInfo* g_isActive;
static const MethodInfo* g_setActive;
static const MethodInfo* g_instantiate;
static const MethodInfo* g_getScale;
static const MethodInfo* g_setScale;
static const MethodInfo* g_getPivot;
static const MethodInfo* g_setPivot;
static const MethodInfo* g_getRect;
static const MethodInfo* g_getSize;
static const MethodInfo* g_setSize;
static const MethodInfo* g_getPosition;
static const MethodInfo* g_setPosition;
static const MethodInfo* g_getAnchorMin;
static const MethodInfo* g_getAnchorMax;
static const MethodInfo* g_setAnchorMin;
static const MethodInfo* g_setAnchorMax;
static const MethodInfo* g_setFitterShape;
static const MethodInfo* g_setMaskPadding;
static const MethodInfo* g_getSprite;
static const MethodInfo* g_setSprite;
static const MethodInfo* g_keepsShape;
static const MethodInfo* g_setKeepsShape;
static const MethodInfo* g_getSpriteRect;
static const MethodInfo* g_getColour;
static const MethodInfo* g_setColour;
static Il2CppObject* g_helperType;
static Il2CppObject* g_fitterType;
static Il2CppObject* g_maskType;
static Il2CppObject* g_shapeMaskType;
static Il2CppObject* g_imageType;
static int g_safeAreaOffset;
static int g_fitterShapeOffset;
static int g_maskPaddingOffset;
static int g_cropReferenceOffset;

static bool HasName(void* object, const char* name)
{
    char text[128];
    TextOf(Call(g_getName, object), text, sizeof(text));
    return strcmp(text, name) == 0;
}

static void* ChildNamed(void* transform, const char* name)
{
    int count = transform != nullptr ? CallValue<int>(g_childCount, transform) : 0;
    for (int i = 0; i < count; i++)
    {
        void* child = Call(g_getChild, transform, &i);
        if (child != nullptr && HasName(child, name)) return child;
    }

    return nullptr;
}

static void* ChildAt(void* transform, const char* path)
{
    char step[128];
    while (transform != nullptr && *path != '\0')
    {
        size_t length = strcspn(path, "/");
        strncpy_s(step, path, length);
        transform = ChildNamed(transform, step);
        path += path[length] == '/' ? length + 1 : length;
    }

    return transform;
}

// Only writes when something differs, so nothing is laid out again for no reason.
static void SetPoint(const MethodInfo* getter, const MethodInfo* setter, void* transform, float x)
{
    Point point = CallValue<Point>(getter, transform);
    if (fabsf(point.x - x) < 0.01f) return;
    point.x = x;
    Call(setter, transform, &point);
}

// Makes a stretched object this much wider than its parent (narrower when negative), still centred on it.
static void Widen(void* transform, float extra)
{
    float pivot = CallValue<Point>(g_getPivot, transform).x;
    SetPoint(g_getSize, g_setSize, transform, extra);
    SetPoint(g_getPosition, g_setPosition, transform, (pivot - 0.5f) * extra);
}

static void SetAnchor(void* transform, float x)
{
    Point point = CallValue<Point>(g_getAnchorMin, transform);
    if (fabsf(point.x - x) < 0.0001f) return;
    point.x = x;
    Call(g_setAnchorMin, transform, &point);
    point = CallValue<Point>(g_getAnchorMax, transform);
    point.x = x;
    Call(g_setAnchorMax, transform, &point);
}

// Most pages carry a fitter that is switched off, which leaves their size free to set.
static bool SetFitter(void* object, float shape)
{
    void* fitter = Call(g_getComponent, object, g_fitterType);
    if (fitter == nullptr || !CallValue<bool>(g_isEnabled, fitter)) return false;
    if (fabsf(Field<float>(fitter, g_fitterShapeOffset) - shape) > 0.0001f)
    {
        Call(g_setFitterShape, fitter, &shape);
    }
    return true;
}

// A picture or page never gets wider than the window.
static float PageShape(float wanted)
{
    if (!g_wide) return GameShape;
    return wanted > 0 && wanted < g_shape ? wanted : g_shape;
}

static void SetSize(void* transform, float width, float height)
{
    Point size = CallValue<Point>(g_getSize, transform);
    if (fabsf(size.x - width) < 0.01f && fabsf(size.y - height) < 0.01f) return;
    size = { width, height };
    Call(g_setSize, transform, &size);
}

// Puts a mirrored copy of a picture on each side of it, inside the original so it follows the way the game moves
// and scales it. width is how much of its space the picture fills.
static void MirrorSides(void* art, void* picture, float width, Il2CppObject* type, const MethodInfo* getContent, const MethodInfo* setContent, const char* what)
{
    static const char* const names[] = { "Mirrored left", "Mirrored right" };
    void* copies[] = { ChildNamed(art, names[0]), ChildNamed(art, names[1]) };
    if (copies[0] == nullptr)
    {
        if (!g_wide) return;
        for (int i = 0; i < 2; i++)
        {
            // The second is made from the first, or it would bring the first along inside it.
            copies[i] = Call(g_instantiate, nullptr, i == 0 ? art : copies[0], art);
            if (copies[i] == nullptr) return;
            // The first would put the copy back in the middle. The original's video is shown by all three.
            for (Il2CppObject* unwanted : { g_fitterType, g_videoType })
            {
                void* part = unwanted != nullptr ? Call(g_getComponent, copies[i], unwanted) : nullptr;
                if (Exists(part)) Call(g_destroyNow, nullptr, part);
            }

            float scale[] = { -1, 1, 1 };
            Point middle = { 0.5f, 0.5f };
            Call(g_setName, copies[i], il2cpp_string_new(names[i]));
            Call(g_setScale, copies[i], scale);
            Call(g_setAnchorMin, copies[i], &middle);
            Call(g_setAnchorMax, copies[i], &middle);
        }
        Log("%s is %.0f wide, mirrored copies placed at both sides.", what, width);
    }

    Edges space = CallValue<Edges>(g_getRect, art);
    void* content = Call(getContent, picture);
    Colour colour = CallValue<Colour>(g_getColour, picture);
    for (int i = 0; i < 2; i++)
    {
        void* copy = copies[i] != nullptr ? Call(g_getComponent, copies[i], type) : nullptr;
        if (copy == nullptr) continue;
        SetSize(copies[i], space.right, space.top);
        // One unit of overlap hides the join.
        SetPoint(g_getPosition, g_setPosition, copies[i], i == 0 ? 1 - width : width - 1);
        if (Call(getContent, copy) != content)
        {
            Call(setContent, copy, content);
        }

        Colour current = CallValue<Colour>(g_getColour, copy);
        if (memcmp(&current, &colour, sizeof(colour)) != 0)
        {
            Call(g_setColour, copy, &colour);
        }
    }
}

// This artwork runs out before the sides of a very wide window.
static void ExtendArt(void* page, const char* pageName, const char* picture)
{
    void* art = ChildNamed(page, picture);
    void* image = art != nullptr ? Call(g_getComponent, art, g_imageType) : nullptr;
    void* sprite = image != nullptr ? Call(g_getSprite, image) : nullptr;
    if (!Exists(sprite)) return;

    // A picture that keeps its own shape can be narrower than the space it was given.
    Edges space = CallValue<Edges>(g_getRect, art);
    Edges drawn = CallValue<Edges>(g_getSpriteRect, sprite);
    float width = space.right;
    if (CallValue<bool>(g_keepsShape, image) && drawn.top > 0)
    {
        width = min(width, space.top * drawn.right / drawn.top);
    }

    char what[128];
    sprintf_s(what, "Page \"%s\": the artwork", pageName);
    MirrorSides(art, image, width, g_imageType, g_getSprite, g_setSprite, what);
}

// An adventure has its own title art, a still picture with a video over it on most of them. Both end at 16:9.
static void ExtendAdventureArt(void* page)
{
    void* holder = ChildNamed(page, "CustomBackgroundHolder");
    int splashes = holder != nullptr ? CallValue<int>(g_childCount, holder) : 0;
    for (int i = 0; i < splashes; i++)
    {
        void* splash = Call(g_getChild, holder, &i);
        void* still = ChildNamed(splash, "StaticBackground");
        void* image = still != nullptr ? Call(g_getComponent, still, g_imageType) : nullptr;
        if (image != nullptr && Exists(Call(g_getSprite, image)))
        {
            MirrorSides(still, image, CallValue<Edges>(g_getRect, still).right, g_imageType, g_getSprite, g_setSprite, "Adventure title art: the picture");
        }

        void* video = ChildNamed(splash, "VideoPlayer");
        void* player = video != nullptr ? Call(g_getComponent, video, g_videoType) : nullptr;
        void* screen = video != nullptr ? Call(g_getComponent, video, g_rawImageType) : nullptr;
        if (player != nullptr && screen != nullptr && Exists(Call(g_getClip, player)))
        {
            MirrorSides(video, screen, CallValue<Edges>(g_getRect, video).right, g_rawImageType, g_getTexture, g_setTexture, "Adventure title art: the video");
        }
    }
}

// Stretches a picture that keeps its own shape in the game. size is its width there.
static void Stretch(void* page, const char* name, float size, float wideSize)
{
    void* picture = ChildNamed(page, name);
    void* image = picture != nullptr ? Call(g_getComponent, picture, g_imageType) : nullptr;
    if (image == nullptr) return;

    bool keep = !g_wide;
    if (CallValue<bool>(g_keepsShape, image) != keep)
    {
        Call(g_setKeepsShape, image, &keep);
    }
    SetPoint(g_getSize, g_setSize, picture, g_wide ? wideSize : size);
}

// Lists each page once, with what was done to it.
static void LogPage(const char* name, const char* treatment, float shape)
{
    static char seen[96][64];
    static int count;
    for (int i = 0; i < count; i++)
    {
        if (strncmp(seen[i], name, sizeof(seen[i]) - 1) == 0) return;
    }

    if (count == _countof(seen)) return;
    strncpy_s(seen[count++], name, _TRUNCATE);
    Log("Page \"%s\": %s, width %.0f of %.0f.", name, treatment, CanvasHeight * shape, CanvasHeight * g_shape);
}

// The figures at the foot of the credits walk in from 1920 along their strip, the right side of a 16:10 window.
// The strip is moved so that place is at rightSide, measured from the page's left end.
static void MoveParade(void* strip, float rightSide)
{
    if (strip == nullptr) return;
    SetPoint(g_getPosition, g_setPosition, strip, rightSide - GameWidth);

    // The Castlevania credits also cut their strip off at its ends.
    void* mask = Call(g_getComponent, strip, g_shapeMaskType);
    bool cut = !g_wide;
    if (mask != nullptr && CallValue<bool>(g_isEnabled, mask) != cut)
    {
        Call(g_setEnabled, mask, &cut);
        Call(g_setEnabled, Call(g_getComponent, strip, g_imageType), &cut);
    }
}

static void FitPage(void* page, const char* name)
{
    bool hud = strcmp(name, "View - Main Game") == 0;
    // These two are filled with one colour, so they stay as wide as the window.
    bool whole = strcmp(name, "View - Warning") == 0 || strcmp(name, "View - FinalFireworks") == 0;
    // An adventure's title art is enlarged until it covers this page, which would cut most of it off on a wide one.
    bool art = strcmp(name, "View - MenuBackground") == 0;
    // These turn world positions into places in the game's own 16:10 box.
    bool original = strcmp(name, "UIPositionHelper") == 0 || strcmp(name, "YellowSignManager") == 0;
    bool gameWidth = original;
    for (const char* item : GameWidthPages)
    {
        gameWidth = gameWidth || strcmp(name, item) == 0;
    }

    float shape = gameWidth ? GameShape : PageShape(whole ? 0 : art ? 16.0f / 9 : hud ? g_settings.hudShape : g_settings.uiShape);
    float width = CanvasHeight * shape;
    float spare = g_wide ? CanvasHeight * g_shape - width : 0;

    if (!original)
    {
        // The game's page transitions put pages back at position 0, which is the middle only with a centred pivot.
        SetPoint(g_getPivot, g_setPivot, page, 0.5f);
    }

    if (original || !SetFitter(page, shape))
    {
        Widen(page, -spare);
    }

    // The menus cut off everything outside their page. The cut is moved out to the window's sides.
    void* mask = original ? nullptr : Call(g_getComponent, page, g_maskType);
    if (mask != nullptr)
    {
        Edges padding = Field<Edges>(mask, g_maskPaddingOffset);
        if (fabsf(padding.left + spare / 2) > 0.01f)
        {
            padding.left = -spare / 2;
            padding.right = -spare / 2;
            Call(g_setMaskPadding, mask, &padding);
        }
    }

    for (const Backdrop& backdrop : Backdrops)
    {
        if (strcmp(backdrop.page, name) != 0) continue;
        void* picture = ChildAt(page, backdrop.path);
        if (picture != nullptr && !(backdrop.tiled && CallValue<bool>(g_isActive, Call(g_getGameObject, page))))
        {
            Widen(picture, spare + backdrop.extra);
        }
    }

    for (const Placed& item : PlacedItems)
    {
        if (strcmp(item.page, name) != 0) continue;
        void* transform = ChildAt(page, item.path);
        if (transform != nullptr)
        {
            SetAnchor(transform, (item.from * GameWidth + item.side * (width - GameWidth)) / width);
        }
    }

    if (strcmp(name, "View - MenuBanner") == 0)
    {
        // The banner now runs across the window. What sits at its left end stays with the menu.
        void* banner = ChildNamed(page, "Banner");
        const char* const leftEnd[] = { "UsernameAndTwitchAwesomeContainer", "Account Button", "SaveSlotsButton" };
        for (const char* item : leftEnd)
        {
            void* transform = ChildNamed(banner, item);
            if (transform != nullptr)
            {
                SetAnchor(transform, spare / 2 / (width + spare));
            }
        }
    }
    else if (strcmp(name, "View - Level Up") == 0)
    {
        // Drawn over the HUD's experience bar, so it has to match the bar's width.
        void* bar = ChildNamed(page, "ProgressFill (2)");
        if (bar != nullptr)
        {
            SetPoint(g_getSize, g_setSize, bar, CanvasHeight * PageShape(g_settings.hudShape) - 12);
        }
    }
    else if (art)
    {
        ExtendArt(page, name, "Background");
        if (g_adventureArtOn) ExtendAdventureArt(page);
    }
    else if (strcmp(name, "View - FinalCredits") == 0)
    {
        MoveParade(ChildNamed(page, "CongaContainer"), width + spare / 2);
    }
    else if (strcmp(name, "View - TPCredits") == 0)
    {
        MoveParade(ChildAt(page, "Rotator/CongaMask"), width + spare / 2);
    }
    else if (strcmp(name, "View - Recap") == 0)
    {
        ExtendArt(page, name, "Overlay");
    }
    else if (strcmp(name, "View - Gameoverino") == 0)
    {
        ExtendArt(page, name, "Overlay");
        void* flash = ChildAt(page, "Container/WhiteFlash");
        if (flash != nullptr)
        {
            // This is added to its panel's width, so the window's width is always enough.
            SetPoint(g_getSize, g_setSize, flash, g_wide ? max(2000.0f, CanvasHeight * g_shape) : 2000);
        }
    }
    else if (strcmp(name, "View - Treasure") == 0)
    {
        // The glow behind a big treasure is a square as wide as the game's own picture.
        Stretch(page, "YellowBackground", 10000, CanvasHeight * g_shape);
        Stretch(page, "YellowBackground_ADD", 10000, CanvasHeight * g_shape);
    }
    else if (strcmp(name, "View - Game Over") == 0)
    {
        // The game sizes the red tint for the window once, as the page opens. It falls short if the window is
        // made wider after that. The picture is 400x300 and the game goes by its height.
        void* tint = ChildNamed(page, "Overlay");
        if (tint != nullptr && CallValue<Point>(g_getScale, tint).x * 400 < CanvasHeight * g_shape)
        {
            float scale[3] = { CanvasHeight * g_shape / 300, CanvasHeight * g_shape / 300, 1 };
            Call(g_setScale, tint, scale);
            Log("Game Over: tint made as wide as the window, %.0f.", CanvasHeight * g_shape);
        }
    }

    LogPage(name, gameWidth ? "kept at 16:10" : whole ? "whole window" : art ? "artwork kept at 16:9 and carried on" : hud ? "HUD width" : "menu width", shape);
}

static void FitCanvas(void* helper)
{
    void* safeArea = Field<void*>(helper, g_safeAreaOffset);
    if (!Exists(safeArea)) return;

    SetFitter(safeArea, g_wide ? g_shape : GameShape);

    // The see-through black bars beside the picture during a run.
    void* bars = ChildNamed(Call(g_getTransform, helper), "AspectMask");
    void* barsObject = bars != nullptr ? Call(g_getGameObject, bars) : nullptr;
    if (barsObject != nullptr && CallValue<bool>(g_isActive, barsObject) == g_wide)
    {
        bool show = !g_wide;
        Call(g_setActive, barsObject, &show);
        Log("Side bars during a run: %s.", show ? "back on" : "off");
    }

    int count = CallValue<int>(g_childCount, safeArea);
    for (int i = 0; i < count; i++)
    {
        void* child = Call(g_getChild, safeArea, &i);
        if (child == nullptr) continue;
        char name[128];
        TextOf(Call(g_getName, child), name, sizeof(name));
        if (strncmp(name, "View - ", 7) == 0 || strncmp(name, "Navigators", 10) == 0 || strcmp(name, "UIPositionHelper") == 0
            || strcmp(name, "YellowSignManager") == 0)
        {
            FitPage(child, name);
        }
        else
        {
            LogPage(name, "left to fill the window", g_shape);
        }
    }
}

static void FitAll()
{
    // A window that has never been wider than 16:10 is left alone.
    static bool changed;
    if (!g_layoutOn || (!g_wide && !changed)) return;
    changed = true;

    Il2CppObject* helpers = FindAllOfType(g_helperType);
    for (int i = 0; i < ArrayLength(helpers); i++)
    {
        FitCanvas(ArrayItem(helpers, i));
    }
}

static void (*g_setUpLandscape)(void* self, const MethodInfo* method);

// A canvas sets up its 16:10 box here when its scene loads.
static void SetUpLandscapeHook(void* self, const MethodInfo* method)
{
    g_setUpLandscape(self, method);
    if (!g_layoutOn || !g_wide) return;
    FitCanvas(self);
}

static void (*g_viewportCrop)(void* self, const MethodInfo* method);

// The menu camera only draws in a 1920x1200 shape. It gets the window's shape instead.
static void ViewportCropHook(void* self, const MethodInfo* method)
{
    Point& reference = Field<Point>(self, g_cropReferenceOffset);
    Point wanted = { 1920, 1200 };
    if (g_wide)
    {
        wanted = { (float)g_screenWidth, (float)g_screenHeight };
    }

    if (reference.x != wanted.x || reference.y != wanted.y)
    {
        Log("Menu camera: drawing area %.0fx%.0f changed to %.0fx%.0f.", reference.x, reference.y, wanted.x, wanted.y);
        reference = wanted;
    }

    g_viewportCrop(self, method);
}

static void InstallLayout()
{
    g_getTransform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_getGameObject = FindMethod("UnityEngine", "Component", "get_gameObject", 0);
    g_getComponent = FindMethodTaking("UnityEngine", "Component", "GetComponent", 1, 0, "System.Type");
    g_getName = FindMethod("UnityEngine", "Object", "get_name", 0);
    g_setName = FindMethod("UnityEngine", "Object", "set_name", 1);
    g_childCount = FindMethod("UnityEngine", "Transform", "get_childCount", 0);
    g_getChild = FindMethod("UnityEngine", "Transform", "GetChild", 1);
    g_isEnabled = FindMethod("UnityEngine", "Behaviour", "get_enabled", 0);
    g_setEnabled = FindMethod("UnityEngine", "Behaviour", "set_enabled", 1);
    g_isActive = FindMethod("UnityEngine", "GameObject", "get_activeSelf", 0);
    g_setActive = FindMethod("UnityEngine", "GameObject", "SetActive", 1);
    g_instantiate = FindMethodTaking("UnityEngine", "Object", "Instantiate", 2, 1, "UnityEngine.Transform");
    g_getScale = FindMethod("UnityEngine", "Transform", "get_localScale", 0);
    g_setScale = FindMethod("UnityEngine", "Transform", "set_localScale", 1);
    g_getPivot = FindMethod("UnityEngine", "RectTransform", "get_pivot", 0);
    g_setPivot = FindMethod("UnityEngine", "RectTransform", "set_pivot", 1);
    g_getRect = FindMethod("UnityEngine", "RectTransform", "get_rect", 0);
    g_getSize = FindMethod("UnityEngine", "RectTransform", "get_sizeDelta", 0);
    g_setSize = FindMethod("UnityEngine", "RectTransform", "set_sizeDelta", 1);
    g_getPosition = FindMethod("UnityEngine", "RectTransform", "get_anchoredPosition", 0);
    g_setPosition = FindMethod("UnityEngine", "RectTransform", "set_anchoredPosition", 1);
    g_getAnchorMin = FindMethod("UnityEngine", "RectTransform", "get_anchorMin", 0);
    g_getAnchorMax = FindMethod("UnityEngine", "RectTransform", "get_anchorMax", 0);
    g_setAnchorMin = FindMethod("UnityEngine", "RectTransform", "set_anchorMin", 1);
    g_setAnchorMax = FindMethod("UnityEngine", "RectTransform", "set_anchorMax", 1);
    g_setFitterShape = FindMethod("UnityEngine.UI", "AspectRatioFitter", "set_aspectRatio", 1);
    g_setMaskPadding = FindMethod("UnityEngine.UI", "RectMask2D", "set_padding", 1);
    g_getSprite = FindMethod("UnityEngine.UI", "Image", "get_sprite", 0);
    g_setSprite = FindMethod("UnityEngine.UI", "Image", "set_sprite", 1);
    g_keepsShape = FindMethod("UnityEngine.UI", "Image", "get_preserveAspect", 0);
    g_setKeepsShape = FindMethod("UnityEngine.UI", "Image", "set_preserveAspect", 1);
    g_getSpriteRect = FindMethod("UnityEngine", "Sprite", "get_rect", 0);
    g_getColour = FindMethod("UnityEngine.UI", "Graphic", "get_color", 0);
    g_setColour = FindMethod("UnityEngine.UI", "Graphic", "set_color", 1);
    g_helperType = TypeOf("VampireSurvivors.UI", "UIHelper");
    g_fitterType = TypeOf("UnityEngine.UI", "AspectRatioFitter");
    g_maskType = TypeOf("UnityEngine.UI", "RectMask2D");
    g_shapeMaskType = TypeOf("UnityEngine.UI", "Mask");
    g_imageType = TypeOf("UnityEngine.UI", "Image");
    g_destroyNow = FindMethod("UnityEngine", "Object", "DestroyImmediate", 1);
    g_getClip = FindMethod("UnityEngine.Video", "VideoPlayer", "get_clip", 0);
    g_getTexture = FindMethod("UnityEngine.UI", "RawImage", "get_texture", 0);
    g_setTexture = FindMethod("UnityEngine.UI", "RawImage", "set_texture", 1);
    g_videoType = TypeOf("UnityEngine.Video", "VideoPlayer");
    g_rawImageType = TypeOf("UnityEngine.UI", "RawImage");
    g_adventureArtOn = g_getClip != nullptr && g_getTexture != nullptr && g_setTexture != nullptr && g_videoType != nullptr && g_rawImageType != nullptr;
    Log("Adventure title art: %s.", g_adventureArtOn ? "everything needed was found" : "something needed is missing, so it ends at 16:9");
    g_safeAreaOffset = FieldOffset("VampireSurvivors.UI", "UIHelper", "_SafeArea");
    g_fitterShapeOffset = FieldOffset("UnityEngine.UI", "AspectRatioFitter", "m_AspectRatio");
    g_maskPaddingOffset = FieldOffset("UnityEngine.UI", "RectMask2D", "m_Padding");
    g_cropReferenceOffset = FieldOffset("", "ViewportCrop", "_referenceResolution");

    const void* needed[] = { g_getTransform, g_getGameObject, g_getComponent, g_getName, g_setName, g_childCount, g_getChild,
        g_isEnabled, g_setEnabled, g_isActive, g_setActive, g_instantiate, g_getScale, g_setScale, g_getPivot, g_setPivot, g_getRect, g_getSize, g_setSize, g_getPosition, g_setPosition,
        g_getAnchorMin, g_getAnchorMax, g_setAnchorMin, g_setAnchorMax, g_setFitterShape, g_setMaskPadding, g_getSprite, g_setSprite,
        g_keepsShape, g_setKeepsShape, g_getSpriteRect, g_getColour, g_setColour, g_destroyNow, g_findAllOfType, g_helperType, g_fitterType, g_maskType, g_shapeMaskType, g_imageType };
    bool found = g_safeAreaOffset >= 0 && g_fitterShapeOffset >= 0 && g_maskPaddingOffset >= 0 && g_cropReferenceOffset >= 0;
    for (const void* item : needed)
    {
        found = found && item != nullptr;
    }

    g_layoutOn = InstallFeature("Menus and HUD", {
        Require("Unity's layout code and the game's layout fields", found),
        Detour(At("UIHelper.SetUpLandscape", FindMethod("VampireSurvivors.UI", "UIHelper", "SetUpLandscape", 0)), &SetUpLandscapeHook, &g_setUpLandscape),
        Detour(At("ViewportCrop.Update", FindMethod("", "ViewportCrop", "Update", 0)), &ViewportCropHook, &g_viewportCrop),
    });
}
