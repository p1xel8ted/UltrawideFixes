namespace REPLACED;

[Harmony]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    // The game looks after itself up to about 21:9. The UI changes only come in above that.
    private const float GameMaxAspect = 21f / 9f;

    private const string HudCanvas = "ScreenSpaceCanvas";
    private const string UiBox = "UWContainer";
    private static readonly string[] MenuCanvases = ["MainMenuCanvas", "NewSettingsMenu"];

    private static AspectRatioFitter _hudBox;
    private static bool _loggedPauseFix;
    private static bool _loggedPhysicalRestore;
    private static bool _loggedResolutionAdd;

#if DEBUG
    // Test builds can pretend the monitor is another size, to show the resolution list gains one it lacks.
    internal static int TestWidth;
    internal static int TestHeight;
    private static int MonitorWidth => TestWidth > 0 ? TestWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestHeight > 0 ? TestHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    private static float ScreenAspect => Screen.width / (float)Screen.height;
    private static bool WiderThanGame => ScreenAspect > GameMaxAspect;

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    private static float UiAspect()
    {
        if (Plugin.UiAspect.Value == "Auto") return ScreenAspect;

        return Mathf.Clamp(AspectOf(Plugin.UiAspect.Value), NativeAspect, ScreenAspect);
    }

    // The game shows health and save notices before the menu, and its licence agreement when that
    // needs accepting. Only the notices are dropped.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UIGameIntroScreen), nameof(UIGameIntroScreen.Start))]
    public static void UIGameIntroScreen_Start(UIGameIntroScreen __instance)
    {
        if (!Plugin.SkipIntro.Value || __instance.shownScreens == null) return;

        var kept = __instance.shownScreens.Where(screen => screen != null && screen.EULA).ToArray();
        Plugin.Logger.LogInfo($"Intro: {__instance.shownScreens.Length - kept.Length} notice(s) skipped, {kept.Length} kept.");
        __instance.shownScreens = new Il2CppReferenceArray<UIGameIntroScreen.ScreenInfo>(kept);
    }

    // The first time the fix runs, switch the game to the monitor's own resolution through its own settings.
    internal static void UseMonitorResolution()
    {
        if (Plugin.MonitorResolutionSet.Value) return;

        var state = GlobalState.Instance;
        if (state == null || state.Visuals == null) return;

        Plugin.MonitorResolutionSet.Value = true;
        var visuals = state.Visuals;
        if (visuals.ResolutionWidth == MonitorWidth && visuals.ResolutionHeight == MonitorHeight) return;

        Plugin.Logger.LogInfo($"First run: switching from {visuals.ResolutionWidth}x{visuals.ResolutionHeight} to the monitor's {MonitorWidth}x{MonitorHeight}.");
        visuals.ResolutionWidth = MonitorWidth;
        visuals.ResolutionHeight = MonitorHeight;
        state.ApplyAndSave();
    }

    // The game builds its resolution option from this list, which can miss the monitor's own size.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Screen), "get_resolutions")]
    public static void Screen_get_resolutions(ref Il2CppStructArray<Resolution> __result)
    {
        if (__result == null) return;

        foreach (var size in __result)
        {
            if (size.width == MonitorWidth && size.height == MonitorHeight) return;
        }

        var longer = new Il2CppStructArray<Resolution>(__result.Length + 1);
        for (var i = 0; i < __result.Length; i++)
        {
            longer[i] = __result[i];
        }

        longer[__result.Length] = new Resolution { width = MonitorWidth, height = MonitorHeight, refreshRateRatio = Screen.currentResolution.refreshRateRatio };
        __result = longer;

        if (_loggedResolutionAdd) return;
        _loggedResolutionAdd = true;
        Plugin.Logger.LogInfo($"Added {MonitorWidth}x{MonitorHeight} to the resolution list.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIPauseMenu), nameof(UIPauseMenu.Start))]
    public static void UIPauseMenu_Start(UIPauseMenu __instance)
    {
        if (!WiderThanGame) return;

        if (!_loggedPauseFix)
        {
            _loggedPauseFix = true;
            Plugin.Logger.LogInfo("Pause menu kept 16:9, its background stretched to the screen.");
        }

        // FitInParent holds both width and height inside the screen, so nothing in the menu can spill out.
        var fitter = AddOnce<AspectRatioFitter>(__instance.gameObject);
        fitter.aspectMode = AspectRatioFitter.AspectMode.FitInParent;
        fitter.aspectRatio = NativeAspect;

        // The darkening behind the menu still has to cover the whole screen.
        var background = FindDeepChild(__instance.transform, "Background");
        if (!background) return;

        var backgroundFitter = AddOnce<AspectRatioFitter>(background.gameObject);
        backgroundFitter.aspectMode = AspectRatioFitter.AspectMode.HeightControlsWidth;
        backgroundFitter.aspectRatio = ScreenAspect;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (!WiderThanGame) return;

        // Expand scales the UI by whichever of width and height is tighter, so it never overflows.
        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize && __instance.screenMatchMode != CanvasScaler.ScreenMatchMode.Expand)
        {
            __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.Expand;
        }

        var canvas = __instance.GetComponent<Canvas>();
        if (!canvas) return;

        var name = __instance.name;
        if (MenuCanvases.Contains(name))
        {
            BoxCanvas(canvas).aspectRatio = NativeAspect;

            WidenPageDarkening(canvas.transform.Find(UiBox));
        }
        else if (name == HudCanvas)
        {
            _hudBox = BoxCanvas(canvas);
            RefreshHud();
        }
    }

    // Menu pages such as the difficulty choice and Chapter Select darken the screen with a picture only
    // a little wider than the menu, so it stopped short of the screen edges.
    private static void WidenPageDarkening(Transform box)
    {
        var widened = 0;
        for (var i = 0; i < box.childCount; i++)
        {
            var dim = box.GetChild(i).Find("Image");
            if (!dim || !dim.GetComponent<Image>()) continue;

            var rect = dim.GetComponent<RectTransform>();
            if (rect.anchorMin != Vector2.zero || rect.anchorMax != Vector2.one) continue;

            var fitter = AddOnce<AspectRatioFitter>(dim.gameObject);
            fitter.aspectMode = AspectRatioFitter.AspectMode.HeightControlsWidth;
            fitter.aspectRatio = ScreenAspect;
            widened++;
        }

        Plugin.Logger.LogInfo($"Menu page darkening widened on {widened} page(s) of {box.parent.name}.");
    }

    internal static void RefreshHud()
    {
        if (!_hudBox) return;

        _hudBox.aspectRatio = UiAspect();
        Plugin.Logger.LogInfo($"HUD aspect set to {_hudBox.aspectRatio:F3}.");
    }

    // Puts everything on a canvas inside one box in the middle of the screen, whose shape can then be set.
    private static AspectRatioFitter BoxCanvas(Canvas canvas)
    {
        var existing = canvas.transform.Find(UiBox);
        if (existing) return existing.GetComponent<AspectRatioFitter>();

        var box = new GameObject(UiBox);
        box.transform.SetParent(canvas.transform, false);

        var rect = AddOnce<RectTransform>(box);
        rect.anchorMin = Vector2.zero;
        rect.anchorMax = Vector2.one;
        rect.sizeDelta = Vector2.zero;
        rect.anchoredPosition = Vector2.zero;

        var fitter = AddOnce<AspectRatioFitter>(box);
        fitter.aspectMode = AspectRatioFitter.AspectMode.FitInParent;
        fitter.aspectRatio = NativeAspect;

        var children = new List<Transform>();
        for (var i = 0; i < canvas.transform.childCount; i++)
        {
            var child = canvas.transform.GetChild(i);
            if (child.gameObject != box)
            {
                children.Add(child);
            }
        }

        foreach (var child in children)
        {
            child.SetParent(rect, false);
        }

        return fitter;
    }

    private static T AddOnce<T>(GameObject go) where T : Component
    {
        return go.GetComponent<T>() ?? go.AddComponent<T>();
    }

    private static Transform FindDeepChild(Transform parent, string name)
    {
        for (var i = 0; i < parent.childCount; i++)
        {
            var child = parent.GetChild(i);
            if (child.name == name) return child;

            var result = FindDeepChild(child, name);
            if (result) return result;
        }

        return null;
    }

    // Vertical gate fit keeps the picture's height and adds to the sides on a wider screen.
    internal static void SetGateFit()
    {
        if (ScreenAspect <= NativeAspect) return;

        foreach (var camera in Camera.allCameras)
        {
            if (!camera.name.Contains("ui", StringComparison.OrdinalIgnoreCase))
            {
                camera.gateFit = Camera.GateFitMode.Vertical;
            }
        }
    }

    private static void PollFovKeys()
    {
        if (Input.GetKeyDown(Plugin.FovIncreaseKey.Value))
        {
            Plugin.FovMultiplier.Value = Mathf.Clamp(Plugin.FovMultiplier.Value + Plugin.FovStep, 0.3f, 1.5f);
        }
        else if (Input.GetKeyDown(Plugin.FovDecreaseKey.Value))
        {
            Plugin.FovMultiplier.Value = Mathf.Clamp(Plugin.FovMultiplier.Value - Plugin.FovStep, 0.3f, 1.5f);
        }
        else if (Input.GetKeyDown(Plugin.FovResetKey.Value))
        {
            Plugin.FovMultiplier.Value = 1f;
        }
    }

    // The game hands its camera settings to the real camera here every frame. Cutscene cameras can switch
    // the main camera out of physical mode, which narrows the view on a wide screen and stays that way.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CinemachineBrain), nameof(CinemachineBrain.LateUpdate))]
    public static void CinemachineBrain_LateUpdate(CinemachineBrain __instance)
    {
        var camera = __instance.m_OutputCamera;
        if (!camera || camera.name != "Main Camera") return;

        PollFovKeys();

        var multiplier = Plugin.FovMultiplier.Value;
        if (Mathf.Abs(multiplier - 1f) > 0.001f)
        {
            camera.fieldOfView *= multiplier;
        }

        if (ScreenAspect <= NativeAspect) return;

        var wasPhysical = camera.usePhysicalProperties;
        camera.usePhysicalProperties = true;
        camera.gateFit = Camera.GateFitMode.Vertical;

        if (!wasPhysical && !_loggedPhysicalRestore)
        {
            _loggedPhysicalRestore = true;
            Plugin.Logger.LogInfo("Main camera put back into physical mode after a cutscene switched it off.");
        }
    }

    // Anything else that tries to switch the main camera out of physical mode is refused too.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Camera), "set_usePhysicalProperties")]
    public static void Camera_set_usePhysicalProperties(Camera __instance, ref bool value)
    {
        if (!__instance || __instance.name != "Main Camera") return;

        value = true;
    }
}
