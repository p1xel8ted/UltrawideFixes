namespace YesYourGrace;

internal sealed class Backdrop : MonoBehaviour
{
    private Camera _camera;
    private Scenery _scenery;
    private OpeningTutorial _opening;
    private Material _material;
    private float _halfWidth;
    private bool _openSky, _darkEdges;
    private float _floor;
    internal float OriginalSize { get; private set; }
    private int _width, _height;

    private void Awake()
    {
        _camera = GetComponent<Camera>();
        _halfWidth = gameObject.scene.name switch
        {
            "Gardens" => 3.895f,   // 779 pixels
            "Mountains" => 3.59f,  // 718 pixels
            _ => 3.2f             // 640 pixels
        };
        // The turn transition and ritual vignette both end in opaque black.
        _darkEdges = gameObject.scene.name is "TurnAdvance" or "TheRitual";
        switch (gameObject.scene.name)
        {
            case "MainMenu":
                _openSky = true;
                _floor = -1.8f;
                break;
            case "CastleWallDay":
            case "CastleWallIntro":
            case "CastleWallSiege":
                _openSky = true;
                _floor = -3.52f;
                break;
        }
        Fit(_camera.orthographicSize);
        var shader = Shader.Find("UI/Default");
        if (!shader)
        {
            Plugin.Warn("UI/Default is unavailable. Leaving the space beyond the painted scene empty.");
            return;
        }
        _material = new Material(shader) { hideFlags = HideFlags.HideAndDontSave };
        if (_darkEdges) _material.color = Color.black;
    }

    private void Start()
    {
        var scene = gameObject.scene;
        if (_darkEdges || scene.name is "SetUpNewGame" or "MapGUI" or "CharactersScene") return;
        var root = scene.name == "GUIScene" ? "ThroneRoom" : "_SetGeometry";
        var geometry = scene.GetRootGameObjects().FirstOrDefault(obj => obj.name == root);
        if (!geometry)
        {
            Plugin.Warn($"Could not find the scenery in {scene.name}.");
            return;
        }
        _scenery = new Scenery(geometry.transform, scene.name, _halfWidth);
        if (scene.name == "ThroneRoom") _opening = new OpeningTutorial(geometry.transform.Find("ThroneRoomNight"));
    }

    private void OnDestroy()
    {
        _opening?.Restore();
        _scenery?.Dispose();
        if (_material)
        {
            Destroy(_material);
        }
    }

    internal void Fit(float size)
    {
        OriginalSize = size;
        if (Screen.width <= 0 || Screen.height <= 0) return;
        var target = size * Mathf.Max(1f, 16f * Screen.height / (9f * Screen.width));
        if (_camera.orthographicSize != target)
        {
            _camera.orthographicSize = target;
        }
    }

    private void OnPreCull()
    {
        // Some scenes only have the output camera and never call ApplyCameraData.
        if (_width != Screen.width || _height != Screen.height)
        {
            Fit(OriginalSize);
        }
        _opening?.Update();
        _scenery?.Draw(_camera.orthographicSize * _camera.aspect + Mathf.Abs(_camera.transform.position.x));
    }

    private Rect PaintedArea()
    {
        var halfHeight = _camera.orthographicSize;
        var halfWidth = halfHeight * _camera.aspect;
        if (halfWidth <= 0f || halfHeight <= 0f) return new Rect(0f, 0f, 1f, 1f);
        var position = _camera.transform.position;
        var left = Mathf.Clamp01(0.5f - (_halfWidth + position.x) / (2f * halfWidth));
        var right = Mathf.Clamp01(0.5f + (_halfWidth - position.x) / (2f * halfWidth));
        var bottom = _openSky
            ? Mathf.Clamp01(0.5f + (_floor - position.y) / (2f * halfHeight))
            : Mathf.Max(0f, (halfHeight - 1.8f) / (2f * halfHeight));
        return Rect.MinMaxRect(left, bottom, right, _openSky ? 1f : 1f - bottom);
    }

    internal bool Contains(Vector2 point)
    {
        return PaintedArea().Contains(new Vector2(point.x / Screen.width, point.y / Screen.height));
    }

    private void OnRenderImage(RenderTexture source, RenderTexture destination)
    {
        Graphics.Blit(source, destination);
        if (!_camera.orthographic || !_material) return;

        var area = PaintedArea();
        var left = area.xMin;
        var right = area.xMax;
        var bottom = area.yMin;
        var top = area.yMax;
        if (_width != source.width || _height != source.height)
        {
            _width = source.width;
            _height = source.height;
            Plugin.Info($"{gameObject.scene.name} draws {_width}x{_height} at orthographic size {OriginalSize:F3} adjusted to {_camera.orthographicSize:F3}. " +
                        $"The painting spans x {left * _width:F0} to {right * _width:F0} and y {bottom * _height:F0} to {top * _height:F0}.");
        }
        if (_scenery == null && !_darkEdges) return;
        if (right <= left || top <= bottom) return;
        var fillSides = _darkEdges && (left > 0f || right < 1f);
        if (!fillSides && bottom <= 0f && top >= 1f) return;

        // Only taller windows need the original soft fill above and below the painting.
        RenderTexture small = null;
        GL.PushMatrix();
        try
        {
            if (!_darkEdges)
            {
                small = RenderTexture.GetTemporary(96, 54, 0, source.format);
                small.filterMode = FilterMode.Bilinear;
                small.wrapMode = TextureWrapMode.Clamp;
                Graphics.Blit(source, small, new Vector2(right - left, top - bottom), new Vector2(left, bottom));
            }
            Graphics.SetRenderTarget(destination);
            GL.LoadOrtho();
            _material.mainTexture = _darkEdges ? Texture2D.whiteTexture : small;
            if (!_material.SetPass(0)) return;
            GL.Begin(GL.QUADS);
            if (_darkEdges && left > 0f)
            {
                Strip(left, bottom, left, top, 0f, 0f, 0f, 1f, -left, 0f, 0.25f, 0f);
            }
            if (_darkEdges && right < 1f)
            {
                Strip(right, top, right, bottom, 1f, 1f, 1f, 0f, 1f - right, 0f, -0.25f, 0f);
            }
            if (bottom > 0f)
            {
                Strip(right, bottom, left, bottom, 1f, 0f, 0f, 0f, 0f, -bottom, 0f, bottom);
            }
            if (top < 1f)
            {
                Strip(left, top, right, top, 0f, 1f, 1f, 1f, 0f, 1f - top, 0f, top - 1f);
            }
            GL.End();
        }
        finally
        {
            GL.PopMatrix();
            _material.mainTexture = null;
            if (small) RenderTexture.ReleaseTemporary(small);
            Graphics.SetRenderTarget(destination);
        }
    }

    private static void Strip(float x1, float y1, float x2, float y2, float u1, float v1, float u2, float v2,
        float dx, float dy, float du, float dv)
    {
        GL.Color(Color.white);
        GL.TexCoord2(u1, v1);
        GL.Vertex3(x1, y1, 0f);
        GL.TexCoord2(u2, v2);
        GL.Vertex3(x2, y2, 0f);
        GL.Color(new Color(0.36f, 0.36f, 0.36f, 1f));
        GL.TexCoord2(u2 + du, v2 + dv);
        GL.Vertex3(x2 + dx, y2 + dy, 0f);
        GL.TexCoord2(u1 + du, v1 + dv);
        GL.Vertex3(x1 + dx, y1 + dy, 0f);
    }
}
