using System.Diagnostics;
using System.Reflection.PortableExecutable;
using System.Runtime.InteropServices;
using BepInEx.Preloader.Core.Patching;

namespace NinthDawnSplashSkip;

[PatcherPluginInfo("p1xel8ted.ninthdawnremake.splashskip", "9th Dawn Remake Splash Skip", "0.1.0")]
public sealed class SplashSkip : BasePatcher
{
    private readonly Stopwatch _timer = Stopwatch.StartNew();

    private void Warn(string message)
    {
        Log.LogWarning($"[{_timer.Elapsed.TotalSeconds:F3}s] {message}");
    }

    // Unity chooses whether to draw the Valorware logo before the game's first scene.
    // Both branches initialize the display, passing true or false to the same function.
    private static readonly byte[] ShowLogo =
    [
        0x4C, 0x8B, 0x00, 0x33, 0xD2, 0x48, 0x8B, 0xC8, 0x41, 0xFF, 0x50, 0x30, 0x33, 0xC9, 0xC6, 0x05
    ];

    private static readonly byte[] BeginSplash =
    [
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6, 0xF9,
        0xB9, 0x01, 0x00, 0x00, 0x00, 0xE8
    ];

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool VirtualProtect(nint address, nuint length, uint protection, out uint previous);

    [DllImport("kernel32", SetLastError = true)]
    private static extern bool FlushInstructionCache(nint process, nint address, nuint length);

    private static int CallTarget(ReadOnlySpan<byte> code, int call)
    {
        return call + 5 + BitConverter.ToInt32(code.Slice(call + 1, 4));
    }

    private static bool IsSplashChoice(ReadOnlySpan<byte> code, int start)
    {
        if (start < 0 || start > code.Length - 54) return false;
        var show = code[start..];
        if (show[0] != 0xE8 || show[5] != 0x84 || show[6] != 0xC0 || show[7] != 0x74 ||
            show[9] != 0xB1 || show[10] != 1 || show[11] != 0xE8 || show[48] != 1 || show[49] != 0xE8) return false;

        var skip = start + 9 + (sbyte)show[8];
        if (skip < start + 54 || skip > code.Length - 14) return false;
        if (code[skip] != 0x33 || code[skip + 1] != 0xC9 || code[skip + 9] != 0xE8 ||
            CallTarget(code, start + 11) != CallTarget(code, skip + 9)) return false;

        var begin = CallTarget(code, start + 49);
        return (uint)begin < (uint)code.Length && code[begin..].StartsWith(BeginSplash);
    }

    // Unity also inlines this query in the splash completion and display setup paths.
    // Changing the startup branch alone leaves the renderer waiting for the logo.
    private static bool SameQuery(ReadOnlySpan<byte> code, int start, int query)
    {
        if (start < 0 || start > code.Length - 39 || query < 0 || query > code.Length - 39) return false;
        var check = code[start..];
        for (var i = 0; i <= 16; i += 16)
        {
            if (!check.Slice(i, 3).SequenceEqual(new byte[] { 0x48, 0x8B, 0x05 }) ||
                CallTarget(code, start + i + 2) != CallTarget(code, query + i + 2)) return false;
        }
        return check[7..].StartsWith(new byte[] { 0x80, 0xB8, 0x40, 1, 0, 0, 0, 0x75 }) &&
               check[23..].StartsWith(new byte[] { 0x80, 0xB8, 0xD0, 0, 0, 0, 0 });
    }

    public override unsafe void Initialize()
    {
        try
        {
            using var process = Process.GetCurrentProcess();
            var player = process.Modules.Cast<ProcessModule>().FirstOrDefault(module =>
                string.Equals(module.ModuleName, "UnityPlayer.dll", StringComparison.OrdinalIgnoreCase));
            if (player == null || !OperatingSystem.IsWindows() || !Environment.Is64BitProcess)
            {
                Warn("The Windows x64 Unity player was not found. The startup logo will play.");
                return;
            }

            using var pe = new PEReader((byte*)player.BaseAddress, player.ModuleMemorySize, isLoadedImage: true);
            var section = pe.PEHeaders.SectionHeaders.Single(s => s.Name == ".text");
            var text = pe.GetSectionData(section.VirtualAddress);
            var code = new ReadOnlySpan<byte>(text.Pointer, text.Length);
            var count = 0;
            var offset = 0;
            var cursor = 0;
            while (cursor < code.Length)
            {
                var index = code[cursor..].IndexOf(ShowLogo);
                if (index < 0) break;
                var start = cursor + index - 28;
                cursor += index + 1;
                if (!IsSplashChoice(code, start)) continue;
                offset = CallTarget(code, start);
                count++;
            }

            if (count != 1)
            {
                Warn($"Found {count} verified splash branches in UnityPlayer.dll. The logo will play.");
                return;
            }

            var sites = new List<int>();
            cursor = 0;
            byte[] compare = [0x80, 0xB8, 0x40, 1, 0, 0, 0, 0x75];
            while (cursor < code.Length)
            {
                var index = code[cursor..].IndexOf(compare);
                if (index < 0) break;
                var start = cursor + index - 7;
                cursor += index + 1;
                if (SameQuery(code, start, offset)) sites.Add(start);
            }
            var completion = false;
            var display = false;
            foreach (var i in sites)
            {
                completion |= i != offset && code[i + 30] == 0x74 && code[i + 31] + 16 == code[i + 15];
                display |= code[i + 30] == 0x75 && code[i + 15] == 16 && code[i + 31] == 12;
            }
            if (sites.Count != 3 || !sites.Contains(offset) ||
                !code[(offset + 30)..].StartsWith(new byte[] { 0x74, 3, 0x32, 0xC0, 0xC3, 0xB0, 1, 0xC3 }) ||
                !completion || !display)
            {
                Warn($"Found {sites.Count} splash queries but could not verify all three paths. The logo will play.");
                return;
            }
            var writable = new Dictionary<IntPtr, uint>();
            try
            {
                foreach (var site in sites)
                {
                    var ptr = player.BaseAddress + section.VirtualAddress + site;
                    if (!VirtualProtect(ptr, 32, 0x40, out var previous))
                    {
                        Warn($"Could not update splash settings (Windows error {Marshal.GetLastWin32Error()}).");
                        return;
                    }
                    writable.Add(ptr, previous);
                }
                foreach (var ptr in writable.Keys)
                {
                    // Follow each check's disabled path without changing saved player settings.
                    Marshal.WriteInt16(ptr + 14, unchecked((short)0x9090));
                    if (Marshal.ReadByte(ptr + 30) == 0x74)
                    {
                        Marshal.WriteInt16(ptr + 30, unchecked((short)0x9090));
                    }
                    else
                    {
                        Marshal.WriteByte(ptr + 30, 0xEB);
                    }
                    FlushInstructionCache(process.Handle, ptr, 32);
                    Log.LogInfo($"[{_timer.Elapsed.TotalSeconds:F3}s] Selected the no-logo path at UnityPlayer.dll+0x{ptr.ToInt64() - player.BaseAddress.ToInt64():X}.");
                }
            }
            finally
            {
                foreach (var entry in writable.Reverse())
                {
                    if (!VirtualProtect(entry.Key, 32, entry.Value, out _))
                    {
                        Warn($"Could not restore page protection (Windows error {Marshal.GetLastWin32Error()}).");
                    }
                }
            }
        }
        catch (Exception ex)
        {
            Warn($"Could not apply the splash skip ({ex.GetType().Name}).");
        }
    }
}
