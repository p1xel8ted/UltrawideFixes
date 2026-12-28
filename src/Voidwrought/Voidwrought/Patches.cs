namespace Voidwrought;

[Harmony]
public static class Patches
{
    private const string RootCanvas = "RootCanvas";
    private const string ScreenFade = "Screen Fade";
    private const string CinematicBlinds = "Cinematic Blinds";
    private const string Sinai = "sinai";
    private const string LoadingCanvas = "Loading Canvas";
    private const string StartLoadingState = "Start Loading";
    private const string MainMenuCanvas = "Main Menu";
    private const string SettingsCanvas = "Settings";
    private static readonly List<Canvas> MenuCanvases = [];
    private static Canvas HudCanvas { get; set; }
    private static readonly Dictionary<RectTransform, (float min, float max, float fittedMin, float fittedMax)> OriginalAnchors = [];

    // The HUD canvas also holds the shop, excavation and teleport screens, so those follow the menu option.
    private static bool IsMenuPart(string name) => name.Contains("Menu") || name.Contains("Map") || name.Contains("Shop");

    // The game's UI canvases are full-screen canvases that Unity sizes itself, so they can't be made narrower.
    // Instead pull the left and right anchors of everything directly inside them towards the middle, so
    // edge-pinned buttons move into the 16:9 area. The original anchors are kept for switching back.
    internal static void UpdateLayout()
    {
        foreach (var canvas in MenuCanvases.Where(canvas => canvas))
        {
            foreach (Transform child in canvas.transform)
            {
                Squeeze(child, !Plugin.ExpandMenus.Value);
            }
        }

        if (!HudCanvas) return;
        foreach (Transform child in HudCanvas.transform)
        {
            // Full-screen layers stay full width.
            if (child.name is ScreenFade or CinematicBlinds) continue;
            Squeeze(child, IsMenuPart(child.name) ? !Plugin.ExpandMenus.Value : !Plugin.ExpandHUD.Value);
        }
    }

    private static void Squeeze(Transform child, bool constrain)
    {
        if (child is not RectTransform rect) return;

        var min = rect.anchorMin.x;
        var max = rect.anchorMax.x;
        // Only undo an edge if it still has the value we wrote. The game can change either edge independently.
        if (OriginalAnchors.TryGetValue(rect, out var previous))
        {
            if (min == previous.fittedMin) { min = previous.min; }
            if (max == previous.fittedMax) { max = previous.max; }
        }

        var share = constrain ? 16f / 9f / ((float)Plugin.MainWidth / Plugin.MainHeight) : 1f;
        if (share < 1f)
        {
            var fittedMin = 0.5f + (min - 0.5f) * share;
            var fittedMax = 0.5f + (max - 0.5f) * share;
            OriginalAnchors[rect] = (min, max, fittedMin, fittedMax);
            min = fittedMin;
            max = fittedMax;
        }
        else
        {
            OriginalAnchors.Remove(rect);
        }

        if (rect.anchorMin.x != min) { rect.anchorMin = rect.anchorMin with { x = min }; }
        if (rect.anchorMax.x != max) { rect.anchorMax = rect.anchorMax with { x = max }; }
    }

    private static void AddMenuCanvas(Canvas canvas)
    {
        if (!canvas || MenuCanvases.Contains(canvas)) return;
        MenuCanvases.Add(canvas);
        UpdateLayout();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.name == RootCanvas)
        {
            HudCanvas = __instance.GetComponent<Canvas>();
            UpdateLayout();

            var fader = __instance.transform.Find(ScreenFade);
            if (fader)
            {
                fader.transform.localScale = fader.transform.localScale with { x = 50 };
            }
        }

        // The main menu and the in-game settings screen are their own canvases.
        if (__instance.name is MainMenuCanvas or SettingsCanvas)
        {
            var canvas = __instance.GetComponent<Canvas>();
            if (canvas && canvas.isRootCanvas)
            {
                AddMenuCanvas(canvas);
            }
        }

        if (__instance.name.ToLower().Contains(Sinai, StringComparison.OrdinalIgnoreCase)) return;

        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize)
        {
            __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.Expand;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(DialogueSystem), nameof(DialogueSystem.Start))]
    public static void DialogueSystem_Start(DialogueSystem __instance)
    {
        AddMenuCanvas(__instance.canvas);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Menu), nameof(Menu.Start))]
    public static void Menu_Start(Menu __instance)
    {
        AddMenuCanvas(__instance.canvas);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Menu), nameof(Menu.Open), typeof(int))]
    [HarmonyPatch(typeof(Menu), nameof(Menu.Open), typeof(InputActionEventData))]
    public static void Menu_Open(Menu __instance)
    {
        // Pick up any pages the menu has created since it last opened.
        UpdateLayout();
    }

    // The start-up graph plays the publisher logo, the Kwalee video and the save warning before it starts loading.
    // Jump straight to the loading step.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PlayMakerFSM), nameof(PlayMakerFSM.Start))]
    public static void PlayMakerFSM_Start(PlayMakerFSM __instance)
    {
        if (__instance.name != LoadingCanvas || __instance.FsmName != "FSM") return;
        if (__instance.Fsm.States.All(s => s.Name != StartLoadingState)) return;

        __instance.Fsm.SetState(StartLoadingState);
        Plugin.Log.LogInfo("Skipped the start-up logos and save warning");
    }

    // The game's own FOV for each virtual camera, and the value we last set on it.
    private static readonly Dictionary<int, (float gameFov, float ourFov)> LensFovs = [];

    // Apply the Field of View setting to the gameplay camera. If the lens still has the value we set last frame
    // the game hasn't changed it, so keep using the game's value instead of multiplying again.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameCamera), nameof(GameCamera.Update))]
    public static void GameCamera_Update(GameCamera __instance)
    {
        var vcam = __instance.cameraController;
        if (!vcam) return;

        var lens = vcam.m_Lens;
        if (lens.Orthographic) return;

        var id = vcam.GetInstanceID();
        var current = lens.FieldOfView;
        var gameFov = LensFovs.TryGetValue(id, out var last) && Mathf.Approximately(current, last.ourFov) ? last.gameFov : current;
        var ourFov = gameFov * Plugin.FieldOfView.Value;
        if (Mathf.Approximately(current, ourFov)) return;

        lens.FieldOfView = ourFov;
        vcam.m_Lens = lens;
        LensFovs[id] = (gameFov, ourFov);
    }
}
