using BAN.Input;
using YYG2.Core;
using Panel = BAN.UI.Screen;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Patches
{
    [HarmonyPostfix, HarmonyPatch(typeof(Panel), nameof(Panel.Setup))]
    private static void Setup(Panel __instance)
    {
        Layout.Register(__instance);
    }

    [HarmonyPrefix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.SetFullScreenMode))]
    private static void WindowMode(ref FullScreenMode __2)
    {
        if (__2 == FullScreenMode.ExclusiveFullScreen)
        {
            Plugin.Logger.LogInfo("Changed exclusive fullscreen to borderless.");
            __2 = FullScreenMode.FullScreenWindow;
        }
    }

    [HarmonyPrefix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.Initialise))]
    private static void Startup()
    {
        const string mode = "Screenmanager Fullscreen mode";
        if (PlayerPrefs.GetInt(mode, -1) == (int)FullScreenMode.ExclusiveFullScreen)
        {
            PlayerPrefs.SetInt(mode, (int)FullScreenMode.FullScreenWindow);
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.Initialise))]
    private static void NativeResolution()
    {
        if (Plugin.Native.Value || Environment.GetCommandLineArgs().Any(a => a is "-screen-width" or "-screen-height" or "-screen-fullscreen"))
        {
            Plugin.Logger.LogInfo("Keeping the saved or command-line display settings.");
            return;
        }
        var display = Display.main;
        var w = display.systemWidth;
        var h = display.systemHeight;
        if (w <= 0 || h <= 0 || !BANEventSystem.BANCurrent) return;
        BANEventSystem.BANCurrent.SetFullScreenMode(w, h, FullScreenMode.FullScreenWindow);
        PlayerPrefs.Save();
        Plugin.Native.Value = PlayerPrefs.GetInt("Screenmanager Resolution Width") == w &&
                              PlayerPrefs.GetInt("Screenmanager Resolution Height") == h;
        Plugin.Logger.LogInfo($"Requested borderless {w}x{h}, saved {Plugin.Native.Value}.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateScreenResolution))]
    private static void ResolutionList(SharedSettingsMenuScreen __instance)
    {
        var list = __instance._resolutions;
        if (list == null) return;
        var native = Screen.currentResolution;
        native.width = Display.main.systemWidth;
        native.height = Display.main.systemHeight;
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width != native.width || list[i].height != native.height) continue;
            Plugin.Logger.LogInfo($"Resolution {native.width}x{native.height} already at index {i}.");
            return;
        }
        list.Add(native);
        Plugin.Logger.LogInfo($"Added {native.width}x{native.height} at index {list.Count - 1}.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(GameConfiguration), nameof(GameConfiguration.UpdateApplicationFrameRate))]
    internal static void ApplyLimit()
    {
        var fps = int.TryParse(Plugin.Limit.Value, out var value) ? value : -1;
        Application.targetFrameRate = fps;
        Plugin.Logger.LogInfo($"Set frame limit to {fps}. VSync {QualitySettings.vSyncCount} takes priority when enabled.");
    }
}
