namespace NIMRODS;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.nimrods.ultrawide";
    private const string PluginName = "NIMRODS Ultra-Wide";
    private const string PluginVersion = "0.1.4";

    private static readonly string[] HudAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    private static ConfigEntry<bool> SkipIntroLogo { get; set; }
    internal static ConfigEntry<string> HudAspect { get; private set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    private const string Unlimited = "Unlimited";

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableHudAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(HudAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    public override void Load()
    {
        Logger = Log;

        HudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("How far apart the in-game HUD is spread. Auto uses the whole screen. Pick 16:9 to keep it in the middle.", new AcceptableValueList<string>(AvailableHudAspects())));
        HudAspect.SettingChanged += (_, _) => Patches.UpdateHudWidth();

        // The game has a V-Sync option of its own but no frame rate limit.
        var rates = Screen.resolutions.Select(m => Mathf.RoundToInt((float)m.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();

        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while the game's own V-Sync option is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipIntroLogo = Config.Bind("02. General", "Skip Intro Logo", true, "Skips the studio logo when the game starts.");
        if (SkipIntroLogo.Value)
        {
            System.Threading.Tasks.Task.Run(SkipLogo);
        }

        UnityEngine.SceneManagement.SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<UnityEngine.SceneManagement.Scene, UnityEngine.SceneManagement.LoadSceneMode>)OnSceneLoaded;
        ApplyFrameRate();

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}, HUD aspects offered: {string.Join(", ", AvailableHudAspects())}");
    }

    internal static volatile bool FirstFrame;

    // The studio logo is the engine's own splash screen. It starts after mods load and the game runs
    // no frames while it is up, so it is cancelled from another thread until the first frame arrives.
    private static void SkipLogo()
    {
        try
        {
            Il2CppInterop.Runtime.IL2CPP.il2cpp_thread_attach(Il2CppInterop.Runtime.IL2CPP.il2cpp_domain_get());
            var giveUp = DateTime.UtcNow.AddSeconds(30);
            while (!FirstFrame && DateTime.UtcNow < giveUp)
            {
                UnityEngine.Rendering.SplashScreen.Stop(UnityEngine.Rendering.SplashScreen.StopBehavior.StopImmediate);
                System.Threading.Thread.Sleep(10);
            }
        }
        catch (Exception e)
        {
            Logger.LogWarning($"Could not skip the intro logo: {e.Message}");
        }
    }

    private static void OnSceneLoaded(UnityEngine.SceneManagement.Scene scene, UnityEngine.SceneManagement.LoadSceneMode mode)
    {
        ApplyFrameRate();
    }

    // Unity ignores the limit while the game's V-Sync option is on, so it can be set either way.
    private static void ApplyFrameRate()
    {
        var limit = int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (Application.targetFrameRate == limit) return;

        Application.targetFrameRate = limit;
        Logger.LogInfo($"Frame rate limit {Application.targetFrameRate}, the game's vsync count is {QualitySettings.vSyncCount}.");
    }
}
