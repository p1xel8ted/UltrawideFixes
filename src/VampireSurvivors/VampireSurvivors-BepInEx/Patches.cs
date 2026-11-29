using System.Diagnostics.CodeAnalysis;
using PhaserPort;
using Unity.Mathematics;
using static VampireSurvivors.DisplayMetrics;
using static VampireSurvivors.PatchConstants;
using static VampireSurvivors.Logger;

namespace VampireSurvivors;


[SuppressMessage("ReSharper", "InconsistentNaming")]
[Harmony]
public static class Patches
{
    /// <summary>Timestamp of last toggle attempt for debounce logic.</summary>
    private static float _lastToggleTime = -999f;

    /// <summary>
    /// Called every frame from LateUpdate to check for spawn zone toggle key press.
    /// Only handles input polling - the actual rect updates are triggered by the
    /// SettingChanged event handler in Plugin.cs.
    /// </summary>
    internal static void CheckToggleKey()
    {
        if (!Input.GetKeyDown(Plugin.ExpandSpawnZoneToggle.Value)) return;

        var currentTime = Time.time;
        if (currentTime - _lastToggleTime >= ToggleDebounceTime)
        {
            _lastToggleTime = currentTime;
            Plugin.ExpandSpawnZone.Value = !Plugin.ExpandSpawnZone.Value;
        }
        else
        {
            Info($"Toggle ignored - please wait {ToggleDebounceTime:F1} seconds between toggles.");
        }
    }

    /// <summary>
    /// The game caps the width of its play area at 16:10. Everything that asks what's on screen
    /// (enemy spawns and despawns, weapon targeting, stage events, bouncing projectiles) starts here,
    /// so widening it fixes them all at once.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RenderingHelper), nameof(RenderingHelper.UpdateRendererForLandscape))]
    public static void RenderingHelper_UpdateRendererForLandscape(ref float2 __result)
    {
        if (!Plugin.ExpandSpawnZone.Value) return;

        var aspect = Screen.width / (float)Screen.height;
        if (aspect > NativeAspectRatio)
        {
            __result.x = __result.y * aspect;
        }
    }

    /// <summary>
    /// Rebuilds the spawn areas of running stages after the toggle changes.
    /// </summary>
    internal static void UpdateStageRects()
    {
        foreach (var stage in Resources.FindObjectsOfTypeAll<Stage>())
        {
            if (!stage._mainCamera) continue;

            stage.InitRects();
            ResizePlayerRects(stage);
            Info($"Rebuilt spawn areas for stage: {stage.name}");
        }
    }

    /// <summary>
    /// The game sizes each player's spawn and despawn areas once and never again,
    /// so resize them in place with the same margins the game uses.
    /// </summary>
    private static void ResizePlayerRects(Stage stage)
    {
        var width = stage._widthRect;
        var height = stage._heightRect;

        ResizeRects(stage._playerRects, width * 1.4f, height * 1.6f);
        ResizeRects(stage._spawnOuterRects, width + 1.5f, height + 1.5f);
        ResizeRects(stage._spawnInnerRects, width + 0.75f, height + 0.75f);
    }

    private static void ResizeRects(Il2CppSystem.Collections.Generic.Dictionary<Objects.Characters.CharacterController, Rect> rects, float width, float height)
    {
        if (rects == null) return;

        var players = new List<Objects.Characters.CharacterController>();
        foreach (var entry in rects)
        {
            players.Add(entry.Key);
        }

        foreach (var player in players)
        {
            var center = rects[player].center;
            rects[player] = new Rect(center.x - width * 0.5f, center.y - height * 0.5f, width, height);
        }
    }

    private static bool _introDone;

    /// <summary>
    /// Plays the title intro very fast the first time. Its animation events still fire,
    /// so the game moves on to the title screen by itself.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(BackgroundPage), nameof(BackgroundPage.OnEnable))]
    public static void BackgroundPage_OnEnable(BackgroundPage __instance)
    {
        if (_introDone || !Plugin.SkipIntro.Value || !__instance._Animator) return;

        __instance._Animator.speed = IntroSpeed;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(BackgroundPage), nameof(BackgroundPage.ProceedToNextPage))]
    public static void BackgroundPage_ProceedToNextPage(BackgroundPage __instance)
    {
        if (_introDone) return;

        _introDone = true;
        if (__instance._Animator)
        {
            __instance._Animator.speed = 1f;
        }
    }

    private static bool _landingDone;

    /// <summary>
    /// Moves past "press any key to start" the first time it shows.
    /// </summary>
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LandingScreenPage), nameof(LandingScreenPage.Update))]
    public static void LandingScreenPage_Update(LandingScreenPage __instance)
    {
        if (_landingDone || !Plugin.SkipIntro.Value) return;

        _landingDone = true;
        __instance.MoveToNextView();
    }

    /// <summary>
    /// The save warning skips itself once it has been shown, so mark it as shown.
    /// </summary>
    [HarmonyPrefix]
    [HarmonyPatch(typeof(AppWarningState), nameof(AppWarningState.OnEnter))]
    public static void AppWarningState_OnEnter()
    {
        if (!Plugin.SkipIntro.Value) return;

        AppWarningState.HasShown = true;
    }

    /// <summary>
    /// Scales background elements to properly fill ultra-wide displays without stretching.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Stage), nameof(Stage.SetupFancyBackground))]
    public static void Stage_SetupFancyBackground(Stage __instance)
    {
        var mainCamera = Camera.main;
        if (!mainCamera) return;

        var cameraTransform = mainCamera.transform;

        foreach (var obj in cameraTransform)
        {
            var child = obj.TryCast<Transform>();
            if (child && child.name.Contains("Background", StringComparison.OrdinalIgnoreCase))
            {
                child.localScale = new Vector3(PositiveScaleFactor, PositiveScaleFactor, 1f);
            }
        }
    }

    /// <summary>
    /// Forces UI canvases to use Expand mode for proper ultra-wide scaling.
    /// Excludes debug/inspector UIs (e.g., UnityExplorer's "sinai" UI).
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.name.Contains("sinai", StringComparison.OrdinalIgnoreCase)) return;

        if (__instance.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize)
        {
            __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.Expand;
        }
    }

    /// <summary>
    /// Scales specific UI elements horizontally to prevent stretching on ultra-wide displays.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIView), nameof(UIView.OnEnable))]
    public static void UIView_OnEnable(UIView __instance)
    {
        var transform = __instance.transform;
        if (!transform) return;

        foreach (var elementName in ScaleTheseUIElements)
        {
            var element = transform.Find(elementName);
            if (element)
            {
                element.localScale = new Vector3(PositiveScaleFactor, 1f, 1f);
            }
        }
    }

    /// <summary>
    /// Adjusts viewport settings to use actual screen resolution instead of game's default.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ViewportCrop), nameof(ViewportCrop.Awake))]
    public static void ViewportCrop_Awake(ViewportCrop __instance)
    {
        __instance._referenceResolution = new Vector2(MainWidth, MainHeight);
        __instance._referenceAspectRatio = MainAspect;
    }

    /// <summary>
    /// Disables aspect ratio masks that would letterbox the game on ultra-wide displays.
    /// </summary>
    [HarmonyPostfix]
    [HarmonyPatch(typeof(AspectMask), nameof(AspectMask.Start))]
    public static void AspectMask_Start(AspectMask __instance)
    {
        __instance.gameObject.SetActive(false);
    }
}
