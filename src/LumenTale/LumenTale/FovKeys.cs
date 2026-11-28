using UnityEngine.InputSystem;

namespace LumenTale;

// Applies the Field of View setting and lets players change it with keys, since ConfigManager crashes this game.
// Also drives the start-up save warning skip, which needs checking every frame.
public class FovKeys : MonoBehaviour
{
    private const float Step = 0.05f;
    private const float Min = 0.5f;
    private const float Max = 2f;

    // The game's own FOV for each virtual camera, and the value we last set on it.
    private static readonly Dictionary<int, (float gameFov, float ourFov)> LensFovs = new();

    public FovKeys(IntPtr ptr) : base(ptr)
    {
    }

    private void Update()
    {
        HandleKeys();
        ApplyFov();
        SaveWarningSkip.Tick();
    }

    private static void HandleKeys()
    {
        var keyboard = Keyboard.current;
        if (keyboard == null) return;

        if (keyboard[Plugin.FovIncreaseKey.Value].wasPressedThisFrame)
        {
            SetFov(Plugin.FieldOfView.Value + Step);
        }
        else if (keyboard[Plugin.FovDecreaseKey.Value].wasPressedThisFrame)
        {
            SetFov(Plugin.FieldOfView.Value - Step);
        }
        else if (keyboard[Plugin.FovResetKey.Value].wasPressedThisFrame)
        {
            SetFov(1f);
        }
    }

    // Scale the active Cinemachine camera's lens. If its FOV still matches what we set last time the game
    // hasn't changed it, so keep using the game's old value instead of multiplying again.
    private static void ApplyFov()
    {
        var renderCamera = RenderCamera.Instance;
        if (!renderCamera || !renderCamera.Brain) return;

        var vcam = FindLiveVirtualCamera(renderCamera.Brain.ActiveVirtualCamera);
        if (vcam == null) return;

        var lens = vcam.m_Lens;
        if (lens.Orthographic) return;

        var id = vcam.GetInstanceID();
        var current = lens.FieldOfView;
        var gameFov = LensFovs.TryGetValue(id, out var last) && Mathf.Approximately(current, last.ourFov) ? last.gameFov : current;
        var ourFov = gameFov * Plugin.FieldOfView.Value;
        if (Mathf.Approximately(current, ourFov)) return;

        lens.FieldOfView = ourFov;
        vcam.m_Lens = lens;
        LensFovs[id] = (gameFov, ourFov);
    }

    // The player camera is a state-driven camera that hands over to child cameras, so follow it down to the one in use.
    private static CinemachineVirtualCamera FindLiveVirtualCamera(ICinemachineCamera camera)
    {
        for (var depth = 0; camera != null && depth < 5; depth++)
        {
            var vcam = camera.TryCast<CinemachineVirtualCamera>();
            if (vcam != null) return vcam;

            var stateDriven = camera.TryCast<CinemachineStateDrivenCamera>();
            if (stateDriven != null)
            {
                camera = stateDriven.LiveChild;
                continue;
            }

            var clearShot = camera.TryCast<CinemachineClearShot>();
            camera = clearShot?.LiveChild;
        }

        return null;
    }

    private static void SetFov(float value)
    {
        // Round to the step so repeated presses don't drift.
        Plugin.FieldOfView.Value = Mathf.Clamp(Mathf.Round(value / Step) * Step, Min, Max);
        Plugin.Logger.LogInfo($"Field of View set to {Plugin.FieldOfView.Value:F2}");
    }
}
