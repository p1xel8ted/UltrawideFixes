// Utilities.cs

namespace SeaOfStars.Utilities;

public static class Utilities
{
    internal static void SortByPixelCount(this List<Resolution> resolutions)
    {
        resolutions.Sort((a, b) => (a.width * a.height).CompareTo(b.width * b.height));
    }
    internal static void SortByPixelCount(this Il2CppSystem.Collections.Generic.List<Resolution> resolutions)
    {
        var tList = resolutions.ToArray().ToList();
        tList.Sort((a, b) => (a.width * a.height).CompareTo(b.width * b.height));
        resolutions.Clear();
        foreach (var res in tList)
        {
            resolutions.Add(res);
        }
    }

    private static readonly string[] BackgroundNames = [Core.Constants.Screen, Core.Constants.Overlay, Core.Constants.Background, Core.Constants.TransitionIn];

    /// <summary>
    /// Widens a screen's full-screen background so it reaches the screen edges. Only the background
    /// image is touched, the menu itself stays where it is.
    /// </summary>
    internal static void WidenScreenBackground(View screen)
    {
        foreach (var name in BackgroundNames)
        {
            var child = screen.transform.FindChild(name);
            if (!child) continue;

            var image = child.GetComponent<Image>();
            if (!image) continue;

            var canvas = image.canvas ? image.canvas.rootCanvas.GetComponent<RectTransform>() : null;
            if (!canvas) continue;

            // Only full-screen backgrounds, not smaller panels that happen to share the name.
            // Compare against the 16:9 area of the canvas, which is wider than tall screens and narrower than ultrawide ones.
            var size = image.rectTransform.rect.size;
            var canvasSize = canvas.rect.size;
            var frameWidth = Mathf.Min(canvasSize.x, canvasSize.y * DisplayManager.NativeAspectRatio);
            var frameHeight = frameWidth / DisplayManager.NativeAspectRatio;
            var covers = size.x >= frameWidth * 0.95f && size.y >= frameHeight * 0.95f;

            if (Configuration.Configuration.EnableDebugLogging.Value)
            {
                Plugin.Logger.LogInfo($"{screen.name}/{name}: {size.x:F0}x{size.y:F0} on a {canvasSize.x:F0}x{canvasSize.y:F0} canvas -> {(covers ? "widened" : "left alone")}");
            }

            if (covers)
            {
                ReplaceWithBackgroundImage(child);
            }
        }
    }

    /// <summary>
    /// Replaces an existing image component within a child object with a new background image.
    /// </summary>
    private static void ReplaceWithBackgroundImage(Transform parentTransform)
    {
        // Check if the background image already exists.
        if (parentTransform.Find("BackgroundImage") != null) return;

        // Get the existing Image component.
        var existingImage = parentTransform.GetComponent<Image>();
        if (existingImage == null)
        {
            Plugin.Logger.LogWarning($"No Image component found on '{parentTransform}'.");
            return;
        }

        // Create a new GameObject for the background image.
        var backgroundImage = new GameObject("BackgroundImage");

        // Add an Image component and copy properties from the existing image.
        var newImage = backgroundImage.AddComponent<Image>();
        newImage.color = existingImage.color;
        newImage.sprite = existingImage.sprite;

        // Set the new background image as a child of the target child.
        backgroundImage.transform.SetParent(parentTransform);

        // Configure RectTransform.
        var rect = backgroundImage.GetComponent<RectTransform>();
        rect.sizeDelta = new Vector2(DisplayManager.MainWidth, DisplayManager.MainWidth);
        rect.anchoredPosition = Vector2.zero;
        rect.SetAsFirstSibling();

        // Hide the old image rather than destroying it. The game still sets its colour when the
        // screen is reused (fades), and a destroyed image there left a black screen.
        existingImage.canvasRenderer.SetAlpha(0f);
        var sync = backgroundImage.AddComponent<BackgroundImageSync>();
        sync.Source = existingImage;
        sync.Target = newImage;
    }

    public static List<T> FindIl2CppType<T>() where T : Object
    {
        var results = Resources.FindObjectsOfTypeAll(Il2CppType.Of<T>());
        var list = new List<T>(results.Length);
        foreach (var obj in results)
        {
            var cast = obj.TryCast<T>();
            if (cast != null) list.Add(cast);
        }
        return list;
    }

}
