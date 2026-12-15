namespace KazeWildMasks;

[HarmonyPatch]
public static class Patches
{
    private static int _depth;
    private static float _minX, _maxX;
    private static CameraSnapshotData _narrowed;
    private static bool _resolutionAddLogged;

#if PROBE
    internal static int TestMonitorWidth, TestMonitorHeight;
    private static int MonitorWidth => TestMonitorWidth > 0 ? TestMonitorWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestMonitorHeight > 0 ? TestMonitorHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    internal const float Native = 16f / 9f;
    private const float CloudsAspect = 3.6f;
    internal static float Aspect => Mathf.Max(Native, (float)Screen.width / Screen.height);
    internal static float HudAspect { get; private set; }

    internal static float AspectOf(string choice)
    {
        var parts = choice.Split(':');
        return parts.Length == 2 && float.TryParse(parts[0], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var w) && float.TryParse(parts[1], out var h) && h > 0f ? w / h : 0f;
    }

    internal static void UiAspectChanged()
    {
        HudAspect = AspectOf(Plugin.UiAspect.Value);
    }

    // The game lists a fixed set of 16:9 sizes plus what the monitor reports, and hides anything wider than the widest of those.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(VideoUtility), nameof(VideoUtility.SortResolutions))]
    public static void VideoUtility_SortResolutions(VideoUtility __instance)
    {
        var sizes = __instance._standardResolutions;
        if (sizes == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        __instance._machineHighestAvailableResolution = Mathf.Max(__instance._machineHighestAvailableResolution, width);
        for (var i = 0; i < sizes.Count; i++)
        {
            if (sizes[i].width == width && sizes[i].height == height) return;
        }

        sizes.Add(new Resolution { width = width, height = height, refreshRate = Screen.currentResolution.refreshRate });
        if (_resolutionAddLogged) return;

        _resolutionAddLogged = true;
        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    // The game sets a 60 fps limit here as it starts, and again each time the title screen loads.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(LogoScreenManager), nameof(LogoScreenManager.SceneAwake))]
    public static void LogoScreenManager_SceneAwake()
    {
        Plugin.ApplyFrameRate();
        if (Plugin.MonitorResolutionSet.Value) return;

        // First run only: start on the monitor's own resolution. After that the saved choice is left alone.
        Screen.SetResolution(MonitorWidth, MonitorHeight, Screen.fullScreenMode);
        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Logger.LogInfo($"First run: resolution set to {MonitorWidth}x{MonitorHeight}.");
    }

    // The game calls this to play the logos, and moves on to the title screen when they finish.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoScreenManager), nameof(LogoScreenManager.PlayLogoAnimation))]
    public static bool LogoScreenManager_PlayLogoAnimation(LogoScreenManager __instance)
    {
        if (!Plugin.SkipSplashScreens.Value) return true;

        __instance.AnimationEventChangeLevel();
        return false;
    }

    // Menus are laid out for 16:9 from the screen edges, so each canvas gets a helper that keeps them in the middle.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        var canvas = __instance.GetComponent<Canvas>();
        if (!canvas || !canvas.isRootCanvas) return;
        if (__instance.transform.root.name.StartsWith("UniverseLib")) return;

        // The splash picture and logos are 16:9 art on a 16:9 backing. Those stay as they are.
        if (__instance.gameObject.scene.name == "Logos") return;
        if (__instance.GetComponent<CanvasFit>()) return;
        __instance.gameObject.AddComponent<CanvasFit>();
    }

    // The game boxes every camera to 16:9 through this. Let it box to the screen's shape instead.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(AspectRatioUtility), nameof(AspectRatioUtility.CalculateRectCamera))]
    public static void AspectRatioUtility_CalculateRectCamera(ref float p_cameraAspect)
    {
        p_cameraAspect = Aspect;
    }

    // The title screen's sky is a 16:9 picture behind clouds that already run wider.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeScenes.MenuScene), nameof(KazeScenes.MenuScene.SceneStart))]
    public static void MenuScene_SceneStart(KazeScenes.MenuScene __instance)
    {
        Plugin.ApplyFrameRate();
        foreach (var name in new[] { "MenuBackground/Sky", "MenuBackground/SkyGlow" })
        {
            var sky = __instance.transform.Find(name);
            if (!sky)
            {
                Plugin.Logger.LogWarning($"Title screen: {name} not found.");
                continue;
            }

            var scale = sky.localScale;
            scale.x *= Aspect / Native;
            sky.localScale = scale;
        }

        // The clouds reach a little past 32:9. Wider than that, stretch them to the edges.
        var clouds = __instance.transform.Find("MenuBackground/Clouds");
        if (!clouds || Aspect <= CloudsAspect) return;

        var cloudScale = clouds.localScale;
        cloudScale.x *= Aspect / CloudsAspect;
        clouds.localScale = cloudScale;
    }

    // Levels are drawn at a small 16:9 size and stretched. Widen that size so more of the level shows at the sides.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PixelPerfectZoomController), nameof(PixelPerfectZoomController.Update))]
    public static void PixelPerfectZoomController_Update(PixelPerfectZoomController __instance)
    {
        var cam = __instance._camera;
        if (!cam) return;
        var width = Mathf.RoundToInt(cam.m_RefResolutionY * Aspect);
        cam.m_RefResolutionX = width - width % 2;
    }

    // The game works out what is on screen from fixed 16:9 numbers. Enemies and pickups wake up from this.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CalculateCameraBounds))]
    public static void CameraManager_CalculateCameraBounds(CameraManager __instance)
    {
        var rect = __instance._calculatedRect;
        var width = rect.height * Aspect;
        rect.x = rect.center.x - width / 2f;
        rect.width = width;
        __instance._calculatedRect = rect;
    }

    // The camera stops half a 16:9 screen short of each end of a level. Move the stops in by the extra half width while it works out where to go.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CameraFixedUpdate))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CameraLateUpdate))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.ForceTransitionToCurrentValuesWithoutLerping))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.FollowCustomTarget))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.UnfollowCustomTarget))]
    public static void CameraManager_NarrowLimits(CameraManager __instance)
    {
        if (_depth++ > 0) return;
        var data = __instance._targetData;
        if (data == null) return;
        _narrowed = data;
        _minX = data.minX;
        _maxX = data.maxX;
        var extra = __instance._currentZoom * __instance._cameraDefaultOrtographicSize * (Aspect - Native);
        var min = _minX + extra;
        var max = _maxX - extra;
        if (min > max)
        {
            min = max = (_minX + _maxX) / 2f;
        }

        data.minX = min;
        data.maxX = max;
    }

    [HarmonyFinalizer]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CameraFixedUpdate))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CameraLateUpdate))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.ForceTransitionToCurrentValuesWithoutLerping))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.FollowCustomTarget))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.UnfollowCustomTarget))]
    public static void CameraManager_RestoreLimits()
    {
        if (--_depth > 0 || _narrowed == null) return;
        _narrowed.minX = _minX;
        _narrowed.maxX = _maxX;
        _narrowed = null;
    }
}
