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

        MenuButtons.Clear();
        ApplyMenuItems();
    }

    // How the game had each button the fix has hidden: usable or not, and its neighbours up and down.
    private static readonly Dictionary<ClawSelectable<MainMenuOption>, (bool Usable, GameObject Up, GameObject Down)> MenuButtons = new();

    // Hides or brings back Patch Notes, Credits and the Discord and Steam buttons to match the setting.
    internal static void ApplyMenuItems()
    {
        var menu = SingletonBehaviour<Facade_MainMenu>.Instance;
        if (menu == null) return;

        var hide = Plugin.RemoveExcessMenuItems.Value;
        if (!hide && MenuButtons.Count == 0) return;

        var kept = new List<ClawSelectable<MainMenuOption>>();
        var extras = menu._sideButtons.Selectables.ToList();
        foreach (var button in menu._buttons.Selectables)
        {
            if (button._interactionValue is MainMenuOption.PatchNotes or MainMenuOption.Credits)
            {
                extras.Add(button);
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

        foreach (var button in extras.Concat(kept))
        {
            if (!MenuButtons.ContainsKey(button))
            {
                MenuButtons[button] = (button._interactable, button.GetMoveTarget(MoveDirection.Up), button.GetMoveTarget(MoveDirection.Down));
            }
        }

        foreach (var button in extras)
        {
            button.SetInteractable(!hide && MenuButtons[button].Usable);
            button.gameObject.SetActive(!hide);
        }

        // Up and down would otherwise still point at the hidden buttons.
        for (var i = 0; i < kept.Count; i++)
        {
            var original = MenuButtons[kept[i]];
            kept[i].SetMoveTarget(MoveDirection.Down, hide ? kept[(i + 1) % kept.Count].gameObject : original.Down);
            kept[i].SetMoveTarget(MoveDirection.Up, hide ? kept[(i + kept.Count - 1) % kept.Count].gameObject : original.Up);
        }

        if (!hide)
        {
            MenuButtons.Clear();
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
