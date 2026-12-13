namespace Lunacid;

[Harmony]
internal static class Patches
{
    // The game builds its resolution list from Screen.resolutions here; the monitor's own size is added to it.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(CONTROL), nameof(CONTROL.SetResoltuion))]
    private static IEnumerable<CodeInstruction> CONTROL_SetResoltuion_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var gameList = AccessTools.PropertyGetter(typeof(Screen), nameof(Screen.resolutions));
        var withMonitor = AccessTools.Method(typeof(Patches), nameof(ResolutionsWithMonitor));
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(gameList))
            {
                instruction.opcode = OpCodes.Call;
                instruction.operand = withMonitor;
            }
            yield return instruction;
        }
    }

    // Added at the end, so the game's own entries keep their places in saved settings.
    private static Resolution[] ResolutionsWithMonitor()
    {
        var list = Screen.resolutions.ToList();
        if (!list.Any(r => r.width == Plugin.MonitorWidth && r.height == Plugin.MonitorHeight))
        {
            list.Add(new Resolution { width = Plugin.MonitorWidth, height = Plugin.MonitorHeight, refreshRate = 60 });
        }
        return list.ToArray();
    }

    // The sizes in the order the game's Resolution setting steps through them.
    private static List<(int Width, int Height)> GameSizes()
    {
        return ResolutionsWithMonitor().Select(r => (r.width, r.height)).Distinct().ToList();
    }

    // The game starts at 1280x720 until the player changes it. On first launch it is switched to the monitor's size and saved.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CONTROL), nameof(CONTROL.Start))]
    private static void CONTROL_Start(CONTROL __instance)
    {
        if (Plugin.MonitorResolutionSet.Value || __instance.CURRENT_SYS_DATA == null) return;

        var index = GameSizes().IndexOf((Plugin.MonitorWidth, Plugin.MonitorHeight));
        if (index < 0)
        {
            Plugin.Log.LogWarning($"The monitor's size {Plugin.MonitorWidth}x{Plugin.MonitorHeight} is not in the game's resolution list.");
            return;
        }

        __instance.CURRENT_SYS_DATA.SETTING_FULL = 1;
        __instance.SetResoltuion(index, true, false);
        Save.SAVE_SYSTEM(__instance);
        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Log.LogInfo($"First launch: switched to {Plugin.MonitorWidth}x{Plugin.MonitorHeight} (resolution entry {index}) and saved it.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CONTROL), nameof(CONTROL.SetFPS))]
    private static void CONTROL_SetFPS(CONTROL __instance)
    {
        Plugin.ApplyFrameRate(__instance);
    }

    // Changing the quality level turns VSync back on, which also undid the game's own frame rate choice on the title screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Fix_Quality), nameof(Fix_Quality.Start))]
    private static void Fix_Quality_Start(Fix_Quality __instance)
    {
        if (__instance.CON)
        {
            __instance.CON.SetFPS();
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Menus), nameof(Menus.Click))]
    private static void Menus_Click(Menus __instance, int which)
    {
        // 20 is the Quality button.
        if (which == 20 && __instance.CON)
        {
            __instance.CON.SetFPS();
        }
    }

    // The settings page shows the mod's frame rate limit in place of the game's 60.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Menus), nameof(Menus.LoadText))]
    private static void Menus_LoadText(Menus __instance)
    {
        if (__instance.CON == null || __instance.CON.CURRENT_SYS_DATA == null || __instance.CON.CURRENT_SYS_DATA.SETTING_EX7 != 0) return;
        if (__instance.TXT == null || __instance.TXT.Length <= 49 || !__instance.TXT[49] || __instance.TXT[49].transform.childCount <= 6) return;

        var label = __instance.TXT[49].transform.GetChild(6).GetComponent<TextMeshProUGUI>();
        if (label)
        {
            label.text = Plugin.FrameRateLabel;
        }
    }

    // The KIRA logo on the title screen removes itself after a delay.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Auto_Kill), nameof(Auto_Kill.Start))]
    private static void Auto_Kill_Start(Auto_Kill __instance)
    {
        if (!Plugin.SkipIntroLogo.Value || __instance.name != "OP" || __instance.gameObject.scene.buildIndex != 0) return;

        __instance.delay = 0f;
        Plugin.Log.LogInfo("Skipped the intro logo.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    private static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        Layout.FitScaler(__instance);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PostProcessVolume), nameof(PostProcessVolume.Update))]
    private static void PostProcessVolume_Update(PostProcessVolume __instance)
    {
        __instance.profile.TryGetSettings(out ScreenSpaceReflections reflections);
        if (reflections)
        {
            reflections.resolution.value = ScreenSpaceReflectionResolution.FullSize;
            reflections.preset.value = ScreenSpaceReflectionPreset.Ultra;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PostProcessLayer), nameof(PostProcessLayer.UpdateVolumeSystem))]
    private static void PostProcessLayer_UpdateVolumeSystem(PostProcessLayer __instance)
    {
        __instance.antialiasingMode = Plugin.AntiAliasing.Value;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(PostProcessLayer), nameof(PostProcessLayer.Init))]
    private static void PostProcessLayer_Init(PostProcessLayer __instance)
    {
        __instance.gameObject.TryGetComponent(out PostProcessVolume volume);
        if (!volume)
        {
            volume = __instance.gameObject.AddComponent<PostProcessVolume>();
        }
        __instance.antialiasingMode = Plugin.AntiAliasing.Value;

        var profile = volume.profile;
        profile.TryGetSettings(out ScreenSpaceReflections reflections);
        if (!reflections)
        {
            reflections = ScriptableObject.CreateInstance<ScreenSpaceReflections>();
            profile.AddSettings(reflections);
            reflections.active = true;
        }

        reflections.resolution.value = ScreenSpaceReflectionResolution.FullSize;
        reflections.preset.value = ScreenSpaceReflectionPreset.Ultra;
    }
}
