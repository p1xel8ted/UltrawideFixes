namespace NeonInferno;

[HarmonyPatch]
internal static class Hotel
{
    private static HPLoungeController _lounge;
    private static HPLExitDoor _door;
    private static HPLTile _doorTile;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(HPLoungeController.IntroduceMiniboss), nameof(HPLoungeController.IntroduceMiniboss.update))]
    private static void Approach(HPLoungeController obj)
    {
        if (_lounge == obj || !Movement.SoloWide || obj.DoorTest || !obj.FinalBounds) return;
        var player = ObjectUtil.GetFirstAlivePlayer(true);
        if (!player || !player.IsOnGround || player.CutsceneMode || player.CanLeaveScreen ||
            player.CurrentCollider is not BoxCollider floor || !floor || floor.gameObject.layer != 8 ||
            ObjectUtil.GetCameraBoundsCollider() is not BoxCollider room || !room || room == obj.FinalBounds ||
            room.transform.lossyScale.x <= 0f || room.transform.right.x < 0.99999f) return;

        float edge = room.bounds.min.x;
        if (player.x > edge + 1f) return;
        var door = obj.GetComponentInChildren<HPLExitDoor>();
        if (!door || door.submode != 0) return;
        var tile = door.GetComponentInParent<HPLTile>();
        float doorway = door.transform.position.x;
        if (!tile || doorway >= edge || doorway <= obj.FinalBounds.bounds.min.x || doorway < floor.bounds.min.x) return;

        // Reach the closed door. The game's outro will start here and ease the
        // camera the remaining distance to the stairs after the Hunter dies.
        _lounge = obj;
        _door = door;
        _doorTile = tile;
        var extra = Vector3.right * ((edge - doorway) / room.transform.lossyScale.x);
        room.center -= extra * 0.5f;
        room.size += extra;
        Plugin.Info($"Extended the hotel floor from {edge * 60f:F1} to the closed door at {doorway * 60f:F1} pixels.");
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(HPLExitDoor), nameof(HPLExitDoor.FixedUpdate))]
    private static bool Exit(HPLExitDoor __instance)
    {
        // The door normally checks only player position and ground contact.
        return __instance != _door || !_lounge || _lounge.state is HPLoungeController.Outro;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(HPLTile), nameof(HPLTile.Destroy))]
    private static bool BreakWindow(HPLTile __instance)
    {
        // Missiles can now target the entrance. It has no broken window sprite.
        if (__instance != _doorTile || __instance.DestroyedVersion) return true;
        Plugin.Info("The Hunter hit the hotel doorway. Skipped the missing broken window sprite.");
        return false;
    }
}
