using Farlands.EnergySystem;
using Farlands.Inventory;
using Farlands.UI;
using JanduSoft.Intro;
using PixelPerfectCamera = UnityEngine.Rendering.Universal.PixelPerfectCamera;

namespace Farlands;

[Harmony]
internal static class Patches
{
    private static readonly ConditionalWeakTable<WorldItem, float[]> GameItemValues = new();
    private static PlayVideo _logoVideo;

    // The game builds its resolution list from Screen.resolutions; the monitor's own size is added to it.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(ResolutionSelectorScript), nameof(ResolutionSelectorScript.PopulateAvailableResolutions))]
    private static IEnumerable<CodeInstruction> ResolutionSelectorScript_PopulateAvailableResolutions_Transpiler(IEnumerable<CodeInstruction> instructions)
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

    // Added at the end; the game drops repeated sizes and sorts the list itself.
    private static Resolution[] ResolutionsWithMonitor()
    {
        var list = Screen.resolutions.ToList();
        if (!list.Any(r => r.width == Plugin.MonitorWidth && r.height == Plugin.MonitorHeight))
        {
            list.Add(new Resolution { width = Plugin.MonitorWidth, height = Plugin.MonitorHeight, refreshRateRatio = Screen.currentResolution.refreshRateRatio });
        }
        return list.ToArray();
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(PixelPerfectCamera), nameof(PixelPerfectCamera.UpdateCameraProperties))]
    private static void PixelPerfectCamera_UpdateCameraProperties(PixelPerfectCamera __instance)
    {
        Layout.FitCamera(__instance);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    private static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        Layout.FitScaler(__instance);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AspectRatioFitter), nameof(AspectRatioFitter.OnEnable))]
    private static void AspectRatioFitter_OnEnable(AspectRatioFitter __instance)
    {
        Layout.FitHud(__instance);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(IntroJanduSoft), nameof(IntroJanduSoft.Awake))]
    private static void IntroJanduSoft_Awake(IntroJanduSoft __instance)
    {
        if (__instance.logoInstance)
        {
            Layout.FitLogoVideo(__instance.logoInstance);
        }
    }

    // The logo can be skipped by the player once the menu has loaded behind it. As soon as it can, it is
    // ended and the game goes on to the menu itself.
    internal static void SkipLogo()
    {
        if (!_logoVideo)
        {
            if (SceneManager.GetActiveScene().buildIndex != 0) return;

            _logoVideo = UnityEngine.Object.FindAnyObjectByType<PlayVideo>();
            if (!_logoVideo) return;
        }

        if (!_logoVideo.canSkip || _logoVideo.isComplete) return;

        // Marking it finished is what the menu's loader waits for. Stopping the video instead can leave the
        // logo's own player waiting for it forever.
        _logoVideo.isComplete = true;
        _logoVideo = null;
        Plugin.Log.LogInfo("Skipped the intro logo.");
    }

    // The story video at the start of a new game fills the width and loses its top and bottom on wide screens.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(IntroScript), nameof(IntroScript.Start))]
    private static void IntroScript_Start(IntroScript __instance)
    {
        if (__instance.videoPlayer)
        {
            __instance.videoPlayer.aspectRatio = VideoAspectRatio.FitInside;
        }
    }

    // The banner is switched off in the ad settings the game downloads, before it acts on them.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(LoadGameAds), nameof(LoadGameAds.ProcessData))]
    private static IEnumerable<CodeInstruction> LoadGameAds_ProcessData_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var read = AccessTools.Method(typeof(JsonUtility), nameof(JsonUtility.FromJson), [typeof(string)]).MakeGenericMethod(typeof(LoadGameAds.GameAdsData));
        var readWithoutBanner = AccessTools.Method(typeof(Patches), nameof(ReadAdsWithoutBanner));
        var found = false;
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(read))
            {
                instruction.operand = readWithoutBanner;
                found = true;
            }
            yield return instruction;
        }
        if (!found)
        {
            Plugin.Log.LogWarning("Could not find where the game reads its ad settings; the banner is left alone.");
        }
    }

    private static LoadGameAds.GameAdsData ReadAdsWithoutBanner(string json)
    {
        var data = JsonUtility.FromJson<LoadGameAds.GameAdsData>(json);
        if (data != null && Plugin.HideAdBanner.Value && data.show_banner)
        {
            data.show_banner = false;
            Plugin.Log.LogInfo("Hid the ad banner.");
        }
        return data;
    }

    // The game moves the player only at its 50 physics steps a second; smoothing fills in the frames between.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PlayerController), nameof(PlayerController.Awake))]
    private static void PlayerController_Awake(PlayerController __instance)
    {
        __instance.m_rb.interpolation = RigidbodyInterpolation2D.Interpolate;
    }

    // Scales the speed the game has just set, so its own slowdowns still apply.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PlayerController), nameof(PlayerController.MoveUpdate))]
    private static void PlayerController_MoveUpdate(PlayerController __instance)
    {
        __instance.m_rb.linearVelocity *= 1f + Plugin.MoveSpeed.Value / 100f;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(WorldItem), nameof(WorldItem.Awake))]
    private static void WorldItem_Awake(WorldItem __instance)
    {
        ApplyPickup(__instance);
    }

    internal static void UpdateItems()
    {
        foreach (var item in UnityEngine.Object.FindObjectsByType<WorldItem>(FindObjectsSortMode.None))
        {
            ApplyPickup(item);
        }
    }

    // The game compares squared distances it works out in Awake, so those are set too.
    private static void ApplyPickup(WorldItem item)
    {
        var game = GameItemValues.GetValue(item, i => [i.detectionRange, i.pickupRange, i.moveSpeed]);
        var range = 1f + Plugin.PickupRange.Value / 100f;
        item.detectionRange = game[0] * range;
        item.pickupRange = game[1] * range;
        item.detectionRangeSqr = item.detectionRange * item.detectionRange;
        item.pickupRangeSqr = item.pickupRange * item.pickupRange;
        item.moveSpeed = game[2] * (1f + Plugin.PickupSpeed.Value / 100f);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(PlayerEnergySystem), nameof(PlayerEnergySystem.ConsumeEnergy))]
    private static void PlayerEnergySystem_ConsumeEnergy(ref float amount)
    {
        amount *= 1f - Plugin.EnergyReduction.Value / 100f;
    }
}
