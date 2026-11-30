using System.Linq;

namespace TheMummyDemastered;

// Display info, read once on first use. Used wherever a patch needs the player's actual screen
// size or aspect (resolution list, aspect fitters, etc.).
internal static class DisplayMetrics
{
    // internal static readonly int NativeSystemWidth = Display.main.systemWidth;
    // internal static readonly int NativeSystemHeight = Display.main.systemHeight;
    // internal static readonly float NativeSystemAspect = NativeSystemWidth / (float)NativeSystemHeight;

    internal static int CurrentWidth => Screen.width;
    internal static int CurrentHeight => Screen.height;

    internal static float CurrentAspect => Screen.width / (float)Screen.height;

    // 16:9, used where we want to keep something at the game's intended aspect (e.g. main menu).
    internal const float NativeAspect = 16f / 9f;

    internal static readonly float PositiveScaleFactor = CurrentAspect / NativeAspect;
    internal static bool IsWiderThanNative => CurrentAspect > NativeAspect;

    // Highest refresh rate the display reports. Used when we add the player's native resolution
    // to the in-game list.
    public static readonly int MaxRefreshRate = Screen.resolutions.Max(r => r.refreshRate);
}