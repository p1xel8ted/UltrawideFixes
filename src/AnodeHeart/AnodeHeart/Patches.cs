using Object = UnityEngine.Object;

namespace AnodeHeart;

[HarmonyPatch]
public static class Patches
{
    private const int CreditsButton = 3;
    private const int SteamPageButton = 4;

    private static readonly Dictionary<ViewField, float> GameViewFieldZoom = new();
    private static float _gameCameraSize;

    #region Resolution list

    // The game only lists 16:9 sizes.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionResolution), nameof(OptionResolution.isResolutionSupported))]
    public static void OptionResolution_isResolutionSupported(ref bool __result)
    {
        __result = true;
    }

    // Windows may not report the monitor's own size, so it goes on the end of the list unless it is already there.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionResolution), nameof(OptionResolution.load))]
    public static void OptionResolution_load(OptionResolution __instance)
    {
        var monitor = new Vector2Int(Plugin.MonitorWidth, Plugin.MonitorHeight);
        if (__instance.resolutions.Contains(monitor)) return;

        __instance.resolutions = __instance.resolutions.Append(monitor).ToArray();
        __instance.options = __instance.resolutions.Select(r => $"{r.x}x{r.y}").ToArray();
        Plugin.Log.LogInfo($"Added {monitor.x}x{monitor.y} to the game's resolution list.");
    }

    #endregion

    #region Full screen and first launch

    // Full screen is always borderless.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(OptionFullscreen), nameof(OptionFullscreen.selectOption))]
    public static IEnumerable<CodeInstruction> OptionFullscreen_selectOption(IEnumerable<CodeInstruction> instructions)
    {
        var setter = AccessTools.PropertySetter(typeof(Screen), nameof(Screen.fullScreen));
        var replacement = AccessTools.Method(typeof(Patches), nameof(SetFullScreen));
        return instructions.MethodReplacer(setter, replacement);
    }

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(Settings), nameof(Settings.Apply))]
    [HarmonyPatch(typeof(OptionResolution), nameof(OptionResolution.selectOption))]
    public static IEnumerable<CodeInstruction> SetResolution_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var original = AccessTools.Method(typeof(Screen), nameof(Screen.SetResolution), [typeof(int), typeof(int), typeof(bool)]);
        var replacement = AccessTools.Method(typeof(Patches), nameof(SetResolution));
        return instructions.MethodReplacer(original, replacement);
    }

    public static void SetFullScreen(bool fullScreen)
    {
        Screen.fullScreenMode = fullScreen ? FullScreenMode.FullScreenWindow : FullScreenMode.Windowed;
    }

    public static void SetResolution(int width, int height, bool fullScreen)
    {
        Screen.SetResolution(width, height, fullScreen ? FullScreenMode.FullScreenWindow : FullScreenMode.Windowed);
    }

    // The first time the game starts with the fix, it switches to the monitor's size, full screen, and saves that.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Settings), nameof(Settings.Apply))]
    public static void Settings_Apply(Settings __instance)
    {
        if (Plugin.MonitorResolutionSet.Value || __instance.data == null) return;

        __instance.data.ResolutionWidth = Plugin.MonitorWidth;
        __instance.data.ResolutionHeight = Plugin.MonitorHeight;
        __instance.data.Fullscreen = true;
        if (!__instance.Save()) return;

        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Log.LogInfo($"First launch: resolution set to {Plugin.MonitorWidth}x{Plugin.MonitorHeight}, full screen.");
    }

    #endregion

    #region Frame rate

    [HarmonyPostfix]
    [HarmonyPatch(typeof(TitleController), nameof(TitleController.Start))]
    [HarmonyPatch(typeof(ActiveSystems), nameof(ActiveSystems.Start))]
    public static void SetsFrameRate_Postfix()
    {
        Plugin.ApplyFrameRate();
    }

    #endregion

    #region Smooth movement

    // The game only draws the player between physics steps. Everyone else (townspeople, monsters, minigame boats,
    // ships and shots) moves on the 50 steps a second and judders at higher frame rates. Raising the physics rate
    // instead would weaken the forces the minigames push with every frame and slow them down.
    internal static void SmoothScene(Scene scene, LoadSceneMode mode)
    {
        var count = Resources.FindObjectsOfTypeAll<Rigidbody2D>().Where(b => b.gameObject.scene == scene).Count(Smooth);
        Plugin.Log.LogInfo($"Smooth movement on for {count} moving objects in {scene.name}.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Vector3), typeof(Quaternion))]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Transform), typeof(bool))]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Vector3), typeof(Quaternion), typeof(Transform))]
    public static void Object_Instantiate(Object __result)
    {
        var go = __result switch
        {
            GameObject g => g,
            Component c => c.gameObject,
            _ => null
        };
        if (!go) return;

        foreach (var body in go.GetComponentsInChildren<Rigidbody2D>(true))
        {
            Smooth(body);
        }
    }

    // Grid enemies, the ghost and space enemies are placed directly each frame or teleported; smoothing would fight that.
    private static bool Smooth(Rigidbody2D body)
    {
        if (body.bodyType == RigidbodyType2D.Static || body.interpolation != RigidbodyInterpolation2D.None) return false;
        if (body.GetComponent<GridCharacterController>() || body.GetComponent<GhostMonster>() || body.GetComponent<SpaceEnemy>()) return false;

        body.interpolation = RigidbodyInterpolation2D.Interpolate;
        return true;
    }

    #endregion

    #region Intro and title screen

    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoController), nameof(LogoController.Start))]
    public static bool LogoController_Start()
    {
        if (!Plugin.SkipIntro.Value) return true;

        SceneManager.LoadScene("Title");
        return false;
    }

    // Hides the Discord and FAQ links and the Credits and Steam Page buttons.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TitleController), nameof(TitleController.Start))]
    public static void TitleController_Start(TitleController __instance)
    {
        foreach (var link in new[] { "Discord", "GameFAQ" })
        {
            var found = __instance.transform.parent.Find(link);
            if (found)
            {
                found.gameObject.SetActive(false);
            }
        }

        __instance.Buttons[CreditsButton].gameObject.SetActive(false);
        __instance.Buttons[SteamPageButton].gameObject.SetActive(false);
    }

    // Up and down skip over the hidden buttons.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(TitleController), nameof(TitleController.move))]
    public static void TitleController_move(TitleController __instance, ref int dx)
    {
        var target = __instance.selectedTitleButton + dx;
        while (target >= 0 && target < __instance.Buttons.Length && !__instance.Buttons[target].gameObject.activeSelf)
        {
            target += Math.Sign(dx);
        }

        dx = target - __instance.selectedTitleButton;
    }

    #endregion

    #region Camera

    // Rooms narrower than the screen pin the camera to their left edge. Widening them keeps it centred.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.getBounds))]
    public static void CameraController_getBounds(CameraController __instance, ref Rect __result)
    {
        if (!__instance.cam) return;

        var viewWidth = __instance.cam.orthographicSize * __instance.cam.aspect * 2f;
        if (__result.width >= viewWidth) return;

        __result = new Rect(__result.center.x - viewWidth / 2f, __result.y, viewWidth, __result.height);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.Start))]
    public static void CameraController_Start(CameraController __instance)
    {
        _gameCameraSize = __instance.NormalOrthographicSize;
        ScaleCamera(__instance, Plugin.Zoom.Value);
    }

    // Zoom set by the game when walking into some areas.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.SetZoom))]
    public static void CameraController_SetZoom(ref float zoom)
    {
        zoom *= Plugin.Zoom.Value;
    }

    // Areas that zoom the camera as you get close to something.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ViewField), nameof(ViewField.Start))]
    public static void ViewField_Start(ViewField __instance)
    {
        GameViewFieldZoom[__instance] = __instance.Zoom;
        __instance.Zoom *= Plugin.Zoom.Value;
    }

    internal static void ApplyZoom()
    {
        var camera = SceneSingleton<CameraController>.m_Instance;
        if (camera && camera.NormalOrthographicSize > 0f)
        {
            ScaleCamera(camera, _gameCameraSize * Plugin.Zoom.Value / camera.NormalOrthographicSize);
        }

        foreach (var field in GameViewFieldZoom.Keys.Where(f => f).ToList())
        {
            field.Zoom = GameViewFieldZoom[field] * Plugin.Zoom.Value;
        }
    }

    private static void ScaleCamera(CameraController camera, float factor)
    {
        camera.NormalOrthographicSize *= factor;
        camera.targetOrthographicSize *= factor;
        if (camera.cam)
        {
            camera.cam.orthographicSize *= factor;
        }
    }

    #endregion
}
