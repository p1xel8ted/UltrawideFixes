namespace Cinderia;

internal static class Layout
{
    // The size every full-screen menu in the game is drawn at.
    private const float MenuWidth = 1920f;
    private const float MenuHeight = 1080f;

    private sealed class Offset
    {
        public float X;
    }

    private static readonly ConditionalWeakTable<GComponent, Offset> Offsets = new();

    internal static void Refresh()
    {
        foreach (var panel in UnityEngine.Object.FindObjectsByType<UIPanel>(FindObjectsSortMode.None))
        {
            panel.HandleScreenSizeChanged();
        }
    }

    internal static void Apply(UIPanel panel)
    {
        var ui = panel._ui;
        if (ui == null || panel.fitScreen != FitScreen.FitSize) return;

        var fullWidth = Mathf.CeilToInt(Screen.width / UIContentScaler.scaleFactor);
        var width = BoxWidth(ui, fullWidth, Plugin.HudAspect.Value);
        var left = Mathf.Round((fullWidth - width) / 2f);
        ui.SetSize(width, Mathf.CeilToInt(Screen.height / UIContentScaler.scaleFactor));
        ui.SetXY(left, 0f, true);

        // The UI only draws and takes clicks inside its own box. That is opened up to the whole screen,
        // so dims and screen-edge effects reach the sides when the HUD is narrower.
        ui.rootContainer.clipRect = new Rect(-left, 0f, fullWidth, ui.height);
        if (panel.container.hitArea is ColliderHitTest hitArea)
        {
            var box = (BoxCollider)hitArea.collider;
            box.center = new Vector3(ui.xMin - left + fullWidth / 2f, -ui.yMin - ui.height / 2f);
            box.size = new Vector3(fullWidth, ui.height);
        }

        // Full-screen panels such as the dialogue and the card pick get their own width.
        var screenWidth = BoxWidth(ui, fullWidth, Plugin.UiAspect.Value);
        var screenLeft = Mathf.Round((width - screenWidth) / 2f);

        // The game places some things with whole-screen positions, so those start where the UI starts.
        GRoot.inst.x = left * UIContentScaler.scaleFactor;

        // Menus with no layout rules of their own stay at the left of a wide UI, so they are centred.
        var offset = Offsets.GetOrCreateValue(ui);
        var centre = Mathf.Max(0f, Mathf.Round((width - MenuWidth) / 2f));
        var move = centre - offset.X;
        offset.X = centre;

        foreach (var child in ui.GetChildren())
        {
            if (child is UI_边缘效果 || ((child is GGraph || child is GImage) && child.width * child.scaleX >= width - 10f))
            {
                // Fades, cutscene bars and screen-edge effects cover the whole screen.
                Stretch(child, -left, fullWidth);
                if (child is UI_边缘效果 edges)
                {
                    // The blood and frost pictures are stretched to the screen edges, not enlarged until they cover it,
                    // which pushed most of them off screen.
                    foreach (var picture in edges.GetChildren())
                    {
                        if (picture is GLoader loader) loader.fill = FillType.ScaleFree;
                    }
                }
            }
            else if (child is GComponent screen && StretchesWithScreen(child))
            {
                Stretch(screen, screenLeft, screenWidth);
                CoverWithBackdrops(screen, (-left - LeftEdge(screen)) / screen.scaleX, fullWidth / screen.scaleX);
                CoverWithBands(screen, (-left - LeftEdge(screen)) / screen.scaleX, fullWidth / screen.scaleX);
            }
            else if (IsMenu(child))
            {
                if (child.relations._items.Count == 0 && child is not UI_左上角提示)
                {
                    child.x += move;
                }

                CoverWithBackdrops((GComponent)child, (-left - LeftEdge(child)) / child.scaleX, fullWidth / child.scaleX);
            }
        }
    }

    // Black bars beside the opening video for as long as it plays, fading in and out with it.
    internal static IEnumerator VideoSides(VideoPlayer video)
    {
        var waited = 0f;
        while (video != null && !video.isPlaying && waited < 10f)
        {
            waited += Time.unscaledDeltaTime;
            yield return null;
        }

        var ui = UI_主界面.Inst;
        if (video == null || !video.isPlaying || ui == null) yield break;

        var bars = new[] { new GGraph(), new GGraph() };
        foreach (var bar in bars)
        {
            bar.DrawRect(1f, MenuHeight, 0, Color.black, Color.black);
            bar.touchable = false;
            ui.AddChildAt(bar, 0);
        }

        while (video != null && video.isPlaying && !ui.isDisposed)
        {
            var fullWidth = Mathf.CeilToInt(Screen.width / UIContentScaler.scaleFactor);
            var side = Mathf.Max(0f, (fullWidth - MenuWidth) / 2f);
            bars[0].SetXY(-ui.x - 2f, 0f);
            bars[1].SetXY(-ui.x + fullWidth - side, 0f);
            foreach (var bar in bars)
            {
                bar.SetSize(side + 2f, ui.height);
                bar.alpha = video.targetCameraAlpha;
                bar.visible = side > 0f;
            }

            yield return null;
        }

        foreach (var bar in bars)
        {
            bar.Dispose();
        }
    }

    // Width the UI is laid out at, in the game's own UI units (1080 high).
    private static float BoxWidth(GComponent ui, float fullWidth, string chosen)
    {
        // The main menu's option screens end up off to one side when it is stretched, so it stays 16:9.
        if (ui is UI_开始游戏界面) return Mathf.Min(fullWidth, MenuWidth);

        if (chosen == "Auto") return fullWidth;

        return Mathf.Min(fullWidth, Mathf.Round(ui.height * Plugin.AspectOf(chosen)));
    }

    // Panels the game sizes to the whole screen, like the dialogue, the card pick and the minigames.
    private static bool StretchesWithScreen(GObject item)
    {
        if (item is UI_左上角提示) return false;

        foreach (var relation in item.relations._items)
        {
            if (relation.target != item.parent) continue;

            foreach (var rule in relation._defs)
            {
                if (rule.type is RelationType.Width or RelationType.Size or RelationType.RightExt_Right or RelationType.LeftExt_Left) return true;
            }
        }

        return false;
    }

    private static bool IsMenu(GObject item)
    {
        return item is GComponent && Mathf.Abs(item.width * item.scaleX - MenuWidth) < 1f && Mathf.Abs(item.height * item.scaleY - MenuHeight) < 1f;
    }

    private static float LeftEdge(GObject item)
    {
        return item.pivotAsAnchor ? item.x - item.pivotX * item.width * item.scaleX : item.x;
    }

    // A menu's dim layer and click blocker are plain rectangles the size of a 16:9 screen.
    private static void CoverWithBackdrops(GComponent menu, float screenLeft, float screenWidth)
    {
        foreach (var child in menu.GetChildren())
        {
            if (child is GGraph && child.width >= MenuWidth - 20f && child.height >= MenuHeight - 20f)
            {
                Stretch(child, screenLeft, screenWidth);
            }
            else if (IsMenu(child))
            {
                CoverWithBackdrops((GComponent)child, (screenLeft - LeftEdge(child)) / child.scaleX, screenWidth / child.scaleX);
            }
        }
    }

    // Dims and background strips that run the full width of a full-screen panel, like the shade behind the dialogue text.
    private static void CoverWithBands(GComponent screen, float screenLeft, float screenWidth)
    {
        // Some panels cut their contents off at their own edges, which keeps the widened shade inside 16:9.
        if (screen.rootContainer.clipRect != null)
        {
            screen.rootContainer.clipRect = new Rect(screenLeft, 0f, screenWidth, screen.height);
        }

        foreach (var child in screen.GetChildren())
        {
            if ((child is GGraph || child is GImage) && child.width * child.scaleX >= screen.width - 10f)
            {
                // Art drawn wider than the panel on purpose (the shapes behind a portrait) stays as the game placed it.
                if (child is GImage image && image.packageItem != null && image.packageItem.width * child.scaleX > screen.width + 40f) continue;

                Stretch(child, screenLeft, screenWidth);
            }
        }
    }

    private static void Stretch(GObject item, float left, float width)
    {
        item.width = (width + 4f) / item.scaleX;
        item.x = left - 2f + (item.pivotAsAnchor ? item.pivotX * item.width * item.scaleX : 0f);
    }
}
