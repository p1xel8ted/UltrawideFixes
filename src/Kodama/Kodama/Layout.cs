namespace Kodama;

[HarmonyPatch]
internal static class Layout
{
    private const float Standard = 16f / 9f;
    private static readonly Dictionary<RectTransform, Vector2> Positions = new();
    private static readonly HashSet<CanvasScaler> Scalers = new();

    [HarmonyPostfix, HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    private static void Enabled(CanvasScaler __instance)
    {
        var scaler = __instance;
        if (scaler.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0 ||
            scaler.transform.root.name.StartsWith("UniverseLib", StringComparison.OrdinalIgnoreCase) ||
            scaler.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize ||
            scaler.referenceResolution.x != 800 || !scaler.TryGetComponent<Canvas>(out var c) ||
            !c.isRootCanvas || c.renderMode != RenderMode.ScreenSpaceOverlay)
        {
            Plugin.LogOnce($"Left {scaler.name} unchanged. Only game root overlays using ScaleWithScreenSize and reference width 800 qualify. Found {scaler.uiScaleMode} and {scaler.referenceResolution}.");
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
        var aspect = Screen.width / (float)Screen.height;
        var root = (RectTransform)scaler.transform;
        var scene = root.gameObject.scene.name;
        // At 16:9 the game's halfway match gives sqrt(800 * 600 / aspect) canvas units vertically.
        var height = Mathf.Sqrt(800 * 600 / Standard);
        if (scaler.name == "PF_LoadSceneFadeImage" || scene is "ControllerDisclaimer" or "SaveExplanation" || (scaler.name == "MenuCanvas" && root.parent))
        {
            height = 450;
        }
        if (scaler.name == "MapCursor")
        {
            Plugin.LogOnce("Leaving MapCursor at its original size for the game's own map navigation.");
            return;
        }
        scaler.referenceResolution = new Vector2(height * Standard, height);
        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = aspect >= Standard ? 1 : 0;
        scaler.Handle();
        var width = height * Mathf.Max(aspect, Standard);
        height = width / aspect;
        var hud = scaler.name is "PF_HUD" or "PF_HUD_Front";
        var inset = Mathf.Max(0, (width - height * Plugin.Ratio(hud ? Plugin.Hud.Value : Plugin.Ui.Value)) / 2);
        Plugin.LogOnce($"{scene}/{root.name} uses reference {scaler.referenceResolution}, {scaler.screenMatchMode} at {scaler.matchWidthOrHeight:F2}. {(hud ? "HUD" : "UI")} aspect {(hud ? Plugin.Hud.Value : Plugin.Ui.Value)} at {Screen.width}x{Screen.height} gives {width:F1}x{height:F1} units with {inset:F1} inset per side.");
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

        if (scene == "DifficultySelection" && root.name == "MenuCanvas")
        {
            ExtendPainting(root, width, height);
        }
        foreach (var graphic in root.GetComponentsInChildren<Graphic>(true))
        {
            var rect = graphic.rectTransform;
            var size = rect.sizeDelta;
            if (scene is "ControllerDisclaimer" or "SaveExplanation" && rect.parent == root)
            {
                if (rect.name == "Image" && size.x >= 799) { Cover(rect, root, width, height); }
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

    // This background is a group of Image layers. Clip the reflected copies to
    // the margins so the middle and all selectable objects stay untouched.
    private static void ExtendPainting(RectTransform root, float width, float height)
    {
        var art = root.Find("Images") as RectTransform;
        if (!art)
        {
            Plugin.LogOnce("Difficulty painting Images was missing. Skipping side extensions.");
            return;
        }
        var margin = (width - height * Standard) / 2;
        Plugin.LogOnce($"Difficulty artwork at {width:F1}x{height:F1} needs {Mathf.Max(0, margin):F1} units of mirrored scenery per side.");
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
