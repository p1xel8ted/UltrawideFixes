using System.Diagnostics;
using System.Runtime.InteropServices;
using BepInEx.Bootstrap;

namespace WildWoods;

// Writes what a bug report needs at start-up: the fix, the loader, the game, the system, the display,
// every setting and the other mods. Nothing personal: no user name, machine name or full paths.
internal static class LogHeader
{
    private static string _lastDisplay;

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi)]
    private static extern IntPtr GetModuleHandleA(string name);

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi)]
    private static extern IntPtr GetProcAddress(IntPtr module, string name);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate IntPtr WineGetVersion();

    internal static void Write(string name, string version, Harmony harmony)
    {
#if DEBUG
        const string build = "Debug";
#else
        const string build = "Release";
#endif
        Plugin.LogLine($"Fix: {name} {version} ({build})");
        Plugin.LogLine($"Loader: BepInEx {typeof(BaseUnityPlugin).Assembly.GetName().Version}");

        var exe = Process.GetCurrentProcess().MainModule?.FileName;
        if (exe != null && File.Exists(exe))
        {
            var info = FileVersionInfo.GetVersionInfo(exe);
            Plugin.LogLine($"Game: {Path.GetFileName(exe)} {info.FileVersion}, {new FileInfo(exe).Length} bytes, built {BuildTime(exe):yyyy-MM-dd HH:mm} UTC");
        }
        Plugin.LogLine($"Game version {Application.version}, Unity {Application.unityVersion}, build {Application.buildGUID}, store {Store()}");

        Plugin.LogLine($"System: {Environment.OSVersion.VersionString}{Wine()}");
        Plugin.LogLine($"GPU: {SystemInfo.graphicsDeviceName}, {SystemInfo.graphicsDeviceType}");
        WriteDisplay();

        foreach (var pair in Plugin.ConfigFile.OrderBy(p => p.Key.Section))
        {
            Plugin.LogLine($"Setting: [{pair.Key.Section}] {pair.Key.Key} = {pair.Value.BoxedValue}");
        }

        var others = Chainloader.PluginInfos.Values.Where(p => p.Instance is not Plugin).Select(p => $"{p.Metadata.Name} {p.Metadata.Version}").ToList();
        Plugin.LogLine($"Other mods: {(others.Count > 0 ? string.Join(", ", others) : "none")}");

        foreach (var method in harmony.GetPatchedMethods())
        {
            Plugin.LogLine($"Patched: {method.DeclaringType?.FullName}.{method.Name}");
        }
    }

    // Logs the screen again whenever its size or window mode changes.
    internal static void WriteDisplay()
    {
        var refresh = Screen.currentResolution.refreshRateRatio.value;
        var display = $"Display: monitor {Display.main.systemWidth}x{Display.main.systemHeight}, {Display.displays.Length} monitor(s), game {Screen.width}x{Screen.height} {Screen.fullScreenMode} at {refresh:F0} Hz";
        if (display == _lastDisplay) return;

        _lastDisplay = display;
        Plugin.LogLine(display);
    }

    // The link time stamp in the exe's header.
    private static DateTime BuildTime(string exe)
    {
        var bytes = new byte[4096];
        using (var file = File.OpenRead(exe))
        {
            file.Read(bytes, 0, bytes.Length);
        }
        var header = BitConverter.ToInt32(bytes, 0x3C);
        var seconds = BitConverter.ToUInt32(bytes, header + 8);
        return DateTimeOffset.FromUnixTimeSeconds(seconds).UtcDateTime;
    }

    private static string Store()
    {
        var folder = Paths.GameRootPath;
        if (File.Exists(Path.Combine(folder, "MicrosoftGame.config"))) return "Game Pass";
        var plugins = Path.Combine(Application.dataPath, "Plugins");
        bool Has(string file) => Directory.Exists(plugins) && Directory.GetFiles(plugins, file, SearchOption.AllDirectories).Length > 0;
        if (Has("steam_api*.dll")) return "Steam";
        if (Has("Galaxy*.dll")) return "GOG";
        if (Has("EOSSDK*.dll")) return "Epic";
        return "unknown";
    }

    private static string Wine()
    {
        var ntdll = GetModuleHandleA("ntdll.dll");
        var address = ntdll == IntPtr.Zero ? IntPtr.Zero : GetProcAddress(ntdll, "wine_get_version");
        if (address == IntPtr.Zero) return "";

        var getVersion = Marshal.GetDelegateForFunctionPointer<WineGetVersion>(address);
        return $", Wine/Proton {Marshal.PtrToStringAnsi(getVersion())}";
    }
}
