using System.Collections;
using System.Reflection.Emit;
using PowerScript;
using PowerTools.Quest;
using UnityEngine.Rendering;
using UnityEngine.Video;

namespace LocoMotive;

[Harmony]
internal static class Patches
{
    // The box size is worked out as screen aspect divided by the designed aspect; the designed aspect is
    // passed through Layout.BoxAspect on its way into that division.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(LetterBoxer), nameof(LetterBoxer.PerformSizing))]
    private static IEnumerable<CodeInstruction> LetterBoxer_PerformSizing_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var screenWidth = AccessTools.PropertyGetter(typeof(Screen), nameof(Screen.width));
        var boxAspect = AccessTools.Method(typeof(Layout), nameof(Layout.BoxAspect));
        var afterWidth = false;
        var divides = 0;
        var done = false;
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(screenWidth))
            {
                afterWidth = true;
            }
            if (afterWidth && !done && instruction.opcode == OpCodes.Div && ++divides == 2)
            {
                yield return new CodeInstruction(OpCodes.Call, boxAspect);
                done = true;
            }
            yield return instruction;
        }
        if (!done)
        {
            Plugin.Log.LogWarning("Could not find the letterbox maths; the game will stay boxed to 16:9.");
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(QuestCameraComponent), nameof(QuestCameraComponent.Start))]
    private static void QuestCameraComponent_Start(QuestCameraComponent __instance)
    {
        Layout.FitPixelCamera(__instance);
        Layout.FitGuiCamera();
    }

    // The room camera's height comes from this; on narrower screens it grows so the room keeps its width.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PowerQuest), nameof(PowerQuest.VerticalResolution), MethodType.Getter)]
    private static void PowerQuest_VerticalResolution(ref float __result)
    {
        __result *= Layout.NarrowScale;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(GuiComponent), nameof(GuiComponent.Start))]
    private static void GuiComponent_Start(GuiComponent __instance)
    {
        Layout.AddGui(__instance);
    }

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(PowerQuest), nameof(PowerQuest.Save))]
    private static IEnumerable<CodeInstruction> PowerQuest_Save_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var aspect = AccessTools.PropertyGetter(typeof(Camera), nameof(Camera.aspect));
        var thumbnailAspect = AccessTools.Method(typeof(Layout), nameof(Layout.ThumbnailAspect));
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(aspect))
            {
                instruction.opcode = OpCodes.Call;
                instruction.operand = thumbnailAspect;
            }
            yield return instruction;
        }
    }

    // The Video tab builds its resolution list from Screen.resolutions inside a small helper the compiler made.
    [HarmonyPatch]
    private static class ResolutionList
    {
        private static MethodBase TargetMethod()
        {
            var gameList = AccessTools.PropertyGetter(typeof(Screen), nameof(Screen.resolutions));
            return typeof(GuiSettings).GetNestedTypes(AccessTools.all)
                .SelectMany(t => t.GetMethods(AccessTools.all | BindingFlags.DeclaredOnly))
                .FirstOrDefault(m => Reads(m, gameList));
        }

        private static bool Reads(MethodInfo method, MethodInfo getter)
        {
            try
            {
                return method.GetMethodBody() != null && PatchProcessor.ReadMethodBody(method).Any(i => Equals(i.Value, getter));
            }
            catch (NotSupportedException)
            {
                return false;
            }
        }

        private static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> instructions)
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

    // The logo videos are cropped to fill the width; shown whole instead when they aren't skipped.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SplashScreenVideo), nameof(SplashScreenVideo.Start))]
    private static void SplashScreenVideo_Start(SplashScreenVideo __instance)
    {
        __instance.m_videoPlayer.aspectRatio = VideoAspectRatio.FitInside;
    }

    // Each logo ends the way it does when the player presses a key: it loads the next scene itself.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SplashScreenVideo), nameof(SplashScreenVideo.Update))]
    private static void SplashScreenVideo_Update(SplashScreenVideo __instance)
    {
        if (!Plugin.SkipIntros.Value || __instance.m_ended || !SplashScreen.isFinished) return;

        __instance.EndReached(__instance.m_videoPlayer);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SplashScreenImage), nameof(SplashScreenImage.Update))]
    private static void SplashScreenImage_Update(SplashScreenImage __instance)
    {
        if (!Plugin.SkipIntros.Value || __instance.m_isSkipping) return;

        __instance.m_isSkipping = true;
        __instance.EndReached();
    }

    // The autosave notice room shows its message for about five seconds and then goes to the title.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(RoomAutosaveDisclaimer), nameof(RoomAutosaveDisclaimer.OnEnterRoomAfterFade))]
    private static bool RoomAutosaveDisclaimer_OnEnterRoomAfterFade(ref IEnumerator __result)
    {
        if (!Plugin.SkipIntros.Value) return true;

        __result = GoToTitle();
        return false;
    }

    private static IEnumerator GoToTitle()
    {
        yield return QuestScript.E.ChangeRoom(R.Title);
    }

    // The title room goes straight to the main menu when this is set; the game uses it when coming back
    // from other screens, and clears it again itself.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(RoomTitle), nameof(RoomTitle.OnEnterRoomAfterFade))]
    private static void RoomTitle_OnEnterRoomAfterFade()
    {
        if (!Plugin.SkipIntros.Value) return;

        PlayerPrefs.SetInt("SkipTitleScreen", 1);
    }

    // The game's Fullscreen choice is exclusive full screen; it becomes borderless.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(GuiSettings), nameof(GuiSettings.SetDisplay))]
    private static void GuiSettings_SetDisplay(ref FullScreenMode screenMode)
    {
        if (screenMode == FullScreenMode.ExclusiveFullScreen)
        {
            screenMode = FullScreenMode.FullScreenWindow;
        }
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(GuiErrorHandler), nameof(GuiErrorHandler.Show))]
    private static bool GuiErrorHandler_Show()
    {
        return !Plugin.HideErrorPopups.Value;
    }
}
