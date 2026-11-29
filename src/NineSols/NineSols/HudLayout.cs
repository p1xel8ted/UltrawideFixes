namespace NineSols;

// The HUD is four groups (health, money, arrows, butterfly) placed for a 16:9 screen around the middle.
// Move them sideways so the corners sit inside the chosen HUD Aspect. The original positions are kept so
// changing the setting or the resolution can undo it.
public static class HudLayout
{
    private static Transform _root;
    private static readonly Dictionary<Transform, Vector3> OriginalPositions = [];

    internal static void Register(Transform root)
    {
        if (!root || root == _root) return;

        _root = root;
        OriginalPositions.Clear();
        Update();
    }

    internal static void Update()
    {
        if (!_root) return;

        // Narrower screens are left to the game.
        var share = Plugin.MainAspectRatio > Plugin.NativeAspectRatio
            ? Mathf.Min(Plugin.HudAspectRatio, Plugin.MainAspectRatio) / Plugin.NativeAspectRatio
            : 1f;

        foreach (Transform child in _root)
        {
            if (!OriginalPositions.TryGetValue(child, out var original))
            {
                original = child.localPosition;
                OriginalPositions[child] = original;
            }

            child.localPosition = original with { x = original.x * share };
        }
    }
}
