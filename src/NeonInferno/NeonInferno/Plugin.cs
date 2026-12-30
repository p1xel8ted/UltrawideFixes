using BepInEx.Bootstrap;

namespace NeonInferno;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.neoninferno.ultrawide";
    private const string PluginName = "Neon Inferno Ultra-Wide";
    private const string PluginVersion = "0.1.0";

    private static readonly Dictionary<string, float> Ratios = new()
    {
        ["16:9"] = 16f / 9f, ["21:9"] = 21f / 9f, ["21.5:9"] = 21.5f / 9f,
        ["24:10"] = 2.4f, ["32:10"] = 3.2f, ["32:9"] = 32f / 9f, ["48:9"] = 48f / 9f
    };

    internal static Plugin Instance { get; private set; }
    internal static ConfigEntry<bool> SkipIntro, NativeSaved;
    private static ConfigEntry<string> _ui, _hud, _limit;
    internal static float UiWidth { get; private set; }
    internal static float HudWidth { get; private set; }

    internal new static void Info(string message) => Instance.Logger.LogInfo($"[{Time.realtimeSinceStartup:F3}s] {message}");

    private void Awake()
    {
        Instance = this;
        LogHeader.Write(PluginName, PluginVersion);
        var display = Display.main;
        var aspect = display.systemWidth / (float)Math.Max(1, display.systemHeight);
        var choices = new AcceptableValueList<string>(Ratios.Where(r => r.Value <= aspect + 0.001f)
            .Select(r => r.Key).Prepend("Auto").ToArray());
        var rates = Screen.resolutions.Select(r => Mathf.RoundToInt((float)r.refreshRateRatio.value))
            .Where(rate => rate > 0).Distinct().OrderBy(rate => rate).Select(rate => rate.ToString());

        _ui = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription(
            "Auto uses the window width for menus. At 32:9 and wider it centres them at 16:9.", choices,
            new ConfigurationManagerAttributes { Order = 3 }));
        _hud = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription(
            "Auto keeps health and score at the edges. Pick a narrower layout to bring them closer together.", choices,
            new ConfigurationManagerAttributes { Order = 2 }));
        _limit = Config.Bind("01. Display", "Frame Rate Limit", "Unlimited", new ConfigDescription(
            "Limits frames per second when VSync is off in the game's options.",
            new AcceptableValueList<string>(rates.Prepend("Unlimited").ToArray()), new ConfigurationManagerAttributes { Order = 1 }));
        SkipIntro = Config.Bind("02. General", "Skip Intro", true, new ConfigDescription(
            "Skip the opening logos and intro on startup.", null, new ConfigurationManagerAttributes { Order = 1 }));
        NativeSaved = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription(
            "The game saved the monitor resolution. Clear to request it at the next launch.", null,
            new ConfigurationManagerAttributes { Order = 1, Browsable = false }));
        foreach (var entry in Config.Select(pair => pair.Value))
        {
            Info($"{entry.Definition.Key} is {entry.BoxedValue}.");
        }
        Config.SettingChanged += (_, e) =>
        {
            var setting = e.ChangedSetting;
            Info($"{setting.Definition.Key} changed to {setting.BoxedValue}.");
            if (setting == _limit)
            {
                ApplyLimit();
            }
            if (setting == _ui || setting == _hud)
            {
                UpdateWidths();
            }
        };

        SceneManager.sceneLoaded += SceneLoaded;
        View.Install();
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
    }

    private void Start()
    {
        var mods = Chainloader.PluginInfos.Values.Where(p => p.Instance != this)
            .Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToArray();
        Info(mods.Length == 0 ? "No other plugins loaded." : $"Other plugins loaded: {string.Join(", ", mods)}.");
    }

    private static void SceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Info($"Loaded {scene.name} in {mode} mode.");
        View.Bind();
    }

    internal static void ApplyLimit()
    {
        var old = Application.targetFrameRate;
        var rate = int.TryParse(_limit.Value, out var value) ? value : -1;
        Application.targetFrameRate = rate;
        Info($"Frame limit changed from {old} to {rate}. VSync count is {QualitySettings.vSyncCount}. " +
             (QualitySettings.vSyncCount > 0 ? "VSync takes precedence." : "The limit applies."));
    }

    private static float Span(string choice)
    {
        if (!Ratios.TryGetValue(choice, out var ratio)) return View.Width;
        return choice == "16:9" ? 424 : Mathf.Min(View.Width, Mathf.Round(240 * ratio));
    }

    internal static void UpdateWidths()
    {
        var centre = _ui.Value == "Auto" && (long)Screen.width * 9 >= (long)Screen.height * 32;
        UiWidth = centre ? 424 : Span(_ui.Value);
        HudWidth = Span(_hud.Value);
        Info($"Menus use {UiWidth} game pixels ({_ui.Value}), HUD uses {HudWidth} ({_hud.Value}).");
    }

    private void OnDestroy()
    {
        SceneManager.sceneLoaded -= SceneLoaded;
        View.Uninstall();
    }
}
