namespace DeathMustDie;

[Harmony]
public static class Patches
{
    private const float BaseAspect = 16f / 9f;

    private static RectTransform MenuScreen { get; set; }
    private static bool MenuShown { get; set; }
    private static float Aspect { get; set; } = BaseAspect;
    private static readonly Dictionary<RectTransform, (Vector2 Min, Vector2 Max, Vector2 Size, Vector2 Position)> Originals = new();

    internal static void OnResolutionChanged(SerializableResolution resolution)
    {
        Aspect = resolution.Width / (float) resolution.Height;
        FitMenu();
        FitBackground();
    }

    // The menu background art is drawn for 16:9. Stretch it sideways to cover wider screens.
    internal static void FitBackground()
    {
        if (ParallaxCamera.Layers.Count == 0) return;

        var background = ParallaxCamera.Layers[0].transform.parent;
        var stretch = Plugin.StretchMenuBackground.Value && Aspect > BaseAspect + 0.01f;
        background.localScale = background.localScale with {x = stretch ? Aspect / BaseAspect : 1f};
    }

    // Keeps a piece of UI 16:9 wide and centred on wider screens, and puts it back as the game had it otherwise.
    private static void FitTo16By9(RectTransform rect)
    {
        if (!Originals.TryGetValue(rect, out var original))
        {
            foreach (var gone in Originals.Keys.Where(k => k == null).ToList())
            {
                Originals.Remove(gone);
            }

            original = (rect.anchorMin, rect.anchorMax, rect.sizeDelta, rect.anchoredPosition);
            Originals[rect] = original;
        }

        var wide = Aspect > BaseAspect + 0.01f;
        rect.anchorMin = wide ? original.Min with {x = 0.5f} : original.Min;
        rect.anchorMax = wide ? original.Max with {x = 0.5f} : original.Max;
        rect.sizeDelta = wide ? original.Size with {x = CanvasUtils.DefaultResolution.x} : original.Size;
        rect.anchoredPosition = wide ? original.Position with {x = 0f} : original.Position;
    }

    // The logo sits a fixed distance from the left edge but the buttons are placed by screen percentage,
    // so they only line up at 16:9.
    private static void FitMenu()
    {
        if (MenuScreen == null) return;
        FitTo16By9(MenuScreen);
    }

    // The loading indicator is laid out for 16:9. The black background behind it stays full width.
    private static void FitLoadingScreen(GUI_LoadingScreen loadingScreen)
    {
        if (loadingScreen == null || loadingScreen._indicatorGroup == null)
        {
            Plugin.Log.LogWarning("Loading indicator not found, loading screen left as the game lays it out.");
            return;
        }

        FitTo16By9(loadingScreen._indicatorGroup.GetComponent<RectTransform>());
    }

    // The loading screen is already showing when the game starts, before its options are read.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameManager), nameof(GameManager.Awake))]
    public static void GameManager_Awake(GameManager __instance)
    {
        Aspect = Screen.width / (float) Screen.height;
        FitLoadingScreen(__instance._loadingScreen);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(GUI_LoadingScreen), nameof(GUI_LoadingScreen.ShowLoadingAsync))]
    public static void GUI_LoadingScreen_ShowLoadingAsync(GUI_LoadingScreen __instance)
    {
        FitLoadingScreen(__instance);
    }

    // Unity's list can miss the monitor's own resolution, so add it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Option_Resolution), nameof(Option_Resolution.GetSupportedResolutions))]
    public static void Option_Resolution_GetSupportedResolutions(ref IEnumerable<Resolution> __result)
    {
        var display = new Resolution {width = Display.main.systemWidth, height = Display.main.systemHeight};
        __result = __result.Append(display).Distinct().OrderBy(r => r.width).ThenBy(r => r.height).ToList();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Facade_MainMenu), nameof(Facade_MainMenu.Start))]
    public static void Facade_MainMenu_Start(Facade_MainMenu __instance)
    {
        var screen = Object.FindObjectOfType<Screen_MainMenuDefault>(true);
        if (screen == null)
        {
            Plugin.Log.LogWarning("Main menu screen not found, menu left as the game lays it out.");
        }
        else
        {
            MenuScreen = screen.GetComponent<RectTransform>();
            FitMenu();
        }

        FitBackground();

        if (Plugin.RemoveExcessMenuItems.Value)
        {
            RemoveExcessMenuItems(__instance);
        }
    }

    private static void RemoveExcessMenuItems(Facade_MainMenu menu)
    {
        foreach (var button in menu._sideButtons.Selectables)
        {
            button.SetInteractable(false);
            button.gameObject.SetActive(false);
        }

        var kept = new List<ClawSelectable<MainMenuOption>>();
        foreach (var button in menu._buttons.Selectables)
        {
            if (button._interactionValue is MainMenuOption.PatchNotes or MainMenuOption.Credits)
            {
                button.SetInteractable(false);
                button.gameObject.SetActive(false);
            }
            else
            {
                kept.Add(button);
            }
        }

        if (kept.Count == menu._buttons.Selectables.Count)
        {
            Plugin.Log.LogWarning("Patch Notes and Credits buttons not found, main menu left as it is.");
            return;
        }

        // Up and down would otherwise still point at the hidden buttons.
        for (var i = 0; i < kept.Count; i++)
        {
            kept[i].SetMoveTarget(MoveDirection.Down, kept[(i + 1) % kept.Count].gameObject);
            kept[i].SetMoveTarget(MoveDirection.Up, kept[(i + kept.Count - 1) % kept.Count].gameObject);
        }
    }

    // Presses Play once the menu is ready, the first time it loads. Waiting for the game to finish the
    // transition matters: Play uses the menu state, which is only handed over at this point.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameState_MainMenu), nameof(GameState_MainMenu.OnTransitionComplete))]
    public static void GameState_MainMenu_OnTransitionComplete()
    {
        if (MenuShown) return;
        MenuShown = true;

        if (!Plugin.LoadStraightIntoGame.Value || Input.GetKey(KeyCode.LeftShift)) return;
        SingletonBehaviour<Facade_MainMenu>.Instance.OnStartClick();
    }
}
