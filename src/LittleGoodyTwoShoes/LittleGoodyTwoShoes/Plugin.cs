using System.Globalization;
using UnityEngine.Rendering;

namespace LittleGoodyTwoShoes;

[BepInPlugin(Guid, "Little Goody Two Shoes Ultra-Wide", Version)]
public sealed class Plugin : BaseUnityPlugin
{
    private const string Guid = "p1xel8ted.littlegoodytwoshoes.ultrawide";
    private const string Version = "0.1.3";
    internal const float Native = 16f / 9f;
    internal static int Width => Display.main.systemWidth;
    internal static int Height => Display.main.systemHeight;
    internal static ManualLogSource Log;
    internal static ConfigEntry<string> UiAspect;
    internal static ConfigEntry<bool> SkipIntro, StraightToMenu, TitleVoice, ZoomEnabled, PauseFrame, DialogueFrame, ToolButtons, ResolutionSet;
    internal static ConfigEntry<float> Zoom, Intensity;
    internal static ConfigEntry<int> ExtraRate;

    internal static float Aspect(string label)
    {
        if (label == "Auto") return float.MaxValue;
        var parts = label.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    private void Awake()
    {
        Log = Logger;
        string[] ratios = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];
        var available = new[] { "Auto" }.Concat(ratios.Where(r => Aspect(r) <= Width / (float)Height + 0.001f)).ToArray();
        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription(
            "Auto spreads the HUD and dialogue across the screen. Choose a narrower width to bring them closer together.",
            new AcceptableValueList<string>(available)));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        SkipIntro = Option("02. General", "Skip Intro", true, "Skip the logos, flashing lights warning and opening movie. First-time setup still appears.", 3);
        StraightToMenu = Option("02. General", "Go Straight To Menu", false, "Skip the title animation and button prompt as well.", 2);
        TitleVoice = Option("02. General", "Title Menu Voiceover", false, "Play the voice that reads out the game's title.", 1);
        ZoomEnabled = Option("03. Camera", "Enable Camera Zoom", true, "Apply the zoom level to the gameplay camera.", 3);
        Zoom = Config.Bind("03. Camera", "Camera Zoom Level", 1f, new ConfigDescription(
            "Below 1 zooms in. Above 1 shows more of the scene and may reveal the edges of the map.",
            new AcceptableValueRange<float>(0.25f, 5f), new ConfigurationManagerAttributes { Order = 2, ShowRangeAsPercent = false }));
        Intensity = Config.Bind("03. Camera", "Post-Processing Intensity", 1f, new ConfigDescription(
            "Reduce the strength of the scene's colour and lighting effects.", new AcceptableValueRange<float>(0, 1),
            new ConfigurationManagerAttributes { Order = 1 }));
        Intensity.SettingChanged += (_, _) => Patches.ApplyIntensity();

        PauseFrame = Option("04. Interface", "Pause Menu Frame", true, "Show the decorative border around the pause menu.", 3);
        DialogueFrame = Option("04. Interface", "Dialogue Window Frame", true, "Show the decorative border during conversations.", 2);
        ToolButtons = Option("04. Interface", "Dialogue Tool Buttons", false, "Show the auto-play and skip buttons beside the dialogue box when a conversation starts. The gear button opens them either way.", 1);
        PauseFrame.SettingChanged += (_, _) => Layout.Refresh();
        DialogueFrame.SettingChanged += (_, _) => Patches.RefreshDialogue();
        ToolButtons.SettingChanged += (_, _) => Patches.ShowToolButtons();

        var hidden = new ConfigurationManagerAttributes { Browsable = false };
        ResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Set after the first display setup.", null, hidden));
        ExtraRate = Config.Bind("99. Internal", "Extra Frame Rate", 0, new ConfigDescription("Stores frame limits outside the original list.", null, hidden));

        var harmony = new Harmony(Guid);
        try
        {
            harmony.PatchAll(typeof(Plugin).Assembly);
        }
        finally
        {
            Layout.CheckHooks(new Ultrawide.HookChecks(harmony, message => Log.LogInfo(message)));
        }
        SceneManager.sceneLoaded += Patches.SmoothScene;
        SceneManager.sceneLoaded += Layout.Loaded;
        Canvas.preWillRenderCanvases += Layout.CheckSize;
        RenderPipelineManager.beginCameraRendering += Patches.BeginCamera;
        RenderPipelineManager.endCameraRendering += Patches.EndCamera;
        if (SkipIntro.Value)
        {
            System.Threading.Tasks.Task.Run(StopLogos);
        }
        Log.LogInfo($"Little Goody Two Shoes {Version} loaded. Monitor {Width}x{Height}, UI choices {string.Join(", ", available)}.");
    }

    private volatile bool started;

    private void Start()
    {
        started = true;
    }

    // Unity starts the logo sequence after Awake and runs no frames until it finishes.
    private void StopLogos()
    {
        try
        {
            for (var attempt = 0; !started && attempt < 1500; attempt++)
            {
                SplashScreen.Stop(SplashScreen.StopBehavior.StopImmediate);
                System.Threading.Thread.Sleep(10);
            }
        }
        catch (Exception error)
        {
            Log.LogWarning($"Could not skip the studio logos: {error.Message}");
        }
    }

    private ConfigEntry<bool> Option(string section, string name, bool value, string description, int order)
    {
        return Config.Bind(section, name, value, new ConfigDescription(description, null, new ConfigurationManagerAttributes { Order = order }));
    }
}

internal sealed class ConfigurationManagerAttributes
{
    public int? Order;
    public bool? ShowRangeAsPercent;
    public bool? Browsable;
}
