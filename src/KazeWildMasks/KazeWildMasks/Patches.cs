namespace KazeWildMasks;

[HarmonyPatch]
public static class Patches
{
    private static int _depth;
    private static float _minX, _maxX;
    private static CameraSnapshotData _narrowed;
    private static int _confirmFrame;
    private static Transform _menu;
    private static int _width, _height;
    private static Transform _mapSky;
    private static Transform _arrival, _darkFlash;
    private static float _skyWidth;
    private static readonly Dictionary<Transform, (Vector3 Original, Vector3 Applied)> MenuLayers = new();
    private static readonly Dictionary<Transform, (Vector3 Original, Vector3 Applied)> Flashes = new();

#if DEBUG || PROBE
    internal static int TestMonitorWidth, TestMonitorHeight;
    private static int MonitorWidth => TestMonitorWidth > 0 ? TestMonitorWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestMonitorHeight > 0 ? TestMonitorHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    internal const float Native = 16f / 9f;
    private const float CloudsAspect = 3.6f;
    internal static float Aspect => Screen.height > 0 && Screen.width > 0 ? (float)Screen.width / Screen.height : Native;
    internal static float HudAspect { get; private set; }
    internal static float MenuAspect { get; private set; }

    internal static float AspectOf(string choice)
    {
        var parts = choice.Split(':');
        return parts.Length == 2 && float.TryParse(parts[0], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var w) && float.TryParse(parts[1], out var h) && h > 0f ? w / h : 0f;
    }

    internal static void UiAspectChanged()
    {
        HudAspect = AspectOf(Plugin.HudAspect.Value);
        MenuAspect = AspectOf(Plugin.UiAspect.Value);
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
        var found = false;
        for (var i = sizes.Count - 1; i >= 0; i--)
        {
            if (sizes[i].width != width || sizes[i].height != height) continue;
            if (found) { sizes.RemoveAt(i); }
            found = true;
        }

        if (found)
        {
            Diagnostics.Info($"The game already lists the monitor size of {width}x{height}.");
            return;
        }
        sizes.Add(new Resolution { width = width, height = height, refreshRate = Screen.currentResolution.refreshRate });
        Diagnostics.Info($"Added {width}x{height} to the game's resolution list.");
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(VideoUtility), "set_Fullscreen")]
    public static void SetMode(ref FullScreenMode value)
    {
        if (value != FullScreenMode.ExclusiveFullScreen) return;
        value = FullScreenMode.FullScreenWindow;
        Diagnostics.Info("Changed the game's exclusive fullscreen request to borderless.");
    }

    // The game sets a 60 fps limit here as it starts, and again each time the title screen loads.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(LogoScreenManager), nameof(LogoScreenManager.SceneAwake))]
    public static void LogoScreenManager_SceneAwake()
    {
        Plugin.ApplyFrameRate();
        if (Screen.fullScreenMode == FullScreenMode.ExclusiveFullScreen)
        {
            Screen.fullScreenMode = FullScreenMode.FullScreenWindow;
            Diagnostics.Info("Changed exclusive fullscreen at startup to borderless.");
        }
        if (Plugin.MonitorResolutionSet.Value) return;

        // First run only: start on the monitor's own resolution. After that the saved choice is left alone.
        Screen.SetResolution(MonitorWidth, MonitorHeight, Screen.fullScreenMode);
        _confirmFrame = Time.frameCount + 5;
        Diagnostics.Info($"Requested {MonitorWidth}x{MonitorHeight} for the first run.");
    }

    internal static void CheckDisplay()
    {
        if (_confirmFrame != 0 && Time.frameCount >= _confirmFrame)
        {
            _confirmFrame = 0;
            Plugin.MonitorResolutionSet.Value = Screen.width == MonitorWidth && Screen.height == MonitorHeight;
            Diagnostics.Info($"Unity applied {Screen.width}x{Screen.height}. Monitor size confirmed: {Plugin.MonitorResolutionSet.Value}.");
        }

        if (Screen.width == _width && Screen.height == _height) return;
        _width = Screen.width;
        _height = Screen.height;
        if (_menu) { FitMenu(); }
        if (_mapSky) { FitMap(); }
        if (_arrival) { FitFlashes(); }
    }

    // The background is loaded separately. Fit it before the island is first drawn.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(KazeScenes.MapLevelScene), nameof(KazeScenes.MapLevelScene.EnableCameras))]
    public static void MapCameras(KazeScenes.MapLevelScene __instance, bool __0)
    {
        if (!__0) return;
        var arrival = __instance.transform.Find("View/Map/IslandParent/Island/IslandShake/Cutscenes/FirstTimeCutscene");
        if (_arrival != arrival)
        {
            Flashes.Clear();
            _arrival = arrival;
            _darkFlash = arrival ? arrival.Find("DarkFlash") : null;
        }
        if (_arrival) { FitFlashes(); }
        for (var world = 1; world <= 4; world++)
        {
            var sky = GameObject.Find($"BackGroundWorld0{world}(Clone)/Sky");
            if (!sky) continue;
            if (_mapSky != sky.transform)
            {
                _mapSky = sky.transform;
                _skyWidth = _mapSky.localScale.x;
            }
            FitMap();
            return;
        }
        Diagnostics.Info("The map camera was enabled without a world sky.");
    }

    private static void FitFlashes()
    {
        if (_darkFlash) { FitLayer(_darkFlash, "DarkFlash", Native, Flashes); }
        var flash = _arrival.Find("Flash");
        if (flash) { FitLayer(flash, "Flash", Native, Flashes); }
    }

    // MeteoroAnim writes the dark overlay's scale after Update.
    internal static void CheckFlash()
    {
        if (!_darkFlash || !_darkFlash.gameObject.activeInHierarchy) return;
        if (Flashes.TryGetValue(_darkFlash, out var last) && _darkFlash.localScale != last.Applied)
        {
            FitLayer(_darkFlash, "DarkFlash", Native, Flashes, false);
        }
    }

    private static void FitMap()
    {
        var scale = _mapSky.localScale;
        // SkyColor is rotated 90 degrees. Widen its parent so the two fog gradients follow it.
        scale.x = _skyWidth * Mathf.Max(1f, Aspect / Native);
        _mapSky.localScale = scale;
        foreach (var name in new[] { "Fog Left", "Fog Right", "Fog Left (1)", "Fog Right (1)" })
        {
            var fog = _mapSky.Find(name);
            if (fog) { fog.gameObject.SetActive(Aspect <= Native); }
        }
        Diagnostics.Info($"{_mapSky.parent.name} sky scale changed from {_skyWidth:F2} to {scale.x:F2}. Edge fog enabled: {Aspect <= Native}.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Vox.Utilities.DefaultParticleSystem), nameof(Vox.Utilities.DefaultParticleSystem.Play))]
    public static void RainCoverage(Vox.Utilities.DefaultParticleSystem __instance)
    {
        if (__instance.name != "Rain" || Aspect <= Native) return;
        var rain = __instance._particleSystemInstance;
        if (!rain) return;
        var scale = __instance.transform.localScale;
        scale.x = Aspect / Native;
        __instance.transform.localScale = scale;
        __instance.transform.rotation = Quaternion.identity;
        var main = rain.main;
        main.maxParticles = 10000;
        rain.emissionRate = 1000f;
        Diagnostics.Info($"Widened rain to {scale.x:F2} times the original width.");
    }

    // The game calls this to play the logos, and moves on to the title screen when they finish.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoScreenManager), nameof(LogoScreenManager.PlayLogoAnimation))]
    public static bool LogoScreenManager_PlayLogoAnimation(LogoScreenManager __instance)
    {
        Diagnostics.Info(Plugin.SkipSplashScreens.Value ? "Skipping the logos using the game's completion event." : "Playing the original logos.");
        if (!Plugin.SkipSplashScreens.Value) return true;

        __instance.AnimationEventChangeLevel();
        return false;
    }

    // The game's Expand scalers already keep the whole reference area visible.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        var canvas = __instance.GetComponent<Canvas>();
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return;
        if (__instance.name.Contains("sinai", StringComparison.OrdinalIgnoreCase) ||
            __instance.transform.root.name.StartsWith("UniverseLib", StringComparison.Ordinal)) return;

        // Keep the level's entry animation running while showing the terrain behind its two black strips.
        // Story artwork uses a separate canvas with the same name.
        if (canvas.name == "BlackBarsCanvas" && canvas.transform.parent?.name == "GameHUDManager")
        {
            canvas.enabled = false;
            Diagnostics.Info("Hid the level entry bars on the gameplay HUD.");
            return;
        }
        if (__instance.GetComponent<CanvasFit>()) return;
        Diagnostics.Once("canvas:" + canvas.name, $"Fitting the root canvas {canvas.name} at {__instance.referenceResolution}.");
        __instance.gameObject.AddComponent<CanvasFit>();
        var picture = __instance.transform.Find("Splash");
        if (!picture) { picture = __instance.transform.Find("Lanes/LanesBackground"); }
        if (picture && picture.GetComponent<Image>() && !picture.GetComponent<Artwork>())
        {
            picture.gameObject.AddComponent<Artwork>();
        }
    }

    // The diamond wipes animate a fixed set of columns. Scale only their dedicated
    // canvases to cover the window, leaving the loading icon on its separate canvas.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
    public static bool FitWipe(CanvasScaler __instance)
    {
        var canvas = __instance.m_Canvas;
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return true;
        if (canvas.name.Contains("sinai", StringComparison.OrdinalIgnoreCase) ||
            canvas.transform.root.name.StartsWith("UniverseLib", StringComparison.Ordinal)) return true;
        if (canvas.name != "DiamondTransitionView" && !canvas.transform.Find("Loading/TransitionCutscene")) return true;
        var reference = __instance.referenceResolution;
        if (reference.x <= 0 || reference.y <= 0) return true;
        var scale = Mathf.Max(Screen.width / reference.x, Screen.height / reference.y);
        __instance.SetScaleFactor(scale);
        __instance.SetReferencePixelsPerUnit(__instance.referencePixelsPerUnit);
        return false;
    }

    // The illustrated story uses fixed paintings and 16:9 fade sprites. A wider camera
    // exposes the edges of the next painting before the fade has finished.
    private static bool _storyCamera;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(AspectRatioEnforcer), nameof(AspectRatioEnforcer.EnforceCameraToAspect))]
    public static void CheckStoryCamera(AspectRatioEnforcer __instance)
    {
        _storyCamera = __instance.name == "Main Camera" &&
            __instance.transform.parent?.name.StartsWith("Cutscene_", StringComparison.Ordinal) == true;
        if (_storyCamera) { Diagnostics.Info($"Keeping the original story frame in {__instance.transform.parent.name}."); }
    }

    [HarmonyFinalizer]
    [HarmonyPatch(typeof(AspectRatioEnforcer), nameof(AspectRatioEnforcer.EnforceCameraToAspect))]
    public static void EndStoryCamera()
    {
        _storyCamera = false;
    }

    // Use the live window for the level, map and UI cameras.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(AspectRatioUtility), nameof(AspectRatioUtility.CalculateRectCamera))]
    public static void AspectRatioUtility_CalculateRectCamera(ref float p_cameraAspect, int p_screenWidth, int p_screenHeight)
    {
        if (!_storyCamera && p_screenWidth > 0 && p_screenHeight > 0)
        {
            p_cameraAspect = (float)p_screenWidth / p_screenHeight;
        }
    }

    // The title screen's sky is a 16:9 picture behind clouds that already run wider.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeScenes.MenuScene), nameof(KazeScenes.MenuScene.SceneStart))]
    public static void MenuScene_SceneStart(KazeScenes.MenuScene __instance)
    {
        Plugin.ApplyFrameRate();
        if (_menu != __instance.transform)
        {
            MenuLayers.Clear();
            _menu = __instance.transform;
        }
        FitMenu();
    }

    private static void FitMenu()
    {
        foreach (var name in new[] { "MenuBackground/Sky", "MenuBackground/SkyGlow", "MenuBackground/Clouds" })
        {
            var sky = _menu.Find(name);
            if (!sky)
            {
                Plugin.Logger.LogWarning($"Title screen: {name} not found.");
                continue;
            }

            FitLayer(sky, name, name.EndsWith("Clouds") ? CloudsAspect : Native, MenuLayers);
        }
        var camera = _menu.Find("Camera")?.GetComponent<Camera>();
        if (camera) { camera.orthographicSize = 25f * Mathf.Max(1f, Native / Aspect); }
    }

    private static void FitLayer(Transform layer, string name, float aspect, Dictionary<Transform, (Vector3 Original, Vector3 Applied)> layers, bool log = true)
    {
        var original = layer.localScale;
        if (layers.TryGetValue(layer, out var last))
        {
            if (original.x == last.Applied.x) { original.x = last.Original.x; }
            if (original.y == last.Applied.y) { original.y = last.Original.y; }
        }
        var scale = original;
        scale.x *= Mathf.Max(1f, Aspect / aspect);
        scale.y *= Mathf.Max(1f, Native / Aspect);
        layers[layer] = (original, scale);
        layer.localScale = scale;
        if (log) { Diagnostics.Info($"Layer {name} changed from {original} to {scale}."); }
    }

    // Levels are drawn at a small 16:9 size and stretched. Widen that size so more of the level shows at the sides.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PixelPerfectZoomController), nameof(PixelPerfectZoomController.Update))]
    public static void PixelPerfectZoomController_Update(PixelPerfectZoomController __instance)
    {
        var cam = __instance._camera;
        if (!cam) return;
        var aspect = Aspect;
        var oldWidth = cam.m_RefResolutionX;
        var oldHeight = cam.m_RefResolutionY;
        if (aspect > Native)
        {
            cam.m_RefResolutionX = 2 * Mathf.RoundToInt(cam.m_RefResolutionY * aspect / 2f);
        }
        else if (aspect < Native && aspect > 0f)
        {
            cam.m_RefResolutionY = 2 * Mathf.RoundToInt(cam.m_RefResolutionX / aspect / 2f);
        }
        if (cam.m_RefResolutionX != _lastX || cam.m_RefResolutionY != _lastY)
        {
            _lastX = cam.m_RefResolutionX;
            _lastY = cam.m_RefResolutionY;
            Diagnostics.Info($"Pixel camera {cam.name} uses {_lastX}x{_lastY} from {oldWidth}x{oldHeight} at {Screen.width}x{Screen.height}.");
        }
    }
    private static int _lastX, _lastY;

    // The game works out what is on screen from fixed 16:9 numbers. Enemies and pickups wake up from this.
    private static int _boundsWidth, _boundsHeight;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CalculateCameraBounds))]
    public static void InvalidateBounds(CameraManager __instance)
    {
        // The game skips the calculation if neither the camera position nor zoom changed.
        if (_boundsWidth == Screen.width && _boundsHeight == Screen.height) return;
        _boundsWidth = Screen.width;
        _boundsHeight = Screen.height;
        __instance._lastCalculatedZoom = -1f;
        Diagnostics.Info($"Recalculating visible level bounds at {_boundsWidth}x{_boundsHeight}.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.CalculateCameraBounds))]
    public static void CameraManager_CalculateCameraBounds(CameraManager __instance)
    {
        var rect = __instance._calculatedRect;
        var aspect = Aspect;
        var width = aspect > Native ? rect.height * aspect : rect.width;
        var height = aspect < Native && aspect > 0f ? rect.width / aspect : rect.height;
        rect.y = rect.center.y - height / 2f;
        rect.height = height;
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
        if (data == null || Aspect <= Native) return;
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
