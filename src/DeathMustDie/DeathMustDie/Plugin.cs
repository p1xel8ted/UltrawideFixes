namespace DeathMustDie;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.deathmustdie.ultrawide";
    private const string PluginName = "Death Must Die Ultra-Wide";
    private const string PluginVersion = "0.1.2";

    internal static ConfigEntry<bool> StretchMenuBackground { get; private set; }
    internal static ConfigEntry<bool> LoadStraightIntoGame { get; private set; }
    internal static ConfigEntry<bool> RemoveExcessMenuItems { get; private set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    private const string Unlimited = "Unlimited";
    internal static ManualLogSource Log { get; private set; }
    private static volatile bool _firstFrame;

    private void Awake()
    {
        Log = Logger;
        StretchMenuBackground = Config.Bind("01. General", "Stretch Main Menu Background", false,
            "The main menu scenery is drawn for 16:9 and stops short of the screen edges on wider screens. Turn this on to stretch it sideways so it reaches the edges.");
        StretchMenuBackground.SettingChanged += (_, _) => Patches.FitBackground();
        LoadStraightIntoGame = Config.Bind("01. General", "Load Straight Into Game", false,
            "Skips the main menu when the game starts, as if you had pressed Play. Hold Left Shift while the game loads to stop at the menu. Quitting to the main menu still takes you there.");
        RemoveExcessMenuItems = Config.Bind("01. General", "Remove Excess Menu Items", false,
            "Hides Patch Notes, Credits and the Discord and Steam buttons on the main menu, leaving Play, Options and Quit.");
        RemoveExcessMenuItems.SettingChanged += (_, _) => Patches.ApplyMenuItems();

        // The game has a VSync option but always limits itself to 120 frames a second.
        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString());
        FrameRateLimit = Config.Bind("02. Display", "Frame Rate Limit", Unlimited, new ConfigDescription(
            "The most frames a second the game draws. Only used while the game's own VSync option is off. The game itself stops at 120.",
            new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();
        UnityEngine.SceneManagement.SceneManager.sceneLoaded += (_, _) => ApplyFrameRate();
        Game.CallOnInitialized(ApplyFrameRate);

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Game.CallOnInitialized(() => Game.Options.AddObserver<SerializableResolution>("Resolution", Patches.OnResolutionChanged));
        Task.Run(SkipIntroLogo);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    // The studio logo at launch is the engine's own splash. It starts after plugins load and the game runs
    // no frames while it is up, so it has to be cancelled from another thread until the first frame arrives.
    private static void SkipIntroLogo()
    {
        try
        {
            while (!_firstFrame)
            {
                SplashScreen.Stop(SplashScreen.StopBehavior.StopImmediate);
                Thread.Sleep(10);
            }
        }
        catch (System.Exception e)
        {
            Log.LogWarning($"Could not skip the intro logo: {e.Message}");
        }
    }

    private static void ApplyFrameRate()
    {
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
    }

    private void Update()
    {
        _firstFrame = true;
        enabled = false;
    }
}
