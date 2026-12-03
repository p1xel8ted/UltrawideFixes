namespace NIMRODS;

[Harmony]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    private static RectTransform _hudHolder;
    private static RectTransform _menuInner;
    private static int _lastWidth;
    private static int _lastHeight;
    private static int _applyIn;

#if DEBUG
    // Test builds pretend the monitor is this size, to show the resolution option gains a size it lacks.
    private const int TestWidth = 3000;
    private const int TestHeight = 1200;
    private static int MonitorWidth => TestWidth;
    private static int MonitorHeight => TestHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    // How the game had each box the fix has resized: its anchors, extra width and position, left to right.
    private static readonly Dictionary<int, (float AnchorMin, float AnchorMax, float Width, float Position)> GameLayout = new();

    // The game pins each HUD group to the left edge, the middle or the right edge of Holder, which spans the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIPlayerHUDDisplay), nameof(UIPlayerHUDDisplay.Start))]
    public static void UIPlayerHUDDisplay_Start(UIPlayerHUDDisplay __instance)
    {
        var holder = __instance.transform.Find("PlayerCanvas/Holder");
        _hudHolder = holder ? holder.TryCast<RectTransform>() : null;
        if (!_hudHolder)
        {
            Plugin.Logger.LogWarning("PlayerCanvas/Holder not found, the HUD layout may have changed.");
            return;
        }

        UpdateHudWidth();
        _applyIn = 2;
    }

    // The main menu pins its title and buttons to the left edge of the screen and its links to the right.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIMainMenuHUD), nameof(UIMainMenuHUD.Awake))]
    public static void UIMainMenuHUD_Awake(UIMainMenuHUD __instance)
    {
        _menuInner = __instance.innerCanvasGroup ? __instance.innerCanvasGroup.GetComponent<RectTransform>() : null;
        if (!_menuInner)
        {
            Plugin.Logger.LogWarning("The main menu's inner group was not found, the menu stays spread across the screen.");
            return;
        }

        BoxMainMenu();
        _applyIn = 2;
    }

    // This is where the game itself watches for the window changing size. The boxes are sized again a
    // couple of frames after a change, once the game's UI has taken the new size.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenResolutionManager.ScreenResolutionManagerMonobehaviour), nameof(ScreenResolutionManager.ScreenResolutionManagerMonobehaviour.Update))]
    public static void ScreenResolutionManagerMonobehaviour_Update()
    {
        Plugin.FirstFrame = true;
        if (Screen.width != _lastWidth || Screen.height != _lastHeight)
        {
            _lastWidth = Screen.width;
            _lastHeight = Screen.height;
            _applyIn = 2;
            return;
        }

        if (_applyIn <= 0 || --_applyIn > 0) return;

        UpdateHudWidth();
        BoxMainMenu();
    }

    // The game's resolution option can miss the monitor's own size, so add it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIResolutionCycle), nameof(UIResolutionCycle.Awake))]
    [HarmonyPatch(typeof(UIResolutionCycle), nameof(UIResolutionCycle.Reinit))]
    public static void UIResolutionCycle_Resolutions(UIResolutionCycle __instance)
    {
        var sizes = __instance._resolutions;
        if (sizes == null)
        {
            Plugin.Logger.LogWarning("The resolution option has no list yet, the monitor's size was not added.");
            return;
        }

        var monitor = new Vector2Int(MonitorWidth, MonitorHeight);
        var had = sizes.Contains(monitor);
        if (!had)
        {
            sizes.Add(monitor);
        }

        var all = new List<string>();
        foreach (var size in sizes)
        {
            all.Add($"{size.x}x{size.y}");
        }

        Plugin.Logger.LogInfo($"Resolution option: {MonitorWidth}x{MonitorHeight} {(had ? "was already offered" : "added")}. Now offers {string.Join(", ", all)}.");
    }

    private static bool IsWide => Screen.width > Screen.height * NativeAspect + 1f;

    // Keeps the main menu in a 16:9 box in the middle of the screen. Its blurred background stays full width.
    private static void BoxMainMenu()
    {
        if (!_menuInner) return;

        var parent = _menuInner.parent.TryCast<RectTransform>();
        if (parent == null) return;

        SetWidth(_menuInner, IsWide ? parent.rect.height * NativeAspect : null);
        Plugin.Logger.LogInfo($"Main menu is {_menuInner.rect.width:F0} wide in a {parent.rect.width:F0} wide screen.");
    }

    internal static void UpdateHudWidth()
    {
        if (!_hudHolder) return;

        var screen = _hudHolder.parent.TryCast<RectTransform>();
        if (screen == null) return;

        var full = screen.rect.width;
        var wanted = Mathf.Min(screen.rect.height * HudAspect(), full);
        var narrower = wanted < full - 0.5f;
        SetWidth(_hudHolder, narrower ? wanted : null);

        // The hit flash and the other full-screen pictures live in the same box; keep those at the screen's width.
        // They are the stretched pieces with nothing inside them. The XP bar is stretched too but follows the HUD.
        for (var i = 0; i < _hudHolder.childCount; i++)
        {
            var piece = _hudHolder.GetChild(i).TryCast<RectTransform>();
            if (piece == null || piece.childCount > 0 || piece.GetComponent<AspectRatioFitter>()) continue;
            if (!GameLayout.ContainsKey(piece.GetInstanceID()) && (piece.anchorMin.x > 0.01f || piece.anchorMax.x < 0.99f)) continue;

            Remember(piece);
            var game = GameLayout[piece.GetInstanceID()];
            piece.sizeDelta = new Vector2(game.Width + (narrower ? full - wanted : 0f), piece.sizeDelta.y);
        }

        Plugin.Logger.LogInfo($"HUD is {_hudHolder.rect.width:F0} wide in a {full:F0} wide screen.");
    }

    private static void Remember(RectTransform box)
    {
        var id = box.GetInstanceID();
        if (!GameLayout.ContainsKey(id))
        {
            GameLayout[id] = (box.anchorMin.x, box.anchorMax.x, box.sizeDelta.x, box.anchoredPosition.x);
        }
    }

    // Centres a box at the given width, or puts it back as the game had it when no width is given.
    private static void SetWidth(RectTransform box, float? width)
    {
        Remember(box);
        var game = GameLayout[box.GetInstanceID()];
        if (width is not { } wide)
        {
            box.anchorMin = new Vector2(game.AnchorMin, box.anchorMin.y);
            box.anchorMax = new Vector2(game.AnchorMax, box.anchorMax.y);
            box.sizeDelta = new Vector2(game.Width, box.sizeDelta.y);
            box.anchoredPosition = new Vector2(game.Position, box.anchoredPosition.y);
            return;
        }

        box.anchorMin = new Vector2(0.5f, box.anchorMin.y);
        box.anchorMax = new Vector2(0.5f, box.anchorMax.y);
        box.sizeDelta = new Vector2(wide, box.sizeDelta.y);
        box.anchoredPosition = new Vector2((box.pivot.x - 0.5f) * wide, box.anchoredPosition.y);
    }

    private static float HudAspect()
    {
        var screen = Screen.width / (float)Screen.height;
        if (screen <= NativeAspect) return NativeAspect;

        if (Plugin.HudAspect.Value == "Auto") return screen;

        return Mathf.Min(AspectOf(Plugin.HudAspect.Value), screen);
    }

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }
}
