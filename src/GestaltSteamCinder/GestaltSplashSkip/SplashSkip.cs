using System.Diagnostics;
using System.Runtime.InteropServices;
using BepInEx;
using BepInEx.Preloader.Core.Patching;

namespace GestaltSplashSkip;

// The Unity logo and the publisher logos are Unity's own splash screen. Unity decides whether to show it
// before any scene or mod is loaded, so it has to be switched off from here, while BepInEx is still starting.
[PatcherPluginInfo("p1xel8ted.gestaltsteamcinder.splashskip", "Gestalt: Steam & Cinder Splash Skip", "0.1.2")]
public class SplashSkip : BasePatcher
{
    private const string FixConfigFile = "p1xel8ted.gestaltsteamcinder.ultrawide.cfg";

    // PlayerSettingsSplashScreen::GetShowUnitySplashScreen in the UnityPlayer.dll the game ships
    // (Unity 2021.3.29f1, 32-bit). Everything in Unity that asks "is there a splash screen" goes through it.
    private const int ShowUnitySplashScreen = 0x3D5540;

    private static readonly byte[] Expected =
    [
        0x80, 0x79, 0x04, 0x00, 0x75, 0x0E, 0xE8, 0xD5, 0xCF, 0x77, 0x00, 0x80,
        0x78, 0x7C, 0x00, 0x74, 0x03, 0x32, 0xC0, 0xC3, 0xB0, 0x01, 0xC3
    ];

    // xor al, al; ret: answer "no" straight away.
    private static readonly byte[] ReturnFalse = [0x32, 0xC0, 0xC3];

    private const uint PageExecuteReadWrite = 0x40;

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool VirtualProtect(IntPtr address, UIntPtr size, uint newProtect, out uint oldProtect);

    // The same setting the fix shows in its own menu, so one switch covers both skips. It is read as
    // plain text: opening the file as a second config makes the settings menu list the fix twice and fail.
    private static bool SkipIntroLogos()
    {
        var path = Path.Combine(Paths.ConfigPath, FixConfigFile);
        if (!File.Exists(path)) return true;

        foreach (var line in File.ReadLines(path))
        {
            var parts = line.Split('=');
            if (parts.Length == 2 && parts[0].Trim() == "Skip Intro Logos")
            {
                return !string.Equals(parts[1].Trim(), "false", StringComparison.OrdinalIgnoreCase);
            }
        }

        return true;
    }

    public override void Initialize()
    {
        if (!SkipIntroLogos()) return;

        var unityPlayer = Process.GetCurrentProcess().Modules.Cast<ProcessModule>()
            .FirstOrDefault(m => string.Equals(m.ModuleName, "UnityPlayer.dll", StringComparison.OrdinalIgnoreCase));
        if (unityPlayer == null)
        {
            Log.LogWarning("UnityPlayer.dll is not loaded, the logos will play.");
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
            Log.LogWarning("The game's Unity version has changed, the logos will play until the fix is updated.");
            return;
        }

        if (!VirtualProtect(address, (UIntPtr)ReturnFalse.Length, PageExecuteReadWrite, out var oldProtect))
        {
            Log.LogWarning($"Could not change UnityPlayer.dll (error {Marshal.GetLastWin32Error()}), the logos will play.");
            return;
        }

        Marshal.Copy(ReturnFalse, 0, address, ReturnFalse.Length);
        VirtualProtect(address, (UIntPtr)ReturnFalse.Length, oldProtect, out _);
        Log.LogInfo("Unity's splash screen is switched off.");
    }
}
