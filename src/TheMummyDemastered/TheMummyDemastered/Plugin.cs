using System.Linq;

namespace TheMummyDemastered;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.themummydemastered.ultrawide";
    private const string PluginName = "The Mummy Demastered Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> SteadyEnemySpeed { get; private set; }
    private static ConfigEntry<string> VSync { get; set; }
    internal static ConfigEntry<string> FrameRateLimit { get; private set; }

    private const string Unlimited = "Unlimited";
    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];
    private static ConfigEntry<bool> MonitorResolutionSet { get; set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = DisplayMetrics.MonitorWidth / (float)DisplayMetrics.MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => DisplayMetrics.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    private void Awake()
    {
        Log = Logger;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How far apart the health, weapon and map boxes sit. Auto puts them in the screen corners. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 3 }));
        UiAspect.SettingChanged += (_, _) => Patches.ApplyHudPositions();

        // The game always has VSync on, which also overrides its own 60 limit.
        var rates = Screen.resolutions.Select(r => r.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices), new ConfigurationManagerAttributes { Order = 2 }));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()), new ConfigurationManagerAttributes { Order = 1 }));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skips the logos when the game starts.");
        SteadyEnemySpeed = Config.Bind("02. General", "Steady Enemy Speed", true, "Most enemies were made for 60 frames a second and move and attack faster above that. This keeps them at their intended speed at any frame rate.");
        SteadyEnemySpeed.SettingChanged += (_, _) => EnemyClock.Reset();

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, new ConfigurationManagerAttributes { IsAdvanced = true }));

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        // The first logo scene is already running before the patches go in, so move it on here.
        if (SkipIntro.Value)
        {
            foreach (var splash in Resources.FindObjectsOfTypeAll<SplashScreen>())
            {
                if (!splash.gameObject.scene.IsValid() || !splash.gameObject.activeInHierarchy) continue;

                Patches.SkipSplash(splash);
            }
        }

        SwitchToMonitorResolution();

        // Each level sets the game's 60 limit again when it loads.
        SceneManager.sceneLoaded += (_, _) =>
        {
            EnemyClock.Reset();
            ApplyFrameRate();
        };
        ApplyFrameRate();
    }

    // Unity ignores the frame rate limit whenever VSync is on, so only one of the two is set.
    private static void ApplyFrameRate()
    {
        var vsync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        var limit = vsync == 0 && int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
        Log.LogInfo($"VSync count {QualitySettings.vSyncCount}, frame rate limit {Application.targetFrameRate}.");
    }

    // The game starts at whatever Unity last saved, so switch to the monitor's own size once.
    // Unity keeps the size it is set to for later launches.
    private static void SwitchToMonitorResolution()
    {
        if (MonitorResolutionSet.Value) return;

        Screen.SetResolution(DisplayMetrics.MonitorWidth, DisplayMetrics.MonitorHeight, true);
        MonitorResolutionSet.Value = true;
        Log.LogInfo($"First run: switched to the monitor's resolution, {DisplayMetrics.MonitorWidth}x{DisplayMetrics.MonitorHeight}.");
    }
}
