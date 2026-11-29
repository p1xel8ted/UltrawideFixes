using LDtkUnity;
using TBS.Base;

namespace TouhouBloomingSoul;

using Cinemachine;
using DEYU.AdpUISystem.Managers;
using TBS.Core;

[Harmony]
public static class Patches
{
    private const string UnityExplorerMarker = "Sinai";
    private const float NativeAspect = 16f / 9f;

    // Exclusive fullscreen at non-16:9 sizes doesn't take in this game, so we always pick borderless windowed.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(int))]
    public static void Screen_SetResolution_Fsm(ref int width, ref int height, ref FullScreenMode fullscreenMode)
    {
        width = DisplayMetrics.MainWidth;
        height = DisplayMetrics.MainHeight;
        fullscreenMode = FullScreenMode.FullScreenWindow;
        Plugin.Logger.LogInfo($"[Screen.SetResolution] Forced to {width}x{height} {fullscreenMode}.");
    }

    // Four black edges under RootCanvas/EdgeMask fake a 16:9 viewport on top of the wider render.
    // No script references them, so we walk the panel manager's transform to find the group.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AdpUIPanelManager), nameof(AdpUIPanelManager.Awake))]
    public static void AdpUIPanelManager_Awake(AdpUIPanelManager __instance)
    {
        var edgeMask = __instance.transform.Find("RootCanvas/EdgeMask");
        if (!edgeMask)
        {
            Plugin.Logger.LogWarning("[EdgeMask] RootCanvas/EdgeMask not found, canvas hierarchy may have changed.");
            return;
        }

        edgeMask.gameObject.SetActive(false);
        Plugin.Logger.LogInfo($"[EdgeMask] Disabled {edgeMask.gameObject.GetPath()}.");
    }

    // Match height keeps the HUD at its 16:9 size on ultrawide instead of growing with screen width.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;
        if (__instance.name.IndexOf(UnityExplorerMarker, StringComparison.OrdinalIgnoreCase) >= 0) return;
        if (__instance.screenMatchMode == CanvasScaler.ScreenMatchMode.MatchWidthOrHeight && Mathf.Approximately(__instance.matchWidthOrHeight, 1f)) return;

        __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        __instance.matchWidthOrHeight = 1f;
    }

    // Game caps frames at 60 with vsync off. Bump anything below monitor refresh up to it.
    // -1 stays as-is so the Unlimited option still works. Vsync ignores the value anyway.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Application), "set_targetFrameRate")]
    public static void Application_SetTargetFrameRate(ref int value)
    {
        if (QualitySettings.vSyncCount > 0) return;
        if (value <= 0) return;
        if (value >= DisplayMetrics.MaxRefresh) return;
        value = DisplayMetrics.MaxRefresh;
    }

    // SmartUpdate latches the camera to the player rigidbody's update phase. At higher framerates
    // that means the camera only moves on physics ticks while the player draws every frame, which
    // looks like stutter. Pin both to LateUpdate so the camera moves once per render frame.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CinemachineBrain), nameof(CinemachineBrain.OnEnable))]
    public static void CinemachineBrain_OnEnable(CinemachineBrain __instance)
    {
        if (__instance.m_UpdateMethod != CinemachineBrain.UpdateMethod.LateUpdate)
        {
            __instance.m_UpdateMethod = CinemachineBrain.UpdateMethod.LateUpdate;
            Plugin.Logger.LogInfo("[CinemachineBrain] Set update method to LateUpdate.");
        }

        if (__instance.m_BlendUpdateMethod != CinemachineBrain.BrainUpdateMethod.LateUpdate)
        {
            __instance.m_BlendUpdateMethod = CinemachineBrain.BrainUpdateMethod.LateUpdate;
            Plugin.Logger.LogInfo("[CinemachineBrain] Set blend update method to LateUpdate.");
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CustomCameraTargetGroup), nameof(CustomCameraTargetGroup.DoUpdate))]
    public static void CustomCameraTargetGroup_DoUpdate(CustomCameraTargetGroup __instance)
    {
        if (__instance._updateMethod != CustomCameraTargetGroup.UpdateMethod.LateUpdate)
        {
            __instance._updateMethod = CustomCameraTargetGroup.UpdateMethod.LateUpdate;
            Plugin.Logger.LogInfo("[CustomCameraTargetGroup] Set update method to LateUpdate.");
        }
    }

    // Player rigidbody comes back as Interpolation.None every time it's activated. Set it back here.
    [HarmonyPostfix]
    // The other ActivatePlayer overloads all call this one.
    [HarmonyPatch(typeof(PlayerManager), nameof(PlayerManager.ActivatePlayer), typeof(Vector3))]
    public static void PlayerManager_ActivatePlayer(PlayerManager __instance)
    {
        if (!__instance._playerFSM) return;
        var rb = __instance._playerFSM.GetComponent<Rigidbody2D>();
        if (!rb) return;

        rb.interpolation = RigidbodyInterpolation2D.Interpolate;
        Plugin.Logger.LogInfo($"[Rigidbody2D] Set interpolation on player '{__instance.CurrentCharacter}'.");
    }

    // The game treats a 16:9 box around the camera as "on screen". Bosses look for the player in it
    // and some skills hit everything in it, so widen it to the real screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.GetMainCamRect))]
    public static void CameraController_GetMainCamRect(ref Rect __result)
    {
        if (DisplayMetrics.MainAspect <= NativeAspect) return;

        var width = __result.height * DisplayMetrics.MainAspect;
        __result = new Rect(__result.center.x - width / 2f, __result.y, width, __result.height);
    }

    // Same 16:9 box, worked out separately. Treasure chests use it to show up on the map once seen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.CameraRectContains))]
    public static void CameraController_CameraRectContains(CameraController __instance, Vector3 position, ref bool __result)
    {
        if (__result) return;
        if (DisplayMetrics.MainAspect <= NativeAspect) return;

        var rect = __instance.GetMainCamRect();
        __result = position.x >= rect.xMin && position.x <= rect.xMax && position.y >= rect.yMin && position.y <= rect.yMax;
    }

    // Enemies wake up and go back to sleep at set distances from the camera, sized for 16:9.
    // Stretch the sideways distances so enemies at the edges of a wider screen aren't left asleep.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraController), nameof(CameraController.Awake))]
    public static void CameraController_Awake(CameraController __instance)
    {
        if (DisplayMetrics.MainAspect <= NativeAspect) return;

        var scale = DisplayMetrics.MainAspect / NativeAspect;
        var active = __instance._activeField;
        var disable = __instance._disableField;
        active.x *= scale;
        disable.x *= scale;
        __instance._activeField = active;
        __instance._disableField = disable;
        Plugin.Logger.LogInfo($"[CameraController] Enemy wake distance {active.x:F1}, sleep distance {disable.x:F1}.");
    }
}
