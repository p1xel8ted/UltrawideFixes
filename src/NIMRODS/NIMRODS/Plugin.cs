namespace NIMRODS;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.nimrods.ultrawide";
    private const string PluginName = "NIMRODS Ultra-Wide";
    private const string PluginVersion = "0.1.3";

#if DEBUG
    private const int TestWidth = 3200;
    private const int TestHeight = 600;
#endif

    private static readonly string[] HudAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> HudAspect { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableHudAspects()
    {
#if DEBUG
        const float displayAspect = TestWidth / (float)TestHeight;
#else
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
#endif
        return new[] { "Auto" }.Concat(HudAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    public override void Load()
    {
        Logger = Log;

        HudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("How wide the in-game HUD is. The game keeps it at 16:9 in the middle of the screen. Auto spreads it across the whole screen.", new AcceptableValueList<string>(AvailableHudAspects())));
        HudAspect.SettingChanged += (_, _) => Patches.UpdateHudWidth();

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}, HUD aspects offered: {string.Join(", ", AvailableHudAspects())}");

#if DEBUG
        Screen.SetResolution(TestWidth, TestHeight, FullScreenMode.Windowed);
#endif
    }
}
