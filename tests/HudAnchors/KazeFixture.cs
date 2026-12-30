using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;

namespace KazeWildMasks;

public class Setting
{
    public string Value = "Auto";
    public event EventHandler SettingChanged;
    public void Select(string value)
    {
        Value = value;
        SettingChanged?.Invoke(this, EventArgs.Empty);
    }
}
public class Log { public void LogWarning(string message) => throw new Exception(message); }
public static class Time { public static float unscaledTime; }
public static class Screen { public static int width = 3200, height = 900; }
public static class Diagnostics { public static void Info(string message) {} }
public static class Mathf
{
    public static bool Approximately(float a, float b) => Math.Abs(a - b) < .00001f;
    public static float Min(float a, float b) => Math.Min(a, b);
}
public record struct Vector2(float x, float y);
public record struct Vector3(float x, float y, float z);
public record struct Rect(float width, float height);
public class Il2CppStructArray<T>(int length)
{
    readonly T[] items = new T[length];
    public T this[int index] { get => items[index]; set => items[index] = value; }
}
public class SceneObject
{
    static int next;
    readonly int id = ++next;
    public int GetInstanceID() => id;
    public static implicit operator bool(SceneObject item) => item != null;
    public T TryCast<T>() where T : class => this as T;
}
public class Texture : SceneObject { public int width; }
public class Graphic(RectTransform rect) : SceneObject
{
    public RectTransform rectTransform = rect;
    public Texture mainTexture;
}
public class RectMask2D : SceneObject { public bool enabled; }
public class RectTransform : SceneObject
{
    public string name = "";
    public RectTransform root => this;
    public Rect rect;
    public Vector2 anchorMin, anchorMax, anchoredPosition, sizeDelta, pivot;
    public RectTransform gameObject => this;
    public readonly List<RectTransform> children = new();
    public int childCount => children.Count;
    public RectTransform GetChild(int index) => children[index];
    public RectTransform Find(string child) => children.Find(t => t.name == child);
    public Graphic graphic;
    RectMask2D mask;
    public T AddComponent<T>() where T : class => (mask = new RectMask2D()) as T;
    public T GetComponent<T>() where T : class => graphic as T ?? mask as T;

    // Only the flat panel has a Graphic. It has a fixed centre anchor and no scaling.
    public Vector3 InverseTransformPoint(Vector3 point) => point;
    public void GetWorldCorners(Il2CppStructArray<Vector3> corners)
    {
        rect = new(sizeDelta.x, sizeDelta.y);
        float left = anchoredPosition.x - pivot.x * rect.width;
        corners[0] = new(left, 0, 0);
        corners[2] = new(left + rect.width, rect.height, 0);
    }
}
public class MonoBehaviour
{
    public RectTransform root;
    public T GetComponent<T>() where T : class => root as T;
    public T[] GetComponentsInChildren<T>(bool includeInactive)
    {
        var items = root.children.Prepend(root).Concat(root.children.SelectMany(t => t.children));
        return items.Cast<SceneObject>().Concat(items.Select(t => t.graphic)).OfType<T>().ToArray();
    }
}

public static class KazeFixture
{
    static string Check(Vector2 actual, Vector2 expected, Vector2? stale, bool selfTest)
    {
        if (Mathf.Approximately(actual.x, expected.x) && actual.y == expected.y) return "PASS";
        return selfTest && actual == stale ? "WARN" : "FAIL";
    }

    public static int Run(bool selfTest)
    {
        if (selfTest)
        {
            Vector2 fresh = new(1111, 55), stale = new(960, 55);
            if (Check(fresh, fresh, stale, true) != "PASS" || Check(stale, fresh, stale, true) != "WARN" ||
                Check(stale, fresh, stale, false) != "FAIL" || Check(new(960, 7), fresh, stale, true) != "FAIL")
            {
                throw new Exception("Kaze stale write controls failed");
            }
            Console.WriteLine("PASS Kaze detector controls: fresh X, stale X, stale Y, strict failure");
        }

        int failures = 0;
        void Verify(string label, Vector2 actual, Vector2 expected, Vector2? stale = null)
        {
            string status = Check(actual, expected, stale, selfTest);
            if (status == "FAIL") { failures++; }
            Console.WriteLine($"{status} Kaze {label} ({actual.x}, {actual.y})" +
                (status == "PASS" ? "" : $" expected ({expected.x}, {expected.y})"));
        }

        var root = new RectTransform { rect = new(3840, 1080) };
        var hud = new RectTransform { name = "InGameHud", anchorMax = new(1, 1) };
        var letters = new RectTransform { name = "Letters", anchoredPosition = new(960, 7), sizeDelta = new(100, 20) };
        var panel = new RectTransform {
            anchorMin = new(.5f, .5f), anchorMax = new(.5f, .5f),
            anchoredPosition = new(-960, 17), sizeDelta = new(1920, 100)
        };
        panel.graphic = new(panel);
        root.children.Add(hud);
        root.children.Add(panel);
        hud.children.Add(letters);
        var fit = new CanvasFit { root = root };
        const BindingFlags flags = BindingFlags.NonPublic | BindingFlags.Instance;
        typeof(CanvasFit).GetMethod("Awake", flags).Invoke(fit, null);
        var update = typeof(CanvasFit).GetMethod("Update", flags).CreateDelegate<Action>(fit);
        void Tick()
        {
            Time.unscaledTime += 1;
            update();
        }

        Plugin.Subscribe();
        Plugin.SubscribeMenu();
        Plugin.UiAspect.Select("Auto");
        Plugin.HudAspect.Select("16:9");
        var menu = new RectTransform { name = "SlotScreen", anchorMax = new(1, 1) };
        root.children.Add(menu);
        foreach (var step in new[] { "first", "repeat" })
        {
            Tick();
            Verify($"{step} HUD", new(hud.anchorMin.x, hud.anchorMax.x), new(.25f, .75f));
            Verify($"{step} Letters", letters.anchoredPosition, new(0, 7));
            Verify($"{step} panel", new(panel.anchoredPosition.x, panel.sizeDelta.x), new(-1920, 3840));
        }

        Verify("32:9 Auto", menu.anchorMin, new(.25f, 0));
        Screen.width = 3198;
        Tick();
        Verify("below 32:9 Auto", menu.anchorMin, new(0, 0));
        Screen.width = 3200;
        Plugin.UiAspect.Select("21:9");
        Tick();
        Verify("explicit menu", menu.anchorMin, new(.171875f, 0));
        Verify("independent HUD", hud.anchorMin, new(.25f, 0));
        Plugin.UiAspect.Select("Auto");
        hud.anchorMax = new(.875f, .9f);
        Plugin.HudAspect.Select("21:9");
        Tick();
        Verify("HUD Aspect left", hud.anchorMin, new(.171875f, 0));
        Verify("HUD Aspect right", hud.anchorMax, new(.74609375f, .9f), new(.828125f, .9f));
        Plugin.HudAspect.Select("Auto");
        Tick();
        Verify("Auto right", hud.anchorMax, new(.875f, .9f), new(1, .9f));
        Plugin.HudAspect.Select("16:9");
        root.rect = new(2560, 1080);
        Tick();
        Verify("resized HUD", new(hud.anchorMin.x, hud.anchorMax.x), new(.125f, .78125f), new(.125f, .875f));
        Verify("resized panel", new(panel.anchoredPosition.x, panel.sizeDelta.x), new(-1280, 2560));

        // Native at the same width. Keep a new right anchor but release the fitted left one.
        panel.anchoredPosition = new(-1100, 23);
        letters.anchorMax = new(.625f, .3f);
        root.rect = new(2560, 1440);
        Tick();
        Verify("height restore HUD", hud.anchorMin, new(0, 0), new(.125f, 0));
        Verify("height restore Letters left", letters.anchorMin, new(0, 0), new(.5f, 0));
        Verify("height restore Letters right", letters.anchorMax, new(.625f, .3f), new(0, .3f));
        Verify("height restore Letters position", letters.anchoredPosition, new(960, 7), new(0, 7));
        Verify("height restore panel position", panel.anchoredPosition, new(-1100, 23), new(-960, 23));
        Verify("height restore panel width", panel.sizeDelta, new(1920, 100), new(2560, 100));

        // Reset the native layout. A position or width change must not keep a fitted sibling value.
        hud.anchorMax = new(1, 1);
        letters.anchorMax = new(0, 0);
        panel.anchoredPosition = new(-960, 17);
        root.rect = new(3840, 1080);
        Tick();
        Verify("wide again panel", new(panel.anchoredPosition.x, panel.sizeDelta.x), new(-1920, 3840));
        hud.anchorMin = new(.125f, .3f);
        hud.anchorMax.y = .8f;
        letters.anchoredPosition = new(1111, 55);
        letters.sizeDelta = new(128, 33);
        panel.anchoredPosition.y = 45;
        panel.sizeDelta = new(4000, 77);
        root.rect = new(1920, 1080);
        Tick();
        Verify("restore HUD left", hud.anchorMin, new(.125f, .3f), new(0, .3f));
        Verify("restore HUD right", hud.anchorMax, new(1, .8f));
        Verify("restore Letters position", letters.anchoredPosition, new(1111, 55), new(960, 55));
        Verify("restore Letters size", letters.sizeDelta, new(128, 33), new(100, 33));
        Verify("restore panel position", panel.anchoredPosition, new(-960, 45));
        Verify("restore panel width", panel.sizeDelta, new(4000, 77), new(1920, 77));
        var shade = new RectTransform {
            name = "PausedHud/AnimatedMenuBKG/Root/Bkg/BG",
            sizeDelta = new(1920, 1080), anchorMin = new(.5f, .5f), anchorMax = new(.5f, .5f)
        };
        root.children.Add(shade);
        root.rect = new(1920, 1200);
        Tick();
        Verify("pause shade tall", shade.sizeDelta, new(1920, 1200));
        root.rect = new(5760, 1080);
        Tick();
        Verify("pause shade wide", shade.sizeDelta, new(5760, 1080));
        shade.sizeDelta.y = 1100;
        root.rect = new(1920, 1080);
        Tick();
        Verify("pause shade restore only owned axes", shade.sizeDelta, new(1920, 1100));
        Console.WriteLine($"Kaze {(selfTest ? "detector self-test" : "strict production check")}: {failures} failures");
        return failures == 0 ? 0 : 1;
    }
}
