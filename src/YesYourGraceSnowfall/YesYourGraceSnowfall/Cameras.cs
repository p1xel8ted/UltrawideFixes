using static HarmonyLib.HarmonyPatchType;
using Cinemachine;
using PixelCrushers.DialogueSystem;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Cameras
{
    private static (string State, string Shot, bool Playing, float Factor, float Aspect) lastState;
    private static int landscape;
    private static Camera roomCamera;
    private static int roomScene;
    private static Color previousBackground;
    private static bool clearingToBlack;

    internal static void CheckHooks(Ultrawide.HookChecks hooks) =>
        hooks.Check(typeof(CinemachineBrain), nameof(CinemachineBrain.ProcessActiveCamera), Postfix,
            (Action<CinemachineBrain>)Frame, "gameplay framing", typeof(float));

    [HarmonyPostfix, HarmonyPatch(typeof(CinemachineBrain), nameof(CinemachineBrain.ProcessActiveCamera))]
    private static void Frame(CinemachineBrain __instance)
    {
        var camera = __instance.OutputCamera;
        if (!camera || camera.orthographic || camera.targetTexture || camera.aspect <= 0 ||
            camera.name != "BackendCamera(Clone)") return;
        UpdateRoomBackground(camera);
        var active = __instance.ActiveVirtualCamera;
        if (active == null) return;
        var lens = __instance.CurrentCameraState;
        if ((lens.BlendHint & CameraState.BlendHintValue.NoLens) != 0) return;
        var state = BAN.StateManager.CurrentState?.GetIl2CppType().Name;
        // Room scripts switch to other shots without necessarily changing the game state.
        var shot = active.Name;
        var playing = shot is "PlayerCam" or "ThroneCam" && state is "WeekProgressState" or "ThroneState" &&
                      !DialogueManager.isConversationActive && !__instance.IsBlending;
        var factor = playing ? Plugin.Fov.Value : 1f;
        var original = lens.Lens.FieldOfView;
        var correction = Mathf.Max(1f, 16f / 9f / camera.aspect);
        if (factor != 1 || correction > 1)
        {
            var angle = 2f * Mathf.Rad2Deg * Mathf.Atan(Mathf.Tan(original * Mathf.Deg2Rad * .5f) * correction);
            camera.fieldOfView = Mathf.Clamp(angle * factor, 1, 170);
        }
        var key = (state, shot, playing, factor, camera.aspect);
        if (lastState == key) return;
        lastState = key;
        Plugin.Info($"{shot} in {state} at aspect {camera.aspect:F3} uses FOV {original:F2} to {camera.fieldOfView:F2} (gameplay {playing}, multiplier {factor}).");
    }

    private static void UpdateRoomBackground(Camera camera)
    {
        var scene = SceneManager.GetActiveScene();
        if (roomCamera == camera && roomScene == scene.handle) return;

        if (clearingToBlack && roomCamera && roomCamera.clearFlags == CameraClearFlags.SolidColor &&
            roomCamera.backgroundColor == Color.black)
        {
            roomCamera.backgroundColor = previousBackground;
            roomCamera.clearFlags = CameraClearFlags.Skybox;
            Plugin.Info("Restored the gameplay camera skybox after leaving the council room.");
        }
        clearingToBlack = false;
        roomCamera = camera;
        roomScene = scene.handle;

        // Only replace the pink sky seen past the walls. The skybox still lights the room.
        if (scene.name != "CouncilRoom" || camera.clearFlags != CameraClearFlags.Skybox) return;
        previousBackground = camera.backgroundColor;
        camera.backgroundColor = Color.black;
        camera.clearFlags = CameraClearFlags.SolidColor;
        clearingToBlack = true;
        Plugin.Info("Set the council room camera background to black.");
    }

    internal static void ExtendLandscape()
    {
        var clouds = GameObject.Find("Clouds (1)");
        if (!clouds || landscape == clouds.GetInstanceID() || clouds.scene.name != "FrontendScene_GrevnoCastleLandscape") return;
        landscape = clouds.GetInstanceID();
        foreach (var name in new[] { "Clouds (1)", "MountainRange (1)" })
        {
            var source = GameObject.Find(name)?.GetComponent<SpriteRenderer>();
            if (!source || source.gameObject.scene.name != clouds.scene.name) continue;
            var bounds = source.bounds;
            foreach (var sign in new[] { -1, 1 })
            {
                var copy = UnityEngine.Object.Instantiate(source, source.transform.parent);
                copy.flipX = !source.flipX;
                copy.transform.position += bounds.center - copy.bounds.center + Vector3.right * sign * bounds.size.x * .999f;
            }
            Plugin.Info($"Extended {name} by {bounds.size.x} on each side of the menu.");
        }
    }
}
