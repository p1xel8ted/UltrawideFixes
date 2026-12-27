namespace Kodama;

// The title and story are layered paintings. Keep the original composition in the
// middle and mirror just the outer edges behind the controls, before UI and fades.
internal sealed class Backdrop : MonoBehaviour
{
    private Camera source;
    private RenderTexture picture, soft;
    private RawImage middle, left;

    internal static void Fit(Camera camera)
    {
        if (!camera)
        {
            Plugin.LogOnce("No main camera is available to fit the painting.");
            return;
        }
        var existing = camera.GetComponent<Backdrop>();
        if (Screen.width * 9 <= Screen.height * 16)
        {
            Plugin.LogOnce($"Keeping original artwork at {Screen.width}x{Screen.height} because the display is at most 16:9.");
            if (existing) { existing.Release(); }
            return;
        }
        if (!existing && camera.targetTexture)
        {
            Plugin.LogOnce($"Leaving {camera.name} alone because it already renders to {camera.targetTexture.name}.");
            return;
        }
        var backdrop = existing ? existing : camera.gameObject.AddComponent<Backdrop>();
        backdrop.Draw(camera);
    }

    private void Draw(Camera camera)
    {
        var width = Mathf.RoundToInt(Screen.height * 16f / 9);
        var margin = (1 - width / (float)Screen.width) / 2;
        if (picture && picture.width == width && picture.height == Screen.height && Mathf.Approximately(left.rectTransform.anchorMax.x, margin)) return;
        Release();
        source = camera;
        picture = new RenderTexture(width, Screen.height, 24) { name = "Kodama painting" };
        soft = new RenderTexture(40, 23, 0) { name = "Soft painting edges", filterMode = FilterMode.Bilinear };
        Plugin.LogLine($"Redirecting {camera.name} from the screen at aspect {source.aspect:F3} to a {width}x{Screen.height} texture.");
        source.targetTexture = picture;
        source.aspect = width / (float)Screen.height;
        var canvas = new GameObject("Painting", typeof(Canvas)).GetComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = -100;
        var slice = Mathf.Min(0.18f, margin / (1 - 2 * margin));
        middle = Panel(canvas, 0, 1, margin, 1 - margin, 1);
        left = Panel(canvas, slice, -slice, 0, margin, 0.48f);
        Panel(canvas, 1, -slice, 1 - margin, 1, 0.48f);
        Plugin.LogLine($"Centred {width}x{Screen.height} painting with mirrored sides on {Screen.width}x{Screen.height}.");
    }

    private RawImage Panel(Canvas canvas, float u, float span, float min, float max, float brightness)
    {
        var panel = new GameObject("Artwork", typeof(RawImage)).GetComponent<RawImage>();
        panel.transform.SetParent(canvas.transform, false);
        panel.texture = brightness == 1 ? picture : soft;
        panel.color = new Color(brightness, brightness, brightness, 1);
        // Crop the blurred margins in both directions to keep their proportions.
        var relativeWidth = (max - min) * Screen.width / picture.width;
        var visibleHeight = Mathf.Min(1, Mathf.Abs(span) / relativeWidth);
        panel.uvRect = new Rect(u, (1 - visibleHeight) / 2, span, visibleHeight);
        panel.raycastTarget = false;
        panel.rectTransform.anchorMin = new Vector2(min, 0);
        panel.rectTransform.anchorMax = new Vector2(max, 1);
        panel.rectTransform.offsetMin = panel.rectTransform.offsetMax = Vector2.zero;
        return panel;
    }

    private void LateUpdate()
    {
        if (!picture || !picture.IsCreated()) return;
        var previous = RenderTexture.active;
        var small = RenderTexture.GetTemporary(160, 90);
        Graphics.Blit(picture, small);
        Graphics.Blit(small, soft);
        RenderTexture.ReleaseTemporary(small);
        RenderTexture.active = previous;
    }

    private void OnDestroy() => Release();

    private void Release()
    {
        if (source && source.targetTexture == picture)
        {
            source.targetTexture = null;
            source.ResetAspect();
            Plugin.LogLine($"Restored {source.name} to screen rendering at aspect {source.aspect:F3}.");
        }
        if (middle) { Destroy(middle.transform.parent.gameObject); }
        if (soft)
        {
            soft.Release();
            Destroy(soft);
            soft = null;
        }
        if (picture)
        {
            picture.Release();
            Destroy(picture);
            picture = null;
        }
    }
}
