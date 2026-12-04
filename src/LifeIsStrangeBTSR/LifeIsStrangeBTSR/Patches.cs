namespace LifeIsStrangeBTSR;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    // The shape the game clips its cameras to, as the game set it, and what this fix last wrote.
    private static (float width, float height) _gameTarget;
    private static (float width, float height) _ourTarget;

    private static readonly Dictionary<int, float> GameFovs = new();

    internal static int MonitorWidth => Display.main.systemWidth;
    internal static int MonitorHeight => Display.main.systemHeight;

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    // The game clips every camera to 16:9 with black bars. On a wider screen its target shape is
    // changed to the screen's own, so it clips nothing. Runs every frame because the game clips
    // again whenever the window changes.
    internal static void LateUpdate()
    {
        var clipper = CameraAspectRatioClipping.s_instance;
        if (clipper)
        {
            var now = (clipper.targetAspectRatioWidth, clipper.targetAspectRatioHeight);
            if (_gameTarget.height <= 0f || now != _ourTarget)
            {
                _gameTarget = now;
            }

            var wanted = ScreenAspect > NativeAspect ? ((float)Screen.width, (float)Screen.height) : _gameTarget;
            _ourTarget = wanted;
            if (now != wanted)
            {
                clipper.targetAspectRatioWidth = wanted.Item1;
                clipper.targetAspectRatioHeight = wanted.Item2;

                // Makes the game work its camera sizes out again with the same limits as before.
                clipper.setClippingVariance(clipper.m_maxClipping);
            }
        }

        ApplyUiAspect();
        ClearBehindUi();
        Ultra.Tick();
        FitLoadingPictures();
        FirstRunResolution();
    }

    // The loading screens are a plain 16:9 pattern, with the size and place the game gave them.
    private static readonly List<(UITexture picture, Vector3 scale, Vector3 position)> LoadingPictures = [];

    // Each episode has its own loading screen, a picture named Background.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(LoadingWindow), nameof(LoadingWindow.OnOpen))]
    public static void LoadingWindow_OnOpen(LoadingWindow __instance)
    {
        LoadingPictures.RemoveAll(p => !p.picture);
        var found = 0;
        foreach (var texture in __instance.GetComponentsInChildren<UITexture>(true))
        {
            if (texture.name != "Background") continue;

            found++;
            if (LoadingPictures.Any(p => p.picture == texture)) continue;

            LoadingPictures.Add((texture, texture.transform.localScale, texture.transform.localPosition));
        }

        if (found == 0)
        {
            Plugin.Logger.LogWarning("The loading screen's picture was not found, so it stays 16:9.");
        }
    }

    // The loading pattern is made larger until it covers the screen's width, and kept over the middle.
    private static void FitLoadingPictures()
    {
        var grow = Mathf.Max(1f, ScreenAspect / NativeAspect);
        foreach (var (picture, scale, position) in LoadingPictures)
        {
            if (!picture) continue;

            var t = picture.transform;
            if (grow <= 1f)
            {
                if (t.localScale != scale)
                {
                    t.localScale = scale;
                    t.localPosition = position;
                }

                continue;
            }

            if (t.localScale != scale * grow)
            {
                t.localScale = scale * grow;
            }

            var root = picture.root;
            var corners = picture.worldCorners;
            if (!root || corners == null || corners.Length < 4) continue;

            var off = root.transform.position - (corners[0] + corners[2]) / 2f;
            off.z = 0f;
            if (off.sqrMagnitude > 0.000001f)
            {
                t.position += off;
            }
        }
    }

    // The journal is a 16:9 book, and on a wider UI its Back and Exit buttons end up off its edge
    // where they cannot be seen. The UI is kept 16:9 while it is the window on top.
    private static JournalWindow _journal;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(JournalWindow), nameof(JournalWindow.OnOpen))]
    public static void JournalWindow_OnOpen(JournalWindow __instance)
    {
        _journal = __instance;
    }

    private static bool JournalShowing()
    {
        if (!_journal || !_journal.gameObject.activeInHierarchy) return false;

        var panel = _journal.m_panel;
        if (panel && panel.alpha < 0.01f) return false;

        var manager = CWindowManager.s_windowManager;
        var stack = manager ? manager.m_windowStack : null;
        if (stack == null || stack.Count == 0) return false;

        var top = stack.Peek();
        if (top == null) return false;

        for (var i = 0; i < top.Count; i++)
        {
            var window = top[i];
            if (window && window.Pointer == _journal.Pointer) return true;
        }

        return false;
    }

    // How much of the screen's width the UI's edge pieces use: 1 on Auto, less when UI Aspect is narrower than the screen.
    internal static float UiWidth()
    {
        if (ScreenAspect <= NativeAspect) return 1f;
        if (JournalShowing()) return NativeAspect / ScreenAspect;
        if (Plugin.UiAspect.Value == "Auto") return 1f;

        return Mathf.Min(1f, AspectOf(Plugin.UiAspect.Value) / ScreenAspect);
    }

    // UI Aspect. The game's UI pieces find the screen's edges through one routine. Pieces pinned to an
    // edge are told the edges are closer in. A picture stretched from edge to edge (fades, darkening,
    // backgrounds) is told the truth, so it still covers the whole screen.
    private static bool _keepFull;
    private static readonly Dictionary<IntPtr, bool> Backdrops = new();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(UIWidget), nameof(UIWidget.OnAnchor))]
    public static void UIWidget_OnAnchor_Before(UIWidget __instance)
    {
        if (!Backdrops.TryGetValue(__instance.Pointer, out var backdrop))
        {
            backdrop = IsBackdrop(__instance);
            Backdrops[__instance.Pointer] = backdrop;
        }

        _keepFull = backdrop;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIWidget), nameof(UIWidget.OnAnchor))]
    public static void UIWidget_OnAnchor_After()
    {
        _keepFull = false;
    }

    internal static bool IsBackdrop(UIWidget widget)
    {
        // Pictures, and the invisible sheet that stops clicks reaching what is behind a menu.
        if (!widget.TryCast<UIBasicSprite>() && !widget.GetComponent<BoxCollider>()) return false;

        var left = widget.leftAnchor;
        var right = widget.rightAnchor;
        if (left == null || right == null || !left.target || left.target != right.target) return false;

        return left.relative < 0.01f && right.relative > 0.99f;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(NGUITools), nameof(NGUITools.GetSides), typeof(Camera), typeof(float), typeof(Transform))]
    public static void NGUITools_GetSides(Camera cam, Il2CppStructArray<Vector3> __result)
    {
        if (_keepFull || __result == null || __result.Length < 4 || !cam || !cam.orthographic) return;

        var width = UiWidth();
        if (width > 0.999f) return;

        // Left and right are the first and third of the four edge points.
        var left = __result[0];
        var right = __result[2];
        var middle = (left + right) / 2f;
        __result[0] = middle + (left - middle) * width;
        __result[2] = middle + (right - middle) * width;
    }

    private static Camera _clearingCamera;
    private static CameraClearFlags _gameClearFlags;

    // Some menus, such as Episodes, have no scene camera: the game counts on a 16:9 picture covering
    // the screen, and nothing wipes the rest, so the mouse leaves a trail down the sides. While only
    // the UI's cameras are drawing, the first of them wipes the screen to black.
    private static void ClearBehindUi()
    {
        Camera first = null;
        foreach (var camera in Camera.allCameras)
        {
            if (!first || camera.depth < first.depth)
            {
                first = camera;
            }
        }

        if (_clearingCamera && _clearingCamera != first)
        {
            _clearingCamera.clearFlags = _gameClearFlags;
            _clearingCamera = null;
        }

        if (!first || first == _clearingCamera || ScreenAspect <= NativeAspect) return;
        if (first.clearFlags is CameraClearFlags.Skybox or CameraClearFlags.SolidColor) return;

        _clearingCamera = first;
        _gameClearFlags = first.clearFlags;
        first.backgroundColor = Color.black;
        first.clearFlags = CameraClearFlags.SolidColor;
    }

    private static float _appliedWidth = 1f;

    // Pieces that only place themselves when they appear are told to do it again when the width changes.
    private static void ApplyUiAspect()
    {
        var width = UiWidth();
        if (Mathf.Approximately(width, _appliedWidth)) return;

        _appliedWidth = width;
        Backdrops.Clear();
        foreach (var rect in UnityEngine.Object.FindObjectsOfType<UIRect>())
        {
            if (rect.isActiveAndEnabled)
            {
                rect.UpdateAnchors();
            }
        }
    }

    // The game's resolution list comes from Unity's. The monitor's own size is added to the end
    // if the list does not have it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AdvancedVideoUI.RenderSettings), nameof(AdvancedVideoUI.RenderSettings.GenerateResolutions))]
    public static void RenderSettings_GenerateResolutions(AdvancedVideoUI.RenderSettings __instance)
    {
        var list = __instance.m_resolutions;
        var names = __instance.m_resolutionsAsString;
        if (list == null || names == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width == width && list[i].height == height) return;
        }

        var size = new Resolution { width = width, height = height, refreshRate = Screen.currentResolution.refreshRate };
        list.Add(size);
        names.Add(DawnSettingsManager.RenderSettingsManager.ResolutionToString(size));
        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    private static float _nextFirstRunTry;
    private static int _firstRunTries;

    // On its first run the game picks a 16:9 size from the monitor's height. Once the game has
    // loaded the player's preferences (anything saved before that is thrown away), switch its own
    // resolution setting to the monitor's size, and only count that as done when the screen
    // really is that size and the game has saved it.
    private static void FirstRunResolution()
    {
        if (!IdolPrefs.s_prefsInitialized)
        {
            _nextFirstRunTry = Time.realtimeSinceStartup + 3f;
            return;
        }

        if (Time.realtimeSinceStartup < _nextFirstRunTry) return;
        if (Plugin.MonitorResolutionSet.Value)
        {
            RestoreSavedResolution();
            return;
        }

        var width = MonitorWidth;
        var height = MonitorHeight;
        if (Screen.width == width && Screen.height == height)
        {
            // The game only writes its settings to disk when asked to, as its settings screen does on Apply.
            DawnSettingsManager.RenderSettingsManager.SaveSettings();
            Plugin.MonitorResolutionSet.Value = true;
            Plugin.Logger.LogInfo($"First run: the game is at {width}x{height} and has saved it.");
            return;
        }

        if (_firstRunTries >= 3)
        {
            Plugin.MonitorResolutionSet.Value = true;
            Plugin.Logger.LogWarning($"First run: the game would not switch to {width}x{height}, it is at {Screen.width}x{Screen.height}.");
            return;
        }

        _firstRunTries++;
        _nextFirstRunTry = Time.realtimeSinceStartup + 3f;
        var size = new Resolution { width = width, height = height, refreshRate = Screen.currentResolution.refreshRate };
        DawnSettingsManager.RenderSettingsManager.SetScreenResolution(size, true);
        Plugin.Logger.LogInfo($"First run: asked the game for {width}x{height}.");
    }

    private static bool _savedResolutionChecked;

    // When the game starts it falls back to a 16:9 size even though a wider one is saved in its
    // settings. Once, after start-up has settled, the saved size is put back.
    private static void RestoreSavedResolution()
    {
        if (_savedResolutionChecked) return;

        _savedResolutionChecked = true;
        var saved = DawnSettingsManager.RenderSettingsManager.GetIdolPrefResolution();
        if (saved.width <= 0 || saved.height <= 0) return;
        if (Screen.width == saved.width && Screen.height == saved.height) return;

        Plugin.Logger.LogInfo($"The game started at {Screen.width}x{Screen.height} with {saved.width}x{saved.height} saved, putting the saved size back.");
        DawnSettingsManager.RenderSettingsManager.SetScreenResolution(saved, false);
    }

    // Every launch, before it has loaded the player's settings, the game works out a 16:9 size from
    // the screen's height and switches to it, which shows black bars until something corrects it.
    // While it does that, the size it asks for is swapped for the wide one: the monitor's on the
    // first run, otherwise the size the window already has from last time.
    private static bool _pickingStartSize;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetInitialSettings))]
    public static void RenderSettingsManager_SetInitialSettings_Before()
    {
        _pickingStartSize = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetInitialSettings))]
    public static void RenderSettingsManager_SetInitialSettings_After()
    {
        _pickingStartSize = false;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    public static void Screen_SetResolution(ref int width, ref int height, ref bool fullscreen)
    {
        if (!_pickingStartSize) return;
        var wantedWidth = Plugin.MonitorResolutionSet.Value ? Screen.width : MonitorWidth;
        var wantedHeight = Plugin.MonitorResolutionSet.Value ? Screen.height : MonitorHeight;
        if (wantedHeight <= 0 || (float)wantedWidth / wantedHeight <= NativeAspect + 0.01f) return;
        if (width == wantedWidth && height == wantedHeight) return;

        Plugin.Logger.LogInfo($"Start-up: the game asked for {width}x{height}, kept at {wantedWidth}x{wantedHeight}.");
        width = wantedWidth;
        height = wantedHeight;
    }

    // The game makes that fall back as it loads the player's settings. Asking for the saved size
    // straight after, in the same frame, means the 16:9 size is never shown.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.ResetAllSettingsFromPrefs))]
    public static void RenderSettingsManager_ResetAllSettingsFromPrefs()
    {
        if (!IdolPrefs.s_prefsInitialized || !Plugin.MonitorResolutionSet.Value) return;
        var saved = DawnSettingsManager.RenderSettingsManager.GetIdolPrefResolution();
        if (saved.width <= 0 || saved.height <= 0) return;

        Plugin.Logger.LogInfo($"The game loaded its settings with {saved.width}x{saved.height} saved, asking for that size.");
        DawnSettingsManager.RenderSettingsManager.SetScreenResolution(saved, false);
    }

    // The game sets VSync from its own saved value at start-up and from its settings screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetVSync))]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetVSyncNow))]
    public static void RenderSettingsManager_SetVSync()
    {
        Plugin.ApplyFrameRate();
    }

    // The row the game calls "Frame Rate Limit" is its VSync switch, which the VSync setting replaces.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AdvancedVideoUI), nameof(AdvancedVideoUI.Setup))]
    [HarmonyPatch(typeof(AdvancedVideoUI), nameof(AdvancedVideoUI.LoadAdvancedSettings))]
    public static void AdvancedVideoUI_HideVSyncRow(AdvancedVideoUI __instance)
    {
        var row = __instance.m_VSyncUI;
        if (!row)
        {
            Plugin.Logger.LogWarning("The game's VSync row was not found, so it stays in its settings menu.");
            return;
        }

        row.gameObject.SetActive(false);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SplashScreenWindow), nameof(SplashScreenWindow.Awake))]
    [HarmonyPatch(typeof(SplashScreenWindow), nameof(SplashScreenWindow.GetSplashNext))]
    [HarmonyPatch(typeof(SplashScreenWindow), nameof(SplashScreenWindow.StartSplash))]
    public static void SplashScreenWindow_Skip(SplashScreenWindow __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        __instance.m_continue = true;
        __instance.m_fadeTime = 0;
        __instance.m_transitionTime = 0;
        __instance.m_splashScreenTime = 0;
        __instance.m_waitStepTime = 0;
    }

    // Field of View: a percentage on top of whatever the game asks for. The main menu is left alone.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Camera), "set_fieldOfView")]
    public static void Camera_SetFieldOfView(Camera __instance, ref float value)
    {
        if (__instance.name.Contains("MainMenu", StringComparison.OrdinalIgnoreCase)) return;

        GameFovs[__instance.GetInstanceID()] = value;
        value += value * Plugin.FieldOfView.Value / 100f;
    }

    internal static void RefreshFieldOfView()
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<Camera>()))
        {
            var camera = o.TryCast<Camera>();
            if (!camera || !GameFovs.TryGetValue(camera.GetInstanceID(), out var fov)) continue;

            // Setting it goes through the patch above, which adds the percentage.
            camera.fieldOfView = fov;
        }
    }

    internal static void ApplyPostProcessing()
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<PostProcessingBehaviour>()))
        {
            var effects = o.TryCast<PostProcessingBehaviour>();
            if (!effects || !effects.profile) continue;

            effects.profile.vignette.enabled = Plugin.Vignette.Value;
            effects.profile.chromaticAberration.enabled = Plugin.Chromatic.Value;
        }
    }
}
