using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using BepInEx;
using BepInEx.Logging;
using Mono.Cecil;

namespace AnodeHeartSplashSkip;

// The "Made with Unity" and studio logo at start-up are Unity's own splash screen. Unity decides whether to
// show it before any plugin loads, so it has to be switched off from here, while BepInEx is still starting.
public static class SplashSkip
{
    private const string FixConfigFile = "p1xel8ted.anodeheart.ultrawide.cfg";

    // PlayerSettingsSplashScreen::GetShowUnitySplashScreen in the UnityPlayer.dll the game ships
    // (Unity 2019.4.28f1, 64-bit). Everything in Unity that asks "is there a splash screen" goes through it.
    private const int ShowUnitySplashScreen = 0x789D30;

    private static readonly byte[] Expected =
    [
        0x48, 0x83, 0xEC, 0x28, 0x80, 0x79, 0x08, 0x00, 0x75, 0x1A, 0xB9, 0x0A, 0x00, 0x00, 0x00, 0xE8,
        0x7C, 0xC1, 0xE0, 0xFF, 0x80, 0xB8, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x74, 0x07, 0x32, 0xC0
    ];

    // xor al, al; ret: answer "no" straight away.
    private static readonly byte[] ReturnFalse = [0x32, 0xC0, 0xC3];

    private const uint PageExecuteReadWrite = 0x40;

    private static readonly ManualLogSource Log = Logger.CreateLogSource("Anode Heart Splash Skip");

    // BepInEx wants a list of game files to patch; this patcher changes none.
    public static IEnumerable<string> TargetDLLs { get; } = [];

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool VirtualProtect(IntPtr address, UIntPtr size, uint newProtect, out uint oldProtect);

    public static void Patch(AssemblyDefinition assembly)
    {
    }

    // The fix's own Skip Intro setting, so one switch covers both skips. It is read as plain text:
    // opening the file as a second config would make the settings menu list the fix twice.
    private static bool SkipIntro()
    {
        var path = Path.Combine(Paths.ConfigPath, FixConfigFile);
        if (!File.Exists(path)) return true;

        foreach (var line in File.ReadAllLines(path))
        {
            var parts = line.Split('=');
            if (parts.Length == 2 && parts[0].Trim() == "Skip Intro")
            {
                return !string.Equals(parts[1].Trim(), "false", StringComparison.OrdinalIgnoreCase);
            }
        }

        return true;
    }

    public static void Initialize()
    {
        if (!SkipIntro()) return;

        var unityPlayer = Process.GetCurrentProcess().Modules.Cast<ProcessModule>()
            .FirstOrDefault(m => string.Equals(m.ModuleName, "UnityPlayer.dll", StringComparison.OrdinalIgnoreCase));
        if (unityPlayer == null)
        {
            Log.LogInfo("UnityPlayer.dll is not loaded (not Windows?), the Unity logo will play.");
            return;
        }

        var address = unityPlayer.BaseAddress + ShowUnitySplashScreen;
        var found = new byte[Expected.Length];
        if (ShowUnitySplashScreen + found.Length <= unityPlayer.ModuleMemorySize)
        {
            Marshal.Copy(address, found, 0, found.Length);
        }

        if (!found.SequenceEqual(Expected))
        {
            Log.LogWarning("The game's Unity version has changed, the Unity logo will play until the fix is updated.");
            return;
        }

        if (!VirtualProtect(address, (UIntPtr)ReturnFalse.Length, PageExecuteReadWrite, out var oldProtect))
        {
            Log.LogWarning($"Could not change UnityPlayer.dll (error {Marshal.GetLastWin32Error()}), the Unity logo will play.");
            return;
        }

        Marshal.Copy(ReturnFalse, 0, address, ReturnFalse.Length);
        VirtualProtect(address, (UIntPtr)ReturnFalse.Length, oldProtect, out _);
        Log.LogInfo("Unity's splash screen is switched off.");
    }
}
