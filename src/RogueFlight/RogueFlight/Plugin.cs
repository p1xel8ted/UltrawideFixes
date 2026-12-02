namespace RogueFlight;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.rogueflight.ultrawide";
    private const string PluginName = "Rogue Flight Ultra-Wide";
    private const string PluginVersion = "0.1.2";

#if DEBUG
    internal const int TestWidth = 3200;
    internal const int TestHeight = 900;
#endif

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal enum PostAntiAliasing
    {
        None,
        FastApproximateAntialiasing,
        SubpixelMorphologicalAntiAliasing
    }

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    private static ConfigEntry<bool> SkipIntro { get; set; }

    internal static ConfigEntry<bool> CustomQuality { get; private set; }
    internal static ConfigEntry<int> Msaa { get; private set; }
    internal static ConfigEntry<float> RenderScale { get; private set; }
    internal static ConfigEntry<PostAntiAliasing> AntiAliasing { get; private set; }

    internal static ConfigEntry<bool> Lut { get; private set; }
    internal static ConfigEntry<bool> Blur { get; private set; }
    internal static ConfigEntry<bool> Overlay { get; private set; }
    internal static ConfigEntry<bool> Scanlines { get; private set; }
    internal static ConfigEntry<bool> SpeedLines { get; private set; }
    internal static ConfigEntry<bool> ColorSplit { get; private set; }
    internal static ConfigEntry<bool> Sharpen { get; private set; }
    internal static ConfigEntry<bool> Bloom { get; private set; }
    internal static ConfigEntry<bool> LensDistortion { get; private set; }
    internal static ConfigEntry<bool> Vignette { get; private set; }
    internal static ConfigEntry<bool> ChromaticAberration { get; private set; }
    internal static ConfigEntry<bool> ColorAdjustments { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
#if DEBUG
        const float displayAspect = TestWidth / (float)TestHeight;
#else
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
#endif
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    public override void Load()
    {
        Logger = Log;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "16:9", new ConfigDescription("How wide the HUD is. 16:9 keeps it in the middle like the original game. Wider choices spread it out and stretch its artwork to match, and Auto takes it to the edges of the screen.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.RefreshUi();

        SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Goes straight to the main menu when the game starts.");

        CustomQuality = Config.Bind("03. Quality", "Use Custom Quality Settings", false, "Pushes shadows, lighting and detail past the game's own settings, and turns on the options below. Restart the game after turning this off.");
        CustomQuality.SettingChanged += (_, _) => Patches.ApplyQuality();

        Msaa = Config.Bind("03. Quality", "MSAA", 4, new ConfigDescription("Edge smoothing done while the picture is drawn. Can't be used together with Post-Process Anti-Aliasing.", new AcceptableValueList<int>(0, 2, 4, 8)));
        Msaa.SettingChanged += (_, _) =>
        {
            if (Msaa.Value != 0)
            {
                AntiAliasing.Value = PostAntiAliasing.None;
            }

            Patches.ApplyQuality();
        };

        RenderScale = Config.Bind("03. Quality", "Render Scale", 1f, new ConfigDescription("Draws the game larger or smaller than the screen and scales it to fit. Above 1 is sharper and slower.", new AcceptableValueRange<float>(0.5f, 2f)));
        RenderScale.SettingChanged += (_, _) =>
        {
            // Snap to steps of 0.25. Setting the value runs this again with the snapped number.
            var snapped = Mathf.Round(RenderScale.Value * 4f) / 4f;
            if (!Mathf.Approximately(snapped, RenderScale.Value))
            {
                RenderScale.Value = snapped;
                return;
            }

            Patches.ApplyQuality();
        };

        AntiAliasing = Config.Bind("03. Quality", "Post-Process Anti-Aliasing", PostAntiAliasing.None, "Edge smoothing done after the picture is drawn. Can't be used together with MSAA.");
        AntiAliasing.SettingChanged += (_, _) =>
        {
            if (AntiAliasing.Value != PostAntiAliasing.None)
            {
                Msaa.Value = 0;
            }

            Patches.ApplyQuality();
        };

        Lut = BindEffect("LUT", true);
        Blur = BindEffect("Blur", true);
        Overlay = BindEffect("Overlay", true);
        Scanlines = BindEffect("Scanlines", false);
        SpeedLines = BindEffect("Speed Lines", true);
        ColorSplit = BindEffect("Color Split", false);
        Sharpen = BindEffect("Sharpen", true);
        Bloom = BindEffect("Bloom", true);
        LensDistortion = BindEffect("Lens Distortion", false);
        Vignette = BindEffect("Vignette", false);
        ChromaticAberration = BindEffect("Chromatic Aberration", false);
        ColorAdjustments = BindEffect("Color Adjustments", true);

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    private ConfigEntry<bool> BindEffect(string name, bool on)
    {
        var entry = Config.Bind("04. Post-Processing", name, on, $"Turn off to remove the {name} effect wherever a scene uses it. This overrides the game's own setting.");
        entry.SettingChanged += (_, _) => Patches.ApplyEffects();
        return entry;
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Logger.LogInfo($"Scene {scene.name} loaded, screen {Screen.width}x{Screen.height} {Screen.fullScreenMode}.");

#if DEBUG
        // Test a wider screen than the monitor.
        if (Screen.width != TestWidth || Screen.height != TestHeight)
        {
            Screen.SetResolution(TestWidth, TestHeight, FullScreenMode.Windowed);
            Logger.LogInfo($"Test size {TestWidth}x{TestHeight} set.");
        }
#endif

        if (SkipIntro.Value && scene.name is "LoadGame" or "Warnings" or "Intro" or "StartScreen")
        {
            Logger.LogInfo($"Skipping {scene.name}");
            SceneManager.LoadScene("MainMenu");
            return;
        }

        // The settings window can leave the mouse pointer showing over the game.
        UnityEngine.Cursor.visible = false;
        UnityEngine.Cursor.lockState = CursorLockMode.Confined;

        Patches.RefreshUi();
        Patches.ApplyQuality();
        Patches.ApplyEffects();
    }
}
