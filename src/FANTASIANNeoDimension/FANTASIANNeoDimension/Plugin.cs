namespace FANTASIANNeoDimension;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.fantasianneodimension.ultrawide";
    private const string PluginName = "FANTASIAN Neo Dimension Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> WiderScenes { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }


    public override void Load()
    {
        Logger = Log;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.RefreshUi();

        WiderScenes = Config.Bind("02. Camera", "Wider Scenes", true, "Shows more of the scene at the sides, as far as the game's picture of it goes, so the edges of the scenery can come into view. Off: the game trims the top and bottom of the picture to fill the screen.");
        Scenes.Enabled = WiderScenes.Value;
        WiderScenes.SettingChanged += (_, _) => Scenes.Enabled = WiderScenes.Value;

        SkipIntro = Config.Bind("03. General", "Skip Intro", true, "Skips the logos when the game starts.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, "Set once the game has been switched to your monitor's resolution. Turn it off to have that done again on the next launch.");


        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }
}
