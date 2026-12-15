#if DEBUG
namespace KazeWildMasks;

// Test builds only. F9 saves a screenshot to BepInEx\screens and writes what is on screen to the
// log: cameras, canvases, the top of each canvas's layout with the part of the screen each piece
// covers, every aspect fitter, and every large picture. Remove before release.
//
// IL2CPP: call ScreenDump.Start(this) from Plugin.Load inside #if DEBUG.
// Mono: drop the ClassInjector line and use gameObject.AddComponent<ScreenDump>() in Awake.
public class ScreenDump : MonoBehaviour
{
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    private static extern short GetAsyncKeyState(int key);

    private const int F9 = 0x78;
    private const int Depth = 3;

    private bool _keyWasDown;
    private int _dumps;

    internal static void Start(Plugin plugin)
    {
        Il2CppInterop.Runtime.Injection.ClassInjector.RegisterTypeInIl2Cpp<ScreenDump>();
        plugin.AddComponent<ScreenDump>();
        Plugin.Logger.LogInfo("Test build: F9 saves a screenshot and writes what is on screen to the log.");
    }

    private void Update()
    {
        var keyDown = (GetAsyncKeyState(F9) & 0x8000) != 0;
        if (keyDown && !_keyWasDown && Application.isFocused)
        {
            Dump();
        }

        _keyWasDown = keyDown;
    }

    private void Line(string text)
    {
        Plugin.Logger.LogInfo($"Screen dump {_dumps}: {text}");
    }

    private void Dump()
    {
        _dumps++;
        var folder = System.IO.Path.Combine(BepInEx.Paths.BepInExRootPath, "screens");
        System.IO.Directory.CreateDirectory(folder);
        var shot = System.IO.Path.Combine(folder, $"{System.DateTime.Now:HHmmss}-dump{_dumps}.png");
        ScreenCapture.CaptureScreenshot(shot);
        Line($"screenshot {shot}");
        Line($"screen {Screen.width}x{Screen.height} {Screen.fullScreenMode}, scene '{UnityEngine.SceneManagement.SceneManager.GetActiveScene().name}'.");
        foreach (var camera in Camera.allCameras)
        {
            Line($"camera {camera.name} depth {camera.depth} rect {camera.rect} {(camera.orthographic ? $"size {camera.orthographicSize:F2}" : $"fov {camera.fieldOfView:F1}")} aspect {camera.aspect:F3}");
        }

        foreach (var canvas in FindObjectsOfType<Canvas>())
        {
            if (!canvas.isRootCanvas) continue;

            var box = canvas.GetComponent<RectTransform>();
            var scaler = canvas.GetComponent<UnityEngine.UI.CanvasScaler>();
            Line($"canvas {PathOf(canvas.transform)} {canvas.renderMode} order {canvas.sortingOrder} cam {(canvas.worldCamera ? canvas.worldCamera.name : "none")} rect {box.rect.width:F0}x{box.rect.height:F0} scale {box.lossyScale.x:F3}"
                + (scaler ? $" scaler {scaler.uiScaleMode} {scaler.screenMatchMode} match {scaler.matchWidthOrHeight:F2} ref {scaler.referenceResolution.x:F0}x{scaler.referenceResolution.y:F0}" : ""));
            Children(canvas, canvas.transform, 1);
        }

        foreach (var fitter in FindObjectsOfType<UnityEngine.UI.AspectRatioFitter>())
        {
            Line($"fitter {PathOf(fitter.transform)} {fitter.aspectMode} {fitter.aspectRatio:F3} x {Range(fitter.GetComponentInParent<Canvas>(), fitter.GetComponent<RectTransform>())}");
        }

        foreach (var graphic in FindObjectsOfType<UnityEngine.UI.Graphic>())
        {
            if (!graphic.isActiveAndEnabled || !graphic.canvas) continue;

            var (low, high) = Corners(graphic.canvas, graphic.rectTransform);
            if (Mathf.Abs(high.x - low.x) < Screen.width * 0.3f || Mathf.Abs(high.y - low.y) < Screen.height * 0.3f) continue;

            Line($"big {graphic.GetIl2CppType().Name} {PathOf(graphic.transform)} x {low.x:F0}..{high.x:F0} y {low.y:F0}..{high.y:F0} colour {graphic.color}");
        }

        World();
        Line("end.");
    }

    // Things drawn in the scene itself (sprites, meshes, particles) that cover a good part of the
    // screen, biggest first, marked when an edge of one falls inside the screen.
    private void World()
    {
        var camera = Camera.main ? Camera.main : (Camera.allCamerasCount > 0 ? Camera.allCameras[0] : null);
        if (!camera) return;

        var found = new List<(float Area, string Text)>();
        foreach (var renderer in FindObjectsOfType<Renderer>())
        {
            if (!renderer.enabled || !renderer.gameObject.activeInHierarchy) continue;

            var bounds = renderer.bounds;
            var low = camera.WorldToScreenPoint(bounds.min);
            var high = camera.WorldToScreenPoint(bounds.max);
            if (low.z < 0f && high.z < 0f) continue;

            var x0 = Mathf.Min(low.x, high.x);
            var x1 = Mathf.Max(low.x, high.x);
            var y0 = Mathf.Min(low.y, high.y);
            var y1 = Mathf.Max(low.y, high.y);
            if (x1 - x0 < Screen.width * 0.25f || y1 - y0 < Screen.height * 0.25f) continue;

            var edgeInside = (x0 > Screen.width * 0.03f && x0 < Screen.width * 0.97f) || (x1 > Screen.width * 0.03f && x1 < Screen.width * 0.97f);
            var sprite = renderer.TryCast<SpriteRenderer>();
            var material = renderer.sharedMaterial;
            found.Add(((x1 - x0) * (y1 - y0), $"world {(edgeInside ? "EDGE INSIDE " : "")}{renderer.GetIl2CppType().Name} {PathOf(renderer.transform)} x {x0:F0}..{x1:F0} y {y0:F0}..{y1:F0} layer {renderer.sortingLayerName} order {renderer.sortingOrder}"
                + (sprite ? $" sprite {(sprite.sprite ? sprite.sprite.name : "none")} colour {sprite.color} draw {sprite.drawMode}" : "")
                + (material ? $" material {material.name} shader {(material.shader ? material.shader.name : "none")}" : "")));
        }

        found.Sort((a, b) => b.Area.CompareTo(a.Area));
        for (var i = 0; i < found.Count && i < 70; i++)
        {
            Line(found[i].Text);
        }

        Line($"world pieces listed {Mathf.Min(found.Count, 70)} of {found.Count}, camera {camera.name}.");
    }

    // The first few levels under a canvas: where each piece sits and how it is anchored.
    private void Children(Canvas canvas, Transform parent, int depth)
    {
        for (var i = 0; i < parent.childCount; i++)
        {
            var child = parent.GetChild(i);
            if (!child.gameObject.activeInHierarchy) continue;

            var box = child.TryCast<RectTransform>();
            if (box == null) continue;

            var layout = child.GetComponent<UnityEngine.UI.LayoutGroup>();
            Line($"{new string(' ', depth * 2)}{child.name} x {Range(canvas, box)} anchors {box.anchorMin.x:F2}..{box.anchorMax.x:F2} pivot {box.pivot.x:F2} pos {box.anchoredPosition.x:F0} width {box.rect.width:F0} children {child.childCount}"
                + (layout ? $" layout {layout.GetIl2CppType().Name} align {layout.childAlignment}" : "")
                + (child.GetComponent<UnityEngine.UI.AspectRatioFitter>() ? " FITTER" : ""));
            if (depth < Depth)
            {
                Children(canvas, child, depth + 1);
            }
        }
    }

    private static string Range(Canvas canvas, RectTransform box)
    {
        if (!canvas || !box) return "?";

        var (low, high) = Corners(canvas, box);
        return $"{low.x:F0}..{high.x:F0}";
    }

    private static (Vector2 Low, Vector2 High) Corners(Canvas canvas, RectTransform box)
    {
        var corners = new Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Vector3>(4);
        box.GetWorldCorners(corners);
        var root = canvas.rootCanvas;
        var camera = root.renderMode == RenderMode.ScreenSpaceOverlay ? null : root.worldCamera;
        return (RectTransformUtility.WorldToScreenPoint(camera, corners[0]), RectTransformUtility.WorldToScreenPoint(camera, corners[2]));
    }

    private static string PathOf(Transform t)
    {
        var path = t.name;
        for (var p = t.parent; p; p = p.parent)
        {
            path = p.name + "/" + path;
        }

        return path;
    }
}
#endif
