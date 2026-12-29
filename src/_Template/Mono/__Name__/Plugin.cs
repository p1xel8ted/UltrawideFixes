namespace __Name__;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.__guid__.ultrawide";
    private const string PluginName = "__Title__ Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    internal static ManualLogSource Log { get; private set; }

    private void Awake()
    {
        Log = Logger;
        var harmony = new Harmony(PluginGuid);
        try
        {
            harmony.PatchAll(Assembly.GetExecutingAssembly());
        }
        finally
        {
            Patches.CheckHooks(new Ultrawide.HookChecks(harmony, message => Log.LogInfo(message)));
        }
        Log.LogInfo($"Plugin {PluginName} is loaded!");
    }
}
