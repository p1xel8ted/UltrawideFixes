namespace TouhouBloomingSoul;

internal static class DisplayMetrics
{
#if DEBUG
    internal const int MainWidth = 3200;
    internal const int MainHeight = 600;
#else
    internal static readonly int MainWidth = Display.main.systemWidth;
    internal static readonly int MainHeight = Display.main.systemHeight;
#endif

    internal static readonly float MainAspect = MainWidth / (float)MainHeight;

    // internal static readonly int BaselineWidth = Mathf.RoundToInt(MainHeight * (16f / 9f));

    internal static readonly int MaxRefresh = Screen.resolutions.ToList().Max(a => a.refreshRate);
}
