namespace __Name__;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.__guid__.ultrawide";
    private const string PluginName = "__Title__ Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    internal static ManualLogSource Logger { get; private set; }

    public override void Load()
    {
        Logger = Log;
        var harmony = new Harmony(PluginGuid);
        try
        {
            harmony.PatchAll(Assembly.GetExecutingAssembly());
        }
        finally
        {
            Patches.CheckHooks(new Ultrawide.HookChecks(harmony, message => Logger.LogInfo(message)));
        }
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }
}
