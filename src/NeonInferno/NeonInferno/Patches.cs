using Cysharp.Threading.Tasks;

namespace NeonInferno;

[HarmonyPatch]
internal static class Patches
{
    private static bool _firstWindow = true;
    private static bool _confirmSave;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(TransitionManager), nameof(TransitionManager.ImmediateTransition))]
    private static void Startup(ref TransitionManager.SceneID next)
    {
        if (next != TransitionManager.SceneID.Intro ||
            SceneManager.GetActiveScene().name != TransitionManager.SceneToSceneName[TransitionManager.SceneID.LanguageSelect]) return;
        Plugin.Info(Plugin.SkipIntro.Value ? "Language selection finished. Opening the title screen." : "Playing the startup intro.");
        if (Plugin.SkipIntro.Value)
        {
            next = TransitionManager.SceneID.TitleScreen;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(IntegerScaling), nameof(IntegerScaling.LateUpdate))]
    private static void FitImage(IntegerScaling __instance) => View.Fit(__instance);

    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameSettingsSave), nameof(GameSettingsSave.RefreshVsync))]
    private static void VSync() => Plugin.ApplyLimit();

    // Fullscreen already means native borderless here, including the game's Steam Deck override.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(GameSettingsSave), nameof(GameSettingsSave.RefreshWindow))]
    private static void Window(GameSettingsSave __instance)
    {
        if (_firstWindow && !Plugin.NativeSaved.Value)
        {
            Plugin.Info($"First launch requested native borderless. Saved fullscreen was {__instance.Fullscreen}.");
            __instance.Fullscreen = true;
            _confirmSave = true;
        }
        _firstWindow = false;
        Plugin.Info($"Game requested fullscreen {__instance.Fullscreen}, window multiplier {__instance.WindowMult}, display stretch {__instance.StretchToDisplay}.");
    }

    // The title screen saves these settings as part of its ordinary boot sequence.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameSettingsSave), nameof(GameSettingsSave.Save))]
    private static void Saved(GameSettingsSave __instance, ref UniTask __result)
    {
        if (!_confirmSave || !__instance.Fullscreen) return;
        __result = Confirm(__result);
    }

    private static async UniTask Confirm(UniTask save)
    {
        await save;
        _confirmSave = false;
        Plugin.NativeSaved.Value = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsMenu), nameof(OptionsMenu.UpdateSetting))]
    private static void Stretch(OptionsMenu.Option o)
    {
        // Switching it on already refreshes the window via StretchTo169.
        if (o.settName == nameof(GameSettingsSave.StretchToDisplay) && !o.value.boolean && !GameSettings.Data.Fullscreen)
        {
            GameSettings.Data.RefreshWindow();
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionsMenu), nameof(OptionsMenu.RenderLogic))]
    private static void WindowLabel(OptionsMenu __instance)
    {
        var settings = GameSettings.Data;
        if (__instance.level != 1 || !settings.StretchToDisplay || settings.StretchTo169) return;
        var option = __instance.FindOption(nameof(GameSettingsSave.WindowMult));
        if (option == null || !option.objMeshText || !option.objMeshText.gameObject.activeInHierarchy) return;
        var height = 240 * settings.WindowMult;
        var width = Mathf.RoundToInt(height * (float)Display.main.systemWidth / Display.main.systemHeight);
        option.objMeshText.SetText("{0}x{1}", width, height);
    }
}
