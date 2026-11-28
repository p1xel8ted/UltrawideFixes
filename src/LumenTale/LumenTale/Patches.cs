namespace LumenTale;

[Harmony]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    // Hide the black bars the game slides in during dialogue and cutscenes.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasManager._EnterLetterbox_d__130), nameof(CanvasManager._EnterLetterbox_d__130.MoveNext))]
    public static void CanvasManager_EnterLetterbox_MoveNext()
    {
        var canvas = CanvasManager.Instance;
        if (!canvas) return;
        if (canvas.LetterboxTop) canvas.LetterboxTop.enabled = false;
        if (canvas.LetterboxBottom) canvas.LetterboxBottom.enabled = false;
    }

    // Skip the studio logo video. The game already skips it when you return to the title screen,
    // so tell it the video has played.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(TitleSceneLoader), nameof(TitleSceneLoader.Awake))]
    public static void TitleSceneLoader_Awake()
    {
        TitleSceneLoader.PlayedIntroOnce = true;
    }

    // Centre the title screen art. It's pinned to the left edge, which leaves the right side empty on ultrawide.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TitleScreen), nameof(TitleScreen.Start))]
    public static void TitleScreen_Start()
    {
        var scene = TitleSceneLoader.Instance ? TitleSceneLoader.Instance.TitleSceneInstance : null;
        if (!scene) return;

        var art = scene.transform.Find("BackgroundCanvas/Art/TitleScreen");
        var rect = art ? art.GetComponent<RectTransform>() : null;
        if (!rect) return;

        rect.anchorMin = rect.anchorMin with { x = 0.5f };
        rect.anchorMax = rect.anchorMax with { x = 0.5f };
        rect.anchoredPosition = rect.anchoredPosition with { x = 0f };
        Plugin.Logger.LogInfo("Centred title screen art");
    }

    // Keep the dialogue box and portrait inside the middle 16:9 of the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(DialogueBoxHandler), nameof(DialogueBoxHandler.Start))]
    public static void DialogueBoxHandler_Start(DialogueBoxHandler __instance)
    {
        if (DisplayMetrics.MainAspect <= NativeAspect) return;

        var rect = __instance.GetComponent<RectTransform>();
        if (!rect) return;

        if (!Mathf.Approximately(rect.anchorMin.x, 0f) || !Mathf.Approximately(rect.anchorMax.x, 1f))
        {
            Plugin.Logger.LogWarning($"Dialogue box isn't stretched across the screen (anchors {rect.anchorMin}-{rect.anchorMax}), left as is");
            return;
        }

        // Fraction of the screen width taken by a 16:9 area, split evenly either side of the centre.
        var half = NativeAspect / DisplayMetrics.MainAspect / 2f;
        rect.anchorMin = rect.anchorMin with { x = 0.5f - half };
        rect.anchorMax = rect.anchorMax with { x = 0.5f + half };
        Plugin.Logger.LogInfo($"Dialogue box limited to 16:9 (anchors x {rect.anchorMin.x:F3}-{rect.anchorMax.x:F3})");
    }
}
