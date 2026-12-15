namespace SonicSuperstars;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.sonicsuperstars.ultrawide";
    private const string PluginName = "Sonic Superstars Ultra-Wide";
    private const string PluginVersion = "0.2.0";

    internal static ManualLogSource Logger { get; private set; }

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }

    public override void Load()
    {
        Logger = Log;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the HUD and menus are. Auto spreads them to the edges of the screen. Pick a narrower aspect to keep them closer to the middle. Changes straight away.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.LayOutHud();

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skip the logos and the opening movie when the game starts.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

#if DEBUG
        Diagnostics.AddLevelSelect(Config);
        Diagnostics.ReadTestValues();
#endif

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded! UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        if (parts.Length == 2 && float.TryParse(parts[0], NumberStyles.Float, CultureInfo.InvariantCulture, out var width) && float.TryParse(parts[1], NumberStyles.Float, CultureInfo.InvariantCulture, out var height) && height > 0f)
        {
            return width / height;
        }

        return Patches.NativeAspect;
    }
}
