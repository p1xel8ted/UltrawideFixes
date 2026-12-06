namespace RoguePrinceOfPersia;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.rogueprinceofpersia.ultrawide";
    private const string PluginName = "The Rogue Prince of Persia Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> SkipPressAnyKey { get; private set; }
    internal static ConfigEntry<bool> AutoStartGame { get; private set; }
    internal static ConfigEntry<bool> CleanMenu { get; private set; }
    internal static ConfigEntry<bool> Bloom { get; private set; }
    internal static ConfigEntry<bool> ChromaticAberration { get; private set; }
    internal static ConfigEntry<bool> ColorAdjustments { get; private set; }
    internal static ConfigEntry<bool> DepthOfField { get; private set; }
    internal static ConfigEntry<float> DepthOfFieldAperture { get; private set; }
    internal static ConfigEntry<float> DepthOfFieldFocusDistance { get; private set; }
    internal static ConfigEntry<bool> FilmGrain { get; private set; }
    internal static ConfigEntry<bool> Fog { get; private set; }
    internal static ConfigEntry<bool> LightShafts { get; private set; }
    internal static ConfigEntry<bool> Outlines { get; private set; }
    internal static ConfigEntry<bool> SmokyColor { get; private set; }
    internal static ConfigEntry<bool> Vignette { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How far apart the HUD is spread. Auto puts the health bar, currency and the rest at the screen edges. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += OnUiAspectChanged;

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skips the health warning when the game starts and the Ubisoft and Evil Empire logos after a save is loaded.");
        SkipPressAnyKey = Config.Bind("02. General", "Skip Press Any Key", false, "After you pick a save, goes straight past the \"Press any key\" title to the main menu.");
        AutoStartGame = Config.Bind("02. General", "Auto Start Game", false, "After you pick a save, presses Play on the main menu so you go straight into the game. Use with Skip Press Any Key.");
        CleanMenu = Config.Bind("02. General", "Clean Menu", true, "Hides the social links, news, patch notes and credits buttons on the main menu.");
        CleanMenu.SettingChanged += OnCleanMenuChanged;

        Bloom = BindEffect("Bloom", false, "The glow around bright lights.");
        ChromaticAberration = BindEffect("Chromatic Aberration", false, "The coloured fringes towards the edges of the screen.");
        ColorAdjustments = BindEffect("Color Adjustments", false, "The game's colour grading.");
        DepthOfField = BindEffect("Depth of Field", false, "Blurs things away from the focus point.");
        DepthOfFieldAperture = Config.Bind("03. Post-Processing", "Depth of Field Aperture", 7.5f, new ConfigDescription("Lower numbers blur more. Only used while Depth of Field is on.", new AcceptableValueRange<float>(5.4f, 50f)));
        DepthOfFieldAperture.SettingChanged += OnEffectChanged;
        DepthOfFieldFocusDistance = Config.Bind("03. Post-Processing", "Depth of Field Focus Distance", 40f, new ConfigDescription("How far away things are in focus. Only used while Depth of Field is on.", new AcceptableValueRange<float>(40f, 50f)));
        DepthOfFieldFocusDistance.SettingChanged += OnEffectChanged;
        FilmGrain = BindEffect("Film Grain", false, "The noise laid over the picture.");
        Fog = BindEffect("Fog", true, "The fog in the levels.");
        LightShafts = BindEffect("Light Shafts", true, "The beams of light in the levels.");
        Outlines = BindEffect("Outlines", true, "The outlines around characters and objects.");
        SmokyColor = BindEffect("Smoky Color", true, "The coloured smoke layered over the levels.");
        Vignette = BindEffect("Vignette", false, "The darkening towards the edges of the screen.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<Scene, LoadSceneMode>)Patches.OnSceneLoaded;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

#if DEBUG
        ReadTestOverrides();
        Diagnostics.Bind(Config);
#endif

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private ConfigEntry<bool> BindEffect(string name, bool on, string description)
    {
        var entry = Config.Bind("03. Post-Processing", name, on, description);
        entry.SettingChanged += OnEffectChanged;
        return entry;
    }

    private static void OnUiAspectChanged(object sender, EventArgs e)
    {
        Patches.ApplyUiAspect();
    }

    private static void OnCleanMenuChanged(object sender, EventArgs e)
    {
        Patches.ApplyCleanMenu();
    }

    private static void OnEffectChanged(object sender, EventArgs e)
    {
        Patches.ApplyPostProcessing();
    }

#if DEBUG
    // Test runs: words in BepInEx\uw-autostart.txt such as "monitor 5120x1440", "uiaspect 16:9", "size 3200x900".
    private static void ReadTestOverrides()
    {
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var mode = File.ReadAllText(flag);
        var monitor = System.Text.RegularExpressions.Regex.Match(mode, "monitor ([0-9]+)x([0-9]+)");
        if (monitor.Success)
        {
            Patches.TestWidth = int.Parse(monitor.Groups[1].Value);
            Patches.TestHeight = int.Parse(monitor.Groups[2].Value);
        }

        var ui = System.Text.RegularExpressions.Regex.Match(mode, "uiaspect ([0-9.:]+)");
        if (ui.Success)
        {
            UiAspect.Value = ui.Groups[1].Value;
        }

        // "straight" turns on both start-up shortcuts.
        if (mode.Contains("straight"))
        {
            SkipPressAnyKey.Value = true;
            AutoStartGame.Value = true;
        }

        // A test that sets its own window size must not have the first-run switch undo it.
        if (mode.Contains("size "))
        {
            MonitorResolutionSet.Value = true;
        }
    }
#endif
}

// Runs the intro skip and keeps the HUD and canvas scaling in step with the window size.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.LateUpdate();
#if DEBUG
        Diagnostics.Update();
#endif
    }
}
