using System.Reflection;
using static UnityEngine.UI.CanvasScaler.ScaleMode;
using static UnityEngine.UI.CanvasScaler.ScreenMatchMode;

internal static class Program
{
    private static int checks, failures;

    private static void Check(bool condition, string description)
    {
        checks++;
        if (condition) return;
        Console.Error.WriteLine($"Failed {description}");
        failures++;
    }

    private static void Size(int width, int height)
    {
        Screen.width = width;
        Screen.height = height;
    }

    private static void ToolChangedWhileWide()
    {
        Size(3440, 1440);
        foreach (var tool in new[] { "sinai", "UniverseLib" })
        {
            var scaler = new CanvasScaler();
            var game = scaler.Settings;
            scaler.Handle();
            Check(scaler.AppliedScale == 1440f / 1080, $"height match before {tool}");

            if (tool == "sinai")
            {
                scaler.m_Canvas.name = "Menu sInAi Tools";
            }
            else
            {
                scaler.m_Canvas.transform = new Transform { name = "UniverseLib.UI" };
            }
            scaler.Handle();
            Check(scaler.UsedOriginal && scaler.Settings == game && scaler.AppliedScale == 3440f / 1920,
                $"renamed or reparented {tool} canvas");

            scaler.m_Canvas.name = "Menu";
            scaler.m_Canvas.transform = new Transform();
            scaler.Handle();
            Check(scaler.AppliedScale == 1440f / 1080, $"resumed height match after leaving {tool}");
        }
    }

    private static void PreserveOtherScaleModes()
    {
        foreach (var mode in new[] { ConstantPixelSize, ConstantPhysicalSize })
        {
            var scaler = new CanvasScaler { uiScaleMode = mode, referenceResolution = new(1024, 768) };
            var game = scaler.Settings;
            foreach (var width in new[] { 1920, 5760 })
            {
                Size(width, 1080);
                scaler.Handle();
                Check(scaler.UsedOriginal && scaler.Settings == game, $"{mode} with unused 4:3 reference at {width}");
            }
        }
    }

    private static void PreserveGameWrites()
    {
        foreach (var (disable, during) in new[] { (false, false), (false, true), (true, false), (true, true) })
        {
            Size(3200, 600);
            var scaler = new CanvasScaler();
            void SetMatch()
            {
                scaler.screenMatchMode = MatchWidthOrHeight;
                scaler.matchWidthOrHeight = 1f;
            }

            if (during)
            {
                scaler.DuringScale = SetMatch;
            }
            scaler.Handle();
            scaler.DuringScale = null;
            if (!during)
            {
                SetMatch();
            }
            scaler.Handle();
            Check(scaler.AppliedScale == 600f / 1080, "height match after game write");
            if (disable)
            {
                scaler.OnDisable();
            }
            else
            {
                Size(1920, 1200);
                scaler.Handle();
            }
            Check(scaler.Settings == (ScaleWithScreenSize, MatchWidthOrHeight, 1f),
                $"game write {(during ? "during" : "after")} scaling survives {(disable ? "disable" : "resize")}");
        }
    }

    private static void Resize()
    {
        foreach (var mode in new[] { MatchWidthOrHeight, Expand, Shrink })
        {
            var scaler = new CanvasScaler { screenMatchMode = mode };
            var game = scaler.Settings;
            foreach (var (width, height, wide) in new[] { (1920, 1080, false), (3440, 1440, true),
                         (3200, 600, true), (0, 0, false), (5120, 1440, true), (1920, 1200, false) })
            {
                Size(width, height);
                scaler.referencePixelsPerUnit++;
                scaler.Handle();
                Check(wide ? scaler.AppliedScale == height / 1080f : scaler.UsedOriginal, $"{mode} at {width}x{height}");
                Check(scaler.AppliedPixelsPerUnit == scaler.referencePixelsPerUnit, "current reference pixels per unit");
                Check(scaler.Settings == game, $"{mode} preserved after {width}x{height}");
            }
        }

        Size(1920, 1080);
        var fourThree = new CanvasScaler { referenceResolution = new(1024, 768) };
        fourThree.Handle();
        Check(fourThree.AppliedScale == 1080f / 768, "screen scaling still uses a 4:3 reference");

        Display.displays[1] = new Display { renderingWidth = 3440, renderingHeight = 1440 };
        var secondary = new CanvasScaler { m_Canvas = new Canvas { targetDisplay = 1 } };
        secondary.Handle();
        Check(secondary.AppliedScale == 1440f / 1080, "secondary display uses its own height");
    }

    private static void ChangeScaleModeWhileWide()
    {
        Size(3440, 1440);
        var scaler = new CanvasScaler();
        scaler.Handle();
        scaler.uiScaleMode = ConstantPixelSize;
        scaler.Handle();
        Check(scaler.UsedOriginal && scaler.Settings == (ConstantPixelSize, Shrink, .35f), "switch to pixel sizing");
        scaler.uiScaleMode = ConstantPhysicalSize;
        scaler.Handle();
        Check(scaler.UsedOriginal && scaler.Settings == (ConstantPhysicalSize, Shrink, .35f), "switch to physical sizing");
        scaler.uiScaleMode = ScaleWithScreenSize;
        scaler.Handle();
        Check(scaler.AppliedScale == 1440f / 1080 && scaler.Settings == (ScaleWithScreenSize, Shrink, .35f),
            "resume screen scaling");
    }

    private static void IgnoreOtherCanvases()
    {
        Size(3200, 600);
        foreach (var canvas in new Canvas[] { null, new() { isRootCanvas = false }, new() { renderMode = RenderMode.WorldSpace } })
        {
            var scaler = new CanvasScaler { m_Canvas = canvas };
            var game = scaler.Settings;
            scaler.Handle();
            Check(scaler.UsedOriginal && scaler.Settings == game, "excluded canvas");
        }
    }

    public static int Main()
    {
        var assembly = Assembly.GetExecutingAssembly();
        new Harmony("ultrawide.templates.scalertests").PatchAll(assembly);
        ToolChangedWhileWide();
        PreserveOtherScaleModes();
        PreserveGameWrites();
        Resize();
        IgnoreOtherCanvases();
        ChangeScaleModeWhileWide();
        var version = typeof(Harmony).Assembly.GetName().Version;
        Console.WriteLine($"{assembly.GetName().Name} (0Harmony {version}) passed {checks - failures} of {checks} checks.");
        return failures == 0 ? 0 : 1;
    }
}
