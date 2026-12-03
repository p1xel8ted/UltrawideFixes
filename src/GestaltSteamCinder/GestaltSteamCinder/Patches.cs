namespace GestaltSteamCinder;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;
    private const int LogosSceneIndex = 0;
    private const string HudCanvas = "HudUI";

    private const string MapCanvas = "MapCanvas";
    private const string MapBottomStrip = "Bottom";

    // The canvases drawn over the game: health and energy, enemy bars, item popups, the quest tracker, hints.
    // The map screen is the one menu that joins them: its legend and button prompts sit over a map that already fills the screen.
    private static readonly string[] HudCanvases = [HudCanvas, "BottomRightEnemyStatusBars", "PopupTextManager", "QuestHUDCanvas", "HintUI", MapCanvas];
    private const string LeftPillarBox = "PillarBoxMask/RootPanel/Left";
    private const string RightPillarBox = "PillarBoxMask/RootPanel/Right";
    private const string Vignette = "GradientBlackBars";
    private const string HeatShimmer = "Heat Shimmer";

    private static bool IsWide => Screen.width > Screen.height * NativeAspect + 1f;

    // The game boxes the picture to 16:9 here every time the window size changes. Undo that when the screen is wider.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraHandleNonPixelResolutions), nameof(CameraHandleNonPixelResolutions.SetCamera))]
    public static void CameraHandleNonPixelResolutions_SetCamera(CameraHandleNonPixelResolutions __instance)
    {
        _cameraHandler = __instance;

        // The window size has just changed, so the UI boxes need their width again too.
        RefreshUi();
        HidePillarBoxes();
        if (!IsWide)
        {
            RestoreCameraOverlays(__instance.transform);
            return;
        }

        var proCamera = ProCamera2D.Instance;
        if (!proCamera || !proCamera.GameCamera)
        {
            Plugin.Logger.LogWarning("No game camera found, the picture will stay boxed to 16:9.");
            return;
        }

        proCamera.GameCamera.rect = new Rect(0f, 0f, 1f, 1f);
        if (__instance.pillarboxCamera)
        {
            __instance.pillarboxCamera.gameObject.SetActive(false);
        }

        // Same two steps the game runs after it sets the camera, so room edges and the view size match the wider picture.
        var rooms = __instance.rooms;
        if (rooms && rooms.CurrentRoomIndex != -1)
        {
            rooms.EnterRoom(rooms.CurrentRoomIndex, false, true);
        }

        proCamera.CalculateScreenSize();

        var view = proCamera.ScreenSizeInWorldCoordinates;
        StretchCameraOverlays(__instance.transform, view);
        Plugin.Logger.LogInfo($"Camera widened: {Screen.width}x{Screen.height}, view {view.x:F2}x{view.y:F2} units.");
    }

    private static CameraHandleNonPixelResolutions _cameraHandler;
    private static (ProCamera2DNumericBoundaries Limits, float Left, float Right)? _widened;

    // The camera's limits zoom the picture in when a room is narrower than the view, which at 32:9 is most
    // small rooms. The Narrow Rooms setting chooses what happens instead. Both of these run every frame.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.OverrideSize))]
    public static void ProCamera2DNumericBoundaries_OverrideSize_Prefix(ProCamera2DNumericBoundaries __instance, float originalSize)
    {
        if (!IsWide) return;

        var proCamera = __instance.ProCamera2D;
        var camera = proCamera ? proCamera.GameCamera : null;
        if (!camera) return;

        var viewWidth = 2f * originalSize * Screen.width / Screen.height;
        var roomWidth = __instance.RightBoundary - __instance.LeftBoundary;
        var narrow = __instance.enabled && __instance.UseNumericBoundaries && __instance.UseLeftBoundary && __instance.UseRightBoundary && roomWidth < viewWidth - 0.01f;
        if (!narrow)
        {
            BoxPictureTo(proCamera, camera, 1f);
            return;
        }

        switch (Plugin.NarrowRooms.Value)
        {
            case Plugin.NarrowRoomsBlackBars:
                // Never narrower than 16:9; below that the game's own zoom takes over, as it always has.
                BoxPictureTo(proCamera, camera, Mathf.Max(roomWidth, 2f * originalSize * NativeAspect) / viewWidth);
                break;
            case Plugin.NarrowRoomsShowOutside:
                BoxPictureTo(proCamera, camera, 1f);
                WidenLimits(__instance, viewWidth);
                break;
            default:
                BoxPictureTo(proCamera, camera, 1f);
                break;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.OverrideSize))]
    public static void ProCamera2DNumericBoundaries_OverrideSize_Postfix()
    {
        RestoreLimits();
    }

    // The same limits also pin the camera to one side of a narrow room. Keep it centred when showing outside.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.AdjustDelta))]
    public static void ProCamera2DNumericBoundaries_AdjustDelta_Prefix(ProCamera2DNumericBoundaries __instance)
    {
        if (!IsWide || Plugin.NarrowRooms.Value != Plugin.NarrowRoomsShowOutside) return;
        if (!__instance.enabled || !__instance.UseNumericBoundaries || !__instance.UseLeftBoundary || !__instance.UseRightBoundary) return;

        var proCamera = __instance.ProCamera2D;
        if (!proCamera) return;

        var viewWidth = proCamera.ScreenSizeInWorldCoordinates.x;
        if (__instance.RightBoundary - __instance.LeftBoundary < viewWidth - 0.01f)
        {
            WidenLimits(__instance, viewWidth);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.AdjustDelta))]
    public static void ProCamera2DNumericBoundaries_AdjustDelta_Postfix()
    {
        RestoreLimits();
    }

    // Just for the length of the game's own calculation: limits as wide as the view, centred on the room.
    private static void WidenLimits(ProCamera2DNumericBoundaries limits, float viewWidth)
    {
        var centre = (limits.LeftBoundary + limits.RightBoundary) / 2f;
        _widened = (limits, limits.LeftBoundary, limits.RightBoundary);
        limits.LeftBoundary = centre - viewWidth / 2f;
        limits.RightBoundary = centre + viewWidth / 2f;
    }

    private static void RestoreLimits()
    {
        if (_widened is not { } saved) return;

        _widened = null;
        if (!saved.Limits) return;
        saved.Limits.LeftBoundary = saved.Left;
        saved.Limits.RightBoundary = saved.Right;
    }

    // The game zooms in to fit a narrow room and only undoes that when the room changes.
    // Put the normal zoom back when the Narrow Rooms setting changes, so the new choice shows straight away.
    internal static void ResetRoomZoom()
    {
        var proCamera = UnityEngine.Object.FindObjectOfType<ProCamera2D>();
        if (!proCamera) return;

        // Entering the current room again is how the game works out that room's zoom.
        var rooms = proCamera.GetComponent<ProCamera2DRooms>();
        if (rooms && rooms.CurrentRoomIndex != -1)
        {
            rooms.EnterRoom(rooms.CurrentRoomIndex, false, true);
            Plugin.Logger.LogInfo($"Narrow Rooms is now {Plugin.NarrowRooms.Value}, room {rooms.CurrentRoomIndex} entered again to reset the zoom.");
            return;
        }

        var size = rooms && rooms.OriginalSize > 0f ? rooms.OriginalSize : proCamera.StartScreenSizeInWorldCoordinates.y / 2f;
        proCamera.UpdateScreenSize(size, 0f, EaseType.EaseInOut);
        Plugin.Logger.LogInfo($"Narrow Rooms is now {Plugin.NarrowRooms.Value}, camera zoom put back to {size:F2}.");
    }

    // Draws the game in the middle part of the screen (1 is all of it) with the game's own black camera behind.
    private static void BoxPictureTo(ProCamera2D proCamera, Camera camera, float fraction)
    {
        if (Mathf.Abs(camera.rect.width - fraction) < 0.0005f) return;

        camera.rect = new Rect((1f - fraction) / 2f, 0f, fraction, 1f);
        if (_cameraHandler && _cameraHandler.pillarboxCamera)
        {
            _cameraHandler.pillarboxCamera.gameObject.SetActive(fraction < 0.999f);
        }

        proCamera.CalculateScreenSize();
        if (_cameraHandler)
        {
            StretchCameraOverlays(_cameraHandler.transform, proCamera.ScreenSizeInWorldCoordinates);
        }
    }

    private static readonly Dictionary<int, Vector3> GameOverlaySizes = new();

    // Both of these sit in front of the camera and are sized for a 16:9 view.
    private static void StretchCameraOverlays(Transform camera, Vector2 view)
    {
        var vignette = camera.Find(Vignette);
        if (vignette)
        {
            RememberOverlaySize(vignette);
            vignette.localScale = new Vector3(view.x / (view.y * NativeAspect), 1f, 1f);
        }

        var heatShimmer = camera.Find(HeatShimmer);
        if (heatShimmer)
        {
            RememberOverlaySize(heatShimmer);
            heatShimmer.localScale = new Vector3(view.x, heatShimmer.localScale.y, 1f);
        }
    }

    private static void RememberOverlaySize(Transform overlay)
    {
        var id = overlay.GetInstanceID();
        if (!GameOverlaySizes.ContainsKey(id))
        {
            GameOverlaySizes[id] = overlay.localScale;
        }
    }

    // Back to the game's own sizes when the screen is no longer wide.
    private static void RestoreCameraOverlays(Transform camera)
    {
        foreach (var name in new[] { Vignette, HeatShimmer })
        {
            var overlay = camera.Find(name);
            if (overlay && GameOverlaySizes.TryGetValue(overlay.GetInstanceID(), out var size))
            {
                overlay.localScale = size;
            }
        }
    }

    // The game keeps its menus and HUD in 16:9 boxes. These are the boxes found so far.
    private static readonly HashSet<int> UiBoxes = [];

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AspectRatioFitter), nameof(AspectRatioFitter.Start))]
    public static void AspectRatioFitter_Start(AspectRatioFitter __instance)
    {
        SizeUiBox(__instance);
    }

    internal static void RefreshUi()
    {
        var sized = 0;
        foreach (var box in Resources.FindObjectsOfTypeAll<AspectRatioFitter>())
        {
            if (!box.gameObject.scene.IsValid()) continue;
            if (SizeUiBox(box))
            {
                sized++;
            }
        }

        Plugin.Logger.LogInfo($"UI Aspect {Plugin.UiAspect.Value}: {sized} boxes set to {UiAspect():F3}.");
    }

    // Confirm dialogs darken the screen behind them with a panel that is boxed to 16:9.
    private static readonly HashSet<int> DimPanels = [];

    private static bool IsDimPanel(AspectRatioFitter box)
    {
        var parent = box.transform.parent;
        if (!parent || !parent.name.StartsWith("Confirm")) return false;

        // Only when everything inside hangs off the middle, so nothing moves when the panel gets wider.
        for (var i = 0; i < box.transform.childCount; i++)
        {
            var piece = box.transform.GetChild(i).TryCast<RectTransform>();
            if (piece == null) return false;
            if (!Mathf.Approximately(piece.anchorMin.x, 0.5f) || !Mathf.Approximately(piece.anchorMax.x, 0.5f)) return false;
        }

        return true;
    }

    private static bool SizeUiBox(AspectRatioFitter box)
    {
        var id = box.GetInstanceID();
        if (DimPanels.Contains(id) || (!UiBoxes.Contains(id) && Mathf.Abs(box.aspectRatio - NativeAspect) < 0.01f && IsDimPanel(box)))
        {
            if (DimPanels.Add(id))
            {
                Plugin.Logger.LogInfo($"{box.transform.parent.name}: the dark panel behind it now spans the screen.");
            }

            box.aspectRatio = IsWide ? Screen.width / (float)Screen.height : NativeAspect;
            return true;
        }

        if (!UiBoxes.Contains(id))
        {
            // Other fitters (a 24:1 help bar, for one) are left as the game made them.
            if (Mathf.Abs(box.aspectRatio - NativeAspect) > 0.01f) return false;

            // Menus and dialogue are laid out for a 16:9 box and fall apart when it is stretched,
            // so only the things shown over the game follow the setting.
            var canvas = box.transform.parent ? box.transform.parent.name : "";
            if (!HudCanvases.Any(canvas.StartsWith)) return false;

            UiBoxes.Add(id);

            if (canvas.StartsWith(HudCanvas))
            {
                PinHudToEdges(box.GetComponent<RectTransform>());
            }

            if (canvas == MapCanvas)
            {
                StretchMapBottomStrip(box.transform);
            }
        }

        box.aspectRatio = UiAspect();
        return true;
    }

    // The strip along the bottom of the map screen is a fixed 16:9 width. Make it span the box so it
    // still reaches the legend and the button prompts when they move out to the sides.
    private static void StretchMapBottomStrip(Transform box)
    {
        var strip = box.Find(MapBottomStrip)?.TryCast<RectTransform>();
        if (strip == null)
        {
            Plugin.Logger.LogWarning("The map screen's bottom strip was not found, it will stay 16:9 wide.");
            return;
        }

        strip.anchorMin = new Vector2(0f, strip.anchorMin.y);
        strip.anchorMax = new Vector2(1f, strip.anchorMax.y);
        strip.sizeDelta = new Vector2(0f, strip.sizeDelta.y);
        strip.anchoredPosition = new Vector2(0f, strip.anchoredPosition.y);
        Plugin.Logger.LogInfo("Map: the bottom strip now spans its box.");
    }

    // The health bar and the rest of the HUD are placed from the middle of their box, so they stay put
    // when the box gets wider. Hang each one off the nearer side instead; at 16:9 nothing moves.
    private static void PinHudToEdges(RectTransform box)
    {
        var halfWidth = box.rect.height * NativeAspect / 2f;
        var pinned = 0;
        for (var i = 0; i < box.childCount; i++)
        {
            var piece = box.GetChild(i).TryCast<RectTransform>();
            if (piece == null) continue;
            if (!Mathf.Approximately(piece.anchorMin.x, 0.5f) || !Mathf.Approximately(piece.anchorMax.x, 0.5f)) continue;

            var x = piece.anchoredPosition.x;
            if (Mathf.Abs(x) < 1f) continue;

            var side = x < 0f ? 0f : 1f;
            piece.anchorMin = new Vector2(side, piece.anchorMin.y);
            piece.anchorMax = new Vector2(side, piece.anchorMax.y);
            piece.anchoredPosition = new Vector2(x < 0f ? x + halfWidth : x - halfWidth, piece.anchoredPosition.y);
            pinned++;
        }

        Plugin.Logger.LogInfo($"HUD: {pinned} of {box.childCount} pieces now follow the sides of {box.name}.");
    }

    private static float UiAspect()
    {
        if (!IsWide) return NativeAspect;

        var screen = Screen.width / (float)Screen.height;
        if (Plugin.UiAspect.Value == "Auto") return screen;

        return Mathf.Min(AspectOf(Plugin.UiAspect.Value), screen);
    }

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        if (parts.Length == 2 && float.TryParse(parts[0], NumberStyles.Float, CultureInfo.InvariantCulture, out var width) && float.TryParse(parts[1], NumberStyles.Float, CultureInfo.InvariantCulture, out var height) && height > 0f)
        {
            return width / height;
        }

        return NativeAspect;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SceneManager), nameof(SceneManager.Internal_SceneLoaded))]
    public static void SceneManager_Internal_SceneLoaded(Scene scene)
    {
        if (SkipLogos(scene)) return;

        HidePillarBoxes();
        RefreshUi();
        ApplyFrameRate();
    }

    // The logos are the game's first scene. Pressing a button there loads the next scene (the title screen),
    // so do the same. That scene is already open by the time mods load, so this is also checked once
    // from the plugin's own start-up.
    internal static bool SkipLogos(Scene scene)
    {
        if (!Plugin.SkipIntroLogos.Value || scene.buildIndex != LogosSceneIndex) return false;

        SceneManager.LoadScene(LogosSceneIndex + 1);
        Plugin.Logger.LogInfo($"Skipped the logos at {Time.realtimeSinceStartup:F1}s.");
        return true;
    }

    private static void HidePillarBoxes()
    {
        if (!IsWide) return;

        var left = GameObject.Find(LeftPillarBox);
        if (left)
        {
            left.SetActive(false);
        }

        var right = GameObject.Find(RightPillarBox);
        if (right)
        {
            right.SetActive(false);
        }
    }

    // The game's fullscreen switch asks for 1920x1080 whatever the monitor is.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    public static void Screen_SetResolution(ref int width, ref int height, bool fullscreen)
    {
        if (!fullscreen || width != 1920 || height != 1080) return;
        width = Display.main.systemWidth;
        height = Display.main.systemHeight;
    }

    // On startup the game only turns fullscreen on and keeps whatever resolution was used last.
    // When the fix sets the resolution, the game's own switch is skipped: two switches in the same
    // moment made DirectX refuse the second one and close the game.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(PlayerSettingsLoader), nameof(PlayerSettingsLoader.ApplyScreenSettings))]
    public static bool PlayerSettingsLoader_ApplyScreenSettings()
    {
        return !ApplyResolution();
    }

    // False when it is left to the game: windowed mode, or a Steam Deck.
    internal static bool ApplyResolution()
    {
        if (!PlayerPrefsManager.fullscreen) return false;
        if (Steamworks.SteamClient.initialized && Steamworks.SteamUtils.IsRunningOnSteamDeck) return false;

        SwitchTo(Display.main.systemWidth, Display.main.systemHeight, FullScreenMode.FullScreenWindow);
        return true;
    }

    private static (int Width, int Height, FullScreenMode Mode) _lastSwitch;

    // The game applies its screen settings once per scene, and the first two scenes load a moment apart.
    // Asking for the same thing twice in a row is what DirectX choked on, so only ask when it differs.
    private static void SwitchTo(int width, int height, FullScreenMode mode)
    {
        if (_lastSwitch == (width, height, mode)) return;
        if (Screen.width == width && Screen.height == height && Screen.fullScreenMode == mode)
        {
            _lastSwitch = (width, height, mode);
            return;
        }

        _lastSwitch = (width, height, mode);
        Screen.SetResolution(width, height, mode);
        Plugin.Logger.LogInfo($"Screen set to {width}x{height} {mode} (was {Screen.width}x{Screen.height} {Screen.fullScreenMode}).");
    }

    // The game locks itself to 60 fps here: vsync on a 60 or 120 Hz monitor, a 60 fps cap on anything else.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameManager), nameof(GameManager.TrySetVSync))]
    public static void GameManager_TrySetVSync()
    {
        ApplyFrameRate();
    }

    // Only the frame rate is changed. The game's physics rate is left alone.
    internal static void ApplyFrameRate()
    {
        var refreshRate = Screen.currentResolution.refreshRate;
        if (refreshRate <= 0) return;

        var vsync = PlayerPrefsManager.vSync;
        if (!Plugin.UnlockFrameRate.Value)
        {
            // What the game does itself: 60 fps through vsync on a 60 or 120 Hz monitor, a 60 fps cap otherwise.
            var syncTo60 = vsync && refreshRate is 60 or 120;
            QualitySettings.vSyncCount = syncTo60 ? refreshRate / 60 : 0;
            Application.targetFrameRate = syncTo60 ? -1 : 60;
            return;
        }

        // Unity ignores the frame rate limit whenever vsync is on, so it is only passed on while vsync is off.
        QualitySettings.vSyncCount = vsync ? 1 : 0;
        Application.targetFrameRate = !vsync && int.TryParse(Plugin.FrameRateLimit.Value, out var limit) ? limit : -1;
    }
}
