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
#endif

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the HUD is spread during levels. Auto puts it at the edges of the screen. Menus always stay in the middle.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.UiAspectChanged();
        Patches.UiAspectChanged();

        // The game has its own V-Sync option but holds 60 fps whenever that is off.
        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws while its own V-Sync option is off. Without the fix that is 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipSplashScreens = Config.Bind("02. General", "Skip Splash Screens", true, "Skips the logos when the game starts.");
        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, "Set once the game has been switched to your monitor's resolution. Turn it off to have that done again on the next launch.");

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
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    internal static void ApplyFrameRate()
    {
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
    }
}
