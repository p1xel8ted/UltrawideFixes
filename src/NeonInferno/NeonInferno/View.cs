namespace NeonInferno;

internal static class View
{
    private const float GameAspect = 424f / 240f;
    private static readonly List<Target> Targets = new();
    private static Camera _main;
    private static int _screenWidth, _screenHeight;
    private static FullScreenMode _mode;
    internal static int Width { get; private set; } = 424;
    internal static int Height { get; private set; } = 240;

    private sealed class Target(Camera camera, int divisor)
    {
        internal readonly Camera Camera = camera;
        internal readonly int Divisor = divisor;
        internal float Size;
        internal bool Drawing;

        internal void Resize()
        {
            End();
            var rt = Camera.targetTexture;
            if (!rt) return;
            int w = Width / Divisor, h = Height / Divisor;
            Plugin.Info($"{Camera.name} uses {rt.name} at {rt.width}x{rt.height}. Drawing at {w}x{h} with 424x240 camera limits.");
            if (rt.width != w || rt.height != h)
            {
                rt.Release();
                rt.width = w;
                rt.height = h;
                rt.Create();
            }
            // Cinemachine reads the aspect from the output camera even before its first frame.
            Camera.aspect = GameAspect;
        }

        internal void Begin()
        {
            if (Drawing || !Camera.targetTexture) return;
            Size = Camera.orthographicSize;
            Drawing = true;
            Camera.aspect = Width / (float)Height;
            Camera.orthographicSize = Size * (Height / 240f);
            if (Camera == _main)
            {
                Effects.BeforeDraw(Camera);
                Layout.Begin();
            }
        }

        internal void End()
        {
            if (!Drawing) return;
            Drawing = false;
            if (Camera == _main)
            {
                Layout.End();
            }
            if (!Camera) return;
            Camera.aspect = GameAspect;
            Camera.orthographicSize = Size;
        }
    }

    internal static void Install()
    {
        RenderPipelineManager.beginCameraRendering += Begin;
        RenderPipelineManager.endCameraRendering += End;
    }

    internal static void Uninstall()
    {
        RenderPipelineManager.beginCameraRendering -= Begin;
        RenderPipelineManager.endCameraRendering -= End;
        Clear();
    }

    private static void Clear()
    {
        foreach (var target in Targets)
        {
            target.End();
        }
        Targets.Clear();
        Scenery.Clear();
        Layout.Clear();
        _main = null;
    }

    internal static void Bind()
    {
        Clear();
        var root = GameObject.FindGameObjectWithTag("GameCamera");
        if (!root || !root.TryGetComponent(out _main) || !_main.orthographic || !_main.targetTexture)
        {
            Plugin.Info("No orthographic GameCamera with a render target in this scene. Keeping the original view.");
            return;
        }
        foreach (var camera in root.GetComponentsInChildren<Camera>(true))
        {
            if (!camera.orthographic || !camera.targetTexture) continue;
            if (camera != _main && camera.name is not ("BulletTimeCamera" or "FogCamera" or "HoloTreesCamera" or "StairsFXCamera")) continue;
            Targets.Add(new Target(camera, camera.name is "FogCamera" or "HoloTreesCamera" ? 2 : 1));
        }
        Layout.Bind(_main);
        Resize(true);
    }

    private static void Resize(bool force)
    {
        int w = Screen.width, h = Screen.height;
        if (w <= 0 || h <= 0) return;
        if (!force && w == _screenWidth && h == _screenHeight && _mode == Screen.fullScreenMode) return;
        _screenWidth = w;
        _screenHeight = h;
        _mode = Screen.fullScreenMode;
        Width = Mathf.Max(424, Mathf.RoundToInt(240f * w / h));
        Height = Mathf.Max(240, Mathf.RoundToInt(424f * h / w));
        LogHeader.ScreenState();
        foreach (var target in Targets)
        {
            if (target.Camera)
            {
                target.Resize();
            }
        }
        Plugin.UpdateWidths();
    }

    // Outside these callbacks the confiner, spawn logic and scene scripts see the original view.
    private static void Begin(ScriptableRenderContext context, Camera camera)
    {
        foreach (var target in Targets)
        {
            if (target.Camera == camera)
            {
                target.Begin();
            }
        }
    }

    private static void End(ScriptableRenderContext context, Camera camera)
    {
        foreach (var target in Targets)
        {
            if (target.Camera == camera)
            {
                target.End();
            }
        }
    }

    // IntegerScaling owns the scale and the CRT shader flag. Fit its two centred quads
    // to the canvas after it updates them, including when a stretch preset disables the scaler.
    internal static void Fit(IntegerScaling scaling)
    {
        if (!_main || !scaling.rawImage || !scaling.whiteFade) return;
        Resize(false);
        Scenery.Fit(_main);
        var canvas = (RectTransform)scaling.transform;
        var scale = scaling.rawImage.localScale;
        if (scale.x <= 0 || scale.y <= 0) return;
        var size = canvas.rect.size;
        var delta = new Vector2(size.x / scale.x, size.y / scale.y);
        if (scaling.rawImage.sizeDelta != delta)
        {
            scaling.rawImage.sizeDelta = delta;
        }
        if (scaling.whiteFade.sizeDelta != delta)
        {
            scaling.whiteFade.sizeDelta = delta;
        }
    }
}
