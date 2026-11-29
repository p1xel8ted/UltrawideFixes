// Patches.cs

namespace SeaOfStars;

[Harmony]
public static class Patches
{
    private static float _worldMapBaseSpeed;
    private static float _worldMapSpeedWeSet = -1f;

    // World map movement reads the walk speed field directly every frame, so scale the field itself.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(PlayerWorldMapState), nameof(PlayerWorldMapState.ProcessInputs))]
    public static void PlayerWorldMapState_ProcessInputs(PlayerWorldMapState __instance)
    {
        var player = __instance.worldMapPlayer;
        if (!player) return;

        // Anything other than the value we last set is the game's own speed.
        if (!Mathf.Approximately(player.walkSpeed, _worldMapSpeedWeSet))
        {
            _worldMapBaseSpeed = player.walkSpeed;
        }

        _worldMapSpeedWeSet = _worldMapBaseSpeed * Configuration.Configuration.WorldMapRunSpeedMultiplier.Value;
        player.walkSpeed = _worldMapSpeedWeSet;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PlayerMovementProfile), nameof(PlayerMovementProfile.GetRunSpeed))]
    [HarmonyPatch(typeof(PlayerMovementProfile), nameof(PlayerMovementProfile.GetWalkSpeed))]
    public static void PlayerMovementProfile_GetSpeed(ref float __result)
    {
        var speedMultiplier = Configuration.Configuration.GamePlayRunSpeedMultiplier.Value;
        __result *= speedMultiplier;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenResolutionManager), nameof(ScreenResolutionManager.InitResolutionLists))]
    public static void ScreenResolutionManager_InitVideoSettings(ScreenResolutionManager __instance)
    {
        var res = new Resolution
        {
            width = DisplayManager.MainWidth,
            height = DisplayManager.MainHeight,
            refreshRate = DisplayManager.MaxRefresh
        };

        var exclusiveExists = ContainsResolution(__instance.exclusiveResolutions, res.width, res.height);
        if (!exclusiveExists)
        {
            __instance.exclusiveResolutions.Add(res);
            __instance.exclusiveResolutions.SortByPixelCount();
        }

        var fullscreenExists = ContainsResolution(__instance.fullscreenResolutions, res.width, res.height);
        if (!fullscreenExists)
        {
            __instance.fullscreenResolutions.Add(res);
            __instance.fullscreenResolutions.SortByPixelCount();
        }

        var windowedExists = ContainsResolution(__instance.windowedResolutions, res.width, res.height);
        if (!windowedExists)
        {
            __instance.windowedResolutions.Add(res);
            __instance.windowedResolutions.SortByPixelCount();
        }
    }

    // Skip the studio logos. Jumping past the last logo makes the game go straight on to the title screen.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoTransitionScreen), nameof(LogoTransitionScreen.ShowNextImage))]
    public static void LogoTransitionScreen_ShowNextImage(LogoTransitionScreen __instance)
    {
        __instance.currentLogoIndex = __instance.logoList.Count;
    }

    // Markers over characters (target hand, turn counters, damage numbers, menus) are placed as if the
    // screen were still 16:9 wide, which pulls them towards the middle. Spread the position back out.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIManager), nameof(UIManager.WorldToViewport))]
    public static void UIManager_WorldToViewport(ref Vector3 __result)
    {
        if (DisplayManager.IsUltrawide)
        {
            __result.x = 0.5f + (__result.x - 0.5f) * DisplayManager.PositiveScaleFactor;
        }
        else if (DisplayManager.IsTall)
        {
            __result.y = 0.5f + (__result.y - 0.5f) * DisplayManager.VerticalScaleFactor;
        }
    }

    // Every menu and transition screen opens through here, after its own setup has run.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIManager), nameof(UIManager.SetupScreen))]
    public static void UIManager_SetupScreen(View screen)
    {
        if (!screen || (!DisplayManager.IsUltrawide && !DisplayManager.IsTall)) return;

        Utilities.Utilities.WidenScreenBackground(screen);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PanelCutsceneScreen), nameof(PanelCutsceneScreen.Init))]
    [HarmonyPatch(typeof(PanelCutsceneScreen), nameof(PanelCutsceneScreen.DisplayPanel))]
    public static void PanelCutSceneScreen_Init(PanelCutsceneScreen __instance)
    {
        if (!DisplayManager.IsUltrawide) return;

        var cloudVision = __instance.transform.FindChild(Core.Constants.CloudVision);

        if (!cloudVision) return;

        var top = cloudVision.FindChild(Core.Constants.Top);
        if (top)
        {
            top.localScale = new Vector3(DisplayManager.PositiveScaleFactor, 1.1f, 1f);
        }

        var bottom = cloudVision.FindChild(Core.Constants.Bottom);
        if (bottom)
        {
            bottom.localScale = new Vector3(DisplayManager.PositiveScaleFactor, 1.1f, 1f);
        }

        var left = cloudVision.FindChild(Core.Constants.Left);
        if (left)
        {
            left.localPosition = new Vector3(-DisplayManager.BlackBarSize, 0f, 0f);
        }

        var right = cloudVision.FindChild(Core.Constants.Right);
        if (right)
        {
            right.localPosition = new Vector3(DisplayManager.BlackBarSize, 0f, 0f);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CutsceneBars_OnEnable(CanvasScaler __instance)
    {
        if (__instance.name.Contains(Core.Constants.Sinai, StringComparison.OrdinalIgnoreCase)) return;
        if (__instance.name.Contains(Core.Constants.UniverseLib, StringComparison.OrdinalIgnoreCase)) return;

        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize)
        {
            __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.Expand;
        }

        if (__instance.name == Core.Constants.CutsceneBars)
        {
            var screen = __instance.transform.FindChild(Core.Constants.Screen);
            if (!screen) return;

            // Make bars transparent instead of disabling - keeps transitions working
            var topBar = screen.FindChild(Core.Constants.TopBar);
            if (topBar)
            {
                var image = topBar.GetComponent<Image>();
                if (image)
                {
                    var color = image.color;
                    color.a = 0f;
                    image.color = color;
                }
            }

            var bottomBar = screen.FindChild(Core.Constants.BottomBar);
            if (bottomBar)
            {
                var image = bottomBar.GetComponent<Image>();
                if (image)
                {
                    var color = image.color;
                    color.a = 0f;
                    image.color = color;
                }
            }
        }
    }

    // The fishing view renders at a fixed 640 pixels wide, so widen it and its camera to fit the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(FishingPreviewRenderer), nameof(FishingPreviewRenderer.CalculateCameraSettings))]
    public static void FishingPreviewRenderer_CalculateCameraSettings(FishingPreviewRenderer __instance)
    {
        if (!DisplayManager.IsUltrawide || !FishingPreviewRenderer.useOneCamera) return;

        var size = __instance.renderTextureSize;
        var newWidth = Mathf.RoundToInt(size.x * DisplayManager.PositiveScaleFactor / 2f) * 2;
        if (newWidth == size.x) return;

        var camera = __instance.previewCamera;
        var projection = camera.projectionMatrix;
        projection.m00 *= size.x / (float)newWidth;
        camera.projectionMatrix = projection;
        __instance.previewStretch.UpdateMatrix(false);

        if (Configuration.Configuration.EnableDebugLogging.Value)
        {
            Plugin.Logger.LogInfo($"Fishing view widened: {size.x}x{size.y} -> {newWidth}x{size.y}");
        }

        size.x = newWidth;
        __instance.renderTextureSize = size;
    }

    // The part of the fishing view shown on screen is a fixed 640x360 box around the player, so resize it to match.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(FishingPreviewRenderer), nameof(FishingPreviewRenderer.UpdateOneCameraPixelRects))]
    public static void FishingPreviewRenderer_UpdateOneCameraPixelRects(FishingPreviewRenderer __instance)
    {
        if (!FishingPreviewRenderer.useOneCamera) return;

        var main = __instance.fullscreenViewportMain;
        var centre = main.center;
        if (DisplayManager.IsUltrawide)
        {
            main.width *= DisplayManager.PositiveScaleFactor;
            main.x = centre.x - main.width / 2f;
        }
        else if (DisplayManager.IsTall)
        {
            main.height *= DisplayManager.VerticalScaleFactor;
            main.y = centre.y - main.height / 2f;
        }
        else
        {
            return;
        }

        // The bigger box can reach past the edge of the fishing render near the shore, which smears
        // the last row of pixels. Slide it back inside instead.
        main.x = Mathf.Clamp(main.x, 0f, Mathf.Max(0f, 1f - main.width));
        main.y = Mathf.Clamp(main.y, 0f, Mathf.Max(0f, 1f - main.height));

        __instance.fullscreenViewportMain = main;

        // The first area the fishing camera draws is the same box.
        var viewports = __instance.previewCameraData.customViewports;
        if (viewports.Count > 0)
        {
            viewports[0] = main;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PixelPerfectCamera), nameof(PixelPerfectCamera.OnEnable))]
    public static void PixelPerfectCamera_OnEnable(PixelPerfectCamera __instance)
    {
        // Taller screens keep the width and show more above and below.
        if (DisplayManager.IsTall)
        {
            __instance.refResolutionY = Mathf.RoundToInt(__instance.refResolutionX / DisplayManager.MainAspectRatio);
            return;
        }

        if (!DisplayManager.IsUltrawide) return;

        if (Configuration.Configuration.EnableDebugLogging.Value)
        {
            Plugin.Logger.LogInfo($"PixelPerfectCamera '{__instance.name}' Hor+ applied: {__instance.refResolutionX}x{__instance.refResolutionY} -> {(int)(__instance.refResolutionY * DisplayManager.MainAspectRatio)}x{__instance.refResolutionY}");
        }
        __instance.refResolutionX = (int)(__instance.refResolutionY * DisplayManager.MainAspectRatio);
    }

    // The game sets its camera's height from a fixed value made for 360 pixels. On taller screens the
    // view is 400 pixels, so grow the camera to match or everything is drawn slightly too big and the
    // pixels crawl when moving.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Sabotage.Rendering.PixelPerfectCameraInitializer), nameof(Sabotage.Rendering.PixelPerfectCameraInitializer.Init))]
    public static void PixelPerfectCameraInitializer_Init(Sabotage.Rendering.PixelPerfectCameraInitializer __instance)
    {
        if (!DisplayManager.IsTall) return;

        var camera = __instance.camera;
        if (!camera) return;

        camera.orthographicSize = global::Constants.CameraTopDown.CAMERA_PROJECTION_HALF_SIZE.y * DisplayManager.VerticalScaleFactor;

        if (Configuration.Configuration.EnableDebugLogging.Value)
        {
            Plugin.Logger.LogInfo($"Camera '{camera.name}' height for taller screen: {camera.orthographicSize}");
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasUpscaleViewport), nameof(CanvasUpscaleViewport.OnEnable))]
    public static void CanvasUpscaleViewport_OnEnable(CanvasUpscaleViewport __instance)
    {
        if (!DisplayManager.IsUltrawide && !DisplayManager.IsTall) return;
        SoSuiManager.RegisterCanvasUpscaleViewport(__instance);
    }

    private static bool ContainsResolution(Il2CppSystem.Collections.Generic.List<Resolution> resolutions, int width, int height)
    {
        for (var i = 0; i < resolutions.Count; i++)
        {
            var resolution = resolutions[i];
            if (resolution.width == width && resolution.height == height)
            {
                return true;
            }
        }

        return false;
    }
}
