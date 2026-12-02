namespace NIMRODS;

[Harmony]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    private static AspectRatioFitter _hudHolder;
    private static bool _watchingResolution;

    // The game keeps the HUD in a 16:9 box in the middle of the screen. Holder is that box.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIPlayerHUDDisplay), nameof(UIPlayerHUDDisplay.Start))]
    public static void UIPlayerHUDDisplay_Start(UIPlayerHUDDisplay __instance)
    {
        var holder = __instance.transform.Find("PlayerCanvas/Holder");
        _hudHolder = holder ? holder.GetComponent<AspectRatioFitter>() : null;
        if (!_hudHolder)
        {
            Plugin.Logger.LogWarning("PlayerCanvas/Holder has no aspect fitter, the HUD layout may have changed.");
            return;
        }

        if (!_watchingResolution)
        {
            // The game raises this when the window size changes.
            ScreenResolutionManager.OnScreenResolutionUpdate = Il2CppSystem.Delegate.Combine(ScreenResolutionManager.OnScreenResolutionUpdate, (Il2CppSystem.Action)UpdateHudWidth).Cast<Il2CppSystem.Action>();
            _watchingResolution = true;
        }

        UpdateHudWidth();
    }

    internal static void UpdateHudWidth()
    {
        if (!_hudHolder) return;

        _hudHolder.aspectRatio = HudAspect();
        Plugin.Logger.LogInfo($"HUD aspect set to {_hudHolder.aspectRatio:F3}.");
    }

    private static float HudAspect()
    {
        var screen = Screen.width / (float)Screen.height;
        if (screen <= NativeAspect) return NativeAspect;

        if (Plugin.HudAspect.Value == "Auto") return screen;

        return Mathf.Min(AspectOf(Plugin.HudAspect.Value), screen);
    }

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }
}
