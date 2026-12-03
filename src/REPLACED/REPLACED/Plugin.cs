namespace REPLACED;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.replaced.ultrawide";
    private const string PluginName = "REPLACED Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    internal const float FovStep = 0.02f;

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<float> FovMultiplier { get; private set; }
    internal static ConfigEntry<KeyCode> FovIncreaseKey { get; private set; }
    internal static ConfigEntry<KeyCode> FovDecreaseKey { get; private set; }
    internal static ConfigEntry<KeyCode> FovResetKey { get; private set; }
    internal static ConfigEntry<bool> ReducePopIn { get; private set; }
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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the in-game HUD is. Auto uses the whole screen. Pick 16:9 to keep it in the middle. Menus always stay in the middle.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (object _, EventArgs _) => Patches.RefreshHud();
        ReducePopIn = Config.Bind("01. Display", "Reduce Pop-In", true, "On screens wider than 21:9, loads scenery further ahead, which may stop it appearing at the edges as you walk. Takes effect the next time a level loads.");

        FovMultiplier = Config.Bind("02. Camera", "Field of View", 1f, new ConfigDescription("Multiplies the camera's field of view. 1 is the game's own. Lower zooms in, higher zooms out. Handy on very wide screens, where the view gets very wide.", new AcceptableValueRange<float>(0.3f, 1.5f)));
        FovIncreaseKey = Config.Bind("02. Camera", "Field of View Increase Key", KeyCode.PageUp, "Widens the field of view a little each press.");
        FovDecreaseKey = Config.Bind("02. Camera", "Field of View Decrease Key", KeyCode.PageDown, "Narrows the field of view a little each press.");
        FovResetKey = Config.Bind("02. Camera", "Field of View Reset Key", KeyCode.Home, "Puts the field of view back to the game's own.");

        SkipIntro = Config.Bind("03. General", "Skip Intro", true, "Skips the health and save notices when the game starts. The licence agreement still shows when the game needs it accepted.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;

#if DEBUG
        ReadTestOverrides();
#endif

        Il2CppInterop.Runtime.Injection.ClassInjector.RegisterTypeInIl2Cpp<ScreenWatcher>();
        AddComponent<ScreenWatcher>();

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}.");
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Patches.UseMonitorResolution();
        Patches.SetGateFit();
    }

#if DEBUG
    // Test runs: words in BepInEx\uw-autostart.txt such as "monitor 3000x1200", "uiaspect 16:9".
    private static void ReadTestOverrides()
    {
        var flag = System.IO.Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!System.IO.File.Exists(flag)) return;

        var mode = System.IO.File.ReadAllText(flag);
        var monitor = System.Text.RegularExpressions.Regex.Match(mode, "monitor ([0-9]+)x([0-9]+)");
        if (monitor.Success)
        {
            Patches.TestWidth = int.Parse(monitor.Groups[1].Value);
            Patches.TestHeight = int.Parse(monitor.Groups[2].Value);
        }

        var ui = System.Text.RegularExpressions.Regex.Match(mode, "uiaspect ([A-Za-z0-9.:]+)");
        if (ui.Success)
        {
            UiAspect.Value = ui.Groups[1].Value;
        }

        var size = System.Text.RegularExpressions.Regex.Match(mode, "size ([0-9]+)x([0-9]+)");
        if (size.Success)
        {
            Patches.TestWindowWidth = int.Parse(size.Groups[1].Value);
            Patches.TestWindowHeight = int.Parse(size.Groups[2].Value);
            Screen.SetResolution(Patches.TestWindowWidth, Patches.TestWindowHeight, FullScreenMode.Windowed);
            Logger.LogInfo($"Test build: window held at {Patches.TestWindowWidth}x{Patches.TestWindowHeight}.");
        }

        // A test that sets its own window size must not have the first-run switch undo it.
        if (mode.Contains("size "))
        {
            MonitorResolutionSet.Value = true;
        }
    }
#endif
}
