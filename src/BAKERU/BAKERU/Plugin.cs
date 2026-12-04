namespace Bakeru;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.bakeru.ultrawide";
    private const string PluginName = "BAKERU Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<string> MenuAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> UltraGraphics { get; private set; }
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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the in-game HUD is. Auto spreads it across the whole screen. Pick 16:9 to keep it in the middle. Menus have their own setting.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += OnUiAspectChanged;

        // 21:9 where the screen is that wide or wider, since a menu spread right across a very wide screen is hard to use.
        var menuAspects = AvailableUiAspects();
        MenuAspect = Config.Bind("01. Display", "Menu Aspect", menuAspects.Contains("21:9") ? "21:9" : "Auto", new ConfigDescription("How wide the pause menu and the world map menu are. Auto spreads them across the whole screen. Their backgrounds always fill the screen. The title screen's menu is always 16:9.", new AcceptableValueList<string>(menuAspects)));
        MenuAspect.SettingChanged += OnUiAspectChanged;

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skips the company logos when the game starts.");

        UltraGraphics = Config.Bind("03. Ultra Graphics", "Ultra Graphics", false, "Pushes the picture past the game's own top settings: sharper and longer shadows and more lights.");
        UltraGraphics.SettingChanged += (object _, EventArgs _) => Patches.ApplyUltra();

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnUiAspectChanged(object sender, EventArgs e)
    {
        Patches.RefreshUi();
    }
}
