namespace GestaltSteamCinder;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.gestaltsteamcinder.ultrawide";
    private const string PluginName = "Gestalt: Steam & Cinder Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    internal static ManualLogSource Logger { get; private set; }

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal const string NarrowRoomsBlackBars = "Black Bars";
    internal const string NarrowRoomsZoomIn = "Zoom In";
    internal const string NarrowRoomsShowOutside = "Show Outside";

    internal static ConfigEntry<string> NarrowRooms { get; private set; }
    internal static ConfigEntry<bool> UnlockFrameRate { get; private set; }
    internal static ConfigEntry<string> FrameRateLimit { get; private set; }

    internal const string Unlimited = "Unlimited";
    internal static ConfigEntry<bool> SkipIntroLogos { get; private set; }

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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How far apart the HUD is spread: health, enemy bars, item popups and the quest tracker. Auto uses the whole screen. Pick 16:9 to keep them in the middle like the original game. Menus and the map always stay in the middle.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.RefreshUi();

        NarrowRooms = Config.Bind("01. Display", "Narrow Rooms", NarrowRoomsBlackBars, new ConfigDescription("What happens in a room that is narrower than your screen. Black Bars keeps the room at its normal size with black at the sides. Zoom In is what the game does on its own: the room is enlarged to fill the width and loses some of the top and bottom. Show Outside keeps the normal size and fills the sides with whatever lies beyond the room.", new AcceptableValueList<string>(NarrowRoomsBlackBars, NarrowRoomsZoomIn, NarrowRoomsShowOutside)));
        NarrowRooms.SettingChanged += (_, _) => Patches.ResetRoomZoom();

        UnlockFrameRate = Config.Bind("01. Display", "Unlock Frame Rate", true, "The game normally runs at 60 frames per second. Turn this on to run at your monitor's refresh rate. Turn it off if anything moves at the wrong speed.");
        UnlockFrameRate.SettingChanged += (_, _) => Patches.ApplyFrameRate();

        var rates = Screen.resolutions.Select(m => m.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString());
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while Unlock Frame Rate is on and the game's own VSync option is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => Patches.ApplyFrameRate();

        SkipIntroLogos = Config.Bind("02. General", "Skip Intro Logos", true, "Go straight to the title screen when the game starts.");

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded! First scene: '{SceneManager.GetActiveScene().name}' (index {SceneManager.GetActiveScene().buildIndex}).");
        Patches.SkipLogos(SceneManager.GetActiveScene());
    }
}
