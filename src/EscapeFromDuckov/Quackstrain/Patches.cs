using System.Reflection.Emit;
using Duckov.Options;
using Cysharp.Threading.Tasks;

namespace Quackstrain;

internal static class Patches
{
    private static GameCamera camera;
    private static float original;

    internal static DuckovResolution Native => new(Display.main.systemWidth, Display.main.systemHeight);

    [HarmonyPatch(typeof(Title), nameof(Title.Start))]
    internal static class StartMenu
    {
        private static bool Prefix(Title __instance)
        {
            if (!Settings.Skip) return true;
            Log("Skipping the title timeline and opening the main menu.");
            __instance.fadeGroup.SkipHide();
            __instance.ContinueTask().Forget();
            // Evaluate the menu pose before Unity renders the transition's title frame.
            var transition = __instance.timelineToMainMenu;
            if (transition && transition.duration > 0 && !double.IsInfinity(transition.duration))
            {
                transition.time = Math.Max(0, transition.duration - 1.0 / 60);
                transition.Evaluate();
            }
            return false;
        }
    }

    internal static void FirstRun()
    {
        if (Settings.NativeSaved.Value)
        {
            Log("Native resolution was previously saved. Keeping the selected size.");
            return;
        }
        var size = Native;
        if (size.width <= 0 || size.height <= 0) return;
        OptionsManager.Save(ResolutionSetter.Key_Resolution, size);
        var saved = OptionsManager.Load(ResolutionSetter.Key_Resolution, default(DuckovResolution));
        Log($"Requested native resolution {size}. Game saved {saved}.");
        if (saved.Equals(size)) { Settings.NativeSaved.Value = true; }
    }

    // Duckov disables an entry permanently when ActivateMod returns null during a scan.
    // Filter automatic activation separately to preserve the user's Workshop preference.
    [HarmonyPatch(typeof(ModManager), nameof(ModManager.ShouldActivateMod))]
    internal static class WorkshopScan
    {
        private static void Postfix(ModInfo info, ref bool __result)
        {
            if (!__result || info.name != "Quackstrain") return;
            __result = false;
            Log("Skipped duplicate Workshop Quackstrain during automatic activation.");
        }
    }

    [HarmonyPatch(typeof(ModManager), nameof(ModManager.ActivateMod))]
    internal static class WorkshopActivation
    {
        private static bool Prefix(ModInfo info)
        {
            if (info.name != "Quackstrain") return true;
            Log("Skipped manual activation of Quackstrain because the BepInEx fix is running.");
            return false;
        }
    }

    [HarmonyPatch(typeof(ResolutionSetter), nameof(ResolutionSetter.GetResolutions))]
    internal static class Resolutions
    {
        private static void Postfix(ref DuckovResolution[] __result)
        {
            var size = Native;
            __result = __result.Append(size).Distinct().ToArray();
            Log($"Included native {size} once in {__result.Length} resolutions.");
        }
    }

    [HarmonyPatch(typeof(ResolutionSetter), nameof(ResolutionSetter.ScreenModeToFullScreenMode))]
    internal static class WindowMode
    {
        private static void Postfix(ref FullScreenMode __result)
        {
            if (__result == FullScreenMode.ExclusiveFullScreen)
            {
                __result = FullScreenMode.FullScreenWindow;
                Log("Changed exclusive mode to borderless.");
            }
            Log($"Game requested {__result}.");
        }
    }

    [HarmonyPatch(typeof(GameCamera), nameof(GameCamera.UpdateFov))]
    internal static class FieldOfView
    {
        // Duckov recalculates currentFov from its zoom endpoints and aim progress.
        // Leave that value alone so the multiplier never feeds back into aiming.
        private static void Postfix(GameCamera __instance, float ___currentFov)
        {
            if (!__instance.mainVCam || __instance != GameCamera.Instance) return;
            camera = __instance;
            original = ___currentFov;
            ref var lens = ref camera.mainVCam.m_Lens;
            var desired = Mathf.Clamp(original * Settings.Fov, 1f, 179f);
            if (Mathf.Approximately(lens.FieldOfView, desired)) return;
            lens.FieldOfView = desired;
            if (Mathf.Approximately(original, camera.defaultFOV) || Mathf.Approximately(original, camera.adsFOV))
            {
                Log($"Gameplay FOV changed from {original:F2} to {lens.FieldOfView:F2}.");
            }
        }
    }

    internal static void Restore()
    {
        if (camera && camera.mainVCam) { camera.mainVCam.m_Lens.FieldOfView = original; }
        camera = null;
    }

    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    internal static class Effects
    {
        private static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> instructions)
        {
            var active = AccessTools.Field(typeof(VolumeComponent), nameof(VolumeComponent.active));
            var found = false;
            foreach (var instruction in instructions)
            {
                if (instruction.LoadsField(active))
                {
                    instruction.opcode = OpCodes.Call;
                    instruction.operand = AccessTools.Method(typeof(Settings), nameof(Settings.Enabled));
                    found = true;
                }
                yield return instruction;
            }
            if (!found) { throw new InvalidOperationException("VolumeComponent.active was not read."); }
        }
    }
}
