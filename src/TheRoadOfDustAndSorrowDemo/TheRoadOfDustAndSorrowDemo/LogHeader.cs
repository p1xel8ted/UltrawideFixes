using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using BepInEx.Bootstrap;
using static TheRoadOfDustAndSorrowDemo.Plugin;

namespace TheRoadOfDustAndSorrowDemo;

internal static class LogHeader
{
    [DllImport("ntdll.dll", EntryPoint = "wine_get_version", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr WineVersion();

    internal static void Write(string name, string version)
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        Report($"Starting {name} {version} ({build}, module {typeof(Plugin).Assembly.ManifestModule.ModuleVersionId}) with BepInEx {typeof(BaseUnityPlugin).Assembly.GetName().Version}.");
        try
        {
            var exe = Paths.ExecutablePath;
            using var reader = new BinaryReader(File.OpenRead(exe));
            reader.BaseStream.Position = 0x3c;
            reader.BaseStream.Position = reader.ReadInt32() + 8;
            var timestamp = DateTimeOffset.FromUnixTimeSeconds(reader.ReadUInt32());
            Report($"{Path.GetFileName(exe)} has file version {FileVersionInfo.GetVersionInfo(exe).FileVersion}, {reader.BaseStream.Length} bytes, PE timestamp {timestamp:yyyy-MM-dd HH:mm:ss} UTC.");
        }
        catch (Exception e)
        {
            Report($"Executable metadata unavailable ({e.GetType().Name}).");
        }
        var steam = File.Exists(Path.Combine(Application.dataPath, "Plugins", "x86_64", "steam_api64.dll"));
        Report($"Game reports application version {Application.version}, Unity {Application.unityVersion}, build {Application.buildGUID}. Steam library present: {steam}.");
        var platform = SystemInfo.operatingSystem;
        try
        {
            platform = $"Wine/Proton {Marshal.PtrToStringAnsi(WineVersion())} reporting {platform}";
        }
        catch (EntryPointNotFoundException) { /* Native Windows. */ }
        catch (DllNotFoundException) { /* No Wine runtime detected. */ }
        Report($"Running on {platform} with {SystemInfo.graphicsDeviceName} using {SystemInfo.graphicsDeviceType}.");
        ScreenState();
    }

    internal static void ScreenState()
    {
        var monitor = Display.main;
        Report($"Unity sees {Display.displays.Length} display(s), primary {monitor.systemWidth}x{monitor.systemHeight}, current refresh {Screen.currentResolution.refreshRateRatio.value:F2} Hz. Game is {Screen.width}x{Screen.height} in {Screen.fullScreenMode}.");
    }

    internal static void OtherMods(string guid)
    {
        var mods = Chainloader.PluginInfos.Values.Where(p => p.Metadata.GUID != guid)
            .Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToArray();
        Report(mods.Length == 0 ? "No other BepInEx plugins loaded." : $"Other BepInEx plugins are {string.Join(", ", mods)}.");
    }

    internal static void Install(string guid)
    {
        Harmony harmony;
        try
        {
            harmony = Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), guid);
        }
        catch (Exception e)
        {
            harmony = new Harmony(guid);
            var cause = e.GetBaseException();
            Report($"Harmony registration failed ({cause.GetType().Name}): {cause.Message.Replace(Paths.GameRootPath, ".").Replace(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "<profile>")}.");
        }
        var installed = harmony.GetPatchedMethods().ToArray();
        void Check(Type type, string method, string purpose)
        {
            var found = installed.Any(m => m.DeclaringType == type && m.Name == method);
            Report(found ? $"Patched {type.FullName}.{method} for {purpose}." :
                $"Missing hook at {type.FullName}.{method}. Disabled {purpose}.");
        }
        Check(typeof(UnityEngine.Experimental.Rendering.Universal.PixelPerfectCamera), nameof(UnityEngine.Experimental.Rendering.Universal.PixelPerfectCamera.UpdateCameraProperties), "full camera framing");
        Check(typeof(CameraFollowController), nameof(CameraFollowController.Start), "camera tracking bounds");
        Check(typeof(ConsoleCommands), nameof(ConsoleCommands.SetResolution), "borderless console resolutions");
        Check(typeof(UnityEngine.Rendering.VolumeManager), nameof(UnityEngine.Rendering.VolumeManager.OverrideData), "post-processing controls");
        Check(typeof(HUD.DisplayPanelManager), nameof(HUD.DisplayPanelManager.OpenPanel), "menu diagnostics");
        Check(typeof(VersionLabel), nameof(VersionLabel.Start), "title version diagnostics");
    }
}
