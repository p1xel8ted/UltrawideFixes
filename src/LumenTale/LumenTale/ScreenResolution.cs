namespace LumenTale;

// The game keeps asking for 3840x2160 exclusive fullscreen whatever the settings say.
// Swap that for the display's own resolution in borderless fullscreen.
[Harmony]
public static class ScreenResolution
{
    // The other SetResolution overloads all end up here, and so do the game's own calls.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(RefreshRate))]
    public static void Screen_SetResolution(ref int width, ref int height, ref FullScreenMode fullscreenMode)
    {
        width = DisplayMetrics.MainWidth;
        height = DisplayMetrics.MainHeight;
        if (fullscreenMode == FullScreenMode.ExclusiveFullScreen)
        {
            fullscreenMode = FullScreenMode.FullScreenWindow;
        }
    }
}
