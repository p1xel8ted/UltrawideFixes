namespace LifeIsStrangeBTSR;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.lifeisstrangebtsrm.ultrawide";
    private const string PluginName = "Life is Strange: Before the Storm Remastered Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<int> FieldOfView { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> Vignette { get; private set; }
    internal static ConfigEntry<bool> Chromatic { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }
    internal static ConfigEntry<bool> UltraGraphics { get; private set; }
    private static ConfigEntry<bool> AnisotropicFiltering { get; set; }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];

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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle.", new AcceptableValueList<string>(AvailableUiAspects())));

        // The game's "Frame Rate Limit" row is really VSync on or off, it has no frame limit, and it
        // turns VSync back on whenever Detail mode changes. Both are settings here and that row is hidden.
        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString());

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing and gives the smoothest motion. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        VSync.SettingChanged += OnFrameRateChanged;

        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += OnFrameRateChanged;

        FieldOfView = Config.Bind("02. Camera", "Field of View", 0, new ConfigDescription("Widens or narrows the camera's view by a percentage. 0 is the game's own.", new AcceptableValueRange<int>(-75, 200)));
        FieldOfView.SettingChanged += OnFieldOfViewChanged;

        AnisotropicFiltering = Config.Bind("03. Quality", "Anisotropic Filtering", true, "Keeps textures sharp at steep angles.");
        AnisotropicFiltering.SettingChanged += OnAnisotropicChanged;

        Vignette = Config.Bind("04. Post Processing", "Vignette", false, "Darkens the corners of the picture, as the game does by default.");
        Vignette.SettingChanged += OnPostProcessingChanged;

        Chromatic = Config.Bind("04. Post Processing", "Chromatic Aberration", false, "Colour fringing towards the edges of the picture, as the game does by default.");
        Chromatic.SettingChanged += OnPostProcessingChanged;

        SkipIntro = Config.Bind("05. General", "Skip Intro", true, "Skips the logos when the game starts.");

        UltraGraphics = Config.Bind("06. Ultra Graphics", "Ultra Graphics", false, "Runs the game on its own top quality whatever its menu says, then goes further: sharper sun shadows, shadows drawn further away and more detail at a distance.");
        UltraGraphics.SettingChanged += OnUltraChanged;

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        ApplyAnisotropic();
        ApplyFrameRate();
        Patches.ApplyPostProcessing();
        Patches.RefreshFieldOfView();
        Ultra.ApplyQuality();
    }

    private static void OnUltraChanged(object sender, EventArgs e)
    {
        Ultra.ApplyQuality();
    }

    private static void OnFieldOfViewChanged(object sender, EventArgs e)
    {
        Patches.RefreshFieldOfView();
    }

    private static void OnAnisotropicChanged(object sender, EventArgs e)
    {
        ApplyAnisotropic();
    }

    private static void OnPostProcessingChanged(object sender, EventArgs e)
    {
        Patches.ApplyPostProcessing();
    }

    internal static void ApplyAnisotropic()
    {
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.Value ? UnityEngine.AnisotropicFiltering.ForceEnable : UnityEngine.AnisotropicFiltering.Disable;
    }

    private static void OnFrameRateChanged(object sender, EventArgs e)
    {
        ApplyFrameRate();
    }

    // The engine ignores the frame limit while VSync is on, so only one of the two is ever in force.
    internal static void ApplyFrameRate()
    {
        var sync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        QualitySettings.vSyncCount = sync;
        Application.targetFrameRate = sync == 0 && int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
    }
}

// Keeps the game's camera clipping and the UI Aspect setting applied every frame.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.LateUpdate();
    }
}
