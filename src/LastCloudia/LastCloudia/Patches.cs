namespace LastCloudia;

[Harmony]
public static class Patches
{
    private static Transform TargetSwitchButtons { get; set; }
    private static Transform Actions { get; set; }
    private static Transform UnitButtons { get; set; }

    // Where the game put each battle button, so the Default layout can be put back.
    private static readonly List<(Transform Piece, Vector3 LocalPosition)> GamePositions = [];

    internal static string PathOf(Transform transform)
    {
        var path = transform.name;
        while (transform.parent)
        {
            transform = transform.parent;
            path = transform.name + "/" + path;
        }

        return path;
    }

    private static Transform FindDeepChild(Transform parent, string name)
    {
        for (var i = 0; i < parent.childCount; i++)
        {
            var child = parent.GetChild(i);
            if (child.name == name) return child;

            var result = FindDeepChild(child, name);
            if (result) return result;
        }

        return null;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIFirstGetPage), nameof(UIFirstGetPage.Show))]
    [HarmonyPatch(typeof(UIFirstGetPage), nameof(UIFirstGetPage.FrontShow))]
    public static void UIFirstGetPage_Show(UIFirstGetPage __instance)
    {
        StretchEdgeEffect(__instance.transform.Find("btm_eff"));
    }

    // These strips are rotated, so the screen width goes in as their height.
    private static void StretchEdgeEffect(Transform effect)
    {
        if (!effect) return;

        effect.localPosition = effect.localPosition with { x = -(CanvasWidth / 2f) };
        effect.GetComponent<RectTransform>().sizeDelta = new Vector2(400f, CanvasWidth);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.Activate))]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.Show), typeof(bool))]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.Show), typeof(PlayerUnit), typeof(Il2CppSystem.Action<bool>), typeof(BtlUnitSelect))]
    public static void BtlMagicMenuPanel_Show(BtlMagicMenuPanel __instance)
    {
        var deco = __instance.transform.FindChild("window/deco_flame");
        if (deco)
        {
            deco.gameObject.SetActive(false);
        }

        var bk = __instance.transform.FindChild("window/bk");
        if (bk)
        {
            bk.localScale = bk.localScale with { x = 20f };
        }
    }

    // The spell menu's band is stretched across the screen, and the menu is drawn by a camera that comes
    // after the one drawing the battle buttons. So in the moved layouts it covered the party portraits,
    // which are tapped to change who casts. While the menu is up it is handed to the battle buttons'
    // camera, where the portraits can be put in front of it.
    private const int AboveSpellMenu = 51;
    private static int _portraitOrder;
    private static bool _portraitOverride;
    private static bool _portraitsRaised;
    private static Canvas _menuCanvas;
    private static Camera _menuCamera;
    private static float _menuDistance;

    private static void RaisePortraits(BtlMagicMenuPanel menu, bool raise)
    {
        if (!UnitButtons || raise == _portraitsRaised) return;
        if (raise && Plugin.HudLayoutOption.Value == Plugin.HudLayout.Default) return;

        var portraits = UnitButtons.GetComponent<Canvas>();
        if (!portraits)
        {
            Plugin.Logger.LogWarning("Spell menu: the party portraits have no canvas of their own, so the menu may cover them.");
            return;
        }

        if (raise)
        {
            var hud = portraits.rootCanvas;
            var menuPiece = menu.GetComponentInParent<Canvas>();
            _menuCanvas = menuPiece ? menuPiece.rootCanvas : null;
            if (!_menuCanvas || !hud || !hud.worldCamera)
            {
                Plugin.Logger.LogWarning("Spell menu: its canvas or the battle camera was not found, so the menu may cover the party portraits.");
                return;
            }

            _menuCamera = _menuCanvas.worldCamera;
            _menuDistance = _menuCanvas.planeDistance;
            _menuCanvas.worldCamera = hud.worldCamera;
            _menuCanvas.planeDistance = hud.planeDistance;

            _portraitOverride = portraits.overrideSorting;
            _portraitOrder = portraits.sortingOrder;
            portraits.overrideSorting = true;
            portraits.sortingOrder = Mathf.Max(AboveSpellMenu, _menuCanvas.sortingOrder + 1);
        }
        else
        {
            portraits.sortingOrder = _portraitOrder;
            portraits.overrideSorting = _portraitOverride;
            if (_menuCanvas)
            {
                _menuCanvas.worldCamera = _menuCamera;
                _menuCanvas.planeDistance = _menuDistance;
            }
        }

        _portraitsRaised = raise;
        Plugin.Logger.LogInfo(raise ? "Spell menu opened: party portraits drawn in front of it." : "Spell menu closed: party portraits back where they were.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.Show), typeof(PlayerUnit), typeof(Il2CppSystem.Action<bool>), typeof(BtlUnitSelect))]
    public static void BtlMagicMenuPanel_Opened(BtlMagicMenuPanel __instance)
    {
        RaisePortraits(__instance, true);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.Hide))]
    [HarmonyPatch(typeof(BtlMagicMenuPanel), nameof(BtlMagicMenuPanel.OnFinishHide))]
    public static void BtlMagicMenuPanel_Closed(BtlMagicMenuPanel __instance)
    {
        RaisePortraits(__instance, false);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraSetting), nameof(CameraSetting.GetSetting))]
    public static void CameraSetting_GetSetting(CameraSetting __instance)
    {
        __instance.screenY = 648f / TunedHeight;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UICanvasScalerSimulator), nameof(UICanvasScalerSimulator.Start))]
    public static void UICanvasScalerSimulator_Start(UICanvasScalerSimulator __instance)
    {
        // The jewellery curtain at the sides.
        if (__instance.name.Equals("curtain"))
        {
            __instance.gameObject.SetActive(false);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UICanvasAlphaFader), nameof(UICanvasAlphaFader.OnEnable))]
    public static void UICanvasAlphaFader_OnEnable(UICanvasAlphaFader __instance)
    {
        var brown = __instance.transform.Find("overlay");
        if (brown)
        {
            brown.gameObject.SetActive(false);
        }

        var footer = __instance.transform.FindChild("bottom/screen_footer");
        if (footer)
        {
            footer.gameObject.SetActive(false);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIEventDungeonPage), nameof(UIEventDungeonPage.EnterModal))]
    [HarmonyPatch(typeof(UIEventDungeonPage2), nameof(UIEventDungeonPage2.EnterModal))]
    public static void UIEventDungeonPage_EnterModal(UISingletonPageBase<UIEventDungeonPage> __instance)
    {
        NarrowBackFrame(__instance.transform.FindChild("Panel/backFrame"));
    }

    private static void NarrowBackFrame(Transform backFrame)
    {
        if (!backFrame) return;

        var rect = backFrame.GetComponent<RectTransform>();
        rect.sizeDelta = rect.sizeDelta with { x = -Plugin.NativeWidth };
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UINewsList), nameof(UINewsList.Setup))]
    [HarmonyPatch(typeof(UINewsList), nameof(UINewsList.OnContentLayoutGroup))]
    public static void UINewsList_Setup(UINewsList __instance)
    {
        NarrowBackFrame(__instance.transform.FindChild("backFrame"));

        var frontFrame = __instance.transform.FindChild("frontFrame");
        if (frontFrame)
        {
            frontFrame.gameObject.SetActive(false);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(HeaderRenderer), nameof(HeaderRenderer.Start))]
    [HarmonyPatch(typeof(HeaderRenderer), nameof(HeaderRenderer.UpdateUI))]
    public static void HeaderRenderer_UpdateUI(HeaderRenderer __instance)
    {
        var shadow = __instance.transform.Find("shadow_effect");
        if (!shadow) return;

        var rect = shadow.GetComponent<RectTransform>();
        rect.sizeDelta = rect.sizeDelta with { x = CanvasWidth };
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BattleUiPanelMain), nameof(BattleUiPanelMain.OnLoaded))]
    public static void BattleUiPanelMain_OnLoaded(BattleUiPanelMain __instance)
    {
        TargetSwitchButtons = __instance.transform.Find("Interactable/Bottom/footer");
        UnitButtons = __instance.transform.Find("Interactable/Bottom/unit");
        Actions = __instance.transform.Find("Interactable/Bottom/action");
        GamePositions.Clear();
        _portraitsRaised = false;

        if (!TargetSwitchButtons || !UnitButtons || !Actions)
        {
            Plugin.Logger.LogWarning("Battle HUD: a button group was not found, so the HUD layout may be incomplete.");
        }

        // The phone-style bar behind the bottom buttons.
        var bg = __instance.transform.Find("Interactable/Bottom/bg");
        if (bg)
        {
            bg.gameObject.SetActive(false);
        }

        MoveHud();
        BoxBattleHud(__instance);
    }

    // The battle HUD pieces that hug the screen edges are held inside a box whose shape is the UI Aspect
    // setting. The buttons the fix places itself are not in it.
    private static readonly List<AspectRatioFitter> HudBoxes = [];

    // Touch areas and backdrops inside that box still have to cover the whole screen.
    private static readonly List<(RectTransform Piece, float Width)> FullWidthPieces = [];
    // The second battle canvas, with the hit counter, passive notices and timers.
    private static Transform LowerCanvas;

    private static readonly string[] FullWidthNames = ["panelBackDrop", "TouchPanel", "Interactable/TouchBehind", "Interactable/TouchTarget"];

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    private static void BoxBattleHud(BattleUiPanelMain panel)
    {
        HudBoxes.Clear();
        FullWidthPieces.Clear();

        var layer = panel.transform.parent;
        if (!layer)
        {
            Plugin.Logger.LogWarning("Battle HUD: its layer was not found, so UI Aspect will not apply.");
            return;
        }

        AddHudBox(layer);
        foreach (var name in FullWidthNames)
        {
            var piece = panel.transform.Find(name);
            if (piece)
            {
                var rect = piece.GetComponent<RectTransform>();
                FullWidthPieces.Add((rect, rect.sizeDelta.x));
            }
        }

        // Hit counter, passive notices and timers are on a second canvas beside this one.
        var canvas = layer.parent;
        LowerCanvas = canvas && canvas.parent ? canvas.parent.Find("UILowerCanvas") : null;
        if (LowerCanvas)
        {
            for (var i = 0; i < LowerCanvas.childCount; i++)
            {
                AddHudBox(LowerCanvas.GetChild(i));
            }
        }
        else
        {
            Plugin.Logger.LogWarning("Battle HUD: the lower canvas was not found, so UI Aspect will not move the hit counter or timers.");
        }

        RefreshHudAspect();
    }

    private static void AddHudBox(Transform piece)
    {
        var fitter = piece.GetComponent<AspectRatioFitter>();
        if (!fitter)
        {
            fitter = piece.gameObject.AddComponent<AspectRatioFitter>();
        }

        fitter.aspectMode = AspectRatioFitter.AspectMode.FitInParent;
        HudBoxes.Add(fitter);
    }

    internal static void RefreshHudAspect()
    {
        var aspect = Plugin.UiAspect.Value == "Auto" ? Plugin.MainAspectRatio : Mathf.Min(Plugin.MainAspectRatio, Mathf.Max(Plugin.BaseAspectRatio, AspectOf(Plugin.UiAspect.Value)));
        foreach (var box in HudBoxes)
        {
            if (box)
            {
                box.aspectRatio = aspect;
            }
        }

        // What the box gives up at the sides is added back to the pieces that must stay full width.
        var given = CanvasWidth - CanvasHeight * aspect;
        foreach (var (piece, width) in FullWidthPieces)
        {
            if (piece)
            {
                piece.sizeDelta = piece.sizeDelta with { x = width + given };
            }
        }

        if (HudBoxes.Count > 0)
        {
            Plugin.Logger.LogInfo($"Battle HUD aspect set to {aspect:F3}: {HudBoxes.Count} box(es), {FullWidthPieces.Count} full-width piece(s).");
        }
    }

    // Moves a battle button, noting where the game had it the first time.
    private static void Place(Transform piece, Vector3 position)
    {
        if (!piece) return;

        if (!GamePositions.Any(entry => entry.Piece == piece))
        {
            GamePositions.Add((piece, piece.localPosition));
        }

        piece.position = position;
    }

    internal static void MoveHud()
    {
        // Back to the game's own places first, so switching layouts never stacks moves.
        foreach (var (piece, localPosition) in GamePositions)
        {
            if (piece)
            {
                piece.localPosition = localPosition;
            }
        }

        if (Plugin.HudLayoutOption.Value == Plugin.HudLayout.Default) return;

        MoveTargetSwitchToBottomLeft();
        Place(UnitButtons, new Vector3(132f, -41.5f, 99f));
        MoveAttackButtonsToBottom();
    }

    private static void MoveAttackButtonsToBottom()
    {
        if (!Actions) return;

        var normal = Plugin.MagicHudLayoutOption.Value == Plugin.MagicHudLayout.Normal;
        Place(Actions, normal ? new Vector3(0f, -53f, 99f) : new Vector3(0f, -59.5f, 99f));
        Place(Actions.Find("mgc"), normal ? new Vector3(0f, -64f, 99f) : new Vector3(0f, -63f, 99f));
        Place(Actions.Find("magicCancel"), new Vector3(0f, -50f, 99f));

        if (Plugin.HudLayoutOption.Value != Plugin.HudLayout.New) return;

        var skills = Actions.Find("Skill");
        if (!skills) return;

        var skill3 = skills.Find("Skill3");
        if (!skill3) return;

        var y = skill3.position.y;
        Place(skills.Find("Skill1"), new Vector3(-50f, y, 99f));

        // The special skill can go on the far right, with the second skill next to Attack in its place.
        var special = skills.Find("Special");
        if (special && Plugin.SpecialSkillOption.Value == Plugin.SpecialSkillPlace.FarRight)
        {
            var besideAttack = special.position;
            Place(skills.Find("Skill2"), new Vector3(besideAttack.x, y, 99f));
            // The special button is taller than the others and its neighbour has a badge on this side, so
            // it sits a little further out and higher to line up with the row.
            Place(special, new Vector3(51.2f, besideAttack.y + 0.55f, 99f));
        }
        else
        {
            Place(skills.Find("Skill2"), new Vector3(50f, y, 99f));
        }
    }

    private static void MoveTargetSwitchToBottomLeft()
    {
        if (!TargetSwitchButtons) return;

        Place(TargetSwitchButtons, new Vector3(-132f, -64.5f, 99f));
        Place(TargetSwitchButtons.Find("unit_chg_bt"), new Vector3(-122f, -64.5f, 99f));
        Place(TargetSwitchButtons.Find("stamp_bt"), new Vector3(-122f, -64.5f, 99f));
        Place(TargetSwitchButtons.Find("tgt_lock_bt"), new Vector3(-122f, -64.5f, 99f));
        Place(TargetSwitchButtons.Find("tgt_chg_bt"), new Vector3(-151.5f, -64.5f, 99f));
    }

    // The black bars the game puts up for special moves.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(BattleUIManager), nameof(BattleUIManager.ShowCinesco))]
    public static bool BattleUIManager_ShowCinesco()
    {
        return false;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(BtlUnitSelect), nameof(BtlUnitSelect.MoveCamera))]
    public static void BtlUnitSelect_MoveCamera(BtlUnitSelect __instance)
    {
        BtlUnitSelect.BaseCameraScreenOfs = new Vector2(-0.105f, -0.105f);
        BtlUnitSelect.CameraScreenOfsAll = new Vector2(-0.105f, -0.105f);
        __instance.CameraScreenOfs = new Vector2(-0.105f, -0.105f);
    }

    // Videos drawn straight onto a camera are cut off top and bottom on a wide screen. Fit them by height.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(World.Common.MovieController), nameof(World.Common.MovieController.Play))]
    public static void MovieController_Play(World.Common.MovieController __instance)
    {
        var player = __instance.videoPlayer;
        if (!player) return;

        var was = player.aspectRatio;
        var onCamera = player.renderMode is UnityEngine.Video.VideoRenderMode.CameraFarPlane or UnityEngine.Video.VideoRenderMode.CameraNearPlane;
        if (onCamera)
        {
            player.aspectRatio = UnityEngine.Video.VideoAspectRatio.FitVertically;
        }

        Plugin.Logger.LogInfo($"Video '{__instance.movieName}' on {player.name}: mode {player.renderMode}, aspect {was} -> {player.aspectRatio}, camera {(player.targetCamera ? player.targetCamera.name : "none")}.");
    }

    // A summon video is drawn over the battle HUD and the game counts on it covering the screen.
    // Fitted by height it is a strip, so the HUD is hidden until the game stops the video. How much
    // of it is hidden is the player's choice.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(World.Battle.UI.BattleUIManager), nameof(World.Battle.UI.BattleUIManager.PlayMovie))]
    public static void BattleUIManager_PlayMovie(World.Battle.UI.BattleUIManager __instance)
    {
        var choice = Plugin.SummonHudOption.Value;
        if (choice == Plugin.SummonHud.ShowAll) return;

        if (choice == Plugin.SummonHud.HideBottomButtons)
        {
            Show(BottomButtons(), false);
            return;
        }

        Show(BattleCanvas(__instance), false);
        Show(LowerCanvas, false);
    }

    // Everything comes back, whatever the setting was when the video started.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(World.Battle.UI.BattleUIManager), nameof(World.Battle.UI.BattleUIManager.StopMovie))]
    [HarmonyPatch(typeof(World.Battle.UI.BattleUIManager), nameof(World.Battle.UI.BattleUIManager.OnStopMovie))]
    public static void BattleUIManager_StopMovie(World.Battle.UI.BattleUIManager __instance)
    {
        Show(BattleCanvas(__instance), true);
        Show(LowerCanvas, true);
        Show(BottomButtons(), true);
    }

    private static Transform BattleCanvas(World.Battle.UI.BattleUIManager battle)
    {
        var canvas = battle.uiCanvas;
        return canvas ? canvas.transform : null;
    }

    private static Transform BottomButtons()
    {
        return Actions ? Actions.parent : null;
    }

    private static void Show(Transform piece, bool show)
    {
        if (!piece)
        {
            if (!show)
            {
                Plugin.Logger.LogWarning("Part of the battle HUD was not found, so it stays on screen during summon videos.");
            }

            return;
        }

        var group = piece.GetComponent<CanvasGroup>();
        if (!group)
        {
            if (show) return;

            group = piece.gameObject.AddComponent<CanvasGroup>();
        }

        group.alpha = show ? 1f : 0f;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SplashScene), nameof(SplashScene.Awake))]
    public static void SplashScene_Awake(SplashScene __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        __instance.DispTime = 0f;
        __instance.FadeOutTime = 0f;
    }

    // The game sets 60 frames a second in a few places. Put the chosen limit back after each.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SplashScene), nameof(SplashScene.Awake))]
    [HarmonyPatch(typeof(World.AppManager), nameof(World.AppManager.Awake))]
    public static void ReapplyFrameRate()
    {
        Plugin.ApplyFrameRate();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIBattleResultTop), nameof(UIBattleResultTop.Setup))]
    public static void UIBattleResultTop_Setup(UIBattleResultTop __instance)
    {
        var mask = __instance.transform.FindChild("body1/Mission/MissionContents/Mask");
        if (mask)
        {
            mask.GetComponent<Image>().enabled = false;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(TiledBg), nameof(TiledBg.OnPopulateMesh))]
    [HarmonyPatch(typeof(TiledBg), nameof(TiledBg.GetModifiedMaterial))]
    [HarmonyPatch(typeof(TiledBg), nameof(TiledBg.Init))]
    [HarmonyPatch(typeof(TiledBg), nameof(TiledBg.ApplyParam))]
    public static void TiledBg_Scale(TiledBg __instance)
    {
        __instance.transform.localScale = new Vector3(Plugin.PositiveScaleFactor, Plugin.PositiveScaleFactor, 1f);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UISubMenuNotice), nameof(UISubMenuNotice.Update))]
    public static void UISubMenuNotice_Update(UISubMenuNotice __instance)
    {
        var buttons = __instance.transform.FindChild("sub_menu/sub_fields");
        if (buttons)
        {
            buttons.localPosition = buttons.localPosition with { x = 106f };
        }
    }

    // The fix's layouts were placed on a 1440-high screen with the UI drawn pixel for pixel. Scaling by
    // height from 1440 keeps that look at any resolution, where pixel for pixel only fitted that one.
    private const float TunedHeight = 1440f;

    // How big the UI's canvases are in their own units, which is what UI pieces are sized in.
    private static float CanvasWidth => Plugin.MainAspectRatio >= Plugin.BaseAspectRatio ? TunedHeight * Plugin.MainAspectRatio : TunedHeight * Plugin.BaseAspectRatio;
    private static float CanvasHeight => CanvasWidth / Plugin.MainAspectRatio;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        __instance.referenceResolution = new Vector2(TunedHeight * Plugin.BaseAspectRatio, TunedHeight);
        __instance.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;

        // Match height on 16:9 and wider, width on anything narrower, so the UI always fits.
        __instance.matchWidthOrHeight = Plugin.MainAspectRatio >= Plugin.BaseAspectRatio ? 1f : 0f;

        var cinematicBars = __instance.transform.Find("Faders/CineSco");
        if (cinematicBars)
        {
            cinematicBars.gameObject.SetActive(false);
        }

        StretchEdgeEffect(FindDeepChild(__instance.transform, "btm_eff"));
        StretchEdgeEffect(FindDeepChild(__instance.transform, "top_eff"));

    }

    private static bool _titleLogged;

    // The game sizes each title screen picture here, to cover the screen. The fix takes over from it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(LoginScene), nameof(LoginScene.AdjustBgSize))]
    public static void LoginScene_AdjustBgSize(LoginScene __instance, Image bg)
    {
        if (!bg) return;

        if (!_titleLogged)
        {
            _titleLogged = true;
            Plugin.Logger.LogInfo($"Title screen picture found at {PathOf(bg.transform)}.");
        }

        if (!Plugin.UseNewMainMenu.Value)
        {
            // The game scales its picture up until it covers the screen, which on a wide screen cuts off
            // most of its height. Fit the height instead, leaving the sides empty.
            var fit = CanvasHeight / bg.rectTransform.rect.height;
            bg.transform.localScale = new Vector3(fit, fit, 1f);
            return;
        }

        HideTitleText(FindDeepChild(__instance.transform, "TitleName"));
        HideTitleText(FindDeepChild(__instance.transform, "TitleName_part2"));
        ReplaceMenuBackground(bg.transform);
    }

    private static void HideTitleText(Transform title)
    {
        if (title)
        {
            title.gameObject.SetActive(false);
        }
    }

    // Swaps the title screen picture for a wide one that ships inside the fix.
    private static void ReplaceMenuBackground(Transform menuBackground)
    {
        if (!menuBackground) return;

        var image = menuBackground.GetComponent<Image>();
        if (!image)
        {
            Plugin.Logger.LogWarning("Title screen: the picture piece has no image on it, so it was left alone.");
            return;
        }

        // The game sizes its own picture to cover the screen, which would fight the size set here.
        var gameFitter = menuBackground.GetComponent<AspectRatioFitter>();
        if (gameFitter)
        {
            gameFitter.enabled = false;
        }

        image.rectTransform.anchorMin = new Vector2(0.5f, 0.5f);
        image.rectTransform.anchorMax = new Vector2(0.5f, 0.5f);
        image.rectTransform.anchoredPosition = Vector2.zero;
        image.rectTransform.sizeDelta = new Vector2(CanvasWidth, CanvasHeight);
        var pivot = image.rectTransform.pivot;
        image.transform.localScale = Vector3.one;
        if (_titleSprite)
        {
            image.sprite = _titleSprite;
            return;
        }

        var resourceName = Plugin.MainAspectRatio >= Plugin.SuperWideAspectRatio ? "LastCloudia.assets.32-9.jpg" : "LastCloudia.assets.21-9.jpg";
        var texture = new Texture2D(2, 2);

        using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(resourceName))
        {
            if (stream == null)
            {
                Plugin.Logger.LogError($"Main menu picture not found inside the fix: {resourceName}");
                return;
            }

            var imageData = new byte[stream.Length];
            _ = stream.Read(imageData, 0, imageData.Length);
            texture.LoadImage(imageData);
        }

        if (texture.width != Plugin.MainWidth || texture.height != Plugin.MainHeight)
        {
            var rt = new RenderTexture(Plugin.MainWidth, Plugin.MainHeight, 0);
            Graphics.Blit(texture, rt);
            RenderTexture.active = rt;

            var resized = new Texture2D(Plugin.MainWidth, Plugin.MainHeight);
            resized.ReadPixels(new Rect(0, 0, Plugin.MainWidth, Plugin.MainHeight), 0, 0);
            resized.Apply();

            RenderTexture.active = null;
            rt.Release();
            texture = resized;
        }

        _titleSprite = Sprite.Create(texture, new Rect(0, 0, Plugin.MainWidth, Plugin.MainHeight), pivot);
        image.sprite = _titleSprite;
    }

    private static Sprite _titleSprite;

    // The game sizes its window itself and has no full screen option, so every size it asks for
    // becomes the monitor's.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool), typeof(int))]
    public static void Screen_SetResolution_One(ref int width, ref int height, ref bool fullscreen, ref int preferredRefreshRate)
    {
        width = Plugin.MainWidth;
        height = Plugin.MainHeight;
        preferredRefreshRate = Plugin.DisplayRefreshRounded;
        fullscreen = Plugin.WindowMode is FullScreenMode.ExclusiveFullScreen or FullScreenMode.FullScreenWindow;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    public static void Screen_SetResolution_Two(ref int width, ref int height, ref bool fullscreen)
    {
        width = Plugin.MainWidth;
        height = Plugin.MainHeight;
        fullscreen = Plugin.WindowMode is FullScreenMode.ExclusiveFullScreen or FullScreenMode.FullScreenWindow;
    }

    // In Unity 6 the FullScreenMode overloads without a RefreshRate just call this one.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(RefreshRate))]
    public static void Screen_SetResolution_Three(ref int width, ref int height, ref FullScreenMode fullscreenMode, ref RefreshRate preferredRefreshRate)
    {
        width = Plugin.MainWidth;
        height = Plugin.MainHeight;
        fullscreenMode = Plugin.WindowMode;
        preferredRefreshRate = Plugin.DisplayRefresh;
    }
}
