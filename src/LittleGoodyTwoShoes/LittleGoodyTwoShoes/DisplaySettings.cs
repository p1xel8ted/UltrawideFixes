using LGTS.Graphics;
using Newtonsoft.Json;

namespace LittleGoodyTwoShoes;

[HarmonyPatch]
internal static class DisplaySettings
{
    private static int originalCount;
    private static SettingsManager manager;
    private static int monitorIndex;
    private static bool firstSetup;

    [HarmonyPrefix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.LoadSettings))]
    private static void PrepareRates(SettingsManager __instance)
    {
        if (manager == __instance) return;
        manager = __instance;
        originalCount = manager._frameCaps.Length;
        var rates = Screen.resolutions.Select(r => r.refreshRate).Where(rate => rate > 1).OrderBy(rate => rate);
        manager._frameCaps = manager._frameCaps.Concat(rates).Append(-1).Distinct().ToArray();
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.LoadSettings))]
    private static void RestoreRate(SettingsManager __instance)
    {
        var index = Array.IndexOf(__instance._frameCaps, Plugin.ExtraRate.Value);
        if (index >= originalCount)
        {
            __instance.ChangeFPS(index);
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.SaveSettings))]
    private static void SaveRate(SettingsManager __instance)
    {
        var extra = __instance.fpsLimit >= originalCount;
        Plugin.ExtraRate.Value = extra ? __instance._frameCaps[__instance.fpsLimit] : 0;
        // Keep the game's file readable if the plugin is removed.
        if (extra)
        {
            SettingsData.Instance.fpsLimit = originalCount - 1;
        }
    }

    [HarmonyPrefix, HarmonyPatch(typeof(ShiftableOptions), nameof(ShiftableOptions.AddOption))]
    private static void RateLabel(ShiftableOptions __instance, ref string text)
    {
        if (text == "-1" && __instance.GetComponentInParent<GraphicsConfigMenu>()?.framecap == __instance)
        {
            text = "Unlimited";
        }
    }

    // Fast key repeats can leave the scrolling label behind the value the game selected.
    [HarmonyPostfix, HarmonyPatch(typeof(ShiftableOptions), nameof(ShiftableOptions.ShiftRight))]
    [HarmonyPatch(typeof(ShiftableOptions), nameof(ShiftableOptions.ShiftLeft))]
    private static void SyncLabel(ShiftableOptions __instance)
    {
        var scroll = __instance.scrollSnap;
        var index = __instance.currentIndex;
        if (!scroll || scroll.CenteredPanel == index || !__instance.GetComponentInParent<GraphicsConfigMenu>()) return;
        if (index >= 0 && index < scroll.NumberOfPanels)
        {
            scroll.GoToPanel(index);
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.FilterResolutions))]
    private static void AddMonitor(SettingsManager __instance)
    {
        var list = __instance._resolutions;
        monitorIndex = list.FindIndex(r => r.width == Plugin.Width && r.height == Plugin.Height);
        if (monitorIndex >= 0) return;
        monitorIndex = list.Count;
        list.Add(new Resolution { width = Plugin.Width, height = Plugin.Height, refreshRate = Screen.currentResolution.refreshRate });
        Plugin.Log.LogInfo($"Added {Plugin.Width}x{Plugin.Height} to the resolution list.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.SetupResolution))]
    private static void BeginSetup(SettingsManager __instance)
    {
        firstSetup = !Plugin.ResolutionSet.Value;
        if (firstSetup)
        {
            __instance.SetScreenMode((int)SettingsManager.ScreenMode.BORDERLESS);
        }
    }

    [HarmonyPrefix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.SetResolution))]
    private static void SelectResolution(SettingsManager __instance, ref int index)
    {
        if (firstSetup || index < 0 || index >= __instance._resolutions.Count)
        {
            index = monitorIndex;
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(SettingsManager), nameof(SettingsManager.SetupResolution))]
    private static void FinishSetup(SettingsManager __instance)
    {
        if (!firstSetup) return;
        firstSetup = false;
        var data = SettingsData.Instance;
        data.screenMode = __instance.screenMode;
        data.screenID = __instance.screenID;
        ProfileDataManager.SaveConfigs();
        PlayerPrefs.Save();
        var saved = JsonConvert.DeserializeObject<SettingsData>(PlayerPrefs.GetString("SettingsData"));
        if (saved == null || saved.Resolution != monitorIndex || saved.screenMode != (int)SettingsManager.ScreenMode.BORDERLESS)
        {
            Plugin.Log.LogWarning("The game did not save the monitor resolution.");
            return;
        }
        Plugin.ResolutionSet.Value = true;
        Plugin.Log.LogInfo($"Saved {Plugin.Width}x{Plugin.Height} borderless on first launch.");
    }
}
