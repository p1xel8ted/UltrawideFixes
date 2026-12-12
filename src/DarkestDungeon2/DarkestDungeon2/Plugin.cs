namespace DarkestDungeon2;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.darkestdungeon2.ultrawide";
    private const string PluginName = "Darkest Dungeon 2 Ultra-Wide";
    private const string PluginVersion = "0.1.4";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static Harmony Harmony { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> FirstLaunchDone { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Patches.MonitorWidth / (float)Patches.MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    private void Awake()
    {
        Log = Logger;
#if DEBUG
        ReadTestMonitor();
#endif

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto",
            new ConfigDescription("How wide the HUD and menus are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle.",
                new AcceptableValueList<string>(AvailableUiAspects()),
                new ConfigurationManagerAttributes { Order = 100 }));

        SkipIntro = Config.Bind("02. General", "Skip Intro", true,
            new ConfigDescription("Skips the intro video, the logo card and the \"press any key\" message when the game starts.", null,
                new ConfigurationManagerAttributes { Order = 100 }));

        FirstLaunchDone = Config.Bind("99. Internal", "First Launch Done", false,
            new ConfigDescription("Set once the game has been switched to your monitor's resolution on the first launch.", null,
                new ConfigurationManagerAttributes { Order = 100, IsAdvanced = true }));

        Harmony = Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Log.LogInfo($"Plugin {PluginName} is loaded! Monitor {Patches.MonitorWidth}x{Patches.MonitorHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

#if DEBUG
    // Test runs can pretend the monitor is another size (BepInEx\uw-autostart.txt holding "monitor 5120x1440").
    private static void ReadTestMonitor()
    {
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var text = File.ReadAllText(flag);
        Patches.UsePhysicsRate = text.Split('\n').Any(l => l.Trim() == "physics");
        if (Patches.UsePhysicsRate)
        {
            Log.LogInfo("Test run: fixing the stagecoach by raising the physics rate instead of drawing it in between.");
        }

        var size = System.Text.RegularExpressions.Regex.Match(text, "monitor ([0-9]+)x([0-9]+)");
        if (!size.Success) return;

        Patches.TestMonitorWidth = int.Parse(size.Groups[1].Value);
        Patches.TestMonitorHeight = int.Parse(size.Groups[2].Value);
        Log.LogInfo($"Test run: pretending the monitor is {Patches.TestMonitorWidth}x{Patches.TestMonitorHeight}");
    }

#endif
}
