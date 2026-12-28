using System;
using System.Collections.Generic;
using System.Linq;
using Mathf = System.MathF;

// Only the relevant dimension source is wide for each run.
public static class Screen { public static int width, height; }
public record Display(int systemWidth, int systemHeight) { public static Display main; }
public record struct Vector2(float x, float y);
public class Transform : List<Transform>
{
    public string name;
    public static implicit operator bool(Transform item) => item != null;
}
public class RectTransform : Transform
{
    public Vector2 anchorMin, anchorMax, sizeDelta;
}
public record GameplayUIManager(Transform transform);
public record Canvas(Transform transform)
{
    public static implicit operator bool(Canvas item) => item != null;
}
public record Menu(Canvas canvas);
public static class LayoutController { public static void UpdateControllers() {} }
public class ConfigEntry<T>
{
    public T Value;
    public event EventHandler SettingChanged;
    public void Notify() => SettingChanged(this, EventArgs.Empty);
}

public static class Fixture
{
    enum Change { None, Y, Size, NativeX }
    enum Pass { First, Repeat, Restore }
    [Flags]
    enum Error { None = 0, X = 1, Y = 2, Size = 4, SecondSqueeze = 8 }

    readonly record struct State(Vector2 Min, Vector2 Max, Vector2 Size);
    static readonly State Original = new(new(0, .2f), new(1, .8f), new(100, 40));
    static readonly Vector2 NewSize = new(130, 55);

    // Independent fixed landmarks for 16:9 content on a 48:9 parent.
    static State Expected(Change change, Pass pass)
    {
        if (pass == Pass.First) { change = Change.None; }
        bool wide = pass != Pass.Restore;
        float left = change == Change.NativeX ? (wide ? .37333333f : .12f) : (wide ? 1f / 3 : 0);
        return new(new(left, change == Change.Y ? .35f : .2f),
            new(wide ? 2f / 3 : 1, change == Change.Y ? .65f : .8f),
            change == Change.Size ? NewSize : Original.Size);
    }

    static bool Near(float a, float b) => Math.Abs(a - b) < .00001f;

    static Error Check(State actual, State expected)
    {
        var error = Error.None;
        if (!Near(actual.Min.x, expected.Min.x) || !Near(actual.Max.x, expected.Max.x))
        {
            error |= Near(actual.Min.x, 4f / 9) || Near(actual.Max.x, 5f / 9)
                ? Error.SecondSqueeze : Error.X;
        }
        if (actual.Min.y != expected.Min.y || actual.Max.y != expected.Max.y) { error |= Error.Y; }
        if (actual.Size != expected.Size) { error |= Error.Size; }
        return error;
    }

    static void Controls()
    {
        static void Assert(Change change, Pass pass, State input, Error wanted)
        {
            var got = Check(input, Expected(change, pass));
            if (got != wanted) { throw new Exception($"{change} {pass}: wanted {wanted}, got {got}"); }
        }

        var wide = new State(new(1f / 3, .2f), new(2f / 3, .8f), Original.Size);
        var sized = wide with { Size = NewSize };
        Assert(Change.None, Pass.First, wide, Error.None);
        Assert(Change.Y, Pass.Repeat, wide with { Min = new(1f / 3, .35f), Max = new(2f / 3, .65f) }, Error.None);
        Assert(Change.Y, Pass.Repeat, wide, Error.Y);
        Assert(Change.Y, Pass.Restore, Original with { Min = new(0, .35f), Max = new(1, .65f) }, Error.None);
        Assert(Change.Y, Pass.Restore, Original, Error.Y);
        Assert(Change.Size, Pass.Repeat, sized, Error.None);
        Assert(Change.Size, Pass.Repeat, wide, Error.Size);
        Assert(Change.Size, Pass.Repeat, sized with { Min = new(4f / 9, .2f), Max = new(5f / 9, .8f) }, Error.SecondSqueeze);
        Assert(Change.NativeX, Pass.Repeat, wide with { Min = new(.37333333f, .2f) }, Error.None);
        Assert(Change.NativeX, Pass.Repeat, wide, Error.X);
        Assert(Change.NativeX, Pass.Restore, Original with { Min = new(.12f, .2f) }, Error.None);
        Assert(Change.NativeX, Pass.Restore, Original, Error.X);
        Console.WriteLine("PASS detector controls: valid writes, stale Y, lost size, second squeeze, stale X on repeat and restore");
    }

    static int Exercise(string owner, bool selfTest, Action<Transform> start, Action repeat, Action restore)
    {
        var parent = new RectTransform { sizeDelta = new(3200, 600) };
        var cases = Enum.GetValues<Change>().ToDictionary(c => c, c => new RectTransform {
            name = c.ToString(), anchorMin = Original.Min, anchorMax = Original.Max, sizeDelta = Original.Size
        });
        parent.AddRange(cases.Values);
        int failures = 0;
        foreach (var pass in Enum.GetValues<Pass>())
        {
            switch (pass)
            {
                case Pass.First:
                    start(parent);
                    break;
                case Pass.Repeat:
                    cases[Change.Y].anchorMin.y = .35f;
                    cases[Change.Y].anchorMax.y = .65f;
                    cases[Change.Size].sizeDelta = NewSize;
                    cases[Change.NativeX].anchorMin.x = .12f;
                    repeat();
                    break;
                case Pass.Restore:
                    restore();
                    break;
            }
            foreach (var (change, rect) in cases)
            {
                var actual = new State(rect.anchorMin, rect.anchorMax, rect.sizeDelta);
                var expected = Expected(change, pass);
                var error = Check(actual, expected);
                // Only the exact first-write fallback is informational in detector mode.
                bool stale = error != Error.None && (change is Change.Y or Change.NativeX)
                    && Check(actual, Expected(Change.None, pass)) == Error.None;
                string status = error == Error.None ? "PASS" : selfTest && stale ? "WARN" : "FAIL";
                if (status == "FAIL") { failures++; }
                Console.WriteLine($"{status} {owner} {change} {pass} X=({actual.Min.x:F6},{actual.Max.x:F6}) " +
                    $"Y=({actual.Min.y},{actual.Max.y}) size=({actual.Size.x},{actual.Size.y})" +
                    (error == Error.None ? "" : $" {(stale ? "stale " : "")}{error}, expected {expected}"));
            }
        }
        return failures;
    }

    public static int Run(string owner, bool selfTest)
    {
        if (selfTest) { Controls(); }
        int failures = 0;
        if (owner != "voidwrought")
        {
            Screen.width = 3200;
            Screen.height = 600;
            Display.main = new(1920, 1080);
            Haste.Plugin.Subscribe();
            var aspect = Haste.Plugin.HUDAspect;
            aspect.Value = "16:9";
            // Re-fire the subscribed delegate at the same ratio without another intervening fit.
            failures += Exercise("Haste", selfTest, root => Haste.Patches.GameplayUIManager_Start(new(root)),
                aspect.Notify, () => { aspect.Value = "Auto"; aspect.Notify(); });

            var rect = new RectTransform { anchorMin = new(0, 0), anchorMax = new(1, 1), sizeDelta = Original.Size };
            void AssertBounds(string label, Vector2 min, Vector2 max)
            {
                var actual = new State(rect.anchorMin, rect.anchorMax, rect.sizeDelta);
                var expected = new State(min, max, Original.Size);
                var error = Check(actual, expected);
                if (error != Error.None)
                {
                    failures++;
                    Console.WriteLine($"FAIL Haste {label} {error}: got {actual}, expected {expected}");
                    return;
                }
                Console.WriteLine($"PASS Haste {label}");
            }

            aspect.Value = "16:9";
            Haste.Patches.GameplayUIManager_Start(new(new Transform { rect }));
            AssertBounds("stretch", new(1f / 3, 0), new(2f / 3, 1));
            rect.anchorMax = new(.8f, .9f);
            for (int i = 0; i < 100; i++) { aspect.Notify(); }
            AssertBounds("max only after 100 repeats", new(1f / 3, 0), new(.6f, .9f));

            aspect.Value = "32:9";
            aspect.Notify();
            AssertBounds("ratio change", new(1f / 6, 0), new(.7f, .9f));
            rect.anchorMin = new(.1f, .3f);
            aspect.Value = "Auto";
            aspect.Notify();
            AssertBounds("min changed just before Auto", new(.1f, .3f), new(.8f, .9f));

            rect.anchorMin = rect.anchorMax = new(.01f, .2f);
            aspect.Notify();
            if (rect.anchorMin.x != .01f || rect.anchorMax.x != .01f) { throw new Exception("Haste Auto rounded X"); }
            aspect.Value = "16:9";
            aspect.Notify();
            AssertBounds("point anchor", new(.33666667f, .2f), new(.33666667f, .2f));
            rect.anchorMin = rect.anchorMax = new(0, 1);
            Haste.Patches.GameplayUIManager_Start(new(new Transform()));
            AssertBounds("corner reset on another root registration", new(1f / 3, 1), new(1f / 3, 1));
            aspect.Value = "Auto";
            aspect.Notify();
            aspect.Notify();
            AssertBounds("repeat restore", new(0, 1), new(0, 1));
        }
        if (owner != "haste")
        {
            Screen.width = 1920;
            Screen.height = 1080;
            Display.main = new(3200, 600);
            Voidwrought.Plugin.Subscribe();
            var expand = Voidwrought.Plugin.ExpandMenus;
            expand.Value = false;
            Menu menu = null;
            failures += Exercise("Voidwrought", selfTest, root => Voidwrought.Patches.Menu_Start(menu = new(new(root))),
                () => Voidwrought.Patches.Menu_Open(menu), () => { expand.Value = true; expand.Notify(); });

            // The menu header stretches along the top of the canvas. Discover it on a later open.
            var header = new RectTransform { name = "Header", anchorMin = new(0, 1), anchorMax = new(1, 1), sizeDelta = NewSize };
            menu.canvas.transform.Add(header);
            void VerifyHeader(string step, Vector2 min, Vector2 max)
            {
                var actual = new State(header.anchorMin, header.anchorMax, header.sizeDelta);
                var expected = new State(min, max, NewSize);
                var error = Check(actual, expected);
                if (error != Error.None) { failures++; }
                Console.WriteLine($"{(error == Error.None ? "PASS" : "FAIL")} Voidwrought {step} {actual}" +
                    (error == Error.None ? "" : $" {error}, expected {expected}"));
            }

            Voidwrought.Patches.Menu_Open(menu);
            VerifyHeader("expanded", new(0, 1), new(1, 1));
            header.anchorMin.x = .2f;
            expand.Value = false;
            expand.Notify();
            header.anchorMax = new(.8f, .9f);
            for (int i = 0; i < 5; i++) { Voidwrought.Patches.Menu_Open(menu); }
            VerifyHeader("right edge and repeated opens", new(.4f, 1), new(.6f, .9f));
            Display.main = new(1920, 1080);
            Voidwrought.Patches.Menu_Open(menu);
            VerifyHeader("native aspect", new(.2f, 1), new(.8f, .9f));
            Display.main = new(3200, 600);
            Voidwrought.Patches.Menu_Open(menu);
            VerifyHeader("wide again", new(.4f, 1), new(.6f, .9f));
            header.anchorMax = new(.95f, 1);
            expand.Value = true;
            expand.Notify();
            VerifyHeader("write just before restore", new(.2f, 1), new(.95f, 1));
        }
        Console.WriteLine($"{(selfTest ? "Detector self-test" : "Strict production check")}: {failures} failures");
        return failures == 0 ? 0 : 1;
    }
}
