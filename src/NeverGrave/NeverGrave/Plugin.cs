namespace NeverGrave;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.nevergrave.ultrawide";
    private const string PluginName = "NeverGrave Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    private const string Unlimited = "Unlimited";
    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    public override void Load()
    {
        Logger = Log;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How far apart the HUD is spread. Auto puts its left and right groups at the screen edges. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));

        // The game has no vsync or frame rate option of its own and limits itself to 60.
        var rates = Screen.resolutions.Select(m => Mathf.RoundToInt((float)m.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing and gives the smoothest motion. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off. The game itself is limited to 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skips the Unity logo and the controller notice when the game starts.");
        if (SkipIntro.Value)
        {
            System.Threading.Tasks.Task.Run(SkipLogo);
        }

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        UnityEngine.SceneManagement.SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<UnityEngine.SceneManagement.Scene, UnityEngine.SceneManagement.LoadSceneMode>)OnSceneLoaded;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

#if DEBUG
        ReadTestOverrides();
#endif

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    internal static volatile bool FirstFrame;

    // The Unity logo is the engine's own splash screen. It starts after mods load and the game runs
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
            Logger.LogWarning($"Could not skip the Unity logo: {e.Message}");
        }
    }

    private static void OnSceneLoaded(UnityEngine.SceneManagement.Scene scene, UnityEngine.SceneManagement.LoadSceneMode mode)
    {
        Patches.InStoryScene = scene.name.Contains("_Demo_");
        Patches.WidenFades();
    }

    // Unity ignores the frame rate limit whenever vsync is on, so only one of the two is set.
    internal static void ApplyFrameRate()
    {
        var vsync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        var limit = vsync == 0 && int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
    }

#if DEBUG
    // Test runs: words in BepInEx\uw-autostart.txt such as "monitor 5120x1440", "vsync 1", "cap 60".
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

        var vsync = System.Text.RegularExpressions.Regex.Match(mode, "vsync ([0-2])");
        if (vsync.Success)
        {
            VSync.Value = VSyncChoices[int.Parse(vsync.Groups[1].Value)];
        }

        var cap = System.Text.RegularExpressions.Regex.Match(mode, "cap ([0-9]+)");
        if (cap.Success)
        {
            FrameRateLimit.Value = cap.Groups[1].Value;
        }

        // A test that sets its own window size must not have the first-run switch undo it.
        if (mode.Contains("size "))
        {
            MonitorResolutionSet.Value = true;
        }
    }
#endif
}

// Keeps the game's side bars off on a wide screen.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Plugin.FirstFrame = true;
        Patches.LateUpdate();
    }
}
