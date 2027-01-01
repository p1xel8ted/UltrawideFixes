namespace NinthDawnRemake;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.ninthdawnremake.ultrawide";
    private const string PluginName = "9th Dawn Remake Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> Hud, Ui, Limit;
    internal static ConfigEntry<float> Fov;
    private static readonly System.Diagnostics.Stopwatch Clock = System.Diagnostics.Stopwatch.StartNew();
    internal static void Info(string message) => Logger.LogInfo($"[{Clock.Elapsed.TotalSeconds:F3}s] {message}");

    private ConfigEntry<string> Aspect(string name, string target) =>
        Config.Bind("01. Display", name, "16:9", new ConfigDescription(
            $"Keep {target} within the selected width. 16:9 centres them on wide screens. Auto uses the whole window. Wider selections fit when you enlarge the window.",
            new AcceptableValueList<string>("Auto", "16:9", "21:9", "32:9", "48:9")));

    public override void Load()
    {
        Logger = Log;
        var exe = new FileInfo(System.Diagnostics.Process.GetCurrentProcess().MainModule.FileName);
        using var reader = new System.Reflection.PortableExecutable.PEReader(exe.OpenRead());
        var timestamp = reader.PEHeaders.CoffHeader.TimeDateStamp;
        var store = File.Exists(Path.Combine(Paths.GameRootPath, Path.GetFileNameWithoutExtension(exe.Name) + "_Data", "Plugins", "x86_64", "steam_api64.dll")) ? "Steam" : "unknown store";
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        Info($"{PluginName} {PluginVersion} ({build}) loaded by BepInEx {typeof(Paths).Assembly.GetName().Version}.");
        Info($"{exe.Name} {System.Diagnostics.FileVersionInfo.GetVersionInfo(exe.FullName).FileVersion}, {exe.Length} bytes, PE timestamp 0x{timestamp:X8}. Game {Application.version} ({store}), Unity {Application.unityVersion}, build {Application.buildGUID}.");
        Info($"{SystemInfo.operatingSystem}, {SystemInfo.graphicsDeviceName}, {SystemInfo.graphicsDeviceType}. " +
             $"Monitor {Display.main.systemWidth}x{Display.main.systemHeight} at {Screen.currentResolution.refreshRate} Hz, {Display.displays.Length} displays.");
        Hud = Aspect("HUD Aspect", "health bars and the minimap");
        Ui = Aspect("UI Aspect", "side panels and inventory windows");
        var rates = Screen.resolutions.Select(r => r.refreshRate).Concat(new[] { 30, 60, 90, 120, 144, 165, 240 })
            .Where(n => n > 0).Distinct().OrderBy(n => n).Select(n => n.ToString());
        Limit = Config.Bind("01. Display", "Frame Rate Limit", "Unlimited", new ConfigDescription(
            "Set the rendering limit in single-player. Game restores the original limit. Turn off VSync in the game's options to use this setting.",
            new AcceptableValueList<string>(new[] { "Game", "Unlimited" }.Concat(rates).ToArray())));
        Fov = Config.Bind("02. Camera", "FOV Multiplier", 1f, new ConfigDescription(
            "Multiply the gameplay field of view in both camera modes. 1 keeps the original zoom. High values can expose the edges of dungeon rooms.",
            new AcceptableValueRange<float>(0.5f, 2f)));
        Effects.Bind(Config);
        foreach (var entry in Config.Values)
        {
            Info($"{entry.Definition.Key} starts at {entry.BoxedValue}.");
        }
        Config.SettingChanged += (_, e) => Info($"{e.ChangedSetting.Definition.Key} changed to {e.ChangedSetting.BoxedValue}.");
        Limit.SettingChanged += (_, _) => Patches.ApplyLimit();
        AddComponent<Layout>();
        var harmony = new Harmony(PluginGuid);
        try
        {
            harmony.PatchAll(Assembly.GetExecutingAssembly());
        }
        finally
        {
            var hooks = new Ultrawide.HookChecks(harmony, Info);
            Patches.CheckHooks(hooks);
            Effects.CheckHooks(hooks);
            Resolution.CheckHooks(hooks);
        }
        Info("Finished installing the display, camera and post-processing patches.");
    }
}
