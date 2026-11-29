// DisplayManager.cs

namespace SeaOfStars.Managers;

public static class DisplayManager
{
    internal const float NativeAspectRatio = 16f / 9f; // 1.77777777778
    private static int _mainWidth;
    private static int _mainHeight;
    private static int _maxRefresh;

    private static int NativeWidth => Mathf.RoundToInt(MainHeight * NativeAspectRatio); // 2560
    internal static float PositiveScaleFactor => MainWidth / (float)NativeWidth; // 1.34375

    public static float MainAspectRatio => MainWidth / (float)MainHeight; // 2.38888888889
    public static float BlackBarSize => (MainWidth - NativeWidth) / 2f; //3440 - 2560 = 440
    internal static int MainWidth => _mainWidth;
    internal static int MainHeight => _mainHeight;
    internal static int MaxRefresh => _maxRefresh;
    internal static bool IsUltrawide => MainAspectRatio > NativeAspectRatio;

    // Screens taller than 16:9, like 16:10. These show more of the world above and below instead of bars.
    internal static bool IsTall => MainAspectRatio < NativeAspectRatio - 0.01f;
    internal static float VerticalScaleFactor => NativeAspectRatio / MainAspectRatio; // 1.111 at 16:10

#if DEBUG
    // Debug builds only: run in a window at this size to test other aspect ratios on any monitor.
    // Use whole multiples of the game's 640x360 or it gets boxed. 0x0 = use the real monitor.
    // 16:10 1920x1200, 32:9 2560x720 or 3200x900, 48:9 1920x360 or 3200x600 (the 3200 sizes need Pixel Perfect off in-game).
    private static readonly (int Width, int Height) TestResolution = (0, 0);
#else
    private static readonly (int Width, int Height) TestResolution = (0, 0);
#endif

    internal static bool UsingTestResolution => TestResolution.Width > 0;

    internal static FullScreenMode ForcedScreenMode => UsingTestResolution ? FullScreenMode.Windowed : FullScreenMode.FullScreenWindow;

    internal static void RefreshDisplayInfo()
    {
        if (UsingTestResolution)
        {
            _mainWidth = TestResolution.Width;
            _mainHeight = TestResolution.Height;
        }
        else
        {
            _mainWidth = Display.main.systemWidth;
            _mainHeight = Display.main.systemHeight;
        }

        var maxRefresh = 60;
        var resolutions = Screen.resolutions;
        for (var i = 0; i < resolutions.Length; i++)
        {
            if (resolutions[i].refreshRate > maxRefresh)
            {
                maxRefresh = resolutions[i].refreshRate;
            }
        }

        _maxRefresh = maxRefresh;
    }

    internal static void UpdateDisplay()
    {
        var targetWidth = MainWidth;
        var targetHeight = MainHeight;
        if (Screen.width != targetWidth || Screen.height != targetHeight || Screen.fullScreenMode != ForcedScreenMode)
        {
            Screen.SetResolution(targetWidth, targetHeight, ForcedScreenMode, MaxRefresh);
            Plugin.Logger.LogInfo($"Resolution updated: {targetWidth}x{targetHeight}@{MaxRefresh}Hz");
        }

        if (UniverseLibPatches.IsAnyUIShowing())
        {
            SoSuiManager.HandleOverlayUI(false);
            SoSuiManager.HandleOverlayUI(true);
        }
    }
}
