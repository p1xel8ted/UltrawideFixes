namespace DeathMustDie;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.deathmustdie.ultrawide";
    private const string PluginName = "Death Must Die Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    internal static ConfigEntry<bool> StretchMenuBackground { get; private set; }
    internal static ConfigEntry<bool> LoadStraightIntoGame { get; private set; }
    internal static ConfigEntry<bool> RemoveExcessMenuItems { get; private set; }
    internal static ManualLogSource Log { get; private set; }
    private static volatile bool _firstFrame;

    private void Awake()
    {
        Log = Logger;
        StretchMenuBackground = Config.Bind("01. General", "Stretch Main Menu Background", true,
            "The main menu scenery is drawn for 16:9 and stops short of the screen edges on wider screens. Turn this on to stretch it sideways so it reaches the edges.");
        StretchMenuBackground.SettingChanged += (_, _) => Patches.FitBackground();
        LoadStraightIntoGame = Config.Bind("01. General", "Load Straight Into Game", false,
            "Skips the main menu when the game starts, as if you had pressed Play. Hold Left Shift while the game loads to stop at the menu. Quitting to the main menu still takes you there.");
        RemoveExcessMenuItems = Config.Bind("01. General", "Remove Excess Menu Items", false,
            "Hides Patch Notes, Credits and the Discord and Steam buttons on the main menu, leaving Play, Options and Quit. Takes effect the next time the main menu loads.");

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

    private void Update()
    {
        _firstFrame = true;
        enabled = false;
    }
}
