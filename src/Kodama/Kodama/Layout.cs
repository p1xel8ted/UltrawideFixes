namespace Kodama;

[HarmonyPatch]
internal static class Layout
{
    private const float Standard = 16f / 9f;
    private static readonly Dictionary<RectTransform, Vector2> Positions = new();
    private static readonly HashSet<CanvasScaler> Scalers = new();

    private static bool GameOverlay(CanvasScaler scaler)
    {
        var canvas = scaler.m_Canvas;
        return canvas && canvas.isRootCanvas && canvas.renderMode == RenderMode.ScreenSpaceOverlay &&
               scaler.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize &&
               scaler.referenceResolution == new Vector2(800, 600) && canvas.name != "MapCursor" &&
               canvas.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) < 0 &&
               !canvas.transform.root.name.StartsWith("UniverseLib", StringComparison.OrdinalIgnoreCase);
    }

    // Match the game's 16:9 layout. Its halfway width/height match gives
    // sqrt(800 * 600 / aspect) vertical units. The notices use the full 800 width.
    private static float DesignHeight(CanvasScaler scaler)
    {
        return scaler.name == "PF_LoadSceneFadeImage" ||
               scaler.gameObject.scene.name is "ControllerDisclaimer" or "SaveExplanation" or "DemoEnd" ||
               (scaler.name == "MenuCanvas" && scaler.transform.parent)
            ? 450f : Mathf.Sqrt(800 * 600 / Standard);
    }

    private static Vector2 DisplaySize(CanvasScaler scaler)
    {
        var index = scaler.m_Canvas.targetDisplay;
        if (index <= 0 || index >= Display.displays.Length) return new Vector2(Screen.width, Screen.height);
        var display = Display.displays[index];
        return new Vector2(display.renderingWidth, display.renderingHeight);
    }

    [HarmonyPrefix, HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
    private static bool Scale(CanvasScaler __instance)
    {
        if (!GameOverlay(__instance)) return true;
        var size = DisplaySize(__instance);
        if (size.x <= 0 || size.y <= 0) return true;
        __instance.SetScaleFactor(Mathf.Min(size.y, size.x / Standard) / DesignHeight(__instance));
        __instance.SetReferencePixelsPerUnit(__instance.referencePixelsPerUnit);
        return false;
    }

    [HarmonyPostfix, HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    private static void Enabled(CanvasScaler __instance)
    {
        var scaler = __instance;
        if (!GameOverlay(scaler))
        {
            Plugin.LogOnce($"Left {scaler.name} unchanged. Only 800x600 game root overlays other than the map cursor qualify. Found {scaler.uiScaleMode} and {scaler.referenceResolution}.");
            return;
        }
        if (Scalers.Add(scaler))
        {
            Plugin.LogLine($"{scaler.name} uses {scaler.referenceResolution} with {scaler.screenMatchMode} at {scaler.matchWidthOrHeight:F2}.");
        }
        Apply(scaler);
    }

    internal static void Refresh()
    {
        Scalers.RemoveWhere(s => !s);
        foreach (var key in Positions.Keys.Where(k => !k).ToArray()) { Positions.Remove(key); }
        foreach (var scaler in Scalers) { Apply(scaler); }
        if (SceneManager.GetActiveScene().name is "SplashScreen" or "SC_Story_Start")
        {
            Backdrop.Fit(Camera.main);
        }
    }

    private static void Apply(CanvasScaler scaler)
    {
        if (!scaler.isActiveAndEnabled || !GameOverlay(scaler)) return;
        var display = DisplaySize(scaler);
        if (display.x <= 0 || display.y <= 0) return;
        var aspect = display.x / display.y;
        var root = (RectTransform)scaler.transform;
        var scene = root.gameObject.scene.name;
        var height = DesignHeight(scaler);
        scaler.Handle();
        var width = height * Mathf.Max(aspect, Standard);
        height = width / aspect;
        var hud = scaler.name is "PF_HUD" or "PF_HUD_Front";
        var choice = hud ? Plugin.Hud.Value : Plugin.Ui.Value;
        var centreMenus = !hud && choice == "Auto" && display.x * 9 >= display.y * 32;
        var ratio = centreMenus ? Standard : Plugin.Ratio(choice);
        var inset = Mathf.Max(0, (width - height * ratio) / 2);
        Plugin.LogOnce($"{scene}/{root.name} uses reference {scaler.referenceResolution}, {scaler.screenMatchMode} at {scaler.matchWidthOrHeight:F2}. {(hud ? "HUD" : "UI")} aspect {choice}{(centreMenus ? " (16:9)" : "")} at {display.x}x{display.y} gives {width:F1}x{height:F1} units with {inset:F1} inset per side.");
        foreach (RectTransform child in root)
        {
            if (!Positions.TryGetValue(child, out var pos)) { Positions[child] = pos = child.anchoredPosition; }
            var side = 1 - child.anchorMin.x - child.anchorMax.x;
            var offset = side * inset;
            if (scene == "SplashScreen" && child.name == "MainMenu")
            {
                offset = inset - Mathf.Max(0, width - height * Standard) / 2;
                // The banner and save details share the left-hand button parent.
                foreach (RectTransform panel in child)
                {
                    if (panel.name is "MarketingBanner" or "GameSlotInfo") { Move(panel, -offset / child.localScale.x); }
                }
                var corner = child.Find("MainButtons/RightCornerButtons") as RectTransform;
                if (corner) { Move(corner, -2 * offset / (corner.parent.lossyScale.x / root.lossyScale.x)); }
            }
            if (child.name == "AreaTitleCard") { offset = -Mathf.Max(0, width - height * Standard) / 2; }
            if (side != 0 || offset != 0 || child.name == "MainMenu") { Move(child, offset); }
        }

        if (scene is "DifficultySelection" or "DemoEnd" && root.name == "MenuCanvas")
        {
            var art = root.Find("Images") as RectTransform;
            if (scene == "DemoEnd" && art && art.Find("BigBackImage (1)") is RectTransform background)
            {
                FitArtwork(background.GetComponent<Image>(), height);
            }
            ExtendPainting(root, art, width, height);
        }
        foreach (var graphic in root.GetComponentsInChildren<Graphic>(true))
        {
            var rect = graphic.rectTransform;
            var size = rect.sizeDelta;
            if (hud && rect.name == "BinocularView" && graphic is Image mask)
            {
                ExtendMask(mask, width, height);
            }
            if (scene is "ControllerDisclaimer" or "SaveExplanation" && root.name == "MenuCanvas" && rect.parent == root)
            {
                if (rect.name == "Image" && size.x >= 799 && graphic is Image background)
                {
                    FitArtwork(background, height);
                    ExtendPainting(root, rect, width, height);
                }
                if (rect.name == "Explanation" && rect.anchorMin != rect.anchorMax)
                {
                    Plugin.LogOnce($"Centring {scene}/{rect.name} and resizing it from {size} to 635x232.");
                    rect.anchorMin = rect.anchorMax = Vector2.one * 0.5f;
                    rect.sizeDelta = new Vector2(635, 232);
                }
            }
            if (root.name == "PF_LoadSceneFadeImage" || rect.name is "TakeDamageImage" or "PauseOverlay" or "Vignette" or "Background_Transparent" or "BackImageTransparent" or "Filter" ||
                (rect.name is "BlackImage" or "BackImageBlack (1)" or "Translucent Image" && size.x > 800 && size.y > 450))
            {
                Cover(rect, root, width, height);
            }
        }
    }

    // Keep the two lenses at their original size. The four edges fade with
    // the same CanvasGroup as the mask, without covering its controls.
    private static void ExtendMask(Image mask, float width, float height)
    {
        var rect = mask.rectTransform;
        var bounds = mask.GetDrawingDimensions(mask.preserveAspect);
        Plugin.LogOnce($"Extending the binocular mask from {bounds} to cover {width:F1}x{height:F1}.");
        Edge("Left", -width, -height, bounds.x, height);
        Edge("Right", bounds.z, -height, width, height);
        Edge("Top", bounds.x, bounds.w, bounds.z, height);
        Edge("Bottom", bounds.x, -height, bounds.z, bounds.y);

        void Edge(string side, float x1, float y1, float x2, float y2)
        {
            var label = "Mask " + side;
            var edge = rect.Find(label) as RectTransform;
            if (!edge)
            {
                var image = new GameObject(label, typeof(Image)).GetComponent<Image>();
                image.color = Color.black;
                image.raycastTarget = false;
                edge = image.rectTransform;
                edge.SetParent(rect, false);
                edge.SetAsFirstSibling();
                edge.anchorMin = edge.anchorMax = rect.pivot;
            }
            edge.offsetMin = new Vector2(x1, y1);
            edge.offsetMax = new Vector2(x2, y2);
        }
    }

    private static void FitArtwork(Image image, float height)
    {
        if (!image || !image.sprite) return;
        var sprite = image.sprite.rect;
        var rect = image.rectTransform;
        // Both notices use an 800-unit centre, but the saving picture is narrower.
        var size = sprite.size * Mathf.Max(802 / sprite.width, (height + 2) / sprite.height);
        Plugin.LogOnce($"Fitting {image.sprite.name} from {rect.sizeDelta} to {size} without stretching.");
        rect.sizeDelta = size;
        rect.anchoredPosition = Vector2.zero;
    }

    // Clip the reflected copies to the margins so the middle and controls stay untouched.
    private static void ExtendPainting(RectTransform root, RectTransform art, float width, float height)
    {
        if (!art)
        {
            Plugin.LogOnce($"Missing Images in {root.gameObject.scene.name}. Skipping side extensions.");
            return;
        }
        var margin = (width - height * Standard) / 2;
        Plugin.LogOnce($"{root.gameObject.scene.name} artwork at {width:F1}x{height:F1} needs {Mathf.Max(0, margin):F1} units of mirrored scenery per side.");
        foreach (var side in new[] { -1, 1 })
        {
            var label = $"Scenery {side}";
            var mask = root.Find(label) as RectTransform;
            if (!mask && margin > 0)
            {
                mask = new GameObject(label, typeof(RectMask2D)).GetComponent<RectTransform>();
                mask.SetParent(root, false);
                mask.SetSiblingIndex(art.GetSiblingIndex() + 1);
                var reflection = UnityEngine.Object.Instantiate(art, mask, false);
                foreach (var image in reflection.GetComponentsInChildren<Image>(true))
                {
                    image.raycastTarget = false;
                    image.color *= new Color(0.45f, 0.45f, 0.45f, 1);
                }
            }
            if (!mask) continue;
            mask.gameObject.SetActive(margin > 0);
            if (margin <= 0) continue;
            mask.sizeDelta = new Vector2(margin, height);
            mask.anchoredPosition = new Vector2(side * (width - margin) / 2, 0);
            var copy = (RectTransform)mask.GetChild(0);
            // Only reflect the outer quarter. The middle contains a portrait.
            var zoom = Mathf.Max(1, 4 * margin / (height * Standard));
            copy.localScale = new Vector3(-zoom, zoom, 1);
            copy.anchoredPosition = new Vector2(side * (height * Standard * zoom - margin) / 2, 0);
        }
    }

    private static void Move(RectTransform rect, float offset)
    {
        if (!Positions.TryGetValue(rect, out var pos)) { Positions[rect] = pos = rect.anchoredPosition; }
        var next = pos.x + offset;
        if (!Mathf.Approximately(next, rect.anchoredPosition.x))
        {
            Plugin.LogLine($"Moved {rect.parent.name}/{rect.name} horizontally from {rect.anchoredPosition.x:F1} to {next:F1}.");
        }
        rect.anchoredPosition = new Vector2(next, rect.anchoredPosition.y);
    }

    private static void Cover(RectTransform rect, RectTransform root, float width, float height)
    {
        var scale = rect.lossyScale.x / root.lossyScale.x;
        if (scale <= 0)
        {
            Plugin.LogOnce($"Skipping {root.name}/{rect.name} because its relative scale is {scale}.");
            return;
        }
        var previous = rect.sizeDelta;
        rect.anchorMin = rect.anchorMax = rect.pivot = Vector2.one * 0.5f;
        rect.position = root.position;
        rect.sizeDelta = new Vector2(width + 2, height + 2) / scale;
        Plugin.LogOnce($"Centred {root.name}/{rect.name} for full coverage, size delta {previous} to {rect.sizeDelta}.");
    }
}
