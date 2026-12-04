namespace KatsTrigger;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    // True while the walk-on after Start plays. See the patches at the bottom.
    internal static bool WalkOnLock;
    private static Cinemachine.CinemachineBrain.UpdateMethod _cameraTiming;

    private static readonly List<PixelPerfectCamera> PixelCameras = [];

    private const string TitleMenuScene = "Mainmenu";
    private static readonly List<AspectRatioFitter> Backdrops = [];

    // The shape the game gave each menu box.
    private static readonly Dictionary<int, float> MenuBoxes = new();

    // The width the game gave each pixel camera, and the width this fix last wrote.
    private static readonly Dictionary<int, (int game, int ours)> Widths = new();

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    internal static void SceneLoaded(string scene)
    {
        WalkOnLock = false;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PixelPerfectCamera), nameof(PixelPerfectCamera.OnEnable))]
    public static void PixelPerfectCamera_OnEnable(PixelPerfectCamera __instance)
    {
        if (PixelCameras.Any(c => c == __instance)) return;

        PixelCameras.Add(__instance);
    }

    // The game's cameras draw a fixed 16:9 picture and leave the rest of a wider screen black.
    // Their width is stretched to the screen's shape, keeping the height and zoom the game set.
    internal static void LateUpdate()
    {
        FitMenus();
        PixelCameras.RemoveAll(c => !c);
        foreach (var camera in PixelCameras)
        {
            var id = camera.GetInstanceID();
            var now = camera.refResolutionX;
            if (!Widths.TryGetValue(id, out var known) || known.ours != now)
            {
                known = (now, now);
            }

            var wanted = ScreenAspect > NativeAspect ? Mathf.Max(known.game, Mathf.RoundToInt(camera.refResolutionY * ScreenAspect)) : known.game;
            Widths[id] = (known.game, wanted);
            if (now != wanted)
            {
                camera.refResolutionX = wanted;
            }
        }
    }

    // The settings menu's backdrop is a fixed 16:9 picture.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(JKUIMenuSettings), nameof(JKUIMenuSettings.Awake))]
    public static void JKUIMenuSettings_Awake(JKUIMenuSettings __instance)
    {
        var backdrop = __instance.block;
        if (!backdrop)
        {
            Plugin.Logger.LogWarning("The settings menu's backdrop was not found.");
            return;
        }

        if (ScreenAspect <= NativeAspect) return;

        var size = backdrop.size;
        backdrop.size = new Vector2(size.y * ScreenAspect, size.y);
    }

    // The first-launch language picker's backdrop is a square a little wider than a 16:9 screen,
    // lit by a light of its own that is 16:9 too.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(JKUILangFirst), nameof(JKUILangFirst.Init))]
    public static void JKUILangFirst_Init(JKUILangFirst __instance)
    {
        var block = __instance.transform.Find("block");
        var backdrop = block ? block.GetComponent<SpriteRenderer>() : null;
        var light = __instance.GetComponentInChildren<UnityEngine.Rendering.Universal.Light2D>(true);
        if (!backdrop || !light)
        {
            Plugin.Logger.LogWarning("The language picker's backdrop or its light was not found.");
            return;
        }

        if (ScreenAspect <= NativeAspect) return;

        var wider = ScreenAspect / NativeAspect;
        var size = backdrop.size;
        backdrop.size = new Vector2(size.x * wider, size.y);

        var scale = light.transform.localScale;
        light.transform.localScale = new Vector3(scale.x * wider, scale.y, scale.z);
    }

    // The pause menu's backdrop too.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(JKUIMenuAct), nameof(JKUIMenuAct.Awake))]
    public static void JKUIMenuAct_Awake(JKUIMenuAct __instance)
    {
        var backdrop = __instance.transform.Find("bg");
        if (!backdrop)
        {
            Plugin.Logger.LogWarning("The pause menu's backdrop was not found.");
            return;
        }

        var fitter = backdrop.GetComponent<AspectRatioFitter>();
        if (!fitter)
        {
            fitter = backdrop.gameObject.AddComponent<AspectRatioFitter>();
        }

        fitter.aspectMode = AspectRatioFitter.AspectMode.HeightControlsWidth;
        fitter.aspectRatio = Mathf.Max(NativeAspect, ScreenAspect);
        Backdrops.Add(fitter);
    }

    // The game keeps its menus inside a 16:9 box. UI Aspect sets how wide that box is; the title
    // menu is left as the game has it. Backdrops follow the screen if its size changes.
    private static void FitMenus()
    {
        Backdrops.RemoveAll(f => !f);
        foreach (var backdrop in Backdrops)
        {
            var wanted = Mathf.Max(NativeAspect, ScreenAspect);
            if (!Mathf.Approximately(backdrop.aspectRatio, wanted))
            {
                backdrop.aspectRatio = wanted;
            }
        }

        if (Time.frameCount % 15 != 0) return;

        var box = UiAspect();
        foreach (var fitter in UnityEngine.Object.FindObjectsOfType<AspectRatioFitter>())
        {
            if (fitter.aspectMode != AspectRatioFitter.AspectMode.FitInParent) continue;
            if (fitter.gameObject.scene.name != null && fitter.gameObject.scene.name.Contains(TitleMenuScene)) continue;

            var id = fitter.GetInstanceID();
            if (!MenuBoxes.TryGetValue(id, out var game))
            {
                game = fitter.aspectRatio;
                MenuBoxes[id] = game;
            }

            // Only the 16:9 boxes are menus; other shapes are pictures.
            if (Mathf.Abs(game - NativeAspect) > 0.01f) continue;

            var wanted = Mathf.Max(game, box);
            if (!Mathf.Approximately(fitter.aspectRatio, wanted))
            {
                fitter.aspectRatio = wanted;
            }
        }
    }

    private static float UiAspect()
    {
        if (Plugin.UiAspect.Value == "Auto") return ScreenAspect;

        return Mathf.Min(AspectOf(Plugin.UiAspect.Value), ScreenAspect);
    }

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // The game measures each background layer from its collider before placing it. Colliders only
    // catch up with their objects on a physics step, so above the physics rate the measure goes
    // stale and the scenery jumps about. Bring them up to date first.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(JK.Scenes.JKScene), nameof(JK.Scenes.JKScene.LateUpdate_BG))]
    public static void JKScene_LateUpdate_BG()
    {
        Physics2D.SyncTransforms();
    }

    // After Start the game walks the character on over a count of 180 frames, a fixed step each
    // frame, so it only looks right at 60 frames a second. Hold 60 until that count is done.
    // The camera normally moves on the physics step, 50 times a second, which skips every sixth
    // frame of the walk-on. Move it every frame for as long as the hold lasts.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(JK.Scenes.JKScene_CH0_1), nameof(JK.Scenes.JKScene_CH0_1.Mainmenu_START_CH0_1))]
    public static void JKScene_CH0_1_Mainmenu_START_CH0_1(JK.Scenes.JKScene_CH0_1 __instance)
    {
        WalkOnLock = true;
        Plugin.ApplyFrameRate();

        var brain = __instance.cm_brain;
        if (!brain) return;

        _cameraTiming = brain.m_UpdateMethod;
        brain.m_UpdateMethod = Cinemachine.CinemachineBrain.UpdateMethod.LateUpdate;
    }

    // The game starts this as soon as the walk-on ends.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(JK.Scenes.JKScene_CH0_1), nameof(JK.Scenes.JKScene_CH0_1.CO_Update))]
    public static void JKScene_CH0_1_CO_Update(JK.Scenes.JKScene_CH0_1 __instance)
    {
        if (!WalkOnLock) return;

        WalkOnLock = false;
        Plugin.ApplyFrameRate();

        var brain = __instance.cm_brain;
        if (!brain) return;

        brain.m_UpdateMethod = _cameraTiming;
    }
}
