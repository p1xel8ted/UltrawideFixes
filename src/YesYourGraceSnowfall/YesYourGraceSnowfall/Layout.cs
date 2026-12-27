using Panel = BAN.UI.Screen;

namespace YesYourGraceSnowfall;

public class Layout(IntPtr ptr) : MonoBehaviour(ptr)
{
    internal static bool Refresh;
    private static readonly List<Panel> Panels = new();
    private int width, height;
    internal static float Ratio(string text) => text == "Auto" ? float.MaxValue : float.Parse(text.Split(':')[0]) / 9f;

    internal static void Register(Panel panel)
    {
        if (!Panels.Contains(panel)) { Panels.Add(panel); }
        Refresh = true;
        Plugin.Logger.LogInfo($"Loaded {panel.name}.");
    }

    private void LateUpdate()
    {
        if (Screen.width != width || Screen.height != height)
        {
            width = Screen.width;
            height = Screen.height;
            Refresh = true;
            Plugin.Logger.LogInfo($"{SceneManager.GetActiveScene().name} at {width}x{height}, {Screen.fullScreenMode}.");
        }
        if (!Refresh || height <= 0 || width <= 0) return;
        Refresh = false;
        Panels.RemoveAll(p => !p);
        foreach (var panel in Panels) { Apply(panel); }
    }

    private static void Apply(Panel panel)
    {
        var r = panel.transform.Cast<RectTransform>();
        var parent = r.parent?.TryCast<RectTransform>();
        if (!parent || parent.rect.width < 1) return;
        // CanvasScaler can still report the previous scale on the first frame after a resize.
        var scale = Mathf.Min(Screen.width / 1920f, Screen.height / 1080f);
        var size = new Vector2(Screen.width / scale, Screen.height / scale);
        if (panel.name == "MainMenuScreen") { Cameras.ExtendLandscape(); }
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
                Plugin.Logger.LogInfo($"Disabled the four aspect bars at {Screen.width}x{Screen.height}.");
                return;
            case "SplashScreen":
                if (panel.animator)
                {
                    panel.animator.speed = Plugin.Skip.Value ? 100f : 1f;
                    Plugin.Logger.LogInfo($"Logo animation speed is {panel.animator.speed}.");
                }
                return;
            case "LoadingScreen":
            case "TitleScreen":
            case "NewGameIntroScreen":
                BlackBackdrop(r, size);
                return;
            case "NewGameQuestionsScreen":
                var backdrop = r.Find("Background")?.TryCast<RectTransform>();
                if (backdrop) { backdrop.sizeDelta = size - r.rect.size; }
                return;
            case "SharedBackedBackgroundScreen":
            case "SharedOptionsBackgroundScreen":
            case "CoverGameplayFadeScreen":
                if (r.anchorMin == r.anchorMax) { r.sizeDelta = size; }
                return;
            case "CutsceneBarsScreen":
                foreach (var bar in r.GetComponentsInChildren<Image>(true))
                {
                    if (bar.name is "TopBar" or "BotBar") { bar.enabled = false; }
                }
                return;
            case "MainMenuScreen":
            case "FrontendLogoScreen":
            case "SaveSelectScreen":
            case "SharedSettingsMenuScreen":
            case "BackendOptionsScreen":
            case "ThroneSharedScreen":
            case "WeekProgressScreen":
            case "HotkeyScreen":
            case "TopWeekBarScreen":
            case "PauseButtonScreen":
            case "NotificationsScreen":
                if (r.anchorMin != r.anchorMax) return;
                var hud = panel.name is "ThroneSharedScreen" or "WeekProgressScreen" or "TopWeekBarScreen" or "PauseButtonScreen" or "NotificationsScreen"
                    || (panel.name == "HotkeyScreen" && !Panels.Any(p => p && p.name == "MainMenuScreen"));
                var aspect = Ratio(hud ? Plugin.Hud.Value : Plugin.Ui.Value);
                r.sizeDelta = new Vector2(Mathf.Min(size.x, 1080f * aspect), 1080);
                Plugin.Logger.LogInfo($"{panel.name} now spans {r.rect.width} of {size.x}.");
                return;
        }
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
        Plugin.Logger.LogInfo($"{root.name} keeps its 16:9 picture over a black {size.x} x {size.y} backdrop.");
    }
}
