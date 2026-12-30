using SceneID = TransitionManager.SceneID;

namespace NeonInferno;

[HarmonyPatch]
internal static class Movement
{
    private const float HalfWidth = 212f / 60f;
    private static PlayerController _walker;
    private static BoxCollider _ground;
    private static BoxCollider _streetFloor;
    private static Bounds _streetSpan;
    private static int _streetWidth;
    private static CTPFirefightEvent _firefight;
    private static float _left, _right;
    private static (int Scene, int Width, string Reason) _lastMove;
    private static (int Scene, int Width) _lastAim;
    internal static bool SoloWide => View.Width > 427 && !Globals.PlayerTwoPresent;

    // These fights stop the camera while the player is still in control.
    // The same camera mode is also used for cutscenes and vehicle sequences.
    private static bool Arena => TransitionManager.CurrScene is
        SceneID.S1_Streets or SceneID.S1_Park or SceneID.S2_Slums or SceneID.S2_BronxBattlefield or
        SceneID.S2_HPLobby or SceneID.S4_ClubLowerStage or SceneID.S5_PSHallways or
        SceneID.S6_CTExterior or SceneID.S6_CTLobby ||
        (TransitionManager.CurrScene == SceneID.S6_CTPanicRooms && _firefight &&
         _firefight.state is CTPFirefightEvent.Firefight { submode: < 6 });

    // The later tank encounter opens the floor underneath the player.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CTPFirefightEvent), nameof(CTPFirefightEvent.Start))]
    private static void PanicRooms(CTPFirefightEvent __instance) => _firefight = __instance;

    // The exits normally rely on the player being unable to reach them during combat.
    // Leave the exit itself in charge of the walk and fade once the camera is free.
    private static bool WaitingForFight()
    {
        if (!SoloWide || !Arena) return false;
        var follow = ObjectUtil.GetCameraFollowPoint();
        return follow && !follow.Attached;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(WalkOffscreenTransition), nameof(WalkOffscreenTransition.FixedUpdate))]
    private static bool WalkOff(WalkOffscreenTransition __instance) => __instance.submode != 0 || !WaitingForFight();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(BBOutroEvent), nameof(BBOutroEvent.FixedUpdate))]
    private static bool LeaveBattlefield(BBOutroEvent __instance) => __instance.submode != 0 || !WaitingForFight();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CMLowerStageOutro), nameof(CMLowerStageOutro.FixedUpdate))]
    private static bool LeaveClub(CMLowerStageOutro __instance) => __instance.submode != 0 || !WaitingForFight();

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(PlayerController), nameof(PlayerController.FixedUpdate))]
    private static IEnumerable<CodeInstruction> Walking(IEnumerable<CodeInstruction> instructions)
    {
        // Change only the two camera edges. Leave the player inset and velocity correction intact.
        var code = instructions.ToList();
        var cameraX = AccessTools.Method(typeof(ObjectUtil), nameof(ObjectUtil.GetCameraX));
        var sites = new Dictionary<int, int>();
        for (int i = 1; i + 1 < code.Count; i++)
        {
            if (code[i].opcode != OpCodes.Ldc_R4 || !Equals(code[i].operand, HalfWidth)) continue;
            if (!code[i - 1].Calls(cameraX)) continue;
            if (code[i + 1].opcode == OpCodes.Sub)
            {
                sites.Add(i, -1);
            }
            if (code[i + 1].opcode == OpCodes.Add)
            {
                sites.Add(i, 1);
            }
        }

        if (sites.Count != 2 || !sites.ContainsValue(-1) || !sites.ContainsValue(1))
        {
            Plugin.Info($"PlayerLimit found {sites.Count} camera limits without a unique left and right pair. Keeping both original limits.");
            return code;
        }

        foreach (var site in sites.OrderByDescending(pair => pair.Key))
        {
            code.InsertRange(site.Key + 1, new[]
            {
                new CodeInstruction(OpCodes.Ldarg_0),
                new CodeInstruction(site.Value < 0 ? OpCodes.Ldc_I4_M1 : OpCodes.Ldc_I4_1),
                CodeInstruction.Call(typeof(Movement), nameof(PlayerLimit))
            });
        }
        Plugin.Info("PlayerLimit found both 212 pixel camera limits. Using level geometry and encounter boundaries for solo play.");
        return code;
    }

    private static float PlayerLimit(float original, PlayerController player, int side)
    {
        if (View.Width <= 424 || player.CutsceneMode || Globals.PlayerTwoPresent)
            return Original(original, "the original width, a scripted move or co-op");
        // The highway spawns incoming motorcycles at x = ±325 pixels, inside the wider view.
        if (player.HasMotorcycle) return Original(original, "the motorcycle lanes");

        // OnCollisionExit clears CurrentCollider as soon as a jump starts.
        // Keep the takeoff floor for that player until another landing.
        if (_walker != player || player.IsOnGround)
        {
            _walker = player;
            _ground = player.CurrentCollider as BoxCollider;
        }
        if (SoloWide && Rooftops.TryLimit(_ground, side, out var crane))
        {
            return Remember(side, crane);
        }
        var follow = ObjectUtil.GetCameraFollowPoint();
        if (!follow || (!follow.Attached && !(SoloWide && Arena)))
            return Original(original, "a scripted camera");

        // The exterior bridge panels switch between solids and triggers. Keep
        // horizontal travel independent of footing during jumps and falls.
        if (SoloWide && TransitionManager.CurrScene == SceneID.S6_CTExterior &&
            (!follow.Attached || Mathf.Abs(player.x - ObjectUtil.GetCameraX()) > original - 16f / 60f) &&
            ObjectUtil.GetCameraBoundsCollider() is BoxCollider exterior && exterior.enabled && exterior.gameObject.activeInHierarchy)
        {
            var bounds = exterior.bounds;
            // The last 88 pixels of the camera volume are behind the tower door.
            // Keep the player in front of it until the walk into the lobby starts.
            float right = follow.Attached ? bounds.max.x : bounds.max.x - 88f / 60f;
            float edge = side < 0 ? bounds.min.x : right;
            if (Changed("bridge"))
            {
                Plugin.Info($"Kept the exterior path from {bounds.min.x * 60f:F1} to {right * 60f:F1} pixels open across the moving bridges.");
            }
            return Remember(side, Mathf.Clamp((edge - ObjectUtil.GetCameraX()) * side, original, View.Width / 120f));
        }
        return Supported(original, side, _ground, player.transform.position, !follow.Attached);
    }

    private static float Supported(float original, int side, BoxCollider floor, Vector3 position, bool locked)
    {
        // Brooklyn and the generated street tiles use the default layer for ground.
        // Only accept the box on which the game actually landed the player.
        if (!floor || !floor.enabled || !floor.gameObject.activeInHierarchy || floor.isTrigger ||
            (floor.gameObject.layer != 8 && !(floor.gameObject.layer == 0 && Arena)) ||
            floor.attachedRigidbody || Mathf.Abs(floor.transform.up.y) < 0.99999f ||
            Mathf.Abs(floor.transform.right.x) < 0.99999f)
            return Original(original, "no continuous level floor");

        var street = TransitionManager.CurrScene is SceneID.S1_Streets or SceneID.S1_Park;
        var surface = floor.bounds;
        if (street && (locked || floor == _streetFloor))
        {
            surface = StreetSpan(floor, position.z);
        }
        if (position.x < surface.min.x || position.x > surface.max.x ||
            position.z < surface.min.z || position.z > surface.max.z)
            return Original(original, "outside the supporting floor");

        var camera = ObjectUtil.GetVirtualCamera();
        if (!camera || !camera.isActiveAndEnabled || !camera.TryGetComponent<Cinemachine.CinemachineConfiner>(out var confiner) ||
            !confiner.isActiveAndEnabled || confiner.m_BoundingVolume is not BoxCollider room ||
            !room || !room.enabled || !room.gameObject.activeInHierarchy || Mathf.Abs(room.transform.right.x) < 0.99999f)
            return Original(original, "no active rectangular camera bounds");

        var bounds = room.bounds;
        // Hologram Park narrows the camera path before the fight, then moves its
        // left edge forward. Let anyone behind that new edge walk back in.
        if (street && (locked || (floor == _streetFloor && position.x < bounds.min.x + 16f / 60f)))
        {
            bounds = surface;
        }
        float edge = side < 0 ? Mathf.Max(surface.min.x, bounds.min.x) : Mathf.Min(surface.max.x, bounds.max.x);
        float allowed = (edge - ObjectUtil.GetCameraX()) * side;
        float visible = View.Width / 120f;
        if (Changed(locked ? "fight" : "supported"))
        {
            Plugin.Info($"Movement can use up to {visible * 60f:F1} pixels per side instead of 212. Camera locked = {locked}. " +
                        $"Current room spans {bounds.min.x * 60f:F1} to {bounds.max.x * 60f:F1} pixels " +
                        $"and floor spans {surface.min.x * 60f:F1} to {surface.max.x * 60f:F1}.");
        }
        return Remember(side, Mathf.Clamp(allowed, original, visible));
    }

    private static Bounds StreetSpan(BoxCollider floor, float z)
    {
        if (_streetFloor == floor && _streetWidth == View.Width) return _streetSpan;
        _streetFloor = floor;
        _streetWidth = View.Width;
        // Brooklyn and the park use overlapping boxes for the same pavement.
        // Check for joins only on landing on a new box.
        var span = floor.bounds;
        const float pixel = 1f / 60f;
        var centre = new Vector3(ObjectUtil.GetCameraX(), span.max.y, z);
        var nearby = Physics.OverlapBox(centre, new Vector3(View.Width / 120f, 2f * pixel, pixel),
            Quaternion.identity, (1 << 8) | 1, QueryTriggerInteraction.Ignore);
        float left = span.min.x, right = span.max.x;
        bool extended;
        do
        {
            extended = false;
            foreach (var other in nearby)
            {
                if (other is not BoxCollider box || box == floor || box.attachedRigidbody ||
                    Mathf.Abs(box.transform.up.y) < 0.99999f || Mathf.Abs(box.transform.right.x) < 0.99999f) continue;
                var part = box.bounds;
                if (part.min.z > z || part.max.z < z || Mathf.Abs(part.max.y - centre.y) > 1.01f * pixel ||
                    part.min.x > right + 0.001f || part.max.x < left - 0.001f ||
                    (part.min.x >= left && part.max.x <= right)) continue;
                left = Mathf.Min(left, part.min.x);
                right = Mathf.Max(right, part.max.x);
                extended = true;
            }
        } while (extended);
        span.SetMinMax(new Vector3(left, span.min.y, span.min.z), new Vector3(right, span.max.y, span.max.z));
        _streetSpan = span;
        return span;
    }

    private static float Remember(int side, float limit)
    {
        if (side < 0)
        {
            _left = limit;
        }
        else
        {
            _right = limit;
        }
        return limit;
    }

    private static bool Changed(string reason)
    {
        var state = (SceneManager.GetActiveScene().handle, View.Width, reason);
        if (_lastMove == state) return false;
        _lastMove = state;
        return true;
    }

    private static float Original(float original, string reason)
    {
        _left = _right = original;
        if (Changed(reason))
        {
            Plugin.Info($"Keeping the 212 pixel movement limit for {reason}.");
        }
        return original;
    }

    // Shots fired back towards the room can start beyond the original camera.
    // Keep the game's vertical and lifetime margins, and leave enemy activation alone.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(PlayerBullet), nameof(PlayerBullet.FixedUpdate))]
    private static IEnumerable<CodeInstruction> Shots(IEnumerable<CodeInstruction> instructions)
    {
        var visible = AccessTools.Method(typeof(ObjectUtil), nameof(ObjectUtil.IsOnscreen),
            new[] { typeof(GameObject), typeof(int), typeof(Camera) });
        var code = instructions.ToList();
        var checks = code.FindAll(i => i.Calls(visible));
        if (checks.Count == 2)
        {
            foreach (var check in checks)
            {
                check.operand = AccessTools.Method(typeof(Movement), nameof(ShotVisible));
            }
        }
        Plugin.Info($"Found {checks.Count} player bullet visibility checks. Extending both checks = {checks.Count == 2}.");
        return code;
    }

    private static bool ShotVisible(GameObject shot, int fuzz, Camera camera)
    {
        if (ObjectUtil.IsOnscreen(shot, fuzz, camera)) return true;
        if (camera || !_walker || _walker.CanLeaveScreen || _walker.CutsceneMode || _walker.HasMotorcycle ||
            Globals.PlayerTwoPresent || (_left <= HalfWidth && _right <= HalfWidth)) return false;
        var centre = ObjectUtil.GetCameraPosition();
        var playerX = _walker.x - centre.x;
        if (Mathf.Abs(playerX) <= HalfWidth - 16f / 60f) return false;
        if (!shot.TryGetComponent<Renderer>(out var renderer)) return false;
        var bounds = renderer.bounds;
        var slack = 2f * fuzz / 60f;
        return bounds.min.x <= centre.x + _right + slack && bounds.max.x >= centre.x - _left - slack &&
               bounds.min.y <= centre.y + 2f + slack && bounds.max.y >= centre.y - 2f - slack;
    }

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(Crosshair), nameof(Crosshair.UpdateLogic))]
    private static IEnumerable<CodeInstruction> Aiming(IEnumerable<CodeInstruction> instructions)
    {
        var code = instructions.ToList();
        var matches = code.FindAll(i => i.opcode == OpCodes.Ldc_R4 && Equals(i.operand, 3.3f));
        if (matches.Count != 1)
        {
            Plugin.Info($"Found {matches.Count} horizontal crosshair limits instead of one. Keeping the original range.");
            return code;
        }
        code.Insert(code.IndexOf(matches[0]) + 1, CodeInstruction.Call(typeof(Movement), nameof(AimLimit)));
        Plugin.Info("Found the 198 pixel horizontal crosshair limit. Keeping the original 14 pixel edge inset.");
        return code;
    }

    private static float AimLimit(float original)
    {
        float limit = original + (View.Width - 424) / 120f;
        var state = (SceneManager.GetActiveScene().handle, View.Width);
        if (_lastAim != state)
        {
            Plugin.Info($"Horizontal aiming changed from {original * 60:F1} to {limit * 60:F1} pixels each side at {View.Width}x{View.Height}.");
            _lastAim = state;
        }
        return limit;
    }
}
