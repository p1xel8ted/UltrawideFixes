using Il2CppInterop.Runtime.InteropTypes.Arrays;
using UnityEngine.Timeline;

namespace RoguePrinceOfPersia;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

#if DEBUG
    // Test runs can pretend the monitor is another size.
    internal static int TestWidth;
    internal static int TestHeight;

    private static int MonitorWidth => TestWidth > 0 ? TestWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestHeight > 0 ? TestHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // ---- Resolution list ----

    private static int MonitorIndex(VideoSettings settings)
    {
        var list = settings._resolutions;
        if (list == null) return -1;

        for (var i = 0; i < list.Length; i++)
        {
            if (list[i].width == MonitorWidth && list[i].height == MonitorHeight) return i;
        }

        return -1;
    }

    // The game lists the sizes Windows reports. The monitor's own size goes on the end if it is
    // missing, before the game builds its menu choices from the list.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.InitSupportedResolutions))]
    public static void VideoSettings_InitSupportedResolutions(VideoSettings __instance)
    {
        var list = __instance._resolutions;
        if (list == null || MonitorIndex(__instance) >= 0) return;

        var longer = new Il2CppStructArray<Resolution>(list.Length + 1);
        for (var i = 0; i < list.Length; i++)
        {
            longer[i] = list[i];
        }

        longer[list.Length] = new Resolution { width = MonitorWidth, height = MonitorHeight, refreshRateRatio = Screen.currentResolution.refreshRateRatio };
        __instance._resolutions = longer;
        Plugin.Logger.LogInfo($"Added {MonitorWidth}x{MonitorHeight} to the game's resolution list.");
    }

    // The game's default is the biggest size in the list, which can be larger than the monitor.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.OnEnable))]
    public static void VideoSettings_OnEnable(VideoSettings __instance)
    {
        var index = MonitorIndex(__instance);
        if (index < 0 || __instance.resolutionSetting == null) return;

        __instance.resolutionSetting._defaultValue = index;
    }

    // On the fix's first run, switch to the monitor's size once the game has loaded its settings, and save it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.Load))]
    public static void VideoSettings_Load(VideoSettings __instance)
    {
        if (Plugin.MonitorResolutionSet.Value) return;

        var setting = __instance.resolutionSetting;
        var index = MonitorIndex(__instance);
        if (setting == null || index < 0)
        {
            Plugin.Logger.LogWarning("First run: the monitor's size was not found in the game's settings, resolution left alone.");
            return;
        }

        setting.value = index;
        setting.Save();
        PlayerPrefs.Save();
        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Logger.LogInfo($"First run: resolution set to {MonitorWidth}x{MonitorHeight}.");
    }

    // ---- Canvas scaling ----

    private static readonly Dictionary<int, (CanvasScaler scaler, float match)> Scalers = new();

    // A few canvases scale by width (or half and half), so on a wide screen they draw too big.
    // On a screen wider than 16:9 they scale by height instead, like the rest of the game's UI.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        // Each button hint bar has its own canvas, so this is also where they are picked up.
        AddHintBar(__instance.transform);

        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize || __instance.screenMatchMode != CanvasScaler.ScreenMatchMode.MatchWidthOrHeight) return;

        var canvas = __instance.GetComponent<Canvas>();
        if (!canvas || !canvas.isRootCanvas) return;

        var id = __instance.GetInstanceID();
        if (!Scalers.ContainsKey(id))
        {
            Scalers[id] = (__instance, __instance.matchWidthOrHeight);
        }

        ApplyScaler(id);
    }

    private static void ApplyScaler(int id)
    {
        var (scaler, match) = Scalers[id];
        if (!scaler) return;

        var wanted = ScreenAspect > NativeAspect ? 1f : match;
        if (!Mathf.Approximately(scaler.matchWidthOrHeight, wanted))
        {
            scaler.matchWidthOrHeight = wanted;
        }
    }

    // ---- UI Aspect ----

    // Scenes holding the in-game HUD: health and weapons, currency, run timer, notifications, objectives, boss bar.
    private static readonly string[] HudScenes = ["playerhud", "currencyviewer", "runtimerhud", "notificationhud", "objectivenarrahud", "bosshud"];

    // Each HUD piece with the anchors the game gave it.
    private static readonly Dictionary<int, (RectTransform piece, Vector2 min, Vector2 max)> HudPieces = new();

    private static void FindHud(Scene scene)
    {
        // The hub's currency (top right) and level gauge (bottom left) belong to the main menu scene.
        if (scene.name == "UIInGameMainMenu")
        {
            var corners = 0;
            foreach (var root in scene.GetRootGameObjects())
            {
                var view = root.transform.Find("CurrencyUIOasisPrefab/CurrencyView");
                if (!view) continue;

                foreach (var name in new[] { "RightTopCorner", "LeftBottomCorner" })
                {
                    var piece = view.Find(name)?.GetComponent<RectTransform>();
                    if (!piece) continue;

                    HudPieces[piece.GetInstanceID()] = (piece, piece.anchorMin, piece.anchorMax);
                    corners++;
                }
            }

            if (corners < 2)
            {
                Plugin.Logger.LogWarning("The hub's currency or level gauge was not found, UI Aspect will not move it.");
            }

            ApplyUiAspect();
            return;
        }

        if (!HudScenes.Contains(scene.name.ToLowerInvariant())) return;

        var found = 0;
        foreach (var root in scene.GetRootGameObjects())
        {
            if (!root.GetComponent<Canvas>()) continue;

            for (var i = 0; i < root.transform.childCount; i++)
            {
                var piece = root.transform.GetChild(i).TryCast<RectTransform>();
                if (!piece) continue;

                HudPieces[piece.GetInstanceID()] = (piece, piece.anchorMin, piece.anchorMax);
                found++;
            }
        }

        if (found == 0)
        {
            Plugin.Logger.LogWarning($"No HUD found in scene '{scene.name}', UI Aspect will not move it.");
        }

        ApplyUiAspect();
    }

    // The HUD sits at the screen edges. Its anchors are pulled in to the edges of the chosen shape.
    internal static void ApplyUiAspect()
    {
        var aspect = Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, AspectOf(Plugin.UiAspect.Value));
        var inset = Mathf.Max(0f, (1f - aspect / ScreenAspect) / 2f);
        var span = 1f - 2f * inset;

        foreach (var (piece, min, max) in HudPieces.Values)
        {
            if (!piece) continue;

            piece.anchorMin = new Vector2(inset + min.x * span, min.y);
            piece.anchorMax = new Vector2(inset + max.x * span, max.y);
        }
    }

    private static readonly Dictionary<int, (RectTransform row, Vector2 min, Vector2 max)> LoadingRows = new();

    // The "Loading" text and spinning icon sit in the bottom right corner. They always go to the corner
    // of the middle 16:9, whatever UI Aspect is set to.
    private static void FindLoadingRows(Scene scene)
    {
        AddLoadingRow(GameObject.Find("BootLoader")?.transform.Find("TransitionView/HorizontalLayout"));

        if (scene.name != "BlackLoadingScreen") return;

        foreach (var root in scene.GetRootGameObjects())
        {
            AddLoadingRow(root.transform.Find("ScreenContent/Layout"));
        }
    }

    private static void AddLoadingRow(Transform item)
    {
        var row = item ? item.GetComponent<RectTransform>() : null;
        if (!row || LoadingRows.ContainsKey(row.GetInstanceID())) return;

        LoadingRows[row.GetInstanceID()] = (row, row.anchorMin, row.anchorMax);
        Plugin.Logger.LogInfo($"Loading indicator '{row.parent?.name}/{row.name}' kept to 16:9.");
        FitLoadingRows();
    }

    private static void FitLoadingRows()
    {
        var inset = Mathf.Max(0f, (1f - NativeAspect / ScreenAspect) / 2f);
        var span = 1f - 2f * inset;
        foreach (var (row, min, max) in LoadingRows.Values)
        {
            if (!row) continue;

            row.anchorMin = new Vector2(inset + min.x * span, min.y);
            row.anchorMax = new Vector2(inset + max.x * span, max.y);
        }
    }

    private static readonly Dictionary<int, (RectTransform band, Vector2 min, Vector2 max)> BannerBands = new();

    // The band behind the zone name banner ("THE OASIS") stays across the whole screen when UI Aspect pulls the HUD in.
    // The banners are made while playing, so they are looked for each frame while the notification area is up.
    private static void StretchBannerBands()
    {
        var narrowed = Plugin.UiAspect.Value != "Auto" && ScreenAspect > AspectOf(Plugin.UiAspect.Value) + 0.01f;
        foreach (var (piece, _, _) in HudPieces.Values)
        {
            if (!piece || piece.name != "NotificationView" || !piece.gameObject.activeInHierarchy) continue;

            var screenBox = TopCanvas(piece);
            if (!screenBox) continue;

            foreach (var band in piece.GetComponentsInChildren<RectTransform>())
            {
                if (band.name != "Gradient") continue;

                var id = band.GetInstanceID();
                if (!BannerBands.ContainsKey(id))
                {
                    BannerBands[id] = (band, band.offsetMin, band.offsetMax);
                }

                var (_, min, max) = BannerBands[id];
                if (narrowed)
                {
                    ToScreenEdges(band, screenBox);
                }
                else if (band.offsetMin != min || band.offsetMax != max)
                {
                    band.offsetMin = min;
                    band.offsetMax = max;
                }
            }
        }
    }

    // Moves the left and right edges of a picture out to the edges of the screen.
    private static void ToScreenEdges(RectTransform item, RectTransform screenBox)
    {
        var scale = item.lossyScale.x;
        if (scale <= 0f) return;

        screenBox.GetWorldCorners(Corners);
        var screenLeft = Corners[0].x;
        var screenRight = Corners[2].x;
        item.GetWorldCorners(Corners);
        var addLeft = (Corners[0].x - screenLeft) / scale;
        var addRight = (screenRight - Corners[2].x) / scale;
        if (Mathf.Abs(addLeft) < 0.5f && Mathf.Abs(addRight) < 0.5f) return;

        item.offsetMin = new Vector2(item.offsetMin.x - addLeft, item.offsetMin.y);
        item.offsetMax = new Vector2(item.offsetMax.x + addRight, item.offsetMax.y);
    }

    // ---- Intro skip ----

    private static readonly List<PlayableDirector> Intros = [];

    // The health warning ("SplashScreen") and the logos shown after a save loads ("SponsorsTravelingHub")
    // are timelines. When one ends, the game moves on by itself.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TimelineEvents), nameof(TimelineEvents.Awake))]
    public static void TimelineEvents_Awake(TimelineEvents __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        var director = __instance.GetComponent<PlayableDirector>();
        var name = director && director.playableAsset ? director.playableAsset.name : "";
        if (name.StartsWith("SplashScreen") || name.StartsWith("SponsorsTraveling"))
        {
            Intros.Add(director);
        }
    }

    // Once it is playing, jump to where the game's own skip button takes it: the end of its last skip clip.
    private static void SkipIntros()
    {
        for (var i = Intros.Count - 1; i >= 0; i--)
        {
            var director = Intros[i];
            if (!director)
            {
                Intros.RemoveAt(i);
                continue;
            }

            if (director.state != PlayState.Playing) continue;

            var end = SkipPoint(director);
            if (director.time < end)
            {
                director.time = end;
                Plugin.Logger.LogInfo($"Skipped '{director.playableAsset.name}' to {end:F1}s.");
            }

            Intros.RemoveAt(i);
        }
    }

    private static double SkipPoint(PlayableDirector director)
    {
        var end = 0d;
        var timeline = director.playableAsset.TryCast<TimelineAsset>();
        if (timeline)
        {
            for (var t = 0; t < timeline.outputTrackCount; t++)
            {
                var track = timeline.GetOutputTrack(t);
                if (track.TryCast<InputSkipTrack>() == null || track.m_Clips == null) continue;

                for (var c = 0; c < track.m_Clips.Count; c++)
                {
                    end = Math.Max(end, track.m_Clips[c].end);
                }
            }
        }

        return end > 0d ? end : director.duration - 0.1d;
    }

    // ---- Post-processing ----

    // The game's own on/off state of each effect, so turning a toggle back on restores it.
    private static readonly Dictionary<int, bool> GameStates = new();

    private static bool GameState(int id, bool current)
    {
        if (!GameStates.TryGetValue(id, out var state))
        {
            GameStates[id] = state = current;
        }

        return state;
    }

    private static void SetEffect(VolumeComponent effect, bool on)
    {
        effect.active = on && GameState(effect.GetInstanceID(), effect.active);
    }

    private static void SetEffect<T>(VolumeProfile profile, bool on) where T : VolumeComponent
    {
        if (profile.TryGet<T>(out var effect))
        {
            SetEffect(effect, on);
        }
    }

    // The game ships these switched off in every area, so on means switch them on.
    private static void ForceEffect<T>(VolumeProfile profile, bool on) where T : VolumeComponent
    {
        if (profile.TryGet<T>(out var effect))
        {
            effect.active = on;
        }
    }

    private static void SetController<T>(bool on) where T : Behaviour
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<T>()))
        {
            var controller = o.TryCast<T>();
            if (!controller) continue;

            controller.enabled = on && GameState(controller.GetInstanceID(), controller.enabled);
        }
    }

    internal static void ApplyPostProcessing()
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<Volume>()))
        {
            var volume = o.TryCast<Volume>();
            if (!volume) continue;

            var profile = volume.HasInstantiatedProfile() ? volume.profile : volume.sharedProfile;
            if (!profile) continue;

            SetEffect<Bloom>(profile, Plugin.Bloom.Value);
            ForceEffect<ChromaticAberration>(profile, Plugin.ChromaticAberration.Value);
            SetEffect<ColorAdjustments>(profile, Plugin.ColorAdjustments.Value);
            ForceEffect<FilmGrain>(profile, Plugin.FilmGrain.Value);
            SetEffect<Vignette>(profile, Plugin.Vignette.Value);

            if (profile.TryGet<DepthOfField>(out var depth))
            {
                depth.active = Plugin.DepthOfField.Value;
                if (Plugin.DepthOfField.Value)
                {
                    depth.aperture.value = Plugin.DepthOfFieldAperture.Value;
                    depth.focusDistance.value = Plugin.DepthOfFieldFocusDistance.Value;
                    depth.highQualitySampling.value = true;
                }
            }
        }

        SetController<FogController>(Plugin.Fog.Value);
        SetController<NogaiFogController>(Plugin.Fog.Value);
        SetController<LightShaftController>(Plugin.LightShafts.Value);
        SetController<SmokyBiColorController>(Plugin.SmokyColor.Value);
        SetController<OutlinePostProcessController>(Plugin.Outlines.Value);
    }

    // ---- Clean Menu ----

    private static MainMenuUIView _mainMenu;

    // Each time the main menu opens the game turns the patch notes and social links back on.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainMenuUIView), nameof(MainMenuUIView.OnMainMenuEnter))]
    public static void MainMenuUIView_OnMainMenuEnter(MainMenuUIView __instance)
    {
        _mainMenu = __instance;
        ApplyCleanMenu();
    }

    private class HintBar
    {
        public HorizontalLayoutGroup Row;
        public RectTransform ScreenBox;
        public RectTransform Background;
        public int Left;
        public int Right;
        public Vector2 BackgroundMin;
        public Vector2 BackgroundMax;
    }

    private static readonly Dictionary<int, HintBar> HintBars = new();
    private static readonly Il2CppStructArray<Vector3> Corners = new(4);

    // Button hint bars ("Confirm", "Back" and so on), picked up as they turn on, including menus built while playing (the workshop).
    private static void AddHintBar(Transform bar)
    {
        if (bar.name != "InputFrame" && bar.name != "InputHints") return;

        var row = bar.Find("Hrz Layout Group")?.GetComponent<HorizontalLayoutGroup>();
        if (!row || HintBars.ContainsKey(row.GetInstanceID())) return;

        var screenBox = TopCanvas(bar);
        if (!screenBox) return;

        // The bar's own picture: "Image" in the row, or "Separator" beside it on the saves screen.
        var background = (row.transform.Find("Image") ?? bar.Find("Separator"))?.GetComponent<RectTransform>();
        HintBars[row.GetInstanceID()] = new HintBar
        {
            Row = row,
            ScreenBox = screenBox,
            Background = background,
            Left = row.padding.left,
            Right = row.padding.right,
            BackgroundMin = background ? background.offsetMin : Vector2.zero,
            BackgroundMax = background ? background.offsetMax : Vector2.zero
        };
        Plugin.Logger.LogInfo($"Found button hints '{bar.parent?.name}/{bar.name}' in '{bar.gameObject.scene.name}'.");
    }

    // The outermost canvas above this object, which covers the whole screen.
    private static RectTransform TopCanvas(Transform t)
    {
        RectTransform top = null;
        for (; t; t = t.parent)
        {
            if (t.GetComponent<Canvas>())
            {
                top = t.GetComponent<RectTransform>();
            }
        }

        return top;
    }

    // Rows as wide as the screen have their buttons moved in to the middle 16:9. Rows on a 16:9 panel
    // (the map, the workshop) keep their buttons, and the bar behind them is stretched out to the screen edges.
    internal static void FitHintBars()
    {
        var inset = Mathf.Max(0f, (1f - NativeAspect / ScreenAspect) / 2f);
        foreach (var hint in HintBars.Values)
        {
            var row = hint.Row;
            if (!row || !hint.ScreenBox || !row.isActiveAndEnabled) continue;

            var rowBox = row.GetComponent<RectTransform>();
            var fullWidth = hint.ScreenBox.rect.width > 0f && Mathf.Abs(rowBox.rect.width - hint.ScreenBox.rect.width) < 1f;
            var margin = fullWidth ? Mathf.RoundToInt(rowBox.rect.width * inset) : 0;
            if (row.padding.left != hint.Left + margin || row.padding.right != hint.Right + margin)
            {
                row.padding.left = hint.Left + margin;
                row.padding.right = hint.Right + margin;
                LayoutRebuilder.MarkLayoutForRebuild(rowBox);
            }

            StretchBackground(hint, fullWidth);
        }
    }

    private static void StretchBackground(HintBar hint, bool fullWidth)
    {
        var background = hint.Background;
        var holder = background ? background.parent?.GetComponent<RectTransform>() : null;
        if (!holder) return;

        var min = hint.BackgroundMin;
        var max = hint.BackgroundMax;
        if (!fullWidth && holder.lossyScale.x > 0f)
        {
            hint.ScreenBox.GetWorldCorners(Corners);
            var screenLeft = Corners[0].x;
            var screenRight = Corners[2].x;
            holder.GetWorldCorners(Corners);
            min.x -= (Corners[0].x - screenLeft) / holder.lossyScale.x;
            max.x += (screenRight - Corners[2].x) / holder.lossyScale.x;
        }

        if (Vector2.Distance(background.offsetMin, min) < 0.5f && Vector2.Distance(background.offsetMax, max) < 0.5f) return;

        background.offsetMin = min;
        background.offsetMax = max;
    }

    internal static void ApplyCleanMenu()
    {
        if (!_mainMenu) return;

        var hide = Plugin.CleanMenu.Value;
        if (_mainMenu.socialsGameObject)
        {
            _mainMenu.socialsGameObject.SetActive(!hide);
        }

        if (_mainMenu.patchNotesButton)
        {
            _mainMenu.patchNotesButton.SetActive(!hide);
        }

        // The news panel and credits button are not kept by the menu, so they are looked up by name.
        var found = false;
        foreach (var item in _mainMenu.transform.root.GetComponentsInChildren<Transform>(true))
        {
            if (item.name != "NewsPanel" && item.name != "Button Credits") continue;

            found = true;
            var go = item.gameObject;
            go.SetActive(!hide && GameState(go.GetInstanceID(), go.activeSelf));
        }

        if (!found)
        {
            Plugin.Logger.LogWarning("Clean Menu: the news panel and credits button were not found.");
        }
    }

    // ---- Straight into play ----

    private static WaitMainMenuUIView _title;
    private static bool _titlePassed;
    private static bool _gameStarted;
    private static float _titleSince;
    private static float _menuSince;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(WaitMainMenuUIView), nameof(WaitMainMenuUIView.OnEnable))]
    public static void WaitMainMenuUIView_OnEnable(WaitMainMenuUIView __instance)
    {
        _title = __instance;
    }

    // True once the screen has been up for half a second, so the game has finished bringing it in.
    private static bool UpFor(ref float since, bool up)
    {
        if (!up)
        {
            since = 0f;
            return false;
        }

        if (since == 0f)
        {
            since = Time.realtimeSinceStartup;
        }

        return Time.realtimeSinceStartup - since > 0.5f;
    }

    // The Play button is "Button New Run". Submitting it is the same as pressing Enter on it.
    private static void PressPlay()
    {
        foreach (var item in _mainMenu.transform.root.GetComponentsInChildren<Transform>(true))
        {
            if (item.name != "Button New Run") continue;

            var button = item.GetComponent<Doozy.Runtime.UIManager.Components.UIButton>();
            if (!button || !button.isActiveAndEnabled) continue;

            Plugin.Logger.LogInfo("Pressing Play on the main menu.");
            button.OnSubmit(new UnityEngine.EventSystems.BaseEventData(UnityEngine.EventSystems.EventSystem.current));
            return;
        }

        Plugin.Logger.LogWarning("Auto Start Game: the Play button was not found on the main menu.");
    }

    // Each step runs once per launch, the first time its screen comes up, the way the player's own press would.
    private static void GoStraightIn()
    {
        if (Plugin.SkipPressAnyKey.Value && !_titlePassed && _title)
        {
            var prompt = _title.pressAnyKeyGameObject;
            if (UpFor(ref _titleSince, prompt && prompt.activeInHierarchy && !_title.didPressAnyButton))
            {
                _titlePassed = true;
                Plugin.Logger.LogInfo("Skipping \"Press any key\".");
                _title.OnButtonPressed(null);
            }
        }

        if (Plugin.AutoStartGame.Value && !_gameStarted && _mainMenu)
        {
            if (UpFor(ref _menuSince, _mainMenu.isActiveAndEnabled))
            {
                _gameStarted = true;
                PressPlay();
            }
        }
    }

    // ---- Every scene and frame ----

    internal static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        FindHud(scene);
        FindLoadingRows(scene);
        ApplyPostProcessing();
    }

    private static int _lastWidth;
    private static int _lastHeight;

    internal static void LateUpdate()
    {
        SkipIntros();
        GoStraightIn();

        // Checked every frame: a menu's width is only known once it has been laid out.
        FitHintBars();
        StretchBannerBands();

        if (Screen.width == _lastWidth && Screen.height == _lastHeight) return;

        _lastWidth = Screen.width;
        _lastHeight = Screen.height;
        foreach (var id in Scalers.Keys.ToArray())
        {
            ApplyScaler(id);
        }

        ApplyUiAspect();
        FitLoadingRows();
    }
}
