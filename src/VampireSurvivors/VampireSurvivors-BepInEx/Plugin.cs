using Il2CppInterop.Runtime.Injection;

namespace VampireSurvivors;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.vampiresurvivors.ultrawide";
    private const string PluginName = "Vampire Survivors Ultra-Wide (BepInEx)";
    private const string PluginVersion = "0.2.6";

    internal static ManualLogSource Logger { get; private set; }
    public static ConfigEntry<bool> ExpandSpawnZone { get; private set; }
    internal static ConfigEntry<KeyCode> ExpandSpawnZoneToggle { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }

    public override void Load()
    {
        Logger = Log;
        ClassInjector.RegisterTypeInIl2Cpp<UnityEvents>();
        AddComponent<UnityEvents>();

        ExpandSpawnZone = Config.Bind("01. Gameplay", "Expand Spawn Zone", true, new ConfigDescription("Expands the spawn zone to fit the new resolution.", null, new ConfigurationManagerAttributes { Order = 93 }));
        ExpandSpawnZone.SettingChanged += OnExpandSpawnZoneChanged;

        ExpandSpawnZoneToggle = Config.Bind("01. Gameplay", "Expand Spawn Zone Toggle Key", KeyCode.F9, new ConfigDescription("Key to toggle expanding the spawn zone.", null, new ConfigurationManagerAttributes { Order = 92 }));

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, new ConfigDescription("Skips the title intro, the press any key screen and the save warning when the game starts.", null, new ConfigurationManagerAttributes { Order = 91 }));

        // Cache display metrics and log initialization
        DisplayMetrics.Initialize();
        DisplayMetrics.LogInitialization();
        DisplayMetrics.ValidateScaleFactor();

        Logger.LogInfo($"Plugin {PluginName} is loaded!");
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
    }

    private static void OnExpandSpawnZoneChanged(object sender, EventArgs e)
    {
        var state = ExpandSpawnZone.Value ? "ENABLED" : "DISABLED";
        Logger.LogInfo($"Spawn zone expansion: {state}");
        Patches.UpdateStageRects();
    }

    public class UnityEvents : MonoBehaviour
    {
        private void LateUpdate()
        {
#if DEBUG
            // Keep the game at 3200x900 windowed for 32:9 testing, even if its settings change it.
            if (Screen.width != 3200 || Screen.height != 900)
            {
                Screen.SetResolution(3200, 900, FullScreenMode.Windowed);
            }
#endif
            Patches.CheckToggleKey();
        }
    }
}