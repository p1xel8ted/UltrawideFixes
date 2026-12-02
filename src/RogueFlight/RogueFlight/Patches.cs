namespace RogueFlight;

[HarmonyPatch]
public static class Patches
{
    private const float GameAspect = 16f / 9f;

    // HUD parts closer to the middle than this stay where they are (the HUD is 800 wide at 16:9).
    private const float HudMiddle = 100f;

    // The HUD's width at 16:9, and how wide a part must be to count as one of its full-width strips.
    private const float GameHudWidth = 800f;
    private const float HudStrip = 600f;

    // The pause menu, level complete and title screens only cover a 16:9 area.
    private static readonly string[] BarredCanvases = ["GameMenu/Menu", "GameMenu/LevelComplete", "TitleScreen/Canvas"];

    private static readonly List<CanvasScaler> Scalers = [];
    private static readonly Dictionary<int, (Vector2 Reference, float Match)> GameScalerValues = new();
    private static readonly List<RectTransform> Huds = [];
    private static readonly Dictionary<int, (float Min, float Max, float X, float Width)> GameHudPlaces = new();
    private static GameObject _bars;
    private static readonly HashSet<int> BarredCanvasesOpen = [];
    private static bool _firstRunCheck;
    private static float _screenAspect;

    private static float ScreenAspect()
    {
#if DEBUG
        return Plugin.TestWidth / (float)Plugin.TestHeight;
#else
        return _screenAspect > 0f ? _screenAspect : Screen.width / (float)Screen.height;
#endif
    }

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return parts.Length == 2 && float.TryParse(parts[0], NumberStyles.Float, CultureInfo.InvariantCulture, out var w) && float.TryParse(parts[1], NumberStyles.Float, CultureInfo.InvariantCulture, out var h) && h > 0f ? w / h : float.MaxValue;
    }

    // Called after a scene loads and when the UI Aspect setting changes.
    internal static void RefreshUi()
    {
        _screenAspect = Screen.width / (float)Screen.height;
        ApplyToAll();
    }

    private static void ApplyToAll()
    {
        Scalers.RemoveAll(scaler => !scaler);
        Huds.RemoveAll(hud => !hud);

        foreach (var scaler in Scalers)
        {
            ScaleCanvas(scaler);
        }

        foreach (var hud in Huds)
        {
            SpreadHud(hud);
        }

        PlaceBars();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;
        if (__instance.name.Contains("sinai", StringComparison.OrdinalIgnoreCase)) return;

        if (!Scalers.Contains(__instance))
        {
            Scalers.Add(__instance);
        }

        ScaleCanvas(__instance);

        var hud = __instance.transform.Find("HUD")?.TryCast<RectTransform>();
        if (hud && !Huds.Contains(hud))
        {
            Huds.Add(hud);
            SpreadHud(hud);
        }

        if (BarredCanvases.Contains(PathOf(__instance.transform)))
        {
            BarredCanvasesOpen.Add(__instance.GetInstanceID());
            PlaceBars();
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnDisable))]
    public static void CanvasScaler_OnDisable(CanvasScaler __instance)
    {
        if (!BarredCanvases.Contains(PathOf(__instance.transform))) return;

        BarredCanvasesOpen.Remove(__instance.GetInstanceID());
        PlaceBars();
    }

    // The game sizes its UI from the screen's width, so on a wide screen everything is too big and
    // the top and bottom are cut off. Size it from the height instead, as it would be at 16:9.
    private static void ScaleCanvas(CanvasScaler scaler)
    {
        var id = scaler.GetInstanceID();
        if (!GameScalerValues.TryGetValue(id, out var game))
        {
            game = (scaler.referenceResolution, scaler.matchWidthOrHeight);
            GameScalerValues[id] = game;
        }

        if (ScreenAspect() > GameAspect + 0.01f)
        {
            scaler.referenceResolution = new Vector2(game.Reference.x, game.Reference.x / GameAspect);
            scaler.matchWidthOrHeight = 1f;
        }
        else
        {
            scaler.referenceResolution = game.Reference;
            scaler.matchWidthOrHeight = game.Match;
        }
    }

    // The HUD's artwork is one 16:9 picture stretched over the HUD, with every other part placed
    // a fixed distance from the middle to line up with it. So the HUD is made as wide as the
    // chosen UI Aspect, which stretches the picture, and the parts are moved out to match.
    private static void SpreadHud(RectTransform hud)
    {
        var screen = ScreenAspect();
        var stretch = Mathf.Max(1f, Mathf.Min(AspectOf(Plugin.UiAspect.Value), screen) / GameAspect);
        var moved = new List<string>();

        var id = hud.GetInstanceID();
        if (!GameHudPlaces.TryGetValue(id, out var game))
        {
            game = (hud.anchorMin.x, hud.anchorMax.x, hud.anchoredPosition.x, GameHudWidth);
            GameHudPlaces[id] = game;
        }

        if (screen > GameAspect + 0.01f)
        {
            var half = GameAspect * stretch / screen / 2f;
            hud.anchorMin = new Vector2(0.5f - half, hud.anchorMin.y);
            hud.anchorMax = new Vector2(0.5f + half, hud.anchorMax.y);
        }
        else
        {
            hud.anchorMin = new Vector2(game.Min, hud.anchorMin.y);
            hud.anchorMax = new Vector2(game.Max, hud.anchorMax.y);
        }

        for (var i = 0; i < hud.childCount; i++)
        {
            Spread(hud.GetChild(i).TryCast<RectTransform>(), 0f, GameHudWidth, GameHudWidth * stretch, true, stretch, moved);
        }

        Plugin.Logger.LogInfo($"HUD {PathOf(hud)}: {Plugin.UiAspect.Value} on a {screen:F2} screen, stretch {stretch:F2}, anchors {hud.anchorMin.x:F3} to {hud.anchorMax.x:F3}, {moved.Count} parts placed: {string.Join(", ", moved)}");
        if (moved.Count == 0)
        {
            Plugin.Logger.LogWarning("The HUD had no parts to move, UI Aspect will only stretch its artwork.");
        }
    }

    // Moves a part outwards by how far it sits from the middle. A part that gets moved takes
    // everything inside it along, so only parts near the middle are looked into further.
    // Offsets and game widths are in the game's own 800-wide layout.
    private static void Spread(RectTransform rect, float parentOffset, float parentGameWidth, float parentWidth, bool topLevel, float stretch, List<string> moved)
    {
        if (!rect) return;

        var id = rect.GetInstanceID();
        if (!GameHudPlaces.TryGetValue(id, out var game))
        {
            var across = rect.anchorMax.x - rect.anchorMin.x;
            game = (rect.anchorMin.x, rect.anchorMax.x, rect.anchoredPosition.x, across * parentGameWidth + rect.sizeDelta.x);
            GameHudPlaces[id] = game;
        }

        var fixedWidth = Mathf.Approximately(game.Min, game.Max);
        var offset = parentOffset + ((game.Min + game.Max) / 2f - 0.5f) * parentGameWidth + game.X;
        if (Mathf.Abs(offset) < HudMiddle)
        {
            var width = fixedWidth ? game.Width : game.Width / parentGameWidth * parentWidth;

            // The dark strips along the top and bottom run the width of the HUD.
            if (fixedWidth && game.Width > HudStrip)
            {
                width = game.Width * stretch;
                rect.sizeDelta = new Vector2(width, rect.sizeDelta.y);
                moved.Add(rect.name + " (widened)");
            }

            for (var i = 0; i < rect.childCount; i++)
            {
                Spread(rect.GetChild(i).TryCast<RectTransform>(), offset, game.Width, width, false, stretch, moved);
            }

            return;
        }

        var shift = offset * (stretch - 1f);
        if (topLevel)
        {
            rect.anchoredPosition = new Vector2(game.X + shift, rect.anchoredPosition.y);
        }
        else if (parentWidth > 1f)
        {
            // Many parts are animated, and an animation puts the position back every frame.
            // It leaves the anchors alone, so move those.
            rect.anchorMin = new Vector2(game.Min + shift / parentWidth, rect.anchorMin.y);
            rect.anchorMax = new Vector2(game.Max + shift / parentWidth, rect.anchorMax.y);
        }
        else
        {
            return;
        }

        moved.Add(rect.name);
    }

    private static void PlaceBars()
    {
        var screen = ScreenAspect();
        var show = BarredCanvasesOpen.Count > 0 && screen > GameAspect + 0.01f;
        if (!show)
        {
            if (_bars)
            {
                _bars.SetActive(false);
            }

            return;
        }

        if (!_bars)
        {
            _bars = new GameObject("UltrawideBars");
            _bars.AddComponent<Canvas>().renderMode = RenderMode.ScreenSpaceOverlay;
            AddBar("Left");
            AddBar("Right");
        }

        var side = (1f - GameAspect / screen) / 2f;
        SizeBar(_bars.transform.GetChild(0), 0f, side);
        SizeBar(_bars.transform.GetChild(1), 1f - side, 1f);
        _bars.SetActive(true);
    }

    private static void AddBar(string name)
    {
        var bar = new GameObject(name);
        bar.transform.SetParent(_bars.transform, false);
        bar.AddComponent<Image>().color = Color.black;
    }

    private static void SizeBar(Transform bar, float from, float to)
    {
        var rect = bar.TryCast<RectTransform>();
        rect.anchorMin = new Vector2(from, 0f);
        rect.anchorMax = new Vector2(to, 1f);
        rect.offsetMin = Vector2.zero;
        rect.offsetMax = Vector2.zero;
    }

    private static string PathOf(Transform t)
    {
        var path = t.name;
        while (t.parent)
        {
            t = t.parent;
            path = t.name + "/" + path;
        }

        return path;
    }

    // The game's resolution menu leaves out anything 2:1 or wider. Add the monitor's own size and
    // the size the game is running at, and point the menu at the one in use.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ResolutionDialogue), nameof(ResolutionDialogue.Awake))]
    public static void ResolutionDialogue_Awake(ResolutionDialogue __instance)
    {
        var list = __instance.filteredResolutions;
        var dropdown = __instance.resolutionDropDown;
        if (list == null || !dropdown)
        {
            Plugin.Logger.LogWarning("The resolution menu wasn't found, wide resolutions were not added.");
            return;
        }

        var rate = Mathf.RoundToInt(__instance.currentRefreshRate);
        AddResolution(list, dropdown, Display.main.systemWidth, Display.main.systemHeight, rate);
        AddResolution(list, dropdown, Screen.width, Screen.height, rate);

        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width != Screen.width || list[i].height != Screen.height) continue;

            __instance.currentResolutionIndex = i;
            dropdown.SetValueWithoutNotify(i);
            break;
        }

        dropdown.RefreshShownValue();
        Plugin.Logger.LogInfo($"Resolution menu has {list.Count} entries, showing entry {__instance.currentResolutionIndex} for a {Screen.width}x{Screen.height} screen.");
    }

    private static void AddResolution(Il2CppSystem.Collections.Generic.List<Resolution> list, Dropdown dropdown, int width, int height, int rate)
    {
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width == width && list[i].height == height) return;
        }

        list.Add(new Resolution { width = width, height = height, refreshRate = rate });
        dropdown.options.Add(new Dropdown.OptionData($"[{width}x{height} {rate}Hz]"));
        Plugin.Logger.LogInfo($"Added {width}x{height} to the resolution menu.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ResolutionDialogue), nameof(ResolutionDialogue.SetResolution))]
    public static void ResolutionDialogue_SetResolution(ResolutionDialogue __instance, int resolutionIndex)
    {
        var list = __instance.filteredResolutions;
        if (list == null || resolutionIndex < 0 || resolutionIndex >= list.Count) return;

        // The screen doesn't change until the end of the frame, so use the size that was picked.
        var picked = list[resolutionIndex];
        _screenAspect = picked.width / (float)picked.height;
        Plugin.Logger.LogInfo($"Resolution {picked.width}x{picked.height} picked.");
        ApplyToAll();
    }

    // On a first run the game sets 1920x1080 on any screen that isn't 16:9 or 16:10.
    // Use the monitor's own size there instead.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SetResolutionFirstRun), nameof(SetResolutionFirstRun.Start))]
    public static void SetResolutionFirstRun_Start_Prefix()
    {
        _firstRunCheck = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SetResolutionFirstRun), nameof(SetResolutionFirstRun.Start))]
    public static void SetResolutionFirstRun_Start_Postfix()
    {
        _firstRunCheck = false;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    public static void Screen_SetResolution(ref int width, ref int height, ref bool fullscreen)
    {
#if DEBUG
        // Keep the test size whatever the game asks for.
        Plugin.Logger.LogInfo($"The game asked for {width}x{height} (fullscreen {fullscreen}, first run check {_firstRunCheck}), keeping the test size.");
        width = Plugin.TestWidth;
        height = Plugin.TestHeight;
        fullscreen = false;
        return;
#else
        if (!_firstRunCheck) return;

        Plugin.Logger.LogInfo($"First run: the game asked for {width}x{height}, using {Display.main.systemWidth}x{Display.main.systemHeight}.");
        width = Display.main.systemWidth;
        height = Display.main.systemHeight;
#endif
    }

    internal static void ApplyQuality()
    {
        // Full-size textures. Some UI text is unreadable without this.
        QualitySettings.masterTextureLimit = 0;

        if (!Plugin.CustomQuality.Value) return;

        QualitySettings.antiAliasing = Plugin.Msaa.Value;
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
        QualitySettings.streamingMipmapsActive = false;
        QualitySettings.shadows = UnityEngine.ShadowQuality.All;
        QualitySettings.shadowCascades = 4;
        QualitySettings.shadowDistance = 300f;
        QualitySettings.shadowResolution = UnityEngine.ShadowResolution.VeryHigh;
        QualitySettings.shadowProjection = ShadowProjection.CloseFit;
        QualitySettings.shadowmaskMode = ShadowmaskMode.DistanceShadowmask;
        QualitySettings.shadowNearPlaneOffset = 0f;
        QualitySettings.shadowCascade4Split = new Vector3(0.05f, 0.15f, 0.3f);
        QualitySettings.lodBias = float.MaxValue;
        QualitySettings.maximumLODLevel = 0;
        QualitySettings.skinWeights = SkinWeights.FourBones;
        QualitySettings.realtimeReflectionProbes = true;
        QualitySettings.softParticles = true;
        QualitySettings.softVegetation = true;
        QualitySettings.particleRaycastBudget = 4096;
        QualitySettings.billboardsFaceCameraPosition = true;

        foreach (var renderer in FindAll<UniversalRenderPipelineAsset>())
        {
            ApplyRendererQuality(renderer);
        }

        if (Plugin.Msaa.Value > 0) return;

        foreach (var data in FindAll<UniversalAdditionalCameraData>())
        {
            data.antialiasing = (AntialiasingMode)Plugin.AntiAliasing.Value;
            data.antialiasingQuality = AntialiasingQuality.High;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UniversalRenderPipelineAsset), nameof(UniversalRenderPipelineAsset.CreatePipeline))]
    [HarmonyPatch(typeof(UniversalRenderPipelineAsset), nameof(UniversalRenderPipelineAsset.CreateRenderers))]
    public static void UniversalRenderPipelineAsset_Created(UniversalRenderPipelineAsset __instance)
    {
        if (!Plugin.CustomQuality.Value) return;

        ApplyRendererQuality(__instance);
    }

    private static void ApplyRendererQuality(UniversalRenderPipelineAsset renderer)
    {
        renderer.shadowCascadeOption = ShadowCascadesOption.FourCascades;
        renderer.shadowDistance = 300f;
        renderer.mainLightShadowmapResolution = 8192;
        renderer.additionalLightsShadowmapResolution = 4096;
        renderer.supportsSoftShadows = true;
        renderer.supportsAdditionalLightShadows = true;
        renderer.softShadowQuality = SoftShadowQuality.High;
        renderer.shadowDepthBias = 0.5f;
        renderer.shadowNormalBias = 0.4f;
        renderer.cascade4Split = new Vector3(0.05f, 0.15f, 0.3f);
        renderer.mainLightRenderingMode = LightRenderingMode.PerPixel;
        renderer.additionalLightsRenderingMode = LightRenderingMode.PerPixel;
        renderer.maxAdditionalLightsCount = 16;
        renderer.m_AdditionalLightsPerObjectLimit = 8;
        renderer.m_MixedLightingSupported = true;
        renderer.msaaSampleCount = Plugin.Msaa.Value;
        renderer.renderScale = Plugin.RenderScale.Value;
        renderer.supportsDynamicBatching = false;
        renderer.supportsCameraDepthTexture = true;
        renderer.supportsCameraOpaqueTexture = true;
        renderer.m_OpaqueDownsampling = Downsampling.None;
        renderer.useSRPBatcher = false;
        renderer.useAdaptivePerformance = false;
        renderer.colorGradingMode = ColorGradingMode.LowDynamicRange;
        renderer.colorGradingLutSize = 65;
        renderer.m_VolumeFrameworkUpdateMode = VolumeFrameworkUpdateMode.EveryFrame;
        renderer.m_SupportsLightLayers = true;
        renderer.conservativeEnclosingSphere = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AdjustPostProcessing), nameof(AdjustPostProcessing.OnEnable))]
    [HarmonyPatch(typeof(AdjustPostProcessing), nameof(AdjustPostProcessing.OnVHSEffect))]
    [HarmonyPatch(typeof(AdjustPostProcessing), nameof(AdjustPostProcessing.OnResolutionChange))]
    [HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    public static void PostProcessing_Changed()
    {
        ApplyEffects();
    }

    // Each setting overrides the game's own choice for that effect, on or off.
    internal static void ApplyEffects()
    {
        foreach (var adjust in FindAll<AdjustPostProcessing>())
        {
            Set(adjust.b, Plugin.Blur);
            Set(adjust.c, Plugin.ChromaticAberration);
            Set(adjust.cs, Plugin.ColorSplit);
            Set(adjust.s, Plugin.Sharpen);
        }

        foreach (var profile in FindAll<VolumeProfile>())
        {
            Set<Vignette>(profile, Plugin.Vignette);
            Set<ChromaticAberration>(profile, Plugin.ChromaticAberration);
            Set<ColorAdjustments>(profile, Plugin.ColorAdjustments);
            Set<Scanlines>(profile, Plugin.Scanlines);
            Set<LUT>(profile, Plugin.Lut);
            Set<Blur>(profile, Plugin.Blur);
            Set<Overlay>(profile, Plugin.Overlay);
            Set<Sharpen>(profile, Plugin.Sharpen);
            Set<ColorSplit>(profile, Plugin.ColorSplit);
            Set<Bloom>(profile, Plugin.Bloom);
            Set<SpeedLines>(profile, Plugin.SpeedLines);
            Set<LensDistortion>(profile, Plugin.LensDistortion);
        }
    }

    private static void Set(VolumeComponent effect, ConfigEntry<bool> setting)
    {
        if (!effect) return;

        effect.active = setting.Value;
    }

    private static void Set<T>(VolumeProfile profile, ConfigEntry<bool> setting) where T : VolumeComponent
    {
        if (!profile.TryGet(out T effect)) return;

        effect.active = setting.Value;
        profile.isDirty = true;
    }

    private static List<T> FindAll<T>() where T : UnityEngine.Object
    {
        return Resources.FindObjectsOfTypeAll(Il2CppType.Of<T>()).Select(found => found.TryCast<T>()).Where(found => found != null).ToList();
    }
}
