namespace YesYourGrace;

internal static class Layout
{
    // The game lays out all of its menus on a 640 x 360 canvas.
    private const float HalfWidth = 320f;
    private const float HalfHeight = 180f;

    internal static void Refresh()
    {
        var player = AC.KickStarter.playerMenus;
        if (!player || player.menus == null || player.menus.Count == 0) return;

        foreach (var menu in AC.PlayerMenus.GetMenus())
        {
            if (menu && menu.RuntimeCanvas)
            {
                Apply(menu.RuntimeCanvas);
            }
        }
    }

    internal static void Apply(Canvas canvas)
    {
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode != RenderMode.ScreenSpaceOverlay) return;
        var root = canvas.transform;
        if (canvas.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0 ||
            root.root.name.StartsWith("UniverseLib", StringComparison.Ordinal)) return;

        var width = Plugin.Width;
        var height = Plugin.Height;
        if (width <= 0f || height <= 0f) return;

        var uiEdge = Plugin.UiWidth * 0.5f;
        var hudEdge = Plugin.HudWidth * 0.5f;
        // The resource panel's top edge is 46 units below the centre of the screen.
        var abovePanel = height * 0.5f - 46f;
        switch (canvas.name)
        {
            case "MainMenu":
                var inset = width * 0.5f - uiEdge;
                var gradient = Child(root, "BackgroundGradient");
                if (gradient)
                {
                    gradient.sizeDelta = new Vector2(127f + inset, height);
                    gradient.anchoredPosition = new Vector2((gradient.sizeDelta.x - width) * 0.5f, 0f);
                }
                Move(root, "Logo", 138.8f - uiEdge);
                foreach (var name in new[] { "Continue", "LoadGame", "NewGame", "Options", "Exit" })
                {
                    Move(root, name, 93.86f - uiEdge);
                }
                Move(root, "Sequel", inset);
                Move(root, "Version Number", uiEdge - 83.96f);
                Move(root, "SocialMedia", uiEdge - 9.1f);
                break;
            case "IntroMessage":
                Fill(root, "RectBoundary");
                Fill(root, "Background");
                Move(root, "Back", 66.3f - uiEdge);
                Move(root, "Start", uiEdge - 103.3f);
                break;
            case "DialogueOptions":
                Fill(root, "RectTransormBoundary");
                Fill(root, "GradientBottom", top: height - 76f);
                Move(root, "OptionsBackground", uiEdge - 126.495f);
                break;
            case "ResourcePanel":
                var background = Child(root, "ResourcePanel/BackgroundImage");
                if (background && background.GetComponent<Image>() is { } image)
                {
                    if (!image.GetComponent<PanelTrim>())
                    {
                        image.gameObject.AddComponent<PanelTrim>();
                    }
                    image.SetVerticesDirty();
                }
                break;
            case "NotificationPanel":
                var cover = Child(root, "UltraWideRatioCover");
                if (cover)
                {
                    cover.gameObject.SetActive(false);
                }
                // The highlight belongs to the conversation even though it lives on the HUD.
                Move(root, "Anim_OptionsHiglight", uiEdge - 126.59f);
                var bounds = ClipHud(root, "Panel");
                Move(bounds, "Panel", hudEdge);
                break;
            case "TasksPanel":
                ClipHud(root, "TasksParent", "TasksPanelToggle");
                break;
            case "TutorialBox":
                Move(root, "Background", 155.8f - Plugin.HintWidth * 0.5f);
                break;
            case "CinematicMode":
                // The animator moves each bar vertically relative to the original screen centre.
                Bar(root, "TopBar", 40f, 1f);
                Bar(root, "BottomBar", 145f, -1f);
                break;
            case "GameOptions":
            case "Load":
            case "NewGameConfirm":
                Fill(root, "RectTransformBoundary");
                break;
            case "TextPromt":
                Fill(root, "PromptButton");
                break;
            case "QuestLog":
                Fill(root, "RectTransfromBoundary", bottom: abovePanel);
                break;
            case "Options":
                Fill(root, "RectTransformBoundary", bottom: abovePanel);
                break;
            case "MonthlyIncome":
                Fill(root, "MonthlyIncomeScript", bottom: abovePanel);
                break;
            case "LordPanel":
                Fill(root, "InfoPanel");
                break;
            case "WeeklyIncome":
                Fill(root, "Background");
                Widen(root, "BottomLineGrahpics");
                Widen(root, "ResourceSaving/Background");
                break;
            case "CaptionsScreen":
                Fill(root, "BlackScreen");
                break;
            case "SplashScreens":
            case "Credits":
            case "SiegeProgress":
                Fill(root, "Background");
                break;
            case "Letter":
                // The paper and its translucent shading are one sprite. Extend only the margins.
                var side = Mathf.Max(0f, width * 0.5f - HalfWidth);
                var extra = Mathf.Max(0f, height * 0.5f - HalfHeight);
                var shade = new Color32(39, 39, 39, 110);
                Margin(root, "Left shading", -HalfWidth - side * 0.5f, 0f, side, height, shade);
                Margin(root, "Right shading", HalfWidth + side * 0.5f, 0f, side, height, shade);
                Margin(root, "Top shading", 0f, HalfHeight + extra * 0.5f, 640f, extra, shade);
                Margin(root, "Bottom shading", 0f, -HalfHeight - extra * 0.5f, 640f, extra, shade);
                break;
            case "MapCanvas":
                // Leave the map's scroll mask and its location buttons together.
                // The bottom 46 units contain the resource panel's navigation buttons.
                const float mapBottom = -134f;
                var mapTop = height * 0.5f;
                Margin(root, "Backdrop", 0f, (mapTop + mapBottom) * 0.5f, width, mapTop - mapBottom, new Color32(12, 10, 12, 195));
                break;
            case "CastleMap":
            case "EndSlides":
                // The buttons and text must stay registered with the original paintings.
                Margin(root, "Backdrop", 0f, 0f, width, height, new Color32(12, 10, 12, 195));
                break;
            default:
                Plugin.Info($"Kept the game's layout for {canvas.name} at {width:0.#} x {height:0.#}.");
                return;
        }
        Plugin.Info($"Adjusted {canvas.name} from 640 x 360 to {width:0.#} x {height:0.#} with UI width {Plugin.UiWidth:0.#} and HUD width {Plugin.HudWidth:0.#}.");
    }

    private static RectTransform Child(Transform root, string path)
    {
        var child = root.Find(path) as RectTransform;
        if (!child)
        {
            Plugin.Warn($"Could not find {root.name}/{path}. Its layout was left alone.");
        }
        return child;
    }

    private static void Move(Transform root, string path, float x)
    {
        var child = Child(root, path);
        if (!child) return;
        child.anchoredPosition = new Vector2(x, child.anchoredPosition.y);
    }

    private static void Fill(Transform root, string path, float bottom = 0f, float top = 0f)
    {
        var child = Child(root, path);
        if (!child) return;
        child.anchorMin = Vector2.zero;
        child.anchorMax = Vector2.one;
        child.offsetMin = new Vector2(0f, bottom);
        child.offsetMax = new Vector2(0f, -top);
        var image = child.GetComponent<Image>();
        if (image)
        {
            image.preserveAspect = false;
        }
    }

    private static void Widen(Transform root, string path)
    {
        var child = Child(root, path);
        if (!child) return;
        child.sizeDelta = new Vector2(Plugin.Width, child.sizeDelta.y);
    }

    private static void Bar(Transform root, string path, float height, float direction)
    {
        var bar = Child(root, path);
        if (!bar) return;
        // Grow outwards so the lower mask still covers the resource bar on taller screens.
        var extra = (Plugin.Height - 360f) * 0.5f;
        var anchor = 0.5f + direction * extra / (2f * Plugin.Height);
        bar.anchorMin = new Vector2(0f, anchor);
        bar.anchorMax = new Vector2(1f, anchor);
        bar.sizeDelta = new Vector2(0f, height + extra);
        bar.GetComponent<Image>().preserveAspect = false;
    }

    // The game slides tasks and notifications beyond the screen to hide them.
    private static RectTransform ClipHud(Transform root, params string[] names)
    {
        const string name = "HUD bounds";
        var bounds = root.Find(name) as RectTransform;
        if (!bounds)
        {
            bounds = new GameObject(name, typeof(RectTransform), typeof(RectMask2D)).GetComponent<RectTransform>();
            bounds.SetParent(root, false);
            foreach (var path in names)
            {
                var child = Child(root, path);
                if (child)
                {
                    child.SetParent(bounds, false);
                }
            }
        }
        bounds.sizeDelta = new Vector2(Plugin.HudWidth, Plugin.Height);
        return bounds;
    }

    private static void Margin(Transform root, string name, float x, float y, float width, float height, Color32 color)
    {
        var rect = root.Find(name) as RectTransform;
        if (!rect)
        {
            var image = new GameObject(name, typeof(RectTransform), typeof(Image)).GetComponent<Image>();
            image.color = color;
            rect = image.rectTransform;
            rect.SetParent(root, false);
            rect.SetAsFirstSibling();
        }
        rect.sizeDelta = new Vector2(width, height);
        rect.anchoredPosition = new Vector2(x, y);
    }
}
