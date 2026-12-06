using System.Reflection.Emit;

namespace TheMummyDemastered;

[Harmony]
[SuppressMessage("ReSharper", "InconsistentNaming")]
public static class Patches
{
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), [typeof(int), typeof(int), typeof(bool), typeof(int)])]
    public static void Screen_SetResolution_WithRefresh(ref int preferredRefreshRate)
    {
        preferredRefreshRate = 0;
    }
    
    // The game shrinks the camera whenever the screen is wider than the room, so most rooms
    // (one 16:9 screen wide) get zoomed in on wide screens. Fit rooms against a 16:9 screen
    // instead, so the view is always as tall as it is at 16:9.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.OverrideSize))]
    public static IEnumerable<CodeInstruction> ProCamera2DNumericBoundaries_OverrideSize(IEnumerable<CodeInstruction> instructions)
    {
        var getAspect = AccessTools.PropertyGetter(typeof(Camera), nameof(Camera.aspect));
        var capped = AccessTools.Method(typeof(Patches), nameof(CappedAspect));
        var replaced = 0;
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(getAspect))
            {
                replaced++;
                yield return new CodeInstruction(OpCodes.Call, capped);
                continue;
            }

            yield return instruction;
        }

        if (replaced == 0)
        {
            Plugin.Log.LogWarning("ProCamera2DNumericBoundaries.OverrideSize: camera aspect not found, rooms will still zoom in on wide screens.");
        }
    }

    public static float CappedAspect(Camera camera)
    {
        return Mathf.Min(camera.aspect, DisplayMetrics.NativeAspect);
    }

    private static float _savedLeft;
    private static float _savedRight;
    private static bool _centred;

    // The game keeps the room's left wall on the screen's left edge, so a room narrower than
    // the screen sits to the left. Widen the room around its middle while the camera position
    // is worked out, so the camera stays centred on it.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.AdjustDelta))]
    public static void ProCamera2DNumericBoundaries_AdjustDelta_Prefix(ProCamera2DNumericBoundaries __instance)
    {
        _centred = false;
        if (!__instance.UseLeftBoundary || !__instance.UseRightBoundary) return;

        var viewWidth = __instance.ProCamera2D.ScreenSizeInWorldCoordinates.x;
        var roomWidth = __instance.RightBoundary - __instance.LeftBoundary;
        if (viewWidth <= roomWidth) return;

        _savedLeft = __instance.LeftBoundary;
        _savedRight = __instance.RightBoundary;
        _centred = true;

        var middle = (_savedLeft + _savedRight) / 2f;
        __instance.LeftBoundary = middle - viewWidth / 2f;
        __instance.RightBoundary = middle + viewWidth / 2f;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ProCamera2DNumericBoundaries), nameof(ProCamera2DNumericBoundaries.AdjustDelta))]
    public static void ProCamera2DNumericBoundaries_AdjustDelta_Postfix(ProCamera2DNumericBoundaries __instance)
    {
        if (!_centred) return;

        __instance.LeftBoundary = _savedLeft;
        __instance.RightBoundary = _savedRight;
        _centred = false;
    }

    // Cutscene pictures and subtitles. Run before the game's own Start, because subtitles are
    // split into lines from their box width there.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CinematicText), nameof(CinematicText.Start))]
    public static void CinematicText_Start(CinematicText __instance)
    {
        FitCinematic(__instance.transform);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CinematicImage), nameof(CinematicImage.Start))]
    public static void CinematicImage_Start(CinematicImage __instance)
    {
        FitCinematic(__instance.transform);
    }

    private static readonly HashSet<int> Fitted = [];

    // Full-screen cutscenes sit in full-width panels under the canvas: keep the whole panel 16:9.
    // In-level dialogue puts its text straight on the canvas: pull just the text into the middle 16:9.
    private static void FitCinematic(Transform t)
    {
        if (!DisplayMetrics.IsWiderThanNative) return;

        var canvas = t.GetComponentInParent<Canvas>();
        if (!canvas) return;

        var root = canvas.rootCanvas.transform;

        // Subtitles are split into lines from their box size, so the canvas has to be scaled
        // to the screen before that happens.
        var scaler = root.GetComponent<CanvasScaler>();
        if (scaler)
        {
            scaler.Handle();
            Canvas.ForceUpdateCanvases();
        }
        var top = t;
        while (top.parent && top.parent != root)
        {
            top = top.parent;
        }

        if (top.parent != root) return;

        var rect = top as RectTransform;
        if (!rect || !Fitted.Add(rect.GetInstanceID())) return;

        var fullScreen = rect.anchorMin is { x: <= 0.01f, y: <= 0.01f } && rect.anchorMax is { x: >= 0.99f, y: >= 0.99f };
        if (fullScreen)
        {
            var fitter = rect.gameObject.AddComponent<AspectRatioFitter>();
            fitter.aspectMode = AspectRatioFitter.AspectMode.HeightControlsWidth;
            fitter.aspectRatio = DisplayMetrics.NativeAspect;
            fitter.UpdateRect();
            Plugin.Log.LogInfo($"Cutscene '{root.name}/{rect.name}' kept to 16:9.");
            return;
        }

        var inset = (1f - DisplayMetrics.NativeAspect / DisplayMetrics.CurrentAspect) / 2f;
        var min = rect.anchorMin;
        var max = rect.anchorMax;
        min.x = inset + min.x * (1f - 2f * inset);
        max.x = inset + max.x * (1f - 2f * inset);
        rect.anchorMin = min;
        rect.anchorMax = max;
        Plugin.Log.LogInfo($"Subtitle '{root.name}/{rect.name}' moved into the middle 16:9.");
    }

    // The options menu builds its resolution list just before asking for the closest match,
    // so the monitor's own size can be added to it here.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UiUtils), nameof(UiUtils.FindClosestResolution))]
    public static void UiUtils_FindClosestResolution(List<string> resolutions)
    {
        var width = DisplayMetrics.MonitorWidth;
        var height = DisplayMetrics.MonitorHeight;
        foreach (var entry in resolutions)
        {
            if (UiUtils.DecodeResolution(entry, out var w, out var h) && w == width && h == height) return;
        }

        resolutions.Add($"{width} x {height}");
        Plugin.Log.LogInfo($"Added the monitor's resolution, {width} x {height}, to the game's list.");
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(SplashScreen), nameof(SplashScreen.Start))]
    public static bool SplashScreen_Start(SplashScreen __instance)
    {
        if (!Plugin.SkipIntro.Value) return true;

        SkipSplash(__instance);
        return false;
    }

    // Does what the logo scene does when its time is up, straight away.
    internal static void SkipSplash(SplashScreen splash)
    {
        Plugin.Log.LogInfo($"Skipping the '{splash.name}' logo, going to '{splash.NextScene}'.");
        DynamicAssets.PreloadBundle("startup");
        SceneLoader.GotoScene(splash.NextScene, string.Empty, Vector2.zero, 1f, 0f);
        Transition.Snap();
    }

    private static readonly HashSet<int> _canvasScalerLogged = [];

    private const string Sinai = "sinai";

    // Size the UI from the screen height, so it is as big as at 16:9 and wider screens add room at the sides.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        if (__instance.name.IndexOf(Sinai, StringComparison.OrdinalIgnoreCase) >= 0)
        {
            if (_canvasScalerLogged.Add(__instance.GetInstanceID()))
            {
                Plugin.Log.LogInfo($"[CanvasScaler] '{__instance.name}': skipped (UnityExplorer-owned).");
            }

            return;
        }

        if (__instance.name == "UI")
        {
            var bg = __instance.transform.Find("FileSelectBg");
            if (bg)
            {
                bg.localScale = new Vector3(Mathf.Max(1f, DisplayMetrics.CurrentAspect / DisplayMetrics.NativeAspect), 1f, 1f);
            }
        }

        if (!DisplayMetrics.IsWiderThanNative) return;

        if (__instance.screenMatchMode == CanvasScaler.ScreenMatchMode.MatchWidthOrHeight && Mathf.Approximately(__instance.matchWidthOrHeight, 1f))
        {
            if (_canvasScalerLogged.Add(__instance.GetInstanceID()))
            {
                Plugin.Log.LogInfo($"[CanvasScaler] '{__instance.name}': already MatchWidthOrHeight/1.0, no change.");
            }

            return;
        }

        var beforeMode = __instance.screenMatchMode;
        var beforeMatch = __instance.matchWidthOrHeight;
        __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        __instance.matchWidthOrHeight = 1f;
        if (_canvasScalerLogged.Add(__instance.GetInstanceID()))
        {
            Plugin.Log.LogInfo($"[CanvasScaler] '{__instance.name}': {beforeMode}/{beforeMatch:F2} -> MatchWidthOrHeight/1.0");
        }
    }

    private static Hud _hud;
    private static Vector2 _healthPos;
    private static Vector2 _weaponsPos;
    private static Vector2 _minimapPos;

    // The game reads where the boxes sit when the HUD starts, but on a wide screen the HUD canvas
    // has not been resized yet at that point, which puts them too close to the middle. Resize it first.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Hud), nameof(Hud.Start))]
    public static void Hud_Start_Prefix(Hud __instance)
    {
        var scaler = __instance.GetComponentInParent<CanvasScaler>();
        if (!scaler) return;

        scaler.Handle();
        Canvas.ForceUpdateCanvases();
    }

    // The game moves the health, weapon and map boxes to their base positions every tick.
    // Note where the game put them, then spread them out to the chosen UI Aspect.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Hud), nameof(Hud.Start))]
    public static void Hud_Start(Hud __instance)
    {
        _hud = __instance;

        // The boxes are pinned to the canvas edges, so take off what the wider canvas already added
        // to get their 16:9 places.
        var canvas = __instance.GetComponentInParent<Canvas>();
        var already = canvas ? Mathf.Max(0f, ((RectTransform)canvas.rootCanvas.transform).rect.width / 2f - 135f * DisplayMetrics.NativeAspect) : 0f;
        _healthPos = Spread(__instance.m_healthBasePos, -already);
        _weaponsPos = Spread(__instance.m_weaponsBasePos, -already);
        _minimapPos = Spread(__instance.m_minimapBasePos, -already);
        ApplyHudPositions();
    }

    internal static void ApplyHudPositions()
    {
        if (!_hud) return;

        var aspect = Plugin.UiAspect.Value == "Auto" ? DisplayMetrics.CurrentAspect : Mathf.Min(DisplayMetrics.CurrentAspect, DisplayMetrics.AspectOf(Plugin.UiAspect.Value));

        // The HUD canvas is 270 units tall, so each side gains this much over 16:9.
        var extra = Mathf.Max(0f, 135f * (aspect - DisplayMetrics.NativeAspect));
        _hud.m_healthBasePos = Spread(_healthPos, extra);
        _hud.m_weaponsBasePos = Spread(_weaponsPos, extra);
        _hud.m_minimapBasePos = Spread(_minimapPos, extra);
        Plugin.Log.LogInfo($"HUD spread to {aspect:F2} on a {Screen.width}x{Screen.height} screen: health {_hud.m_healthBasePos}, weapons {_hud.m_weaponsBasePos}, map {_hud.m_minimapBasePos}.");
    }

    private static Vector2 Spread(Vector2 position, float extra)
    {
        return new Vector2(position.x + Mathf.Sign(position.x) * extra, position.y);
    }
}
