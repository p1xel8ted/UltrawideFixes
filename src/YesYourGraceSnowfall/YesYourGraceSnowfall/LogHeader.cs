using System.Diagnostics;
using System.Runtime.InteropServices;
using BAN.Input;
using Cinemachine;
using UnityEngine.Rendering;
using YYG2;
using YYG2.Core;
using static YesYourGraceSnowfall.Plugin;

namespace YesYourGraceSnowfall;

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
        var loader = FileVersionInfo.GetVersionInfo(typeof(Paths).Assembly.Location).ProductVersion;
        Info($"Starting {name} {version} ({build}) with BepInEx {loader}.");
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
        var steam = File.Exists(Path.Combine(Application.dataPath, "Plugins", "x86_64", "steam_api64.dll"));
        Info($"Snowfall reports version {Application.version}, Unity {Application.unityVersion}, build {Application.buildGUID}. Steam library present: {steam}.");
        var platform = SystemInfo.operatingSystem;
        try
        {
            platform = $"Wine/Proton {Marshal.PtrToStringAnsi(WineVersion())} reporting {platform}";
        }
        catch (EntryPointNotFoundException) { /* Native Windows. */ }
        catch (DllNotFoundException) { /* No Wine runtime detected. */ }
        Info($"Running on {platform} with {SystemInfo.graphicsDeviceName} using {SystemInfo.graphicsDeviceType}.");
        ScreenState();
    }

    internal static void ScreenState()
    {
        var monitor = Display.main;
        Info($"Unity sees {Display.displays.Length} display(s), primary {monitor.systemWidth}x{monitor.systemHeight}, current refresh {Screen.currentResolution.refreshRateRatio.value:F2} Hz. Game is {Screen.width}x{Screen.height} in {Screen.fullScreenMode}.");
    }

    internal static void OtherMods()
    {
        var mods = IL2CPPChainloader.Instance.Plugins.Values.Where(p => p.Instance is not Plugin)
            .Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToArray();
        Info(mods.Length == 0 ? "No other BepInEx plugins loaded." : $"Other BepInEx plugins are {string.Join(", ", mods)}.");
    }

    internal static void Hooks(Harmony harmony)
    {
        var installed = harmony.GetPatchedMethods().ToArray();
        void Check(Type type, string method, string purpose)
        {
            var found = installed.Any(m => m.DeclaringType == type && m.Name == method);
            Info(found ? $"Patched {type.FullName}.{method} for {purpose}." :
                $"Missing hook at {type.FullName}.{method}. Cannot apply {purpose}.");
        }
        Check(typeof(BAN.UI.Screen), nameof(BAN.UI.Screen.Setup), "panel layout and logo skipping");
        Check(typeof(BuildVersionScreen), nameof(BuildVersionScreen.SetupLabel), "menu version reporting");
        Check(typeof(TitleState), nameof(TitleState._OnStateSetup_b__2_0), "the Configuration Manager key");
        Check(typeof(TitleState), nameof(TitleState.CheckLogin), "title screen input");
        Check(typeof(BANEventSystem), "get_BANCurrent", "the game's input while Configuration Manager is open");
        Check(typeof(BANEventSystem), nameof(BANEventSystem.Initialise), "startup display settings");
        Check(typeof(BANEventSystem), nameof(BANEventSystem.SetFullScreenMode), "borderless fullscreen");
        Check(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateFullScreenMode), "screen mode choices");
        Check(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateScreenResolution), "monitor resolution");
        Check(typeof(GameConfiguration), nameof(GameConfiguration.UpdateApplicationFrameRate), "frame rate after settings changes");
        Check(typeof(LoadingState), nameof(LoadingState.OnStateSetup), "frame rate while loading");
        Check(typeof(CinemachineBrain), nameof(CinemachineBrain.ProcessActiveCamera), "gameplay framing");
        Check(typeof(VolumeComponent), nameof(VolumeComponent.Override), "post-processing controls");
    }
}
