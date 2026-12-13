using System.Reflection.Emit;
using Com.LuisPedroFonseca.ProCamera2D;
using FMODUnity;
using LGTS.Characters.Core;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace LittleGoodyTwoShoes;

[HarmonyPatch]
internal static class Patches
{
    private static Volume volume;
    private static float originalWeight;
    private static Camera zoomCamera;
    private static float originalSize;
    private static DialogueWindow dialogue;

    // Both branches set up input and the first launch also asks for a control layout and voice language.
    [HarmonyTranspiler, HarmonyPatch(typeof(SceneMaster), nameof(SceneMaster.StartSceneMaster))]
    private static IEnumerable<CodeInstruction> ShortenWarning(IEnumerable<CodeInstruction> instructions)
    {
        foreach (var code in instructions)
        {
            if (code.opcode == OpCodes.Ldc_R4 && (float)code.operand == 6.5f)
            {
                yield return CodeInstruction.Call(() => WarningTime()).MoveLabelsFrom(code);
                continue;
            }
            yield return code;
        }
    }

    private static float WarningTime() => Plugin.SkipIntro.Value ? 0f : 6.5f;

    [HarmonyPostfix, HarmonyPatch(typeof(SceneMaster), nameof(SceneMaster.StartSceneMaster))]
    private static void HideWarning(SceneMaster __instance)
    {
        if (Plugin.SkipIntro.Value && __instance.photosensitiveWarning)
        {
            __instance.photosensitiveWarning.SetActive(false);
        }
    }

    // Keep the scene subscriptions and cleanup in GoToOpeningVideo. New Game also uses VideoScene.
    [HarmonyTranspiler, HarmonyPatch(typeof(SceneMaster), nameof(SceneMaster.GoToOpeningVideo))]
    private static IEnumerable<CodeInstruction> OpeningScene(IEnumerable<CodeInstruction> instructions)
    {
        foreach (var code in instructions)
        {
            if (code.LoadsConstant((int)SceneEnum.VideoScene))
            {
                yield return CodeInstruction.Call(() => FirstScene()).MoveLabelsFrom(code);
                continue;
            }
            yield return code;
        }
    }

    private static SceneEnum FirstScene() => Plugin.SkipIntro.Value || Plugin.StraightToMenu.Value ? SceneEnum.TitleScreen : SceneEnum.VideoScene;

    [HarmonyPostfix, HarmonyPatch(typeof(TitleScreenManager), nameof(TitleScreenManager.Start))]
    private static void SkipAnimation(TitleScreenManager __instance)
    {
        if (!Plugin.StraightToMenu.Value) return;
        var flash = GameObject.Find("IntroAnimation ---------------------/flash title");
        if (flash)
        {
            flash.SetActive(false);
        }
        if (!__instance.musicInstance.isValid())
        {
            __instance.PlayTitleMusic();
        }
        // ShowLogo yields the controller normally installed by the press-any-key animation.
        __instance.OnAfterShowAnyKeyPressed();
        __instance.ShowLogo();
        Plugin.Log.LogInfo("Skipped the title animation and button prompt.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(RuntimeManager), nameof(RuntimeManager.PlayOneShot), typeof(string), typeof(Vector3))]
    private static bool PlayVoice(string path)
    {
        return Plugin.TitleVoice.Value || !path.StartsWith("event:/Sfx/UI/GameTitleVO_", StringComparison.Ordinal);
    }

    [HarmonyPostfix, HarmonyPatch(typeof(LightingLoader), nameof(LightingLoader.Load))]
    private static void LightingLoaded(LightingLoader __instance)
    {
        volume = __instance._currentVolume;
        if (!volume) return;
        originalWeight = volume.weight;
        ApplyIntensity();
    }

    internal static void ApplyIntensity()
    {
        if (volume)
        {
            volume.weight = originalWeight * Plugin.Intensity.Value;
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(DialogueWindow), nameof(DialogueWindow.StartConversation))]
    private static void ConversationStarted(DialogueWindow __instance)
    {
        dialogue = __instance;
        RefreshDialogue();
        if (!Plugin.ToolButtons.Value)
        {
            dialogue.settingsPanel.SetActive(false);
        }
    }

    internal static void ShowToolButtons()
    {
        if (dialogue && dialogue.settingsPanel)
        {
            dialogue.settingsPanel.SetActive(Plugin.ToolButtons.Value);
        }
    }

    internal static void RefreshDialogue()
    {
        if (dialogue && dialogue.GO_Frame)
        {
            dialogue.GO_Frame.SetActive(!dialogue._frameless && Plugin.DialogueFrame.Value);
        }
    }

    // Rooms smaller than the view make the camera zoom in. Check that against the original view width
    // so the wider screen shows more scenery instead of zooming.
    [HarmonyTranspiler, HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.OverrideSize))]
    private static IEnumerable<CodeInstruction> KeepHeight(IEnumerable<CodeInstruction> instructions)
    {
        var getter = AccessTools.PropertyGetter(typeof(Camera), nameof(Camera.aspect));
        foreach (var code in instructions)
        {
            yield return code;
            if (code.Calls(getter))
            {
                yield return CodeInstruction.Call((float aspect) => LimitAspect(aspect));
            }
        }
    }

    private static float LimitAspect(float aspect) => Mathf.Min(aspect, Plugin.Native);

    // The camera stops at the room edges as it does at 16:9. A room narrower than the screen is centred,
    // so what lies past it is split evenly instead of all on one side.
    [HarmonyPostfix, HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.AdjustDelta))]
    private static void CentreNarrowRoom(ProCamera2DNumericBoundaries __instance, ref Vector3 __result)
    {
        if (!__instance.enabled || !__instance.UseNumericBoundaries || !__instance.UseLeftBoundary || !__instance.UseRightBoundary) return;
        var rig = __instance.ProCamera2D;
        if (__instance.RightBoundary - __instance.LeftBoundary >= rig.ScreenSizeInWorldCoordinates.x) return;
        var centre = (__instance.LeftBoundary + __instance.RightBoundary) / 2;
        __result = __instance.VectorHV(centre - __instance.Vector3H(rig.LocalPosition), __instance.Vector3V(__result));
    }

    // Restore the camera before the next simulation step so scripted zooms never compound.
    internal static void BeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (!Plugin.ZoomEnabled.Value || Plugin.Zoom.Value == 1f || !camera.orthographic || !camera.TryGetComponent<ProCamera2D>(out _)) return;
        zoomCamera = camera;
        originalSize = camera.orthographicSize;
        camera.orthographicSize = Mathf.Max(2f, originalSize * Plugin.Zoom.Value);
    }

    internal static void EndCamera(ScriptableRenderContext context, Camera camera)
    {
        if (camera != zoomCamera) return;
        camera.orthographicSize = originalSize;
        zoomCamera = null;
    }

    // The camera follows on the 50 physics steps a second and characters are only drawn at those steps,
    // so at higher frame rates the whole screen judders. Moving the camera every frame needs the
    // characters drawn between steps as well, or they judder against the scenery instead.
    // The game moves the camera every frame during cutscenes and puts it back on physics steps after each one.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ProCamera2D), nameof(ProCamera2D.FixedUpdate))]
    public static void ProCamera2D_FixedUpdate(ProCamera2D __instance)
    {
        if (__instance.UpdateType == UpdateType.FixedUpdate)
        {
            __instance.UpdateType = UpdateType.LateUpdate;
        }
    }

    internal static void SmoothScene(Scene scene, LoadSceneMode mode)
    {
        var count = Resources.FindObjectsOfTypeAll<LGTS_CharacterController>().Where(c => c.gameObject.scene == scene).Count(Smooth);
        Plugin.Log.LogInfo($"Smooth movement on for {count} characters in {scene.name}.");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Vector3), typeof(Quaternion))]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Transform), typeof(bool))]
    [HarmonyPatch(typeof(Object), nameof(Object.Instantiate), typeof(Object), typeof(Vector3), typeof(Quaternion), typeof(Transform))]
    public static void Object_Instantiate(Object __result)
    {
        var root = __result switch
        {
            GameObject go => go,
            Component component => component.gameObject,
            _ => null
        };
        if (!root) return;
        foreach (var character in root.GetComponentsInChildren<LGTS_CharacterController>(true))
        {
            Smooth(character);
        }
    }

    private static bool Smooth(LGTS_CharacterController character)
    {
        var body = character.GetComponent<Rigidbody2D>();
        if (!body || body.interpolation != RigidbodyInterpolation2D.None) return false;
        body.interpolation = RigidbodyInterpolation2D.Interpolate;
        return true;
    }
}
