using System.Globalization;

namespace Bakeru;

[HarmonyPatch]
public static class Patches
{
    // The widest picture the game allows on its own. Anything wider gets black bars at the sides.
    private const float GameMaxAspect = 2.4f;

    // Backdrops that sit inside a UI screen but are meant to cover the whole picture:
    // dimming layers, plain backgrounds and the bars across the top and bottom of menus.
    private static readonly string[] Backdrops = ["Black75", "Image_BackGround", "UIParts_Common_TopBottomFrame", "BlackBoard"];

    // The backdrops found in each UI screen, with the left and right edges the game gave them and
    // which of the two sides has to follow the screen edge.
    private static readonly Dictionary<int, List<(RectTransform backdrop, float left, float right, bool pushLeft, bool pushRight)>> BackdropsByScreen = new();

    private const float NativeAspect = 16f / 9f;

    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;

    private static ScreenFitter _fitting;
    private static RectTransform _fade;
    private static float _fadeWidth;

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    // Every UI screen sits in a ScreenFitter, which asks the game how wide it may be.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ScreenFitter), nameof(ScreenFitter.UpdateRect))]
    public static void ScreenFitter_UpdateRect_Prefix(ScreenFitter __instance)
    {
        _fitting = __instance;
    }

    [HarmonyFinalizer]
    [HarmonyPatch(typeof(ScreenFitter), nameof(ScreenFitter.UpdateRect))]
    public static void ScreenFitter_UpdateRect_Finalizer()
    {
        _fitting = null;
    }

    // When the UI is narrower than the picture, its backdrops still have to reach the screen edges.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenFitter), nameof(ScreenFitter.UpdateRect))]
    public static void ScreenFitter_UpdateRect_Postfix(ScreenFitter __instance)
    {
        var box = __instance.transform.TryCast<RectTransform>();
        var parent = box && box.parent ? box.parent.TryCast<RectTransform>() : null;
        if (!parent) return;

        WidenFade(parent.rect.width / parent.rect.height);

        if (!BackdropsByScreen.TryGetValue(box.GetInstanceID(), out var found) || found.Any(f => !f.backdrop))
        {
            found = [];
            foreach (var c in box.GetComponentsInChildren(Il2CppType.Of<RectTransform>(), true))
            {
                var child = c.TryCast<RectTransform>();
                if (!child || child == box) continue;

                // The blurred picture of the game behind the pause menu.
                var blurredGame = child.name == "Back" && child.parent == box && child.GetComponent<RawImage>();
                if (blurredGame || Backdrops.Any(name => child.name.StartsWith(name)))
                {
                    found.Add((child, child.offsetMin.x, child.offsetMax.x, true, true));
                    continue;
                }
            }

            BackdropsByScreen[box.GetInstanceID()] = found;
        }

        var extra = Mathf.Max(0f, (parent.rect.width - box.rect.width) / 2f);
        foreach (var (backdrop, left, right, pushLeft, pushRight) in found)
        {
            backdrop.offsetMin = new Vector2(pushLeft ? left - extra : left, backdrop.offsetMin.y);
            backdrop.offsetMax = new Vector2(pushRight ? right + extra : right, backdrop.offsetMax.y);
        }
    }

    // The picture the game fades the screen with is a fixed size, big enough for 21:9 but not for 32:9.
    private static void WidenFade(float aspect)
    {
        if (!_fade)
        {
            if (!FadeManager.HasInstance) return;

            _fade = FadeManager.Instance.transform.Find("FadeCanvas/FadeImage")?.TryCast<RectTransform>();
            if (!_fade)
            {
                Plugin.Logger.LogWarning("The fade picture was not found, fades may not cover a very wide screen.");
                return;
            }

            _fadeWidth = _fade.rect.width;
        }

        var wanted = _fadeWidth * Mathf.Max(1f, aspect / NativeAspect);
        if (Mathf.Approximately(_fade.rect.width, wanted)) return;

        _fade.SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal, wanted);
    }

    // The game answers 2.4, or 16:9 while a scene has the aspect locked. Only the 2.4 is raised.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenManager), "get_MaxAspectRatio")]
    public static void ScreenManager_MaxAspectRatio(ref float __result)
    {
        if (__result < GameMaxAspect - 0.01f) return;

        __result = UiAspectFor(_fitting);
    }

    private static TitleSettingMenuController _titleSettings;
    private static bool _titleSettingsOpen;

    // The title's settings open and close over a few frames. The title's box is sized again when they do.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TitleSettingMenuController._OpenRootMenuImpl_d__72), nameof(TitleSettingMenuController._OpenRootMenuImpl_d__72.MoveNext))]
    [HarmonyPatch(typeof(TitleSettingMenuController._CloseRootMenuImpl_d__73), nameof(TitleSettingMenuController._CloseRootMenuImpl_d__73.MoveNext))]
    public static void TitleSettingMenuController_OpenClose()
    {
        if (!_titleSettings)
        {
            _titleSettings = Resources.FindObjectsOfTypeAll(Il2CppType.Of<TitleSettingMenuController>()).Select(o => o.TryCast<TitleSettingMenuController>()).FirstOrDefault(c => c && c.gameObject.scene.IsValid());
            if (!_titleSettings) return;
        }

        if (_titleSettings.m_IsOpenMenu == _titleSettingsOpen) return;

        _titleSettingsOpen = _titleSettings.m_IsOpenMenu;
        Plugin.Logger.LogInfo($"Title settings {(_titleSettingsOpen ? "opened" : "closed")}: the title's box now follows {(_titleSettingsOpen ? "Menu Aspect" : "16:9")}.");
        RefreshUi();
    }

    private enum Screens
    {
        Hud,
        Menu,
        Title
    }

    // Which kind each UI screen is, looked up once per screen.
    private static readonly Dictionary<int, Screens> ScreenKinds = new();

    private static Screens KindOf(ScreenFitter fitter)
    {
        var id = fitter.GetInstanceID();
        if (ScreenKinds.TryGetValue(id, out var kind)) return kind;

        kind = Screens.Hud;
        if (fitter.GetComponentInParent<TitleHUD>(true))
        {
            kind = Screens.Title;
        }
        else
        {
            // The pause menus, and the menu opened from the world map.
            for (var parent = fitter.transform; parent; parent = parent.parent)
            {
                if (!parent.name.StartsWith("PauseMenu") && !parent.name.StartsWith("MainMenuHub")) continue;

                kind = Screens.Menu;
                break;
            }
        }

        ScreenKinds[id] = kind;
        return kind;
    }

    // The black bars the game draws follow the picture, not the UI Aspect setting.
    private static float UiAspectFor(ScreenFitter fitter)
    {
        // The title screen's menu is always 16:9. The pause and world map menus have their own setting.
        var kind = fitter ? KindOf(fitter) : Screens.Hud;

        // The settings opened from the title screen share the title's box. While they are open the box
        // is a menu like the pause menu's.
        if (kind == Screens.Title && _titleSettings && _titleSettings.m_IsOpenMenu)
        {
            kind = Screens.Menu;
        }

        if (kind == Screens.Title) return Mathf.Min(ScreenAspect, NativeAspect);

        var option = kind == Screens.Menu ? Plugin.MenuAspect.Value : Plugin.UiAspect.Value;
        if (option == "Auto") return ScreenAspect;

        var manager = ScreenManager.Instance;
        if (fitter && manager && manager.m_LetterBox && fitter.transform.IsChildOf(manager.m_LetterBox.transform)) return ScreenAspect;

        return Mathf.Min(ScreenAspect, AspectOf(option));
    }

    // The camera has the same 2.4 limit built in. On a wider screen, and when the game has not
    // locked the aspect, give it the whole screen and leave the game's own sums out of it.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraScaler), nameof(CameraScaler.UpdateCameraRect))]
    public static bool CameraScaler_UpdateCameraRect(CameraScaler __instance)
    {
        if (ScreenAspect <= GameMaxAspect || ScreenManager.FixedAspectRatio) return true;
        if (!__instance.m_Camera) return true;

        var full = new Rect(0f, 0f, 1f, 1f);
        __instance.m_Camera.rect = full;
        __instance.UpdateCameraStackRect(full);
        return false;
    }

    // The game builds its resolution lists from fixed 16:9 and 16:10 sizes and trims the monitor's
    // own size to 2.4:1. Borderless and full screen always offer the monitor's real size: it is
    // added to the end, and taken off again if the game already had it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenManager), nameof(ScreenManager.UpdateAvailableResolutions))]
    public static void ScreenManager_UpdateAvailableResolutions()
    {
        AddMonitorSize(ScreenManager.m_BorderlessResolutions, "borderless");
        AddMonitorSize(ScreenManager.m_FullScreenResolutions, "full screen");
    }

    private static void AddMonitorSize(Il2CppSystem.Collections.Generic.List<ScreenManager.ScreenSize> list, string which)
    {
        if (list == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        var refreshRate = list.Count > 0 ? list[list.Count - 1].refreshRate : 0;
        list.Add(new ScreenManager.ScreenSize { width = width, height = height, refreshRate = refreshRate });
        for (var i = 0; i < list.Count - 1; i++)
        {
            if (list[i].width != width || list[i].height != height) continue;

            list.RemoveAt(list.Count - 1);
            return;
        }

        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's {which} resolution list.");
    }

    private static bool _firstRunPending;

    // A new install starts in a 1280x720 window. Until the game has saved once with the fix in,
    // switch its own settings to borderless at the monitor's size just before it applies them.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SaveManagerKatsugeki), nameof(SaveManagerKatsugeki.Start))]
    public static void SaveManagerKatsugeki_Start()
    {
        if (Plugin.MonitorResolutionSet.Value) return;

        var settings = SaveManagerKatsugeki.GraphicsSettings;
        if (settings == null)
        {
            Plugin.Logger.LogWarning("First run: the game's graphics settings were not found, resolution left alone.");
            return;
        }

        _firstRunPending = true;
        settings.m_ScreenMode = Katsugeki.GraphicsSettings.EScreenMode.Borderless;
        settings.m_BorderlessWidth = MonitorWidth;
        settings.m_BorderlessHeight = MonitorHeight;
        Plugin.Logger.LogInfo($"First run: resolution set to {MonitorWidth}x{MonitorHeight} borderless.");
    }

    // The game has written its settings, so the switch above is kept and need not be made again.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SaveManagerKatsugeki.SaveDataContent), nameof(SaveManagerKatsugeki.SaveDataContent.BaseSys_ISaveDataContent_SaveImpl))]
    public static void SaveDataContent_SaveImpl()
    {
        if (!_firstRunPending) return;

        _firstRunPending = false;
        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Logger.LogInfo("First run: the game has saved its settings.");
    }

    // The game's own values, noted before Ultra changes anything so they can be put back.
    private static (UnityEngine.ShadowResolution Shadows, AnisotropicFiltering Anisotropic, bool SoftParticles)? _gameQuality;
    private static (int ShadowMap, int ExtraLightShadowMap, float ShadowDistance, int Cascades, int ExtraLights)? _gameRenderer;

    private static UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset Renderer => UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline?.TryCast<UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset>();

    // The game applies its own graphics options here, which would undo Ultra, so it goes back on after.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Katsugeki.GraphicsSettings), nameof(Katsugeki.GraphicsSettings.ApplySettings))]
    [HarmonyPatch(typeof(Katsugeki.GraphicsSettings), nameof(Katsugeki.GraphicsSettings.ApplySettingsOnSceneChange))]
    public static void GraphicsSettings_ApplySettings()
    {
        ApplyUltra();
    }

    // Ultra is the game's best settings with a few things pushed further. Nothing is ever set lower
    // than the game has it. Three things are left to the game on purpose:
    // - MSAA, which it ships with off. Turning it on gave a blue, then black, screen.
    // - Render scale. Above 1, stages lost all their solid scenery, because the game's own drawing
    //   steps expect a picture exactly the size of the screen.
    // - How far away detail is kept, which the game's Draw Distance option controls. Forcing it took
    //   the clouds off the title screen and the world map, which only show from a distance.
    internal static void ApplyUltra()
    {
        var renderer = Renderer;

        // Back to the game's own values first, so turning Ultra off undoes it.
        RestoreGameGraphics(renderer);
        if (!Plugin.UltraGraphics.Value) return;

        _gameQuality = (QualitySettings.shadowResolution, QualitySettings.anisotropicFiltering, QualitySettings.softParticles);
        QualitySettings.shadowResolution = UnityEngine.ShadowResolution.VeryHigh;
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
        QualitySettings.softParticles = true;

        if (renderer == null)
        {
            Plugin.Logger.LogWarning("The game's renderer settings were not found, Ultra is missing its shadow and light changes.");
            return;
        }

        _gameRenderer = (renderer.mainLightShadowmapResolution, renderer.additionalLightsShadowmapResolution, renderer.shadowDistance, renderer.shadowCascadeCount, renderer.maxAdditionalLightsCount);
        var own = _gameRenderer.Value;

        renderer.mainLightShadowmapResolution = Mathf.Max(own.ShadowMap, 4096);
        renderer.additionalLightsShadowmapResolution = Mathf.Max(own.ExtraLightShadowMap, 4096);
        renderer.shadowDistance = own.ShadowDistance * 1.5f;
        renderer.shadowCascadeCount = Mathf.Max(own.Cascades, 4);
        renderer.maxAdditionalLightsCount = Mathf.Max(own.ExtraLights, 8);
        Plugin.Logger.LogInfo($"Ultra on. Game's own: shadow map {own.ShadowMap}, extra light shadow map {own.ExtraLightShadowMap}, shadow distance {own.ShadowDistance}, cascades {own.Cascades}, extra lights {own.ExtraLights}.");
        LogRenderer("Ultra now", renderer);
    }

    private static void RestoreGameGraphics(UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset renderer)
    {
        if (_gameQuality is { } game)
        {
            QualitySettings.shadowResolution = game.Shadows;
            QualitySettings.anisotropicFiltering = game.Anisotropic;
            QualitySettings.softParticles = game.SoftParticles;
            _gameQuality = null;
        }

        if (renderer == null || _gameRenderer is not { } own) return;

        renderer.mainLightShadowmapResolution = own.ShadowMap;
        renderer.additionalLightsShadowmapResolution = own.ExtraLightShadowMap;
        renderer.shadowDistance = own.ShadowDistance;
        renderer.shadowCascadeCount = own.Cascades;
        renderer.maxAdditionalLightsCount = own.ExtraLights;
        _gameRenderer = null;
        LogRenderer("Ultra off, game's own values back", renderer);
    }

    private static void LogRenderer(string what, UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset renderer)
    {
        Plugin.Logger.LogInfo($"{what}: shadow map {renderer.mainLightShadowmapResolution}, extra light shadow map {renderer.additionalLightsShadowmapResolution}, shadow distance {renderer.shadowDistance}, cascades {renderer.shadowCascadeCount}, extra lights {renderer.maxAdditionalLightsCount}, shadows {QualitySettings.shadowResolution}, soft particles {QualitySettings.softParticles}.");
    }

    // The game lowers its resolution on the fly to hold its frame rate. The fix has always turned that off.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(DynamicResolution), nameof(DynamicResolution.Awake))]
    [HarmonyPatch(typeof(DynamicResolution), nameof(DynamicResolution.Start))]
    public static void DynamicResolution_Start(DynamicResolution __instance)
    {
        __instance.enabled = false;
    }

    // Cutscenes: the skip prompt is always shown, and the ones the game locks to 16:9 use the whole screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SceneCutscene), nameof(SceneCutscene.Awake))]
    [HarmonyPatch(typeof(SceneCutscene), nameof(SceneCutscene.Setup))]
    public static void SceneCutscene_Setup(SceneCutscene __instance)
    {
        __instance.m_ShowSkipUI = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CommonCutScene), nameof(CommonCutScene.Awake))]
    [HarmonyPatch(typeof(CommonCutScene), nameof(CommonCutScene.Setup))]
    public static void CommonCutScene_Setup(CommonCutScene __instance)
    {
        __instance.m_ShowSkipUI = true;
        __instance.m_FixedAspectRatio = false;
        __instance.m_CameraGateFitMode = ScreenAspect > NativeAspect ? Camera.GateFitMode.Vertical : Camera.GateFitMode.Horizontal;
    }

    internal static void RefreshUi()
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<ScreenFitter>()))
        {
            var fitter = o.TryCast<ScreenFitter>();
            if (fitter && fitter.gameObject.activeInHierarchy) fitter.UpdateRect();
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(WakeUpScript), nameof(WakeUpScript.Start))]
    public static void WakeUpScript_Start(WakeUpScript __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        foreach (var logo in __instance.m_Logos)
        {
            logo.m_LogoShowDuration = 0f;
            logo.m_LogoFadeInDuration = 0f;
            logo.m_LogoFadeOutDuration = 0f;
        }

        __instance.m_LogoDelay = 0f;
        __instance.m_FadeInDuration = 0f;
        __instance.m_FadeOutDuration = 0f;
    }
}
