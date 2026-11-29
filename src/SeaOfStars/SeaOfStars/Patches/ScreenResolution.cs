namespace SeaOfStars;

[Harmony]
public static class ScreenResolution
{
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool), typeof(int))]
    public static void Screen_SetResolution_One(ref int width, ref int height, ref bool fullscreen, ref int preferredRefreshRate)
    {
        width = DisplayManager.MainWidth;
        height = DisplayManager.MainHeight;
        if (DisplayManager.UsingTestResolution)
        {
            fullscreen = false;
        }
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(bool))]
    public static void Screen_SetResolution_Two(ref int width, ref int height, ref bool fullscreen)
    {
        width = DisplayManager.MainWidth;
        height = DisplayManager.MainHeight;
        if (DisplayManager.UsingTestResolution)
        {
            fullscreen = false;
        }
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode))]
    public static void Screen_SetResolution_Three(ref int width, ref int height, ref FullScreenMode fullscreenMode)
    {
        width = DisplayManager.MainWidth;
        height = DisplayManager.MainHeight;
        fullscreenMode = DisplayManager.ForcedScreenMode;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(int))]
    public static void Screen_SetResolution_Four(ref int width, ref int height, ref FullScreenMode fullscreenMode, ref int preferredRefreshRate)
    {
        width = DisplayManager.MainWidth;
        height = DisplayManager.MainHeight;
        fullscreenMode = DisplayManager.ForcedScreenMode;
        preferredRefreshRate = DisplayManager.MaxRefresh;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), "set_fullScreenMode")]
    public static void Screen_fullScreenMode_Setter(ref FullScreenMode value)
    {
        value = DisplayManager.ForcedScreenMode;
    }
}