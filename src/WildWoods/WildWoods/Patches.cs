namespace WildWoods;

using OctofoxGames.Core.Systems.PlayerPreferencesSystem;
using OctofoxGames.Core.Utils;

[HarmonyPatch]
public static class Patches
{
    private const float FarClip = 10000f;
    private static readonly Dictionary<string, ConfigEntry<bool>> VolumeEntries = new();
    private static readonly HashSet<int> LoggedCameras = [];
    private static readonly Dictionary<CanvasScaler, float> GameMatchValues = new();
    private static readonly HashSet<AspectRatioFitter> Backdrops = [];

    private static bool WiderThan16By9 => Plugin.ScreenAspect > Plugin.NativeAspect + 0.01f;
    private static string ScreenSize => $"{Screen.width}x{Screen.height}";

    private static readonly Dictionary<string, string> LastLogged = new();
    private static readonly HashSet<float> RaisedFarClips = [];

    // Logs a line only when it differs from the last one logged for the same thing, so changes show without
    // a line every frame.
    private static void LogChange(string key, string text)
    {
        if (LastLogged.TryGetValue(key, out var last) && last == text) return;
        LastLogged[key] = text;
        Plugin.LogLine(text);
    }

    internal static void RefreshAll()
    {
        // Makes each camera fitter work its rect out again on its next frame.
        foreach (var fitter in Resources.FindObjectsOfTypeAll<AspectRatioCameraFitter>())
        {
            fitter.lastResolution = Vector2.zero;
        }

        foreach (var fitter in Resources.FindObjectsOfTypeAll<AspectRatioFitter>())
        {
            UpdateRatioFitter(fitter);
        }

        UpdateScalers();
        UpdateWorldMarkerSize();
        UpdateMiddleBoxes();
        QualSettings.UpdateSettings();
        UpdateVolumes();
    }

    // The game boxes its cameras to 16:9 and puts black bars at the sides. Undo both after it works the box out.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AspectRatioCameraFitter), nameof(AspectRatioCameraFitter.CalculateCameraRectAndBars))]
    public static void AspectRatioCameraFitter_CalculateCameraRectAndBars(AspectRatioCameraFitter __instance)
    {
        var cam = __instance.cam;
        if (!cam) return;

        var gameRect = cam.rect;
        var gameFar = cam.farClipPlane;
        cam.farClipPlane = Mathf.Max(FarClip, cam.farClipPlane);
        cam.useOcclusionCulling = false;
        var extraData = cam.GetUniversalAdditionalCameraData();
        if (extraData)
        {
            if (LoggedCameras.Add(cam.GetInstanceID()))
            {
                Plugin.LogLine($"Camera '{cam.name}': game anti-aliasing {extraData.antialiasing} ({extraData.antialiasingQuality}), dithering {extraData.dithering}; set to SMAA High with dithering.");
            }
            extraData.antialiasing = AntialiasingMode.SubpixelMorphologicalAntiAliasing;
            extraData.antialiasingQuality = AntialiasingQuality.High;
            extraData.dithering = true;
        }

        var wide = Plugin.WideView;
        if (__instance.canvasObj)
        {
            __instance.canvasObj.SetActive(!wide);
        }

        if (wide)
        {
            cam.rect = new Rect(0, 0, 1, 1);
        }

        var result = wide ? "set to the full screen, black bars off" : "left as the game set it (online game with Restrict to Local Play on)";
        LogChange($"cam{cam.GetInstanceID()}", $"Camera '{cam.name}' at {ScreenSize}: game view x {gameRect.x:F3} width {gameRect.width:F3}, y {gameRect.y:F3} height {gameRect.height:F3}, draw distance {gameFar:F0}; {result}, draw distance {cam.farClipPlane:F0}.");

        UpdateWorldMarkerSize();
    }

    // The HUD, in-game menus, fades and loading screens sit in a 16:9 box called RatioFitter.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AspectRatioFitter), nameof(AspectRatioFitter.OnEnable))]
    public static void AspectRatioFitter_OnEnable(AspectRatioFitter __instance)
    {
        UpdateRatioFitter(__instance);
    }

    private static void UpdateRatioFitter(AspectRatioFitter fitter)
    {
        if (!fitter) return;

        // Backdrops fit inside a wider screen, and on a narrower one fill the height and lose a little off each side.
        if (Backdrops.Contains(fitter))
        {
            fitter.aspectMode = WiderThan16By9 ? AspectRatioFitter.AspectMode.FitInParent : AspectRatioFitter.AspectMode.EnvelopeParent;
            var how = WiderThan16By9 ? "kept whole in the middle" : "filling the height, sides trimmed";
            LogChange($"backdrop{fitter.GetInstanceID()}", $"Backdrop '{fitter.transform.parent?.name}/{fitter.name}' at {ScreenSize}: {how}.");
            return;
        }

        if (fitter.name != "RatioFitter" || fitter.aspectMode != AspectRatioFitter.AspectMode.FitInParent) return;
        if (IsToolWindow(fitter)) return;

        // The box now covers the screen, so fades, cutscene bars and backgrounds reach the edges.
        // The HUD inside it gets its own width from HUD Aspect.
        var gameAspect = fitter.aspectRatio;
        fitter.aspectRatio = Plugin.WideView ? Plugin.ScreenAspect : Plugin.NativeAspect;
        LogChange($"fitter{fitter.GetInstanceID()}", $"UI box '{fitter.transform.parent?.name}/RatioFitter' at {ScreenSize}: aspect {gameAspect:F2} set to {fitter.aspectRatio:F2}.");
        foreach (var name in HudNames)
        {
            if (fitter.transform.Find(name) is not RectTransform hud) continue;
            if (hud.anchorMin.x != 0f || hud.anchorMax.x != 1f || !HudBoxes.Add(hud)) continue;
            GameAnchors[hud] = new Vector2(0f, 1f);
            Plugin.LogLine($"Found '{name}': its width now follows HUD Aspect.");
            SetWidth(hud, Plugin.HudAspect);
        }
    }

    private static readonly string[] HudNames = ["p_ui_game_hud", "p_ui_tutorial_currentTaskOverlay"];
    private static readonly HashSet<RectTransform> HudBoxes = [];

    // Each box's left and right anchors as the game set them, from 0 (left edge) to 1 (right edge).
    private static readonly Dictionary<RectTransform, Vector2> GameAnchors = new();

    // Fits a box into the middle of the screen at the given aspect: something anchored to the screen's left edge
    // moves to the left edge of that middle area, a full-width box spans it.
    private static void SetWidth(RectTransform box, float aspect)
    {
        var half = 0.5f * Mathf.Min(1f, aspect / Plugin.ScreenAspect);
        var game = GameAnchors[box];
        box.anchorMin = new Vector2(0.5f + (game.x - 0.5f) * 2f * half, box.anchorMin.y);
        box.anchorMax = new Vector2(0.5f + (game.y - 0.5f) * 2f * half, box.anchorMax.y);
        LogChange($"box{box.GetInstanceID()}", $"'{box.parent?.name}/{box.name}' at {ScreenSize}: aspect {aspect:F2}, from {box.anchorMin.x:P1} to {box.anchorMax.x:P1} of the screen width.");
    }

    // UnityExplorer's and Configuration Manager's own windows are left alone.
    private static bool IsToolWindow(Component component)
    {
        var canvas = component.GetComponentInParent<Canvas>(true);
        var name = canvas ? canvas.rootCanvas.name : component.name;
        return name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0 || component.transform.root.name.StartsWith("UniverseLib");
    }

    // Full-screen pictures such as the main menu's backdrop are 16:9 art. Keep their shape instead of stretching them
    // to the screen. Plain panels and frames still stretch.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Image), nameof(Image.OnEnable))]
    public static void Image_OnEnable(Image __instance)
    {
        var sprite = __instance.sprite;
        if (__instance.preserveAspect || !sprite || __instance.type != Image.Type.Simple || sprite.rect.width < 1280f) return;
        if (__instance.GetComponent<AspectRatioFitter>()) return;

        var spriteAspect = sprite.rect.width / sprite.rect.height;
        if (Mathf.Abs(spriteAspect - Plugin.NativeAspect) > 0.1f) return;

        var rect = __instance.rectTransform;
        if (rect.anchorMin != Vector2.zero || rect.anchorMax != Vector2.one || IsToolWindow(__instance)) return;

        var fitter = __instance.gameObject.AddComponent<AspectRatioFitter>();
        fitter.aspectRatio = spriteAspect;
        Backdrops.Add(fitter);
        UpdateRatioFitter(fitter);
        Plugin.LogLine($"Keeping the shape of full-screen picture '{__instance.name}' ({sprite.name}).");
    }

    // Menu screens are laid out for 16:9: everything on them takes the UI Aspect width, including the pause
    // menu's side list and the button hints along the bottom. Backdrops, dims and the bar behind the button
    // hints still run the full width.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TinyTools.TinyUI.TinyView), nameof(TinyTools.TinyUI.TinyView.Start))]
    public static void TinyView_Start(TinyTools.TinyUI.TinyView __instance)
    {
        if (IsToolWindow(__instance)) return;
        KeepInMiddle(__instance.transform);
        foreach (RectTransform part in __instance.transform)
        {
            if (IsBackdrop(part)) continue;
            AddMiddleBox(__instance.transform, part);
        }
    }

    // Backgrounds and dims: anything named as one, and full-screen pictures.
    private static bool IsBackdrop(RectTransform part)
    {
        if (part.name.IndexOf("background", StringComparison.OrdinalIgnoreCase) >= 0 || part.name == "p_ui_menu_footer_container") return true;
        var fullScreen = part.anchorMin == Vector2.zero && part.anchorMax == Vector2.one;
        return fullScreen && (part.GetComponent<Image>() || part.GetComponent<RawImage>());
    }

    // The welcome screen ("Enter to continue" and the early access message) waits for a button press to pick the
    // main controller. Skip it by making the keyboard the main controller, the same as pressing Enter there.
    // A gamepad takes over if it is the first thing pressed afterwards.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OctofoxGames.WildWoods.Scenes.Menu.UISetupOnMasterDeviceSet), nameof(OctofoxGames.WildWoods.Scenes.Menu.UISetupOnMasterDeviceSet.OnEnable))]
    public static void UISetupOnMasterDeviceSet_OnEnable(OctofoxGames.WildWoods.Scenes.Menu.UISetupOnMasterDeviceSet __instance)
    {
        if (!Plugin.SkipIntroLogos.Value)
        {
            Plugin.LogLine("Welcome screen left in: Skip Intro Logos is off.");
            return;
        }

        var input = OctofoxGames.Core.Utils.ComponentSingleton<OctofoxGames.Core.Input.InputManager>.Instance;
        if (input.HasMasterDevice)
        {
            Plugin.LogLine($"Welcome screen: main controller already set ({input.MasterDevice.InputDevice?.name}), left to the game.");
            return;
        }

        var keyboard = UnityEngine.InputSystem.Keyboard.current;
        if (keyboard == null)
        {
            Plugin.Log.LogWarning("Welcome screen left in: no keyboard found to make the main controller.");
            return;
        }

        input.OnDeviceChangeCallback(keyboard, UnityEngine.InputSystem.InputDeviceChange.Added);
        var device = input.deviceToUserMapping.Values.FirstOrDefault(d => d.IsMouseOrKeyboard);
        if (device == null)
        {
            Plugin.Log.LogWarning("Welcome screen left in: the keyboard could not be paired.");
            return;
        }

        if (__instance.GetComponentInParent<TinyTools.TinyUI.TinyView>() is { } view && view.transform.Find("Content") is { } content)
        {
            var group = content.GetComponent<CanvasGroup>() ?? content.gameObject.AddComponent<CanvasGroup>();
            group.alpha = 0f;
        }

        input.MasterDevice = device;
        DeviceHandover.Begin();
        Plugin.LogLine($"Skipping the welcome screen: {device.InputDevice?.name} made the main controller.");
    }

    // The chapter intro screens have the same button hints along the bottom.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OctofoxGames.WildWoods.Scenes.Game.UI.UIIntro), nameof(OctofoxGames.WildWoods.Scenes.Game.UI.UIIntro.Awake))]
    public static void UIIntro_Awake(OctofoxGames.WildWoods.Scenes.Game.UI.UIIntro __instance)
    {
        KeepInMiddle(__instance.transform);
    }

    private static void KeepInMiddle(Transform screen)
    {
        foreach (var path in MiddlePaths)
        {
            if (screen.Find(path) is RectTransform content)
            {
                AddMiddleBox(screen, content);
            }
        }
    }

    private static void AddMiddleBox(Transform screen, RectTransform part)
    {
        if (MiddleBoxes.Contains(part)) return;
        // Only boxes pinned to the screen's edges: anything else sits inside one that is.
        if (part.anchorMin.x != part.anchorMax.x && (part.anchorMin.x != 0f || part.anchorMax.x != 1f)) return;
        if (part.anchorMin.x == part.anchorMax.x && part.anchorMin.x != 0f && part.anchorMin.x != 1f) return;

        MiddleBoxes.Add(part);
        GameAnchors[part] = new Vector2(part.anchorMin.x, part.anchorMax.x);
        Plugin.LogLine($"Found '{screen.name}/{part.name}' (anchored {part.anchorMin.x:F2} to {part.anchorMax.x:F2}): it now follows UI Aspect.");
        UpdateMiddleBox(part);
    }

    private static readonly string[] MiddlePaths = ["Content", "p_ui_menu_footer_container/Content"];
    private static readonly HashSet<RectTransform> MiddleBoxes = [];

    private static void UpdateMiddleBoxes()
    {
        MiddleBoxes.RemoveWhere(c => !c);
        foreach (var gone in GameAnchors.Keys.Where(b => !b).ToList())
        {
            GameAnchors.Remove(gone);
        }
        foreach (var content in MiddleBoxes)
        {
            UpdateMiddleBox(content);
        }

        HudBoxes.RemoveWhere(h => !h);
        foreach (var hud in HudBoxes)
        {
            SetWidth(hud, Plugin.HudAspect);
        }
    }

    private static void UpdateMiddleBox(RectTransform content)
    {
        SetWidth(content, Plugin.MenuAspect);
        ReachLeftEdge(content);
    }

    // The pause menu's side list sits on a dark panel that starts at the screen's left edge. When the list moves
    // inward, stretch that panel back out to the edge.
    private static void ReachLeftEdge(RectTransform box)
    {
        var game = GameAnchors[box];
        if (game.x != 0f || game.y != 0f || box.parent is not RectTransform parent) return;

        var shift = box.anchorMin.x * parent.rect.width;
        foreach (RectTransform child in box)
        {
            if (child.name.IndexOf("background", StringComparison.OrdinalIgnoreCase) < 0) continue;
            child.offsetMin = new Vector2(-shift, child.offsetMin.y);
            LogChange($"edge{child.GetInstanceID()}", $"'{box.name}/{child.name}' stretched {shift:F0} units left to reach the screen edge.");
        }
    }

    // On screens wider than 16:9, matching height keeps the menus and HUD the same size as at 16:9.
    // Narrower screens keep the game's own setting.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize || IsToolWindow(__instance)) return;
        if (!GameMatchValues.ContainsKey(__instance))
        {
            GameMatchValues.Add(__instance, __instance.matchWidthOrHeight);
        }
        UpdateScaler(__instance);
    }

    private static void UpdateScalers()
    {
        foreach (var scaler in GameMatchValues.Keys.Where(s => !s).ToList())
        {
            GameMatchValues.Remove(scaler);
        }
        foreach (var scaler in GameMatchValues.Keys)
        {
            UpdateScaler(scaler);
        }
    }

    private static void UpdateScaler(CanvasScaler scaler)
    {
        var gameMode = scaler.screenMatchMode;
        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = WiderThan16By9 ? 1f : GameMatchValues[scaler];
        var why = WiderThan16By9 ? "matching height on a screen wider than 16:9" : "the game's own value on a screen 16:9 or narrower";
        LogChange($"scaler{scaler.GetInstanceID()}", $"Canvas '{scaler.name}' at {ScreenSize}: game {gameMode} {GameMatchValues[scaler]:F2}, set to {scaler.matchWidthOrHeight:F2} ({why}).");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIRootCanvas), nameof(UIRootCanvas.Awake))]
    public static void UIRootCanvas_Awake()
    {
        UpdateWorldMarkerSize();
    }

    // Name tags and markers over things in the world are placed using the UI's size, which the game takes to be
    // 1920x1080. Give it the real width so they line up with what they mark.
    private static void UpdateWorldMarkerSize()
    {
        if (!UIRootCanvas.activeInstance) return;
        var aspect = Plugin.WideView ? Plugin.ScreenAspect : Plugin.NativeAspect;
        var game = UIRootCanvas.referenceResolution;
        UIRootCanvas.referenceResolution = new Vector2(1080f * aspect, 1080f);
        LogChange("markers", $"World marker space at {ScreenSize}: {game.x:F0}x{game.y:F0} set to {UIRootCanvas.referenceResolution.x:F0}x{UIRootCanvas.referenceResolution.y:F0}.");
    }

    // Adds the monitor's own size to the options menu's resolution list if it isn't there.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIResolutionDropdown), nameof(UIResolutionDropdown.InitializeOptions))]
    public static void UIResolutionDropdown_InitializeOptions(UIResolutionDropdown __instance)
    {
        var width = Plugin.MonitorWidth;
        var height = Plugin.MonitorHeight;
        if (width <= 0 || height <= 0) return;
        if (__instance.resolutions.Any(r => r.width == width && r.height == height))
        {
            LogChange("reslist", $"Resolution list: {width}x{height} is already there ({__instance.resolutions.Length} entries).");
            return;
        }

        var current = Screen.currentResolution;
        var added = new Resolution { width = width, height = height, refreshRateRatio = current.refreshRateRatio };
        __instance.resolutions = __instance.resolutions.Append(added).ToArray();
        __instance.resolutionDropdown.options.Add(new TMPro.TMP_Dropdown.OptionData($"{width}x{height} ({(int)added.refreshRateRatio.value}hz)"));
        if (__instance.IsResolutionEqual(current, width, height, added.refreshRateRatio))
        {
            __instance.currentResolutionIndex = __instance.resolutions.Length - 1;
        }
        Plugin.LogLine($"Added {width}x{height} to the resolution list ({__instance.resolutions.Length} entries now).");
    }

    // A list position can mean a different size after a monitor change.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIResolutionDropdown), nameof(UIResolutionDropdown.OnResolutionValueChanged))]
    public static void RememberResolution(UIResolutionDropdown __instance, int index)
    {
        if ((uint)index >= __instance.resolutions.Length) return;
        var size = __instance.resolutions[index];
        var prefs = Singleton<PlayerPreferencesSystem>.Instance;
        prefs.SetInt("WildWoodsUW.Index", index);
        prefs.SetInt("WildWoodsUW.Width", size.width);
        prefs.SetInt("WildWoodsUW.Height", size.height);
        prefs.SetInt("WildWoodsUW.RateNumerator", (int)size.refreshRateRatio.numerator);
        prefs.SetInt("WildWoodsUW.RateDenominator", (int)size.refreshRateRatio.denominator);
        Plugin.LogLine($"Saved resolution {index}: {size.width}x{size.height} at {size.refreshRateRatio.value:F2} Hz.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIResolutionDropdown), nameof(UIResolutionDropdown.Initialize))]
    public static void RestoreResolution(UIResolutionDropdown __instance)
    {
        var sizes = __instance.resolutions;
        var saved = __instance.currentResolutionIndex;
        if (sizes.Length == 0)
        {
            __instance.currentResolutionIndex = -1;
            Plugin.LogLine("No resolutions available. Keeping the saved choice for the next menu.");
            return;
        }

        var index = saved;
        // Keep index-only saves and choices made without the fix. Never overwrite a missing mode on load.
        if (PlayerSaveHelper.TryGetInt(PlayerSaveHelper.QualityResolutionIndex, out var gameIndex) &&
            gameIndex >= 0 && PlayerSaveHelper.TryGetInt("WildWoodsUW.Index", out var previous) && previous == gameIndex)
        {
            var prefs = Singleton<PlayerPreferencesSystem>.Instance;
            var width = prefs.GetInt("WildWoodsUW.Width");
            var height = prefs.GetInt("WildWoodsUW.Height");
            var rate = new RefreshRate
            {
                numerator = (uint)prefs.GetInt("WildWoodsUW.RateNumerator"),
                denominator = (uint)prefs.GetInt("WildWoodsUW.RateDenominator")
            };
            index = Array.FindIndex(sizes, r => __instance.IsResolutionEqual(r, width, height, rate));
            if (index < 0) index = Array.FindIndex(sizes, r => r.width == width && r.height == height);
        }
        if ((uint)index >= sizes.Length)
        {
            var current = Screen.currentResolution;
            index = Array.FindIndex(sizes, r => __instance.IsResolutionEqual(r, current.width, current.height, current.refreshRateRatio));
            if (index < 0) index = 0;
        }
        if (index == saved) return;
        __instance.currentResolutionIndex = index;
        __instance.resolutionDropdown.SetValueWithoutNotify(index);
        var selected = sizes[index];
        Plugin.LogLine($"Resolution index {saved} moved to {index}: {selected.width}x{selected.height} at {selected.refreshRateRatio.value:F2} Hz.");
    }

    // Changing window mode also calls SetScreenValue, even with no resolution to apply.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UIResolutionDropdown), nameof(UIResolutionDropdown.SetScreenValue))]
    public static bool HasResolution(UIResolutionDropdown __instance)
    {
        return (uint)__instance.currentResolutionIndex < __instance.resolutions.Length;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIResolutionDropdown), nameof(UIResolutionDropdown.SetScreenValue))]
    public static void UIResolutionDropdown_SetScreenValue()
    {
        RefreshAll();
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(SceneLoader), nameof(SceneLoader.Start))]
    public static void SceneLoader_Start(SceneLoader __instance)
    {
        var scene = __instance.gameObject.scene.name;
        Plugin.LogLine($"Scene loader in {scene}: delay {(__instance.isDelayActive ? __instance.GetActivationDelay() : 0f):F1}s");
        if (!scene.Contains("logo")) return;
        if (!Plugin.SkipIntroLogos.Value)
        {
            Plugin.LogLine("Intro logos left in: Skip Intro Logos is off.");
            return;
        }

        __instance.isDelayActive = false;
        Plugin.LogLine("Skipping the intro logos: delay set to 0.");
    }

    // Accepts the game's privacy policy popup for the player.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UIPolicyPopupController), nameof(UIPolicyPopupController.ShowPolicy))]
    public static void UIPolicyPopupController_ShowPolicy()
    {
        OctofoxGames.Core.Utils.Singleton<OctofoxGames.Core.Systems.PlayerPreferencesSystem.PlayerPreferencesSystem>.Instance.SetInt(UIPolicyPopupController.SaveKey, 1);
        Plugin.LogLine("Privacy policy popup: marked as accepted.");
    }

    // Draw distance: things at the far sides of a wide screen were being cut off.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Matrix4x4), nameof(Matrix4x4.Ortho))]
    [HarmonyPatch(typeof(Matrix4x4), nameof(Matrix4x4.Perspective))]
    public static void Matrix4x4_Projection(ref float zFar)
    {
        if (zFar < FarClip && RaisedFarClips.Count < 20 && RaisedFarClips.Add(zFar))
        {
            Plugin.LogLine($"Projection draw distance {zFar:F0} raised to {FarClip:F0}.");
        }
        zFar = Mathf.Max(FarClip, zFar);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CinemachineVirtualCamera), nameof(CinemachineVirtualCamera.OnEnable))]
    public static void CinemachineVirtualCamera_OnEnable(CinemachineVirtualCamera __instance)
    {
        var lens = __instance.m_Lens;
        LogChange($"vcam{__instance.GetInstanceID()}", $"Virtual camera '{__instance.name}': draw distance {lens.FarClipPlane:F0} set to {Mathf.Max(FarClip, lens.FarClipPlane):F0}.");
        lens.FarClipPlane = Mathf.Max(FarClip, lens.FarClipPlane);
        __instance.m_Lens = lens;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(QualitySettings), nameof(QualitySettings.SetQualityLevel), typeof(int), typeof(bool))]
    public static void QualitySettings_SetQualityLevel_Prefix(ref bool applyExpensiveChanges)
    {
        applyExpensiveChanges = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(QualitySettings), nameof(QualitySettings.SetQualityLevel), typeof(int))]
    [HarmonyPatch(typeof(QualitySettings), nameof(QualitySettings.SetQualityLevel), typeof(int), typeof(bool))]
    [HarmonyPatch(typeof(UniversalRenderPipelineAsset), nameof(UniversalRenderPipelineAsset.CreatePipeline))]
    public static void QualityChanged()
    {
        QualSettings.UpdateSettings();
    }

    // Each post-processing effect gets an on/off setting the first time the game uses it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.Register), typeof(Volume))]
    public static void VolumeManager_Register(Volume volume)
    {
        if (!volume.profileRef) return;
        foreach (var component in volume.profileRef.components)
        {
            var name = component.name.Replace("(Clone)", "");
            if (VolumeEntries.ContainsKey(name)) continue;

            var entry = Plugin.ConfigFile.Bind("04. Post-Processing", name, component.active, new ConfigDescription("Turns this post-processing effect on or off everywhere. It may not be used in every scene.", null, new ConfigurationManagerAttributes()));
            entry.SettingChanged += (_, _) => UpdateVolumes();
            VolumeEntries.Add(name, entry);
            NumberPostProcessing();
            Plugin.LogLine($"Found post-processing effect {name} (game {(component.active ? "on" : "off")}): setting [04. Post-Processing] {name} = {entry.Value}");
            if (Plugin.Notifications.Value)
            {
                MessageDisplayer.Instance.ShowMessage($"Registered '{name}' configuration entry...", 5, MessageDisplayer.Corner.TopLeft, 5, Color.white);
            }
        }
        UpdateVolumes();
    }

    // The notifications setting first, then the effects in the order they were found, counting down to 1.
    private static void NumberPostProcessing()
    {
        var order = VolumeEntries.Count + 1;
        Plugin.NotificationsOrder.Order = order--;
        foreach (var entry in VolumeEntries.Values)
        {
            ((ConfigurationManagerAttributes)entry.Description.Tags[0]).Order = order--;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    public static void Volume_OnEnable()
    {
        UpdateVolumes();
    }

    private static void UpdateVolumes()
    {
        foreach (var volume in Resources.FindObjectsOfTypeAll<Volume>())
        {
            if (!volume.profileRef) continue;
            foreach (var component in volume.profileRef.components)
            {
                if (VolumeEntries.TryGetValue(component.name.Replace("(Clone)", ""), out var entry))
                {
                    if (component.active != entry.Value)
                    {
                        Plugin.LogLine($"Post-processing {component.name} in '{volume.name}': {(component.active ? "on" : "off")} set to {(entry.Value ? "on" : "off")}.");
                    }
                    component.active = entry.Value;
                }
            }
        }
    }
}
