namespace xRESIST;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.1000xresist.ultrawide";
    private const string PluginName = "1000xRESIST Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }
    public override void Load()
    {
        Logger = Log;

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Used by the fix to switch to your monitor's resolution the first time it runs. Turn off to have it do that again.", null, "Advanced"));

        SceneManager.sceneLoaded += (Action<Scene, LoadSceneMode>)((_, _) =>
        {
            Patches.SkipSplash();
            Patches.RefreshCameras();
        });

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }
}
