using Panel = BAN.UI.Screen;
using PixelCrushers.DialogueSystem;

namespace YesYourGraceSnowfall;

public class Layout(IntPtr ptr) : MonoBehaviour(ptr)
{
    internal static bool Refresh;
    private static readonly List<Panel> Panels = new();
    private static readonly Vector2 Design = new(1920, 1080);
    private static readonly Vector2 Center = new(.5f, .5f);
    private int width, height;
    private FullScreenMode mode;
    private IntPtr state;
    private bool gameplay, useHud;

    internal static float Ratio(string text) => text == "Auto" ? float.MaxValue : float.Parse(text.Split(':')[0]) / 9f;

    internal static void Register(Panel panel)
    {
        if (!Panels.Contains(panel)) { Panels.Add(panel); }
        Refresh = true;
        Plugin.Info($"Loaded {panel.name} in {panel.gameObject.scene.name}.");
    }

    private void Start() => LogHeader.OtherMods();

    private void LateUpdate()
    {
        if (Screen.width != width || Screen.height != height || Screen.fullScreenMode != mode)
        {
            width = Screen.width;
            height = Screen.height;
            mode = Screen.fullScreenMode;
            Refresh = true;
            LogHeader.ScreenState();
        }
        var current = BAN.StateManager.CurrentState;
        if (state != (current?.Pointer ?? IntPtr.Zero))
        {
            state = current?.Pointer ?? IntPtr.Zero;
            var name = current?.GetIl2CppType().Name;
            gameplay = name is "WeekProgressState" or "ThroneState";
            Plugin.Info($"Entered {name} in {SceneManager.GetActiveScene().name}.");
        }
        var hudHints = gameplay && !DialogueManager.isConversationActive;
        if ((!Refresh && hudHints == useHud) || height <= 0 || width <= 0) return;
        var hintsOnly = !Refresh;
        useHud = hudHints;
        Refresh = false;
        Panels.RemoveAll(p => !p);
        // The parent canvas can still report its previous scale on the first frame of a resize.
        var size = new Vector2(width, height) / Mathf.Min(width / Design.x, height / Design.y);
        var menu = Plugin.Ui.Value;
        var ui = menu == "Auto" && width * 9 >= height * 32
            ? Design.x
            : Mathf.Min(size.x, Design.y * Ratio(menu));
        var hud = Mathf.Min(size.x, Design.y * Ratio(Plugin.Hud.Value));
        Plugin.Info($"Layout spans {size} with menu width {ui:F0}, HUD width {hud:F0} and {(useHud ? "HUD" : "menu")} hints.");
        foreach (var panel in Panels)
        {
            if (hintsOnly && panel.name != "HotkeyScreen") continue;
            Apply(panel, size, ui, hud);
        }
    }

    private void Apply(Panel panel, Vector2 size, float ui, float hud)
    {
        var r = panel.transform.TryCast<RectTransform>();
        if (!r) return;
        var x = (ui - Design.x) / 2;
        var y = (size.y - Design.y) / 2;
        var edge = (hud - Design.x) / 2;
        switch (panel.name)
        {
            case "DifferentRatioBlackScreen":
                for (var i = 0; i < r.childCount; i++)
                {
                    var child = r.GetChild(i);
                    if (child.name is "LeftBar" or "RightBar" or "TopBar" or "BotBar")
                    {
                        child.gameObject.SetActive(false);
                    }
                }
                Plugin.Info($"Disabled the aspect bars at {width}x{height}.");
                return;
            case "SplashScreen":
                CenterPanel(r);
                BlackBackdrop(r, size);
                if (panel.animator)
                {
                    // The animator must reach Visible for the game to enter TitleState.
                    panel.animator.speed = Plugin.Skip.Value ? 2000f : 1f;
                    Plugin.Info($"Logo animation speed is {panel.animator.speed}.");
                }
                return;
            case "LoadingScreen":
            case "TitleScreen":
            case "NewGameIntroScreen":
                BlackBackdrop(r, size);
                return;
            case "NewEndlessConfirmScreen":
                CenterPanel(r);
                Cover(r, "Background", size);
                return;
            case "NewGameQuestionsScreen":
                // The portrait ends at the bottom of the picture. Its entrance animates only X.
                var scribe = Child(r, "Scribe");
                if (scribe) { scribe.anchoredPosition = new Vector2(scribe.anchoredPosition.x, -y); }
                Cover(r, "Background", size);
                return;
            case "WeekSaveScreen":
                Cover(r, "Background", size);
                return;
            case "IntroEulaScreen":
                Cover(r, "Background (1)", size);
                return;
            case "QuitGameScreen":
            case "QuitToMenuScreen":
            case "SharedOptionsBackgroundScreen":
                Cover(r, "Image", size);
                return;
            case "MapExplorationScreen":
            case "CoverGameplayFadeScreen":
                Cover(r, "BackBackground", size);
                return;
            case "InputBindingConfirmScreen":
                Cover(r, "Background_Fade", size);
                return;
            case "LetterScreen":
            case "EndingSlideScreen":
                Cover(r, "FadeBackground", size);
                return;
            case "CutsceneBarsScreen":
                foreach (var bar in r.GetComponentsInChildren<Image>(true))
                {
                    if (bar.name is "TopBar" or "BotBar") { bar.enabled = false; }
                }
                Plugin.Info("Removed the top and bottom masks from real-time scenes.");
                return;
            case "MainMenuScreen":
                Cameras.ExtendLandscape();
                r.sizeDelta = new Vector2(ui, Design.y);
                AlignLeft(r, "Main Button Group");
                return;
            case "FrontendLogoScreen":
                r.sizeDelta = new Vector2(ui, Design.y);
                AlignLeft(r, "YYGSLogo");
                var gradient = Child(r, "Gradient");
                if (!gradient) return;
                var image = gradient.GetComponent<Image>();
                if (image) { image.preserveAspect = false; }
                gradient.anchorMax = Vector2.up;
                gradient.sizeDelta = new Vector2(697 + (size.x - ui) / 2, size.y - Design.y);
                gradient.anchoredPosition = new Vector2(697 - gradient.sizeDelta.x / 2, 0);
                return;
            case "SharedSettingsMenuScreen":
            case "BackendOptionsScreen":
                // The panel is pinned to the bottom. The report button uses the vertical centre.
                r.sizeDelta = new Vector2(ui, size.y);
                return;
            case "SaveSelectScreen":
                // Keep the list, its fade and the back button together on taller screens.
                r.anchoredPosition = new Vector2(0, -y);
                return;
            case "HotkeyScreen":
                r.anchoredPosition = new Vector2(useHud ? -edge : -x, -y);
                return;
            case "BuildVersionScreen":
                r.anchoredPosition = new Vector2(x, y);
                return;
            case "PauseButtonScreen":
                r.anchoredPosition = new Vector2(-edge, y);
                return;
            case "NotificationsScreen":
            case "SkippingAllScreen":
                r.anchoredPosition = new Vector2(edge, 0);
                return;
            case "SharedBackedBackgroundScreen":
                PinBottom(r);
                Span(r, "BackgroundBars/BotBar", size.x);
                Span(r, "BackgroundBars/RaycastTarget", size.x);
                return;
            case "BattleProgressScreen":
                PinBottom(r);
                r.anchoredPosition = new Vector2(edge, r.anchoredPosition.y);
                return;
            case "ArmyBattleScreen":
            case "ArmyReserveScreen":
            case "SuppliesScreen":
                PinBottom(r);
                return;
            case "ThroneSharedScreen":
                PinBottom(r);
                r.sizeDelta = new Vector2(hud, Design.y);
                Span(r, "BotBarContainer/Background", size.x);
                return;
            case "WeekProgressScreen":
                PinBottom(r);
                // The button groups use fractional widths. Move them without stretching their children.
                var next = Child(r, "BotBarContainer/NextDayContainer");
                if (next) { next.anchoredPosition = new Vector2(edge, 0); }
                var tabs = Child(r, "BotBarContainer/TabButtons");
                if (tabs) { tabs.anchoredPosition = new Vector2(137 - edge, tabs.anchoredPosition.y); }
                return;
        }
    }

    private static RectTransform Child(RectTransform root, string path)
    {
        var child = root.Find(path)?.TryCast<RectTransform>();
        if (!child) { Plugin.Info($"Could not find {root.name}/{path}. Leaving it alone."); }
        return child;
    }

    private static void CenterPanel(RectTransform r)
    {
        r.anchorMin = r.anchorMax = Center;
        r.anchoredPosition = Vector2.zero;
    }

    private static void PinBottom(RectTransform r)
    {
        // The game animates the panel's Y position relative to the bottom of the picture.
        r.anchorMin = r.anchorMax = r.pivot = new Vector2(.5f, 0);
    }

    private static void AlignLeft(RectTransform root, string path)
    {
        var child = Child(root, path);
        if (!child || child.anchorMin.x == 0) return;
        var position = child.anchoredPosition;
        position.x += Design.x * child.anchorMin.x;
        child.anchorMin = child.anchorMax = new Vector2(0, child.anchorMin.y);
        child.anchoredPosition = position;
        Plugin.Info($"Attached {path} to the left menu edge at {position}.");
    }

    private static void Cover(RectTransform root, string path, Vector2 size)
    {
        var image = Child(root, path);
        if (!image) return;
        var graphic = image.GetComponent<Image>();
        if (graphic) { graphic.preserveAspect = false; }
        image.sizeDelta = size - root.rect.size;
        Plugin.Info($"Expanded {root.name}/{path} to {size} behind the controls.");
    }

    private static void Span(RectTransform root, string path, float width)
    {
        var image = Child(root, path);
        if (!image) return;
        var graphic = image.GetComponent<Image>();
        if (graphic) { graphic.preserveAspect = false; }
        image.anchorMin = new Vector2(.5f, image.anchorMin.y);
        image.anchorMax = new Vector2(.5f, image.anchorMax.y);
        image.sizeDelta = new Vector2(width, image.sizeDelta.y);
        image.anchoredPosition = new Vector2(0, image.anchoredPosition.y);
        Plugin.Info($"Centred {path} across {width:F0} units.");
    }

    private static void BlackBackdrop(RectTransform root, Vector2 size)
    {
        const string name = "Snowfall Black Backdrop";
        var backdrop = root.Find(name);
        if (!backdrop)
        {
            var image = new GameObject(name).AddComponent<Image>();
            image.color = Color.black;
            image.raycastTarget = false;
            backdrop = image.rectTransform;
            backdrop.SetParent(root, false);
            backdrop.SetAsFirstSibling();
        }
        var rect = backdrop.Cast<RectTransform>();
        rect.sizeDelta = size;
        rect.anchoredPosition = Vector2.zero;
        Plugin.Info($"{root.name} keeps its 16:9 picture over a black {size} backdrop.");
    }
}
