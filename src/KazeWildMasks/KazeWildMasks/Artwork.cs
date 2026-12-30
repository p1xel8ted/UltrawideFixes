namespace KazeWildMasks;

// The existing paintings extend the sides of the 16:9 originals. Mirror only the
// overflow beyond the painting, keeping its centre at the authored pixel size.
public class Artwork : MonoBehaviour
{
    private static readonly Dictionary<string, Texture2D> Pictures = new();
    private Image _source;
    private RawImage _picture;
    private int _width, _height;

    private void Awake()
    {
        _source = GetComponent<Image>();
    }

    private void LateUpdate()
    {
        if (!_source) return;
        if (_width != Screen.width || _height != Screen.height)
        {
            _width = Screen.width;
            _height = Screen.height;
            Fit();
        }
        if (_picture && _picture.enabled) { _picture.color = _source.color; }
    }

    private void Fit()
    {
        var aspect = Patches.Aspect;
        var wide = aspect > Patches.Native;
        var original = Mathf.Approximately(aspect, Patches.Native) || !wide && name != "Splash";
        if (_picture) { _picture.enabled = !original; }
        _source.enabled = true;
        if (original) return;

        var image = name == "Splash" ? "splash" : "album";
        var key = $"{image}-{(aspect > 2580f / 1080f ? "32" : "21")}-9.png";
        if (!Pictures.TryGetValue(key, out var texture) || !texture)
        {
            using var stream = typeof(Artwork).Assembly.GetManifestResourceStream($"KazeWildMasks.assets.{key}");
            if (stream == null)
            {
                Diagnostics.Info($"Cannot find {key}. Keeping the original image.");
                return;
            }
            using var reader = new BinaryReader(stream);
            texture = new Texture2D(2, 2, TextureFormat.RGBA32, false);
            if (!ImageConversion.LoadImage(texture, reader.ReadBytes((int)stream.Length)))
            {
                Destroy(texture);
                Diagnostics.Info($"Cannot read {key}. Keeping the original image.");
                return;
            }
            texture.wrapMode = TextureWrapMode.Mirror;
            Pictures[key] = texture;
        }
        if (!_picture)
        {
            var child = new GameObject("Wide painting");
            child.transform.SetParent(transform, false);
            _picture = child.AddComponent<RawImage>();
            _picture.raycastTarget = false;
        }
        var w = Mathf.Max(1920f, 1080f * aspect);
        var h = Mathf.Max(texture.height, 1920f / aspect);
        var u = w / texture.width;
        var v = h / texture.height;
        _picture.texture = texture;
        _picture.rectTransform.sizeDelta = new Vector2(w, h);
        _picture.uvRect = new Rect((1f - u) / 2f, (1f - v) / 2f, u, v);
        _source.enabled = false;
        Diagnostics.Info($"Fitted {key} to {w:F0}x{h:F0} without changing the scale of the artwork.");
    }
}
