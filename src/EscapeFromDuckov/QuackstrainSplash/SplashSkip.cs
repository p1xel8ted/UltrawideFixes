using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using BepInEx;
using BepInEx.Logging;
using Mono.Cecil;

namespace QuackstrainSplash;

public static class SplashSkip
{
    private static readonly ManualLogSource Log = Logger.CreateLogSource("Duckov Splash");
    public static IEnumerable<string> TargetDLLs => Array.Empty<string>();
    public static void Patch(AssemblyDefinition assembly) { }

    // BeginSplashScreen in Duckov’s Windows Mono player. Match the initial
    // state setter and the following timer setup.
    private static readonly int[] Pattern =
    [
        0x48, 0x89, 0x5C, 0x24, 8, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6, 0xF9,
        0xB9, 1, 0, 0, 0, 0xE8, -1, -1, -1, -1, 0xE8, -1, -1, -1, -1,
        0x48, 0x8B, 0x1D, -1, -1, -1, -1, 0x48, 0x85, 0xDB
    ];

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool VirtualProtect(IntPtr address, UIntPtr length, uint protection, out uint previous);

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool FlushInstructionCache(IntPtr process, IntPtr address, UIntPtr length);

    private static bool Enabled()
    {
        var file = Path.Combine(Paths.ConfigPath, "p1xel8ted.escapefromduckov.ultrawide.cfg");
        if (!File.Exists(file)) return true;
        foreach (var line in File.ReadLines(file))
        {
            var parts = line.Split('=');
            if (parts.Length == 2 && parts[0].Trim() == "Skip Intro" && bool.TryParse(parts[1].Trim(), out var enabled)) return enabled;
        }
        return true;
    }

    public static void Initialize()
    {
        if (Environment.OSVersion.Platform != PlatformID.Win32NT || IntPtr.Size != 8) return;
        try
        {
            if (!Enabled())
            {
                Log.LogInfo("Skip Intro is off. Leaving Unity's splash enabled.");
                return;
            }
            using var process = Process.GetCurrentProcess();
            var player = process.Modules.Cast<ProcessModule>().FirstOrDefault(m => m.ModuleName.Equals("UnityPlayer.dll", StringComparison.OrdinalIgnoreCase));
            if (player == null)
            {
                Log.LogWarning("UnityPlayer.dll was not loaded. Leaving the splash enabled.");
                return;
            }
            var image = player.BaseAddress;
            var pe = Marshal.ReadInt32(image, 0x3c);
            var codeSize = Marshal.ReadInt32(image, pe + 28);
            var codeStart = Marshal.ReadInt32(image, pe + 44);
            if (codeStart < 0 || codeSize <= 0 || codeSize > player.ModuleMemorySize - codeStart) return;
            var text = new byte[codeSize];
            Marshal.Copy(image + codeStart, text, 0, text.Length);
            var count = 0;
            var offset = 0;
            for (var i = 0; i <= text.Length - Pattern.Length; i++)
            {
                if (text[i] != Pattern[0] || text[i + 1] != Pattern[1]) continue;
                var j = 2;
                while (j < Pattern.Length && (Pattern[j] < 0 || Pattern[j] == text[i + j])) { j++; }
                if (j != Pattern.Length) continue;
                offset = codeStart + i;
                count++;
            }
            if (count != 1)
            {
                Log.LogWarning($"Found {count} matches for BeginSplashScreen. Leaving the splash enabled.");
                return;
            }
            // Start in Unity's finished state (3). Preserve frame presentation.
            var address = image + offset + 14;
            var size = new UIntPtr(1);
            if (!VirtualProtect(address, size, 0x40, out var previous))
            {
                Log.LogWarning($"Splash change failed with Windows error {Marshal.GetLastWin32Error()}.");
                return;
            }
            try
            {
                Marshal.WriteByte(address, 3);
                if (!FlushInstructionCache(process.Handle, address, size)) { Log.LogWarning("Could not flush the splash instruction cache."); }
            }
            finally
            {
                if (!VirtualProtect(address, size, previous, out _)) { Log.LogWarning("Could not restore page protection."); }
            }
            Log.LogInfo($"One BeginSplashScreen match at UnityPlayer.dll+0x{offset:X}. Selected Unity’s cancellation path for this run.");
        }
        catch (Exception e) { Log.LogWarning($"Splash skip failed with {e.GetType().Name}."); }
    }
}
