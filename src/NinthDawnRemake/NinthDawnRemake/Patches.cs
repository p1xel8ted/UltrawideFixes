namespace NinthDawnRemake;

[HarmonyPatch]
internal static class Patches
{
    private static int? stock;
    private static bool online;
    private static Camera adjusted;
    private static float original, lastWrite;
    private static (int, bool, float, bool) lastMode;

    internal static void CheckHooks(Ultrawide.HookChecks hooks)
    {
        hooks.Check(typeof(cGraphicSettingsManager), nameof(cGraphicSettingsManager.Apply_FromSettingsChanged),
            HarmonyPatchType.Postfix, (Action)GraphicsChanged, "frame limit");
        hooks.Check(typeof(cCamera), nameof(cCamera.LateUpdate), HarmonyPatchType.Prefix,
            (Action<cCamera>)BeforeZoom, "restore game zoom");
        hooks.Check(typeof(cCamera), nameof(cCamera.LateUpdate), HarmonyPatchType.Postfix,
            (Action<cCamera>)AfterZoom, "gameplay field of view");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(cGraphicSettingsManager), nameof(cGraphicSettingsManager.Apply_FromSettingsChanged))]
    private static void GraphicsChanged()
    {
        stock = Application.targetFrameRate;
        ApplyLimit();
    }

    internal static void CheckSession()
    {
        if (!stock.HasValue) return;
        var connected = cNetwork_Manager.IsPlayingOnline();
        if (online == connected) return;
        online = connected;
        ApplyLimit();
    }

    internal static void ApplyLimit()
    {
        if (!stock.HasValue) return;
        var target = online || Plugin.Limit.Value == "Game" ? stock.Value :
            int.TryParse(Plugin.Limit.Value, out var fps) ? fps : -1;
        var prior = Application.targetFrameRate;
        Application.targetFrameRate = target;
        Plugin.Info($"Changed the frame limit from {prior} to {Application.targetFrameRate} (game {stock}, online {online}, VSync {QualitySettings.vSyncCount}).");
    }

    // Zoom_Update interpolates from the camera's previous value. Give it the unscaled
    // value back unless a teleport or another game system has already changed it.
    [HarmonyPrefix, HarmonyPatch(typeof(cCamera), nameof(cCamera.LateUpdate))]
    private static void BeforeZoom(cCamera __instance)
    {
        if (!adjusted || adjusted != __instance.m_Camera) return;
        if (Mathf.Approximately(adjusted.fieldOfView, lastWrite))
        {
            adjusted.fieldOfView = original;
        }
        adjusted = null;
    }

    [HarmonyPostfix, HarmonyPatch(typeof(cCamera), nameof(cCamera.LateUpdate))]
    private static void AfterZoom(cCamera __instance)
    {
        if (!__instance.m_FirstPerson_CanBeUsedInFPMode || !__instance.m_HasFullyInit) return;
        var camera = __instance.m_Camera;
        if (!camera) return;
        var scripted = cSequenceManager.IsActive();
        var scale = scripted ? 1f : Plugin.Fov.Value;
        var mode = (camera.GetInstanceID(), scripted, scale, cFirstPersonMode.IsActive_QUICKER_CheckBoolOnly());
        original = camera.fieldOfView;
        if (scale != 1f)
        {
            camera.fieldOfView = Mathf.Clamp(original * scale, 1f, 179f);
            lastWrite = camera.fieldOfView;
            adjusted = camera;
        }
        if (mode == lastMode) return;
        lastMode = mode;
        Plugin.Info($"Gameplay FOV {original:F2} to {camera.fieldOfView:F2} degrees, first person {mode.Item4}, scripted sequence {scripted}.");
    }
}
