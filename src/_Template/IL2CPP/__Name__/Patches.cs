namespace __Name__;

[HarmonyPatch]
public static class Patches
{
    private static readonly Dictionary<int, (CanvasScaler.ScaleMode Scale, CanvasScaler.ScreenMatchMode Mode, float Match)> OriginalSettings = new();

    // Apply the match before Unity calculates the scale, including after a resize.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.Handle))]
    public static void MatchHeight(CanvasScaler __instance)
    {
        var width = Screen.width;
        var height = Screen.height;
        var reference = __instance.referenceResolution;
        if (width <= 0 || height <= 0 || reference.x <= 0f || reference.y <= 0f) return;

        var canvas = __instance.m_Canvas;
        if (width * reference.y <= height * reference.x ||
            !canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace ||
            __instance.uiScaleMode == CanvasScaler.ScaleMode.ConstantPhysicalSize)
        {
            RestoreScaler(__instance);
            return;
        }

        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize &&
            __instance.screenMatchMode == CanvasScaler.ScreenMatchMode.MatchWidthOrHeight &&
            __instance.matchWidthOrHeight == 1f) return;

        // The game can change individual settings while the window is still wide.
        RestoreScaler(__instance);
        if (canvas.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0 ||
            canvas.transform.root.name.StartsWith("UniverseLib", StringComparison.Ordinal)) return;

        OriginalSettings[__instance.GetInstanceID()] = (__instance.uiScaleMode, __instance.screenMatchMode, __instance.matchWidthOrHeight);
        __instance.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        __instance.matchWidthOrHeight = 1f;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnDisable))]
    public static void RestoreScaler(CanvasScaler __instance)
    {
        if (!OriginalSettings.Remove(__instance.GetInstanceID(), out var original)) return;

        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize)
        {
            __instance.uiScaleMode = original.Scale;
        }
        if (__instance.screenMatchMode == CanvasScaler.ScreenMatchMode.MatchWidthOrHeight)
        {
            __instance.screenMatchMode = original.Mode;
        }
        if (__instance.matchWidthOrHeight == 1f)
        {
            __instance.matchWidthOrHeight = original.Match;
        }
    }
}
