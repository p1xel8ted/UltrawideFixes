using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using BepInEx;
using BepInEx.Bootstrap;
using BepInEx.Logging;
using BepInEx.NET.Common;
using BepInEx.Preloader.Core;
using BepInEx.Preloader.Core.Logging;

namespace BepInExLoader;

// Game.exe.config names this class, so .NET Framework creates it inside Game.exe before the game's
// Main runs. Starting BepInEx here keeps Game.exe as the running program, which the NVIDIA driver
// and Steam recognise. BepInEx's own launcher runs the game inside its own exe instead.
public sealed class Loader : AppDomainManager
{
    private static bool _started;

    public override void InitializeNewDomain(AppDomainSetup appDomainInfo)
    {
        if (_started || !AppDomain.CurrentDomain.IsDefaultAppDomain()) return;
        _started = true;

        var gameExe = Process.GetCurrentProcess().MainModule!.FileName;
        // The launch option's variables also reach the game's own Launcher.exe if it is started by hand.
        if (!Path.GetFileName(gameExe).Equals("Game.exe", StringComparison.OrdinalIgnoreCase)) return;
        var gameDir = Path.GetDirectoryName(gameExe)!;
        var coreDir = Path.Combine(gameDir, "BepInEx", "core");
        if (!Directory.Exists(coreDir)) return;

        try
        {
            // Has to be in place before any BepInEx type is touched, so the start-up code is in its own method.
            AppDomain.CurrentDomain.AssemblyResolve += (_, args) => FromFolder(coreDir, args.Name);
            Start(gameExe);
        }
        catch (Exception ex)
        {
            File.WriteAllText(Path.Combine(gameDir, $"bepinex_loader_{DateTime.Now:yyyyMMdd_HHmmss}.log"), ex.ToString());
        }
    }

    private static Assembly FromFolder(string dir, string name)
    {
        var path = Path.Combine(dir, new AssemblyName(name).Name + ".dll");
        return File.Exists(path) ? Assembly.LoadFrom(path) : null;
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void Start(string gameExe)
    {
        // BepInEx's own platform check (it spots Wine/Proton) is internal to BepInEx, so it is called by name.
        typeof(PreloaderLogger).Assembly.GetType("BepInEx.Preloader.Core.PlatformUtils")!.GetMethod("SetPlatform")!.Invoke(null, null);
        Paths.SetExecutablePath(gameExe);
        AppDomain.CurrentDomain.AssemblyResolve += (_, args) => FromFolder(Paths.PluginPath, args.Name);

        // Game.exe has no console. Open one only if BepInEx.cfg asks for it.
        ConsoleManager.Initialize(false, true);
        if (ConsoleManager.ConfigConsoleEnabled.Value)
        {
            ConsoleManager.CreateConsole();
            Logger.Listeners.Add(new ConsoleLogListener());
        }

        // Holds these first lines until the log file is open, so they still end up in LogOutput.log.
        var early = new PreloaderConsoleListener();
        Logger.Listeners.Add(early);

        TypeLoader.SearchDirectories.Add(Paths.GameRootPath);
        Logger.Sources.Add(TraceLogSource.CreateSource());
        ChainloaderLogHelper.PrintLogInfo(PreloaderLogger.Log);
        PreloaderLogger.Log.LogInfo($"CLR runtime version: {Environment.Version}");
        PreloaderLogger.Log.LogInfo($"Loaded inside {Path.GetFileName(gameExe)}");

        Logger.Listeners.Remove(early);

        var chainloader = new NetChainloader();
        chainloader.Initialize(gameExe);
        chainloader.Execute();
    }
}
