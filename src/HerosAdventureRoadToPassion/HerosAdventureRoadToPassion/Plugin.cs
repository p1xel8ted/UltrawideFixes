namespace HerosAdventureRoadToPassion;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.herosadventureroadtopassion.ultrawide";
    private const string PluginName = "Hero's Adventure: Road to Passion Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];
    private static readonly int[] CommonFrameRates = [30, 50, 60, 72, 75, 90, 100, 120, 144, 165, 180, 200, 240, 300, 360, 480];

    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRate { get; set; }

    private const string Unlimited = "Unlimited";

    internal static int VSyncCount => Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));

    // Unity ignores the frame rate limit whenever vsync is on, so it is only passed on while vsync is off.
    internal static int FrameRateLimit => VSyncCount == 0 && int.TryParse(FrameRate.Value, out var limit) ? limit : -1;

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

        var rates = Screen.resolutions.Select(a => a.refreshRate).Concat(CommonFrameRates).Where(a => a > 1).Distinct().OrderByDescending(a => a).Select(a => a.ToString());

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing and gives the smoothest motion. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        VSync.SettingChanged += OnFrameRateChanged;

        FrameRate = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off. The game itself is capped at 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRate.SettingChanged += OnFrameRateChanged;

        UiAspect = Config.Bind("02. UI", "UI Aspect", "Auto", new ConfigDescription("How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle.", new AcceptableValueList<string>(AvailableUiAspects())));

        SkipIntro = Config.Bind("03. General", "Skip Intro", true, "Cuts the waiting out of the studio logo screen when the game starts. The loading behind it still runs.");

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Patches.ApplyFrameRate();
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnFrameRateChanged(object sender, EventArgs e)
    {
        Patches.ApplyFrameRate();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Patches.ApplyFrameRate();
    }
}

// Keeps the UI box at the chosen aspect as screens come and go and the window changes size.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.ApplyUiAspect();
    }
}
