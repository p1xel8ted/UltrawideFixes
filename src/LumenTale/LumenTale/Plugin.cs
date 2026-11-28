namespace LumenTale;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.lumentale.ultrawide";
    private const string PluginName = "LumenTale Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<float> FieldOfView { get; private set; }
    internal static ConfigEntry<Key> FovIncreaseKey { get; private set; }
    internal static ConfigEntry<Key> FovDecreaseKey { get; private set; }
    internal static ConfigEntry<Key> FovResetKey { get; private set; }

    public override void Load()
    {
        Logger = Log;

        FieldOfView = Config.Bind("01. Camera", "Field of View", 1f,
            new ConfigDescription("Zooms the camera out or in. 1.0 is the game's normal view, 1.2 shows about 20% more, 0.8 shows less.",
                new AcceptableValueRange<float>(0.5f, 2f)));
        FovIncreaseKey = Config.Bind("01. Camera", "Field of View Increase Key", Key.Equals,
            "Key that zooms the camera out a little.");
        FovDecreaseKey = Config.Bind("01. Camera", "Field of View Decrease Key", Key.Minus,
            "Key that zooms the camera in a little.");
        FovResetKey = Config.Bind("01. Camera", "Field of View Reset Key", Key.Backspace,
            "Key that puts the Field of View back to 1.0.");

        AddComponent<FovKeys>();

        DisplayMetrics.Initialize();
        Logger.LogInfo($"Plugin {PluginName} initialized. Resolution: {DisplayMetrics.MainWidth}x{DisplayMetrics.MainHeight}, Aspect: {DisplayMetrics.MainAspect:F4}");

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
    }
}
