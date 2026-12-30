using State;

namespace NeonInferno;

[HarmonyPatch]
internal static class Lounge
{
    private const float PixelsPerUnit = 60f;
    private static SharedFloor _floor;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(LoungeController.RestaurantArea), nameof(LoungeController.RestaurantArea.update))]
    private static void Restaurant(LoungeController obj, ref State<LoungeController> __result)
    {
        if (_floor?.Room != obj)
        {
            if (__result != null || obj.TestMode != LoungeController.Testing.None || Globals.PlayerTwoPresent ||
                View.Width <= 427 || !obj.BarAreaController || !obj.CameraBounds || obj.BarX <= 0) return;

            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player || player.CutsceneMode || !obj.CameraBounds.TryGetComponent<BoxCollider>(out var box) ||
                box != ObjectUtil.GetCameraBoundsCollider() || box.transform.localScale.x <= 0) return;

            // Open the camera path before the player's body reaches the old stop.
            if (player.x < box.bounds.max.x - 1f) return;
            _floor = new SharedFloor(obj, box);
        }

        _floor.StartBarOnEntry();
        if (__result is not LoungeController.CameraManualTransition { NextState: LoungeController.BarArea } move) return;

        // The restaurant has actually cleared. Keep the way back open during the bar fight.
        _floor.NextState = move.NextState;
        __result = _floor;
        _floor = null;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(YakuzaGunmanBG), nameof(YakuzaGunmanBG.Start))]
    private static void KeepEntrance(YakuzaGunmanBG __instance)
    {
        // The game puts right-hand rollers just outside the camera bounds. The bar is now inside them.
        if (_floor == null || !_floor.Room || __instance.AppearFromLeft ||
            __instance.appear != YakuzaGunmanBG.Appearance.RollOnscreen ||
            _floor.Room.state is not LoungeController.RestaurantArea wave ||
            !wave.bgYakuzas.Contains(__instance.gameObject)) return;
        __instance.x -= _floor.Room.BarX / PixelsPerUnit;
    }

    private sealed class SharedFloor : LoungeController.CameraManualTransition
    {
        internal readonly LoungeController Room;
        private readonly float _entrance;

        internal SharedFloor(LoungeController room, BoxCollider box)
        {
            Room = room;
            _entrance = box.bounds.max.x;
            BoundsCollider = box;
            StartingCenter = box.center;
            StartingSize = box.size;
            EndX = room.BarX;
            var extension = Vector3.right * (EndX / PixelsPerUnit / box.transform.localScale.x);
            box.center = StartingCenter + extension * 0.5f;
            box.size = StartingSize + extension;
            Plugin.Info($"Opened the floor to the bar. Entrance at {_entrance * PixelsPerUnit:F1} pixels.");
        }

        internal void StartBarOnEntry()
        {
            if (Room.BarAreaController.Active) return;
            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player || player.x < _entrance) return;
            Room.BarAreaController.Active = true;
            Plugin.Info("Entered the bar. Both rooms remain reachable.");
        }

        public override void enter(LoungeController obj)
        {
            // The camera already spans both rooms. Skip the game's second expansion.
            submode = 2;
        }

        public override State<LoungeController> update(LoungeController obj)
        {
            StartBarOnEntry();
            if (!obj.BarAreaController.Active || !obj.BarAreaController.ReadyToMoveOn()) return null;

            // Don't close the restaurant around a returning player. The game checks camera X,
            // restores the original room size and handles the next transition to the windows.
            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player || player.x < _entrance + 16f / PixelsPerUnit) return null;
            return base.update(obj);
        }
    }
}
