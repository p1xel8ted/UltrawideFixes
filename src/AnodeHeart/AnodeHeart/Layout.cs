using Object = UnityEngine.Object;

namespace AnodeHeart;

// Fits the game's UI to wide screens.
[HarmonyPatch]
internal static class Layout
{
    private const float NativeAspect = 16f / 9f;

    private static readonly Dictionary<int, float> GameMatchValues = new();

    // The game's 16:9 pictures that fill the screen edge to edge. Every other one is a menu
    // frame with empty corners. Shading can stretch; artwork keeps its shape and has its
    // outer columns of pixels carried on to the screen edges.
    private static readonly HashSet<string> ShadingPictures = ["Gradient", "Vignette"];
    private static readonly HashSet<string> ArtPictures = ["Background", "TournamentRewards", "TournamentTree", "VC_Background"];

    private static readonly Dictionary<Sprite, Sprite[]> EdgeSprites = new();

    // Every panel this file has resized, with the width the game gave it.
    private static readonly Dictionary<RectTransform, float> GameWidths = new();

    // Everything this file has moved in from a screen edge, with where the game put it.
    private static readonly Dictionary<RectTransform, float> GamePositions = new();

    // The game scales its UI by width, which pushes menus and dialogue off the top and bottom of a wide screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        Fit(__instance);
        Arrange(__instance);
    }

    // Menus are made on the fly, so catch each one as it is created.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Transform), typeof(bool))]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Vector3), typeof(Quaternion), typeof(Transform))]
    public static void Object_Instantiate(Object __result)
    {
        var go = __result as GameObject ?? (__result as Component)?.gameObject;
        if (!go || go.transform is not RectTransform rt || !IsFullWidth(rt)) return;
        var canvas = go.GetComponentInParent<Canvas>();
        if (!canvas) return;
        var canvasRect = (RectTransform)canvas.rootCanvas.transform;
        var parentWidth = WidthOf((RectTransform)rt.parent);
        Arrange(rt, parentWidth, parentWidth, canvasRect.rect.width, canvasRect.rect.height);
    }

    internal static void Refresh()
    {
        foreach (var scaler in Object.FindObjectsOfType<CanvasScaler>())
        {
            Fit(scaler);
            Arrange(scaler);
        }
    }

    private static void Fit(CanvasScaler scaler)
    {
        var id = scaler.GetInstanceID();
        if (!GameMatchValues.TryGetValue(id, out var gameMatch))
        {
            gameMatch = scaler.matchWidthOrHeight;
            GameMatchValues.Add(id, gameMatch);
        }

        var reference = scaler.referenceResolution;
        var wide = Screen.width / (float)Screen.height > reference.x / reference.y + 0.01f;
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = wide ? 1f : gameMatch;
    }

    // The canvas's layers take the UI Aspect width, so the corner HUD follows it.
    private static void Arrange(CanvasScaler scaler)
    {
        var canvas = scaler.transform as RectTransform;
        if (!canvas || !scaler.GetComponent<Canvas>().isRootCanvas) return;

        // The canvas only resizes itself later in the frame, so work its size out from the screen.
        var reference = scaler.referenceResolution;
        var scale = Mathf.Pow(2f, Mathf.Lerp(Mathf.Log(Screen.width / reference.x, 2f), Mathf.Log(Screen.height / reference.y, 2f), scaler.matchWidthOrHeight));
        var width = Screen.width / scale;
        var height = Screen.height / scale;
        // The title screen is a menu, so it keeps its 16:9 layout.
        var aspect = scaler.gameObject.scene.name == "Title" ? NativeAspect
            : Plugin.UiAspect.Value == "Auto" ? width / height : Plugin.AspectOf(Plugin.UiAspect.Value);
        var layerWidth = Mathf.Min(width, height * aspect);
        foreach (RectTransform layer in canvas)
        {
            if (!IsFullWidth(layer))
            {
                MoveIn(layer, (width - layerWidth) / 2f);
                if (layer.GetComponent<Image>()?.sprite is { name: "Title" })
                {
                    // The circuit lines on the title logo run on to the screen edges.
                    ExtendEdges(layer, (width - layer.rect.width) / 2f);
                }

                continue;
            }

            if (IsBackdrop(layer))
            {
                Arrange(layer, width, width, width, height);
                continue;
            }

            SetWidth(layer, width, layerWidth);
            ArrangeChildren(layer, layerWidth, layerWidth, width, height);
        }
    }

    // Menu frames go in a 16:9 box and plain backdrops cover the screen. What sits on a
    // backdrop keeps the width it would have had without it.
    private static void Arrange(RectTransform rt, float parentWidth, float contentWidth, float canvasWidth, float canvasHeight)
    {
        if (IsArt(rt))
        {
            var artWidth = canvasHeight * NativeAspect;
            SetWidth(rt, parentWidth, artWidth);
            ExtendEdges(rt, (canvasWidth - artWidth) / 2f);
            ArrangeChildren(rt, artWidth, Mathf.Min(contentWidth, artWidth), canvasWidth, canvasHeight);
            return;
        }

        if (IsBackdrop(rt))
        {
            SetWidth(rt, parentWidth, canvasWidth);
            ArrangeChildren(rt, canvasWidth, contentWidth, canvasWidth, canvasHeight);
            // Buttons pinned to the sides of a full-screen menu, such as the naming screen's
            // cancel and confirm, stay where they are on a 16:9 screen.
            foreach (Transform child in rt)
            {
                if (child is RectTransform side)
                {
                    MoveIn(side, (canvasWidth - Mathf.Min(canvasWidth, canvasHeight * NativeAspect)) / 2f);
                }
            }

            return;
        }

        var width = contentWidth;
        if (rt.name.EndsWith("(Clone)") || IsFrame(rt))
        {
            width = Mathf.Min(contentWidth, canvasHeight * NativeAspect);
        }

        SetWidth(rt, parentWidth, width);
        ArrangeChildren(rt, width, width, canvasWidth, canvasHeight);
    }

    private static void ArrangeChildren(RectTransform rt, float width, float contentWidth, float canvasWidth, float canvasHeight)
    {
        foreach (Transform child in rt)
        {
            if (child is RectTransform inner && IsFullWidth(inner))
            {
                Arrange(inner, width, contentWidth, canvasWidth, canvasHeight);
            }
        }
    }

    // Moves something pinned to the left or right of the screen inward.
    private static void MoveIn(RectTransform rt, float offset)
    {
        var side = rt.anchorMin.x == 0f && rt.anchorMax.x == 0f ? 1f : rt.anchorMin.x == 1f && rt.anchorMax.x == 1f ? -1f : 0f;
        if (side == 0f) return;
        if (!GamePositions.TryGetValue(rt, out var gameX))
        {
            gameX = rt.anchoredPosition.x;
            GamePositions.Add(rt, gameX);
        }

        rt.anchoredPosition = new Vector2(gameX + side * offset, rt.anchoredPosition.y);
    }

    // Sets a stretched panel to a width, kept centred on its parent.
    private static void SetWidth(RectTransform rt, float parentWidth, float width)
    {
        if (!GameWidths.ContainsKey(rt))
        {
            if (Mathf.Approximately(width, parentWidth)) return;
            GameWidths.Add(rt, rt.sizeDelta.x);
        }

        var sizeDelta = rt.sizeDelta;
        sizeDelta.x = GameWidths[rt] + width - parentWidth;
        if (Mathf.Approximately(rt.sizeDelta.x, sizeDelta.x)) return;
        rt.sizeDelta = sizeDelta;
        Plugin.Log.LogInfo($"{rt.name}: {width:F0} wide");
    }

    // The width a panel ends up with once its parent is laid out.
    private static float WidthOf(RectTransform rt)
    {
        var parent = rt.parent as RectTransform;
        if (!parent || rt.GetComponent<Canvas>() is { isRootCanvas: true }) return rt.rect.width;
        return WidthOf(parent) * (rt.anchorMax.x - rt.anchorMin.x) + rt.sizeDelta.x;
    }

    private static bool IsFullWidth(RectTransform rt)
    {
        if (!rt || rt.anchorMin.x != 0f || rt.anchorMax.x != 1f) return false;
        return GameWidths.TryGetValue(rt, out var gameWidth) ? gameWidth == 0f : rt.sizeDelta.x == 0f;
    }

    // Fills the screen either side of a picture with copies of its outer pixel columns.
    private static void ExtendEdges(RectTransform rt, float sideWidth)
    {
        var image = rt.GetComponent<Image>();
        if (!EdgeSprites.TryGetValue(image.sprite, out var edges))
        {
            var sprite = image.sprite;
            var area = sprite.textureRect;
            edges =
            [
                Sprite.Create(sprite.texture, new Rect(area.x, area.y, 1f, area.height), new Vector2(0.5f, 0.5f)),
                Sprite.Create(sprite.texture, new Rect(area.xMax - 1f, area.y, 1f, area.height), new Vector2(0.5f, 0.5f)),
            ];
            EdgeSprites.Add(image.sprite, edges);
        }

        for (var i = 0; i < 2; i++)
        {
            var name = i == 0 ? "Left edge" : "Right edge";
            var side = rt.Find(name) as RectTransform;
            if (!side)
            {
                side = new GameObject(name, typeof(RectTransform), typeof(Image)).GetComponent<RectTransform>();
                side.SetParent(rt, false);
                side.SetSiblingIndex(0);
                var sideImage = side.GetComponent<Image>();
                sideImage.sprite = edges[i];
                sideImage.color = image.color;
                sideImage.material = image.material;
                sideImage.raycastTarget = false;
                side.anchorMin = new Vector2(i, 0f);
                side.anchorMax = new Vector2(i, 1f);
                side.pivot = new Vector2(1 - i, 0.5f);
                side.anchoredPosition = Vector2.zero;
            }

            side.sizeDelta = new Vector2(sideWidth, 0f);
            side.gameObject.SetActive(sideWidth > 0.5f);
        }
    }

    private static bool IsArt(RectTransform rt)
    {
        var sprite = rt.GetComponent<Image>()?.sprite;
        return sprite && ArtPictures.Contains(sprite.name) && IsScreenSized(sprite);
    }

    private static bool IsScreenSized(Sprite sprite)
    {
        var size = sprite.rect.size;
        return size.x >= 200f && Mathf.Abs(size.x / size.y - NativeAspect) < 0.05f;
    }

    // A colour, fog, gradient or picture over the whole screen.
    private static bool IsBackdrop(RectTransform rt)
    {
        var graphic = rt.GetComponent<Graphic>();
        return graphic && graphic.color.a > 0f && !IsFrame(rt);
    }

    // A menu frame drawn for a 16:9 screen, which looks squashed when stretched.
    private static bool IsFrame(RectTransform rt)
    {
        var sprite = rt.GetComponent<Image>()?.sprite;
        if (!sprite || ShadingPictures.Contains(sprite.name) || ArtPictures.Contains(sprite.name)) return false;
        return IsScreenSized(sprite);
    }
}
