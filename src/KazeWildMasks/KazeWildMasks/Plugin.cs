namespace KazeWildMasks;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.kazewildmasks.ultrawide";
    private const string PluginName = "Kaze and the Wild Masks Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<string> HudAspect { get; private set; }
    internal static ConfigEntry<bool> SkipSplashScreens { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    private const string Unlimited = "Unlimited";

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
#if DEBUG
        ScreenDump.Start(this);
        var monitorFile = Path.Combine(Paths.BepInExRootPath, "probe-monitor.txt");
        if (File.Exists(monitorFile))
        {
            var size = File.ReadAllText(monitorFile).Trim().Split('x');
            if (size.Length == 2 && int.TryParse(size[0], out var width) && int.TryParse(size[1], out var height) && width > 0 && height > 0)
            {
                Patches.TestMonitorWidth = width;
                Patches.TestMonitorHeight = height;
                Diagnostics.Info($"Testing monitor resolution {width}x{height}.");
            }
        }
#endif

        // The December test build labelled the HUD setting "UI Aspect".
        var migrateHud = File.Exists(Config.ConfigFilePath) && !File.ReadLines(Config.ConfigFilePath)
            .Any(line => line.StartsWith("HUD Aspect =", StringComparison.Ordinal));
        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("Menu width. Auto uses the window width below 32:9 and centres menus at 16:9 on wider screens, including 32:9.", new AcceptableValueList<string>(AvailableUiAspects())));
        HudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("Width of the in-game HUD. Auto keeps counters at the screen edges.", new AcceptableValueList<string>(AvailableUiAspects())));
        if (migrateHud && UiAspect.Value != "Auto")
        {
            HudAspect.Value = UiAspect.Value;
            UiAspect.Value = "Auto";
        }
        UiAspect.SettingChanged += (_, _) => Patches.UiAspectChanged();
        HudAspect.SettingChanged += (_, _) => Patches.UiAspectChanged();
        Patches.UiAspectChanged();

        // The game has its own V-Sync option but holds 60 fps whenever that is off.
        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws while its own V-Sync option is off. Without the fix that is 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipSplashScreens = Config.Bind("02. General", "Skip Splash Screens", true, "Skips the logos when the game starts.");
        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, "Set once the game has been switched to your monitor's resolution. Turn it off to have that done again on the next launch.");

        Diagnostics.Start(this);
        ClassInjector.RegisterTypeInIl2Cpp<Artwork>();
        ClassInjector.RegisterTypeInIl2Cpp<CanvasFit>();
#if PROBE
        Probe.Install(this);
        if (File.Exists(Path.Combine(Paths.BepInExRootPath, "probe-nofix.txt")))
        {
            Harmony.CreateAndPatchAll(typeof(ProbePatches), PluginGuid);
            return;
        }
#endif
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Diagnostics.Info($"{PluginName} is loaded.");
    }

    internal static void ApplyFrameRate()
    {
        var before = Application.targetFrameRate;
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        Diagnostics.Info($"Frame limit changed from {before} to {Application.targetFrameRate}. The game's VSync count is {QualitySettings.vSyncCount} and takes priority when enabled.");
    }
}
