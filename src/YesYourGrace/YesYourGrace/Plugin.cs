using System.Globalization;
using BepInEx.Bootstrap;

namespace YesYourGrace;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.yesyourgrace.ultrawide";
    private const string PluginName = "Yes, Your Grace Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private static ManualLogSource _log;
    private static ConfigEntry<string> _hudAspect;
    private static ConfigEntry<string> _uiAspect;
    internal static ConfigEntry<bool> SkipLogos { get; private set; }
    private int _width, _height;
    private FullScreenMode _mode;

    internal new static void Info(string message) => _log.LogInfo($"[{Time.realtimeSinceStartup:F2}s] {message}");
    internal static void Warn(string message) => _log.LogWarning($"[{Time.realtimeSinceStartup:F2}s] {message}");

    // The canvases are authored at 640 by 360 and fit inside the window.
    internal static float Width => Mathf.Max(640f, 360f * Screen.width / Mathf.Max(1, Screen.height));
    internal static float Height => Mathf.Max(360f, 640f * Screen.height / Mathf.Max(1, Screen.width));
    internal static float HudWidth => Fit(_hudAspect.Value);
    internal static float HintWidth => OpeningTutorial.Active && _hudAspect.Value == "Auto" ? 640f : HudWidth;
    internal static float UiWidth => Fit(_uiAspect.Value);

    private static float Aspect(string choice)
    {
        var parts = choice.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    private static float Fit(string choice) => choice == "Auto" ? Width : Mathf.Min(Width, 360f * Aspect(choice));

    private void Awake()
    {
        _log = Logger;
        LogHeader.Write(PluginName, PluginVersion);
        ReadDisplay();
        var monitor = Display.main.systemWidth / (float)Mathf.Max(1, Display.main.systemHeight);
        var choices = new[] { "16:10", "16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9" };
        var widths = new AcceptableValueList<string>(new[] { "Auto" }.Concat(choices.Where(a => Aspect(a) <= monitor + 0.01f)).ToArray());

        _uiAspect = Config.Bind("01. Display", "UI Aspect", "Auto",
            new ConfigDescription("Width of the title menu and dialogue choices. Auto uses the entire window.", widths,
                new ConfigurationManagerAttributes { Order = 3 }));
        _hudAspect = Config.Bind("01. Display", "HUD Aspect", "Auto",
            new ConfigDescription("Width of tasks, hints and notifications. The resource bar stays together in the middle.", widths,
                new ConfigurationManagerAttributes { Order = 2 }));
        _uiAspect.SettingChanged += RefreshLayout;
        _hudAspect.SettingChanged += RefreshLayout;
        SkipLogos = Config.Bind("02. General", "Skip Splash Screens", true,
            new ConfigDescription("Skip the studio logos at startup. The story intro still plays.", null,
                new ConfigurationManagerAttributes { Order = 1 }));
        VideoSettings.Initialize(Config);
        foreach (var entry in Config)
        {
            Info($"Setting [{entry.Key.Section}] {entry.Key.Key} is {entry.Value.BoxedValue}.");
        }
        Config.SettingChanged += (_, e) => Info($"Changed {e.ChangedSetting.Definition.Key} to {e.ChangedSetting.BoxedValue}.");

        var harmony = new Harmony(PluginGuid);
        foreach (var type in new[] { typeof(Patches), typeof(VideoSettings) })
        {
            try
            {
                harmony.PatchAll(type);
            }
            catch (Exception ex)
            {
                Warn($"Could not install all {type.Name} patches. {ex.GetBaseException().Message}");
            }
        }
        var hooks = new Ultrawide.HookChecks(harmony, Info);
        hooks.Check(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), HarmonyPatchType.Prefix,
            (Func<CanvasScaler, bool>)Patches.MatchHeight, "height scaling");
        foreach (var method in harmony.GetPatchedMethods())
        {
            if (method.DeclaringType == typeof(CanvasScaler) && method.Name == nameof(CanvasScaler.HandleScaleWithScreenSize)) continue;
            Info($"Patched {method.DeclaringType?.FullName}.{method.Name} for {Purpose(method)}.");
        }
        SceneManager.sceneLoaded += OnSceneLoaded;
        AC.EventManager.OnMenuTurnOn += OnMenu;
    }

    private static string Purpose(MethodBase method)
    {
        if (method.DeclaringType == typeof(AC.SceneSettings)) return "the startup logos";
        if (method.DeclaringType == typeof(AC.MainCamera.GameCameraData)) return "scripted camera transitions";
        if (method.Name == nameof(AC.MainCamera.IsPointInCamera)) return "interaction inside the painted scene";
        if (method.DeclaringType == typeof(AC.MainCamera)) return "full screen framing";
        if (method.DeclaringType == typeof(CanvasScaler)) return "height scaling";
        if (method.DeclaringType == typeof(AC.Menu)) return "menu and HUD layout";
        if (method.DeclaringType == typeof(ObjectReferences)) return "the game's frame rate cap";
        return "display settings";
    }

    private void Start()
    {
        var mods = Chainloader.PluginInfos.Values.Where(p => p.Metadata.GUID != PluginGuid)
            .Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToArray();
        Info($"Other plugins loaded with this fix are {(mods.Length > 0 ? string.Join(", ", mods) : "none")}.");
    }

    private static void OnMenu(AC.Menu menu, bool instant)
    {
        Info($"Opened {menu.title} with {(menu.RuntimeCanvas ? menu.RuntimeCanvas.name : "Adventure Creator controls")}.");
        if (menu.title == "Main Menu" && menu.GetElementWithName("Version") is AC.MenuLabel version && version.uiText)
        {
            Info($"The main menu reports game version {version.uiText.text}.");
        }
    }

    private static void RefreshLayout(object sender, EventArgs args)
    {
        Info($"Applying UI width {UiWidth:F1} and HUD width {HudWidth:F1} on a {Width:F1} x {Height:F1} canvas.");
        Layout.Refresh();
    }

    private void ReadDisplay()
    {
        _width = Screen.width;
        _height = Screen.height;
        _mode = Screen.fullScreenMode;
        Info($"Main display is {Display.main.systemWidth}x{Display.main.systemHeight} at {Screen.currentResolution.refreshRate} Hz " +
             $"with {Display.displays.Length} display(s). The game is {_width}x{_height} {_mode}.");
    }

    private void LateUpdate()
    {
        if (_width == Screen.width && _height == Screen.height && _mode == Screen.fullScreenMode) return;
        if (Screen.width <= 0 || Screen.height <= 0) return;
        ReadDisplay();
        VideoSettings.DisplayChanged();
        Layout.Refresh();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Info($"Loaded {scene.name} in {mode} mode.");
    }
}

internal sealed class ConfigurationManagerAttributes
{
    public int? Order;
    public bool? Browsable;
}
