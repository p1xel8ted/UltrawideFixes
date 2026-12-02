namespace Haste;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.haste.ultrawide";
    private const string PluginName = "HASTE Ultra-Wide";
    private const string PluginVersion = "0.1.3";
    public const float NativeAspect = 16f / 9f;
    internal static ManualLogSource Log { get; set; }
    internal static ConfigEntry<string> HUDAspect { get; private set; }
    internal static ConfigEntry<bool> CutsceneLetterbox { get; private set; }
    internal static ConfigFile ConfigFile { get; private set; }
    public static ConfigEntry<float> CameraFieldOfView { get; private set; }
    internal static ConfigEntry<bool> Notifications { get; private set; }
    private static ConfigEntry<bool> UnityLogging { get; set; }

#if DEBUG
    public static float CurrentAspect => 3200f / 900f;
#else
        public static float CurrentAspect => Screen.width / (float)Screen.height;
#endif

    private static readonly string[] HUDAspects = ["16:10", "16:9", "21:9", "21.5:9", "32:10", "32:9", "48:9"];

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto. The monitor's own
    // resolution is used because the game window isn't its real size yet when this runs.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] GetAvailableHUDAspects()
    {
#if DEBUG
        var displayAspect = CurrentAspect;
#else
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
#endif
        return new[] { "Auto" }.Concat(HUDAspects.Where(a => Utils.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    private void Awake()
    {
        Log = Logger;
        ConfigFile = Config;
        Log.LogInfo($"Plugin {PluginName} is loaded!");
        SetupMiscConfigurations(); //00
        SetupUIConfigurations(); //01
        SetupCameraConfigurations(); //02
        SetupPostProcessConfigurations(); //03

        Debug.unityLogger.logEnabled = UnityLogging.Value;

        SceneManager.sceneLoaded += SceneManagerOnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
    }

    private void SetupMiscConfigurations()
    {
        UnityLogging = Config.Bind("00. Misc", "Unity Logging", true,
            new ConfigDescription("Enable or disable Unity's internal logging.", null, new ConfigurationManagerAttributes { Order = 88 }));
        UnityLogging.SettingChanged += (_, _) => Debug.unityLogger.logEnabled = UnityLogging.Value;
    }

    private void SetupUIConfigurations()
    {
        HUDAspect = Config.Bind("01. UI", "UI Aspect", "Auto",
            new ConfigDescription(
                "Choose the aspect ratio for the game's user interface (UI). 'Auto' attempts to match your display's ratio.",
                new AcceptableValueList<string>(GetAvailableHUDAspects()),
                new ConfigurationManagerAttributes { Order = 87 }));
        HUDAspect.SettingChanged += (_, _) =>
        {
            LayoutController.UpdateControllers();
            HudLayout.Update();
        };

        CutsceneLetterbox = Config.Bind("01. UI", "Cutscene Letterbox", false,
            new ConfigDescription("Lets cutscenes draw their own black bars at the top and bottom, as the game intended. Some scenes, like the one after the final boss, use them for framing.", null,
                new ConfigurationManagerAttributes { Order = 86 }));
        CutsceneLetterbox.SettingChanged += (_, _) =>
        {
            if (!CutsceneLetterbox.Value) return;
            foreach (var border in Resources.FindObjectsOfTypeAll<CutsceneBorderPost>())
            {
                border.enabled = true;
            }
        };
    }

    private void SetupCameraConfigurations()
    {
        CameraFieldOfView = Config.Bind("02. Camera", "Field of View", 1f, new ConfigDescription("Adjust the camera's field of view multiplier.", new AcceptableValueRange<float>(-5f, 5f), new ConfigurationManagerAttributes { Order = 90 }));
        CameraFieldOfView.SettingChanged += (_, _) =>
        {
            if (CameraFieldOfView.Value == 0)
            {
                CameraFieldOfView.Value = 1f;
            }

            CameraFieldOfView.Value = Mathf.Round(CameraFieldOfView.Value * 4f) / 4f;
        };
    }

    private static void SceneManagerOnSceneLoaded(Scene arg0, LoadSceneMode arg1)
    {
        if (arg0.name.StartsWith("LogoScene", StringComparison.OrdinalIgnoreCase))
        {
            Log.LogInfo($"Skipping {arg0.name}");
            SceneManager.LoadScene("MainMenu");
        }

        UpdateCameraGateFit();
#if DEBUG
        // Test 32:9 on a smaller screen. The resolution patch turns any size into 3200x900 windowed.
        if (Screen.width != 3200 || Screen.height != 900)
        {
            Screen.SetResolution(3200, 900, FullScreenMode.Windowed);
        }
#endif
    }


    private void SetupPostProcessConfigurations()
    {
        Notifications = Config.Bind("03. Post-Processing", "Post-Process Registration Notifications", true,
            new ConfigDescription("Enable or disable notifications for post-processing effects being registered for configuration.", null, new ConfigurationManagerAttributes { Order = 86 }));
    }

    internal static void UpdateCameraGateFit()
    {
        var cameras = Camera.allCameras.ToList();
        foreach (var cam in cameras.Where(cam => cam.aspect > 1f))
        {
            cam.gateFit = cam.aspect > NativeAspect ? Camera.GateFitMode.Vertical : Camera.GateFitMode.Horizontal;
        }
    }
}