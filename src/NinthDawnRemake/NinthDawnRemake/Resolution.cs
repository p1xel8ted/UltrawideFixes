using Il2CppInterop.Runtime.InteropTypes.Arrays;
using Mode = cConfigManager.ScreenResolution;
using Picker = cWindow_ScreenResolution;
using Object = UnityEngine.Object;

namespace NinthDawnRemake;

[HarmonyPatch]
internal static class Resolution
{
    private const int Presets = (int)Mode.Custom - 1;
    private static cButton added;
    private static string size;

    internal static void CheckHooks(Ultrawide.HookChecks hooks)
    {
        hooks.Check(typeof(Picker), nameof(Picker.Sync), HarmonyPatchType.Prefix,
            (Action<Picker, bool, bool>)AddMonitor, "monitor resolution button", typeof(bool), typeof(bool), typeof(bool));
        hooks.Check(typeof(cConfigManager), nameof(cConfigManager.Get_ScreenResString), HarmonyPatchType.Postfix,
            (FormatCallback)FormatMonitor, "monitor resolution label and selection", typeof(Mode), typeof(bool));
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(Picker), nameof(Picker.Sync))]
    private static void AddMonitor(Picker __instance, bool firstTimeSinceActive, bool languageChangeSync)
    {
        if (!__instance.m_IsActive_ || !(firstTimeSinceActive || languageChangeSync)) return;

        var buttons = __instance.m_Button_ScreenResButtons;
        var parent = __instance.m_Transform_ScreenResButtonsContainer;
        var hasExtra = added && buttons?.Length == Presets + 1 && buttons[Presets] == added;
        if (!parent || buttons == null || (!hasExtra && buttons.Length != Presets) || !buttons[Presets - 1])
        {
            Plugin.Info($"Skipped the monitor resolution because the picker no longer has the expected {Presets} presets and grid.");
            return;
        }

        var display = Display.main;
        var width = display.systemWidth;
        var height = display.systemHeight;
        // ScreenResolution_Set_FromScreenResPicker rejects either dimension below 600.
        var supported = width >= 600 && height >= 600;
        size = $"{width}x{height}";
        var needsExtra = supported &&
            (!Enum.TryParse<Mode>($"_{size}", out var mode) || (int)mode is <= 0 or > Presets);
        if (needsExtra == hasExtra)
        {
            Plugin.Info(supported
                ? $"The picker already includes {size} among {buttons.Length} resolutions."
                : $"Skipped {size} because the game requires at least 600 pixels on each axis.");
            return;
        }

        // Sync assigns IDs from 1 in grid order. Keep every saved preset at its original index.
        var updated = new Il2CppReferenceArray<cButton>(needsExtra ? Presets + 1 : Presets);
        for (var i = 0; i < Presets; i++)
        {
            updated[i] = buttons[i];
        }

        if (needsExtra)
        {
            added = Object.Instantiate((Object)buttons[Presets - 1], parent, false).Cast<cButton>();
            updated[Presets] = added;
            Plugin.Info($"Added {size} as resolution {Presets + 1} after the {Presets} presets.");
        }
        else
        {
            added.gameObject.SetActive(false);
            Object.Destroy(added.gameObject);
            added = null;
            Plugin.Info($"Removed the extra resolution button for the current display size of {size}.");
        }
        __instance.m_Button_ScreenResButtons = updated;
    }

    private delegate void FormatCallback(Mode sr, ref string result);

    [HarmonyPostfix]
    [HarmonyPatch(typeof(cConfigManager), nameof(cConfigManager.Get_ScreenResString))]
    private static void FormatMonitor(Mode sr, ref string __result)
    {
        // The picker parses its own label before asking for confirmation. Outside the picker,
        // Custom means the current window size, including when loading an existing save.
        if (sr != Mode.Custom || !added) return;
        var picker = Picker.m_Instance;
        if (!picker || !picker.m_IsActive_) return;
        __result = size;
    }
}
