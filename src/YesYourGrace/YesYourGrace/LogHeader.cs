using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;

namespace YesYourGrace;

internal static class LogHeader
{
    [DllImport("ntdll.dll", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr wine_get_version();

    private static string SystemVersion()
    {
        if (Application.platform != RuntimePlatform.WindowsPlayer) return SystemInfo.operatingSystem;
        try
        {
            return "Wine " + Marshal.PtrToStringAnsi(wine_get_version());
        }
        catch (EntryPointNotFoundException)
        {
            const string key = @"HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion";
            var build = Microsoft.Win32.Registry.GetValue(key, "CurrentBuildNumber", "unknown");
            return $"Windows build {build}";
        }
        catch (DllNotFoundException)
        {
            return SystemInfo.operatingSystem;
        }
    }

    internal static void Write(string name, string version)
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        Plugin.Info($"Loading {name} {version} ({build}) with BepInEx {typeof(BaseUnityPlugin).Assembly.GetName().Version}.");
        Plugin.Info($"Game version {Application.version} uses Unity {Application.unityVersion}, build {Application.buildGUID}.");
        Plugin.Info($"Running on {SystemVersion()} with {SystemInfo.graphicsDeviceName} using {SystemInfo.graphicsDeviceType}.");
        var exe = Paths.ExecutablePath;
        try
        {
            if (Application.platform != RuntimePlatform.WindowsPlayer)
            {
                Plugin.Info($"{Path.GetFileName(exe)} is {new FileInfo(exe).Length} bytes.");
                return;
            }
            var steam = File.Exists(Path.Combine(Application.dataPath, @"Plugins\steam_api.dll"));
            Plugin.Info($"Steam support is {(steam ? "present" : "absent")}.");
            using var reader = new BinaryReader(File.OpenRead(exe));
            reader.BaseStream.Position = 0x3c;
            reader.BaseStream.Position = reader.ReadInt32() + 8;
            var timestamp = new DateTime(1970, 1, 1).AddSeconds(reader.ReadUInt32());
            Plugin.Info($"{Path.GetFileName(exe)} version {FileVersionInfo.GetVersionInfo(exe).FileVersion} is " +
                        $"{reader.BaseStream.Length} bytes, built {timestamp:yyyy-MM-dd HH:mm:ss} UTC.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            Plugin.Warn("Could not read the game executable details.");
        }
    }
}
