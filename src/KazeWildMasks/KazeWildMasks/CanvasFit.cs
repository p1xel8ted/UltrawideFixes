namespace KazeWildMasks;

// Keeps one canvas looking right on a wide screen. Menu items stay in a 16:9 box in the middle, the level HUD
// follows the UI Aspect setting, and flat panels that ran edge to edge on 16:9 are widened to reach the real edges.
public class CanvasFit : MonoBehaviour
{
    private const string Hud = "InGameHud";
    private static readonly Il2CppStructArray<Vector3> Corners = new(4);

    private readonly Dictionary<int, Vector2> _anchors = new();
    private readonly Dictionary<int, Vector3> _sizes = new();
    private RectTransform _rect;
    private float _width, _hudAspect, _next;

    private void Awake()
    {
        _rect = GetComponent<RectTransform>();
    }

    // Screens switch on and off and the game adds items as it goes, so this looks again a few times a second.
    private void Update()
    {
        if (Time.unscaledTime < _next) return;
        _next = Time.unscaledTime + 0.25f;

        var width = _rect.rect.width;
        var height = _rect.rect.height;
        if (height <= 0f) return;

        if (!Mathf.Approximately(width, _width) || !Mathf.Approximately(Patches.HudAspect, _hudAspect))
        {
            PutBack();
            _width = width;
            _hudAspect = Patches.HudAspect;
        }

        var box = height * Patches.Native;
        if (width <= box + 1f) return;

        for (var i = 0; i < _rect.childCount; i++)
        {
            MoveIn(_rect.GetChild(i).TryCast<RectTransform>(), width, height, box);
        }

        foreach (var graphic in GetComponentsInChildren<Graphic>(false))
        {
            // Artwork stays at 16:9. Only flat panels (fades, dark overlays, bars) are widened.
            var texture = graphic.mainTexture;
            if (texture && texture.width > 128) continue;
            Widen(graphic.rectTransform, width, box);
        }
    }

    private void MoveIn(RectTransform child, float width, float height, float box)
    {
        if (!child || _anchors.ContainsKey(child.GetInstanceID())) return;

        var min = child.anchorMin;
        var max = child.anchorMax;
        _anchors[child.GetInstanceID()] = new Vector2(min.x, max.x);

        // A picture stretched across the whole canvas is a backdrop, bar or fade. Those stay full width.
        if (max.x - min.x > 0.99f && child.GetComponent<Graphic>()) return;

        if (child.name == Hud)
        {
            box = Patches.HudAspect > 0f ? Mathf.Min(width, height * Patches.HudAspect) : width;
            CentreLetters(child, height * Patches.Native);

            // The crystal counter hides just off the HUD's left edge, which is on screen when the HUD is narrower.
            var mask = child.GetComponent<RectMask2D>();
            if (!mask)
            {
                mask = child.gameObject.AddComponent<RectMask2D>();
            }

            mask.enabled = box < width - 1f;
        }

        var margin = (1f - box / width) / 2f;
        min.x = margin + min.x * (1f - 2f * margin);
        max.x = margin + max.x * (1f - 2f * margin);
        child.anchorMin = min;
        child.anchorMax = max;
    }

    // The KAZE letters are placed half a 16:9 screen in from the HUD's left edge. Hang them from its middle instead.
    private void CentreLetters(RectTransform hud, float designWidth)
    {
        var letters = hud.Find("Letters")?.TryCast<RectTransform>();
        if (!letters)
        {
            Plugin.Logger.LogWarning("HUD: Letters not found, they may sit off centre.");
            return;
        }

        var id = letters.GetInstanceID();
        if (_anchors.ContainsKey(id)) return;

        var min = letters.anchorMin;
        var max = letters.anchorMax;
        var position = letters.anchoredPosition;
        _anchors[id] = new Vector2(min.x, max.x);
        _sizes[id] = new Vector3(letters.sizeDelta.x, position.x, 0f);

        position.x -= (0.5f - min.x) * designWidth;
        min.x = max.x = 0.5f;
        letters.anchorMin = min;
        letters.anchorMax = max;
        letters.anchoredPosition = position;
    }

    private void Widen(RectTransform item, float width, float box)
    {
        var id = item.GetInstanceID();
        if (_sizes.ContainsKey(id) || item == _rect) return;

        item.GetWorldCorners(Corners);
        var left = _rect.InverseTransformPoint(Corners[0]).x;
        var right = _rect.InverseTransformPoint(Corners[2]).x;
        var span = right - left;
        if (left > -box / 2f + 2f || right < box / 2f - 2f) return;
        if (left <= -width / 2f + 2f && right >= width / 2f - 2f) return;
        if (item.rect.width <= 0f || span <= 0f) return;

        var size = item.sizeDelta;
        var position = item.anchoredPosition;
        _sizes[id] = new Vector3(size.x, position.x, 0f);

        var extra = (width - box) * item.rect.width / span;
        size.x += extra;
        position.x += (item.pivot.x - 0.5f) * extra;
        item.sizeDelta = size;
        item.anchoredPosition = position;
    }

    private void PutBack()
    {
        foreach (var item in GetComponentsInChildren<RectTransform>(true))
        {
            var id = item.GetInstanceID();
            if (_anchors.TryGetValue(id, out var anchors))
            {
                item.anchorMin = new Vector2(anchors.x, item.anchorMin.y);
                item.anchorMax = new Vector2(anchors.y, item.anchorMax.y);
            }

            if (_sizes.TryGetValue(id, out var size))
            {
                item.sizeDelta = new Vector2(size.x, item.sizeDelta.y);
                item.anchoredPosition = new Vector2(size.y, item.anchoredPosition.y);
            }
        }

        _anchors.Clear();
        _sizes.Clear();
    }
}
