namespace RoguePrinceOfPersia;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.rogueprinceofpersia.ultrawide";
    private const string PluginName = "The Rogue Prince of Persia Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    internal static ManualLogSource Logger { get; private set; }
    private static readonly System.Diagnostics.Stopwatch Clock = System.Diagnostics.Stopwatch.StartNew();

    internal static void Info(string message) => Logger.LogInfo($"[{Clock.Elapsed.TotalSeconds:F2}s] {message}");
    internal static void Warn(string message) => Logger.LogWarning($"[{Clock.Elapsed.TotalSeconds:F2}s] {message}");

    private static void LogEnvironment()
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        var exe = new FileInfo(Paths.ExecutablePath);
        var version = System.Diagnostics.FileVersionInfo.GetVersionInfo(exe.FullName);
        var steam = File.Exists(Path.Combine(Paths.GameRootPath, "..", "..", "appmanifest_2717880.acf"));
        Info($"{PluginName} {PluginVersion} ({build}) running on BepInEx {typeof(Paths).Assembly.GetName().Version}.");
        Info($"{exe.Name} {version.FileVersion}, {exe.Length} bytes, last modified {exe.LastWriteTimeUtc:u}, store {(steam ? "Steam" : "unknown")}.");
        Info($"Game {Application.version}, Unity {Application.unityVersion}, build {Application.buildGUID}.");
        Info($"{SystemInfo.operatingSystem}, {SystemInfo.graphicsDeviceName}, {SystemInfo.graphicsDeviceType}.");
        Info($"{Display.displays.Length} displays, primary {Display.main.systemWidth}x{Display.main.systemHeight} at {Screen.currentResolution.refreshRateRatio.value:F2} Hz.");
        foreach (var plugin in IL2CPPChainloader.Instance.Plugins.Values)
        {
            Info($"Loaded plugin {plugin.Metadata.Name} {plugin.Metadata.Version}.");
        }
    }
    internal static ConfigEntry<string> HudAspect { get; private set; }
    internal static ConfigEntry<int> UiScale { get; private set; }
    internal static ConfigEntry<string> LiftGammaGain { get; private set; }
    internal static ConfigEntry<string> ColorCurves { get; private set; }
    internal static ConfigEntry<string> ChannelMixer { get; private set; }
    internal static ConfigEntry<string> ShadowsMidtonesHighlights { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> SkipPressAnyKey { get; private set; }
    internal static ConfigEntry<bool> AutoStartGame { get; private set; }
    internal static ConfigEntry<bool> CleanMenu { get; private set; }
    internal static ConfigEntry<string> Bloom { get; private set; }
    internal static ConfigEntry<string> ChromaticAberration { get; private set; }
    internal static ConfigEntry<string> ColorAdjustments { get; private set; }
    internal static ConfigEntry<string> DepthOfField { get; private set; }
    internal static ConfigEntry<float> DepthOfFieldAperture { get; private set; }
    internal static ConfigEntry<float> DepthOfFieldFocusDistance { get; private set; }
    internal static ConfigEntry<string> FilmGrain { get; private set; }
    internal static ConfigEntry<string> Fog { get; private set; }
    internal static ConfigEntry<string> LightShafts { get; private set; }
    internal static ConfigEntry<string> Outlines { get; private set; }
    internal static ConfigEntry<string> SmokyColor { get; private set; }
    internal static ConfigEntry<string> Vignette { get; private set; }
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
        LogEnvironment();

        var aspects = new AcceptableValueList<string>(AvailableUiAspects());
        HudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("Width of health, currency and other gameplay indicators. Auto uses the screen edges.", aspects));
        UiAspect = Config.Bind("01. Display", "UI Aspect", "16:9", new ConfigDescription("Width of the main menu and button hints. Auto uses the screen edges.", aspects));
        UiScale = Config.Bind("01. Display", "UI Scale", 100, new ConfigDescription("Size of menus and HUD as a percentage of normal.", new AcceptableValueRange<int>(50, 100)));
        HudAspect.SettingChanged += OnUiAspectChanged;
        UiAspect.SettingChanged += OnUiAspectChanged;
        UiScale.SettingChanged += OnUiAspectChanged;

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skips the health warning when the game starts and the Ubisoft and Evil Empire logos after a save is loaded.");
        SkipPressAnyKey = Config.Bind("02. General", "Skip Press Any Key", false, "After you pick a save, goes straight past the \"Press any key\" title to the main menu.");
        AutoStartGame = Config.Bind("02. General", "Auto Start Game", false, "After you pick a save, presses Play on the main menu so you go straight into the game. Use with Skip Press Any Key.");
        CleanMenu = Config.Bind("02. General", "Clean Menu", true, "Hides the social links, news, patch notes and credits buttons on the main menu.");
        CleanMenu.SettingChanged += OnCleanMenuChanged;

        Bloom = BindEffect("Bloom", "The glow around bright lights.");
        ChromaticAberration = BindEffect("Chromatic Aberration", "The coloured fringes towards the edges of the screen.");
        ColorAdjustments = BindEffect("Color Adjustments", "The game's colour grading.");
        DepthOfField = BindEffect("Depth of Field", "Blurs things away from the focus point.");
        DepthOfFieldAperture = Config.Bind("03. Post-Processing", "Depth of Field Aperture", 7.5f, new ConfigDescription("Lower numbers blur more. Only used when Depth of Field is set to On.", new AcceptableValueRange<float>(5.4f, 50f)));
        DepthOfFieldAperture.SettingChanged += OnEffectChanged;
        DepthOfFieldFocusDistance = Config.Bind("03. Post-Processing", "Depth of Field Focus Distance", 40f, new ConfigDescription("How far away things are in focus. Only used when Depth of Field is set to On.", new AcceptableValueRange<float>(40f, 50f)));
        DepthOfFieldFocusDistance.SettingChanged += OnEffectChanged;
        FilmGrain = BindEffect("Film Grain", "The noise laid over the picture.");
        Fog = BindEffect("Fog", "The fog in the levels.");
        LightShafts = BindEffect("Light Shafts", "The beams of light in the levels.");
        Outlines = BindEffect("Outlines", "The outlines around characters and objects.");
        SmokyColor = BindEffect("Smoky Color", "The coloured smoke layered over the levels.");
        Vignette = BindEffect("Vignette", "The darkening towards the edges of the screen.");

        LiftGammaGain = BindEffect("Lift Gamma Gain", "Colour balance and brightness.");
        ColorCurves = BindEffect("Color Curves", "Contrast and colour curves.");
        ChannelMixer = BindEffect("Channel Mixer", "Red, green and blue channel mixing.");
        ShadowsMidtonesHighlights = BindEffect("Shadows Midtones Highlights", "Colour tint across different brightness levels.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<Scene, LoadSceneMode>)Patches.OnSceneLoaded;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

        foreach (var entry in Config)
        {
            Info($"Read {entry.Key.Key} = {entry.Value.BoxedValue}.");
        }
        Config.SettingChanged += LogSetting;
        try
        {
            var harmony = Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
            foreach (var target in harmony.GetPatchedMethods())
            {
                Info($"Patched {target.DeclaringType?.Name}.{target.Name}.");
            }
        }
        catch (Exception error)
        {
            Warn($"Could not apply all patches. {error.GetType().Name}: {error.Message}");
            throw;
        }
    }

    private static void LogSetting(object sender, SettingChangedEventArgs args)
    {
        Info($"Changed {args.ChangedSetting.Definition.Key} to {args.ChangedSetting.BoxedValue}.");
    }

    private ConfigEntry<string> BindEffect(string name, string description)
    {
        var entry = Config.Bind("03. Post-Processing", name, "Game Default",
            new ConfigDescription($"{description} Game Default follows the area. On and Off override it where available.",
                new AcceptableValueList<string>("Game Default", "On", "Off")));
        entry.SettingChanged += OnEffectChanged;
        return entry;
    }

    private static void OnUiAspectChanged(object sender, EventArgs e)
    {
        Patches.RefreshLayout();
    }

    private static void OnCleanMenuChanged(object sender, EventArgs e)
    {
        Patches.ApplyCleanMenu();
    }

    private static void OnEffectChanged(object sender, EventArgs e)
    {
        Patches.ApplyPostProcessing();
    }
}

// Runs the intro skip and keeps the HUD and canvas scaling in step with the window size.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.LateUpdate();
    }
}
