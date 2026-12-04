namespace DrovaForsakenKin;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;
    private const string MainMenuCamera = "WorldCam_Extra";
    private const string MainMenuScene = "Scene_MainMenu";

    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;

    // The widths the game gave each pixel camera, and the widths this fix last wrote.
    private static readonly Dictionary<int, int> GameWidths = new();
    private static readonly Dictionary<int, int> OurWidths = new();
    private static readonly List<PixelCamBhvr> PixelCams = [];
    private static readonly List<Canvas> UiCanvases = [];

    // The scale the game gave each UI canvas, and the scale this fix last wrote.
    private static readonly Dictionary<int, (float game, float ours)> UiScales = new();
    private static readonly Dictionary<int, float> FogWidths = new();

    // Where the game put each top-level UI piece (left and right edge offsets), and what this fix last wrote.
    private static readonly Dictionary<int, (float gameLeft, float gameRight, float ourLeft, float ourRight)> UiPieces = new();

    private static float _nextSearch;
    private static bool _resolutionAddLogged;

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    // The game sizes its pixel cameras for 16:9 (1920x1080 at most) and boxes anything wider.
    // Each frame their width is set to match the screen instead, so the world, the UI camera
    // and the cameras that follow them all fill it.
    internal static void LateUpdate()
    {
        if (Time.unscaledTime >= _nextSearch)
        {
            _nextSearch = Time.unscaledTime + 2f;
            FindObjects();
        }

        var aspect = ScreenAspect;
        foreach (var behaviour in PixelCams)
        {
            if (!behaviour || behaviour._pixelCams == null) continue;

            foreach (var cam in behaviour._pixelCams)
            {
                if (cam) Size(cam, aspect);
            }
        }

        PlaceUi(aspect);
    }

    private static void Size(PixelPerfectCamera cam, float aspect)
    {
        var id = cam.GetInstanceID();
        var width = cam.refResolutionX;

        // Anything other than what this fix last wrote is the game setting its own width again.
        if (!OurWidths.TryGetValue(id, out var ours) || ours != width)
        {
            GameWidths[id] = width;
        }

        var game = GameWidths[id];
        var wanted = game;
        var menuBoxed = cam.name == MainMenuCamera;
        if (!menuBoxed && aspect > (float)game / cam.refResolutionY + 0.01f)
        {
            wanted = Mathf.RoundToInt(cam.refResolutionY * aspect);
        }

        OurWidths[id] = wanted;
        if (width != wanted)
        {
            cam.refResolutionX = wanted;
        }
    }

    private static void FindObjects()
    {
        PixelCams.Clear();
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<PixelCamBhvr>()))
        {
            var behaviour = o.TryCast<PixelCamBhvr>();
            if (behaviour && behaviour.gameObject.activeInHierarchy) PixelCams.Add(behaviour);
        }

        // Every UI canvas drawn by the UI camera, apart from the full-screen effects (dirt, veil and so on).
        UiCanvases.Clear();
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<Canvas>()))
        {
            var canvas = o.TryCast<Canvas>();
            if (!canvas || !canvas.gameObject.activeInHierarchy || !canvas.isRootCanvas) continue;
            if (canvas.renderMode != RenderMode.ScreenSpaceCamera || canvas.name.StartsWith("GUI_Vignette_")) continue;

            UiCanvases.Add(canvas);
        }

        // The scene fade's black background has to cover the whole screen at any UI Aspect.
        FullPieces.Clear();
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<GUI_SceneFader>()))
        {
            var fader = o.TryCast<GUI_SceneFader>();
            var piece = fader && fader._backgroundImage ? fader._backgroundImage.transform : null;
            while (piece && piece.parent && !piece.parent.GetComponent(Il2CppType.Of<Canvas>()))
            {
                piece = piece.parent;
            }

            if (piece) FullPieces.Add(piece.GetInstanceID());
        }

        if (SceneManager.GetActiveScene().name == MainMenuScene)
        {
            ApplyMainMenu();
        }
    }

    // The main menu's social media buttons, and its bug report hint and version number.
    internal static void ApplyMainMenu()
    {
        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<ActivateByPlatform>()))
        {
            var panel = o.TryCast<ActivateByPlatform>();
            if (panel && panel.name == "SocialPanel" && panel.gameObject.activeSelf != Settings.MainMenuSocials())
            {
                panel.gameObject.SetActive(Settings.MainMenuSocials());
            }
        }

        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<GUI_UserReportBhvr>()))
        {
            var report = o.TryCast<GUI_UserReportBhvr>();
            if (report && report.gameObject.scene.IsValid() && report.gameObject.activeSelf != Settings.FeedbackInfo())
            {
                report.gameObject.SetActive(Settings.FeedbackInfo());
            }
        }

        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<TMP_GameVersionString>()))
        {
            var version = o.TryCast<TMP_GameVersionString>();
            if (version && version.gameObject.scene.IsValid() && version.gameObject.activeSelf != Settings.FeedbackInfo())
            {
                version.gameObject.SetActive(Settings.FeedbackInfo());
            }
        }
    }

    // The ground fog is laid out for a 16:9 view. This is the widening the fix has always applied to it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(FloorFogBhvr), nameof(FloorFogBhvr.Awake))]
    public static void FloorFogBhvr_Awake(FloorFogBhvr __instance)
    {
        var id = __instance.GetInstanceID();
        if (!FogWidths.TryGetValue(id, out var width))
        {
            width = __instance._worldSize.x;
            FogWidths[id] = width;
        }

        var size = __instance._worldSize;
        size.x = Mathf.RoundToInt(width * Mathf.Max(1f, ScreenAspect / NativeAspect) * 100f);
        __instance._worldSize = size;
    }

    // Videos keep their shape: fitted to the screen's height, and un-stretched when shown on a UI picture.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.Prepare))]
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.Play))]
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.StepForward))]
    public static void VideoPlayer_Play(VideoPlayer __instance)
    {
        __instance.aspectRatio = VideoAspectRatio.FitVertically;
        if (!__instance.targetTexture) return;

        var picture = __instance.GetComponent(Il2CppType.Of<RawImage>())?.TryCast<RawImage>();
        if (!picture) return;

        picture.transform.localScale = new Vector3(Mathf.Min(1f, NativeAspect / ScreenAspect), 1f, 1f);
    }

    // UI Aspect: the UI canvases are as wide as the screen, so their pieces sit at its edges.
    // Each piece is moved in by as much as it would be if the canvas were only as wide as the
    // chosen aspect: fully for one fixed to an edge, not at all for one fixed to the centre.
    private static void PlaceUi(float aspect)
    {
        var onMainMenu = SceneManager.GetActiveScene().name == MainMenuScene;
        var chosen = Settings.UiAspect();
        var wanted = chosen == "Auto" ? aspect : Mathf.Min(aspect, Settings.AspectOf(chosen));
        foreach (var canvas in UiCanvases)
        {
            if (!canvas) continue;

            var area = canvas.transform.TryCast<RectTransform>();
            if (!area) continue;

            Scale(canvas, onMainMenu);
            var inset = Mathf.Max(0f, (area.rect.width - area.rect.height * wanted) / 2f);
            for (var i = 0; i < area.childCount; i++)
            {
                var piece = area.GetChild(i).TryCast<RectTransform>();
                if (piece) Place(piece, CoversScreen(piece) ? 0f : inset);
            }
        }
    }

    // Fades and other pictures stretched from edge to edge are not HUD, so UI Aspect leaves them
    // covering the whole screen. Whether a piece is one is worked out once.
    private static readonly HashSet<int> FullPieces = [];
    private static readonly Dictionary<int, bool> StretchedPictures = new();

    private static bool CoversScreen(RectTransform piece)
    {
        var id = piece.GetInstanceID();
        if (FullPieces.Contains(id)) return true;
        if (StretchedPictures.TryGetValue(id, out var known)) return known;

        known = piece.anchorMin.x < 0.01f && piece.anchorMax.x > 0.99f && piece.GetComponent(Il2CppType.Of<Graphic>());
        StretchedPictures[id] = known;
        return known;
    }

    // UI Scale: a percentage of the scale the game works out from the window's height.
    // It is for the in-game HUD, so the main menu keeps the game's own scale.
    private static void Scale(Canvas canvas, bool onMainMenu)
    {
        var scaler = canvas.GetComponent(Il2CppType.Of<CanvasScaler>())?.TryCast<CanvasScaler>();
        if (!scaler || scaler.uiScaleMode != CanvasScaler.ScaleMode.ConstantPixelSize) return;

        var id = scaler.GetInstanceID();
        var now = scaler.scaleFactor;
        if (!UiScales.TryGetValue(id, out var known) || !Mathf.Approximately(known.ours, now))
        {
            known = (now, now);
        }

        var wanted = onMainMenu ? known.game : known.game * Settings.UiScalePercent() / 100f;
        UiScales[id] = (known.game, wanted);
        if (!Mathf.Approximately(now, wanted))
        {
            scaler.scaleFactor = wanted;
        }
    }

    private static void Place(RectTransform piece, float inset)
    {
        var id = piece.GetInstanceID();
        var left = piece.offsetMin.x;
        var right = piece.offsetMax.x;

        // Anything other than what this fix last wrote is the game moving the piece itself.
        if (!UiPieces.TryGetValue(id, out var known) || !Mathf.Approximately(known.ourLeft, left) || !Mathf.Approximately(known.ourRight, right))
        {
            known = (left, right, left, right);
        }

        var wantedLeft = known.gameLeft + (0.5f - piece.anchorMin.x) * 2f * inset;
        var wantedRight = known.gameRight + (0.5f - piece.anchorMax.x) * 2f * inset;
        UiPieces[id] = (known.gameLeft, known.gameRight, wantedLeft, wantedRight);
        if (Mathf.Approximately(left, wantedLeft) && Mathf.Approximately(right, wantedRight)) return;

        piece.offsetMin = new Vector2(wantedLeft, piece.offsetMin.y);
        piece.offsetMax = new Vector2(wantedRight, piece.offsetMax.y);
    }

    // The game builds its resolution option from Unity's list, so the monitor's own size is
    // added there. It goes on the end, and is left off if the list already has it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Screen), "get_resolutions")]
    public static void Screen_Resolutions(ref Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Resolution> __result)
    {
        if (__result == null) return;

        var wanted = new List<(int width, int height)> { (MonitorWidth, MonitorHeight) };
        var current = __result;
        var missing = wanted.Where(size => !Has(current, size.width, size.height)).ToList();
        if (missing.Count == 0) return;

        var list = new Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Resolution>(__result.Length + missing.Count);
        for (var i = 0; i < __result.Length; i++)
        {
            list[i] = __result[i];
        }

        for (var i = 0; i < missing.Count; i++)
        {
            list[__result.Length + i] = new Resolution { width = missing[i].width, height = missing[i].height, refreshRateRatio = Screen.currentResolution.refreshRateRatio };
        }

        __result = list;

        if (_resolutionAddLogged) return;

        _resolutionAddLogged = true;
        Settings.Info($"Added {string.Join(", ", missing.Select(size => $"{size.width}x{size.height}"))} to the game's resolution list.");
    }

    private static bool Has(Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Resolution> list, int width, int height)
    {
        for (var i = 0; i < list.Length; i++)
        {
            if (list[i].width == width && list[i].height == height) return true;
        }

        return false;
    }
}
