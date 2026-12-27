namespace TheRoadOfDustAndSorrowDemo;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.theroadofdustandsorrowdemo.ultrawide";
    private const string PluginName = "The Road of Dust and Sorrow Demo Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    internal static Plugin Instance;
    internal static ConfigEntry<string> Hud, Ui;
    private ConfigEntry<string> limit;
    private ConfigEntry<bool> sync, skip, native;
    private Vector2Int size;
    private FullScreenMode mode;
    internal static float Ratio => Screen.width / (float)Math.Max(1, Screen.height);
    internal const float Original = 16f / 9f;

    internal static void Report(string message)
    {
        Instance.Logger.LogInfo($"[{Time.realtimeSinceStartup:F2}s] {message}");
    }

    private void Awake()
    {
        Instance = this;
        var display = Display.main;
        LogHeader.Write(PluginName, PluginVersion);
        var widest = Math.Max(Ratio, display.systemWidth / (float)display.systemHeight);
        var choices = new[] { "Auto", "16:9", "21:9", "32:9", "48:9" }.Where(x => x == "Auto" || Aspect(x) <= widest + .001f).ToArray();
        var aspects = new AcceptableValueList<string>(choices);
        var rates = Screen.resolutions.Select(r => (int)Math.Round(r.refreshRateRatio.value)).Where(r => r > 0).Distinct().OrderBy(r => r);
        Hud = Bind("01. Display", "HUD Aspect", "Auto", "Width of gameplay controls. Auto uses the window.", 4, aspects);
        Ui = Bind("01. Display", "UI Aspect", "Auto", "Width of menus and dialogue. Auto uses the window.", 3, aspects);
        sync = Bind("01. Display", "VSync", false, "Synchronise with the display. Overrides the frame rate limit.", 2);
        limit = Bind("01. Display", "Frame Rate Limit", "Unlimited", "Maximum frames per second while VSync is off.", 1,
            new AcceptableValueList<string>(new[] { "Unlimited" }.Concat(rates.Select(r => r.ToString())).ToArray()));
        skip = Bind("02. General", "Skip Intro", true, "Skip the startup logos when launching the game.", 1);
        native = Bind("99. Internal", "Native Resolution Applied", false, "The first borderless launch has used the monitor resolution.", 1);
        Hud.SettingChanged += (_, _) => Patches.Layout();
        Ui.SettingChanged += (_, _) => Patches.Layout();
        sync.SettingChanged += (_, _) => Pace();
        limit.SettingChanged += (_, _) => Pace();
        LogHeader.Install(PluginGuid);
        SceneManager.sceneLoaded += (scene, _) =>
        {
            Patches.ResetSceneLog();
            Report($"Loaded {scene.name}.");
            if (scene.name == "Main Menu")
            {
                Patches.ExtendLandscape();
            }
            Pace();
            Patches.Layout();
        };
        Pace();
        StopLogos();
    }

    internal ConfigEntry<T> Bind<T>(string section, string name, T value, string description, int order, AcceptableValueBase range = null)
    {
        var entry = Config.Bind(section, name, value, new ConfigDescription(description, range,
            new ConfigurationManagerAttributes { Order = order, Browsable = !section.StartsWith("99.") }));
        Report($"Read [{section}] {name} = {entry.Value}.");
        entry.SettingChanged += (_, _) => Report($"Changed {name} to {entry.Value}.");
        return entry;
    }

    private void Start()
    {
        LogHeader.OtherMods(PluginGuid);
    }

    private void Pace()
    {
        var before = $"VSync {QualitySettings.vSyncCount}, limit {Application.targetFrameRate}";
        QualitySettings.vSyncCount = sync.Value ? 1 : 0;
        Application.targetFrameRate = int.TryParse(limit.Value, out var fps) ? fps : -1;
        Report($"Applied pacing from {before} to VSync {QualitySettings.vSyncCount}, limit {Application.targetFrameRate}. " +
            (sync.Value ? "VSync overrides the frame limit." : "The frame limit applies with -1 for unlimited."));
    }

    private volatile bool firstFrame;

    private void StopLogos()
    {
        if (!skip.Value)
        {
            Report("Leaving the startup logos enabled.");
            return;
        }
        // Unity begins the splash after Awake and before the first Update.
        Report("Stopping the startup logos until the first frame.");
        var startTime = Time.realtimeSinceStartup;
        var started = System.Diagnostics.Stopwatch.StartNew();
        System.Threading.ThreadPool.QueueUserWorkItem(_ =>
        {
            try
            {
                for (var attempt = 0; attempt < 500 && !firstFrame; attempt++)
                {
                    UnityEngine.Rendering.SplashScreen.Stop(UnityEngine.Rendering.SplashScreen.StopBehavior.StopImmediate);
                    System.Threading.Thread.Sleep(10);
                }
            }
            catch (Exception e)
            {
                Logger.LogWarning($"[{startTime + started.Elapsed.TotalSeconds:F2}s] Could not stop the Unity logos: {e.GetType().Name}.");
            }
        });
    }

    internal static float Aspect(string choice)
    {
        return choice == "Auto" ? Ratio : int.Parse(choice.Split(':')[0]) / 9f;
    }

    private void Update()
    {
        firstFrame = true;
        var current = new Vector2Int(Screen.width, Screen.height);
        if (current != size || mode != Screen.fullScreenMode)
        {
            size = current;
            mode = Screen.fullScreenMode;
            LogHeader.ScreenState();
            if (mode == FullScreenMode.ExclusiveFullScreen)
            {
                Screen.fullScreenMode = FullScreenMode.FullScreenWindow;
                Report("Routed exclusive mode to borderless.");
            }
            if (!native.Value && mode == FullScreenMode.FullScreenWindow)
            {
                var display = Display.main;
                if (size.x == display.systemWidth && size.y == display.systemHeight)
                {
                    Report("The borderless window already matches the monitor. Marking native resolution applied.");
                    native.Value = true;
                }
                else
                {
                    Screen.SetResolution(display.systemWidth, display.systemHeight, FullScreenMode.FullScreenWindow);
                    Report($"Requested native borderless {display.systemWidth}x{display.systemHeight}.");
                }
            }
            else
            {
                Report(native.Value ? "Native resolution was previously applied. Keeping the selected size." :
                    $"Leaving resolution alone because the current mode is {mode}.");
            }
            Patches.Layout();
        }
    }
}

internal sealed class ConfigurationManagerAttributes
{
    public int? Order;
    public bool? Browsable;
}
