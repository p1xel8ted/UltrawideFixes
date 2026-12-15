using Il2CppInterop.Runtime.InteropTypes.Arrays;
using UnityEngine.Timeline;

namespace RoguePrinceOfPersia;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // ---- Resolution list ----

    // Resolution changes use the selected mode directly, while mode changes look it up in a table.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.OnFullscreenChanged))]
    public static void VideoSettings_OnFullscreenChanged(VideoSettings __instance) => UseBorderless(__instance);

    [HarmonyPrefix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.OnResolutionChanged))]
    public static void VideoSettings_OnResolutionChanged(VideoSettings __instance) => UseBorderless(__instance);

    private static void UseBorderless(VideoSettings __instance)
    {
        var mode = __instance._fullscreen;
        if (mode == null || mode.value != (int)FullScreenMode.ExclusiveFullScreen) return;

        mode.value = (int)FullScreenMode.FullScreenWindow;
        Plugin.Info($"Replaced exclusive fullscreen with borderless. The game now reports mode {mode.value}.");
    }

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
        if (list == null)
        {
            Plugin.Warn("The game supplied no resolution list.");
            return;
        }
        if (MonitorIndex(__instance) >= 0)
        {
            Plugin.Info($"The game already lists {MonitorWidth}x{MonitorHeight} among {list.Length} resolutions.");
            return;
        }

        var longer = new Il2CppStructArray<Resolution>(list.Length + 1);
        for (var i = 0; i < list.Length; i++)
        {
            longer[i] = list[i];
        }

        longer[list.Length] = new Resolution { width = MonitorWidth, height = MonitorHeight, refreshRateRatio = Screen.currentResolution.refreshRateRatio };
        __instance._resolutions = longer;
        Plugin.Info($"Added {MonitorWidth}x{MonitorHeight} to the game's resolution list.");
    }

    // The game's default is the biggest size in the list, which can be larger than the monitor.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.OnEnable))]
    public static void VideoSettings_OnEnable(VideoSettings __instance)
    {
        var index = MonitorIndex(__instance);
        if (index < 0 || __instance.resolutionSetting == null) return;

        __instance.resolutionSetting.SetDefaultValue(index);
        Plugin.Info($"Set the game's default resolution to index {index} ({MonitorWidth}x{MonitorHeight}).");
    }

    // On the fix's first run, switch to the monitor's size once the game has loaded its settings, and save it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoSettings), nameof(VideoSettings.Load))]
    public static void VideoSettings_Load(VideoSettings __instance)
    {
        if (Plugin.MonitorResolutionSet.Value)
        {
            Plugin.Info($"First-run setup is complete. Keeping the saved resolution '{PlayerPrefs.GetString("video/resolution", "unset")}'.");
            return;
        }

        var setting = __instance.resolutionSetting;
        var index = MonitorIndex(__instance);
        if (setting == null || index < 0)
        {
            Plugin.Warn("First run: the monitor's size was not found in the game's settings, resolution left alone.");
            return;
        }

        Plugin.Info($"The game loaded resolution index {setting.value}. The monitor is index {index}.");
        setting.value = index;
        setting.Save();
        PlayerPrefs.Save();
        var expected = $"{MonitorWidth}x{MonitorHeight}";
        var saved = PlayerPrefs.GetString(setting.id, "");
        if (setting.value != index || saved != expected)
        {
            Plugin.Warn($"First run expected {expected} at index {index}, got '{saved}' at {setting.value}. Will retry on the next load.");
            return;
        }

        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Info($"First run: resolution set to {MonitorWidth}x{MonitorHeight}.");
    }

    // ---- Canvas scaling ----

    private static readonly Dictionary<int, (CanvasScaler scaler, float match, Vector2 reference)> Scalers = new();

    // A few canvases scale by width (or half and half), so on a wide screen they draw too big.
    // On a screen wider than 16:9 they scale by height instead, like the rest of the game's UI.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.name.Contains("sinai", StringComparison.OrdinalIgnoreCase) ||
            __instance.transform.root.name.StartsWith("UniverseLib", StringComparison.OrdinalIgnoreCase)) return;

        // Each button hint bar has its own canvas, so this is also where they are picked up.
        AddHintBar(__instance.transform);

        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;

        var canvas = __instance.GetComponent<Canvas>();
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return;

        var id = __instance.GetInstanceID();
        if (!Scalers.ContainsKey(id))
        {
            Scalers[id] = (__instance, __instance.matchWidthOrHeight, __instance.referenceResolution);
        }

        ApplyScaler(id);
    }

    private static void ApplyScaler(int id)
    {
        var (scaler, match, reference) = Scalers[id];
        if (!scaler) return;

        var scene = scaler.gameObject.scene.name;
        var scalable = HudScenes.Contains(scene.ToLowerInvariant()) || scene.Contains("Menu", StringComparison.OrdinalIgnoreCase) || scene == "DialogueHUD";
        var target = scalable ? reference * (100f / Plugin.UiScale.Value) : reference;
        if (scaler.referenceResolution != target)
        {
            Plugin.Info($"Scaling {scene}/{scaler.name} from {scaler.referenceResolution} to {target} reference pixels.");
            scaler.referenceResolution = target;
        }

        if (scaler.screenMatchMode != CanvasScaler.ScreenMatchMode.MatchWidthOrHeight) return;
        var wanted = ScreenAspect > NativeAspect ? 1f : match;
        if (!Mathf.Approximately(scaler.matchWidthOrHeight, wanted))
        {
            Plugin.Info($"{scene}/{scaler.name} canvas match changed from {scaler.matchWidthOrHeight} to {wanted}.");
            scaler.matchWidthOrHeight = wanted;
        }
    }

    // ---- HUD Aspect ----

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
                Plugin.Warn("The hub's currency or level gauge was not found, HUD Aspect will not move it.");
            }

            ApplyHudAspect();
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
            Plugin.Warn($"No HUD found in scene '{scene.name}', HUD Aspect will not move it.");
        }

        ApplyHudAspect();
    }

    // The HUD sits at the screen edges. Its anchors are pulled in to the edges of the chosen shape.
    private static void ApplyHudAspect()
    {
        var aspect = Plugin.HudAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, AspectOf(Plugin.HudAspect.Value));
        var inset = Mathf.Max(0f, (1f - aspect / ScreenAspect) / 2f);
        var span = 1f - 2f * inset;
        Plugin.Info($"HUD Aspect {Plugin.HudAspect.Value} puts {HudPieces.Count} HUD anchors {inset:P1} from each edge.");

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
        Plugin.Info($"Loading indicator '{row.parent?.name}/{row.name}' kept to 16:9.");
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

    // The band behind the zone name banner ("THE OASIS") stays across the whole screen when HUD Aspect pulls the HUD in.
    // The banners are made while playing, so they are looked for each frame while the notification area is up.
    private static void StretchBannerBands()
    {
        var narrowed = Plugin.HudAspect.Value != "Auto" && ScreenAspect > AspectOf(Plugin.HudAspect.Value) + 0.01f;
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
        var director = __instance.GetComponent<PlayableDirector>();
        var name = director && director.playableAsset ? director.playableAsset.name : "";
        if (name.StartsWith("SplashScreen") || name.StartsWith("SponsorsTraveling"))
        {
            if (!Plugin.SkipIntro.Value)
            {
                Plugin.Info($"Playing {name} because Skip Intro is off.");
                return;
            }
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
                Plugin.Info($"Skipped '{director.playableAsset.name}' to {end:F1}s.");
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

    // Save menu visibility before Clean Menu hides a button.
    private static readonly Dictionary<int, bool> GameStates = new();

    private static bool GameState(int id, bool current)
    {
        if (!GameStates.TryGetValue(id, out var state))
        {
            GameStates[id] = state = current;
        }

        return state;
    }

    private static readonly Dictionary<int, (Behaviour controller, bool enabled)> Controllers = new();
    private static readonly Dictionary<int, (VolumeComponent component, ConfigEntry<string> choice)> Choices = new();
    private static readonly HashSet<string> Reported = new();
    private static bool _overrideVolume;

    private static ConfigEntry<string> ChoiceFor(VolumeComponent component)
    {
        var id = component.GetInstanceID();
        if (Choices.TryGetValue(id, out var known) && known.component) return known.choice;

        ConfigEntry<string> choice = component.GetIl2CppType().Name switch
        {
            "Bloom" => Plugin.Bloom,
            "ChromaticAberration" => Plugin.ChromaticAberration,
            "ColorAdjustments" => Plugin.ColorAdjustments,
            "DepthOfField" => Plugin.DepthOfField,
            "FilmGrain" => Plugin.FilmGrain,
            "Vignette" => Plugin.Vignette,
            "LiftGammaGain" => Plugin.LiftGammaGain,
            "ColorCurves" => Plugin.ColorCurves,
            "ChannelMixer" => Plugin.ChannelMixer,
            "ShadowsMidtonesHighlights" => Plugin.ShadowsMidtonesHighlights,
            _ => null
        };
        Choices[id] = (component, choice);
        return choice;
    }

    private sealed class Overrides
    {
        public readonly List<(VolumeComponent effect, bool active)> States = new();
        public DepthOfField Depth;
        public float Aperture;
        public float Distance;
        public bool Quality;
    }

    // Only change the inputs while URP blends this volume. The next camera sees the game's own values.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    private static void BeforeBlend(Il2CppSystem.Collections.Generic.List<VolumeComponent> __1, out Overrides __state)
    {
        __state = null;
        if (!_overrideVolume || __1 == null) return;

        for (var i = 0; i < __1.Count; i++)
        {
            var effect = __1[i];
            if (!effect) continue;

            var choice = ChoiceFor(effect);
            if (choice == null || choice.Value == "Game Default") continue;

            __state ??= new Overrides();
            var original = effect.active;
            __state.States.Add((effect, original));
            effect.active = choice.Value == "On";
            if (effect.active && choice == Plugin.DepthOfField)
            {
                var depth = effect.Cast<DepthOfField>();
                __state.Depth = depth;
                __state.Aperture = depth.aperture.value;
                __state.Distance = depth.focusDistance.value;
                __state.Quality = depth.highQualitySampling.value;
                depth.aperture.value = Plugin.DepthOfFieldAperture.Value;
                depth.focusDistance.value = Plugin.DepthOfFieldFocusDistance.Value;
                depth.highQualitySampling.value = true;
            }
            if (Reported.Add(choice.Definition.Key))
            {
                Plugin.Info($"Blending {choice.Definition.Key} with active changed from {original} to {effect.active}.");
            }
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    private static void AfterBlend(Overrides __state)
    {
        if (__state == null) return;
        foreach (var (effect, active) in __state.States)
        {
            effect.active = active;
        }
        var depth = __state.Depth;
        if (!depth) return;
        depth.aperture.value = __state.Aperture;
        depth.focusDistance.value = __state.Distance;
        depth.highQualitySampling.value = __state.Quality;
    }

    private static void SetController<T>(string mode) where T : Behaviour
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<T>()))
        {
            var controller = o.TryCast<T>();
            if (!controller || !controller.gameObject.scene.IsValid()) continue;

            var id = controller.GetInstanceID();
            var previous = controller.enabled;
            if (mode == "Game Default")
            {
                if (!Controllers.Remove(id, out var saved) || !saved.controller) continue;
                controller.enabled = saved.enabled;
            }
            else
            {
                if (!Controllers.TryGetValue(id, out var saved) || !saved.controller)
                {
                    Controllers[id] = (controller, previous);
                }
                controller.enabled = mode == "On";
            }

            Plugin.Info($"{typeof(T).Name} in {controller.gameObject.scene.name} was {previous}, now {controller.enabled} ({mode}).");
        }
    }

    internal static void ApplyPostProcessing()
    {
        Reported.Clear();
        _overrideVolume = new[] { Plugin.Bloom, Plugin.ChromaticAberration, Plugin.ColorAdjustments, Plugin.DepthOfField, Plugin.FilmGrain, Plugin.Vignette, Plugin.LiftGammaGain, Plugin.ColorCurves, Plugin.ChannelMixer, Plugin.ShadowsMidtonesHighlights }
            .Any(entry => entry.Value != "Game Default");
        Plugin.Info(_overrideVolume ? "Applying effect overrides when URP blends each volume." : "All volume effects follow the game.");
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
        FitMainMenu();
        ApplyCleanMenu();
    }

    private static float MenuAspect => Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, AspectOf(Plugin.UiAspect.Value));

    internal static void RefreshLayout()
    {
        foreach (var id in Scalers.Keys.ToArray())
        {
            ApplyScaler(id);
        }
        ApplyHudAspect();
        FitMainMenu();
        FitHintBars();
        // CanvasScaler updates its rect on the next frame after a live scale change.
        _menuLayoutFrame = Time.frameCount + 1;
    }

    // The menu anchors all three groups at the centre of a 1920-wide design.
    private static readonly Dictionary<int, (RectTransform group, float x)> MenuGroups = new();

    private static void FitMainMenu()
    {
        if (!_mainMenu) return;

        var panel = _mainMenu.transform.root.Find("View_MainMenu/Container/Container");
        if (!panel) return;

        var screen = TopCanvas(panel);
        if (!screen || screen.rect.width <= 0) return;
        var spread = Mathf.Max(0, screen.rect.width * MenuAspect / ScreenAspect * 0.5f - 960f);
        foreach (var name in new[] { "NewsPanel", "Socials", "Menu_Right" })
        {
            var group = panel.Find(name)?.GetComponent<RectTransform>();
            if (!group) continue;

            var id = group.GetInstanceID();
            if (!MenuGroups.TryGetValue(id, out var saved) || !saved.group)
            {
                saved = (group, group.anchoredPosition.x);
                MenuGroups[id] = saved;
            }
            var position = group.anchoredPosition;
            position.x = saved.x + (name == "Menu_Right" ? spread : -spread);
            group.anchoredPosition = position;
            Plugin.Info($"UI Aspect {Plugin.UiAspect.Value} placed {name} at {group.anchoredPosition.x:F0} from centre, originally {saved.x:F0}.");
        }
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
        Plugin.Info($"Found button hints '{bar.parent?.name}/{bar.name}' in '{bar.gameObject.scene.name}'.");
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

    // Full-width rows follow UI Aspect. Rows on a 16:9 panel
    // (the map, the workshop) keep their buttons, and the bar behind them is stretched out to the screen edges.
    private static void FitHintBars()
    {
        var inset = Mathf.Max(0f, (1f - MenuAspect / ScreenAspect) / 2f);
        foreach (var hint in HintBars.Values)
        {
            var row = hint.Row;
            if (!row || !hint.ScreenBox || !row.isActiveAndEnabled) continue;

            var rowBox = row.GetComponent<RectTransform>();
            var fullWidth = hint.ScreenBox.rect.width > 0f && Mathf.Abs(rowBox.rect.width - hint.ScreenBox.rect.width) < 1f;
            var margin = fullWidth ? Mathf.RoundToInt(rowBox.rect.width * inset) : 0;
            if (row.padding.left != hint.Left + margin || row.padding.right != hint.Right + margin)
            {
                Plugin.Info($"Button hints in {row.gameObject.scene.name} changed from {row.padding.left}/{row.padding.right} to {hint.Left + margin}/{hint.Right + margin}.");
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
        Plugin.Info($"Clean Menu will {(hide ? "hide" : "restore")} the main menu extras.");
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
            var original = GameState(go.GetInstanceID(), go.activeSelf);
            go.SetActive(!hide && original);
        }

        if (!found)
        {
            Plugin.Warn("Clean Menu: the news panel and credits button were not found.");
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

            Plugin.Info("Pressing Play on the main menu.");
            button.OnSubmit(new UnityEngine.EventSystems.BaseEventData(UnityEngine.EventSystems.EventSystem.current));
            return;
        }

        Plugin.Warn("Auto Start Game: the Play button was not found on the main menu.");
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
                Plugin.Info("Skipping \"Press any key\".");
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
        Plugin.Info($"Loaded {scene.name} ({mode}) at {Screen.width}x{Screen.height} {Screen.fullScreenMode}.");
        FindHud(scene);
        FindLoadingRows(scene);
        ApplyPostProcessing();
    }

    private static int _lastWidth;
    private static int _lastHeight;
    private static FullScreenMode _lastMode;
    private static int _menuLayoutFrame = -1;

    internal static void LateUpdate()
    {
        SkipIntros();
        GoStraightIn();

        // Checked every frame: a menu's width is only known once it has been laid out.
        FitHintBars();
        StretchBannerBands();

        if (_menuLayoutFrame >= 0 && Time.frameCount >= _menuLayoutFrame)
        {
            _menuLayoutFrame = -1;
            FitMainMenu();
        }

        if (Screen.width == _lastWidth && Screen.height == _lastHeight && Screen.fullScreenMode == _lastMode) return;

        _lastMode = Screen.fullScreenMode;

        _lastWidth = Screen.width;
        _lastHeight = Screen.height;
        Plugin.Info($"Game client is {_lastWidth}x{_lastHeight} {Screen.fullScreenMode}.");
        _menuLayoutFrame = Time.frameCount + 1;
        foreach (var id in Scalers.Keys.ToArray())
        {
            ApplyScaler(id);
        }

        ApplyHudAspect();
        FitLoadingRows();
    }
}
