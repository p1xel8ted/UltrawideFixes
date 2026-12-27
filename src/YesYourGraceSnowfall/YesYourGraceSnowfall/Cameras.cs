using Cinemachine;
using PixelCrushers.DialogueSystem;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Cameras
{
    private static (string State, bool Playing, float Factor, float Aspect) lastState;
    private static int landscape;

    [HarmonyPostfix, HarmonyPatch(typeof(CinemachineBrain), nameof(CinemachineBrain.ProcessActiveCamera))]
    private static void Frame(CinemachineBrain __instance)
    {
        var camera = __instance.OutputCamera;
        if (!camera || camera.orthographic || camera.targetTexture || camera.aspect <= 0 ||
            camera.name != "BackendCamera(Clone)" || __instance.ActiveVirtualCamera == null) return;
        var lens = __instance.CurrentCameraState;
        if ((lens.BlendHint & CameraState.BlendHintValue.NoLens) != 0) return;
        var state = BAN.StateManager.CurrentState?.GetIl2CppType().Name;
        var playing = state is "WeekProgressState" or "ThroneState" &&
                      !DialogueManager.isConversationActive && !__instance.IsBlending;
        var factor = playing ? Plugin.Fov.Value : 1f;
        var original = lens.Lens.FieldOfView;
        var correction = Mathf.Max(1f, 16f / 9f / camera.aspect);
        var angle = 2f * Mathf.Rad2Deg * Mathf.Atan(Mathf.Tan(original * Mathf.Deg2Rad * .5f) * correction);
        if (factor != 1 || correction > 1) { camera.fieldOfView = Mathf.Clamp(angle * factor, 1, 170); }
        var key = (state, playing, factor, camera.aspect);
        if (lastState == key) return;
        lastState = key;
        Plugin.Logger.LogInfo($"Camera in {state}, gameplay {playing}, aspect {camera.aspect}, FOV {original} to {camera.fieldOfView}.");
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
            Plugin.Logger.LogInfo($"Extended {name} by {bounds.size.x} on each side of the menu.");
        }
    }
}
