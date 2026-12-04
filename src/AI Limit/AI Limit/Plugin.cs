namespace AILimit;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.ailimit.ultrawide";
    private const string PluginName = "AI Limit Ultra-Wide";
    private const string PluginVersion = "0.1.5";

    internal static ManualLogSource Logger { get; private set; }
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<int> FieldOfView { get; private set; }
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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the HUD is. Auto spreads it across the whole screen. Pick 16:9 to keep it in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));

        FieldOfView = Config.Bind("02. Camera", "Field of View", 0, new ConfigDescription("Widens or narrows the camera's view by a percentage. 0 is the game's own.", new AcceptableValueRange<int>(-25, 75)));
        FieldOfView.SettingChanged += OnFieldOfViewChanged;

        SkipIntro = Config.Bind("03. General", "Skip Intro", true, "Skips the logo screens when the game starts.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        ClassInjector.RegisterTypeInIl2Cpp<UiKeeper>();
        AddComponent<UiKeeper>();

        SceneManager.sceneLoaded += (Action<Scene, LoadSceneMode>)OnSceneLoaded;

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnFieldOfViewChanged(object sender, EventArgs e)
    {
        Patches.ApplyFieldOfView();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Patches.ApplyFieldOfView();
    }
}
