namespace KazeWildMasks;

// Keeps one canvas looking right on a wide screen. Menu items stay in a 16:9 box in the middle, the level HUD
// follows the UI Aspect setting, and flat panels that ran edge to edge on 16:9 are widened to reach the real edges.
public class CanvasFit : MonoBehaviour
{
    private const string Hud = "InGameHud";
    private static readonly Il2CppStructArray<Vector3> Corners = new(4);

    // The game can replace any one of these values before the next resize.
    private readonly record struct Change(float Original, float Applied)
    {
        public bool CanRestore(float current) => Original != Applied && current == Applied;
    }

    private readonly Dictionary<int, (Change Left, Change Right)> _anchors = new();
    private readonly Dictionary<int, (Change Position, Change Width)> _sizes = new();
    private RectTransform _rect;
    private float _width, _height, _hudAspect, _next;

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
        if (width <= 0f || height <= 0f) return;

        if (!Mathf.Approximately(width, _width) || !Mathf.Approximately(height, _height) ||
            !Mathf.Approximately(Patches.HudAspect, _hudAspect))
        {
            PutBack();
            _width = width;
            _height = height;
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

        // A picture stretched across the whole canvas is a backdrop, bar or fade. Those stay full width.
        if (child.anchorMax.x - child.anchorMin.x > 0.99f && child.GetComponent<Graphic>()) return;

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

        FitAnchors(child, (1f - box / width) / 2f);
    }

    private void FitAnchors(RectTransform item, float margin)
    {
        var min = item.anchorMin;
        var max = item.anchorMax;
        var left = margin + min.x * (1f - 2f * margin);
        var right = margin + max.x * (1f - 2f * margin);
        _anchors[item.GetInstanceID()] = (new(min.x, left), new(max.x, right));
        if (min.x != left) item.anchorMin = new Vector2(left, min.y);
        if (max.x != right) item.anchorMax = new Vector2(right, max.y);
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

        var position = letters.anchoredPosition;
        var x = position.x - (0.5f - letters.anchorMin.x) * designWidth;
        FitAnchors(letters, 0.5f);
        _sizes[id] = (new(position.x, x), default);
        if (position.x != x) letters.anchoredPosition = new Vector2(x, position.y);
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
        var extra = (width - box) * item.rect.width / span;
        var x = position.x + (item.pivot.x - 0.5f) * extra;
        _sizes[id] = (new(position.x, x), new(size.x, size.x + extra));
        item.sizeDelta = new Vector2(size.x + extra, size.y);
        if (position.x != x) item.anchoredPosition = new Vector2(x, position.y);
    }

    private void PutBack()
    {
        foreach (var item in GetComponentsInChildren<RectTransform>(true))
        {
            var id = item.GetInstanceID();
            if (_anchors.TryGetValue(id, out var anchors))
            {
                var min = item.anchorMin;
                var max = item.anchorMax;
                if (anchors.Left.CanRestore(min.x)) item.anchorMin = new Vector2(anchors.Left.Original, min.y);
                if (anchors.Right.CanRestore(max.x)) item.anchorMax = new Vector2(anchors.Right.Original, max.y);
            }

            if (_sizes.TryGetValue(id, out var size))
            {
                var delta = item.sizeDelta;
                var position = item.anchoredPosition;
                if (size.Width.CanRestore(delta.x)) item.sizeDelta = new Vector2(size.Width.Original, delta.y);
                if (size.Position.CanRestore(position.x)) item.anchoredPosition = new Vector2(size.Position.Original, position.y);
            }
        }

        _anchors.Clear();
        _sizes.Clear();
    }
}
