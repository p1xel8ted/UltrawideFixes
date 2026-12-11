#include <windows.h>
#include <winternl.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"

// Blades & Battles ultrawide fix.
// The game's code is found by class and method name when it starts, so a game update that only
// moves code around does not break this.

struct Il2CppClass;
struct Il2CppImage;
struct Il2CppAssembly;
struct Il2CppDomain;
struct Il2CppObject;
struct Il2CppType;
struct FieldInfo;
struct MethodInfo
{
    void* code;
};

typedef int (*InitFn)(const char* domainName);

static HMODULE g_gameAssembly;
static InitFn g_il2cppInit;
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

static Il2CppDomain* (*il2cpp_domain_get)();
static const Il2CppAssembly** (*il2cpp_domain_get_assemblies)(const Il2CppDomain* domain, size_t* count);
static const Il2CppImage* (*il2cpp_assembly_get_image)(const Il2CppAssembly* assembly);
static Il2CppClass* (*il2cpp_class_from_name)(const Il2CppImage* image, const char* nameSpace, const char* name);
static const MethodInfo* (*il2cpp_class_get_method_from_name)(Il2CppClass* klass, const char* name, int argCount);
static FieldInfo* (*il2cpp_class_get_field_from_name)(Il2CppClass* klass, const char* name);
static size_t (*il2cpp_field_get_offset)(FieldInfo* field);
static Il2CppObject* (*il2cpp_runtime_invoke)(const MethodInfo* method, void* self, void** args, Il2CppObject** exception);
static const Il2CppType* (*il2cpp_class_get_type)(Il2CppClass* klass);
static Il2CppObject* (*il2cpp_type_get_object)(const Il2CppType* type);
static const MethodInfo* (*il2cpp_class_get_methods)(Il2CppClass* klass, void** iterator);
static const char* (*il2cpp_method_get_name)(const MethodInfo* method);
static unsigned int (*il2cpp_method_get_param_count)(const MethodInfo* method);
static const Il2CppType* (*il2cpp_method_get_param)(const MethodInfo* method, unsigned int index);
static char* (*il2cpp_type_get_name)(const Il2CppType* type);

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%5.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

static Il2CppClass* FindClass(const char* nameSpace, const char* name)
{
    size_t count = 0;
    const Il2CppAssembly** assemblies = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &count);
    for (size_t i = 0; i < count; i++)
    {
        Il2CppClass* klass = il2cpp_class_from_name(il2cpp_assembly_get_image(assemblies[i]), nameSpace, name);
        if (klass != nullptr)
        {
            return klass;
        }
    }

    Log("Class %s.%s not found", nameSpace, name);
    return nullptr;
}

static const MethodInfo* FindMethod(const char* nameSpace, const char* className, const char* name, int argCount)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    if (klass == nullptr) return nullptr;

    const MethodInfo* method = il2cpp_class_get_method_from_name(klass, name, argCount);
    if (method == nullptr || method->code == nullptr)
    {
        Log("Method %s.%s not found", className, name);
        return nullptr;
    }

    return method;
}

// Picks the overload whose last argument is of the named type.
static const MethodInfo* FindMethodTaking(const char* nameSpace, const char* className, const char* name, int argCount, const char* lastArgType)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    void* iterator = nullptr;
    while (klass != nullptr)
    {
        const MethodInfo* method = il2cpp_class_get_methods(klass, &iterator);
        if (method == nullptr) break;
        if (strcmp(il2cpp_method_get_name(method), name) != 0 || il2cpp_method_get_param_count(method) != (unsigned int)argCount) continue;
        if (strcmp(il2cpp_type_get_name(il2cpp_method_get_param(method, argCount - 1)), lastArgType) == 0) return method;
    }

    Log("Method %s.%s(.., %s) not found", className, name, lastArgType);
    return nullptr;
}

static int FieldOffset(const char* nameSpace, const char* className, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    FieldInfo* field = klass != nullptr ? il2cpp_class_get_field_from_name(klass, name) : nullptr;
    if (field == nullptr)
    {
        Log("Field %s.%s not found", className, name);
        return -1;
    }

    return (int)il2cpp_field_get_offset(field);
}

// Sends a game method to ours and gives back the way to call the game's own.
template <typename T>
static bool Hook(const MethodInfo* method, T replacement, T* original)
{
    if (method == nullptr) return false;
    return MH_CreateHook(method->code, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(method->code) == MH_OK;
}

static Il2CppObject* Call(const MethodInfo* method, void* self, void** args = nullptr)
{
    if (method == nullptr) return nullptr;
    Il2CppObject* exception = nullptr;
    Il2CppObject* result = il2cpp_runtime_invoke(method, self, args, &exception);
    return exception == nullptr ? result : nullptr;
}

// Value types come back boxed, with the value after the object header.
template <typename T>
static T CallValue(const MethodInfo* method, void* self = nullptr)
{
    Il2CppObject* boxed = Call(method, self);
    return boxed != nullptr ? *(T*)((char*)boxed + 0x10) : T();
}

static void TextOf(Il2CppObject* text, char* out, int size)
{
    out[0] = '\0';
    if (text == nullptr) return;
    int written = WideCharToMultiByte(CP_UTF8, 0, (wchar_t*)((char*)text + 0x14), *(int*)((char*)text + 0x10), out, size - 1, nullptr, nullptr);
    out[written] = '\0';
}

static Il2CppObject* TypeOf(const char* nameSpace, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, name);
    return klass != nullptr ? il2cpp_type_get_object(il2cpp_class_get_type(klass)) : nullptr;
}

static int ArrayLength(Il2CppObject* array)
{
    return array != nullptr ? (int)*(size_t*)((char*)array + 0x18) : 0;
}

static void* ArrayItem(Il2CppObject* array, int index)
{
    return ((void**)((char*)array + 0x20))[index];
}

#ifdef PROBE
#include "probe.inl"
#endif

static Il2CppObject* (*il2cpp_string_new)(const char* text);
static void (*il2cpp_field_static_get_value)(FieldInfo* field, void* value);

static void* StaticField(const char* nameSpace, const char* className, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    FieldInfo* field = klass != nullptr ? il2cpp_class_get_field_from_name(klass, name) : nullptr;
    void* value = nullptr;
    if (field != nullptr)
    {
        il2cpp_field_static_get_value(field, &value);
    }

    return value;
}

static const MethodInfo* g_width;
static const MethodInfo* g_height;
static const MethodInfo* g_findAllOfType;
static FILETIME g_iniTime;

static Il2CppObject* FindAllOfType(Il2CppObject* type)
{
    if (type == nullptr || g_findAllOfType == nullptr) return nullptr;
    int exclude = 0;
    int unsorted = 0;
    void* args[3] = { type, &exclude, &unsorted };
    return Call(g_findAllOfType, nullptr, args);
}

// ---- Resolution ----

// The game's own sizes, in the order of its resolution option. The monitor's own size is added after them.
static const int Sizes[6][2] = { { 1280, 720 }, { 1280, 800 }, { 1366, 768 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 } };
static const int MonitorEntry = 6;

struct Resolution
{
    int width;
    int height;
    unsigned int refreshNumerator;
    unsigned int refreshDenominator;
};

static const MethodInfo* g_mainDisplay;
static const MethodInfo* g_systemWidth;
static const MethodInfo* g_systemHeight;
static const MethodInfo* g_listedSizes;
static const MethodInfo* g_setScreen;
static const MethodInfo* g_settingsInstance;
static const MethodInfo* g_graphicsInstance;
static const MethodInfo* g_updateScreen;
static const MethodInfo* g_storeSettings;
static const MethodInfo* g_save;
static const MethodInfo* g_forceText;
static int g_resOffset;
static int g_windowOffset;
static int g_tabResolutionOffset;
static int g_valueTextOffset;
static bool g_firstLaunchDone;
static bool g_firstLaunchAsked;

#ifdef PROBE
// [Probe] Monitor=3200x600 pretends the monitor is that size, and the game's choice of it opens in a window.
static int g_pretendWidth;
static int g_pretendHeight;
#endif

static void MonitorSize(int* width, int* height)
{
#ifdef PROBE
    if (g_pretendWidth > 0)
    {
        *width = g_pretendWidth;
        *height = g_pretendHeight;
        return;
    }
#endif
    void* display = Call(g_mainDisplay, nullptr);
    *width = display != nullptr ? CallValue<int>(g_systemWidth, display) : 0;
    *height = display != nullptr ? CallValue<int>(g_systemHeight, display) : 0;
}

// The option's entry for the monitor's own size: one of the game's when it already has it.
static int MonitorIndex()
{
    int width;
    int height;
    MonitorSize(&width, &height);
    for (int i = 0; i < 6; i++)
    {
        if (Sizes[i][0] == width && Sizes[i][1] == height) return i;
    }

    return MonitorEntry;
}

// The game only offers sizes that Windows lists for the monitor.
static bool IsListed(int width, int height)
{
    Il2CppObject* list = Call(g_listedSizes, nullptr);
    Resolution* items = list != nullptr ? (Resolution*)((char*)list + 0x20) : nullptr;
    for (int i = 0; i < ArrayLength(list); i++)
    {
        if (items[i].width == width && items[i].height == height) return true;
    }

    return false;
}

static bool IsOffered(int entry)
{
    return entry == MonitorEntry ? MonitorIndex() == MonitorEntry : IsListed(Sizes[entry][0], Sizes[entry][1]);
}

static int (*g_changeResolution)(void* self, bool next, const MethodInfo* method);

// The left and right arrows of the game's Resolution option, with the monitor's size as a seventh entry.
static int ChangeResolutionHook(void* self, bool next, const MethodInfo*)
{
    int* entry = (int*)((char*)self + g_resOffset);
    int candidate = *entry;
    for (int i = 0; i < 7; i++)
    {
        candidate = next ? (candidate + 1) % 7 : (candidate + 6) % 7;
        if (IsOffered(candidate))
        {
            *entry = candidate;
            break;
        }
    }

    return *entry;
}

static void (*g_updateScreenOriginal)(void* self, const MethodInfo* method);

// The game applies its resolution option here. Its own sizes go through as before; the monitor's
// size is applied the same way, with the same window mode.
static void UpdateScreenHook(void* self, const MethodInfo* method)
{
    char* settings = (char*)Call(g_settingsInstance, nullptr);
    if (settings != nullptr && *(int*)(settings + g_resOffset) == MonitorEntry)
    {
        // The game's window types are full screen, windowed and borderless, in Unity's numbers 0, 3 and 1.
        const int modes[3] = { 0, 3, 1 };
        int windowType = *(int*)(settings + g_windowOffset);
        int mode = windowType >= 0 && windowType < 3 ? modes[windowType] : 1;
#ifdef PROBE
        if (g_pretendWidth > 0)
        {
            mode = 3;
        }
#endif
        int width;
        int height;
        MonitorSize(&width, &height);
        void* args[3] = { &width, &height, &mode };
        Call(g_setScreen, nullptr, args);
        Log("Resolution: %dx%d (the monitor's own)", width, height);
    }

    g_updateScreenOriginal(self, method);
}

static void (*g_updateResolutionText)(void* self, const MethodInfo* method);

// The option shows 1920x1080 for any entry it does not know, so the monitor's size is written in.
static void UpdateResolutionTextHook(void* self, const MethodInfo* method)
{
    g_updateResolutionText(self, method);

    char* settings = (char*)Call(g_settingsInstance, nullptr);
    void* button = *(void**)((char*)self + g_tabResolutionOffset);
    void* text = button != nullptr ? *(void**)((char*)button + g_valueTextOffset) : nullptr;
    if (settings == nullptr || text == nullptr || *(int*)(settings + g_resOffset) != MonitorEntry) return;

    int width;
    int height;
    MonitorSize(&width, &height);
    char size[32];
    sprintf_s(size, "%dx%d", width, height);
    void* args[1] = { il2cpp_string_new(size) };
    Call(g_forceText, text, args);
}

// On the first launch with the fix, picks the monitor's size in the game's option and saves it,
// as closing the options menu would. Marked done in the ini once the screen really is that size.
static void FirstLaunch()
{
    if (g_firstLaunchDone) return;

    int width;
    int height;
    MonitorSize(&width, &height);
    if (g_firstLaunchAsked)
    {
        if (CallValue<int>(g_width) == width && CallValue<int>(g_height) == height)
        {
            g_firstLaunchDone = true;
            WritePrivateProfileStringA("Internal", "MonitorResolutionSet", "1", g_iniPath);
            WIN32_FILE_ATTRIBUTE_DATA info;
            if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info))
            {
                g_iniTime = info.ftLastWriteTime;
            }
            Log("First launch: the game is at %dx%d and has saved it", width, height);
        }
        return;
    }

    char* settings = (char*)Call(g_settingsInstance, nullptr);
    void* saves = StaticField("", "SaveManager", "s_instance");
    void* graphics = Call(g_graphicsInstance, nullptr);
    if (settings == nullptr || saves == nullptr || graphics == nullptr) return;

    g_firstLaunchAsked = true;
    *(int*)(settings + g_resOffset) = MonitorIndex();
    void* settingsArg[1] = { settings };
    Call(g_storeSettings, saves, settingsArg);
    int data = 0;
    void* fileArg[1] = { &data };
    Call(g_save, saves, fileArg);
    Call(g_updateScreen, graphics);
    Log("First launch: asked the game for %dx%d and saved it", width, height);
}

static void InstallResolution()
{
#ifdef PROBE
    char pretend[32];
    GetPrivateProfileStringA("Probe", "Monitor", "", pretend, sizeof(pretend), g_iniPath);
    sscanf_s(pretend, "%dx%d", &g_pretendWidth, &g_pretendHeight);
#endif
    g_mainDisplay = FindMethod("UnityEngine", "Display", "get_main", 0);
    g_systemWidth = FindMethod("UnityEngine", "Display", "get_systemWidth", 0);
    g_systemHeight = FindMethod("UnityEngine", "Display", "get_systemHeight", 0);
    g_listedSizes = FindMethod("UnityEngine", "Screen", "get_resolutions", 0);
    g_setScreen = FindMethodTaking("UnityEngine", "Screen", "SetResolution", 3, "UnityEngine.FullScreenMode");
    g_settingsInstance = FindMethod("BUP", "GameSettings", "get_Instance", 0);
    g_graphicsInstance = FindMethod("", "GameGraphicsController", "get_Instance", 0);
    g_updateScreen = FindMethod("", "GameGraphicsController", "UpdateScreen", 0);
    g_storeSettings = FindMethod("", "SaveManager", "UpdateGameSettings", 1);
    g_save = FindMethod("", "SaveManager", "Save", 1);
    g_forceText = FindMethod("", "LocalizationObj", "ForceText", 1);
    g_resOffset = FieldOffset("BUP", "GameSettings", "<ResWindow>k__BackingField");
    g_windowOffset = FieldOffset("BUP", "GameSettings", "<WindowType>k__BackingField");
    g_tabResolutionOffset = FieldOffset("", "GraphicsTab", "resolution");
    g_valueTextOffset = FieldOffset("", "CustomBackNextButton", "m_valueTxt");

    const void* needed[] = { g_mainDisplay, g_systemWidth, g_systemHeight, g_listedSizes, g_setScreen, g_settingsInstance, g_graphicsInstance,
        g_updateScreen, g_storeSettings, g_save, g_forceText, il2cpp_string_new };
    bool found = g_resOffset >= 0 && g_windowOffset >= 0 && g_tabResolutionOffset >= 0 && g_valueTextOffset >= 0;
    for (const void* item : needed)
    {
        found = found && item != nullptr;
    }

    bool hooked = found && Hook(FindMethod("BUP", "GameSettings", "ChangeResolution", 1), &ChangeResolutionHook, &g_changeResolution)
        && Hook(g_updateScreen, &UpdateScreenHook, &g_updateScreenOriginal)
        && Hook(FindMethod("", "GraphicsTab", "UpdateResolutionTxt", 0), &UpdateResolutionTextHook, &g_updateResolutionText);
    g_firstLaunchDone = !hooked || GetPrivateProfileIntA("Internal", "MonitorResolutionSet", 0, g_iniPath) != 0;
    Log("Resolution option: %s", hooked ? "monitor's size added" : "code not as expected, left alone");
}

// ---- 3D view ----

// Each scene draws its 3D view into a picture the size of the screen, made when the scene starts
// and when the game's own resolution option changes. Any other change of size, such as a window
// being resized, left it at the old shape and stretched. It is made again whenever the size changes.
static const MethodInfo* g_recreate;
static Il2CppObject* g_pixelEffectType;
static int g_dynamicOffset;

static void RebuildViews()
{
    Il2CppObject* effects = FindAllOfType(g_pixelEffectType);
    int rebuilt = 0;
    for (int i = 0; i < ArrayLength(effects); i++)
    {
        char* effect = (char*)ArrayItem(effects, i);
        if (effect[g_dynamicOffset] == 0) continue;
        Call(g_recreate, effect);
        rebuilt++;
    }

    if (rebuilt > 0)
    {
        Log("3D view remade for %dx%d", CallValue<int>(g_width), CallValue<int>(g_height));
    }
}

static void CheckScreenSize()
{
    static int lastWidth;
    static int lastHeight;
    static int settle = -1;
    int width = CallValue<int>(g_width);
    int height = CallValue<int>(g_height);
    if (width != lastWidth || height != lastHeight)
    {
        lastWidth = width;
        lastHeight = height;
        settle = 2;
        return;
    }

    if (settle > 0 && --settle == 0)
    {
        RebuildViews();
    }
}

static bool InstallViews()
{
    g_recreate = FindMethod("", "PixelEffectOnImage", "Recreate", 0);
    g_pixelEffectType = TypeOf("", "PixelEffectOnImage");
    g_dynamicOffset = FieldOffset("", "PixelEffectOnImage", "dynamicRes");
    bool found = g_recreate != nullptr && g_pixelEffectType != nullptr && g_dynamicOffset >= 0 && g_findAllOfType != nullptr;
    Log("3D view follows the screen size: %s", found ? "on" : "code not as expected, left alone");
    return found;
}

// ---- Frame rate ----

static const MethodInfo* g_setFrameRate;

static void ApplyFrameRate()
{
    char text[32];
    GetPrivateProfileStringA("Display", "FrameRateLimit", "Unlimited", text, sizeof(text), g_iniPath);
    int limit = atoi(text);
    if (limit <= 0)
    {
        limit = -1;
    }

    void* args[1] = { &limit };
    Call(g_setFrameRate, nullptr, args);
    Log("Frame rate limit: %s", limit > 0 ? text : "Unlimited");
}

// ---- Intro ----

static const MethodInfo* g_loadNextScene;
static const MethodInfo* g_invokeAction;
static int g_autoOffset;
static int g_anyInputOffset;
static int g_waitingOffset;

static void (*g_splashStart)(void* self, const MethodInfo* method);

// Goes straight on to the next scene, as the logo screen does after its last logo.
static void SplashStartHook(void* self, const MethodInfo* method)
{
    if (((char*)self)[g_autoOffset] == 0)
    {
        g_splashStart(self, method);
        return;
    }

    Call(g_loadNextScene, self);
    Log("Intro skip: logos skipped");
}

static void (*g_setupPressAny)(void* self, const MethodInfo* method);

// Answers "Press any button" as soon as it is up, the way the game does when a button is pressed.
static void SetupPressAnyHook(void* self, const MethodInfo* method)
{
    g_setupPressAny(self, method);

    char* input = (char*)StaticField("", "GameInputController", "s_instance");
    if (input == nullptr) return;

    input[g_waitingOffset] = 0;
    void* handlers = *(void**)(input + g_anyInputOffset);
    if (handlers != nullptr)
    {
        Call(g_invokeAction, handlers);
        Log("Intro skip: \"Press any button\" answered");
    }
}

static void InstallIntroSkip()
{
    g_loadNextScene = FindMethod("QUByte.Utils", "SplashManager", "LoadNextScene", 0);
    g_invokeAction = FindMethod("System", "Action", "Invoke", 0);
    g_autoOffset = FieldOffset("QUByte.Utils", "SplashManager", "autoExecute");
    g_anyInputOffset = FieldOffset("", "GameInputController", "ANY_INPUT");
    g_waitingOffset = FieldOffset("", "GameInputController", "m_waitingAnyInput");
    if (g_loadNextScene == nullptr || g_invokeAction == nullptr || g_autoOffset < 0 || g_anyInputOffset < 0 || g_waitingOffset < 0)
    {
        Log("Intro skip: code not as expected, left alone");
        return;
    }

    bool logos = Hook(FindMethod("QUByte.Utils", "SplashManager", "Start", 0), &SplashStartHook, &g_splashStart);
    bool title = Hook(FindMethod("", "MainMenuController", "SetupPressAnyBtn", 0), &SetupPressAnyHook, &g_setupPressAny);
    Log("Intro skip: logos %s, \"Press any button\" %s", logos ? "on" : "failed", title ? "on" : "failed");
}

// ---- UI Aspect ----

static const MethodInfo* g_uiTransform;
static const MethodInfo* g_uiName;
static const MethodInfo* g_uiIsRoot;
static const MethodInfo* g_uiChildren;
static const MethodInfo* g_uiChild;
static const MethodInfo* g_uiGetMin;
static const MethodInfo* g_uiGetMax;
static const MethodInfo* g_uiSetMin;
static const MethodInfo* g_uiSetMax;
static const MethodInfo* g_uiGetOffsetMin;
static const MethodInfo* g_uiGetOffsetMax;
static const MethodInfo* g_uiSetOffsetMin;
static const MethodInfo* g_uiSetOffsetMax;
static const MethodInfo* g_uiGetComponent;
static const MethodInfo* g_uiGetMatch;
static const MethodInfo* g_uiSetMatch;
static Il2CppObject* g_uiCanvasType;
static Il2CppObject* g_uiScalerType;
static float g_uiAspect;
static float g_boxLeft;
static float g_boxRight = 1;
static bool g_uiOn;

struct Point
{
    float x;
    float y;
};

static void ReadUIAspect()
{
    char text[32];
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "Auto", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("UI aspect: %s", g_uiAspect > 0 ? text : "Auto");
}

static bool HasName(void* object, const char* name)
{
    char text[64];
    TextOf(Call(g_uiName, object), text, sizeof(text));
    return strcmp(text, name) == 0;
}

static void* ChildNamed(void* transform, const char* name)
{
    int count = transform != nullptr ? CallValue<int>(g_uiChildren, transform) : 0;
    for (int i = 0; i < count; i++)
    {
        void* indexArg[1] = { &i };
        void* child = Call(g_uiChild, transform, indexArg);
        if (child != nullptr && HasName(child, name)) return child;
    }

    return nullptr;
}

// Only touches the anchors when they differ, so nothing is laid out again for no reason.
static void SetAnchors(void* transform, float left, float right)
{
    if (transform == nullptr) return;
    Point min = CallValue<Point>(g_uiGetMin, transform);
    Point max = CallValue<Point>(g_uiGetMax, transform);
    if (fabsf(min.x - left) < 0.0001f && fabsf(max.x - right) < 0.0001f) return;

    min.x = left;
    max.x = right;
    void* minArg[1] = { &min };
    void* maxArg[1] = { &max };
    Call(g_uiSetMin, transform, minArg);
    Call(g_uiSetMax, transform, maxArg);
}

// Left and right edges, in pixels from the anchors.
static void SetEdges(void* transform, float left, float right)
{
    Point min = CallValue<Point>(g_uiGetOffsetMin, transform);
    Point max = CallValue<Point>(g_uiGetOffsetMax, transform);
    if (fabsf(min.x - left) < 0.01f && fabsf(max.x - right) < 0.01f) return;

    min.x = left;
    max.x = right;
    void* minArg[1] = { &min };
    void* maxArg[1] = { &max };
    Call(g_uiSetOffsetMin, transform, minArg);
    Call(g_uiSetOffsetMax, transform, maxArg);
}

// The red backdrop behind the main menu starts at the menu's left edge. With the menu in a narrower box
// it is run out to the screen's left edge, its right side staying where the game put it.
static void FitMenuBackdrop(void* menus)
{
    void* backdrop = ChildNamed(ChildNamed(menus, "LogoBG Anim"), "Bg");
    if (backdrop == nullptr) return;

    // The game's own edges, kept from the first time it is seen.
    static bool kept;
    static float gameLeft, gameRight;
    if (!kept)
    {
        Point min = CallValue<Point>(g_uiGetMin, backdrop);
        Point max = CallValue<Point>(g_uiGetMax, backdrop);
        if (min.x != 0 || max.x != 0) return;
        gameLeft = CallValue<Point>(g_uiGetOffsetMin, backdrop).x;
        gameRight = CallValue<Point>(g_uiGetOffsetMax, backdrop).x;
        kept = true;
    }

    float box = g_boxRight - g_boxLeft;
    bool boxed = box < 0.999f;
    SetAnchors(backdrop, boxed ? -g_boxLeft / box : 0, 0);
    SetEdges(backdrop, boxed ? 0 : gameLeft, gameRight);
}

// The black bars above and below the screen when a stage starts are 16:9 wide. They are stretched to the
// screen's width, keeping the little extra the game gives them past each side.
static void FitStageBars(void* hud)
{
    void* cutscene = ChildNamed(hud, "Cutscene");
    const char* const names[] = { "Top", "Down" };
    for (const char* name : names)
    {
        void* bar = ChildNamed(cutscene, name);
        if (bar == nullptr) continue;
        SetAnchors(bar, 0, 1);
        SetEdges(bar, -10, 10);
    }
}

// The main menu and the in-game HUD are laid out across the whole screen, so on a wide screen the menu
// and the player bars end up at the far edges. They are moved into a box of the chosen shape in the
// middle. The 3D view and the screen fades stay full width.
static void FitCanvas(void* canvas, bool wide)
{
    void* box = Call(g_uiTransform, canvas);
    if (box == nullptr) return;

    if (HasName(canvas, "Canvas") || HasName(canvas, "GameplayCanvas"))
    {
        void* menus = ChildNamed(box, "Menus");
        SetAnchors(menus, g_boxLeft, g_boxRight);
        if (menus != nullptr)
        {
            FitMenuBackdrop(menus);
        }

        void* hud = ChildNamed(box, "GameHud");
        if (hud != nullptr)
        {
            SetAnchors(ChildNamed(hud, "P1_Side"), g_boxLeft, g_boxLeft);
            SetAnchors(ChildNamed(hud, "P2_Side"), g_boxRight, g_boxRight);
            FitStageBars(hud);
        }
        return;
    }

    // These two scale by the screen's width, which on a wide screen leaves them too short for their
    // pop-ups. By height they match a 16:9 screen.
    if (HasName(canvas, "Canvas-AchievementsNotification") || HasName(canvas, "Canvas - DC Controller"))
    {
        void* typeArg[1] = { g_uiScalerType };
        void* scaler = Call(g_uiGetComponent, canvas, typeArg);
        float match = wide ? 1.0f : 0.0f;
        if (scaler != nullptr && CallValue<float>(g_uiGetMatch, scaler) != match)
        {
            void* matchArg[1] = { &match };
            Call(g_uiSetMatch, scaler, matchArg);
        }
    }
}

static void ApplyUIAspect()
{
    int width = CallValue<int>(g_width);
    int height = CallValue<int>(g_height);
    if (height <= 0) return;

    // Auto, or a shape wider than the screen, leaves everything across the whole screen as the game has it.
    float screen = (float)width / height;
    float half = g_uiAspect > 0 && g_uiAspect < screen ? g_uiAspect / screen / 2 : 0.5f;
    g_boxLeft = 0.5f - half;
    g_boxRight = 0.5f + half;

    Il2CppObject* canvases = FindAllOfType(g_uiCanvasType);
    for (int i = 0; i < ArrayLength(canvases); i++)
    {
        void* canvas = ArrayItem(canvases, i);
        if (CallValue<bool>(g_uiIsRoot, canvas))
        {
            FitCanvas(canvas, screen > 16.0f / 9 + 0.01f);
        }
    }
}

// Ctrl+U steps to the next shape the screen can show, back round to Auto, and saves it.
static void CheckAspectKey()
{
    static bool wasDown;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 && (GetAsyncKeyState('U') & 0x8000) != 0;
    bool pressed = down && !wasDown;
    wasDown = down;
    int height = CallValue<int>(g_height);
    if (!pressed || height <= 0) return;

    const char* const names[] = { "16:9", "21:9", "32:9" };
    const float shapes[] = { 16.0f / 9, 21.0f / 9, 32.0f / 9 };
    float screen = (float)CallValue<int>(g_width) / height;
    const char* next = "Auto";
    for (int i = 0; i < 3; i++)
    {
        if (shapes[i] > g_uiAspect + 0.01f && shapes[i] < screen - 0.01f)
        {
            next = names[i];
            break;
        }
    }

    WritePrivateProfileStringA("Display", "UIAspect", next, g_iniPath);
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info))
    {
        g_iniTime = info.ftLastWriteTime;
    }
    ReadUIAspect();
    ApplyUIAspect();
}

static bool InstallUIAspect()
{
    g_uiTransform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_uiName = FindMethod("UnityEngine", "Object", "get_name", 0);
    g_uiIsRoot = FindMethod("UnityEngine", "Canvas", "get_isRootCanvas", 0);
    g_uiChildren = FindMethod("UnityEngine", "Transform", "get_childCount", 0);
    g_uiChild = FindMethod("UnityEngine", "Transform", "GetChild", 1);
    g_uiGetMin = FindMethod("UnityEngine", "RectTransform", "get_anchorMin", 0);
    g_uiGetMax = FindMethod("UnityEngine", "RectTransform", "get_anchorMax", 0);
    g_uiSetMin = FindMethod("UnityEngine", "RectTransform", "set_anchorMin", 1);
    g_uiSetMax = FindMethod("UnityEngine", "RectTransform", "set_anchorMax", 1);
    g_uiGetOffsetMin = FindMethod("UnityEngine", "RectTransform", "get_offsetMin", 0);
    g_uiGetOffsetMax = FindMethod("UnityEngine", "RectTransform", "get_offsetMax", 0);
    g_uiSetOffsetMin = FindMethod("UnityEngine", "RectTransform", "set_offsetMin", 1);
    g_uiSetOffsetMax = FindMethod("UnityEngine", "RectTransform", "set_offsetMax", 1);
    g_uiGetComponent = FindMethodTaking("UnityEngine", "Component", "GetComponent", 1, "System.Type");
    g_uiGetMatch = FindMethod("UnityEngine.UI", "CanvasScaler", "get_matchWidthOrHeight", 0);
    g_uiSetMatch = FindMethod("UnityEngine.UI", "CanvasScaler", "set_matchWidthOrHeight", 1);
    g_uiCanvasType = TypeOf("UnityEngine", "Canvas");
    g_uiScalerType = TypeOf("UnityEngine.UI", "CanvasScaler");

    const void* needed[] = { g_uiTransform, g_uiName, g_uiIsRoot, g_uiChildren, g_uiChild, g_uiGetMin, g_uiGetMax, g_uiSetMin, g_uiSetMax,
        g_uiGetOffsetMin, g_uiGetOffsetMax, g_uiSetOffsetMin, g_uiSetOffsetMax,
        g_uiGetComponent, g_uiGetMatch, g_uiSetMatch, g_uiCanvasType, g_uiScalerType, g_findAllOfType };
    bool found = true;
    for (const void* item : needed)
    {
        found = found && item != nullptr;
    }

    Log("UI Aspect: %s", found ? "on" : "code not as expected, left alone");
    if (found)
    {
        ReadUIAspect();
    }
    return found;
}

// ---- Every frame ----

static bool g_viewsOn;
static bool g_resolutionOn;

static void (*g_frame)(const MethodInfo* method);

// Runs every frame. Picks up a saved ini, so settings apply while playing.
static void FrameHook(const MethodInfo* method)
{
    static int frames;
    if (frames++ == 0)
    {
        ApplyFrameRate();
    }

    if (frames % 30 == 0)
    {
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) && CompareFileTime(&info.ftLastWriteTime, &g_iniTime) != 0)
        {
            g_iniTime = info.ftLastWriteTime;
            ApplyFrameRate();
            if (g_uiOn)
            {
                ReadUIAspect();
            }
        }

        // Menus and HUDs come and go with each scene, so they are checked twice a second.
        if (g_uiOn)
        {
            ApplyUIAspect();
        }

        if (g_resolutionOn)
        {
            FirstLaunch();
        }
    }

    if (g_viewsOn)
    {
        CheckScreenSize();
    }

    if (g_uiOn)
    {
        CheckAspectKey();
    }

#ifdef PROBE
    ProbeFrame();
#endif
    g_frame(method);
}

static bool LoadApi()
{
    struct Import
    {
        void* target;
        const char* name;
    };
    const Import imports[] = {
        { &il2cpp_domain_get, "il2cpp_domain_get" },
        { &il2cpp_domain_get_assemblies, "il2cpp_domain_get_assemblies" },
        { &il2cpp_assembly_get_image, "il2cpp_assembly_get_image" },
        { &il2cpp_class_from_name, "il2cpp_class_from_name" },
        { &il2cpp_class_get_method_from_name, "il2cpp_class_get_method_from_name" },
        { &il2cpp_class_get_field_from_name, "il2cpp_class_get_field_from_name" },
        { &il2cpp_field_get_offset, "il2cpp_field_get_offset" },
        { &il2cpp_runtime_invoke, "il2cpp_runtime_invoke" },
        { &il2cpp_class_get_type, "il2cpp_class_get_type" },
        { &il2cpp_type_get_object, "il2cpp_type_get_object" },
        { &il2cpp_class_get_methods, "il2cpp_class_get_methods" },
        { &il2cpp_method_get_name, "il2cpp_method_get_name" },
        { &il2cpp_method_get_param_count, "il2cpp_method_get_param_count" },
        { &il2cpp_method_get_param, "il2cpp_method_get_param" },
        { &il2cpp_type_get_name, "il2cpp_type_get_name" },
    };

    for (const Import& import : imports)
    {
        FARPROC address = GetProcAddress(g_gameAssembly, import.name);
        if (address == nullptr)
        {
            Log("%s is missing from GameAssembly.dll, nothing changed", import.name);
            return false;
        }

        *(FARPROC*)import.target = address;
    }

    return true;
}

// Runs once the game's code is loaded and before any of it has run.
static int InitHook(const char* domainName)
{
    int result = g_il2cppInit(domainName);
    if (!LoadApi()) return result;

    Log("Game code loaded");
    il2cpp_string_new = (Il2CppObject* (*)(const char*))GetProcAddress(g_gameAssembly, "il2cpp_string_new");
    il2cpp_field_static_get_value = (void (*)(FieldInfo*, void*))GetProcAddress(g_gameAssembly, "il2cpp_field_static_get_value");
    g_width = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_height = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_findAllOfType = FindMethod("UnityEngine", "Object", "FindObjectsByType", 3);
    g_setFrameRate = FindMethod("UnityEngine", "Application", "set_targetFrameRate", 1);
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info))
    {
        g_iniTime = info.ftLastWriteTime;
    }

    bool frame = Hook(FindMethod("UnityEngine", "Canvas", "SendWillRenderCanvases", 0), &FrameHook, &g_frame);
    if (!frame || g_width == nullptr || g_height == nullptr || il2cpp_field_static_get_value == nullptr)
    {
        Log("Frame hook: code not as expected, nothing changed");
        return result;
    }

    if (GetPrivateProfileIntA("Display", "NativeResolution", 1, g_iniPath) != 0)
    {
        InstallResolution();
        g_resolutionOn = true;
    }

    g_uiOn = InstallUIAspect();

    if (GetPrivateProfileIntA("Display", "FollowScreenSize", 1, g_iniPath) != 0)
    {
        g_viewsOn = InstallViews();
    }

    if (GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0)
    {
        InstallIntroSkip();
    }

#ifdef PROBE
    InstallProbe();
#endif
    return result;
}

static void HookInit(HMODULE gameAssembly)
{
    g_gameAssembly = gameAssembly;
    void* init = (void*)GetProcAddress(gameAssembly, "il2cpp_init");
    if (init == nullptr || MH_CreateHook(init, (void*)&InitHook, (void**)&g_il2cppInit) != MH_OK || MH_EnableHook(init) != MH_OK)
    {
        Log("Could not get in before the game starts, nothing changed");
    }
}

struct DllLoaded
{
    ULONG flags;
    const UNICODE_STRING* fullName;
    const UNICODE_STRING* baseName;
    void* base;
    ULONG size;
};

static void CALLBACK OnDllLoaded(ULONG reason, const DllLoaded* data, void*)
{
    if (reason == 1 && g_gameAssembly == nullptr && _wcsnicmp(data->baseName->Buffer, L"GameAssembly.dll", data->baseName->Length / sizeof(wchar_t)) == 0)
    {
        HookInit((HMODULE)data->base);
    }
}

static void Install(HMODULE self)
{
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\BladesAndBattles.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\BladesAndBattles.Ultrawide.log", folder);
    DeleteFileA(g_logPath);

    if (MH_Initialize() != MH_OK)
    {
        Log("Could not start, nothing changed");
        return;
    }

    HMODULE gameAssembly = GetModuleHandleA("GameAssembly.dll");
    if (gameAssembly != nullptr)
    {
        HookInit(gameAssembly);
        return;
    }

    // The game's code is not loaded yet, so ask Windows to say when it is.
    typedef NTSTATUS(NTAPI* RegisterFn)(ULONG flags, void* callback, void* context, void** cookie);
    RegisterFn registerNotification = (RegisterFn)GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification");
    void* cookie = nullptr;
    if (registerNotification == nullptr || registerNotification(0, (void*)&OnDllLoaded, nullptr, &cookie) != 0)
    {
        Log("Could not wait for the game's code, nothing changed");
        return;
    }

    Log("Waiting for the game's code");
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        // Unity's crash handler sits in the same folder and loads this too. Refusing to load
        // there also stops it holding the file open after the game has closed.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "Blades_and_Battles.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
