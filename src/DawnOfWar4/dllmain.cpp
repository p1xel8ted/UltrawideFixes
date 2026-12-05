#include <windows.h>
#include <winternl.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"

// Warhammer 40,000: Dawn of War IV ultrawide fix.
// The game's code is found by class and method name when it starts, so a game update that only
// moves code around does not break this.

struct Il2CppClass;
struct Il2CppImage;
struct Il2CppAssembly;
struct Il2CppDomain;
struct Il2CppObject;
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

static const MethodInfo* g_completedTask;

// The game signs in to its online service here and carries on offline when that fails.
// Finishing straight away without signing in leaves no session, so lobbies, matchmaking,
// parties and leaderboards have nothing to connect with.
static Il2CppObject* TryAuthenticateHook(void*, const MethodInfo*)
{
    Log("Online sign-in skipped");
    return il2cpp_runtime_invoke(g_completedTask, nullptr, nullptr, nullptr);
}

static bool InstallOffline()
{
    static Il2CppObject* (*original)(void*, const MethodInfo*);
    g_completedTask = FindMethod("System.Threading.Tasks", "Task", "get_CompletedTask", 0);
    bool hooked = g_completedTask != nullptr && Hook(FindMethod("KingArt.KaosClient.Public", "KaosManager", "TryAuthenticate", 0), &TryAuthenticateHook, &original);
    Log("Offline: %s", hooked ? "on" : "code not as expected");
    return hooked;
}

static const MethodInfo* g_getName;
static const MethodInfo* g_getTransform;
static const MethodInfo* g_getParent;
static const MethodInfo* g_getWidth;
static const MethodInfo* g_getHeight;
static int g_modeOffset;
static int g_ratioOffset;
static void (*g_updateRect)(void* self, const MethodInfo* method);

static Il2CppObject* Call(const MethodInfo* method, void* self, void** args = nullptr)
{
    Il2CppObject* exception = nullptr;
    Il2CppObject* result = il2cpp_runtime_invoke(method, self, args, &exception);
    return exception == nullptr ? result : nullptr;
}

static int CallInt(const MethodInfo* method, void* self = nullptr)
{
    Il2CppObject* boxed = Call(method, self);
    return boxed != nullptr ? *(int*)((char*)boxed + 0x10) : 0;
}

static void ObjectName(void* object, char* name, int size)
{
    name[0] = '\0';
    Il2CppObject* text = object != nullptr ? Call(g_getName, object) : nullptr;
    if (text != nullptr)
    {
        int written = WideCharToMultiByte(CP_UTF8, 0, (wchar_t*)((char*)text + 0x14), *(int*)((char*)text + 0x10), name, size - 1, nullptr, nullptr);
        name[written] = '\0';
    }
}

// The artwork behind the "press any key" screen and behind the loading screen.
static bool IsBackgroundPicture(void* fitter)
{
    char name[64];
    char parent[64];
    void* transform = Call(g_getTransform, fitter);
    ObjectName(transform, name, 64);
    ObjectName(transform != nullptr ? Call(g_getParent, transform) : nullptr, parent, 64);
    return (strcmp(name, "OverlayBackgroundImage") == 0 && strncmp(parent, "IIS", 3) == 0)
        || (strcmp(name, "BackgroundImage") == 0 && strncmp(parent, "LoadingMenu", 11) == 0);
}

struct Il2CppType;
static const Il2CppType* (*il2cpp_class_get_type)(Il2CppClass* klass);
static Il2CppObject* (*il2cpp_type_get_object)(const Il2CppType* type);

static Il2CppObject* TypeOf(const char* nameSpace, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, name);
    return klass != nullptr ? il2cpp_type_get_object(il2cpp_class_get_type(klass)) : nullptr;
}

static const MethodInfo* g_getGameObject;

#ifdef PROBE
#include "probe.inl"
#endif

// The game sizes its 16:10 background artwork from the screen width, which cuts a third off the
// top and bottom at 21:9. Fitting it inside the screen shows the whole picture.
static void UpdateRectHook(void* self, const MethodInfo* method)
{
    int* mode = (int*)((char*)self + g_modeOffset);
    float ratio = *(float*)((char*)self + g_ratioOffset);
    if (*mode == 1 && ratio > 1.5f && ratio < 1.8f && CallInt(g_getWidth) * 9 > CallInt(g_getHeight) * 16 && IsBackgroundPicture(self))
    {
        *mode = 3;
        static bool logged;
        if (!logged)
        {
            logged = true;
            Log("Background artwork: showing the whole picture");
        }
    }

    g_updateRect(self, method);
#ifdef PROBE
    ProbeFitter(self);
#endif
}

static const char* const ViewModels = "Assets.Code.UI.com.kingart.dow.ui.ViewModels";
static const MethodInfo* g_goToTitle;
static const MethodInfo* g_interact;
static int g_warningActiveOffset;
static int g_warningTimerOffset;
static int g_startedOffset;
static int g_loadingOffset;
static const MethodInfo* g_findAll;
static const MethodInfo* g_setActive;
static Il2CppObject* g_splashViewType;
static Il2CppObject* g_titleViewType;
static const MethodInfo* g_findChild;
static Il2CppObject* (*il2cpp_string_new)(const char* text);
static const MethodInfo* g_hideWarning;
static void (*g_splashPrepare)(void* self, const MethodInfo* method);
static void (*g_titlePrepare)(void* self, const MethodInfo* method);
static void (*g_titleUpdate)(void* self, void* updateInfo, const MethodInfo* method);

// Switches the logo screen off as it opens and moves on the way the game does when the last logo has played.
static void SplashPrepareHook(void* self, const MethodInfo* method)
{
    g_splashPrepare(self, method);

    void* typeArg[1] = { g_splashViewType };
    Il2CppObject* views = Call(g_findAll, nullptr, typeArg);
    int count = views != nullptr ? (int)*(size_t*)((char*)views + 0x18) : 0;
    for (int i = 0; i < count; i++)
    {
        bool active = false;
        void* activeArg[1] = { &active };
        Call(g_setActive, Call(g_getGameObject, ((void**)((char*)views + 0x20))[i]), activeArg);
    }

    Call(g_goToTitle, self);
    Log("Intro skip: logos skipped (%d logo screen switched off)", count);
}

// Turns the health warning off before the title screen has drawn it.
static void TitlePrepareHook(void* self, const MethodInfo* method)
{
    g_titlePrepare(self, method);
    Call(g_hideWarning, self);

    // The warning fades out over a few frames, so its panel is switched off as well.
    void* typeArg[1] = { g_titleViewType };
    Il2CppObject* views = Call(g_findAll, nullptr, typeArg);
    int count = views != nullptr ? (int)*(size_t*)((char*)views + 0x18) : 0;
    for (int i = 0; i < count; i++)
    {
        void* nameArg[1] = { il2cpp_string_new("PhotosensitivityDisclaimer") };
        void* panel = Call(g_findChild, Call(g_getTransform, ((void**)((char*)views + 0x20))[i]), nameArg);
        if (panel == nullptr) continue;

        bool active = false;
        void* activeArg[1] = { &active };
        Call(g_setActive, Call(g_getGameObject, panel), activeArg);
        Log("Intro skip: health warning switched off");
    }
}

// If the health warning is up anyway, its ten second timer is run out for it.
// Then "press any key" is answered as soon as the game is ready to take it.
static void TitleUpdateHook(void* self, void* updateInfo, const MethodInfo* method)
{
    char* fields = (char*)self;
    if (fields[g_warningActiveOffset] != 0)
    {
        *(float*)(fields + g_warningTimerOffset) = 100.0f;
    }

    g_titleUpdate(self, updateInfo, method);

    if (fields[g_startedOffset] == 0 && fields[g_loadingOffset] == 0 && fields[g_warningActiveOffset] == 0)
    {
        Call(g_interact, self);
        if (fields[g_startedOffset] != 0)
        {
            Log("Intro skip: title screen skipped");
        }
    }
}

static void InstallIntroSkip()
{
    g_goToTitle = FindMethod(ViewModels, "SplashScreenViewModel", "GoTOIISScreen", 0);
    g_interact = FindMethod(ViewModels, "IISViewModel", "Interact", 0);
    g_warningActiveOffset = FieldOffset(ViewModels, "IISViewModel", "_photosensitivityWarningActive");
    g_warningTimerOffset = FieldOffset(ViewModels, "IISViewModel", "_currentTimer");
    g_startedOffset = FieldOffset(ViewModels, "IISViewModel", "_started");
    g_loadingOffset = FieldOffset(ViewModels, "IISViewModel", "_isLoading");
    g_findAll = FindMethod("UnityEngine", "Resources", "FindObjectsOfTypeAll", 1);
    g_getGameObject = FindMethod("UnityEngine", "Component", "get_gameObject", 0);
    g_setActive = FindMethod("UnityEngine", "GameObject", "SetActive", 1);
    g_titleViewType = TypeOf("Assets.Code.UI.com.kingart.dow.ui.Views", "IISView");
    g_findChild = FindMethod("UnityEngine", "Transform", "Find", 1);
    il2cpp_string_new = (Il2CppObject* (*)(const char*))GetProcAddress(g_gameAssembly, "il2cpp_string_new");
    g_getTransform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_splashViewType = TypeOf("Assets.Code.UI.com.kingart.dow.ui.Views", "SplashScreenView");
    g_hideWarning = FindMethod(ViewModels, "IISViewModel", "HidePhotosensitivityWarning", 0);
    if (g_goToTitle == nullptr || g_findAll == nullptr || g_getGameObject == nullptr || g_setActive == nullptr || g_splashViewType == nullptr || g_titleViewType == nullptr || g_findChild == nullptr || il2cpp_string_new == nullptr || g_getTransform == nullptr || g_hideWarning == nullptr || g_interact == nullptr || g_warningActiveOffset < 0 || g_warningTimerOffset < 0 || g_startedOffset < 0 || g_loadingOffset < 0)
    {
        Log("Intro skip: code not as expected, left alone");
        return;
    }

    bool logos = Hook(FindMethod(ViewModels, "SplashScreenViewModel", "Prepare", 0), &SplashPrepareHook, &g_splashPrepare);
    bool title = Hook(FindMethod(ViewModels, "IISViewModel", "OnUpdate", 1), &TitleUpdateHook, &g_titleUpdate)
        && Hook(FindMethod(ViewModels, "IISViewModel", "Prepare", 0), &TitlePrepareHook, &g_titlePrepare);
    Log("Intro skip: logos %s, title screen %s", logos ? "on" : "failed", title ? "on" : "failed");
}

struct Resolution
{
    int width;
    int height;
    unsigned int refreshNumerator;
    unsigned int refreshDenominator;
};

static Il2CppObject* (*il2cpp_array_new)(Il2CppClass* elementClass, size_t length);
static Il2CppClass* g_resolutionClass;
static const MethodInfo* g_getMainDisplay;
static const MethodInfo* g_getSystemWidth;
static const MethodInfo* g_getSystemHeight;
static const MethodInfo* g_nativeOrHighest;
static Il2CppObject* (*g_getResolutions)(const MethodInfo* method);
static Il2CppObject* (*g_defaultResolution)(void* self, int displayIndex, void* available, const MethodInfo* method);
static int g_extraWidth;
static int g_extraHeight;

static Il2CppObject* WithResolution(Il2CppObject* list, int width, int height)
{
    size_t count = *(size_t*)((char*)list + 0x18);
    Resolution* items = (Resolution*)((char*)list + 0x20);
    if (width <= 0 || height <= 0 || count == 0) return list;

    for (size_t i = 0; i < count; i++)
    {
        if (items[i].width == width && items[i].height == height) return list;
    }

    Il2CppObject* longer = il2cpp_array_new(g_resolutionClass, count + 1);
    Resolution* copied = (Resolution*)((char*)longer + 0x20);
    memcpy(copied, items, count * sizeof(Resolution));
    copied[count] = items[count - 1];
    copied[count].width = width;
    copied[count].height = height;

    static bool logged;
    if (!logged)
    {
        logged = true;
        Log("Resolution list: added %dx%d", width, height);
    }

    return longer;
}

// The game builds its resolution list from this and also checks a chosen resolution against it,
// so the monitor's own size is added here when Windows has left it out.
static Il2CppObject* GetResolutionsHook(const MethodInfo* method)
{
    Il2CppObject* list = g_getResolutions(method);
    Il2CppObject* display = list != nullptr ? Call(g_getMainDisplay, nullptr) : nullptr;
    if (display == nullptr) return list;

    list = WithResolution(list, CallInt(g_getSystemWidth, display), CallInt(g_getSystemHeight, display));
    return WithResolution(list, g_extraWidth, g_extraHeight);
}

// Until a resolution has been picked in the options, the game starts at no more than 2560x1440.
// This gives the monitor's own resolution, which is what the game falls back to elsewhere.
static Il2CppObject* DefaultResolutionHook(void* self, int displayIndex, void* available, const MethodInfo*)
{
    typedef Il2CppObject* (*NativeOrHighestFn)(void*, int, void*, const MethodInfo*);
    return ((NativeOrHighestFn)g_nativeOrHighest->code)(self, displayIndex, available, g_nativeOrHighest);
}

// The game only lists 16:9, 16:10 and ultrawide resolutions. These two let every shape through.
static bool (*g_isAllowed)(void* self, int width, int height, const MethodInfo* method);
static bool (*g_listFilter)(void* self, Resolution* resolution, const MethodInfo* method);

static bool IsAllowedHook(void*, int width, int height, const MethodInfo*)
{
    return width > 0 && height > 0;
}

static bool ListFilterHook(void*, Resolution* resolution, const MethodInfo*)
{
    return resolution->width > 0 && resolution->height > 0;
}

#ifdef PROBE
static bool g_keepShapeFilter;
static Il2CppObject* (*g_availableResolutions)(void* self, int displayIndex, const MethodInfo* method);

// Writes the list the options menu is filled from, once.
static Il2CppObject* AvailableResolutionsHook(void* self, int displayIndex, const MethodInfo* method)
{
    Il2CppObject* list = g_availableResolutions(self, displayIndex, method);
    static bool logged;
    if (list != nullptr && !logged)
    {
        logged = true;
        char* items = *(char**)((char*)list + 0x10);
        int count = *(int*)((char*)list + 0x18);
        Log("Resolution dropdown, display %d: %d entries", displayIndex, count);
        for (int i = 0; items != nullptr && i < count && i < 200; i++)
        {
            char* entry = *(char**)(items + 0x20 + i * sizeof(void*));
            char name[64] = "";
            if (entry != nullptr)
            {
                WideCharToMultiByte(CP_UTF8, 0, (wchar_t*)(entry + 0x14), *(int*)(entry + 0x10), name, sizeof(name) - 1, nullptr, nullptr);
            }
            Log("  %s", name);
        }
    }
    return list;
}
#endif

static void InstallResolutions()
{
    il2cpp_array_new = (Il2CppObject* (*)(Il2CppClass*, size_t))GetProcAddress(g_gameAssembly, "il2cpp_array_new");
    g_resolutionClass = FindClass("UnityEngine", "Resolution");
    g_getMainDisplay = FindMethod("UnityEngine", "Display", "get_main", 0);
    g_getSystemWidth = FindMethod("UnityEngine", "Display", "get_systemWidth", 0);
    g_getSystemHeight = FindMethod("UnityEngine", "Display", "get_systemHeight", 0);
    g_nativeOrHighest = FindMethod("KingArt.Settings", "GraphicSettingsManager", "GetNativeOrHighestResolution", 2);

    bool list = il2cpp_array_new != nullptr && g_resolutionClass != nullptr && g_getMainDisplay != nullptr && g_getSystemWidth != nullptr && g_getSystemHeight != nullptr
        && Hook(FindMethod("UnityEngine", "Screen", "get_resolutions", 0), &GetResolutionsHook, &g_getResolutions);
    bool first = g_nativeOrHighest != nullptr && Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "GetDefaultCappedResolution", 2), &DefaultResolutionHook, &g_defaultResolution);
#ifdef PROBE
    // Test only: leave the game's own shape filter in, to compare the two lists.
    g_keepShapeFilter = GetPrivateProfileIntA("Probe", "KeepShapeFilter", 0, g_iniPath) != 0;
    Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "GetAvailableResolutionsForDisplay", 1), &AvailableResolutionsHook, &g_availableResolutions);
    bool allowed = !g_keepShapeFilter && Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "IsAllowedResolution", 2), &IsAllowedHook, &g_isAllowed);
    bool filter = !g_keepShapeFilter && Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "<GetAvailableResolutionsForDisplay>b__115_0", 1), &ListFilterHook, &g_listFilter);
#else
    bool allowed = Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "IsAllowedResolution", 2), &IsAllowedHook, &g_isAllowed);
    bool filter = Hook(FindMethod("KingArt.Settings", "GraphicSettingsManager", "<GetAvailableResolutionsForDisplay>b__115_0", 1), &ListFilterHook, &g_listFilter);
#endif
    Log("Resolution shapes: %s", allowed && filter ? "all allowed" : "code not as expected, the game's own filter is still in place");
    Log("Resolution list: %s. Native resolution to start with: %s", list ? "on" : "code not as expected, left alone", first ? "on" : "code not as expected, left alone");
}

static const MethodInfo* g_getVideoAspect;
static const MethodInfo* g_setVideoAspect;

// Videos are set to fill the screen's width, which cuts the top and bottom off on a wide
// screen. Fitting them inside the screen shows the whole frame.
static void* (*g_bindingPlayer)(void* self, const MethodInfo* method);

static void FitVideo(void* player)
{
    const int FitHorizontally = 2;
    const int FitInside = 3;
    if (CallInt(g_getVideoAspect, player) == FitHorizontally && CallInt(g_getWidth) * 9 > CallInt(g_getHeight) * 16)
    {
        int mode = FitInside;
        void* args[1] = { &mode };
        Call(g_setVideoAspect, player, args);
        Log("Video: showing the whole frame");
    }
}

// The game's video window fetches its player through this each time it plays something.
static void* BindingPlayerHook(void* self, const MethodInfo* method)
{
    void* player = g_bindingPlayer(self, method);
    if (player != nullptr)
    {
        FitVideo(player);
    }

    return player;
}

static void InstallVideos()
{
    g_getWidth = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_getHeight = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_getVideoAspect = FindMethod("UnityEngine.Video", "VideoPlayer", "get_aspectRatio", 0);
    g_setVideoAspect = FindMethod("UnityEngine.Video", "VideoPlayer", "set_aspectRatio", 1);
    if (g_getWidth == nullptr || g_getHeight == nullptr || g_getVideoAspect == nullptr || g_setVideoAspect == nullptr)
    {
        Log("Video: code not as expected, left alone");
        return;
    }

    bool hooked = Hook(FindMethod("KingArt.UI.DataBindingItems.InGameHud.MVVM", "VideoPlayerBinding", "get_VideoPlayer", 0), &BindingPlayerHook, &g_bindingPlayer);
    Log("Video: %s", hooked ? "on" : "code not as expected, left alone");
}

static void InstallBackgrounds()
{
    g_getName = FindMethod("UnityEngine", "Object", "get_name", 0);
    g_getTransform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_getParent = FindMethod("UnityEngine", "Transform", "get_parent", 0);
    g_getWidth = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_getHeight = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_modeOffset = FieldOffset("UnityEngine.UI", "AspectRatioFitter", "m_AspectMode");
    g_ratioOffset = FieldOffset("UnityEngine.UI", "AspectRatioFitter", "m_AspectRatio");
    bool found = g_getName != nullptr && g_getTransform != nullptr && g_getParent != nullptr && g_getWidth != nullptr && g_getHeight != nullptr && g_modeOffset >= 0 && g_ratioOffset >= 0;
    bool hooked = found && Hook(FindMethod("UnityEngine.UI", "AspectRatioFitter", "UpdateRect", 0), &UpdateRectHook, &g_updateRect);
    Log("Background artwork: %s", hooked ? "on" : "code not as expected, left alone");
}

static Il2CppClass* (*il2cpp_class_get_nested_types)(Il2CppClass* klass, void** iter);
static const char* (*il2cpp_class_get_name)(Il2CppClass* klass);
static void (*il2cpp_runtime_class_init)(Il2CppClass* klass);
static void (*il2cpp_field_static_get_value)(FieldInfo* field, void* value);

// The game's numbers for a versus lobby, a matchmaking lobby and the Multiplayer tab.
static const int SetupMultiplayer = 1;
static const int SetupMatchmaking = 5;
static const int MultiplayerTab = 5;

static Il2CppObject* g_falseTask;
static int g_setupTypeOffset;
static int g_tabStateOffset;

static bool IsVersus(int setupType)
{
    return setupType == SetupMultiplayer || setupType == SetupMatchmaking;
}

static Il2CppObject* (*g_setupGame)(void* self, int setupType, void* scenario, void* lobbyId, bool autoStart, void* expectedUsers, int relatedRegionId, void* savegame, int difficulty, const MethodInfo* method);

// Every lobby the player hosts, joins or is invited to is set up here. Answering "it failed"
// for a versus lobby sends the game down its own could-not-connect path.
static Il2CppObject* SetupGameHook(void* self, int setupType, void* scenario, void* lobbyId, bool autoStart, void* expectedUsers, int relatedRegionId, void* savegame, int difficulty, const MethodInfo* method)
{
    if (IsVersus(setupType))
    {
        Log("Versus lobby blocked");
        return g_falseTask;
    }

    return g_setupGame(self, setupType, scenario, lobbyId, autoStart, expectedUsers, relatedRegionId, savegame, difficulty, method);
}

static Il2CppObject* (*g_restoreLobby)(void* self, void* setup, void* parameters, const MethodInfo* method);

// Matches found by matchmaking, and lobbies the game goes back to, come through here instead.
static Il2CppObject* RestoreLobbyHook(void* self, void* setup, void* parameters, const MethodInfo* method)
{
    if (setup != nullptr && IsVersus(*(int*)((char*)setup + g_setupTypeOffset)))
    {
        Log("Versus match blocked");
        return g_falseTask;
    }

    return g_restoreLobby(self, setup, parameters, method);
}

static void (*g_findQuickMatch)(void* self, void* matchTypes, void* rankName, const MethodInfo* method);

// Quick match is shared with Last Stand, which searches under the name "tls".
static void FindQuickMatchHook(void* self, void* matchTypes, void* rankName, const MethodInfo* method)
{
    bool lastStand = rankName != nullptr && *(int*)((char*)rankName + 0x10) == 3 && memcmp((char*)rankName + 0x14, L"tls", 3 * sizeof(wchar_t)) == 0;
    if (!lastStand)
    {
        Log("Versus quick match blocked");
        return;
    }

    g_findQuickMatch(self, matchTypes, rankName, method);
}

// The leaderboard screen's own ranked search.
static void RankedSearchHook(void*, const MethodInfo*)
{
    Log("Ranked search blocked");
}

static unsigned long long (*g_tabUsable)(void* self, const MethodInfo* method);

// Greys out the Multiplayer tab. The answer is "usable" in the low byte and the reason above it.
// Reason 6 is the game's "not supported in this version"; 1 would say the player is in a lobby.
static unsigned long long TabUsableHook(void* self, const MethodInfo* method)
{
    if (*(int*)((char*)self + g_tabStateOffset) == MultiplayerTab)
    {
        return 6ull << 32;
    }

    return g_tabUsable(self, method);
}

// Lets the game sign in but keeps the player out of games against other people.
static bool InstallNoVersus()
{
    Il2CppClass* cache = FindClass("System.Runtime.CompilerServices", "AsyncTaskCache");
    FieldInfo* falseTask = cache != nullptr ? il2cpp_class_get_field_from_name(cache, "FalseTask") : nullptr;
    if (falseTask != nullptr)
    {
        il2cpp_runtime_class_init(cache);
        il2cpp_field_static_get_value(falseTask, &g_falseTask);
    }

    Il2CppClass* tab = nullptr;
    Il2CppClass* menu = FindClass(ViewModels, "MainMenuNavigationViewModel");
    void* iter = nullptr;
    while (menu != nullptr && tab == nullptr)
    {
        Il2CppClass* nested = il2cpp_class_get_nested_types(menu, &iter);
        if (nested == nullptr) break;
        if (strcmp(il2cpp_class_get_name(nested), "<>c__DisplayClass93_0") == 0)
        {
            tab = nested;
        }
    }

    FieldInfo* tabState = tab != nullptr ? il2cpp_class_get_field_from_name(tab, "state") : nullptr;
    const MethodInfo* tabUsable = tab != nullptr ? il2cpp_class_get_method_from_name(tab, "<MenuNavigationTabIsInteractable>b__0", 0) : nullptr;
    g_setupTypeOffset = FieldOffset("Assets.Code.GameSetup", "GameSetupConfig", "<SetupType>k__BackingField");
    if (g_falseTask == nullptr || tabState == nullptr || tabUsable == nullptr || g_setupTypeOffset < 0)
    {
        Log("Versus block: code not as expected");
        return false;
    }

    g_tabStateOffset = (int)il2cpp_field_get_offset(tabState);
    static void (*rankedSearch)(void*, const MethodInfo*);
    bool hooked = Hook(FindMethod("Assets.Code", "GameSetupService", "SetupGame", 8), &SetupGameHook, &g_setupGame)
        && Hook(FindMethod("Assets.Code", "GameSetupService", "RestoreMultiplayerLobby", 2), &RestoreLobbyHook, &g_restoreLobby)
        && Hook(FindMethod("KingArt.UI.ViewModels", "BaseLobbyBrowserViewModel", "FindQuickMatch", 2), &FindQuickMatchHook, &g_findQuickMatch)
        && Hook(FindMethod("KingArt.UI.ViewModels", "LeaderboardViewModel", "StartSearch", 0), &RankedSearchHook, &rankedSearch)
        && Hook(tabUsable, &TabUsableHook, &g_tabUsable);
    Log("Versus block: %s", hooked ? "on" : "code not as expected");
    return hooked;
}

// A handle is pointer-sized in this Unity version, not the 32-bit number older versions used.
static void* (*il2cpp_gchandle_new)(Il2CppObject* object, bool pinned);
static Il2CppObject* (*il2cpp_gchandle_get_target)(void* handle);
static void (*il2cpp_gchandle_free)(void* handle);

static const MethodInfo* g_setAnchorMin;
static const MethodInfo* g_setAnchorMax;
static const MethodInfo* g_readAnchorMin;
static const MethodInfo* g_readAnchorMax;
static const MethodInfo* g_childCount;
static const MethodInfo* g_childAt;
static const MethodInfo* g_findPart;
static const MethodInfo* g_addPart;
static const MethodInfo* g_getObject;
static const MethodInfo* g_setEnabled;
static const MethodInfo* g_setPadding;
static const MethodInfo* g_readOffsetMin;
static const MethodInfo* g_readOffsetMax;
static Il2CppObject* g_clipType;
static Il2CppClass* g_rectClass;
static void* g_windows[64];
static int g_windowCount;
static float g_boxLeft = 0;
static float g_boxRight = 1;
static float g_uiAspect;
static FILETIME g_iniTime;
static int g_appliedWidth;
static int g_appliedHeight;

static void ReadUIAspect()
{
    char text[32];
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "Auto", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("UI aspect: %s", g_uiAspect > 0 ? text : "Auto");
}

// Windows that cover the whole screen on purpose, or follow units or the mouse around it.
static const char* const FullScreenWindows[] = { "SplashScreen", "BlackScreen", "IIS", "FadeAndWaitOverlay", "LaunchSequence",
    "MoviePlayerWindow", "DynamicOverheadInfoWindow", "DynamicTutorialMarker", "BaseTooltip", "BaseScreenMessage",
    "PhotomodeHUD", "InGameSequenceHUD" };

// Parts of a window that shade or fill the screen behind it. Shading keeps its content in the middle,
// so it can always be widened. A background holding buttons, like the menu's top bar, stays in the box.
static bool IsBackdrop(void* part, const char* name)
{
    if (strstr(name, "Darken") != nullptr || strstr(name, "Overlay") != nullptr) return true;
    return strstr(name, "Background") != nullptr && CallInt(g_childCount, part) == 0;
}

static void SetAnchors(void* transform, float left, float bottom, float right, float top)
{
    float min[2] = { left, bottom };
    float max[2] = { right, top };
    void* minArg[1] = { min };
    void* maxArg[1] = { max };
    Call(g_setAnchorMin, transform, minArg);
    Call(g_setAnchorMax, transform, maxArg);
}

// Some panels are hidden by moving them just past the edge of the window, like the lobby details in
// the lobby browser. In the box that spot is still on screen, so the part is cut off at the box edge
// as a screen of that shape would. Turned off again when the box is the whole screen.
static void ClipToBox(void* part)
{
    Il2CppObject* clip = nullptr;
    void* findArgs[2] = { g_clipType, &clip };
    Call(g_findPart, part, findArgs);
    bool narrow = g_boxRight - g_boxLeft < 0.999f;
    if (clip == nullptr && narrow)
    {
        void* addArgs[1] = { g_clipType };
        Il2CppObject* owner = Call(g_getObject, part);
        clip = owner != nullptr ? Call(g_addPart, owner, addArgs) : nullptr;
    }
    if (clip == nullptr) return;

    // Cut at the box edges even when the part is set in from them, as the unit bar's holder is in
    // battle. Top and bottom are left alone: the player card sticks up out of the menu footer.
    Il2CppObject* inLeft = Call(g_readOffsetMin, part);
    Il2CppObject* inRight = Call(g_readOffsetMax, part);
    if (inLeft == nullptr || inRight == nullptr) return;
    float padding[4] = { -*(float*)((char*)inLeft + 0x10), -100000, *(float*)((char*)inRight + 0x10), -100000 };
    void* paddingArg[1] = { padding };
    Call(g_setPadding, clip, paddingArg);

    void* enabledArg[1] = { &narrow };
    Call(g_setEnabled, clip, enabledArg);
}

// The game lays its windows out across the whole screen, so on a wide screen the minimap, menu tabs
// and other panels end up at the far edges. Narrowing a window to the chosen shape, in the middle of
// the screen, lays it out as it would be on a screen of that shape. Its backdrops still fill the screen.
static void FitWindow(void* window)
{
    void* transform = Call(g_getTransform, window);
    if (transform == nullptr) return;
    SetAnchors(transform, g_boxLeft, 0, g_boxRight, 1);

    float width = g_boxRight - g_boxLeft;
    int children = CallInt(g_childCount, transform);
    for (int i = 0; i < children; i++)
    {
        void* indexArg[1] = { &i };
        void* child = Call(g_childAt, transform, indexArg);
        if (child == nullptr || *(Il2CppClass**)child != g_rectClass) continue;

        char name[64];
        ObjectName(child, name, 64);
        Il2CppObject* min = Call(g_readAnchorMin, child);
        Il2CppObject* max = min != nullptr ? Call(g_readAnchorMax, child) : nullptr;
        if (max == nullptr) continue;

        // Only parts that run edge to edge. For backdrops that includes ones already widened.
        float* from = (float*)((char*)min + 0x10);
        float* to = (float*)((char*)max + 0x10);
        if (from[0] > 0.001f || to[0] < 0.999f) continue;
        if (IsBackdrop(child, name))
        {
            SetAnchors(child, -g_boxLeft / width, from[1], (1 - g_boxLeft) / width, to[1]);
        }
        else
        {
            ClipToBox(child);
        }
    }
}

static void UpdateBox()
{
    g_appliedWidth = CallInt(g_getWidth);
    g_appliedHeight = CallInt(g_getHeight);
    if (g_appliedHeight <= 0) return;

    // Auto, or a shape wider than the screen, leaves windows across the whole screen as the game has them.
    float screen = (float)g_appliedWidth / g_appliedHeight;
    float half = g_uiAspect > 0 && g_uiAspect < screen ? g_uiAspect / screen / 2 : 0.5f;
    g_boxLeft = 0.5f - half;
    g_boxRight = 0.5f + half;
}

static void ApplyUIAspect()
{
    UpdateBox();
    for (int i = 0; i < g_windowCount; i++)
    {
        Il2CppObject* window = il2cpp_gchandle_get_target(g_windows[i]);
        if (window != nullptr)
        {
            FitWindow(window);
        }
    }

    Log("Menus and HUD set to %.0f%% of the screen width", (g_boxRight - g_boxLeft) * 100);
}

static void (*g_viewScale)(void* self, float value, const MethodInfo* method);

// The game sizes each window here when it shows it.
static void ViewScaleHook(void* self, float value, const MethodInfo* method)
{
    g_viewScale(self, value, method);

    char name[64];
    ObjectName(self, name, 64);
    bool fullScreen = false;
    for (const char* window : FullScreenWindows)
    {
        // Some windows have a faction name added, such as BaseScreenMessage_ORK.
        fullScreen = fullScreen || strncmp(name, window, strlen(window)) == 0;
    }

    if (!fullScreen)
    {
        // Windows are kept and shown again, so each is remembered once to follow later changes.
        bool known = false;
        for (int i = 0; i < g_windowCount && !known; i++)
        {
            known = il2cpp_gchandle_get_target(g_windows[i]) == self;
        }
        if (!known && g_windowCount < 64)
        {
            g_windows[g_windowCount++] = il2cpp_gchandle_new((Il2CppObject*)self, false);
        }

        FitWindow(self);
    }

#ifdef PROBE
    ProbeView(self, value);
#endif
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
    if (!pressed || g_appliedHeight <= 0) return;

    const char* const names[] = { "16:9", "21:9", "32:9" };
    const float shapes[] = { 16.0f / 9, 21.0f / 9, 32.0f / 9 };
    float screen = (float)g_appliedWidth / g_appliedHeight;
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

static void (*g_frame)(const MethodInfo* method);

// Runs every frame. Picks up a changed screen size or a saved ini, so the setting applies live.
static void FrameHook(const MethodInfo* method)
{
    CheckAspectKey();
    static int frames;
    if (++frames % 30 == 0)
    {
        WIN32_FILE_ATTRIBUTE_DATA info;
        bool saved = GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) && CompareFileTime(&info.ftLastWriteTime, &g_iniTime) != 0;
        if (saved)
        {
            g_iniTime = info.ftLastWriteTime;
            ReadUIAspect();
        }

        if (saved || CallInt(g_getWidth) != g_appliedWidth || CallInt(g_getHeight) != g_appliedHeight)
        {
            ApplyUIAspect();
        }
    }

#ifdef PROBE
    ProbeFrame();
#endif
    g_frame(method);
}

static void InstallUIAspect()
{
    g_getTransform = FindMethod("UnityEngine", "Component", "get_transform", 0);
    g_getWidth = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_getHeight = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_setAnchorMin = FindMethod("UnityEngine", "RectTransform", "set_anchorMin", 1);
    g_setAnchorMax = FindMethod("UnityEngine", "RectTransform", "set_anchorMax", 1);
    g_readAnchorMin = FindMethod("UnityEngine", "RectTransform", "get_anchorMin", 0);
    g_readAnchorMax = FindMethod("UnityEngine", "RectTransform", "get_anchorMax", 0);
    g_childCount = FindMethod("UnityEngine", "Transform", "get_childCount", 0);
    g_childAt = FindMethod("UnityEngine", "Transform", "GetChild", 1);
    g_getName = FindMethod("UnityEngine", "Object", "get_name", 0);
    g_findPart = FindMethod("UnityEngine", "Component", "TryGetComponent", 2);
    g_addPart = FindMethod("UnityEngine", "GameObject", "AddComponent", 1);
    g_getObject = FindMethod("UnityEngine", "Component", "get_gameObject", 0);
    g_setEnabled = FindMethod("UnityEngine", "Behaviour", "set_enabled", 1);
    g_setPadding = FindMethod("UnityEngine.UI", "RectMask2D", "set_padding", 1);
    g_readOffsetMin = FindMethod("UnityEngine", "RectTransform", "get_offsetMin", 0);
    g_readOffsetMax = FindMethod("UnityEngine", "RectTransform", "get_offsetMax", 0);
    Il2CppClass* clipClass = FindClass("UnityEngine.UI", "RectMask2D");
    g_clipType = clipClass != nullptr ? il2cpp_type_get_object(il2cpp_class_get_type(clipClass)) : nullptr;
    g_rectClass = FindClass("UnityEngine", "RectTransform");
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info))
    {
        g_iniTime = info.ftLastWriteTime;
    }
    ReadUIAspect();

    const void* needed[] = { g_getTransform, g_getWidth, g_getHeight, g_setAnchorMin, g_setAnchorMax, g_readAnchorMin, g_readAnchorMax,
        g_childCount, g_childAt, g_getName, g_rectClass, g_findPart, g_addPart, g_getObject, g_setEnabled, g_setPadding, g_readOffsetMin, g_readOffsetMax, g_clipType };
    bool found = true;
    for (const void* item : needed)
    {
        found = found && item != nullptr;
    }
    bool hooked = found && Hook(FindMethod("KingArt.Ui.Public.MVVM", "View", "SetUIScale", 1), &ViewScaleHook, &g_viewScale)
        && Hook(FindMethod("UnityEngine", "Canvas", "SendWillRenderCanvases", 0), &FrameHook, &g_frame);
    Log("UI aspect setting: %s", hooked ? "on" : "code not as expected, left alone");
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
        { &il2cpp_class_get_nested_types, "il2cpp_class_get_nested_types" },
        { &il2cpp_class_get_name, "il2cpp_class_get_name" },
        { &il2cpp_runtime_class_init, "il2cpp_runtime_class_init" },
        { &il2cpp_field_static_get_value, "il2cpp_field_static_get_value" },
        { &il2cpp_gchandle_new, "il2cpp_gchandle_new" },
        { &il2cpp_gchandle_get_target, "il2cpp_gchandle_get_target" },
        { &il2cpp_gchandle_free, "il2cpp_gchandle_free" },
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
    if (LoadApi())
    {
        Log("Game code loaded");
        // 2 only blocks versus play, and goes fully offline if that does not fit this version.
        // With multiplayer still reachable, nothing else is changed either.
        int offline = GetPrivateProfileIntA("Online", "Offline", 1, g_iniPath);
        if (offline != 0 && !(offline == 2 && InstallNoVersus()) && !InstallOffline())
        {
            Log("Multiplayer could not be blocked, so nothing was changed. The fix needs updating for this version of the game");
            return result;
        }

        InstallUIAspect();

        if (GetPrivateProfileIntA("Display", "WholeBackgroundArtwork", 1, g_iniPath) != 0)
        {
            InstallBackgrounds();
        }

        if (GetPrivateProfileIntA("Display", "NativeResolution", 1, g_iniPath) != 0)
        {
#ifdef PROBE
            // A pretend wider monitor for testing the options menu.
            g_extraWidth = GetPrivateProfileIntA("Probe", "PretendWidth", 0, g_iniPath);
            g_extraHeight = GetPrivateProfileIntA("Probe", "PretendHeight", 0, g_iniPath);
#endif
            InstallResolutions();
        }

        if (GetPrivateProfileIntA("Display", "WholeVideos", 1, g_iniPath) != 0)
        {
            InstallVideos();
        }

        if (GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0)
        {
            InstallIntroSkip();
        }

#ifdef PROBE
        InstallProbe();
#endif
    }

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
    sprintf_s(g_iniPath, "%s\\DawnOfWar4.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\DawnOfWar4.Ultrawide.log", folder);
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
        if (_stricmp(strrchr(exe, '\\') + 1, "DawnOfWar4.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
