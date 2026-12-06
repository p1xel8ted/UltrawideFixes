namespace TheMummyDemastered;

internal static class DisplayMetrics
{
    // 16:9, the shape the game was made for.
    internal const float NativeAspect = 16f / 9f;

    internal static float CurrentAspect => Screen.width / (float)Screen.height;
    internal static bool IsWiderThanNative => CurrentAspect > NativeAspect + 0.01f;

    internal static int MonitorWidth => Display.main.systemWidth;
    internal static int MonitorHeight => Display.main.systemHeight;

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }
}
