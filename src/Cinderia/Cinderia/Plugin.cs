namespace Cinderia;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.cinderia.ultrawide";
    private const string PluginName = "Cinderia Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static Plugin Instance { get; private set; }
    internal static ConfigEntry<string> HudAspect { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipNotices { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }

    internal static int MonitorWidth { get; set; }
    internal static int MonitorHeight { get; set; }

    private void Awake()
    {
        Log = Logger;
        Instance = this;
        MonitorWidth = Display.main.systemWidth;
        MonitorHeight = Display.main.systemHeight;

        HudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("How wide the in-game HUD is. Auto spreads it to the edges of the screen. Pick a narrower aspect to keep it closer to the middle.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 100 }));
        HudAspect.SettingChanged += (_, _) => Layout.Refresh();

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide conversations, card picks, minigames and other full-screen panels spread. Smaller menus are always centred. Dimmed backgrounds always cover the whole screen.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 99 }));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        SkipNotices = Config.Bind("02. General", "Skip Start-up Notices", true, new ConfigDescription("Skips the Early Access and translation notices shown every time the game starts. The Early Access button on the main menu still shows the notice.", null, new ConfigurationManagerAttributes { Order = 99 }));

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Set once the game has been switched to your monitor's resolution and saved it.", null, new ConfigurationManagerAttributes { Browsable = false }));

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        MenuBackground.Init();
        Log.LogInfo($"Plugin {PluginName} is loaded! Monitor {MonitorWidth}x{MonitorHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = MonitorWidth / (float)MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }
}
