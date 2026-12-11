// Test build only (build.ps1 -Probe). Logs what the game does, every 8 seconds.
// [Probe] Size=3200x600 in the ini puts the game in a window of that size at 8 and 40 seconds.

struct Rect
{
    float x;
    float y;
    float width;
    float height;
};

struct Vector2
{
    float x;
    float y;
};

static const MethodInfo* g_screenWidth;
static const MethodInfo* g_screenHeight;
static const MethodInfo* g_screenFull;
static const MethodInfo* g_setResolution;
static const MethodInfo* g_pMainDisplay;
static const MethodInfo* g_pSystemWidth;
static const MethodInfo* g_pSystemHeight;
static const MethodInfo* g_vSyncCount;
static const MethodInfo* g_targetFrameRate;
static const MethodInfo* g_qualityLevel;
static const MethodInfo* g_findByType;
static const MethodInfo* g_name;
static const MethodInfo* g_transform;
static const MethodInfo* g_gameObject;
static const MethodInfo* g_activeInHierarchy;
static const MethodInfo* g_getComponent;
static const MethodInfo* g_childCount;
static const MethodInfo* g_child;
static const MethodInfo* g_localScale;
static const MethodInfo* g_rect;
static const MethodInfo* g_anchorMin;
static const MethodInfo* g_anchorMax;
static const MethodInfo* g_allCameras;
static const MethodInfo* g_camRect;
static const MethodInfo* g_camPixelWidth;
static const MethodInfo* g_camPixelHeight;
static const MethodInfo* g_camAspect;
static const MethodInfo* g_camOrtho;
static const MethodInfo* g_camOrthoSize;
static const MethodInfo* g_camFov;
static const MethodInfo* g_camTarget;
static const MethodInfo* g_camDepth;
static const MethodInfo* g_texWidth;
static const MethodInfo* g_texHeight;
static const MethodInfo* g_isRoot;
static const MethodInfo* g_renderMode;
static const MethodInfo* g_sortingOrder;
static const MethodInfo* g_scaleMode;
static const MethodInfo* g_matchMode;
static const MethodInfo* g_match;
static const MethodInfo* g_reference;
static const MethodInfo* g_settings;
static Il2CppClass* g_rectTransformClass;
static Il2CppObject* g_canvasType;
static Il2CppObject* g_scalerType;
static Il2CppObject* g_pixelType;
static Il2CppObject* g_splashType;
static Il2CppObject* g_menuType;
static int g_pResOffset, g_pWindowOffset, g_vsyncOffset, g_qualityOffset, g_pixelOffset;
static int g_pCamera, g_pImage, g_pRender, g_pWidth, g_pHeight, g_pDynamic, g_pRefWidth, g_pRefHeight;
static int g_sizeWidth;
static int g_sizeHeight;
static int g_sceneNumber = -1;

static void NameOf(void* object, char* out, int size)
{
    out[0] = '\0';
    if (object != nullptr)
    {
        TextOf(Call(g_name, object), out, size);
    }
}

// "Canvas/Window/Background" for a component's object.
static void PathOf(void* component, char* out, int size)
{
    out[0] = '\0';
    void* transform = Call(g_transform, component);
    static const MethodInfo* parent = FindMethod("UnityEngine", "Transform", "get_parent", 0);
    char parts[8][64];
    int count = 0;
    while (transform != nullptr && count < 8)
    {
        NameOf(transform, parts[count++], 64);
        transform = Call(parent, transform);
    }

    for (int i = count - 1; i >= 0; i--)
    {
        strcat_s(out, size, parts[i]);
        if (i > 0) strcat_s(out, size, "/");
    }
}

static Il2CppObject* FindAll(Il2CppObject* type)
{
    if (type == nullptr) return nullptr;
    int exclude = 0;
    int unsorted = 0;
    void* args[3] = { type, &exclude, &unsorted };
    return Call(g_findByType, nullptr, args);
}

static void SetWindow()
{
    int mode = 3;
    void* args[3] = { &g_sizeWidth, &g_sizeHeight, &mode };
    Call(g_setResolution, nullptr, args);
    Log("Probe: asked for a %dx%d window", g_sizeWidth, g_sizeHeight);
}

// Active parts under a menu or HUD, three levels deep, with the component types on each.
static void DumpParts(void* parent, int depth)
{
    static const MethodInfo* position = FindMethod("UnityEngine", "RectTransform", "get_anchoredPosition", 0);
    static const MethodInfo* components = FindMethodTaking("UnityEngine", "Component", "GetComponents", 1, "System.Type");
    static Il2CppObject* graphicType = TypeOf("UnityEngine.UI", "Graphic");
    int count = CallValue<int>(g_childCount, parent);
    for (int j = 0; j < count && j < 30; j++)
    {
        void* indexArg[1] = { &j };
        void* item = Call(g_child, parent, indexArg);
        if (item == nullptr || *(Il2CppClass**)item != g_rectTransformClass) continue;
        if (!CallValue<bool>(g_activeInHierarchy, Call(g_gameObject, item))) continue;
        char itemName[64];
        NameOf(item, itemName, 64);
        Vector2 a = CallValue<Vector2>(g_anchorMin, item);
        Vector2 b = CallValue<Vector2>(g_anchorMax, item);
        Vector2 p = CallValue<Vector2>(position, item);
        Rect s = CallValue<Rect>(g_rect, item);

        // The kind of picture or text drawn there, if any.
        char kind[64] = "";
        void* typeArg[1] = { graphicType };
        Il2CppObject* graphics = components != nullptr && graphicType != nullptr ? Call(components, item, typeArg) : nullptr;
        if (ArrayLength(graphics) > 0)
        {
            static auto className = (const char* (*)(Il2CppClass*))GetProcAddress(g_gameAssembly, "il2cpp_class_get_name");
            strcpy_s(kind, className(*(Il2CppClass**)ArrayItem(graphics, 0)));
        }

        Log("%*s%s [%s] anchors (%.2f,%.2f)-(%.2f,%.2f) pos (%.0f,%.0f) size %.0fx%.0f", depth * 4, "", itemName, kind, a.x, a.y, b.x, b.y, p.x, p.y, s.width, s.height);
        if (depth < 4)
        {
            DumpParts(item, depth + 1);
        }
    }
}

static void DumpCanvas(void* canvas)
{
    if (!CallValue<bool>(g_isRoot, canvas)) return;
    char name[64];
    NameOf(canvas, name, 64);
    void* box = Call(g_transform, canvas);
    Rect rect = CallValue<Rect>(g_rect, box);
    float scale = CallValue<float>(g_localScale, box);
    char line[512];
    sprintf_s(line, "canvas %s: mode %d, order %d, rect %.0fx%.0f, scale %.3f", name, CallValue<int>(g_renderMode, canvas), CallValue<int>(g_sortingOrder, canvas), rect.width, rect.height, scale);

    void* typeArg[1] = { g_scalerType };
    void* scaler = Call(g_getComponent, canvas, typeArg);
    if (scaler != nullptr)
    {
        Vector2 reference = CallValue<Vector2>(g_reference, scaler);
        char more[160];
        sprintf_s(more, ", scaler mode %d match mode %d match %.2f ref %.0fx%.0f", CallValue<int>(g_scaleMode, scaler), CallValue<int>(g_matchMode, scaler), CallValue<float>(g_match, scaler), reference.x, reference.y);
        strcat_s(line, more);
    }
    Log("%s", line);
    bool popup = strcmp(name, "Canvas-AchievementsNotification") == 0 || strcmp(name, "Canvas - DC Controller") == 0;

    int children = CallValue<int>(g_childCount, box);
    for (int i = 0; i < children && i < 30; i++)
    {
        void* indexArg[1] = { &i };
        void* child = Call(g_child, box, indexArg);
        if (child == nullptr || *(Il2CppClass**)child != g_rectTransformClass) continue;
        if (!CallValue<bool>(g_activeInHierarchy, Call(g_gameObject, child))) continue;
        NameOf(child, name, 64);
        Vector2 min = CallValue<Vector2>(g_anchorMin, child);
        Vector2 max = CallValue<Vector2>(g_anchorMax, child);
        Rect r = CallValue<Rect>(g_rect, child);
        Log("    child %s anchors (%.2f,%.2f)-(%.2f,%.2f) size %.0fx%.0f", name, min.x, min.y, max.x, max.y, r.width, r.height);
        if (!popup && strcmp(name, "GameHud") != 0 && strcmp(name, "Menus") != 0) continue;
        DumpParts(child, 2);
    }
}

static void Dump(int number, float fps)
{
    void* display = Call(g_pMainDisplay, nullptr);
    Log("######## dump %d: screen %dx%d full %d, monitor %dx%d, vsync %d, frame limit %d, fps %.0f, quality %d", number,
        CallValue<int>(g_screenWidth), CallValue<int>(g_screenHeight), CallValue<bool>(g_screenFull) ? 1 : 0,
        CallValue<int>(g_pSystemWidth, display), CallValue<int>(g_pSystemHeight, display),
        CallValue<int>(g_vSyncCount), CallValue<int>(g_targetFrameRate), fps, CallValue<int>(g_qualityLevel));

    char* settings = (char*)Call(g_settings, nullptr);
    if (settings != nullptr)
    {
        Log("game settings: window %d, resolution %d, vsync %d, quality %d, pixelization %d", *(int*)(settings + g_pWindowOffset),
            *(int*)(settings + g_pResOffset), settings[g_vsyncOffset], *(int*)(settings + g_qualityOffset), *(int*)(settings + g_pixelOffset));
    }

    Log("splash managers %d, main menus %d", ArrayLength(FindAll(g_splashType)), ArrayLength(FindAll(g_menuType)));

    char path[512];
    Il2CppObject* effects = FindAll(g_pixelType);
    for (int i = 0; i < ArrayLength(effects); i++)
    {
        char* effect = (char*)ArrayItem(effects, i);
        PathOf(effect, path, sizeof(path));
        void* render = *(void**)(effect + g_pRender);
        void* image = *(void**)(effect + g_pImage);
        char camera[64];
        NameOf(*(void**)(effect + g_pCamera), camera, 64);
        Rect imageRect = image != nullptr ? CallValue<Rect>(g_rect, Call(g_transform, image)) : Rect();
        Log("pixel effect %s: dynamic %d, ref %dx%d, size %dx%d, texture %dx%d, camera %s, image %.0fx%.0f", path, effect[g_pDynamic],
            *(int*)(effect + g_pRefWidth), *(int*)(effect + g_pRefHeight), *(int*)(effect + g_pWidth), *(int*)(effect + g_pHeight),
            render != nullptr ? CallValue<int>(g_texWidth, render) : 0, render != nullptr ? CallValue<int>(g_texHeight, render) : 0, camera, imageRect.width, imageRect.height);
    }

    Il2CppObject* cameras = Call(g_allCameras, nullptr);
    for (int i = 0; i < ArrayLength(cameras); i++)
    {
        void* cam = ArrayItem(cameras, i);
        PathOf(cam, path, sizeof(path));
        Rect r = CallValue<Rect>(g_camRect, cam);
        void* target = Call(g_camTarget, cam);
        Log("camera %s: rect (%.2f,%.2f,%.2f,%.2f), pixels %dx%d, aspect %.3f, ortho %d size %.2f, fov %.2f, depth %.0f, target %dx%d", path,
            r.x, r.y, r.width, r.height, CallValue<int>(g_camPixelWidth, cam), CallValue<int>(g_camPixelHeight, cam), CallValue<float>(g_camAspect, cam),
            CallValue<bool>(g_camOrtho, cam) ? 1 : 0, CallValue<float>(g_camOrthoSize, cam), CallValue<float>(g_camFov, cam), CallValue<float>(g_camDepth, cam),
            target != nullptr ? CallValue<int>(g_texWidth, target) : 0, target != nullptr ? CallValue<int>(g_texHeight, target) : 0);
    }

    Il2CppObject* canvases = FindAll(g_canvasType);
    for (int i = 0; i < ArrayLength(canvases); i++)
    {
        DumpCanvas(ArrayItem(canvases, i));
    }
}

// Switches on every object under a transform, three levels deep.
static void ShowAll(void* parent, int depth)
{
    static const MethodInfo* setActive = FindMethod("UnityEngine", "GameObject", "SetActive", 1);
    int count = CallValue<int>(g_childCount, parent);
    for (int j = 0; j < count && j < 30; j++)
    {
        void* indexArg[1] = { &j };
        void* item = Call(g_child, parent, indexArg);
        if (item == nullptr) continue;
        bool on = true;
        void* onArg[1] = { &on };
        Call(setActive, Call(g_gameObject, item), onArg);
        if (depth < 3)
        {
            ShowAll(item, depth + 1);
        }
    }
}

// Runs every frame, from the fix's own frame hook.
static void ProbeFrame()
{
    static ULONGLONG started = GetTickCount64();
    static ULONGLONG nextDump = started + 10000;
    static int frames;
    static int dumps;
    static bool sized;
    static bool resized;
    ULONGLONG now = GetTickCount64();
    frames++;

    if (g_sizeWidth > 0 && ((!sized && now > started + 8000) || (!resized && now > started + 40000)))
    {
        resized = sized;
        sized = true;
        SetWindow();
    }

    // [Probe] VsyncOff=1 turns the game's VSync option off at 6 seconds, as the options menu would.
    static bool vsyncDone;
    if (!vsyncDone && now > started + 6000 && GetPrivateProfileIntA("Probe", "VsyncOff", 0, g_iniPath) != 0)
    {
        vsyncDone = true;
        char* settings = (char*)Call(g_settings, nullptr);
        void* graphics = Call(FindMethod("", "GameGraphicsController", "get_Instance", 0), nullptr);
        if (settings != nullptr && graphics != nullptr)
        {
            settings[g_vsyncOffset] = 0;
            Call(FindMethod("", "GameGraphicsController", "UpdateVsync", 0), graphics);
            Log("Probe: game VSync turned off");
        }
    }

    // [Probe] Options=1 opens Options and its graphics tab from the main menu at 14 and 17 seconds.
    static int optionsStep;
    if (optionsStep < 2 && GetPrivateProfileIntA("Probe", "Options", 0, g_iniPath) != 0 && now > started + 14000 + optionsStep * 3000)
    {
        // The main menu is switched off while Options is open, so its options screen is kept from the first step.
        static void* options;
        Il2CppObject* menus = FindAll(g_menuType);
        void* menu = ArrayLength(menus) > 0 ? ArrayItem(menus, 0) : nullptr;
        if (menu != nullptr && optionsStep == 0)
        {
            options = *(void**)((char*)menu + FieldOffset("", "MainMenuController", "m_options"));
            Call(FindMethod("", "MainMenuController", "OpenOptions", 0), menu);
            Log("Probe: opened Options");
        }
        else if (options != nullptr)
        {
            Call(FindMethod("", "OptionsMenuController", "OpenGraphicsTab", 0), options);
            Log("Probe: opened the graphics tab");
        }
        optionsStep++;
    }

    // [Probe] ResSteps=<n> presses the Resolution arrow to the right n times, from 20 seconds, 4 seconds apart.
    // Needs Options=1 so the graphics tab is open.
    static int resStep;
    static int resSteps = GetPrivateProfileIntA("Probe", "ResSteps", 0, g_iniPath);
    if (resStep < resSteps && now > started + 20000 + resStep * 4000)
    {
        Il2CppObject* tabs = FindAll(TypeOf("", "GraphicsTab"));
        if (ArrayLength(tabs) > 0)
        {
            Log("Probe: before Resolution step %d the screen is %dx%d", resStep + 1, CallValue<int>(g_screenWidth), CallValue<int>(g_screenHeight));
            Call(FindMethod("", "GraphicsTab", "ChangeResolutionRight", 0), ArrayItem(tabs, 0));
            Log("Probe: pressed Resolution right");
        }
        resStep++;
    }

    // [Probe] Popups=1 switches on everything under the achievement and controller pop-up canvases at 30 seconds.
    static bool popupsDone;
    if (!popupsDone && now > started + 30000 && GetPrivateProfileIntA("Probe", "Popups", 0, g_iniPath) != 0)
    {
        popupsDone = true;
        Il2CppObject* canvases = FindAll(g_canvasType);
        for (int i = 0; i < ArrayLength(canvases); i++)
        {
            void* canvas = ArrayItem(canvases, i);
            char name[64];
            NameOf(canvas, name, 64);
            if (strcmp(name, "Canvas-AchievementsNotification") == 0 || strcmp(name, "Canvas - DC Controller") == 0)
            {
                ShowAll(Call(g_transform, canvas), 0);
                Log("Probe: switched on everything under %s", name);
            }
        }
    }

    // [Probe] Scene=<number from LoadingScreen.SCENES> loads that scene 25 seconds in.
    static bool sceneAsked;
    if (g_sceneNumber >= 0 && !sceneAsked && now > started + 25000)
    {
        sceneAsked = true;
        void* args[1] = { &g_sceneNumber };
        Call(FindMethod("", "LoadingScreen", "ChangeScene", 1), nullptr, args);
        Log("Probe: asked for scene %d", g_sceneNumber);
    }

    if (now < nextDump) return;
    float fps = frames * 1000.0f / (float)(now - nextDump + 8000);
    nextDump = now + 8000;
    frames = 0;
    Dump(++dumps, fps);
}

static void (*g_sceneLoaded)(int scene, int mode, const MethodInfo* method);

static void SceneLoadedHook(int scene, int mode, const MethodInfo* method)
{
    Log("Probe: scene %d loaded (mode %d)", scene, mode);
    g_sceneLoaded(scene, mode, method);
}

static void InstallProbe()
{
    char size[32];
    GetPrivateProfileStringA("Probe", "Size", "", size, sizeof(size), g_iniPath);
    sscanf_s(size, "%dx%d", &g_sizeWidth, &g_sizeHeight);
    g_sceneNumber = GetPrivateProfileIntA("Probe", "Scene", -1, g_iniPath);

    g_screenWidth = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_screenHeight = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_screenFull = FindMethod("UnityEngine", "Screen", "get_fullScreen", 0);
    g_setResolution = FindMethodTaking("UnityEngine", "Screen", "SetResolution", 3, "UnityEngine.FullScreenMode");
    g_pMainDisplay = FindMethod("UnityEngine", "Display", "get_main", 0);
    g_pSystemWidth = FindMethod("UnityEngine", "Display", "get_systemWidth", 0);
    g_pSystemHeight = FindMethod("UnityEngine", "Display", "get_systemHeight", 0);
    g_vSyncCount = FindMethod("UnityEngine", "QualitySettings", "get_vSyncCount", 0);
    g_targetFrameRate = FindMethod("UnityEngine", "Application", "get_targetFrameRate", 0);
    g_qualityLevel = FindMethod("UnityEngine", "QualitySettings", "GetQualityLevel", 0);
    g_findByType = FindMethod("UnityEngine", "Object", "FindObjectsByType", 3);
    g_name = FindMethod("UnityEngine", "Object", "get_name", 0);
    g_transform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_gameObject = FindMethod("UnityEngine", "Component", "get_gameObject", 0);
    g_activeInHierarchy = FindMethod("UnityEngine", "GameObject", "get_activeInHierarchy", 0);
    g_getComponent = FindMethodTaking("UnityEngine", "Component", "GetComponent", 1, "System.Type");
    g_childCount = FindMethod("UnityEngine", "Transform", "get_childCount", 0);
    g_child = FindMethod("UnityEngine", "Transform", "GetChild", 1);
    g_localScale = FindMethod("UnityEngine", "Transform", "get_localScale", 0);
    g_rect = FindMethod("UnityEngine", "RectTransform", "get_rect", 0);
    g_anchorMin = FindMethod("UnityEngine", "RectTransform", "get_anchorMin", 0);
    g_anchorMax = FindMethod("UnityEngine", "RectTransform", "get_anchorMax", 0);
    g_allCameras = FindMethod("UnityEngine", "Camera", "get_allCameras", 0);
    g_camRect = FindMethod("UnityEngine", "Camera", "get_rect", 0);
    g_camPixelWidth = FindMethod("UnityEngine", "Camera", "get_pixelWidth", 0);
    g_camPixelHeight = FindMethod("UnityEngine", "Camera", "get_pixelHeight", 0);
    g_camAspect = FindMethod("UnityEngine", "Camera", "get_aspect", 0);
    g_camOrtho = FindMethod("UnityEngine", "Camera", "get_orthographic", 0);
    g_camOrthoSize = FindMethod("UnityEngine", "Camera", "get_orthographicSize", 0);
    g_camFov = FindMethod("UnityEngine", "Camera", "get_fieldOfView", 0);
    g_camTarget = FindMethod("UnityEngine", "Camera", "get_targetTexture", 0);
    g_camDepth = FindMethod("UnityEngine", "Camera", "get_depth", 0);
    g_texWidth = FindMethod("UnityEngine", "RenderTexture", "get_width", 0);
    g_texHeight = FindMethod("UnityEngine", "RenderTexture", "get_height", 0);
    g_isRoot = FindMethod("UnityEngine", "Canvas", "get_isRootCanvas", 0);
    g_renderMode = FindMethod("UnityEngine", "Canvas", "get_renderMode", 0);
    g_sortingOrder = FindMethod("UnityEngine", "Canvas", "get_sortingOrder", 0);
    g_scaleMode = FindMethod("UnityEngine.UI", "CanvasScaler", "get_uiScaleMode", 0);
    g_matchMode = FindMethod("UnityEngine.UI", "CanvasScaler", "get_screenMatchMode", 0);
    g_match = FindMethod("UnityEngine.UI", "CanvasScaler", "get_matchWidthOrHeight", 0);
    g_reference = FindMethod("UnityEngine.UI", "CanvasScaler", "get_referenceResolution", 0);
    g_settings = FindMethod("BUP", "GameSettings", "get_Instance", 0);
    g_rectTransformClass = FindClass("UnityEngine", "RectTransform");
    g_canvasType = TypeOf("UnityEngine", "Canvas");
    g_scalerType = TypeOf("UnityEngine.UI", "CanvasScaler");
    g_pixelType = TypeOf("", "PixelEffectOnImage");
    g_splashType = TypeOf("QUByte.Utils", "SplashManager");
    g_menuType = TypeOf("", "MainMenuController");
    g_pResOffset = FieldOffset("BUP", "GameSettings", "<ResWindow>k__BackingField");
    g_pWindowOffset = FieldOffset("BUP", "GameSettings", "<WindowType>k__BackingField");
    g_vsyncOffset = FieldOffset("BUP", "GameSettings", "<Vsync>k__BackingField");
    g_qualityOffset = FieldOffset("BUP", "GameSettings", "<GameQuality>k__BackingField");
    g_pixelOffset = FieldOffset("BUP", "GameSettings", "<GamePixelization>k__BackingField");
    g_pCamera = FieldOffset("", "PixelEffectOnImage", "m_camera");
    g_pImage = FieldOffset("", "PixelEffectOnImage", "m_image");
    g_pRender = FieldOffset("", "PixelEffectOnImage", "m_render");
    g_pWidth = FieldOffset("", "PixelEffectOnImage", "width");
    g_pHeight = FieldOffset("", "PixelEffectOnImage", "height");
    g_pDynamic = FieldOffset("", "PixelEffectOnImage", "dynamicRes");
    g_pRefWidth = FieldOffset("", "PixelEffectOnImage", "referenceWidth");
    g_pRefHeight = FieldOffset("", "PixelEffectOnImage", "refenceHeight");

    bool scenes = Hook(FindMethod("UnityEngine.SceneManagement", "SceneManager", "Internal_SceneLoaded", 2), &SceneLoadedHook, &g_sceneLoaded);
    Log("Probe: on, window %dx%d, scene log %s", g_sizeWidth, g_sizeHeight, scenes ? "on" : "failed");
}
