using System.Diagnostics;
using System.Runtime.InteropServices;
using UnityEngine.Events;

namespace KazeWildMasks;

internal static class Diagnostics
{
    private static readonly Stopwatch Clock = Stopwatch.StartNew();
    private static readonly HashSet<string> Seen = new();

    [DllImport("ntdll.dll", EntryPoint = "wine_get_version", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr WineVersion();

    internal static void Info(string message) => Plugin.Logger.LogInfo($"[{Clock.Elapsed.TotalSeconds:F2}s] {message}");

    internal static void Once(string key, string message)
    {
        if (Seen.Add(key))
        {
            Info(message);
        }
    }

    internal static void Start(Plugin plugin)
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        var metadata = MetadataHelper.GetMetadata(plugin);
        var loader = FileVersionInfo.GetVersionInfo(typeof(Paths).Assembly.Location).ProductVersion;
        Info($"Starting {metadata.Name} {metadata.Version} ({build}) with BepInEx {loader}.");
        LogExecutable();

        var steam = File.Exists(Path.Combine(Application.dataPath, "Plugins", "x86_64", "steam_api64.dll"));
        Info($"Kaze reports version {Application.version}, Unity {Application.unityVersion}, build {Application.buildGUID}. Steam library present: {steam}.");
        var platform = SystemInfo.operatingSystem;
        try
        {
            platform = $"Wine/Proton {Marshal.PtrToStringAnsi(WineVersion())} reporting {platform}";
        }
        catch (EntryPointNotFoundException) { /* Native Windows. */ }
        catch (DllNotFoundException) { /* No Wine runtime detected. */ }
        Info($"Running on {platform} with {SystemInfo.graphicsDeviceName} using {SystemInfo.graphicsDeviceType}.");
        foreach (var entry in plugin.Config)
        {
            Info($"Setting [{entry.Key.Section}] {entry.Key.Key} is {entry.Value.BoxedValue}.");
        }
        plugin.Config.SettingChanged += (_, e) =>
        {
            var entry = e.ChangedSetting;
            Info($"Setting [{entry.Definition.Section}] {entry.Definition.Key} changed to {entry.BoxedValue}.");
        };
        SceneManager.add_sceneLoaded((UnityAction<Scene, LoadSceneMode>)SceneLoaded);
        plugin.AddComponent<DisplayMonitor>();
    }

    private static void SceneLoaded(Scene scene, LoadSceneMode mode) => Info($"Loaded scene {scene.name} in {mode} mode.");

    private static void LogExecutable()
    {
        try
        {
            var exe = Paths.ExecutablePath;
            using var reader = new BinaryReader(File.OpenRead(exe));
            reader.BaseStream.Position = 0x3c;
            reader.BaseStream.Position = reader.ReadInt32() + 8;
            var timestamp = DateTimeOffset.FromUnixTimeSeconds(reader.ReadUInt32());
            Info($"{Path.GetFileName(exe)} has version {FileVersionInfo.GetVersionInfo(exe).FileVersion}, {reader.BaseStream.Length} bytes, PE timestamp {timestamp:yyyy-MM-dd HH:mm:ss} UTC.");
        }
        catch (Exception e)
        {
            Info($"Executable metadata unavailable ({e.GetType().Name}).");
        }
    }
}

public class DisplayMonitor(IntPtr ptr) : MonoBehaviour(ptr)
{
    private (int Width, int Height, FullScreenMode Mode) _window;
    private (int Width, int Height, int Count, int Refresh) _display;
    private float _nextCheck;

    private void Awake() => LogDisplay();

    private void LateUpdate() => Patches.CheckFlash();

    // Let the chainloader finish before listing the other plugins.
    private void Start()
    {
        var mods = IL2CPPChainloader.Instance.Plugins.Values.Where(p => p.Instance is not Plugin)
            .Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToArray();
        Diagnostics.Info(mods.Length == 0 ? "No other BepInEx plugins loaded." : $"Other BepInEx plugins are {string.Join(", ", mods)}.");
    }

    private void Update()
    {
        Patches.CheckDisplay();
        LogDisplay();
    }

    private void LogDisplay()
    {
        var window = (Screen.width, Screen.height, Screen.fullScreenMode);
        if (window == _window && Time.unscaledTime < _nextCheck) return;

        _nextCheck = Time.unscaledTime + 1f;
        var monitor = Display.main;
        var display = (monitor.systemWidth, monitor.systemHeight, Display.displays.Length, Screen.currentResolution.refreshRate);
        if (window == _window && display == _display) return;

        _window = window;
        _display = display;
        Diagnostics.Info($"Unity sees {_display.Count} display(s), primary {_display.Width}x{_display.Height}, current refresh {_display.Refresh} Hz. Game is {_window.Width}x{_window.Height} in {_window.Mode}.");
    }
}
