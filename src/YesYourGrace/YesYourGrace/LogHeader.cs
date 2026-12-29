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
        var exe = Paths.ExecutablePath;
        try
        {
            using var reader = new BinaryReader(File.OpenRead(exe));
            reader.BaseStream.Position = 0x3c;
            reader.BaseStream.Position = reader.ReadInt32() + 8;
            var timestamp = new DateTime(1970, 1, 1).AddSeconds(reader.ReadUInt32());
            Plugin.Info($"{Path.GetFileName(exe)} version {FileVersionInfo.GetVersionInfo(exe).FileVersion} is " +
                        $"{reader.BaseStream.Length} bytes, built {timestamp:yyyy-MM-dd HH:mm:ss} UTC.");
        }
        catch (IOException)
        {
            Plugin.Warn("Could not read the game executable's build timestamp.");
        }
        var steam = File.Exists(Path.Combine(Application.dataPath, @"Plugins\steam_api.dll"));
        Plugin.Info($"Game version {Application.version} uses Unity {Application.unityVersion}, build {Application.buildGUID}. " +
                    $"Steam support is {(steam ? "present" : "absent")}.");
        Plugin.Info($"Running on {SystemVersion()} with {SystemInfo.graphicsDeviceName} using {SystemInfo.graphicsDeviceType}.");
    }
}
