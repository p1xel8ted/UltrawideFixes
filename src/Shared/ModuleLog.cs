using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

// Compiled into the active plugin by PrepareHookChecks. No Unity calls on the worker.
internal sealed class UltrawideModuleLog
{
    private static readonly string[,] Rules = {
        /* ModuleRules.inc */
    };
    private static int started;
    private readonly Action<string> write;
    private readonly HashSet<string> seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    private readonly StringBuilder matches = new StringBuilder();
    private readonly List<KeyValuePair<string, string>> files = new List<KeyValuePair<string, string>>();
    private string game;
    private string system;
    private string wow;
    private string own;

    private UltrawideModuleLog(Action<string> log) { write = log; }

    internal static void Start(Action<string> log)
    {
        try
        {
            if (Environment.OSVersion.Platform != PlatformID.Win32NT ||
                Interlocked.Exchange(ref started, 1) != 0) return;
            var worker = new Thread(new UltrawideModuleLog(log).Run);
            worker.IsBackground = true;
            worker.Start();
        }
        catch (Exception) { }
    }

    private void Log(string line)
    {
        try { write(line); } catch (Exception) { }
    }

    [DllImport("kernel32.dll")] private static extern IntPtr GetCurrentProcess();
    [DllImport("kernel32.dll")] private static extern bool K32EnumProcessModules(IntPtr process, [Out] IntPtr[] modules, int size, out int bytes);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern int GetModuleFileNameW(IntPtr module, StringBuilder text, int size);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern int GetSystemWow64DirectoryW(StringBuilder text, int size);
    [DllImport("kernel32.dll")] private static extern bool GetModuleHandleExW(int flags, IntPtr address, out IntPtr module);
    [DllImport("kernel32.dll")] private static extern bool FreeLibrary(IntPtr module);
    [DllImport("kernel32.dll", ExactSpelling = true)] private static extern IntPtr GetProcAddress(IntPtr module, string name);

    private static string ModulePath(IntPtr module)
    {
        var path = new StringBuilder(1024);
        int n = GetModuleFileNameW(module, path, path.Capacity);
        return n > 0 && n < path.Capacity ? path.ToString() : "";
    }

    private void Run()
    {
        try
        {
            var clock = Stopwatch.StartNew();
            string exe = ModulePath(IntPtr.Zero);
            game = Path.GetDirectoryName(exe);
            system = Environment.SystemDirectory;
            var buffer = new StringBuilder(1024);
            if (GetSystemWow64DirectoryW(buffer, buffer.Capacity) > 0) wow = buffer.ToString();
            own = typeof(UltrawideModuleLog).Assembly.Location;
            Inspect(exe, null, true);
            Inspect(own, null, true);
            foreach (int time in new[] { 0, 2000, 10000 })
            {
                long wait = time - clock.ElapsedMilliseconds;
                if (wait > 0) Thread.Sleep((int)wait);
                Snapshot();
                if (files.Count == 0) continue;

                // Give the loader prefix a caption and keep each scan in one log entry.
                var details = new StringBuilder(time == 0 ? "Startup module scan" :
                    "Module scan after " + time / 1000 + " seconds");
                if (matches.Length != 0)
                {
                    details.AppendLine().AppendLine()
                        .Append(time == 0 ? "=== Detected tools and mods ===" : "=== New modules ===")
                        .Append(matches);
                    matches.Length = 0;
                }
                details.AppendLine().AppendLine().Append("=== File details and SHA-256 ===");
                foreach (var file in files)
                {
                    details.AppendLine().Append(file.Value);
                    details.AppendLine().Append(Hash(file.Key));
                }
                Log(details.ToString());
                files.Clear();
            }
        }
        catch (Exception e) { Log("Module diagnostics unavailable (" + e.GetType().Name + ")"); }
    }

    private void Snapshot()
    {
        var modules = new IntPtr[1024];
        int bytes;
        if (K32EnumProcessModules(GetCurrentProcess(), modules, modules.Length * IntPtr.Size, out bytes))
        {
            for (int i = 0; i < Math.Min(modules.Length, bytes / IntPtr.Size); ++i)
            {
                IntPtr module;
                if (!GetModuleHandleExW(4, modules[i], out module)) continue;
                string path;
                string label = null;
                try
                {
                    path = ModulePath(module);
                    if (seen.Contains(path)) continue;
                    if (Has(module, "ReShadeRegisterAddon", "ReShadeUnregisterAddon")) label = "ReShade loaded";
                    else if (Has(module, "SK_GetDLLRole", "SK_GetCommandProcessor")) label = "Special K loaded";
                }
                finally { FreeLibrary(module); }
                Inspect(path, label, false);
            }
        }
        // Mono can load assemblies without mapping them as Windows modules.
        foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
        {
            try { Inspect(assembly.Location, null, false); }
            catch (Exception) { } // Dynamic or in-memory assembly
        }
    }

    private static bool Has(IntPtr module, string first, string second)
    {
        return GetProcAddress(module, first) != IntPtr.Zero && GetProcAddress(module, second) != IntPtr.Zero;
    }

    private static string Match(string name, string product)
    {
        string exact = null;
        for (int i = 0; i < Rules.GetLength(0); ++i)
        {
            string value = Rules[i, 1];
            if (Rules[i, 0] == "name")
            {
                if (name.Equals(value, StringComparison.OrdinalIgnoreCase)) exact = Rules[i, 2];
            }
            else if (name.IndexOf(value, StringComparison.OrdinalIgnoreCase) >= 0 ||
                     product.IndexOf(value, StringComparison.OrdinalIgnoreCase) >= 0) return Rules[i, 2];
        }
        return exact;
    }

    private static string Clean(string text)
    {
        if (String.IsNullOrEmpty(text) || text.Length > 128 || text.IndexOfAny("\\/:\r\n\t".ToCharArray()) >= 0)
            return "unknown";
        return text;
    }

    private void Inspect(string path, string label, bool required)
    {
        if (String.IsNullOrEmpty(path) || !seen.Add(path)) return;
        string name = Path.GetFileName(path);
        string folder = Path.GetDirectoryName(path);
        var comparer = StringComparer.OrdinalIgnoreCase;
        string location = comparer.Equals(folder, game) ? "game" :
            (comparer.Equals(folder, system) || comparer.Equals(folder, wow)) ? "system" : "other";
        string ext = Path.GetExtension(name).ToLowerInvariant();
        bool addon = ext == ".addon" || ext == ".addon32" || ext == ".addon64";
        if (!required && label == null && !addon && ext != ".asi" && ext != ".dll") return;
        if (!required && label == null && location == "system" && Match(name, "") == null) return;
        string product = "unknown", version = "unknown";
        try
        {
            var info = FileVersionInfo.GetVersionInfo(path);
            product = Clean(info.ProductName);
            version = Clean(info.FileVersion);
        }
        catch (Exception) { }
        if (!required && label == null)
        {
            string match = Match(name, product);
            if (name.StartsWith("renodx", StringComparison.OrdinalIgnoreCase)) label = "RenoDX loaded (filename)";
            else if (addon) label = "ReShade add-on loaded (extension)";
            else if (comparer.Equals(name, "SpecialK.dll") || comparer.Equals(name, "SpecialK64.dll") ||
                     comparer.Equals(name, "SpecialK32.dll")) label = "Possible Special K (filename)";
            else if (match != null) label = "Module match (" + match + ")";
            else if (ext == ".asi") label = "Mod loaded";
            else if (location == "game" && IsProxy(name)) label = "Local loader";
            else return;
        }
        if (label != null) matches.AppendLine().Append(label).Append(": ").Append(name);
        files.Add(new KeyValuePair<string, string>(path,
            "File: " + name + " | location=" + location + " | product=" + product + " | version=" + version));
    }

    private static bool IsProxy(string name)
    {
        foreach (string proxy in new[] { "winmm.dll", "dinput8.dll", "version.dll", "dsound.dll", "winhttp.dll",
            "wininet.dll", "dinput.dll", "xinput1_1.dll", "xinput1_2.dll", "xinput1_3.dll", "xinput1_4.dll",
            "xinput9_1_0.dll", "xinputuap.dll" })
            if (String.Equals(name, proxy, StringComparison.OrdinalIgnoreCase)) return true;
        return false;
    }

    private static string Hash(string path)
    {
        string digest = "unavailable";
        try
        {
            using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete,
                                               65536, FileOptions.SequentialScan))
            using (var sha = SHA256.Create())
                digest = BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "").ToLowerInvariant();
        }
        catch (Exception) { }
        return "SHA-256 " + Path.GetFileName(path) + ": " + digest;
    }
}
