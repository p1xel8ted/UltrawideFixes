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

    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnDisable))]
    private static class Optional
    {
        internal static bool Enabled => false;
        private static bool Prepare() => Enabled;
        internal static void Prefix() { }
    }

    private static void Decoy() { }
    private static void Decoy(int unused) { }

    private static void Registration(Harmony harmony, Assembly assembly)
    {
        var other = new Harmony("ultrawide.tests.other");
        var target = typeof(CanvasScaler).GetMethod(nameof(CanvasScaler.HandleScaleWithScreenSize), Type.EmptyTypes);
        var overload = typeof(CanvasScaler).GetMethod(target.Name, new[] { typeof(int) });
        var required = new HarmonyMethod(((Func<CanvasScaler, bool>)__Name__.Patches.MatchHeight).Method);
        Action decoy = Decoy;
        var messages = new List<string>();
        var hooks = new Ultrawide.HookChecks(harmony, messages.Add);

        void Expect(string status, string test)
        {
            Check(messages.Count == 1 && messages[0].StartsWith(status, StringComparison.Ordinal),
                $"{test} ({string.Join(", ", messages)})");
            messages.Clear();
        }

        __Name__.Patches.CheckHooks(hooks);
        Expect("Missing registration", "target has no registered patches");
        other.Patch(target, prefix: required);
        harmony.Patch(overload, prefix: required);
        harmony.Patch(target, prefix: new HarmonyMethod(decoy.Method));
        __Name__.Patches.CheckHooks(hooks);
        Expect("Missing registration", "same callback under another owner or overload and wrong callback under our owner");

        hooks.Check(typeof(CanvasScaler), target.Name, HarmonyPatchType.Postfix, decoy, "wrong kind");
        Expect("Missing registration", "prefix does not count as a postfix");
        hooks.Check(typeof(CanvasScaler), target.Name, HarmonyPatchType.Prefix, (Action<int>)Decoy, "callback overload");
        Expect("Missing registration", "same callback name with different parameters");
        hooks.Check(typeof(CanvasScaler), target.Name, HarmonyPatchType.Prefix, decoy, "missing overload", typeof(short));
        Expect("Missing target", "no widening to the int overload");
        hooks.Check(typeof(CanvasScaler), target.Name, HarmonyPatchType.All, decoy, "unsupported kind");
        Expect("Unknown registration", "unsupported inspection");

        other.Unpatch(target, HarmonyPatchType.Prefix, other.Id);
        other.Patch(target, prefix: new HarmonyMethod(decoy.Method));
        harmony.PatchAll(assembly);
        var optional = typeof(CanvasScaler).GetMethod(nameof(CanvasScaler.OnDisable));
        Check(Harmony.GetPatchInfo(optional)?.Prefixes.Any(p => p.owner == harmony.Id) != true, "Prepare skipped optional hook");
        if (!Optional.Enabled)
        {
            hooks.Skip("optional panel", "disabled");
        }
        Expect("Skipped optional hook", "deliberately disabled optional patch");
        __Name__.Patches.CheckHooks(hooks);
        Check(messages.Count == 1 && messages[0].Contains(harmony.Id) && messages[0].Contains("MatchHeight") &&
              messages[0].Contains("HandleScaleWithScreenSize()"), "identify owner, callback and exact target");
        Expect("Registered", "required callback and another mod on the same target");
    }

    public static int Main(string[] args)
    {
        var assembly = Assembly.GetExecutingAssembly();
        Registration(new Harmony("ultrawide.templates.scalertests"), assembly);
        ToolChangedWhileWide();
        PreserveOtherScaleModes();
        PreserveGameWrites();
        Resize();
        IgnoreOtherCanvases();
        ChangeScaleModeWhileWide();
        var version = typeof(Harmony).Assembly.GetName().Version;
        if (args.Length > 0 && version.ToString() != args[0]) throw new Exception($"Unexpected HarmonyX {version}");
        Console.WriteLine($"{assembly.GetName().Name} (0Harmony {version}) passed {checks - failures} of {checks} checks.");
        return failures == 0 ? 0 : 1;
    }
}
