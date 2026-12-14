using PixelPerfectCamera = UnityEngine.Rendering.Universal.PixelPerfectCamera;

namespace Farlands;

// Fits the camera and the game's UI to wide screens.
internal static class Layout
{
    private const float GameAspect = 16f / 9f;
    private const string HudBox = "BaseCanvas";
    private const string DialogueRoot = "Dialogue Manager";

    private static readonly Dictionary<CanvasScaler, (CanvasScaler.ScreenMatchMode Mode, float Match, Vector2 Reference)> GameScalers = new();
    private static readonly Dictionary<AspectRatioFitter, float> GameRatios = new();
    private static readonly Dictionary<PixelPerfectCamera, Vector2Int> GameReferences = new();

    private static float ScreenAspect => Screen.width / (float)Screen.height;
    private static bool Wide => ScreenAspect > GameAspect + 0.01f;

    internal static void Refresh()
    {
        Forget(GameScalers);
        Forget(GameRatios);
        Forget(GameReferences);

        foreach (var scaler in UnityEngine.Object.FindObjectsByType<CanvasScaler>(FindObjectsSortMode.None))
        {
            FitScaler(scaler);
        }
        foreach (var fitter in UnityEngine.Object.FindObjectsByType<AspectRatioFitter>(FindObjectsSortMode.None))
        {
            FitHud(fitter);
        }
    }

    internal static void RefreshCameras()
    {
        foreach (var camera in UnityEngine.Object.FindObjectsByType<PixelPerfectCamera>(FindObjectsSortMode.None))
        {
            FitCamera(camera);
        }
    }

    // Drops entries for objects that went with the last scene.
    private static void Forget<TKey, TValue>(Dictionary<TKey, TValue> map) where TKey : UnityEngine.Object
    {
        foreach (var gone in map.Keys.Where(k => !k).ToList())
        {
            map.Remove(gone);
        }
    }

    // The pixel-perfect camera draws a 854x480 picture and stretches it to fit, leaving bars at the sides of
    // a wider screen and at the top and bottom of a narrower one. Its picture is made the screen's shape, keeping
    // the game's height on wider screens and its width on narrower ones, and both are grown for zoom.
    internal static void FitCamera(PixelPerfectCamera camera)
    {
        if (!GameReferences.TryGetValue(camera, out var game))
        {
            game = new Vector2Int(camera.refResolutionX, camera.refResolutionY);
            GameReferences[camera] = game;
            if (camera.cropFrame != PixelPerfectCamera.CropFrame.StretchFill)
            {
                Plugin.Log.LogWarning($"Camera {camera.name} uses crop mode {camera.cropFrame}, not StretchFill; leaving it alone.");
            }
        }
        if (camera.cropFrame != PixelPerfectCamera.CropFrame.StretchFill) return;

        var size = camera.cameraRTSize;
        var zoom = 1f + Plugin.CameraZoom.Value / 100f;
        var width = Mathf.RoundToInt(game.x * zoom);
        var height = Mathf.RoundToInt(game.y * zoom);
        var aspect = size.x / (float)size.y;
        if (aspect > width / (float)height)
        {
            width = Mathf.RoundToInt(height * aspect);
        }
        else
        {
            height = Mathf.RoundToInt(width / aspect);
        }
        if (camera.refResolutionX == width && camera.refResolutionY == height) return;

        camera.refResolutionX = width;
        camera.refResolutionY = height;
        Plugin.Log.LogInfo($"Camera {camera.name}: picture {width}x{height} for a {size.x}x{size.y} screen.");
    }

    // On wide screens every canvas is scaled by height, picked so a 16:9 screen looks exactly as the game had it.
    // The HUD and dialogue canvases are also sized by their own settings.
    internal static void FitScaler(CanvasScaler scaler)
    {
        if (scaler.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;

        if (!GameScalers.TryGetValue(scaler, out var game))
        {
            game = (scaler.screenMatchMode, scaler.matchWidthOrHeight, scaler.referenceResolution);
            GameScalers[scaler] = game;
        }

        var size = 1f;
        if (scaler.transform.Find(HudBox))
        {
            size = Plugin.HudScale.Value / 100f;
        }
        else if (scaler.transform.parent && scaler.transform.parent.name == DialogueRoot)
        {
            size = Plugin.DialogueScale.Value / 100f;
        }

        if (!Wide)
        {
            scaler.screenMatchMode = game.Mode;
            scaler.matchWidthOrHeight = game.Match;
            scaler.referenceResolution = game.Reference / size;
            return;
        }

        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = 1f;
        scaler.referenceResolution = new Vector2(game.Reference.x, 1f / ScaleAt16By9(game)) / size;
    }

    // How big one canvas unit is on a 16:9 screen one unit high, worked out the way Unity's CanvasScaler does.
    private static float ScaleAt16By9((CanvasScaler.ScreenMatchMode Mode, float Match, Vector2 Reference) game)
    {
        var byWidth = GameAspect / game.Reference.x;
        var byHeight = 1f / game.Reference.y;
        return game.Mode switch
        {
            CanvasScaler.ScreenMatchMode.Expand => Mathf.Min(byWidth, byHeight),
            CanvasScaler.ScreenMatchMode.Shrink => Mathf.Max(byWidth, byHeight),
            _ => Mathf.Pow(2f, Mathf.Lerp(Mathf.Log(byWidth, 2f), Mathf.Log(byHeight, 2f), game.Match))
        };
    }

    // The HUD sits in a box the game keeps at 16:9. It is widened to the chosen UI Aspect.
    internal static void FitHud(AspectRatioFitter fitter)
    {
        if (fitter.name != HudBox) return;

        if (!GameRatios.TryGetValue(fitter, out var game))
        {
            game = fitter.aspectRatio;
            GameRatios[fitter] = game;
        }

        var aspect = Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, Plugin.AspectOf(Plugin.UiAspect.Value));
        fitter.aspectRatio = Wide ? Mathf.Max(game, aspect) : game;
    }

    // The Jandusoft logo video is drawn on a full-screen image and gets stretched on wide screens.
    // A copy of the image kept at 16:9 takes its place.
    internal static void FitLogoVideo(GameObject logo)
    {
        var image = logo.GetComponentInChildren<RawImage>(true);
        if (!image)
        {
            Plugin.Log.LogWarning("Could not find the logo video's image.");
            return;
        }

        var shape = image.texture ? image.texture.width / (float)image.texture.height : GameAspect;

        // An image of its own can simply be kept in shape; one on the canvas itself cannot.
        if (!image.GetComponent<Canvas>())
        {
            var own = image.gameObject.AddComponent<AspectRatioFitter>();
            own.aspectMode = AspectRatioFitter.AspectMode.FitInParent;
            own.aspectRatio = shape;
            Plugin.Log.LogInfo("Logo video kept at its own shape.");
            return;
        }

        var copy = new GameObject("Logo Video 16:9", typeof(RectTransform), typeof(RawImage), typeof(AspectRatioFitter));
        var rect = (RectTransform)copy.transform;
        rect.SetParent(image.transform, false);
        rect.anchorMin = Vector2.zero;
        rect.anchorMax = Vector2.one;
        rect.offsetMin = Vector2.zero;
        rect.offsetMax = Vector2.zero;

        var picture = copy.GetComponent<RawImage>();
        picture.texture = image.texture;
        picture.material = image.material;
        picture.color = image.color;
        picture.uvRect = image.uvRect;
        picture.raycastTarget = false;

        var fitter = copy.GetComponent<AspectRatioFitter>();
        fitter.aspectMode = AspectRatioFitter.AspectMode.FitInParent;
        fitter.aspectRatio = shape;

        image.enabled = false;
        Plugin.Log.LogInfo("Logo video kept at its own shape.");
    }
}
