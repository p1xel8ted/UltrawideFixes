namespace NeonInferno;

[HarmonyPatch]
internal static class Rooftops
{
    private static RooftopsMinibossEvent _fight;
    private static BoxCollider[] _deck;
    private static bool _reported;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(RooftopsCameraTransition), nameof(RooftopsCameraTransition.Start))]
    private static void Landing(RooftopsCameraTransition __instance)
    {
        // Keep the landing check and the game's removal of this wall after the dodge.
        // Its near face overlaps the last part of the roof by 22 pixels.
        var roof = __instance.BColl;
        if (!Movement.SoloWide || __instance.TestCrane || !roof || !__instance.InvisibleWall ||
            !__instance.InvisibleWall.TryGetComponent<BoxCollider>(out var wall) || wall.isTrigger ||
            wall.transform.lossyScale.x <= 0f || wall.transform.right.x < 0.99999f) return;

        float lip = roof.bounds.max.x;
        float overlap = lip - wall.bounds.min.x;
        if (overlap <= 0f || lip >= wall.bounds.max.x) return;
        wall.center += Vector3.right * (overlap / wall.transform.lossyScale.x);
        Plugin.Info($"Moved the rooftop landing wall {overlap * 60f:F1} pixels to the roof edge at {lip * 60f:F1}.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(RooftopsMinibossEvent), nameof(RooftopsMinibossEvent.Start))]
    private static void Crane(RooftopsMinibossEvent __instance)
    {
        _fight = null;
        _deck = null;
        if (!__instance.CraneObject || __instance.SkipMiniboss) return;

        // Only the five connected surfaces above the fight trigger make up the deck.
        // The rungs underneath are separate one-way platforms.
        var deck = __instance.CraneObject.GetComponentsInChildren<BoxCollider>()
            .Where(box => box.enabled && !box.isTrigger && box.gameObject.layer is 7 or 8 &&
                          box.bounds.max.y > __instance.transform.position.y)
            .OrderBy(box => box.bounds.min.x).ToArray();
        if (deck.Length != 5 || deck[0].gameObject.layer != 8 || deck[^1].gameObject.layer != 8 ||
            deck.Skip(1).Where((box, i) => box.bounds.min.x > deck[i].bounds.max.x).Any())
        {
            Plugin.Info($"Found {deck.Length} possible crane surfaces without a continuous deck. Keeping the original limits.");
            return;
        }

        _fight = __instance;
        _deck = deck;
        _reported = false;
    }

    internal static bool TryLimit(BoxCollider floor, int side, out float limit)
    {
        limit = 212f / 60f;
        if (!_fight || !floor || Array.IndexOf(_deck, floor) < 0 || !_deck[0] || !_deck[^1]) return false;

        // The camera volume moves with the crane. Keep the takeoff limits while
        // the camera starts following again, so a player at either end stays put.
        var room = ObjectUtil.GetCameraBoundsCollider();
        if (!room || !room.enabled || !room.gameObject.activeInHierarchy || !_fight.CraneObject) return false;
        if (!room.transform.IsChildOf(_fight.CraneObject.transform) &&
            !(room == _fight.FinalCamBounds && _fight.state is RooftopsMinibossEvent.MinibossFight { submode: 2 }))
            return false;

        float left = Mathf.Max(_deck[0].bounds.min.x, room.bounds.min.x);
        float right = Mathf.Min(_deck[^1].bounds.max.x, room.bounds.max.x);
        float edge = side < 0 ? left : right;
        limit = Mathf.Clamp((edge - ObjectUtil.GetCameraX()) * side, limit, View.Width / 120f);
        if (!_reported)
        {
            Plugin.Info($"The crane deck allows movement from {left * 60f:F1} to {right * 60f:F1} pixels with the game's 16 pixel inset.");
            _reported = true;
        }
        return true;
    }
}
