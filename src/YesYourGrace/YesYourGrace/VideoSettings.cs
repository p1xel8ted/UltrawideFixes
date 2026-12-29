using System.Collections;

namespace YesYourGrace;

[HarmonyPatch]
internal static class VideoSettings
{
    private const string Unlimited = "Unlimited";
    private const string VSyncKey = "p1xel8ted.yesyourgrace.vsync";
    private static ConfigEntry<string> _limit;
    private static ConfigEntry<bool> _nativeSet;
    private static GameOptions _options;

    internal static void Initialize(ConfigFile config)
    {
        var rates = Screen.resolutions.Select(r => r.refreshRate).Where(r => r > 1)
            .Distinct().OrderByDescending(r => r).Select(r => r.ToString());
        _limit = config.Bind("01. Display", "Frame Rate Limit", Unlimited,
            new ConfigDescription("Limits frames per second while VSync is off in the game's Options menu.",
                new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()),
                new ConfigurationManagerAttributes { Order = 1 }));
        _nativeSet = config.Bind("99. Internal", "Monitor Resolution Set", false,
            new ConfigDescription("The game has saved your monitor's resolution.", null,
                new ConfigurationManagerAttributes { Order = 1, Browsable = false }));
        _limit.SettingChanged += (_, _) => ApplyLimit("Frame Rate Limit changed");
        var previous = QualitySettings.vSyncCount;
        QualitySettings.vSyncCount = PlayerPrefs.GetInt(VSyncKey, 0) == 1 ? 1 : 0;
        Plugin.Info($"Restored the game's VSync setting from {previous} to {QualitySettings.vSyncCount}. Monitor Resolution Set is {_nativeSet.Value}.");
        ApplyLimit("Plugin startup");
        DisplayChanged();
    }

    private static void ApplyLimit(string reason)
    {
        var previous = Application.targetFrameRate;
        var sync = QualitySettings.vSyncCount;
        Application.targetFrameRate = sync == 0 && int.TryParse(_limit.Value, out var fps) ? fps : -1;
        Plugin.Info($"{reason}. Frame Rate Limit is {_limit.Value}, VSync is {sync}. Changed target frame rate from {previous} to {Application.targetFrameRate}.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(ObjectReferences), nameof(ObjectReferences.Start))]
    private static void GameStarted(ObjectReferences __instance)
    {
        // ObjectReferences sets a 300 FPS cap after the plugin has loaded.
        ApplyLimit("ObjectReferences.Start finished");
        if (_nativeSet.Value)
        {
            Plugin.Info("The monitor resolution was saved previously. Keeping the player's display settings.");
            return;
        }
        var args = Environment.GetCommandLineArgs();
        if (args.Any(a => a.Equals("-screen-width", StringComparison.OrdinalIgnoreCase) ||
                          a.Equals("-screen-height", StringComparison.OrdinalIgnoreCase)))
        {
            Plugin.Info("Keeping the window size supplied on the command line. The first monitor setup is still pending.");
            return;
        }
        var monitor = MonitorSize();
        if (monitor.width <= 0 || monitor.height <= 0)
        {
            Plugin.Warn($"Cannot set the monitor size to {monitor.width}x{monitor.height}. Will try again next launch.");
            return;
        }
        var index = Array.FindIndex(args, a => a.Equals("-screen-fullscreen", StringComparison.OrdinalIgnoreCase));
        var windowed = index >= 0 && index + 1 < args.Length && args[index + 1] == "0";
        var mode = windowed ? FullScreenMode.Windowed : FullScreenMode.FullScreenWindow;
        Plugin.Info($"First launch requested {monitor.width}x{monitor.height} {mode} from {Screen.width}x{Screen.height} {Screen.fullScreenMode}.");
        Screen.SetResolution(monitor.width, monitor.height, mode);
        __instance.StartCoroutine(SaveMonitorSize(monitor.width, monitor.height, mode));
    }

    private static IEnumerator SaveMonitorSize(int width, int height, FullScreenMode mode)
    {
        // Unity applies SetResolution at the end of the frame. A mode change can take longer.
        for (var frame = 0; frame < 10; frame++)
        {
            yield return null;
            if (Screen.width == width && Screen.height == height && Screen.fullScreenMode == mode) break;
        }
        if (Screen.width != width || Screen.height != height || Screen.fullScreenMode != mode)
        {
            Plugin.Warn($"Unity applied {Screen.width}x{Screen.height} {Screen.fullScreenMode} instead of {width}x{height} {mode}. Monitor setup remains pending.");
            yield break;
        }

        const string widthKey = "Screenmanager Resolution Width";
        const string heightKey = "Screenmanager Resolution Height";
        const string modeKey = "Screenmanager Fullscreen mode";
        const string nativeKey = "Screenmanager Resolution Use Native";
        // Use an explicit size so later choices in Options survive the next launch.
        try
        {
            PlayerPrefs.SetInt(widthKey, width);
            PlayerPrefs.SetInt(heightKey, height);
            PlayerPrefs.SetInt(modeKey, (int)mode);
            PlayerPrefs.SetInt(nativeKey, 0);
            PlayerPrefs.Save();
            _nativeSet.Value = PlayerPrefs.GetInt(widthKey) == width && PlayerPrefs.GetInt(heightKey) == height &&
                               PlayerPrefs.GetInt(modeKey, -1) == (int)mode && PlayerPrefs.GetInt(nativeKey, -1) == 0;
            Plugin.Info($"Read back the Screenmanager preferences after saving {width}x{height} {mode}. All values match = {_nativeSet.Value}.");
        }
        catch (PlayerPrefsException ex)
        {
            Plugin.Warn($"Could not save the monitor resolution. Setup remains pending. {ex.Message}");
        }
    }

    private static Resolution MonitorSize()
    {
        var size = new Resolution { width = Display.main.systemWidth, height = Display.main.systemHeight };
#if DEBUG
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, "-yyg-monitor");
        if (index >= 0 && index + 1 < args.Length)
        {
            var parts = args[index + 1].Split('x');
            if (parts.Length == 2 && int.TryParse(parts[0], out var w) && int.TryParse(parts[1], out var h) && w > 0 && h > 0)
            {
                Plugin.Info($"Using a simulated {w}x{h} monitor for this Debug run.");
                size.width = w;
                size.height = h;
            }
        }
#endif
        return size;
    }

    internal static Resolution[] BuildList(Resolution[] source, int width, int height)
    {
        // SetResolution only uses width and height. Keep the first entry for each size.
        var sizes = new List<Resolution>(source);
        if (width > 0 && height > 0)
        {
            sizes.Add(new Resolution { width = width, height = height });
        }
        return sizes.GroupBy(r => new { r.width, r.height }).Select(group => group.First()).ToArray();
    }

    [HarmonyPrefix, HarmonyPatch(typeof(GameOptions), nameof(GameOptions.Start))]
    private static bool OpenOptions(GameOptions __instance)
    {
        // The original Start fires the dropdown callback and reapplies both prefab toggles.
        _options = __instance;
        DisplayChanged();
        return false;
    }

    internal static void DisplayChanged()
    {
        if (Screen.fullScreenMode == FullScreenMode.ExclusiveFullScreen)
        {
            Screen.fullScreenMode = FullScreenMode.FullScreenWindow;
            Plugin.Info("Changed exclusive fullscreen to borderless fullscreen.");
        }
        if (!_options || Screen.width <= 0 || Screen.height <= 0) return;

        var monitor = MonitorSize();
        var source = Screen.resolutions;
        var sizes = BuildList(source, monitor.width, monitor.height);
        var native = Array.FindIndex(sizes, r => r.width == monitor.width && r.height == monitor.height);
        var current = Array.FindIndex(sizes, r => r.width == Screen.width && r.height == Screen.height);
        if (current < 0)
        {
            current = sizes.Length;
            Array.Resize(ref sizes, current + 1);
            sizes[current] = new Resolution { width = Screen.width, height = Screen.height };
        }

        _options.resolutions = sizes;
        var dropdown = _options.resolutionDropdown;
        dropdown.ClearOptions();
        dropdown.m_Value = current;
        dropdown.AddOptions(sizes.Select(r => $"{r.width} x {r.height}").ToList());
        _options.fullscreenToggle.Set(Screen.fullScreen, false);
        _options.vSyncToggle.Set(QualitySettings.vSyncCount > 0, false);
        Plugin.Info($"Game Options lists {sizes.Length} sizes from {source.Length} modes. Monitor {monitor.width}x{monitor.height} is at index {native}. Selected {Screen.width}x{Screen.height} at index {current}, {Screen.fullScreenMode}, VSync {QualitySettings.vSyncCount}.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(GameOptions), nameof(GameOptions.SetFullscreen))]
    private static bool ChangeMode(bool isFullscreen)
    {
        var mode = isFullscreen ? FullScreenMode.FullScreenWindow : FullScreenMode.Windowed;
        Plugin.Info($"Game Options requested a change from {Screen.fullScreenMode} to {mode}.");
        Screen.fullScreenMode = mode;
        return false;
    }

    [HarmonyPostfix, HarmonyPatch(typeof(GameOptions), nameof(GameOptions.SetVSync))]
    private static void SaveVSync()
    {
        ApplyLimit("Game Options changed VSync");
        try
        {
            PlayerPrefs.SetInt(VSyncKey, QualitySettings.vSyncCount);
            PlayerPrefs.Save();
        }
        catch (PlayerPrefsException ex)
        {
            Plugin.Warn($"Could not save VSync. {ex.Message}");
        }
    }
}
