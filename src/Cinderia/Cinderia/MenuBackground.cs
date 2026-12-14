using UnityEngine.SceneManagement;
using UnityEngine.UI;

namespace Cinderia;

// The main menu painting is only a little wider than 16:9. A soft copy of it, mirrored at each edge, fills
// the sides of a wider screen behind the painting.
internal static class MenuBackground
{
    internal static void Init()
    {
        SceneManager.sceneLoaded += (scene, _) =>
        {
            foreach (var root in scene.GetRootGameObjects())
            {
                var camera = root.transform.Find("Camera/Stage Camera")?.GetComponent<Camera>();
                var painting = root.transform.Find("Camera/Stage Camera/开始菜单动画/1/背景");
                if (camera == null || painting == null) continue;

                var sides = new GameObject("Painting sides").AddComponent<PaintingSides>();
                SceneManager.MoveGameObjectToScene(sides.gameObject, scene);
                sides.Setup(camera, painting.gameObject.layer);
                sides.Widen(camera.transform.Find("开始遮罩"));
                sides.Widen(painting.parent.Find("开头黑屏"));
                Plugin.Log.LogInfo("Added the main menu painting's sides.");
            }
        };
    }
}

internal class PaintingSides : MonoBehaviour
{
    // Half the painting's width in screen heights, read from 48:9 screenshots (it ends at about 1.08).
    private const float HalfWidth = 1.06f;

    private readonly List<Cover> _covers = new();

    private class Cover
    {
        internal Transform Item;
        internal float Width;
        internal float Set;
    }
    private RenderTexture _blurred;
    private RawImage _leftImage;
    private RawImage _rightImage;

    internal void Setup(Camera camera, int layer)
    {
        _blurred = new RenderTexture(400, 190, 0) { filterMode = FilterMode.Bilinear, wrapMode = TextureWrapMode.Clamp };

        // Far behind the painting, so everything in the menu draws over it.
        var canvas = new GameObject("Painting sides canvas", typeof(Canvas)).GetComponent<Canvas>();
        canvas.transform.SetParent(transform, false);
        canvas.renderMode = RenderMode.ScreenSpaceCamera;
        canvas.worldCamera = camera;
        canvas.planeDistance = Mathf.Min(camera.farClipPlane * 0.95f, 30f);
        canvas.sortingOrder = -1000;
        canvas.gameObject.layer = layer;

        _leftImage = MakeImage(canvas, layer);
        _rightImage = MakeImage(canvas, layer);
        StartCoroutine(Capture());
    }

    // The black covers the menu opens with are sized for 16:9 and are widened to the screen.
    internal void Widen(Transform cover)
    {
        if (cover == null)
        {
            Plugin.Log.LogWarning("A main menu opening cover was not found.");
            return;
        }

        _covers.Add(new Cover { Item = cover, Width = cover.localScale.x, Set = float.NaN });
    }

    private RawImage MakeImage(Canvas canvas, int layer)
    {
        var image = new GameObject("Side", typeof(RectTransform), typeof(RawImage)).GetComponent<RawImage>();
        image.transform.SetParent(canvas.transform, false);
        image.gameObject.layer = layer;
        image.texture = _blurred;
        image.color = new Color(0.6f, 0.6f, 0.6f);
        image.raycastTarget = false;
        image.rectTransform.offsetMin = image.rectTransform.offsetMax = Vector2.zero;
        return image;
    }

    private void LateUpdate()
    {
        var aspect = Screen.width / (float)Screen.height;
        foreach (var cover in _covers)
        {
            if (cover.Item == null) continue;

            // If the game's own animation has changed the width since, that becomes the width to widen.
            var scale = cover.Item.localScale;
            if (!Mathf.Approximately(scale.x, cover.Set)) cover.Width = scale.x;

            cover.Set = cover.Width * Mathf.Max(1f, aspect / (16f / 9f));
            cover.Item.localScale = new Vector3(cover.Set, scale.y, scale.z);
        }

        var shown = aspect / 2f > HalfWidth;
        _leftImage.enabled = _rightImage.enabled = shown;
        if (!shown) return;

        var cut = HalfWidth / aspect;
        _leftImage.rectTransform.anchorMin = Vector2.zero;
        _leftImage.rectTransform.anchorMax = new Vector2(0.5f - cut, 1f);
        _rightImage.rectTransform.anchorMin = new Vector2(0.5f + cut, 0f);
        _rightImage.rectTransform.anchorMax = Vector2.one;

        // Each side shows the outer quarter of the painting flipped, starting from the edge it touches, so the
        // title and menu in the middle stay out of it.
        var reach = Mathf.Min(0.25f, (aspect / 2f - HalfWidth) / (HalfWidth * 2f));
        _leftImage.uvRect = new Rect(reach, 0f, -reach, 1f);
        _rightImage.uvRect = new Rect(1f, 0f, -reach, 1f);
    }

    private IEnumerator Capture()
    {
        var end = new WaitForEndOfFrame();
        while (true)
        {
            yield return end;
            var aspect = Screen.width / (float)Screen.height;
            if (aspect / 2f <= HalfWidth) continue;

            var full = RenderTexture.GetTemporary(Screen.width, Screen.height, 0);
            ScreenCapture.CaptureScreenshotIntoRenderTexture(full);
            var flip = SystemInfo.graphicsUVStartsAtTop;
            var width = HalfWidth * 2f / aspect;

            // Halving one step at a time averages every pixel, so the copy stays steady while the painting moves.
            var w = Mathf.RoundToInt(Screen.width * width / 2f);
            var h = Screen.height / 2;
            var step = RenderTexture.GetTemporary(w, h, 0);
            Graphics.Blit(full, step, new Vector2(width, flip ? -1f : 1f), new Vector2(0.5f - width / 2f, flip ? 1f : 0f));
            RenderTexture.ReleaseTemporary(full);
            while (w > 50)
            {
                w /= 2;
                h /= 2;
                Resize(ref step, w, h);
            }

            // Doubling back up in steps softens the blocks a single big stretch would show.
            while (w * 2 < _blurred.width)
            {
                w *= 2;
                h *= 2;
                Resize(ref step, w, h);
            }

            Graphics.Blit(step, _blurred);
            RenderTexture.ReleaseTemporary(step);
        }
    }

    private static void Resize(ref RenderTexture texture, int w, int h)
    {
        var resized = RenderTexture.GetTemporary(Mathf.Max(1, w), Mathf.Max(1, h), 0);
        Graphics.Blit(texture, resized);
        RenderTexture.ReleaseTemporary(texture);
        texture = resized;
    }

    private void OnDestroy()
    {
        _blurred.Release();
    }
}
