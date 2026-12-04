namespace FANTASIANNeoDimension;

[HarmonyPatch]
public static class Patches
{
    // What each canvas and UI box was set to by the game, so a change can be undone.
    private static readonly Dictionary<int, CanvasScaler.ScreenMatchMode> GameScalerMode = new();
    private static readonly Dictionary<int, (Vector2 Min, Vector2 Max)> GameBoxAnchors = new();
    private static readonly Dictionary<int, (Vector2 Min, Vector2 Max)> GameHudAnchors = new();
    private static readonly Dictionary<int, float> GameLayerWidths = new();
    private static readonly Dictionary<int, AspectRatioFitter.AspectMode> GameFitterModes = new();
    private static Fan.PostEffect.EnemyEncountEffect_FX _encounter;
    private static List<(Transform Layer, float Game, float Written)> _encounterLayers;

    private const float GameAspect = 16f / 9f;

    // The title picture's own shape. The game keeps it this shape and centres it.
    private const float TitlePictureAspect = 2.1653333f;
    private static int _titlePlaced;

    // Menus whose pages pin their back button and title to the screen's corners.
    private static readonly (string Canvas, string Path)[] MenuRoots =
    [
        ("UnPausedFieldUICanvas", "CampMenuRoot"),
        ("UnPausedFieldUICanvas", "CampMenuRoot/MainMenuRoot"),
        ("UnPausedFieldUICanvas", "ItemShop"),
    ];

    // HUD pieces the game pins to the screen edges without using its safe area.
    // The title screen's are always kept to 16:9; the rest follow UI Aspect.
    // The menu button is not listed, so it stays at the screen's edge.
    private static readonly (string Canvas, string Path, bool Title)[] HudPieces =
    [
        ("FieldUICanvas", "FieldUIRoot/PlayerInfo", false),
        ("FieldUICanvas", "FieldUIRoot/MapNameRoot", false),
        ("FieldUICanvas", "FieldUIRoot/EventMessageRoot", false),
        ("UnPausedFieldUICanvas", "DimengeonUIRoot/DimensionObj", false),
        ("FFUICanvas", "FastForwardRoot", false),
        ("MasterCanvas", "TitleUIRoot/UpperLeftButtons", true),
        ("MasterCanvas", "TitleUIRoot/UpperRightButtons", true),
        ("MasterCanvas", "TitleUIRoot/VersionText", true),
    ];

    // The game only lists 16:9 and 16:10 sizes. The monitor's own size goes on the end.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameOption), nameof(GameOption.GetAvailableResolutions))]
    public static void GameOption_GetAvailableResolutions(ref Il2CppStructArray<Vector2Int> __result)
    {
        var sizes = new List<Vector2Int>();
        foreach (var size in __result)
        {
            sizes.Add(size);
        }

        var fromGame = sizes.Count;
        AddSize(sizes, Display.main.systemWidth, Display.main.systemHeight);
        if (sizes.Count == fromGame) return;

        __result = new Il2CppStructArray<Vector2Int>(sizes.ToArray());
        Plugin.Logger.LogInfo($"Resolution list: {fromGame} sizes from the game, {sizes.Count - fromGame} added.");
    }

    private static void AddSize(List<Vector2Int> sizes, int width, int height)
    {
        foreach (var listed in sizes)
        {
            if (listed.x == width && listed.y == height) return;
        }

        sizes.Add(new Vector2Int(width, height));
    }

    // First run only: start on the monitor's own resolution. After that the game's saved choice is left alone.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ScreenMonitor), nameof(ScreenMonitor.ApplyResolution))]
    public static void ScreenMonitor_ApplyResolution()
    {
        if (!SingletonMonoBehaviour<GameManager>.EnableInstance) return;

        var option = SingletonMonoBehaviour<GameManager>.Instance.gameOption;
        if (Plugin.MonitorResolutionSet.Value) return;

        option.SetResolution(Display.main.systemWidth, Display.main.systemHeight);
        SaveDataUtility.SaveSystemData();
        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Logger.LogInfo($"First run: resolution set to {Display.main.systemWidth}x{Display.main.systemHeight}.");
    }

    // Runs when the game notices the screen size has changed.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenMonitor), nameof(ScreenMonitor.UpdateScreenSizeImpl))]
    public static void ScreenMonitor_UpdateScreenSizeImpl()
    {
        RefreshUi();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        FitScaler(__instance);
    }

    // The game keeps parts of its UI inside the phone's safe area. Remember where each
    // of those boxes started so it can be moved again when UI Aspect changes.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SafeAreaBounds), nameof(SafeAreaBounds.Start))]
    public static void SafeAreaBounds_Start(SafeAreaBounds __instance)
    {
        var box = __instance.GetComponent<RectTransform>();
        GameBoxAnchors[__instance.GetInstanceID()] = (box.anchorMin, box.anchorMax);
        SetUiArea();
    }

    internal static void RefreshUi()
    {
        SetUiArea();
        PlaceHud();
        CoverBackdrops();

        foreach (var scaler in UnityEngine.Object.FindObjectsOfType<CanvasScaler>(true))
        {
            FitScaler(scaler);
        }

        foreach (var bounds in UnityEngine.Object.FindObjectsOfType<SafeAreaBounds>(true))
        {
            if (!GameBoxAnchors.TryGetValue(bounds.GetInstanceID(), out var anchors)) continue;

            var box = bounds.GetComponent<RectTransform>();
            box.anchorMin = anchors.Min;
            box.anchorMax = anchors.Max;
            bounds.CalculateSafeAreaBounds();
        }
    }

    // Menu backdrops are pictures sized from the screen's height at a fixed shape (about 2.17:1),
    // which leaves a strip uncovered at each side of a wider screen. Those are made to cover instead.
    private static void CoverBackdrops()
    {
        foreach (var fitter in UnityEngine.Object.FindObjectsOfType<AspectRatioFitter>(true))
        {
            var id = fitter.GetInstanceID();
            if (!GameFitterModes.TryGetValue(id, out var gameMode))
            {
                gameMode = fitter.aspectMode;
                GameFitterModes[id] = gameMode;
            }

            if (gameMode != AspectRatioFitter.AspectMode.HeightControlsWidth) continue;

            var parent = fitter.transform.parent == null ? null : fitter.transform.parent.TryCast<RectTransform>();
            if (parent == null || parent.rect.height <= 0f) continue;

            var wider = parent.rect.width / parent.rect.height > fitter.aspectRatio + 0.01f;
            var mode = wider ? AspectRatioFitter.AspectMode.EnvelopeParent : gameMode;
            if (fitter.aspectMode == mode) continue;

            fitter.aspectMode = mode;
        }
    }

    // Squeezes each listed HUD piece's anchors into the part of the screen UI Aspect allows.
    private static void PlaceHud()
    {
        var screen = Screen.width / (float)Screen.height;
        var hudInset = Mathf.Max(0f, (1f - UiAspect(screen) / screen) / 2f);
        var titleInset = Mathf.Max(0f, (1f - GameAspect / screen) / 2f);
        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>(true))
        {
            foreach (var (canvasName, path) in MenuRoots)
            {
                if (canvas.name != canvasName) continue;

                var menus = canvas.transform.Find(path);
                if (menus == null) continue;

                // Each page of a menu fills the screen; its back button and title are pinned to the page's corners.
                for (var page = 0; page < menus.childCount; page++)
                {
                    var pieces = menus.GetChild(page);
                    for (var i = 0; i < pieces.childCount; i++)
                    {
                        var piece = pieces.GetChild(i).TryCast<RectTransform>();
                        if (piece == null) continue;

                        var id = piece.GetInstanceID();
                        if (!GameHudAnchors.TryGetValue(id, out var anchors))
                        {
                            anchors = (piece.anchorMin, piece.anchorMax);
                            GameHudAnchors[id] = anchors;
                        }

                        if (anchors.Min.x != anchors.Max.x || (anchors.Min.x != 0f && anchors.Min.x != 1f)) continue;

                        piece.anchorMin = new Vector2(hudInset + anchors.Min.x * (1f - 2f * hudInset), anchors.Min.y);
                        piece.anchorMax = new Vector2(hudInset + anchors.Max.x * (1f - 2f * hudInset), anchors.Max.y);
                    }
                }
            }

            foreach (var (canvasName, path, title) in HudPieces)
            {
                var inset = title ? titleInset : hudInset;
                if (canvas.name != canvasName) continue;

                var found = canvas.transform.Find(path);
                if (found == null) continue;

                var piece = found.TryCast<RectTransform>();
                if (piece == null) continue;

                var id = piece.GetInstanceID();
                if (!GameHudAnchors.TryGetValue(id, out var anchors))
                {
                    anchors = (piece.anchorMin, piece.anchorMax);
                    GameHudAnchors[id] = anchors;
                }

                piece.anchorMin = new Vector2(inset + anchors.Min.x * (1f - 2f * inset), anchors.Min.y);
                piece.anchorMax = new Vector2(inset + anchors.Max.x * (1f - 2f * inset), anchors.Max.y);
            }
        }
    }

    // The title picture is a fixed shape, so a wider screen gets bars beside it, and past those
    // nothing is drawn at all. This makes it cover the screen, trimming its top and bottom.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Fan.UI.TitleUIController), nameof(Fan.UI.TitleUIController.Update))]
    public static void TitleUIController_Update(Fan.UI.TitleUIController __instance)
    {
        var picture = __instance.backgroungImageRt;
        if (picture == null || picture.parent == null) return;

        var size = picture.parent.GetComponent<RectTransform>().rect.size;
        if (size.y > 0f && size.x / size.y > TitlePictureAspect)
        {
            picture.sizeDelta = new Vector2(0f, size.x / TitlePictureAspect - size.y);
        }

        // Its corner buttons only exist once the title is up.
        var id = __instance.GetInstanceID();
        if (_titlePlaced == id) return;

        _titlePlaced = id;
        PlaceHud();
    }

    // The battle encounter effect builds its screen-sized pieces once, when the field loads, and
    // its camera keeps the screen shape it last drew with. After a resolution change both are out
    // of date, and its noise layers are a fixed size that stops short of a wide screen's edges.
    // Everything is brought up to date just before the effect plays.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Fan.PostEffect.EnemyEncountEffect_FX), nameof(Fan.PostEffect.EnemyEncountEffect_FX.Play))]
    public static void EnemyEncountEffect_FX_Play(Fan.PostEffect.EnemyEncountEffect_FX __instance)
    {
        FitEncounterEffect(__instance);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(EnemyEncountEffect_Fade), nameof(EnemyEncountEffect_Fade.Play))]
    public static void EnemyEncountEffect_Fade_Play(EnemyEncountEffect_Fade __instance)
    {
        FitEncounterEffect(__instance);
    }

    private static void FitEncounterEffect(EnemyEncountEffect effect)
    {
        var camera = effect.encountCamera;
        if (camera == null) return;

        camera.ResetAspect();
        effect.whiteBoardMesh = effect.CreateBoardMesh(0.1f);
        effect.blackBoardMesh = effect.CreateBoardMesh(0.9f);

        var spin = effect.TryCast<Fan.PostEffect.EnemyEncountEffect_FX>();
        if (spin == null) return;

        var depth = Mathf.Lerp(camera.nearClipPlane, camera.farClipPlane, 0.1f);
        var centre = camera.ScreenToWorldPoint(new Vector3(Screen.width * 0.5f, Screen.height * 0.5f, depth));
        spin.defaultCapturedInvTransform = Matrix4x4.Translate(centre).inverse;

        _encounter = spin;
        _encounterLayers = null;
    }

    // The effect's flashes and noise layers are a fixed size that stops short of a wide screen's
    // edges, and its animation sets some of their sizes every frame. So they are stretched here,
    // after the animation has run. The spinning rings are left round.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AppDelegate), nameof(AppDelegate.LateUpdate))]
    public static void AppDelegate_LateUpdate()
    {
        if (_encounter == null) return;

        var pieces = _encounter.effectObj;
        if (pieces == null || !pieces.activeInHierarchy) return;

        var stretch = Mathf.Max(1f, Screen.width / (float)Screen.height / GameAspect);
        if (_encounterLayers == null)
        {
            _encounterLayers = new List<(Transform Layer, float Game, float Written)>();
            foreach (var layer in pieces.GetComponentsInChildren<MeshRenderer>(true))
            {
                if (layer.name.StartsWith("FX_Encount")) continue;

                var id = layer.GetInstanceID();
                if (!GameLayerWidths.TryGetValue(id, out var width))
                {
                    width = layer.transform.localScale.x;
                    GameLayerWidths[id] = width;
                }

                _encounterLayers.Add((layer.transform, width, float.NaN));
            }
        }

        for (var i = 0; i < _encounterLayers.Count; i++)
        {
            var (layer, game, written) = _encounterLayers[i];
            if (layer == null) continue;

            // A width other than the one set here last frame means the animation has set it again.
            var scale = layer.localScale;
            if (scale.x != written)
            {
                game = scale.x;
            }

            layer.localScale = new Vector3(game * stretch, scale.y, scale.z);
            _encounterLayers[i] = (layer, game, layer.localScale.x);
        }
    }

    // Most canvases scale with the screen's width, which makes the UI too big to fit on a wide screen.
    // Expand scales by height there, and the game's dialogue code already allows for it.
    private static void FitScaler(CanvasScaler scaler)
    {
        if (scaler.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;

        var id = scaler.GetInstanceID();
        if (!GameScalerMode.TryGetValue(id, out var gameMode))
        {
            gameMode = scaler.screenMatchMode;
            GameScalerMode[id] = gameMode;
        }

        if (gameMode != CanvasScaler.ScreenMatchMode.MatchWidthOrHeight) return;

        var designed = scaler.referenceResolution.x / scaler.referenceResolution.y;
        var screen = Screen.width / (float)Screen.height;
        var mode = screen > designed + 0.01f ? CanvasScaler.ScreenMatchMode.Expand : gameMode;
        if (scaler.screenMatchMode == mode) return;

        scaler.screenMatchMode = mode;
    }

    // Tells the game its safe area is the middle part of the screen that UI Aspect allows.
    // With the safe area switched on, the game lets backdrops run past it by itself.
    private static void SetUiArea()
    {
        var screen = Screen.width / (float)Screen.height;
        var ui = UiAspect(screen);
        if (ui >= screen - 0.01f)
        {
            var whole = Screen.safeArea;
            ScreenMonitor.SafeArea = whole;
            ScreenMonitor.IsSafeAreaEnable = whole.x > 0f || whole.y > 0f;
            return;
        }

        var width = Screen.height * ui;
        ScreenMonitor.SafeArea = new Rect((Screen.width - width) / 2f, 0f, width, Screen.height);
        ScreenMonitor.IsSafeAreaEnable = true;
    }

    private static float UiAspect(float screen)
    {
        if (Plugin.UiAspect.Value == "Auto") return screen;

        return Mathf.Min(AspectOf(Plugin.UiAspect.Value), screen);
    }

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // Ends each studio logo before it shows anything.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(DeveloperLogo._Show_d__5), nameof(DeveloperLogo._Show_d__5.MoveNext))]
    public static bool DeveloperLogo_Show(ref bool __result)
    {
        if (!Plugin.SkipIntro.Value) return true;

        __result = false;
        return false;
    }
}
