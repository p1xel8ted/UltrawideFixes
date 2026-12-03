namespace TerraMemoriaUltraWide;

[HarmonyPatch]
public static class Patches
{
    private static readonly Il2CppSystem.Type VignetteType = Il2CppType.Of<Vignette>();
    private static readonly Il2CppSystem.Type DepthOfFieldType = Il2CppType.Of<DepthOfField>();
    private static readonly Il2CppSystem.Type ChromaticAberrationType = Il2CppType.Of<ChromaticAberration>();

    private const ArckhaniaLocalPreferences.GraphicsQualityLevel Ultra = (ArckhaniaLocalPreferences.GraphicsQualityLevel)3;

#if DEBUG
    // Test runs can pretend the monitor is another size (BepInEx\uw-autostart.txt holding "monitor 5120x1440").
    internal static int TestMonitorWidth;
    internal static int TestMonitorHeight;

    private static int MonitorWidth => TestMonitorWidth > 0 ? TestMonitorWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestMonitorHeight > 0 ? TestMonitorHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    private static bool _resolutionAddLogged;

    // The game builds its resolution option from Unity's list and checks a saved choice against the
    // same list, so the monitor's own size is added there. It goes on the end, and is left off if
    // the list already has it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Screen), "get_resolutions")]
    public static void Screen_Resolutions(ref Il2CppStructArray<Resolution> __result)
    {
        if (__result == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        for (var i = 0; i < __result.Length; i++)
        {
            if (__result[i].width == width && __result[i].height == height) return;
        }

        var list = new Il2CppStructArray<Resolution>(__result.Length + 1);
        for (var i = 0; i < __result.Length; i++)
        {
            list[i] = __result[i];
        }

        list[__result.Length] = new Resolution { width = width, height = height, refreshRateRatio = Screen.currentResolution.refreshRateRatio };
        __result = list;

        if (_resolutionAddLogged) return;

        _resolutionAddLogged = true;
        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    // True while the player's pick in the options menu is being applied.
    internal static bool ChoosingQuality { get; private set; }

    private static readonly string[] WorldCanvases = ["RegularBubblesCanvas", "OverlayBubblesCanvas", "InteractionBubblePool"];
    private static readonly List<MainBlurredBackground> BlurredBackgrounds = [];
    private static readonly Dictionary<int, float> GameMatchValues = new();
    private static CameraRationizerManager _ratios;
    private static WorldMapMenuManager _mapMenu;
    private static float _gameWidestRatio;
    private static bool _logoSkipped;
    private static bool _logosHidden;

    // The game boxes the picture on anything wider than the widest ratio it is given here (about 20:11).
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraRationizerManager), nameof(CameraRationizerManager.Init))]
    public static void CameraRationizerManager_Init(CameraRationizerManager __instance, float maxAuthorizedRatio)
    {
        _ratios = __instance;
        _gameWidestRatio = maxAuthorizedRatio;
        __instance._maxAuthorizedRatio = float.MaxValue;
        Plugin.Logger.LogInfo($"The game's widest ratio was {maxAuthorizedRatio:F3}, limit removed.");
    }

    // Every menu and HUD canvas sits in a box the game sizes here. With the limit gone that box is the
    // whole screen, so keep the UI the size the game would have drawn it and make the box as wide as UI Aspect.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RestrictedRatioCanvas), nameof(RestrictedRatioCanvas.Refresh))]
    public static void RestrictedRatioCanvas_Refresh(RestrictedRatioCanvas __instance)
    {
        var screen = Screen.width / (float)Screen.height;
        if (_gameWidestRatio <= 0f) return;

        var box = __instance._root;
        if (!box) return;

        // Wider than the game allows, the UI is sized by screen height so it stays as big as the game drew it
        // at its widest. Narrower than that, the canvas gets back whatever the game had.
        var scaler = __instance._hasCanvasScaler ? __instance._canvasScaler : null;
        if (scaler)
        {
            if (!GameMatchValues.TryGetValue(scaler.GetInstanceID(), out var gameMatch))
            {
                gameMatch = scaler.matchWidthOrHeight;
                GameMatchValues.Add(scaler.GetInstanceID(), gameMatch);
            }

            scaler.matchWidthOrHeight = screen > _gameWidestRatio ? 1f : gameMatch;
        }

        if (screen <= _gameWidestRatio) return;

        var uiAspect = UiAspect(screen);
        var side = (1f - uiAspect / screen) / 2f;

        // The box cuts off anything outside it, so the map keeps a full-width box and only its buttons move in.
        // Speech bubbles and interaction prompts sit over things in the world, so they need the whole screen too.
        var isMap = _mapMenu && __instance.gameObject == _mapMenu.gameObject;
        var boxSide = isMap || WorldCanvases.Contains(__instance.name) ? 0f : side;
        box.anchorMin = new Vector2(boxSide, 0f);
        box.anchorMax = new Vector2(1f - boxSide, 1f);

        if (isMap)
        {
            MoveToUiEdge(_mapMenu._zoomIndicator, side);
            MoveToUiEdge(_mapMenu._backIndicator ? _mapMenu._backIndicator.transform.TryCast<RectTransform>() : null, side);
        }
#if DEBUG
        Plugin.Logger.LogInfo($"UI box {__instance.name}: {box.anchorMin.x:F3} to {box.anchorMax.x:F3}, {box.rect.width:F0}x{box.rect.height:F0}, {(scaler ? $"reference {scaler.referenceResolution}, match {scaler.screenMatchMode}/{scaler.matchWidthOrHeight}" : "no scaler")}");
#endif
        WidenBlurredBackgrounds();
    }

    // The in-game menu puts a blurred copy of the game behind itself.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainBlurredBackground), nameof(MainBlurredBackground.Awake))]
    public static void MainBlurredBackground_Awake(MainBlurredBackground __instance)
    {
        BlurredBackgrounds.Add(__instance);
#if DEBUG
        var r = __instance.transform.Cast<RectTransform>();
        Plugin.Logger.LogInfo($"Blurred background on {__instance.transform.parent?.name}: anchors {r.anchorMin.x:F2} to {r.anchorMax.x:F2}, image {(__instance._blurredBackground ? __instance._blurredBackground.name : "missing")}");
#endif
        WidenBlurredBackgrounds();
    }

    // Stretches the blur past both sides of the UI box so it covers the whole screen at any UI Aspect.
    private static void WidenBlurredBackgrounds()
    {
        var past = 0f;
        var screen = Screen.width / (float)Screen.height;
        if (_gameWidestRatio > 0f && screen > _gameWidestRatio)
        {
            var box = UiAspect(screen) / screen;
            past = (1f - box) / (2f * box);
        }

        BlurredBackgrounds.RemoveAll(b => !b);
        foreach (var background in BlurredBackgrounds)
        {
            var area = background.transform.TryCast<RectTransform>();
            if (area == null) continue;

            area.anchorMin = new Vector2(-past, area.anchorMin.y);
            area.anchorMax = new Vector2(1f + past, area.anchorMax.y);

            // The UI box cuts off everything outside it unless the image opts out.
            var image = background._blurredBackground;
            if (image)
            {
                image.maskable = false;
            }
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(WorldMapMenuManager), nameof(WorldMapMenuManager.Awake))]
    public static void WorldMapMenuManager_Awake(WorldMapMenuManager __instance)
    {
        _mapMenu = __instance;
    }

    // The map's buttons hang off the right edge of the screen. Pulls one in to the right edge of the UI area.
    private static void MoveToUiEdge(RectTransform button, float side)
    {
        if (!button)
        {
            Plugin.Logger.LogWarning("A map button is missing, the map screen layout may have changed.");
            return;
        }

        button.anchorMin = new Vector2(1f - side, button.anchorMin.y);
        button.anchorMax = new Vector2(1f - side, button.anchorMax.y);
#if DEBUG
        Plugin.Logger.LogInfo($"Map button {button.name} anchored at {button.anchorMin.x:F3}.");
#endif
    }

    // Makes the game size its UI boxes again on the next frame.
    internal static void RefreshUi()
    {
        if (!_ratios) return;
        _ratios._isDirty = true;
    }

    private static float UiAspect(float screen)
    {
        if (Plugin.UiAspect.Value == "Auto") return screen;

        return Mathf.Min(AspectOf(Plugin.UiAspect.Value), screen);
    }

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    // The game's Graphics Quality option lists Low, Medium and High. The patches below add Ultra to it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.GetChoices))]
    public static void OptionsGraphicsQualityElement_GetChoices(ref Il2CppStructArray<ArckhaniaLocalPreferences.GraphicsQualityLevel> __result)
    {
        if (__result == null) return;

        var choices = new Il2CppStructArray<ArckhaniaLocalPreferences.GraphicsQualityLevel>(__result.Length + 1);
        for (var i = 0; i < __result.Length; i++)
        {
            choices[i] = __result[i];
        }

        choices[__result.Length] = Ultra;
        __result = choices;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.GetCurrentValueAfterRefresh))]
    public static void OptionsGraphicsQualityElement_GetCurrentValueAfterRefresh(ref ArckhaniaLocalPreferences.GraphicsQualityLevel __result)
    {
        if (Plugin.IsUltraQuality())
        {
            __result = Ultra;
        }
    }

    // The game has no name for Ultra and stops with an error if asked for one, so it is shown High and the text is swapped after.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.UpdateString))]
    public static void OptionsGraphicsQualityElement_UpdateString_Prefix(ref ArckhaniaLocalPreferences.GraphicsQualityLevel choice, out bool __state)
    {
        __state = choice == Ultra;
        if (__state)
        {
            choice = ArckhaniaLocalPreferences.GraphicsQualityLevel.High;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.UpdateString))]
    public static void OptionsGraphicsQualityElement_UpdateString_Postfix(LocalizedTextMeshProUGUI textHolder, bool __state)
    {
        if (__state && textHolder)
        {
            textHolder.LinkRawText("Ultra");
        }
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.Apply))]
    public static void OptionsGraphicsQualityElement_Apply_Prefix()
    {
        ChoosingQuality = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsGraphicsQualityElement), nameof(OptionsGraphicsQualityElement.Apply))]
    public static void OptionsGraphicsQualityElement_Apply_Postfix()
    {
        ChoosingQuality = false;
    }

    // The game stops with an error on a quality it doesn't know, so Ultra is handed over as High
    // and the extras go on once the game has applied that.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SavesManager), nameof(SavesManager.ApplyGraphicsQualityToDisplay))]
    public static void SavesManager_ApplyGraphicsQualityToDisplay_Prefix()
    {
        var preferences = SavesManager.ArckhaniaSaves?.LocalPreferences;
        if (preferences == null) return;

        var pickedUltra = preferences.GraphicsQuality == Ultra;
        if (pickedUltra)
        {
            preferences.GraphicsQuality = ArckhaniaLocalPreferences.GraphicsQualityLevel.High;
        }

        if (ChoosingQuality)
        {
            Plugin.UltraQuality.Value = pickedUltra;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SavesManager), nameof(SavesManager.ApplyGraphicsQualityToDisplay))]
    public static void SavesManager_ApplyGraphicsQualityToDisplay_Postfix()
    {
        Plugin.ApplyUltraQuality();
        Plugin.Logger.LogInfo($"Graphics quality level {QualitySettings.GetQualityLevel()} applied, Ultra {(Plugin.IsUltraQuality() ? "on" : "off")}.");
#if DEBUG
        var pipeline = GraphicsSettings.currentRenderPipeline?.TryCast<UniversalRenderPipelineAsset>();
        if (pipeline != null)
        {
            Plugin.Logger.LogInfo($"Renderer settings {pipeline.name}: render scale {pipeline.renderScale}, MSAA {pipeline.msaaSampleCount}, shadow distance {pipeline.shadowDistance}, shadow map {pipeline.mainLightShadowmapResolution}, cascades {pipeline.shadowCascadeCount}, extra lights {pipeline.maxAdditionalLightsCount}, HDR {pipeline.supportsHDR}, soft shadows {pipeline.supportsSoftShadows}");
        }
#endif
    }

    // Lets the player see the game behind the menu while they try the quality choices.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsElement), nameof(OptionsElement.Focus))]
    public static void OptionsElement_Focus(OptionsElement __instance)
    {
        if (__instance.TryCast<OptionsGraphicsQualityElement>() == null) return;
        ShowBlurredBackgrounds(false);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsElement), nameof(OptionsElement.Unfocus))]
    public static void OptionsElement_Unfocus(OptionsElement __instance)
    {
        if (__instance.TryCast<OptionsGraphicsQualityElement>() == null) return;
        ShowBlurredBackgrounds(true);
    }

    // In case the menu was closed while the cursor was still on the quality line.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainMenuUIManager), nameof(MainMenuUIManager.Open))]
    public static void MainMenuUIManager_Open()
    {
        ShowBlurredBackgrounds(true);
    }

    private static void ShowBlurredBackgrounds(bool show)
    {
        BlurredBackgrounds.RemoveAll(b => !b);
        foreach (var background in BlurredBackgrounds)
        {
            var image = background._blurredBackground;
            if (image)
            {
                image.enabled = show;
            }
        }
#if DEBUG
        Plugin.Logger.LogInfo($"Menu blur {(show ? "shown" : "hidden")} on {BlurredBackgrounds.Count} background(s).");
#endif
    }

    // The start screen's camera clears to blue, which the game's own bars used to cover.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(StartScreenUIManager), nameof(StartScreenUIManager.Start))]
    public static void StartScreenUIManager_Start()
    {
        var camera = Camera.main;
        if (!camera)
        {
            Plugin.Logger.LogWarning("No camera on the start screen, its background stays as the game set it.");
            return;
        }

        camera.backgroundColor = Color.black;
        Plugin.Logger.LogInfo($"Start screen camera background is now {camera.backgroundColor}.");
    }

    // The game lets the player skip the logo animation with a button press. Do that for them, once.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(LaMoutardeSplashScreenManager), nameof(LaMoutardeSplashScreenManager.Update))]
    public static void LaMoutardeSplashScreenManager_Update(LaMoutardeSplashScreenManager __instance)
    {
        if (_logoSkipped || !Plugin.SkipSplashScreens.Value) return;

        // The game still has to load its data here, which takes a couple of seconds. Show only the
        // loading icon on black while it does, not the logo artwork.
        if (!_logosHidden)
        {
            _logosHidden = true;
            var loadingIcon = __instance._loadingIconContainer ? __instance._loadingIconContainer.transform : null;
            foreach (var graphic in __instance.GetComponentsInChildren<Graphic>(true))
            {
                if (loadingIcon && graphic.transform.IsChildOf(loadingIcon)) continue;
                graphic.enabled = false;
            }

            var camera = Camera.main;
            if (camera)
            {
                camera.backgroundColor = Color.black;
            }
        }

        var logos = __instance._logoAppearScript;
        if (TransitionerManager.IsInTransition || logos == null) return;

        // The marker sits just after the logo animation. This says no until the animation is under way, so keep asking.
        if (!logos.SkipToMarker("LogoAppear")) return;

        _logoSkipped = true;
        Plugin.Logger.LogInfo($"Skipped the logos at {Time.realtimeSinceStartup:F1}s.");
    }

    // Cinemachine sets the camera's field of view from scratch every frame, so adding here never builds up.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CinemachineBrain), nameof(CinemachineBrain.ProcessActiveCamera))]
    public static void CinemachineBrain_ProcessActiveCamera(CinemachineBrain __instance)
    {
        if (Plugin.ExtraFieldOfView == 0) return;

        var camera = __instance.OutputCamera;
        if (!camera || camera.orthographic) return;

        camera.fieldOfView += Plugin.ExtraFieldOfView;
    }

    // The blended effect values for the frame are ready once this returns, and the renderer reads them from there.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.Update), typeof(VolumeStack), typeof(Transform), typeof(LayerMask))]
    public static void VolumeManager_Update(VolumeStack stack)
    {
        Plugin.ApplyRenderScaleWhenSettled();

        if (Plugin.Vignette && Plugin.DepthOfField && Plugin.ChromaticAberration) return;
        if (stack == null) return;

        if (!Plugin.Vignette)
        {
            var vignette = stack.GetComponent(VignetteType)?.TryCast<Vignette>();
            if (vignette != null)
            {
                vignette.intensity.value = 0f;
            }
        }

        if (!Plugin.DepthOfField)
        {
            var depthOfField = stack.GetComponent(DepthOfFieldType)?.TryCast<DepthOfField>();
            if (depthOfField != null)
            {
                depthOfField.mode.value = DepthOfFieldMode.Off;
            }
        }

        if (!Plugin.ChromaticAberration)
        {
            var chromaticAberration = stack.GetComponent(ChromaticAberrationType)?.TryCast<ChromaticAberration>();
            if (chromaticAberration != null)
            {
                chromaticAberration.intensity.value = 0f;
            }
        }
    }

#if DEBUG
    // The game puts its saved resolution back during startup, so the test size goes on after it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SavesManager), nameof(SavesManager.ApplyResolutionToDisplay))]
    public static void SavesManager_ApplyResolutionToDisplay()
    {
        Screen.SetResolution(Plugin.TestWidth, Plugin.TestHeight, FullScreenMode.Windowed);
        Plugin.Logger.LogInfo($"Test size {Plugin.TestWidth}x{Plugin.TestHeight} set.");
    }
#endif
}
