namespace Haste;

[Harmony]
public static class ScreenResolution
{
    private static readonly List<(int width, int height)> UnlistedSizes = [];

    // The game's resolution menu only lists the monitor's own sizes. When the game is running at any other size
    // the menu shows its top entry instead, and picking that entry does nothing. Add the real size to the list
    // so it can be seen and changed. Sizes added here stay for the session so the menu's entries don't shift.
    // The monitor's own size goes in too if the list is missing it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Zorro.Settings.ResolutionSetting), nameof(Zorro.Settings.ResolutionSetting.GetResolutions))]
    public static void ResolutionSetting_GetResolutions(List<(int width, int height)> __result)
    {
        var native = (Display.main.systemWidth, Display.main.systemHeight);
        if (!__result.Contains(native))
        {
            __result.Add(native);
        }

        var current = (Screen.width, Screen.height);
        if (!__result.Contains(current) && !UnlistedSizes.Contains(current))
        {
            UnlistedSizes.Add(current);
            Plugin.Log.LogInfo($"Game is running at {current.width}x{current.height}, which the resolution menu doesn't list. Added it.");
        }

        foreach (var size in UnlistedSizes.Where(size => !__result.Contains(size)))
        {
            __result.Add(size);
        }
    }

#if DEBUG
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool), typeof(int))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(int))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(RefreshRate))]
    public static void Screen_SetResolution_Prefix(ref int width, ref int height)
    {
        width = 3200;
        height = 900;
    }
#endif
  
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool), typeof(int))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(int))]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(RefreshRate))]
    public static void Screen_SetResolution_Postfix(ref int width, ref int height)
    {
        Patches.UpdateScalers(Plugin.CurrentAspect);
        LayoutController.UpdateControllers();
        HudLayout.Update();
        Plugin.UpdateCameraGateFit();
#if DEBUG
        Screen.fullScreenMode = FullScreenMode.Windowed;
#endif
        
    }
#if DEBUG  
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.fullScreen), MethodType.Setter)]
    public static void Screen_fullScreen_Setter(ref bool value)
    {
        value = false;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.fullScreenMode), MethodType.Setter)]
    public static void Screen_fullScreenMode_Setter(ref FullScreenMode value)
    {
        value = FullScreenMode.Windowed;
    }
#endif
}