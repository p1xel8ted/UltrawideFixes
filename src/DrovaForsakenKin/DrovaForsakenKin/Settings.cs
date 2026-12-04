namespace DrovaForsakenKin;

// The settings both loaders share. Each loader fills these in from its own settings file.
internal static class Settings
{
    internal static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    internal static string[] AvailableUiAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    internal static Func<string> UiAspect = () => "Auto";
    internal static Func<float> UiScalePercent = () => 100f;
    internal static Func<bool> MainMenuSocials = () => true;
    internal static Func<bool> FeedbackInfo = () => true;

    internal static Action<string> Info = _ => { };
    internal static Action<string> Warn = _ => { };

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }
}
