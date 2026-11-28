namespace Haste;

// The gameplay HUD canvases are full-screen canvases that Unity sizes itself, so they can't be made narrower.
// Instead pull the left and right anchors of the HUD's top-level parts towards the middle, so the corners
// sit inside the chosen UI Aspect. The original anchors are kept so changing the setting can undo it.
public static class HudLayout
{
    private static readonly List<Transform> Roots = [];
    private static readonly Dictionary<RectTransform, (Vector2 min, Vector2 max)> OriginalAnchors = [];

    internal static void Register(Transform root)
    {
        if (!root || Roots.Contains(root)) return;
        Roots.Add(root);
        Update();
    }

    internal static void Update()
    {
        Roots.RemoveAll(root => !root);
        var share = Mathf.Min(1f, Utils.GetPreferredAspect() / Plugin.CurrentAspect);

        foreach (var root in Roots)
        {
            foreach (Transform child in root)
            {
                if (child is not RectTransform rect) continue;

                if (!OriginalAnchors.TryGetValue(rect, out var original))
                {
                    original = (rect.anchorMin, rect.anchorMax);
                    OriginalAnchors[rect] = original;
                }

                rect.anchorMin = original.min with { x = 0.5f + (original.min.x - 0.5f) * share };
                rect.anchorMax = original.max with { x = 0.5f + (original.max.x - 0.5f) * share };
            }
        }
    }
}
