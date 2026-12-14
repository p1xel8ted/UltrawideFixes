using PowerTools.Quest;

namespace LocoMotive;

internal static class Layout
{
    internal const float GameAspect = 16f / 9f;

    // Full-screen menus. Their contents stay 16:9; only their backdrops are widened.
    private static readonly string[] Menus = ["GuiMainMenu", "GuiSettings", "GuiNavigation", "GuiSave", "GuiTitle", "GuiMedicalRecords", "GuiPause", "GuiChapterSelect", "GuiCredits", "GuiAutosaveDisclaimer", "GuiDisclaimer"];

    // Pictures that cover a whole menu or overlay and should reach the screen edges.
    private static readonly string[] Backdrops = ["Background", "ImgVignette", "ImgMask", "ImgFade", "ImgOutro", "ImgIntro", "ImgFog"];

    private static readonly List<GuiComponent> Guis = [];
    private static readonly Dictionary<RectTransform, (float min, float max)> GameOffsets = [];

    private static readonly Dictionary<RenderTexture, (int width, int height, float size, float quadHeight)> GamePictures = [];
    private static float _gameGuiSize;
    private static float _gameGuiMatch = -1f;

    private static float ScreenAspect => Screen.width / (float)Screen.height;

    // On screens narrower than 16:9 the view keeps the game's width and grows taller by this much; 1 otherwise.
    internal static float NarrowScale => Mathf.Max(1f, GameAspect / ScreenAspect);

    private static float UiAspect => Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Plugin.AspectOf(Plugin.UiAspect.Value);

    internal static void Refresh()
    {
        var pq = PowerTools.Singleton<PowerQuest>.GetValid() ? PowerTools.Singleton<PowerQuest>.Get : null;
        var camera = pq?.GetCamera()?.GetInstance();
        if (camera)
        {
            FitPixelCamera(camera);
        }
        FitGuiCamera();

        Guis.RemoveAll(g => !g);
        foreach (var gui in Guis)
        {
            FitGui(gui);
        }
    }

    // The game boxes its room and menu cameras to 16:9, with bars on wider and narrower screens. That box now
    // fills the window; narrower boxes, like the 4:3 one the opening scene grows out of, are left alone.
    internal static float BoxAspect(float designed)
    {
        if (designed < GameAspect - 0.01f) return designed;
        return designed > GameAspect + 0.01f ? Mathf.Max(designed, ScreenAspect) : ScreenAspect;
    }

    // The world is drawn into a 16:9 picture that is then shown on screen. It is made the screen's shape:
    // as wide as the screen at the game's height, or on narrower screens as tall as it at the game's width.
    internal static void FitPixelCamera(QuestCameraComponent questCamera)
    {
        if (!questCamera.m_pixelCam) return;

        var camera = questCamera.m_pixelCam.GetComponent<Camera>();
        var texture = camera ? camera.targetTexture : null;
        if (!texture) return;

        var quad = questCamera.m_pixelCam.transform.GetChild(0);
        if (!GamePictures.TryGetValue(texture, out var game))
        {
            game = (texture.width, texture.height, camera.orthographicSize, quad.localScale.y);
            GamePictures[texture] = game;
        }

        var height = Mathf.CeilToInt(game.height * NarrowScale);
        var width = Mathf.Max(game.width, Mathf.CeilToInt(height * ScreenAspect));
        if (texture.width != width || texture.height != height)
        {
            texture.Release();
            texture.width = width;
            texture.height = height;
            texture.Create();
            camera.ResetAspect();
            Plugin.Log.LogInfo($"World picture is now {texture.width}x{texture.height}.");
        }

        camera.orthographicSize = game.size * height / game.height;
        quad.localScale = new Vector3(width, game.quadHeight * height / game.height, quad.localScale.z);
    }

    // The interface camera and canvas grow taller in the same way on narrower screens, so nothing built for
    // the game's width is cut off at the sides.
    internal static void FitGuiCamera()
    {
        if (!PowerTools.Singleton<PowerQuest>.GetValid()) return;
        var pq = PowerTools.Singleton<PowerQuest>.Get;
        if (!pq.m_cameraGui) return;

        if (_gameGuiSize <= 0f)
        {
            _gameGuiSize = pq.m_cameraGui.orthographicSize;
        }
        var size = _gameGuiSize * NarrowScale;
        if (pq.m_cameraGui.orthographicSize != size)
        {
            pq.m_cameraGui.orthographicSize = size;
        }

        var scaler = pq.m_canvas ? pq.m_canvas.GetComponent<CanvasScaler>() : null;
        if (!scaler) return;
        if (_gameGuiMatch < 0f)
        {
            _gameGuiMatch = scaler.matchWidthOrHeight;
        }
        var match = NarrowScale > 1f ? 0f : _gameGuiMatch;
        if (scaler.matchWidthOrHeight != match)
        {
            scaler.matchWidthOrHeight = match;
        }
    }

    internal static void AddGui(GuiComponent gui)
    {
        if (!Guis.Contains(gui))
        {
            Guis.Add(gui);
        }
        FitGui(gui);
    }

    // Each interface screen fills the canvas, which is now as wide as the window. Menus are held at 16:9 and
    // everything else at the UI Aspect setting, with their backdrops stretched back out to the edges.
    private static void FitGui(GuiComponent gui)
    {
        var rect = (RectTransform)gui.transform;
        if (rect.parent is not RectTransform canvas) return;

        var canvasSize = canvas.rect.size;
        if (canvasSize.y <= 0) return;

        var menu = Menus.Any(m => gui.name.StartsWith(m));
        var aspect = Mathf.Min(menu ? GameAspect : UiAspect, canvasSize.x / canvasSize.y);

        // Anchored to a centred share of the canvas, so the result doesn't depend on each screen's pivot.
        var share = canvasSize.y * aspect / canvasSize.x;
        rect.anchorMin = new Vector2(0.5f - share / 2f, rect.anchorMin.y);
        rect.anchorMax = new Vector2(0.5f + share / 2f, rect.anchorMax.y);
        rect.offsetMin = new Vector2(0f, rect.offsetMin.y);
        rect.offsetMax = new Vector2(0f, rect.offsetMax.y);

        var side = Mathf.Max(0f, canvasSize.x - canvasSize.y * aspect) / 2f;
        foreach (Transform child in rect)
        {
            if (!Backdrops.Contains(child.name) || child is not RectTransform backdrop) continue;

            Widen(backdrop, side);
            // The gold frame drawn inside a menu's mask stays around the menu itself.
            if (backdrop.Find("ImgPattern") is RectTransform frame)
            {
                Widen(frame, -side);
            }
            // The settings backdrop keeps its picture's shape, which leaves the room showing at the sides.
            if (backdrop.Find("Background") is RectTransform fill && fill.TryGetComponent<Image>(out var image))
            {
                image.preserveAspect = false;
            }
        }
    }

    private static void Widen(RectTransform rect, float side)
    {
        if (rect.anchorMin.x != 0f || rect.anchorMax.x != 1f) return;

        if (!GameOffsets.TryGetValue(rect, out var game))
        {
            game = (rect.offsetMin.x, rect.offsetMax.x);
            GameOffsets[rect] = game;
        }
        rect.offsetMin = new Vector2(game.min - side, rect.offsetMin.y);
        rect.offsetMax = new Vector2(game.max + side, rect.offsetMax.y);
    }

    // Save slot pictures are taken at the room camera's shape and shown in a 16:9 frame.
    internal static float ThumbnailAspect(Camera camera)
    {
        return Mathf.Min(camera.aspect, GameAspect);
    }
}
