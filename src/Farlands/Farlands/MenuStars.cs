namespace Farlands;

// The main menu's space backdrop (a colour and four scrolling star layers) is only 16:9 wide. On wider
// screens each layer gets copies to its left and right, every other one mirrored so the edges always meet.
internal class MenuStars : MonoBehaviour
{
    private const int CopiesEachSide = 2;

    private Graphic _source;
    private Graphic _copy;
    private int _offset;

    internal static void Add(Scene scene)
    {
        var safeArea = scene.GetRootGameObjects().Select(g => g.transform.Find("SafeArea")).FirstOrDefault(t => t);
        if (!safeArea)
        {
            Plugin.Log.LogWarning("Main menu backdrop not found; its sides stay black.");
            return;
        }

        // The 16:9 area cuts off anything outside it. Opened up so the copies show at the sides of wider
        // screens, and the tall star layers fill the top and bottom of narrower ones.
        var mask = safeArea.GetComponent<RectMask2D>();
        if (mask)
        {
            mask.padding = new Vector4(-10000f, -10000f, -10000f, -10000f);
        }

        // The menu panels slide in from outside the 16:9 area; keep them cut off at its edges as before.
        if (safeArea.Find("Screens") is RectTransform screens)
        {
            var screensMask = screens.GetComponent<RectMask2D>();
            if (!screensMask)
            {
                screensMask = screens.gameObject.AddComponent<RectMask2D>();
            }
            screensMask.padding = new Vector4(Mathf.Max(0f, -screens.offsetMin.x), 0f, Mathf.Max(0f, screens.offsetMax.x), 0f);
        }

        var layers = 0;
        foreach (Transform layer in safeArea)
        {
            if (layer.name != "Back Color" && !layer.name.StartsWith("Stars Back")) continue;
            var graphic = layer.GetComponent<Graphic>();
            if (!graphic) continue;
            // The flat colour behind the stars only covers the 16:9 area; stretch it past the top and bottom too.
            if (layer.name == "Back Color" && layer is RectTransform backColor)
            {
                backColor.offsetMin = new Vector2(backColor.offsetMin.x, -2000f);
                backColor.offsetMax = new Vector2(backColor.offsetMax.x, 2000f);
            }
            for (var i = 1; i <= CopiesEachSide; i++)
            {
                Copy(graphic, i);
                Copy(graphic, -i);
            }
            layers++;
        }
        Plugin.Log.LogInfo($"Main menu backdrop: copied {layers} layers out to the sides.");
    }

    private static void Copy(Graphic source, int offset)
    {
        var copy = new GameObject($"{source.name} side {offset}", typeof(RectTransform), source.GetType());
        copy.transform.SetParent(source.transform, false);
        var stars = copy.AddComponent<MenuStars>();
        stars._source = source;
        stars._copy = copy.GetComponent<Graphic>();
        stars._offset = offset;
        stars._copy.raycastTarget = false;
        stars.LateUpdate();
    }

    // Only touches the copy when the layer has changed; setting these every frame redraws the whole menu each frame.
    private void LateUpdate()
    {
        if (!_source) return;
        var rect = (RectTransform)transform;
        var size = _source.rectTransform.rect.size;
        var position = new Vector2(_offset * size.x, 0f);
        if (rect.sizeDelta != size || rect.anchoredPosition != position)
        {
            rect.anchorMin = rect.anchorMax = rect.pivot = new Vector2(0.5f, 0.5f);
            rect.sizeDelta = size;
            rect.anchoredPosition = position;
            rect.localScale = new Vector3(_offset % 2 == 0 ? 1f : -1f, 1f, 1f);
        }

        if (_copy.color != _source.color) _copy.color = _source.color;
        if (_copy.material != _source.material) _copy.material = _source.material;
        if (_copy.enabled != _source.enabled) _copy.enabled = _source.enabled;
        if (_source is Image image && _copy is Image copyImage)
        {
            if (copyImage.sprite != image.sprite) copyImage.sprite = image.sprite;
            if (copyImage.type != image.type) copyImage.type = image.type;
        }
        else if (_source is RawImage raw && _copy is RawImage copyRaw)
        {
            if (copyRaw.texture != raw.texture) copyRaw.texture = raw.texture;
            if (copyRaw.uvRect != raw.uvRect) copyRaw.uvRect = raw.uvRect;
        }
    }
}
