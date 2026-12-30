using System;
using System.Collections.Generic;

namespace KazeWildMasks;

public record struct Vector3(float x, float y, float z);
public class AspectRatioEnforcer
{
    public string name;
    public Transform transform;
}
public class Camera
{
    public float orthographicSize = 25;
    public static implicit operator bool(Camera camera) => camera != null;
}
public class Transform
{
    public readonly Dictionary<string, Transform> Children = new();
    public Transform parent;
    public string name;
    public readonly GameObject gameObject;
    public Transform() => gameObject = new GameObject { transform = this };
    public Vector3 localScale;
    public Camera Camera;
    public Transform Find(string path) => Children.GetValueOrDefault(path);
    public T GetComponent<T>() where T : class => Camera as T;
    public static implicit operator bool(Transform target) => target != null;
}
public static class KazeScenes
{
    public class MapLevelScene
    {
        public readonly Transform transform = new();
    }
    public class MenuScene
    {
        public readonly Transform transform = new();
    }
}
public static class Screen { public static int width, height; }
public static class Time { public static int frameCount; public static float unscaledTime; }
public class Display
{
    public static readonly Display main = new();
    public int systemWidth = 1920, systemHeight = 1080;
}
public class GameObject
{
    public static readonly Dictionary<string, GameObject> Scene = new();
    public Transform transform;
    public bool active = true;
    public bool activeInHierarchy => active;
    public void SetActive(bool value) => active = value;
    public static GameObject Find(string path) => Scene.GetValueOrDefault(path);
    public static implicit operator bool(GameObject target) => target != null;
}
public static class Mathf { public static float Max(float a, float b) => Math.Max(a, b); }
public static class Diagnostics { public static void Info(string text) { } }
public class Plugin
{
    public static readonly Plugin Logger = new(), MonitorResolutionSet = new();
    public bool Value;
    public static void ApplyFrameRate() { }
    public void LogWarning(string message) => throw new Exception(message);
}

public static class KazeMenuFixture
{
    private static void Near(string label, float actual, float expected)
    {
        if (!float.IsFinite(actual) || Math.Abs(actual - expected) > .0001f)
        {
            throw new Exception($"{label} expected {expected}, got {actual}");
        }
    }

    private static void Check(string label, Vector3 actual, Vector3 expected)
    {
        Near(label + " X", actual.x, expected.x);
        Near(label + " Y", actual.y, expected.y);
        Near(label + " Z", actual.z, expected.z);
    }

    private static void Resize(int width, int height)
    {
        Screen.width = width;
        Screen.height = height;
        Time.frameCount++;
        Time.unscaledTime += 1f / 60f;
        Patches.CheckDisplay();
    }

    private sealed class Menu
    {
        private readonly KazeScenes.MenuScene scene = new();
        public readonly Transform Sky = new(), Glow = new(), Clouds = new();
        private readonly Camera camera = new();

        public Menu(Vector3 sky, Vector3 glow, Vector3 clouds)
        {
            Sky.localScale = sky;
            Glow.localScale = glow;
            Clouds.localScale = clouds;
            scene.transform.Children.Add("MenuBackground/Sky", Sky);
            scene.transform.Children.Add("MenuBackground/SkyGlow", Glow);
            scene.transform.Children.Add("MenuBackground/Clouds", Clouds);
            scene.transform.Children.Add("Camera", new Transform { Camera = camera });
        }

        public void Start() => Patches.MenuScene_SceneStart(scene);

        public void Verify(string label, Vector3 sky, Vector3 glow, Vector3 clouds, float size = 25)
        {
            Check(label + " sky", Sky.localScale, sky);
            Check(label + " glow", Glow.localScale, glow);
            Check(label + " clouds", Clouds.localScale, clouds);
            Near(label + " camera", camera.orthographicSize, size);
            Console.WriteLine($"PASS Kaze {label} at {Screen.width}x{Screen.height}");
        }
    }

    private static void CheckMaps()
    {
        Resize(3200, 600);
        var scene = new KazeScenes.MapLevelScene();
        Patches.MapCameras(scene, true); // No background loaded yet.
        for (int world = 1; world <= 4; world++)
        {
            scene = new KazeScenes.MapLevelScene();
            var arrival = new Transform();
            scene.transform.Children.Add("View/Map/IslandParent/Island/IslandShake/Cutscenes/FirstTimeCutscene", arrival);
            var dark = new Transform { localScale = new(194, 112, 1) };
            var flash = new Transform { localScale = new(200, 200, 1) };
            arrival.Children.Add("DarkFlash", dark);
            arrival.Children.Add("Flash", flash);
            var root = new Transform { name = $"BackGroundWorld0{world}(Clone)" };
            var sky = new Transform { parent = root, localScale = new(world, 2, 3) };
            var color = new Transform { parent = sky, localScale = new(194, 483, 1) };
            sky.Children.Add("SkyColor", color);
            foreach (var name in new[] { "Fog Left", "Fog Right", "Fog Left (1)", "Fog Right (1)" })
            {
                sky.Children.Add(name, new Transform());
            }
            GameObject.Scene.Clear();
            GameObject.Scene.Add(root.name + "/Sky", sky.gameObject);

            void Verify(string label, Vector3 scale, bool fog)
            {
                Check(label, sky.localScale, scale);
                Check("rotated sky sprite", color.localScale, new(194, 483, 1));
                foreach (var layer in sky.Children)
                {
                    if (layer.Key == "SkyColor") { continue; }
                    if (layer.Value.gameObject.active != fog) { throw new Exception($"{label} {layer.Key} expected active={fog}"); }
                }
            }

            Patches.MapCameras(scene, false);
            Verify("disabled camera", new(world, 2, 3), true);
            Patches.MapCameras(scene, true);
            Verify("new map", new(world * 3, 2, 3), false);
            sky.localScale.y = 7;
            sky.localScale.z = 9;
            for (int i = 0; i < 10; i++) { Patches.MapCameras(scene, true); }
            Check("white flash", flash.localScale, new(600, 200, 1));
            Check("dark flash", dark.localScale, new(582, 112, 1));
            dark.localScale = new(192, 108, 1);
            Patches.CheckFlash();
            Patches.CheckFlash();
            Check("animated flash", dark.localScale, new(576, 108, 1));
            Verify("repeated camera", new(world * 3, 7, 9), false);
            Resize(3200, 900);
            Verify("32:9 map", new(world * 2, 7, 9), false);
            Resize(1600, 900);
            Verify("native map", new(world, 7, 9), true);
            Check("restored flash", dark.localScale, new(192, 108, 1));
            Resize(1920, 1200);
            Check("tall flash", dark.localScale, new(192, 120, 1));
            Verify("16:10 map", new(world, 7, 9), true);
            Resize(3200, 600);
            Verify("wide again", new(world * 3, 7, 9), false);
            Console.WriteLine($"PASS Kaze world {world} camera, sky and fog");
        }
    }

    public static void Run(bool selfTest)
    {
        if (selfTest)
        {
            Vector3 expected = new(1, 2, 3);
            Check("unchanged", expected, expected);
            foreach (var stale in new Vector3[] { new(2, 2, 3), new(1, 4, 3), new(1, 2, 0), new(float.NaN, 2, 3) })
            {
                try { Check("stale", stale, expected); }
                catch (Exception) { continue; }
                throw new Exception($"Accepted stale scale {stale}.");
            }
            Console.WriteLine("PASS Kaze title scale detector controls");
        }

        var menu = new Menu(new(1, 2, 3), new(4, 5, 6), new(9, 10, 11));
        Resize(1920, 1080);
        menu.Start();
        menu.Verify("initial", new(1, 2, 3), new(4, 5, 6), new(9, 10, 11));
        for (int pass = 0; pass < 3; pass++)
        {
            Resize(3599, 1000);
            menu.Verify("below cloud threshold", new(2.0244375f, 2, 3), new(8.09775f, 5, 6), new(9, 10, 11));
            Resize(3600, 1000);
            menu.Verify("at cloud threshold", new(2.025f, 2, 3), new(8.1f, 5, 6), new(9, 10, 11));
            Resize(3601, 1000);
            menu.Verify("above cloud threshold", new(2.0255625f, 2, 3), new(8.10225f, 5, 6), new(9.0025f, 10, 11));
        }

        for (int frame = 0; frame < 100; frame++) { Resize(4800, 900); }
        menu.Verify("steady wide", new(3, 2, 3), new(12, 5, 6), new(40f / 3, 10, 11));
        menu.Start();
        menu.Verify("same menu restarted", new(3, 2, 3), new(12, 5, 6), new(40f / 3, 10, 11));

        // The game writes different axes of each layer while the other axes are fitted.
        menu.Sky.localScale.y = 22;
        menu.Glow.localScale.x = 7;
        menu.Clouds.localScale.z = 12;
        Resize(4800, 1350);
        menu.Verify("height change", new(2, 22, 3), new(14, 5, 6), new(9, 10, 12));
        Resize(4800, 3000);
        menu.Verify("16:10", new(1, 220f / 9, 3), new(7, 50f / 9, 6), new(9, 100f / 9, 12), 250f / 9);
        menu.Start();
        menu.Verify("same tall menu restarted", new(1, 220f / 9, 3), new(7, 50f / 9, 6), new(9, 100f / 9, 12), 250f / 9);
        menu.Sky.localScale.x = 8;
        menu.Glow.localScale.y = 9;
        menu.Clouds.localScale.z = 13;
        Resize(4800, 2700);
        menu.Verify("height restored", new(8, 22, 3), new(7, 9, 6), new(9, 10, 13));

        Resize(4800, 900);
        var replacement = new Menu(new(5, 7, 1), new(2, 3, 4), new(27, 3, 4));
        replacement.Start();
        replacement.Verify("new scene at same size", new(15, 7, 1), new(6, 3, 4), new(40, 3, 4));
        Resize(1600, 900);
        replacement.Verify("new scene restored", new(5, 7, 1), new(2, 3, 4), new(27, 3, 4));

        float aspect = 1;
        var story = new AspectRatioEnforcer { name = "Main Camera", transform = new() { parent = new() { name = "Cutscene_INTRO" } } };
        Patches.CheckStoryCamera(story);
        Patches.AspectRatioUtility_CalculateRectCamera(ref aspect, 3200, 600);
        Near("story artwork", aspect, 1);
        Patches.EndStoryCamera();
        Patches.AspectRatioUtility_CalculateRectCamera(ref aspect, 3200, 600);
        Near("wide viewport", aspect, 16f / 3);
        Patches.AspectRatioUtility_CalculateRectCamera(ref aspect, 0, 600);
        Patches.AspectRatioUtility_CalculateRectCamera(ref aspect, 1920, 0);
        Near("invalid viewport", aspect, 16f / 3);
        Patches.AspectRatioUtility_CalculateRectCamera(ref aspect, 1920, 1200);
        Near("tall viewport", aspect, 1.6f);
        Console.WriteLine("PASS Kaze camera viewport");
        CheckMaps();
    }
}
