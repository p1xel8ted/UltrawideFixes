namespace TheNinjaSaviors;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.theninjasaviors.ultrawide";
    private const string PluginName = "The Ninja Saviors Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private const string Unlimited = "Unlimited";
    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntroLogos { get; private set; }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    private static ConfigEntry<bool> MonitorResolutionSet { get; set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Patches.MonitorWidth / (float)Patches.MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    public override void Load()
    {
        Logger = Log;
        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the game's picture and HUD are. Auto fills the whole screen. Pick 16:9 to play like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));

        UiAspect.SettingChanged += (_, _) => Patches.UiAspectChanged();
        Patches.UiAspectChanged();

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();

        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipIntroLogos = Config.Bind("02. General", "Skip Intro Logos", true, "Skips the logos when the game starts.");

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, "Set once the game has been switched to your monitor's resolution. Leave this alone.");

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;

        ClassInjector.RegisterTypeInIl2Cpp<StageView>();
        var harmony = new Harmony(PluginGuid);
        try
        {
            harmony.PatchAll(Assembly.GetExecutingAssembly());
        }
        finally
        {
            var hooks = new Ultrawide.HookChecks(harmony, message => Logger.LogInfo(message));
            hooks.Check(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), HarmonyPatchType.Prefix,
                (Action<CanvasScaler>)Patches.CanvasScaler_HandleScaleWithScreenSize, "menu text scaling");
        }
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        UseMonitorResolution();
        ApplyFrameRate();
    }

    // The first time the game runs with the fix it is switched to the monitor's resolution. After that the game's own
    // Screen options decide.
    private static void UseMonitorResolution()
    {
        if (MonitorResolutionSet.Value) return;

        MonitorResolutionSet.Value = true;
        if (Screen.width == Patches.MonitorWidth && Screen.height == Patches.MonitorHeight) return;

        Screen.SetResolution(Patches.MonitorWidth, Patches.MonitorHeight, FullScreenMode.FullScreenWindow);
        Logger.LogInfo($"First run: resolution set to {Patches.MonitorWidth}x{Patches.MonitorHeight}.");
    }

    // Unity ignores the frame rate limit whenever vsync is on, so only one of the two is set.
    private static void ApplyFrameRate()
    {
        var vsync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        var limit = vsync == 0 && int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
        Logger.LogInfo($"VSync count {QualitySettings.vSyncCount}, frame rate limit {Application.targetFrameRate}.");
    }
}

// Sits on the stage camera and moves the drawn view just before each frame is drawn.
public class StageView : MonoBehaviour
{
    private Camera _camera;

    private void OnPreCull()
    {
        if (!_camera)
        {
            _camera = GetComponent<Camera>();
        }

        Patches.FitStage(_camera);
    }
}
