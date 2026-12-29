using System;
using System.Collections.Generic;
using System.Linq;

namespace CrowCountry;

// Exercise the patch in both orders, independently of which objects a game build
// connects to PlayMaker. The camera records requests without animating them.
public class Component
{
    public GameObject gameObject;
    public static implicit operator bool(Component instance) => instance != null;
}

public class GameObject
{
    public bool activeSelf;
    private Component component;
    public T GetComponent<T>() where T : Component => component as T;
    public T AddComponent<T>() where T : Component
    {
        if (component != null) throw new Exception("Added a second adjuster to the same menu");
        component = new FovAdjuster { gameObject = this };
        return (T)component;
    }
}

record Vector3(float x, float y, float z);
record Child(GameObject gameObject);
class Transform
{
    public Vector3 localScale = new(1, 1, 1);
    private readonly Child child = new(new GameObject());
    public Child GetChild(int index) => index == 0 ? child : throw new IndexOutOfRangeException();
}
record PlayMakerFSM(string name) { public Transform transform = new(); }
record Setting(int Value);
record Scene(string name);
static class SceneManager { public static Scene GetActiveScene() => new("Gameplay"); }
static class ScalingCorrections { public static WriteOnce<Vector3> PoisonScale = new(); }
class CrowCountryCamEffect : Component { public void UpdateColorMatrices() { } }
static class Renderer { public static void PixelationAdjust(CrowCountryCamEffect effect) { } }
enum Ease { InOutQuad }
class Camera : Component
{
    public static readonly Camera main = new();
    public float fieldOfView = 12;
    public float Duration;
    public Camera DOFieldOfView(float target, float duration)
    {
        fieldOfView = target;
        Duration = duration;
        return this;
    }
    public void SetEase(Ease ease) { }
}

public partial class FovAdjuster
{
    internal void CheckMenu(float open, float close)
    {
        var camera = Camera.main;
        gameObject.activeSelf = true;
        camera.Duration = float.NaN;
        OnEnable();
        if (!Patches.FovAdjusterEnabled() || camera.fieldOfView != 12 || camera.Duration != open)
            throw new Exception($"Expected the menu camera in {open}s");
        gameObject.activeSelf = false;
        camera.Duration = float.NaN;
        OnDisable();
        if (Patches.FovAdjusterEnabled() || camera.fieldOfView != 15 || camera.Duration != close)
            throw new Exception($"Expected the 25% gameplay adjustment in {close}s");
    }
}

public static class Fixture
{
    private static void CheckOrder(bool tipsFirst)
    {
        Instances.ItemFovAdjusterInstance = null;
        Instances.TipFovAdjusterInstance = null;
        var tips = new PlayMakerFSM("Tips (Background)");
        var items = new PlayMakerFSM("ItemAction (3D items)");
        if (tipsFirst)
        {
            Patches.PlayMakerFSM_OnEnable(tips);
            if (Instances.ItemFovAdjusterInstance != null) throw new Exception("Tips created an item adjuster");
            Instances.TipFovAdjusterInstance.CheckMenu(0, 0);
        }

        Patches.PlayMakerFSM_OnEnable(items);
        var item = Instances.ItemFovAdjusterInstance;
        item.CheckMenu(0.4f, 0.75f);
        // A distinct value catches a stray write even if a null guard hides the exception.
        item.disableDuration = 1.25f;
        Patches.PlayMakerFSM_OnEnable(tips);
        var tip = Instances.TipFovAdjusterInstance;
        Patches.PlayMakerFSM_OnEnable(tips);
        if (item != Instances.ItemFovAdjusterInstance || item.disableDuration != 1.25f)
            throw new Exception("Tips changed the item adjuster");
        if (tip != Instances.TipFovAdjusterInstance || tip.gameObject != tips.transform.GetChild(0).gameObject)
            throw new Exception("Tips did not reuse its own child");
        tip.CheckMenu(0, 0);
        Patches.PlayMakerFSM_OnEnable(items);
        if (item != Instances.ItemFovAdjusterInstance || item.gameObject != items.transform.GetChild(0).gameObject)
            throw new Exception("Items did not reuse its own child");
        item.CheckMenu(0.4f, 0.75f);
        tip.CheckMenu(0, 0);
    }

    public static void Run()
    {
        Plugin.UpdateCamera("Gameplay", 1);
        var failures = new List<Exception>();
        foreach (bool tipsFirst in new[] { false, true })
        {
            string order = tipsFirst ? "Tips first, no item" : "Items first";
            try
            {
                CheckOrder(tipsFirst);
                Console.WriteLine($"PASS {order}. Item timing 0.4/0.75s, tip timing 0/0s, independent timers and gameplay FOV restored.");
            }
            catch (Exception error)
            {
                Console.Error.WriteLine($"FAIL {order}. {error.Message}");
                failures.Add(error);
            }
        }
        if (failures.Count != 0) throw new AggregateException(failures);
    }
}
