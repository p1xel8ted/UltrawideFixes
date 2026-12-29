using static HarmonyLib.HarmonyPatchType;
using BAN.Input;
using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using YYG2;
using YYG2.Core;
using Panel = BAN.UI.Screen;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Patches
{
    private const string Mode = "Screenmanager Fullscreen mode";
    private const string Width = "Screenmanager Resolution Width";
    private const string Height = "Screenmanager Resolution Height";
    private static ConfigEntry<KeyCode> managerKey;
    private static BANEventSystem gameInput;
    private static bool handlingManagerInput;

    private delegate bool InputPrefix(ref BANEventSystem result);
    private delegate void ModePrefix(int width, int height, ref FullScreenMode mode);

    internal static void CheckHooks(Ultrawide.HookChecks hooks)
    {
        hooks.Check(typeof(Panel), nameof(Panel.Setup), Postfix, (Action<Panel>)Setup, "panel layout and logo skipping");
        hooks.Check(typeof(BuildVersionScreen), nameof(BuildVersionScreen.SetupLabel), Postfix,
            (Action<BuildVersionScreen>)Version, "menu version reporting");
        hooks.Check(typeof(TitleState), nameof(TitleState._OnStateSetup_b__2_0), Prefix,
            (Func<InputControl, bool>)TitleButton, "the Configuration Manager key", typeof(InputControl));
        hooks.Check(typeof(TitleState), nameof(TitleState.CheckLogin), Prefix, (Func<bool>)CheckLogin, "title screen input");
        hooks.Check(typeof(BANEventSystem), "get_BANCurrent", Prefix, (InputPrefix)CurrentInput,
            "the game's input while Configuration Manager is open");
        hooks.Check(typeof(BANEventSystem), nameof(BANEventSystem.Initialise), Prefix, (Action)Startup, "startup display settings");
        hooks.Check(typeof(BANEventSystem), nameof(BANEventSystem.Initialise), Postfix, (Action)NativeResolution, "native resolution");
        hooks.Check(typeof(BANEventSystem), nameof(BANEventSystem.SetFullScreenMode), Prefix, (ModePrefix)WindowMode,
            "borderless fullscreen", typeof(int), typeof(int), typeof(FullScreenMode));
        hooks.Check(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateFullScreenMode), Prefix,
            (Action<SharedSettingsMenuScreen>)ScreenModes, "screen mode choices", typeof(bool));
        hooks.Check(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateScreenResolution), Postfix,
            (Action<SharedSettingsMenuScreen>)ResolutionList, "monitor resolution", typeof(bool));
        hooks.Check(typeof(GameConfiguration), nameof(GameConfiguration.UpdateApplicationFrameRate), Postfix,
            (Action)ApplyLimit, "frame rate after settings changes");
        hooks.Check(typeof(LoadingState), nameof(LoadingState.OnStateSetup), Postfix, (Action)Loading, "frame rate while loading");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(Panel), nameof(Panel.Setup))]
    private static void Setup(Panel __instance) => Layout.Register(__instance);

    [HarmonyPostfix, HarmonyPatch(typeof(BuildVersionScreen), nameof(BuildVersionScreen.SetupLabel))]
    private static void Version(BuildVersionScreen __instance)
    {
        Plugin.Info($"The menu reports {__instance._versionLabel?.text}.");
    }

    // The any-button callback runs before the keyboard's pressed state is updated.
    [HarmonyPrefix, HarmonyPatch(typeof(TitleState), nameof(TitleState._OnStateSetup_b__2_0))]
    private static bool TitleButton(InputControl __0)
    {
        if (managerKey == null || __0?.TryCast<UnityEngine.InputSystem.Controls.KeyControl>() is not { } key ||
            !Enum.TryParse<Key>(managerKey.Value.ToString(), out var toggle) || key.keyCode != toggle) return true;
        Plugin.Info($"Reserved {toggle} for Configuration Manager on the title screen.");
        return false;
    }

    // The title also advances on clicks and action events while the manager is open.
    [HarmonyPrefix, HarmonyPatch(typeof(TitleState), nameof(TitleState.CheckLogin))]
    private static bool CheckLogin()
    {
        var active = EventSystem.current;
        var managerOpen = managerKey != null && active && active.name == "UniverseLibCanvas";
        if (managerOpen && !handlingManagerInput)
        {
            Plugin.Info("Keeping the title screen open while Configuration Manager handles input.");
        }
        handlingManagerInput = managerOpen;
        return !managerOpen;
    }

    // Snowfall casts EventSystem.current to BANEventSystem even when UniverseLib owns the input.
    [HarmonyPrefix, HarmonyPatch(typeof(BANEventSystem), "get_BANCurrent")]
    private static bool CurrentInput(ref BANEventSystem __result)
    {
        var active = EventSystem.current;
        if (!gameInput || !active || active == gameInput || active.name != "UniverseLibCanvas") return true;
        __result = gameInput;
        return false;
    }

    [HarmonyPrefix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.SetFullScreenMode))]
    private static void WindowMode(int __0, int __1, ref FullScreenMode __2)
    {
        var requested = __2;
        if (__2 == FullScreenMode.ExclusiveFullScreen) { __2 = FullScreenMode.FullScreenWindow; }
        Plugin.Info($"Applying {__0}x{__1} in {__2} after a request for {requested}.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.Initialise))]
    private static void Startup()
    {
        // Initialise defaults to exclusive and calls Screen.SetResolution directly.
        var args = Environment.GetCommandLineArgs();
        var fullscreen = Array.IndexOf(args, "-screen-fullscreen");
        if (fullscreen >= 0 && fullscreen + 1 < args.Length && args[fullscreen + 1] == "0")
        {
            PlayerPrefs.SetInt(Mode, (int)FullScreenMode.Windowed);
            Plugin.Info("Honouring the command-line request for a window.");
        }
        else if (PlayerPrefs.GetInt(Mode, 0) == (int)FullScreenMode.ExclusiveFullScreen)
        {
            PlayerPrefs.SetInt(Mode, (int)FullScreenMode.FullScreenWindow);
            Plugin.Info("Replaced the missing or exclusive startup mode with borderless.");
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(BANEventSystem), nameof(BANEventSystem.Initialise))]
    private static void NativeResolution()
    {
        gameInput = EventSystem.current?.TryCast<BANEventSystem>();
        if (IL2CPPChainloader.Instance.Plugins.TryGetValue("com.sinai.BepInExConfigManager", out var manager) &&
            manager.Instance is BasePlugin plugin)
        {
            plugin.Config.TryGetEntry("Settings", "Main Menu Toggle", out managerKey);
        }
        Plugin.Info($"Configuration Manager uses {managerKey?.Value.ToString() ?? "no detected shortcut"}. Saved display is {PlayerPrefs.GetInt(Width)}x{PlayerPrefs.GetInt(Height)} in {(FullScreenMode)PlayerPrefs.GetInt(Mode)}.");
        if (Plugin.Native.Value || Environment.GetCommandLineArgs().Any(a => a is "-screen-width" or "-screen-height" or "-screen-fullscreen"))
        {
            Plugin.Info("Keeping the saved or command-line display settings.");
            return;
        }
        ApplyNative(Display.main.systemWidth, Display.main.systemHeight, FullScreenMode.FullScreenWindow);
    }

    private static void ApplyNative(int w, int h, FullScreenMode mode)
    {
        if (w <= 0 || h <= 0 || !gameInput)
        {
            Plugin.Info($"Cannot apply {w}x{h} before the display and game input are ready. Will retry next launch.");
            return;
        }
        gameInput.SetFullScreenMode(w, h, mode);
        PlayerPrefs.Save();
        Plugin.Native.Value = PlayerPrefs.GetInt(Width) == w && PlayerPrefs.GetInt(Height) == h &&
                              PlayerPrefs.GetInt(Mode, -1) == (int)mode;
        Plugin.Info($"Requested {mode} at {w}x{h}. Saved width, height and mode match: {Plugin.Native.Value}.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateFullScreenMode))]
    private static void ScreenModes(SharedSettingsMenuScreen __instance)
    {
        // The selector indexes consecutive keys. Only remove exclusive if it is the last item.
        var modes = __instance._fullScreenModeDictionary;
        if (modes == null || modes.Count < 2) return;
        var last = modes.Count - 1;
        if (!modes.ContainsKey(last) || modes[last].Mode != FullScreenMode.ExclusiveFullScreen) return;
        modes.Remove(last);
        if (__instance._fullScreenModeIndex == last) { __instance._fullScreenModeIndex = 0; }
        Plugin.Info($"Removed exclusive fullscreen from the screen mode selector. It now has {modes.Count} modes.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SharedSettingsMenuScreen), nameof(SharedSettingsMenuScreen.UpdateScreenResolution))]
    private static void ResolutionList(SharedSettingsMenuScreen __instance)
    {
        var list = __instance._resolutions;
        if (list == null) return;
        var native = Screen.currentResolution;
        native.width = Display.main.systemWidth;
        native.height = Display.main.systemHeight;
        if (native.width <= 0 || native.height <= 0) return;
        // Refresh rates are separate, labelled choices. Keep their original order and selected index.
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width != native.width || list[i].height != native.height) continue;
            Plugin.Info($"Resolution {native.width}x{native.height} already exists at index {i} of {list.Count}.");
            return;
        }
        list.Add(native);
        Plugin.Info($"Added {native.width}x{native.height} at index {list.Count - 1}.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(LoadingState), nameof(LoadingState.OnStateSetup))]
    private static void Loading() => ApplyLimit();

    [HarmonyPostfix, HarmonyPatch(typeof(GameConfiguration), nameof(GameConfiguration.UpdateApplicationFrameRate))]
    internal static void ApplyLimit()
    {
        var before = Application.targetFrameRate;
        Application.targetFrameRate = int.TryParse(Plugin.Limit.Value, out var value) ? value : -1;
        Plugin.Info($"Frame limit changed from {before} to {Application.targetFrameRate}. Game VSync count is {QualitySettings.vSyncCount} and takes priority when enabled.");
    }
}
