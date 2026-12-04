namespace HerosAdventureRoadToPassion;

[HarmonyPatch]
public static class Patches
{
    private const string SpeedButtonPath = "NormalBattle/BattleControlGroup/SpeedButton";

    // Cameras the game runs with its own wide-screen rule, which stops at 21:9.
    private static readonly HashSet<int> GameRuleCameras = [];

    private static Transform _quitToDesktop;

    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    // The game's cameras scale the picture by whole numbers and pick between two layouts: 640 wide
    // for 16:9, and 840 wide with black bars all round for anything wider than 21:9. Past 21:9 this
    // widens the picture to the whole screen instead, at the same zoom the game would use.
    // The main menu is left on the game's rule: its scene is only painted 21:9 wide, and widening
    // it shows the empty space and stray clouds beside the painting.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(PixelPerfectCamera), nameof(PixelPerfectCamera.UpdateCameraProperties))]
    public static void PixelPerfectCamera_UpdateCameraProperties(PixelPerfectCamera __instance)
    {
        var id = __instance.GetInstanceID();
        if (__instance.useWulinCameraRule)
        {
            GameRuleCameras.Add(id);
        }

        if (!GameRuleCameras.Contains(id)) return;

        var camera = __instance.m_Camera;
        var onMainMenu = _mainMenu && _mainMenu.gameObject.activeInHierarchy;
        var wide = Screen.width > Screen.height / 9 * 21 && camera && !camera.targetTexture && !onMainMenu;
        __instance.useWulinCameraRule = !wide;
        if (!wide) return;

        var zoom = Mathf.Max(1, Screen.height / __instance.m_RefResolutionY);
        __instance.m_RefResolutionX = Screen.width / zoom;
        __instance.m_CropFrame = PixelPerfectCamera.CropFrame.Letterbox;
    }

    // The game offers four fixed sizes for windowed mode. The monitor's own size is added to the
    // end, unless the game already has it.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SettingManager), nameof(SettingManager.AfterLoad))]
    [HarmonyPatch(typeof(SettingManager), nameof(SettingManager.ApplyDisplaySetting))]
    public static void SettingManager_AddMonitorSize(SettingManager __instance)
    {
        AddMonitorSize(__instance);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(UISetting), nameof(UISetting.Refresh))]
    public static void UISetting_Refresh()
    {
        AddMonitorSize(SettingManager.Instance);
    }

    private static void AddMonitorSize(SettingManager settings)
    {
        var options = settings?.ResolutionOptions;
        if (options == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        for (var i = 0; i < options.Length; i++)
        {
            if (options[i].x == width && options[i].y == height) return;
        }

        var list = new Il2CppStructArray<Vector2Int>(options.Length + 1);
        for (var i = 0; i < options.Length; i++)
        {
            list[i] = options[i];
        }

        list[options.Length] = new Vector2Int(width, height);
        settings.ResolutionOptions = list;
        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    // The studio logo is the game's start-up loading screen. Each of its steps has fixed waits
    // before, during and after the real loading; those are taken out and the loading left alone.
    // The steps are read one at a time while the screen runs, so they are cleared as it goes.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(WuLin.Test.SplashImageLoadingProgress._Loading_d__4), nameof(WuLin.Test.SplashImageLoadingProgress._Loading_d__4.MoveNext))]
    public static void SplashImageLoadingProgress_Loading(WuLin.Test.SplashImageLoadingProgress._Loading_d__4 __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        var phases = __instance.phases;
        if (phases == null) return;

        var saved = 0f;
        foreach (var phase in phases)
        {
            if (phase == null) continue;

            saved += phase.startWaitingTime + phase.taskMinTime + phase.endWaitingTime;
            phase.startWaitingTime = 0f;
            phase.taskMinTime = 0f;
            phase.endWaitingTime = 0f;
        }

        if (saved > 0f)
        {
            Plugin.Logger.LogInfo($"Skip Intro: took {saved:F1} seconds of waiting out of {phases.Length} start-up steps.");
        }
    }

    // The game sets 60 frames a second with vsync on every time it applies its display settings.
    // Whatever it asks for, the settings from this fix are used instead.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Application), "set_targetFrameRate")]
    public static void Application_SetTargetFrameRate(ref int value)
    {
        value = Plugin.FrameRateLimit;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(QualitySettings), "set_vSyncCount")]
    public static void QualitySettings_SetVSyncCount(ref int value)
    {
        value = Plugin.VSyncCount;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(TargetFrameRate), nameof(TargetFrameRate.Awake))]
    public static void TargetFrameRate_Awake(TargetFrameRate __instance)
    {
        __instance.targetFrameRate = Plugin.FrameRateLimit;
        ApplyFrameRate();
    }

    internal static void ApplyFrameRate()
    {
        QualitySettings.vSyncCount = Plugin.VSyncCount;
        Application.targetFrameRate = Plugin.FrameRateLimit;
    }

    // UI Aspect narrows the HUDs and the settings screen, the same ones the fix has always
    // narrowed. Menus and full-screen pictures are left alone.
    private static readonly List<RectTransform> UiBoxes = [];

    // The main menu and the settings screen are kept 16:9 whatever UI Aspect says. The menu's
    // picture is no wider than 21:9, so on a very wide screen its buttons would sit far out over
    // black, and the settings screen's tabs and title end up a long way from its options.
    private static readonly List<RectTransform> LockedBoxes = [];
    private static RectTransform _mainMenu;

    // Backgrounds inside those that still have to reach the screen edges, with the left and
    // right edges the game gave them.
    private static readonly List<(RectTransform backdrop, float left, float right)> Backdrops = [];

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UISlgMain), nameof(UISlgMain.Start))]
    public static void UISlgMain_Start(UISlgMain __instance)
    {
        AddUiBox(__instance.transform);
        AddBackdrop(__instance.transform.Find("Common/State/StateBg"));
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainMenuUI), nameof(MainMenuUI.Awake))]
    public static void MainMenuUI_Awake(MainMenuUI __instance)
    {
        _mainMenu = AddLockedBox(__instance.transform);

        // Its fade to black still has to cover the whole screen.
        AddBackdrop(__instance.transform.Find("Black"));
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(RoamingUI), nameof(RoamingUI.Start))]
    public static void RoamingUI_Start(RoamingUI __instance)
    {
        AddUiBox(__instance.transform);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BattleUI), nameof(BattleUI.Start))]
    public static void BattleUI_Start_UiBox(BattleUI __instance)
    {
        AddUiBox(__instance.transform);

        _battleActions = __instance.transform.Find(BattleActionsPath)?.TryCast<RectTransform>();
        if (!_battleActions)
        {
            Plugin.Logger.LogWarning("The battle action buttons were not found, so a long label there can still run off the screen.");
            return;
        }

        _battleActionsX = _battleActions.anchoredPosition.x;
        _battleActionsShift = 0f;
    }

    // The world map's painting is 21:9 and no wider, so a wider screen has black down both sides.
    // A mirrored copy of the painting is put on each side: it joins up at the seam, nothing is
    // stretched, and the painting and its location markers stay exactly where the game has them.
    private static Image _mapPainting;
    private static Image _mapLeft;
    private static Image _mapRight;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIWorldMapManager), nameof(UIWorldMapManager.Show))]
    public static void UIWorldMapManager_Show(UIWorldMapManager __instance)
    {
        var painting = __instance.imgWideBg;
        if (!painting)
        {
            Plugin.Logger.LogWarning("The world map's painting was not found, so its sides stay black on screens wider than 21:9.");
            return;
        }

        if (painting == _mapPainting && _mapLeft && _mapRight) return;

        _mapPainting = painting;
        _mapLeft = AddMapSide(painting, -1f);
        _mapRight = AddMapSide(painting, 1f);
    }

    private static Image AddMapSide(Image painting, float side)
    {
        var copy = Object.Instantiate(painting.gameObject, painting.transform.parent);
        copy.name = side < 0f ? "UltrawideMapLeft" : "UltrawideMapRight";
        copy.transform.SetSiblingIndex(painting.transform.GetSiblingIndex() + 1);

        var image = copy.GetComponent<Image>();
        image.raycastTarget = false;
        var rect = image.rectTransform;
        var original = painting.rectTransform;
        rect.anchoredPosition = original.anchoredPosition + new Vector2(side * original.rect.width * original.localScale.x, 0f);
        rect.localScale = new Vector3(-original.localScale.x, original.localScale.y, original.localScale.z);
        return image;
    }

    // The game swaps the painting between maps and tints it by the time of day.
    private static void KeepMapSides()
    {
        if (!_mapPainting || !_mapLeft || !_mapRight) return;

        MatchPainting(_mapLeft);
        MatchPainting(_mapRight);
    }

    private static void MatchPainting(Image side)
    {
        if (side.sprite != _mapPainting.sprite)
        {
            side.sprite = _mapPainting.sprite;
        }

        if (side.color != _mapPainting.color)
        {
            side.color = _mapPainting.color;
        }

        if (side.enabled != _mapPainting.enabled)
        {
            side.enabled = _mapPainting.enabled;
        }
    }

    // The column of action buttons down the right of the battle screen sits close to the edge,
    // and a label wider than its button ("Hidden Weapon" in English) runs off it. The column is
    // moved in by however much the widest label overhangs.
    private const string BattleActionsPath = "NormalBattle/Actions";
    private const float LabelMargin = 12f;
    private static RectTransform _battleActions;
    private static float _battleActionsX;
    private static float _battleActionsShift;
    private static float _nextLabelLook;

    private static void KeepBattleLabelsOnScreen()
    {
        if (!_battleActions || !_battleActions.gameObject.activeInHierarchy) return;
        if (Time.unscaledTime < _nextLabelLook) return;

        _nextLabelLook = Time.unscaledTime + 0.5f;
        var box = _battleActions.parent.TryCast<RectTransform>();
        if (!box) return;

        // Measured in the column's parent's units, with the column back where the game put it.
        var corners = new Il2CppStructArray<Vector3>(4);
        box.GetWorldCorners(corners);
        var edge = box.InverseTransformPoint(corners[2]).x - LabelMargin;
        var furthest = float.MinValue;
        foreach (var label in _battleActions.GetComponentsInChildren<TMP_Text>(false))
        {
            var right = label.transform.TransformPoint(label.textBounds.max);
            furthest = Mathf.Max(furthest, box.InverseTransformPoint(right).x + _battleActionsShift);
        }

        var shift = Mathf.Max(0f, furthest - edge);
        if (Mathf.Abs(shift - _battleActionsShift) < 0.5f) return;

        _battleActionsShift = shift;
        _battleActions.anchoredPosition = new Vector2(_battleActionsX - shift, _battleActions.anchoredPosition.y);
        Plugin.Logger.LogInfo($"Battle action buttons moved in by {shift:F0} so their labels fit.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScenarioSkipButton), nameof(ScenarioSkipButton.Awake))]
    public static void ScenarioSkipButton_Awake(ScenarioSkipButton __instance)
    {
        AddUiBox(__instance.transform);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UISetting), nameof(UISetting.Awake))]
    public static void UISetting_Awake(UISetting __instance)
    {
        var center = __instance.transform.Find("Center");
        AddLockedBox(center);
        AddBackdrop(center ? center.Find("Bg") : null);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BlurBg), nameof(BlurBg.OnEnable))]
    public static void BlurBg_OnEnable(BlurBg __instance)
    {
        AddBackdrop(__instance.transform);
    }

    private static RectTransform AddLockedBox(Transform transform)
    {
        AddUiBox(transform);
        var box = UiBoxes.FirstOrDefault(b => b == transform);
        LockedBoxes.RemoveAll(b => !b);
        if (box && !LockedBoxes.Any(b => b == box))
        {
            LockedBoxes.Add(box);
        }

        return box;
    }

    private static void AddUiBox(Transform transform)
    {
        var box = transform ? transform.TryCast<RectTransform>() : null;
        if (!box || UiBoxes.Any(b => b == box)) return;

        if (box.anchorMin.x > 0.01f || box.anchorMax.x < 0.99f)
        {
            Plugin.Logger.LogWarning($"{box.name} does not span the screen, UI Aspect leaves it alone.");
            return;
        }

        UiBoxes.Add(box);
    }

    private static void AddBackdrop(Transform transform)
    {
        var backdrop = transform ? transform.TryCast<RectTransform>() : null;
        if (!backdrop || Backdrops.Any(b => b.backdrop == backdrop)) return;

        Backdrops.Add((backdrop, backdrop.offsetMin.x, backdrop.offsetMax.x));
    }

    internal static void ApplyUiAspect()
    {
        KeepBattleLabelsOnScreen();
        KeepMapSides();
        UiBoxes.RemoveAll(b => !b);
        Backdrops.RemoveAll(b => !b.backdrop);

        foreach (var box in UiBoxes)
        {
            var inset = InsetFor(box);
            if (Mathf.Approximately(box.offsetMin.x, inset) && Mathf.Approximately(box.offsetMax.x, -inset)) continue;

            box.offsetMin = new Vector2(inset, box.offsetMin.y);
            box.offsetMax = new Vector2(-inset, box.offsetMax.y);
        }

        foreach (var (backdrop, left, right) in Backdrops)
        {
            var inset = 0f;
            foreach (var box in UiBoxes)
            {
                if (backdrop != box && backdrop.IsChildOf(box))
                {
                    inset = InsetFor(box);
                }
            }

            if (Mathf.Approximately(backdrop.offsetMin.x, left - inset) && Mathf.Approximately(backdrop.offsetMax.x, right + inset)) continue;

            backdrop.offsetMin = new Vector2(left - inset, backdrop.offsetMin.y);
            backdrop.offsetMax = new Vector2(right + inset, backdrop.offsetMax.y);
        }
    }

    private static bool IsLocked(RectTransform box)
    {
        foreach (var locked in LockedBoxes)
        {
            if (locked == box) return true;
        }

        return false;
    }

    // How far a box's sides come in for the chosen aspect, in the box's parent's units.
    private static float InsetFor(RectTransform box)
    {
        var parent = box.parent ? box.parent.TryCast<RectTransform>() : null;
        if (!parent) return 0f;
        if (IsLocked(box)) return Mathf.Max(0f, (parent.rect.width - parent.rect.height * 16f / 9f) / 2f);
        if (Plugin.UiAspect.Value == "Auto") return 0f;

        return Mathf.Max(0f, (parent.rect.width - parent.rect.height * AspectOf(Plugin.UiAspect.Value)) / 2f);
    }

    // Esc closes the settings screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UISetting), nameof(UISetting.Update))]
    public static void UISetting_Update(UISetting __instance)
    {
        if (Input.GetKeyUp(KeyCode.Escape))
        {
            __instance.CloseButton.onClick.Invoke();
        }
    }

    // The battle speed button steps from the speed the game is really running at.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(BattleUI), nameof(BattleUI.Start))]
    public static void BattleUI_Start(BattleUI __instance)
    {
        var speedButton = __instance.transform.Find(SpeedButtonPath);
        if (!speedButton)
        {
            Plugin.Logger.LogWarning("The battle speed button was not found.");
            return;
        }

        var button = speedButton.GetComponent<Button>();
        button.onClick.RemoveAllListeners();
        button.onClick.AddListener((UnityAction)ClickSpeed);
    }

    private static void ClickSpeed()
    {
        BattleUI.Instance.SwitchSpeed(Mathf.RoundToInt(Time.timeScale));
    }

    // A right click on the battle speed button puts the speed back to normal.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Button), nameof(Button.OnPointerClick))]
    public static void Button_OnPointerClick(Button __instance, PointerEventData eventData)
    {
        if (eventData.button != PointerEventData.InputButton.Right) return;
        if (!__instance.name.Equals("SpeedButton", StringComparison.OrdinalIgnoreCase)) return;

        BattleUI.Instance.SwitchSpeed(1);
    }

    // The pause menu only offers quitting to the main menu, so it gets a Quit to Desktop button.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(EscUI), nameof(EscUI.Show), typeof(bool))]
    [HarmonyPatch(typeof(EscUI), nameof(EscUI.Show), typeof(EscUI.SubUI))]
    [HarmonyPatch(typeof(EscUI), nameof(EscUI.Show), typeof(EscUI.SubUI), typeof(bool))]
    public static void EscUI_Show(EscUI __instance)
    {
        if (_quitToDesktop) return;

        var quitButton = __instance.main_Quit ? __instance.main_Quit.transform : null;
        var menu = quitButton ? quitButton.parent : null;
        if (!menu)
        {
            Plugin.Logger.LogWarning("The pause menu's quit button was not found.");
            return;
        }

        // Shrunk so the extra button fits.
        menu.localScale = new Vector3(0.75f, 0.75f, 1f);
        _quitToDesktop = Object.Instantiate(quitButton, menu, true);

        var text = _quitToDesktop.GetComponentInChildren<TextMeshProUGUI>();
        if (text)
        {
            text.text = "Quit to Desktop";
        }

        var button = _quitToDesktop.GetComponent<Button>();
        button.onClick.RemoveAllListeners();
        button.onClick.AddListener((UnityAction)Application.Quit);
    }
}
