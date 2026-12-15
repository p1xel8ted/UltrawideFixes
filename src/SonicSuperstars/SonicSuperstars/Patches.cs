namespace SonicSuperstars;

[Harmony]
public static class Patches
{
    internal const float NativeAspect = 16f / 9f;

    private const float HudHeight = 1080f;
    private const float BoxWidth = 1920f;
    private const string BackdropMask = "BG_Mask";
    private const int BlocksEachSide = 3;
    private const float WidestView = 15.36f;
    // Skies that are one sheet just wide enough for 16:9. Other zones tile theirs and already cover.
    private static readonly string[] NarrowSkies = ["z09_obj_sky01a", "z10_obj_sky03a"];

    // The bonus stage's sky is a disc that spins with the maze, so it has to grow evenly.
    private const string SpinningSky = "bo_obj_sky01a";
    private static readonly string[] HudBoxes = ["HUD_003", "UIChaosEmeraldShortcut", "UIFruitCounter"];

    private static bool _titleSeen;
    private static bool _saveResolution;

    // The game fits its cameras to a 1920x1080 picture and puts black bars beside it.
    // Hand it the screen's own shape and its sums give a full picture.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraStableAspect), nameof(CameraStableAspect.UpdateCamera))]
    public static void CameraStableAspect_UpdateCamera_Prefix(CameraStableAspect __instance)
    {
        var aspect = Mathf.Max(Screen.width / (float)Screen.height, NativeAspect);
        __instance.width = Mathf.RoundToInt(__instance.height * aspect);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraStableAspect), nameof(CameraStableAspect.UpdateCamera))]
    public static void CameraStableAspect_UpdateCamera_Postfix()
    {
        LayOutHud();
    }

    // The HUD and menus sit in 1920x1080 boxes in the middle of a canvas that is now as wide as the screen.
    // The HUD boxes are widened so the HUD reaches the edges. Menus stay put, but their backdrops
    // and dim layers are widened so the sides are not left bare.
    internal static void LayOutHud()
    {
        var screenAspect = Mathf.Max(Screen.width / (float)Screen.height, NativeAspect);
        var aspect = screenAspect;
        if (Plugin.UiAspect.Value != "Auto")
        {
            aspect = Mathf.Min(aspect, Plugin.AspectOf(Plugin.UiAspect.Value));
        }

        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>())
        {
            if (!canvas.isRootCanvas || canvas.renderMode != RenderMode.ScreenSpaceCamera) continue;

            var safeArea = canvas.transform.Find("SafeArea");
            if (!safeArea) continue;

            foreach (var name in HudBoxes)
            {
                var box = safeArea.Find(name);
                if (!box) continue;

                var rect = box.GetComponent<RectTransform>();
                rect.sizeDelta = new Vector2(HudHeight * aspect, rect.sizeDelta.y);
            }

            WidenBackdrops(safeArea, HudHeight * screenAspect);
        }
    }

    private static void WidenBackdrops(Transform safeArea, float width)
    {
        // The menu backdrop is clipped to the box by its mask. Do it first so the backdrop
        // inside, which fills the mask, is not widened twice.
        foreach (var mask in safeArea.GetComponentsInChildren<RectMask2D>(true))
        {
            if (mask.name != BackdropMask) continue;

            WidenToScreen(mask.rectTransform, width);
        }

        // Pictures that hold other things are windows; widening those would drag their contents along.
        foreach (var image in safeArea.GetComponentsInChildren<Image>(true))
        {
            if (image.rectTransform.childCount > 0) continue;

            WidenToScreen(image.rectTransform, width);
        }
    }

    // Only things that span a whole 1920 box: full-width strips, backdrops and dim layers.
    private static void WidenToScreen(RectTransform rect, float width)
    {
        var parent = rect.parent.GetComponent<RectTransform>();
        if (!parent || Mathf.Abs(parent.rect.width - BoxWidth) > 1f) return;

        var extra = (width - BoxWidth) / 2f;
        if (rect.anchorMin.x == 0f && rect.anchorMax.x == 1f)
        {
            if (rect.offsetMin.x > 1f || rect.offsetMax.x < -1f) return;

            rect.offsetMin = new Vector2(-extra, rect.offsetMin.y);
            rect.offsetMax = new Vector2(extra, rect.offsetMax.y);
        }
        else if (rect.anchorMin.x == rect.anchorMax.x && rect.sizeDelta.x >= BoxWidth - 1f && Mathf.Abs(rect.anchoredPosition.x) < 1f)
        {
            rect.sizeDelta = new Vector2(width, rect.sizeDelta.y);
        }
    }

    // Pause, results and other screens are made after the level loads, so lay them out as they open.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIInputControllerBase), nameof(UIInputControllerBase.Awake))]
    public static void UIInputControllerBase_Awake()
    {
        LayOutHud();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIInputControllerBase), nameof(UIInputControllerBase.SetFocus))]
    public static void UIInputControllerBase_SetFocus()
    {
        LayOutHud();
    }

    private static float WidthScale()
    {
        return Mathf.Max(Screen.width / (float)Screen.height, NativeAspect) / NativeAspect;
    }

    // The game keeps 3 level blocks each side of the camera switched on, which covers its widest 16:9 view.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(GameSceneBlockController), nameof(GameSceneBlockController.LateUpdate))]
    public static void GameSceneBlockController_LateUpdate(GameSceneBlockController __instance)
    {
        var kept = __instance.visibleSafeBlock;
        var wanted = Mathf.CeilToInt(BlocksEachSide * WidthScale());
        if (kept.x == wanted) return;

        __instance.visibleSafeBlock = new Vector2Int(wanted, kept.y);
    }

    // Objects that switch on when the camera reaches their area are tested against a camera box
    // that the game caps at 15.36 wide. Let the cap grow with the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CompAreaCameraContainsManager), nameof(CompAreaCameraContainsManager.GetCamRect))]
    public static void CompAreaCameraContainsManager_GetCamRect(CompAreaCameraContainsManager __instance, ref Rect camRect, bool __result)
    {
        if (!__result) return;

        var camera = __instance.calcCamera;
        var position = camera.transform.position;
        var view = Moon.Utility.Camera.CalcFrustumSizeFromCam(camera, Mathf.Abs(position.z));
        var width = Mathf.Min(view.x, WidestView * WidthScale());
#if DEBUG
        if (Diagnostics.AreaWidth > 0f)
        {
            width = Diagnostics.AreaWidth;
            camRect.width = 0f;
        }
#endif
        if (width <= camRect.width) return;

        camRect = new Rect(position.x - width / 2f, camRect.y, width, camRect.height);
        __instance.calcCamRect = camRect;
    }

    // The darkness in Speed Jungle act 3 is two 16:9 sheets in front of the camera that the game
    // resizes every frame. Widen them to cover the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GuideMaskManager), nameof(GuideMaskManager.LateUpdate))]
    public static void GuideMaskManager_LateUpdate(GuideMaskManager __instance)
    {
        Widen(__instance.MaskObject);
        Widen(__instance.BackMaskObject);
    }

    private static void Widen(GameObject sheet)
    {
        if (!sheet) return;

        var scale = sheet.transform.localScale;
        sheet.transform.localScale = new Vector3(scale.x * WidthScale(), scale.y, scale.z);
    }

    // First start only: the game is about to apply its saved resolution, so swap in the monitor's.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SysDesktopManager), nameof(SysDesktopManager.GraphicsSettingSetup))]
    public static void SysDesktopManager_GraphicsSettingSetup(SysPlatformSaveOption option)
    {
        if (Plugin.MonitorResolutionSet.Value) return;

        option.UseResolution = new Vector2Int(Display.main.systemWidth, Display.main.systemHeight);
        _saveResolution = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SceneManager), nameof(SceneManager.Internal_SceneLoaded))]
    public static void SceneManager_Internal_SceneLoaded(Scene scene)
    {
        if (scene.name == "Title")
        {
            _titleSeen = true;
            if (_saveResolution)
            {
                _saveResolution = false;
                SysSaveManager.Instance.SaveOptionData();
                Plugin.MonitorResolutionSet.Value = true;
            }
        }

        LayOutHud();
        WidenSkies(scene);
    }

    private static void WidenSkies(Scene scene)
    {
        var scale = WidthScale();
        if (scale <= 1f) return;

        foreach (var root in scene.GetRootGameObjects())
        {
            foreach (var renderer in root.GetComponentsInChildren<MeshRenderer>(true))
            {
                var size = renderer.transform.localScale;
                if (renderer.name == SpinningSky)
                {
                    renderer.transform.localScale = size * scale;
                }
                else if (NarrowSkies.Contains(renderer.name))
                {
                    renderer.transform.localScale = new Vector3(size.x * scale, size.y, size.z);
                }
            }
        }
    }

    // Each logo is one of these. With no time to show, it fades straight on to the next.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoSceneController), nameof(LogoSceneController.Sequence))]
    public static void LogoSceneController_Sequence(ref float inWaitTime, ref float logoTime)
    {
        if (!Plugin.SkipIntro.Value || _titleSeen) return;

        inWaitTime = 0f;
        logoTime = 0f;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(LogoSceneController), nameof(LogoSceneController.OnAwake))]
    public static void LogoSceneController_OnAwake(LogoSceneController __instance)
    {
        if (!Plugin.SkipIntro.Value || _titleSeen) return;

        LogoSceneController.isSkipFlag = true;
        __instance.isArzestLogoSkip = true;
    }

    // Only the movie before the title screen; story movies use the same scene later on.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MovieSceneController), nameof(MovieSceneController.OnAwake))]
    public static void MovieSceneController_OnAwake(MovieSceneController __instance)
    {
        if (!Plugin.SkipIntro.Value || _titleSeen) return;

        __instance.isMovieEnd = true;
    }
}
