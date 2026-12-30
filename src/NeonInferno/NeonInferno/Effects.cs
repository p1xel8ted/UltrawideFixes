using System.Runtime.CompilerServices;
using UnityEngine.Rendering.Universal;

namespace NeonInferno;

[HarmonyPatch]
internal static class Effects
{
    private static readonly Dictionary<Type, ConfigEntry<bool>> Switches = new();
    private static bool _refresh;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    private static void Register(Volume __instance)
    {
        var profile = __instance.profileRef;
        if (!profile) return;
        foreach (var effect in profile.components)
        {
            if (!effect || Switches.ContainsKey(effect.GetType())) continue;
            var name = System.Text.RegularExpressions.Regex.Replace(effect.GetType().Name, "(?<=[a-z])(?=[A-Z])", " ");
            var description = effect switch
            {
                Bloom => "Allow the glow around bright lights.",
                LiftGammaGain => "Allow colour correction. The game's brightness and gamma controls need this.",
                _ => $"Allow the game's {name} effect."
            };
            var entry = Plugin.Instance.Config.Bind("03. Post-Processing", name, true,
                new ConfigDescription(description, null, new ConfigurationManagerAttributes { Order = Switches.Count + 1 }));
            Switches.Add(effect.GetType(), entry);
            entry.SettingChanged += (_, _) => _refresh = true;
            Plugin.Info($"{profile.name} uses {name}. Game active is {effect.active}, allowed is {entry.Value}.");
        }
    }

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    private static IEnumerable<CodeInstruction> Filter(IEnumerable<CodeInstruction> instructions)
    {
        var active = AccessTools.Field(typeof(VolumeComponent), nameof(VolumeComponent.active));
        var checks = 0;
        foreach (var instruction in instructions)
        {
            if (instruction.LoadsField(active))
            {
                instruction.opcode = OpCodes.Call;
                instruction.operand = AccessTools.Method(typeof(Effects), nameof(Allowed));
                checks++;
            }
            yield return instruction;
        }
        Plugin.Info($"Found {checks} volume activation checks in OverrideData. Zero disables the effect switches.");
    }

    private static bool Allowed(VolumeComponent effect) =>
        effect.active && (!Switches.TryGetValue(effect.GetType(), out var setting) || setting.Value);

    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameSettingsSave), nameof(GameSettingsSave.RefreshBrightnessGamma))]
    private static void ColourChanged() => _refresh = true;

    // URP reuses this camera's stack between draws. Refresh it after a setting
    // changes so the next frame sees both the game's values and our switches.
    internal static void BeforeDraw(Camera camera)
    {
        if (!_refresh || !VolumeManager.instance.isInitialized) return;
        _refresh = false;
        if (!camera.TryGetComponent<UniversalAdditionalCameraData>(out var data) || data.requiresVolumeFrameworkUpdate) return;
        // URP creates a fresh stack itself when this camera has just been enabled.
        if (data.volumeStack is not { isValid: true }) return;
        camera.UpdateVolumeStack(data);
        Plugin.Info($"Updated the cached post-processing settings for {camera.name}.");
    }

    // Both counters compare exact tick numbers. Keep their single-step logic intact and
    // only skip surplus updates above 60 Hz. A slow frame must never skip a milestone.
    private sealed class Clock
    {
        private float _ticks = 0.5f;

        internal bool Step()
        {
            _ticks = Mathf.Min(2f, _ticks + Time.unscaledDeltaTime * 60f);
            if (_ticks < 1f) return false;
            _ticks -= 1f;
            return true;
        }
    }

    private static readonly ConditionalWeakTable<MonoBehaviour, Clock> Clocks = new();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(LightFadeOut), nameof(LightFadeOut.Update))]
    private static bool Fade(LightFadeOut __instance) => Clocks.GetOrCreateValue(__instance).Step();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(S6MCShot5), nameof(S6MCShot5.Update))]
    private static bool Dialogue(S6MCShot5 __instance) => GameSettings.UpdateFrame && Clocks.GetOrCreateValue(__instance).Step();

    // FixedUpdate advances Blend. Update applies that fraction once per rendered frame.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraFollowPoint), nameof(CameraFollowPoint.Update))]
    private static void Follow(CameraFollowPoint __instance, out float __state)
    {
        __state = __instance.Blend;
        if (!__instance.Attached || __state <= 0f || __state >= 1f) return;
        __instance.Blend = 1f - Mathf.Pow(1f - __state, Time.unscaledDeltaTime * 60f);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraFollowPoint), nameof(CameraFollowPoint.Update))]
    private static void RestoreBlend(CameraFollowPoint __instance, float __state) => __instance.Blend = __state;
}
