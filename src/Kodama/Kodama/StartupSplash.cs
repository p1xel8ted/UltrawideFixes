using System.Runtime.InteropServices;
using UnityEngine.Rendering;

namespace Kodama;

internal static class StartupSplash
{
    private delegate void TimerProc(IntPtr window, uint message, UIntPtr id, uint time);
    private static readonly TimerProc Callback = StopSplash;
    private static UIntPtr timer;
    private static int attempts;

    [DllImport("user32.dll")]
    private static extern UIntPtr SetTimer(IntPtr window, UIntPtr id, uint milliseconds, TimerProc callback);

    [DllImport("user32.dll")]
    private static extern bool KillTimer(IntPtr window, UIntPtr id);

    // The splash starts after Awake and blocks Update. Unity still pumps window messages
    // on its main thread, where it is safe to cancel the splash.
    internal static void Begin()
    {
        if (Application.platform != RuntimePlatform.WindowsPlayer)
        {
            Plugin.LogLine($"Unity splash skip is unavailable on {Application.platform}.");
            return;
        }
        if (DisableBeforeFirstDraw()) return;
        timer = SetTimer(IntPtr.Zero, UIntPtr.Zero, 10, Callback);
        Plugin.LogLine(timer == UIntPtr.Zero ? "Unable to start splash timer." : "Waiting for the Unity startup splash.");
    }

    // Unity 6000.3.7f1 x64 reads PlayerSettings.m_ShowUnitySplashScreen immediately
    // before BeginSplashScreen. Verify that exact branch before touching the live setting.
    private static bool Fallback(string reason)
    {
        Plugin.LogLine($"Using splash cancellation timer because {reason}.");
        return false;
    }

    private static bool DisableBeforeFirstDraw()
    {
        if (IntPtr.Size != 8 || Application.unityVersion != "6000.3.7f1") return Fallback($"Unity {Application.unityVersion} ({IntPtr.Size * 8}-bit) does not match the supported build");
        using var process = System.Diagnostics.Process.GetCurrentProcess();
        var unity = process.Modules.Cast<System.Diagnostics.ProcessModule>()
            .FirstOrDefault(m => string.Equals(m.ModuleName, "UnityPlayer.dll", StringComparison.OrdinalIgnoreCase));
        const int check = 0x80F6A4;
        const int settings = 0x210F640;
        const int showSplash = 0x130;
        if (unity == null || unity.ModuleMemorySize < settings + IntPtr.Size) return Fallback($"UnityPlayer.dll is missing or too small ({unity?.ModuleMemorySize ?? 0} bytes)");
        byte[] expected = [0x48, 0x8B, 0x05, 0x95, 0xFF, 0x8F, 0x01, 0x44, 0x38, 0xA0, 0x30, 0x01, 0x00, 0x00, 0x74, 0x38, 0xB1, 0x01];
        var actual = new byte[expected.Length];
        Marshal.Copy(unity.BaseAddress + check, actual, 0, actual.Length);
        if (!actual.SequenceEqual(expected)) return Fallback($"UnityPlayer.dll+0x{check:X} did not match the {expected.Length}-byte splash check");
        var playerSettings = Marshal.ReadIntPtr(unity.BaseAddress + settings);
        if (playerSettings == IntPtr.Zero) return Fallback("player settings are unavailable");
        var value = Marshal.ReadByte(playerSettings, showSplash);
        if (value != 1) return Fallback($"the splash flag was {value}, expected 1");
        Marshal.WriteByte(playerSettings, showSplash, 0);
        Plugin.LogLine($"Verified the {expected.Length}-byte splash check at UnityPlayer.dll+0x{check:X}. Changed the startup splash flag from 1 to 0 before the first draw.");
        return true;
    }

    private static void StopSplash(IntPtr window, uint message, UIntPtr id, uint time)
    {
        if (id != timer) return;
        try
        {
            attempts++;
            SplashScreen.Stop(SplashScreen.StopBehavior.StopImmediate);
            if (attempts >= 200) { End(); }
        }
        catch (Exception e)
        {
            End();
            Plugin.LogLine($"Could not skip the Unity splash: {e.Message}");
        }
    }

    internal static void End()
    {
        if (timer == UIntPtr.Zero) return;
        KillTimer(IntPtr.Zero, timer);
        timer = UIntPtr.Zero;
        Plugin.LogLine($"Stopped startup splash timer after {attempts} cancellation requests.");
    }
}
