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
        => JoinRooms(obj, ref __result, false);

    [HarmonyPostfix]
    [HarmonyPatch(typeof(LoungeController.BarArea), nameof(LoungeController.BarArea.update))]
    private static void Bar(LoungeController obj, ref State<LoungeController> __result)
        => JoinRooms(obj, ref __result, true);

    private static void JoinRooms(LoungeController obj, ref State<LoungeController> next, bool inBar)
    {
        if (_floor?.Room != obj)
        {
            if (next != null || obj.TestMode != LoungeController.Testing.None || !Movement.SoloWide ||
                !obj.BarAreaController || !obj.WindowedAreaController || !obj.WindowedAreaController.Dropship ||
                !obj.CameraBounds || obj.BarX <= 0 || obj.RestaurantX <= obj.BarX) return;

            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player || player.CutsceneMode || !obj.CameraBounds.TryGetComponent<BoxCollider>(out var box) ||
                box != ObjectUtil.GetCameraBoundsCollider() || box.transform.localScale.x <= 0) return;

            // A player who cleared the restaurant before approaching its edge arrives by the normal bar transition.
            if (!inBar && player.x < box.bounds.max.x - 1f) return;
            _floor = new SharedFloor(obj, box, inBar);
        }

        _floor.StartRoomsOnEntry();
        if (next is not LoungeController.CameraManualTransition move) return;

        // Keep both of the game's clear checks and the bar's spawner cleanup in their original order.
        _floor.EndX = move.EndX;
        _floor.NextState = move.NextState;
        next = _floor;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(YakuzaGunmanBG), nameof(YakuzaGunmanBG.Start))]
    private static void KeepEntrance(YakuzaGunmanBG __instance)
    {
        // Keep the restaurant rollers at the old right edge even when the camera can reach the windows.
        if (_floor == null || !_floor.Room || __instance.AppearFromLeft ||
            __instance.appear != YakuzaGunmanBG.Appearance.RollOnscreen ||
            _floor.Room.state is not LoungeController.RestaurantArea wave ||
            !wave.bgYakuzas.Contains(__instance.gameObject)) return;
        __instance.x -= _floor.Room.RestaurantX / PixelsPerUnit;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(WindowedAreaController), nameof(WindowedAreaController.FixedUpdate))]
    private static bool WindowReinforcements(WindowedAreaController __instance)
    {
        // New arrivals use the current camera position. Leave everyone already in the fight running.
        return _floor == null || !_floor.Room || _floor.Room.WindowedAreaController != __instance || _floor.AtWindows;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(NYPDDropship.DoorsOpened), nameof(NYPDDropship.DoorsOpened.update))]
    private static bool Dropship(NYPDDropship.DoorsOpened __instance, NYPDDropship obj)
    {
        if (_floor == null || !_floor.Room || _floor.Room.WindowedAreaController.Dropship != obj) return true;
        // The doors close after both police waves. Wait there until the lounge can follow the walker.
        return __instance.submode != 2 && _floor.AtWindows;
    }

    private sealed class SharedFloor : LoungeController.CameraManualTransition
    {
        internal readonly LoungeController Room;
        private readonly float _barEntrance, _windowEntrance;
        internal bool AtWindows => ObjectUtil.GetCameraX() >= _windowEntrance;

        internal SharedFloor(LoungeController room, BoxCollider box, bool inBar)
        {
            Room = room;
            var offset = inBar ? room.BarX / PixelsPerUnit : 0f;
            _barEntrance = box.bounds.max.x - offset;
            _windowEntrance = _barEntrance + room.BarX / PixelsPerUnit;
            BoundsCollider = box;
            StartingCenter = box.center - Vector3.right * (offset / box.transform.localScale.x);
            StartingSize = box.size;
            var extension = Vector3.right * (room.RestaurantX / PixelsPerUnit / box.transform.localScale.x);
            box.center = StartingCenter + extension * 0.5f;
            box.size = StartingSize + extension;
            Plugin.Info($"Opened the lounge. Bar at {_barEntrance * PixelsPerUnit:F1} pixels, windows at {_windowEntrance * PixelsPerUnit:F1}.");
        }

        internal void StartRoomsOnEntry()
        {
            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player || player.x < _barEntrance) return;
            if (!Room.BarAreaController.Active)
            {
                Room.BarAreaController.Active = true;
                Plugin.Info("Entered the bar. The restaurant remains reachable.");
            }
            if (player.x < _windowEntrance || Room.WindowedAreaController.isActiveAndEnabled) return;
            new LoungeController.WindowedArea().enter(Room);
            Plugin.Info("Entered the windows. The bar and restaurant remain reachable.");
        }

        public override void enter(LoungeController obj)
        {
            // All three rooms are already inside the bounds.
            submode = 2;
        }

        public override State<LoungeController> update(LoungeController obj)
        {
            StartRoomsOnEntry();
            var player = ObjectUtil.GetFirstAlivePlayer(true);
            if (!player) return null;
            if (NextState is LoungeController.BarArea)
            {
                if (!obj.BarAreaController.Active || !obj.BarAreaController.ReadyToMoveOn() ||
                    player.x < _barEntrance + 16f / PixelsPerUnit || ObjectUtil.GetCameraX() < EndX / PixelsPerUnit)
                    return null;
                return NextState;
            }

            // Wait for the player as well as the camera before restoring the window fight's normal bounds.
            if (player.x < _windowEntrance + 16f / PixelsPerUnit) return null;
            var next = base.update(obj);
            if (next == null) return null;
            _floor = null;
            Plugin.Info("Restaurant and bar cleared. Restored the window fight's camera bounds.");
            return next;
        }
    }
}
