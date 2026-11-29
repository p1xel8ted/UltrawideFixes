using Debug = UnityEngine.Debug;

namespace NineSols;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
[BepInDependency("com.bepis.bepinex.configurationmanager", "99.0")]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.ninesols.uwfixes";
#if STEAM
    private const string PluginName = "Nine Sols Ultra-Wide (Steam)";
#else
    private const string PluginName = "Nine Sols Ultra-Wide (GamePass)";
#endif
    private const string PluginVersion = "0.1.4";

    // Set once the game has been switched to the desktop resolution, so it's only done the first time.
    private const string NativeResolutionAppliedKey = "UltrawideNativeResolutionApplied";

    internal const float NativeAspectRatio = 16.0f / 9.0f;

    internal static ManualLogSource Log { get; set; }
    internal static int MainWidth => Screen.width;
    internal static int MainHeight => Screen.height;
    internal static float MainAspectRatio => MainWidth / (float)MainHeight;
    internal static float PositiveScaleFactor => MainAspectRatio / NativeAspectRatio;

    internal static bool SteamDeck => Mathf.Approximately(MainAspectRatio, 16f / 10f);

    private static ConfigEntry<string> DarkAreaView { get; set; }

    private const string DarkAreaFillScreen = "Fill Screen (See Further)";
    private const string DarkAreaOriginal = "Original (Dark Sides)";

    private static ConfigEntry<string> HudAspect { get; set; }

    private static readonly string[] HudAspects = ["16:9", "21:9", "21.5:9", "32:10", "32:9", "48:9"];

    /// <summary>
    /// The aspect ratio the HUD is laid out for. Auto, or anything unknown, uses the screen's own.
    /// </summary>
    internal static float HudAspectRatio => AspectOf(HudAspect?.Value);

    private static float AspectOf(string option)
    {
        return option switch
        {
            "16:9" => 16f / 9f,
            "21:9" => 21f / 9f,
            "21.5:9" => 21.5f / 9f,
            "32:10" => 3.2f,
            "32:9" => 32f / 9f,
            "48:9" => 48f / 9f,
            _ => MainAspectRatio
        };
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] GetAvailableHudAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(HudAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    internal static bool StretchDarkAreas => DarkAreaView == null || DarkAreaView.Value != DarkAreaOriginal;

#if DEV
    // Dev builds only (-p:Dev=true): run in a window at this size to test other aspect ratios. 0x0 = off.
    // 16:10 1920x1200, 32:9 3200x900, 48:9 3200x600.
    private static readonly (int Width, int Height) TestResolution = (0, 0);
#endif

    private int _lastWidth;
    private int _lastHeight;

    private const float ResolutionApplyDelay = 0.75f;
    private static int _pendingWidth;
    private static int _pendingHeight;
    private static float _applyPendingAt = -1f;

    // Called when the player picks a size in the game's settings. It's applied once they stop changing it.
    internal static void QueueResolution(int width, int height)
    {
        _pendingWidth = width;
        _pendingHeight = height;
        _applyPendingAt = Time.unscaledTime + ResolutionApplyDelay;
    }

    private void Awake()
    {
        Debug.unityLogger.logEnabled = true;

        Log = Logger;

        DarkAreaView = Config.Bind("01. General", "Dark Area View", DarkAreaFillScreen,
            new ConfigDescription(
                "Some areas are dark, and you only see what is near you. The game sizes that lit area for a 16:9 screen " +
                "and there is no perfect way to fit it to a wider one, so you pick which downside you prefer.\n" +
                "- Fill Screen (See Further): The lit area is stretched sideways to fill your screen, so dark areas use the whole screen " +
                "like the rest of the game. The downside is that you see further left and right than the developers intended, " +
                "which makes these areas a little easier.\n" +
                "- Original (Dark Sides): The lit area stays the size it is on a 16:9 screen, so you see exactly as much as the developers intended. " +
                "The downside is that the light fades out before it reaches the sides of your screen, so the extra width is dark in these areas " +
                "and you may notice a faint edge where the light ends.",
                new AcceptableValueList<string>(DarkAreaFillScreen, DarkAreaOriginal),
                new ConfigurationManagerAttributes { Order = 100 }));
        DarkAreaView.SettingChanged += (_, _) => Patches.RefreshVignettes();

        HudAspect = Config.Bind("01. General", "HUD Aspect", "Auto",
            new ConfigDescription(
                "Where the in-game HUD (health, money, arrows) sits on an ultra-wide screen. " +
                "On a very wide screen the corners are a long way from the action, so the HUD can be hard to read at a glance.\n" +
                "- Auto: The HUD sits in the corners of your screen.\n" +
                "- 16:9, 21:9 and so on: The HUD is pulled in towards the middle, to where the corners of a screen that shape would be. " +
                "Only the HUD moves. The game still fills your whole screen.",
                new AcceptableValueList<string>(GetAvailableHudAspects()),
                new ConfigurationManagerAttributes { Order = 99 }));
        HudAspect.SettingChanged += (_, _) => HudLayout.Update();

        SceneManager.sceneLoaded += OnSceneLoaded;

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Log.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private void Update()
    {
#if DEV
        if (TestResolution.Width > 0 && (Screen.width != TestResolution.Width || Screen.height != TestResolution.Height))
        {
            Screen.SetResolution(TestResolution.Width, TestResolution.Height, false);
        }
#endif
        if (_applyPendingAt >= 0f && Time.unscaledTime >= _applyPendingAt)
        {
            _applyPendingAt = -1f;
            if (Screen.width != _pendingWidth || Screen.height != _pendingHeight)
            {
                Log.LogInfo($"Applying resolution {_pendingWidth}x{_pendingHeight}");
                Screen.SetResolution(_pendingWidth, _pendingHeight, Screen.fullScreen);
            }
        }

        if (Screen.width == _lastWidth && Screen.height == _lastHeight) return;

        _lastWidth = Screen.width;
        _lastHeight = Screen.height;
        Log.LogInfo($"Resolution is now {Screen.width}x{Screen.height}");

        Patches.UpdateScalers();
        Patches.RefreshVignettes();
        HudLayout.Update();

        // InstanceRaw on purpose: Instance creates an empty UIManager if the real one doesn't exist yet.
        var ui = UIManager.InstanceRaw;
        if (ui)
        {
            Patches.UIManager_Update(ui);
        }
    }

    /// <summary>
    /// The unmodded game only allows 16:9, so the first time the mod runs the game is still at a 16:9 size.
    /// Switch it to the desktop resolution once. After that the in-game resolution setting is in charge.
    /// </summary>
    internal static void ApplyNativeResolutionOnce()
    {
        if (PlayerPrefs.GetInt(NativeResolutionAppliedKey, 0) == 1) return;

        PlayerPrefs.SetInt(NativeResolutionAppliedKey, 1);

        var width = Display.main.systemWidth;
        var height = Display.main.systemHeight;
        if (Mathf.Abs(MainAspectRatio - width / (float)height) < 0.01f) return;

        Screen.SetResolution(width, height, Screen.fullScreen);
        Log.LogInfo($"First run: switched to the desktop resolution {width}x{height}");
    }

    private static void OnSceneLoaded(Scene arg0, LoadSceneMode arg1)
    {
        if (arg0.name == "Logo")
        {
            SceneManager.LoadScene("TitleScreenMenu");
        }

        Patches.UpdateScalers();
    }
}
