// Test build only (build.ps1 -Probe). Logs what the game does.
// F9 writes the layout of whatever is playing video and of the loading screen.

static const MethodInfo* (*il2cpp_class_get_methods)(Il2CppClass* klass, void** iterator);
static const char* (*il2cpp_method_get_name)(const MethodInfo* method);
static unsigned int (*il2cpp_method_get_param_count)(const MethodInfo* method);
static const Il2CppType* (*il2cpp_method_get_param)(const MethodInfo* method, unsigned int index);
static char* (*il2cpp_type_get_name)(const Il2CppType* type);
static bool (*il2cpp_method_is_generic)(const MethodInfo* method);

static const MethodInfo* g_getChildCount;
static const MethodInfo* g_getChild;
static const MethodInfo* g_getLossyScale;
static const MethodInfo* g_getRect;
static const MethodInfo* g_getComponent;
static const MethodInfo* g_findObjects;
static const MethodInfo* g_activeInHierarchy;
static const MethodInfo* g_videoRenderMode;
static const MethodInfo* g_videoAspect;
static const MethodInfo* g_videoWidth;
static const MethodInfo* g_videoHeight;
static const MethodInfo* g_videoIsPlaying;
static Il2CppClass* g_rectTransformClass;
static Il2CppObject* g_fitterType;
static Il2CppObject* g_rawImageType;
static Il2CppObject* g_imageType;
static Il2CppObject* g_videoType;

// The loading screen's background, once seen.
static void* g_loadingBackground;

// Set to write every part of a window, however small.
static bool g_dumpAll;
static Il2CppObject* g_animatorType;

// Picks the overload that takes one argument of the named type.
static const MethodInfo* FindMethodTaking(const char* nameSpace, const char* className, const char* name, const char* argType)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    void* iterator = nullptr;
    while (klass != nullptr)
    {
        const MethodInfo* method = il2cpp_class_get_methods(klass, &iterator);
        if (method == nullptr) break;
        if (strcmp(il2cpp_method_get_name(method), name) != 0 || il2cpp_method_get_param_count(method) != 1 || il2cpp_method_is_generic(method)) continue;
        if (strcmp(il2cpp_type_get_name(il2cpp_method_get_param(method, 0)), argType) == 0)
        {
            return method;
        }
    }

    Log("Method %s.%s(%s) not found", className, name, argType);
    return nullptr;
}

// "Canvas/Window/Background" for the object a component sits on.
static void ObjectPath(void* component, char* path, size_t size)
{
    char names[8][64];
    int count = 0;
    void* transform = Call(g_getTransform, component);
    while (transform != nullptr && count < 8)
    {
        ObjectName(transform, names[count], 64);
        count++;
        transform = Call(g_getParent, transform);
    }

    path[0] = '\0';
    for (int i = count - 1; i >= 0; i--)
    {
        strcat_s(path, size, names[i]);
        if (i > 0)
        {
            strcat_s(path, size, "/");
        }
    }
}

// Writes every part of a window that is at least a third of the screen wide, with its size in pixels.
static void DumpTree(void* transform, int depth, int* lines)
{
    if (depth > (g_dumpAll ? 14 : 9) || *lines > (g_dumpAll ? 400 : 150)) return;

    void* gameObject = Call(g_getGameObject, transform);
    Il2CppObject* active = Call(g_activeInHierarchy, gameObject);
    if (active == nullptr || *((char*)active + 0x10) == 0) return;

    if (*(Il2CppClass**)transform == g_rectTransformClass)
    {
        Il2CppObject* rect = Call(g_getRect, transform);
        Il2CppObject* scale = Call(g_getLossyScale, transform);
        if (rect != nullptr && scale != nullptr)
        {
            float* r = (float*)((char*)rect + 0x10);
            float* s = (float*)((char*)scale + 0x10);
            float width = r[2] * s[0];
            float height = r[3] * s[1];
            if (g_dumpAll || width >= CallInt(g_getWidth) / 3.0f)
            {
                char name[64];
                ObjectName(transform, name, 64);
                void* typeArg[1];
                char parts[160] = "";
                typeArg[0] = g_fitterType;
                void* fitter = Call(g_getComponent, transform, typeArg);
                if (fitter != nullptr)
                {
                    sprintf_s(parts, " fitter mode %d ratio %.4f", *(int*)((char*)fitter + g_modeOffset), *(float*)((char*)fitter + g_ratioOffset));
                }

                typeArg[0] = g_rawImageType;
                if (Call(g_getComponent, transform, typeArg) != nullptr) strcat_s(parts, " RawImage");
                typeArg[0] = g_imageType;
                if (Call(g_getComponent, transform, typeArg) != nullptr) strcat_s(parts, " Image");
                typeArg[0] = g_videoType;
                if (Call(g_getComponent, transform, typeArg) != nullptr) strcat_s(parts, " VideoPlayer");
                typeArg[0] = g_animatorType;
                if (Call(g_getComponent, transform, typeArg) != nullptr) strcat_s(parts, " Animator");

                Log("%*s%s %.0fx%.0f (rect %.0fx%.0f)%s", depth * 2, "", name, width, height, r[2], r[3], parts);
                (*lines)++;
            }
        }
    }

    int children = CallInt(g_getChildCount, transform);
    for (int i = 0; i < children; i++)
    {
        void* indexArg[1] = { &i };
        void* child = Call(g_getChild, transform, indexArg);
        if (child != nullptr)
        {
            DumpTree(child, depth + 1, lines);
        }
    }
}

static void DumpWindowOf(void* component, const char* what)
{
    void* root = Call(g_getTransform, component);
    for (void* parent = root; parent != nullptr; parent = Call(g_getParent, parent))
    {
        root = parent;
    }

    char path[600];
    ObjectPath(component, path, sizeof(path));
    Log("--- %s: %s (screen %dx%d)", what, path, CallInt(g_getWidth), CallInt(g_getHeight));
    int lines = 0;
    DumpTree(root, 0, &lines);
}

static void DumpVideos()
{
    void* typeArg[1] = { g_videoType };
    Il2CppObject* players = Call(g_findObjects, nullptr, typeArg);
    int count = players != nullptr ? (int)*(size_t*)((char*)players + 0x18) : 0;
    SYSTEMTIME now;
    GetLocalTime(&now);
    Log("=== F9 at %02d:%02d:%02d: %d video player(s)", now.wHour, now.wMinute, now.wSecond, count);
    for (int i = 0; i < count; i++)
    {
        void* player = ((void**)((char*)players + 0x20))[i];
        Il2CppObject* playing = Call(g_videoIsPlaying, player);
        Log("Video: playing %d, render mode %d, aspect mode %d, clip %dx%d", playing != nullptr ? *((char*)playing + 0x10) : -1,
            CallInt(g_videoRenderMode, player), CallInt(g_videoAspect, player), CallInt(g_videoWidth, player), CallInt(g_videoHeight, player));
        DumpWindowOf(player, "video");
    }

    if (g_loadingBackground != nullptr)
    {
        DumpWindowOf(g_loadingBackground, "loading screen");
    }
}

static const MethodInfo* g_getTargetRate;
static const MethodInfo* g_getVSync;
static const MethodInfo* g_getFocused;

static bool g_probeFrames;
static bool g_probeViews;

// Runs every frame, from the fix's own frame hook.
static void ProbeFrame()
{
    if (!g_probeFrames) return;

    // Every five seconds for the first two minutes: frames drawn and what is limiting them.
    static ULONGLONG first = GetTickCount64();
    static ULONGLONG last = first;
    static int frames;
    frames++;
    ULONGLONG tick = GetTickCount64();
    if (tick - last >= 5000 && tick - first < 120000)
    {
        Il2CppObject* focused = Call(g_getFocused, nullptr);
        Log("Frames: %.0f a second, frame limit %d, vsync %d, focused %d", frames * 1000.0 / (tick - last), CallInt(g_getTargetRate), CallInt(g_getVSync), focused != nullptr ? *((char*)focused + 0x10) : -1);
        frames = 0;
        last = tick;
    }

    static bool f9Down;
    bool f9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;

    if (f9 && !f9Down)
    {
        DumpVideos();
    }

    f9Down = f9;
}

static void ProbeFitter(void* self)
{
    // Each fitter is written once per mode and screen size.
    struct Seen
    {
        void* fitter;
        int mode;
        int width;
        int height;
    };
    static Seen seen[512];
    static int seenCount;

    int mode = *(int*)((char*)self + g_modeOffset);
    int width = CallInt(g_getWidth);
    int height = CallInt(g_getHeight);
    for (int i = 0; i < seenCount; i++)
    {
        if (seen[i].fitter == self && seen[i].mode == mode && seen[i].width == width && seen[i].height == height) return;
    }

    if (seenCount < 512)
    {
        seen[seenCount++] = { self, mode, width, height };
    }

    char path[600];
    ObjectPath(self, path, sizeof(path));
    Log("Fitter mode %d ratio %.4f screen %dx%d: %s", mode, *(float*)((char*)self + g_ratioOffset), width, height, path);

    if (strstr(path, "LoadingMenu") != nullptr && IsBackgroundPicture(self)) g_loadingBackground = self;

    static bool titleDumped;
    if (!titleDumped && strstr(path, "IIS") != nullptr && IsBackgroundPicture(self))
    {
        titleDumped = true;
        g_dumpAll = true;
        DumpWindowOf(self, "title screen");
        g_dumpAll = false;
    }
}

static const MethodInfo* g_anchorMin;
static const MethodInfo* g_anchorMax;
static const MethodInfo* g_anchoredPosition;
static const MethodInfo* g_sizeDelta;
static int g_viewRootOffset;
static const MethodInfo* g_objectTransform;

static void LogRect(void* transform, int depth)
{
    char name[64];
    ObjectName(transform, name, 64);
    void* gameObject = Call(g_getGameObject, transform);
    Il2CppObject* active = Call(g_activeInHierarchy, gameObject);
    if (*(Il2CppClass**)transform != g_rectTransformClass)
    {
        Log("%*s%s (not a rect)", depth * 2, "", name);
        return;
    }

    Il2CppObject* values[5] = { Call(g_anchorMin, transform), Call(g_anchorMax, transform), Call(g_anchoredPosition, transform), Call(g_sizeDelta, transform), Call(g_getRect, transform) };
    for (Il2CppObject* value : values)
    {
        if (value == nullptr)
        {
            Log("%*s%s (could not read)", depth * 2, "", name);
            return;
        }
    }

    float* min = (float*)((char*)values[0] + 0x10);
    float* max = (float*)((char*)values[1] + 0x10);
    float* pos = (float*)((char*)values[2] + 0x10);
    float* size = (float*)((char*)values[3] + 0x10);
    float* rect = (float*)((char*)values[4] + 0x10);
    Log("%*s%s%s anchors %.2f,%.2f-%.2f,%.2f pos %.0f,%.0f size %.0f,%.0f rect %.0fx%.0f", depth * 2, "", name, active != nullptr && *((char*)active + 0x10) ? "" : " (hidden)",
        min[0], min[1], max[0], max[1], pos[0], pos[1], size[0], size[1], rect[2], rect[3]);
}

static void LogChildren(void* transform, int depth, int maxDepth)
{
    LogRect(transform, depth);
    if (depth >= maxDepth) return;
    int children = CallInt(g_getChildCount, transform);
    for (int i = 0; i < children && i < 40; i++)
    {
        void* indexArg[1] = { &i };
        void* child = Call(g_getChild, transform, indexArg);
        if (child != nullptr)
        {
            LogChildren(child, depth + 1, maxDepth);
        }
    }
}

// Every window the game shows passes through here. Writes each window's layout once.
static void ProbeView(void* self, float value)
{
    if (!g_probeViews) return;

    static char seen[64][64];
    static int seenCount;
    char name[64];
    ObjectName(self, name, 64);
    for (int i = 0; i < seenCount; i++)
    {
        if (strcmp(seen[i], name) == 0) return;
    }
    if (seenCount < 64) strcpy_s(seen[seenCount++], 64, name);

    void* root = *(void**)((char*)self + g_viewRootOffset);
    char path[600];
    ObjectPath(self, path, sizeof(path));
    Log("=== Window %s, scale %.2f, screen %dx%d", path, value, CallInt(g_getWidth), CallInt(g_getHeight));
    LogChildren(Call(g_getTransform, self), 0, 2);
    if (root != nullptr)
    {
        Log("  Root:");
        // Root is a GameObject, not a component.
        LogChildren(Call(g_objectTransform, root), 1, 3);
    }
}

static void InstallProbe()
{
    struct Import
    {
        void* target;
        const char* name;
    };
    const Import imports[] = {
        { &il2cpp_class_get_methods, "il2cpp_class_get_methods" },
        { &il2cpp_method_get_name, "il2cpp_method_get_name" },
        { &il2cpp_method_get_param_count, "il2cpp_method_get_param_count" },
        { &il2cpp_method_get_param, "il2cpp_method_get_param" },
        { &il2cpp_type_get_name, "il2cpp_type_get_name" },
        { &il2cpp_method_is_generic, "il2cpp_method_is_generic" },
    };
    for (const Import& import : imports)
    {
        *(FARPROC*)import.target = GetProcAddress(g_gameAssembly, import.name);
        if (*(FARPROC*)import.target == nullptr)
        {
            Log("Probe: %s is missing, off", import.name);
            return;
        }
    }

    g_activeInHierarchy = FindMethod("UnityEngine", "GameObject", "get_activeInHierarchy", 0);
    g_getChildCount = FindMethod("UnityEngine", "Transform", "get_childCount", 0);
    g_getChild = FindMethod("UnityEngine", "Transform", "GetChild", 1);
    g_getLossyScale = FindMethod("UnityEngine", "Transform", "get_lossyScale", 0);
    g_getRect = FindMethod("UnityEngine", "RectTransform", "get_rect", 0);
    g_getComponent = FindMethodTaking("UnityEngine", "Component", "GetComponent", "System.Type");
    g_findObjects = FindMethodTaking("UnityEngine", "Object", "FindObjectsOfType", "System.Type");
    g_videoRenderMode = FindMethod("UnityEngine.Video", "VideoPlayer", "get_renderMode", 0);
    g_videoAspect = FindMethod("UnityEngine.Video", "VideoPlayer", "get_aspectRatio", 0);
    g_videoWidth = FindMethod("UnityEngine.Video", "VideoPlayer", "get_width", 0);
    g_videoHeight = FindMethod("UnityEngine.Video", "VideoPlayer", "get_height", 0);
    g_videoIsPlaying = FindMethod("UnityEngine.Video", "VideoPlayer", "get_isPlaying", 0);
    g_rectTransformClass = FindClass("UnityEngine", "RectTransform");
    g_fitterType = TypeOf("UnityEngine.UI", "AspectRatioFitter");
    g_rawImageType = TypeOf("UnityEngine.UI", "RawImage");
    g_imageType = TypeOf("UnityEngine.UI", "Image");
    g_videoType = TypeOf("UnityEngine.Video", "VideoPlayer");
    g_animatorType = TypeOf("UnityEngine", "Animator");

    const void* needed[] = { g_getName, g_getTransform, g_getGameObject, g_activeInHierarchy, g_getParent, g_getChildCount, g_getChild,
        g_getLossyScale, g_getRect, g_getComponent, g_findObjects, g_getWidth, g_getHeight, g_videoRenderMode, g_videoAspect, g_videoWidth,
        g_videoHeight, g_videoIsPlaying, g_rectTransformClass, g_fitterType, g_rawImageType, g_imageType, g_videoType };
    for (const void* item : needed)
    {
        if (item == nullptr)
        {
            Log("Probe: not everything was found, off");
            return;
        }
    }

    g_getTargetRate = FindMethod("UnityEngine", "Application", "get_targetFrameRate", 0);
    g_getVSync = FindMethod("UnityEngine", "QualitySettings", "get_vSyncCount", 0);
    g_getFocused = FindMethod("UnityEngine", "Application", "get_isFocused", 0);
    g_probeFrames = true;

    g_anchorMin = FindMethod("UnityEngine", "RectTransform", "get_anchorMin", 0);
    g_anchorMax = FindMethod("UnityEngine", "RectTransform", "get_anchorMax", 0);
    g_anchoredPosition = FindMethod("UnityEngine", "RectTransform", "get_anchoredPosition", 0);
    g_sizeDelta = FindMethod("UnityEngine", "RectTransform", "get_sizeDelta", 0);
    g_viewRootOffset = FieldOffset("KingArt.Ui.Public.MVVM", "View", "Root");
    g_objectTransform = FindMethod("UnityEngine", "GameObject", "get_transform", 0);
    g_probeViews = g_objectTransform != nullptr && g_anchorMin != nullptr && g_anchorMax != nullptr && g_anchoredPosition != nullptr && g_sizeDelta != nullptr && g_viewRootOffset >= 0;
    Log("Probe: F9 key on, window layouts %s", g_probeViews ? "on" : "failed");
}
