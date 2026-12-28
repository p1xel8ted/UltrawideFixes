namespace Haste;

// The gameplay HUD canvases are full-screen canvases that Unity sizes itself, so they can't be made narrower.
// Instead pull the left and right anchors of the HUD's top-level parts towards the middle, so the corners
// sit inside the chosen UI Aspect. The original anchors are kept so changing the setting can undo it.
public static class HudLayout
{
    private static readonly List<Transform> Roots = [];
    private static readonly Dictionary<RectTransform, (float min, float max, float appliedMin, float appliedMax)> Anchors = [];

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

                var min = rect.anchorMin;
                var max = rect.anchorMax;
                var left = min.x;
                var right = max.x;

                // Only undo our own horizontal changes. Either edge can move independently.
                if (Anchors.TryGetValue(rect, out var previous))
                {
                    if (left == previous.appliedMin) { left = previous.min; }
                    if (right == previous.appliedMax) { right = previous.max; }
                }

                var appliedLeft = share == 1f ? left : 0.5f + (left - 0.5f) * share;
                var appliedRight = share == 1f ? right : 0.5f + (right - 0.5f) * share;
                Anchors[rect] = (left, right, appliedLeft, appliedRight);

                if (min.x != appliedLeft) { rect.anchorMin = min with { x = appliedLeft }; }
                if (max.x != appliedRight) { rect.anchorMax = max with { x = appliedRight }; }
            }
        }
    }
}
