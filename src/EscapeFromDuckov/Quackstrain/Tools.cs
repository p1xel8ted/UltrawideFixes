using System.IO;
using System.Diagnostics;
using System.Runtime.InteropServices;

namespace Quackstrain;

internal static class Tools
{
    [DllImport("ntdll.dll")]
    private static extern IntPtr wine_get_version();

    internal static BepInEx.Logging.ManualLogSource Source;
    internal static void Log(string text) => Source.LogInfo($"[{Time.realtimeSinceStartup:F2}s] {text}");

    internal static void Header()
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        var version = typeof(Plugin).Assembly.GetName().Version.ToString(3);
        Log($"Duckov Ultra-Wide {version} {build} loaded by BepInEx {typeof(BaseUnityPlugin).Assembly.GetName().Version} with Harmony {typeof(Harmony).Assembly.GetName().Version}.");
        try
        {
            using var process = Process.GetCurrentProcess();
            var file = new FileInfo(process.MainModule.FileName);
            var store = File.Exists(Path.Combine(file.DirectoryName, "..", "..", "appmanifest_3167020.acf")) ? "Steam" : "unknown store";
            Log($"{file.Name} {process.MainModule.FileVersionInfo.FileVersion} is {file.Length} bytes, modified {file.LastWriteTimeUtc:u} ({store}).");
        }
        catch (Exception e) { Log($"Executable details unavailable ({e.GetType().Name})."); }
        var os = SystemInfo.operatingSystem;
        if (Application.platform == RuntimePlatform.WindowsPlayer)
        {
            try { os += " Wine " + Marshal.PtrToStringAnsi(wine_get_version()); }
            catch (EntryPointNotFoundException) { }
            catch (DllNotFoundException) { }
        }
        Log($"Game {Application.version} uses Unity {Application.unityVersion}, build {Application.buildGUID}, on {os}, {SystemInfo.graphicsDeviceName} via {SystemInfo.graphicsDeviceType}.");
        Log($"BepInEx plugins are [{string.Join(", ", BepInEx.Bootstrap.Chainloader.PluginInfos.Keys)}].");
    }

    internal static void DisplayInfo()
    {
        var display = Display.main;
        Log($"Main monitor is {display.systemWidth}x{display.systemHeight} at {Screen.currentResolution.refreshRateRatio.value:F2} Hz across {Display.displays.Length} display(s). Game is {Screen.width}x{Screen.height} {Screen.fullScreenMode}, VSync {QualitySettings.vSyncCount}, target {Application.targetFrameRate} fps.");
    }
}
