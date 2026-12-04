using System.Runtime.InteropServices;

namespace LastCloudia;

public class BattleCameraFieldOfViewEnforcer : MonoBehaviour
{
    private Camera _camera;

    private void Start()
    {
        _camera = GetComponent<Camera>();
    }

    private void LateUpdate()
    {
        _camera.fieldOfView = Plugin.BattleFieldOfView.Value;
    }
}

public class CutsceneCameraFieldOfViewEnforcer : MonoBehaviour
{
    private Camera _camera;

    private void Start()
    {
        _camera = GetComponent<Camera>();
    }

    private void LateUpdate()
    {
        _camera.fieldOfView = Plugin.CutsceneFieldOfView.Value;
    }
}

public class BgMaskScaler : MonoBehaviour
{
    private void Start()
    {
        transform.localScale = new Vector3(Plugin.PositiveScaleFactor * 2f, Plugin.PositiveScaleFactor * 2f, 1f);
    }

    private void OnEnable()
    {
        transform.localScale = new Vector3(Plugin.PositiveScaleFactor * 2f, Plugin.PositiveScaleFactor * 2f, 1f);
    }
}

public class CameraEffectRootScaler : MonoBehaviour
{
    private void Start()
    {
        transform.localScale = new Vector3(Plugin.PositiveScaleFactor * 2f, 1f, 1);
    }

    private void OnEnable()
    {
        transform.localScale = new Vector3(Plugin.PositiveScaleFactor * 2f, 1f, 1);
    }
}

// Right click as a back button, and the speed-up keys.
public class Hotkeys : MonoBehaviour
{
    [DllImport("user32.dll")]
    private static extern void keybd_event(byte bVk, byte bScan, int dwFlags, int dwExtraInfo);

    private const int KeyUp = 0x0002;
    private const byte Escape = 0x1B;

    private bool _customTimeScale;
    private float _timeScale;

    private void Update()
    {
        if (Plugin.SpeedIncrease.Value)
        {
            HandleTimeScaleKey(KeyCode.Alpha1, 1f, false);
            HandleTimeScaleKey(KeyCode.Alpha2, 5f, true);
            HandleTimeScaleKey(KeyCode.Alpha3, 10f, true);
            HandleTimeScaleKey(KeyCode.Alpha4, 15f, true);
            HandleTimeScaleKey(KeyCode.Alpha5, 20f, true);
            if (_customTimeScale)
            {
                Time.timeScale = _timeScale;
            }
        }

        if (Input.GetMouseButtonDown(1))
        {
            this.StartCoroutine(GoBack());
        }
    }

    private static void PressEscape()
    {
        keybd_event(Escape, 0, 0, 0);
        keybd_event(Escape, 0, KeyUp, 0);
    }

    private IEnumerator GoBack()
    {
        Time.timeScale = 1;
        yield return new WaitForSecondsRealtime(0.25f);

        if (Plugin.RightClickModeOption.Value == Plugin.RightClickMode.Native)
        {
            PressEscape();
        }
        else
        {
            var home = Resources.FindObjectsOfTypeAll(Il2CppType.Of<UIFooterButton>()).Select(o => o.TryCast<UIFooterButton>()).FirstOrDefault(b => b && b.name.Equals("HomeButton"));
            if (CommonUIManager.instance.GetBackButtonActive())
            {
                CommonUIManager.instance.OnClickBackButton();
            }
            else if (home && home.gameObject.activeSelf)
            {
                CommonUIManager.instance.OnClickHomeButton();
            }
            else if (Plugin.UseESCBackup.Value)
            {
                PressEscape();
            }
        }

        yield return new WaitForSecondsRealtime(0.25f);
        if (_customTimeScale)
        {
            Time.timeScale = _timeScale;
        }
    }

    private void HandleTimeScaleKey(KeyCode key, float scale, bool isCustom)
    {
        if (!Input.GetKeyDown(key)) return;

        _customTimeScale = isCustom;
        _timeScale = scale;
        if (!isCustom)
        {
            Time.timeScale = scale;
        }
    }
}
