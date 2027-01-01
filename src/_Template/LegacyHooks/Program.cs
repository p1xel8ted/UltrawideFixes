using System.Reflection;
using System.Runtime.CompilerServices;
using HarmonyLib;
using static BepInEx.Logging.Logger;

namespace BepInEx
{
    public sealed class BepInPlugin : Attribute
    {
        public BepInPlugin(string id, string name, string version) { }
    }

    namespace Logging
    {
        public static class Logger
        {
            public static readonly List<string> Lines = new();
            public static ManualLogSource CreateLogSource(string name) => new();
        }

        public sealed class ManualLogSource
        {
            public static bool Throw;
            public void LogInfo(object value)
            {
                if (Throw) throw new Exception("fixture logging failed");
                Lines.Add(value.ToString());
            }
            public void LogWarning(object value) => Lines.Add(value.ToString());
        }
    }
}

internal static class Display
{
    [MethodImpl(MethodImplOptions.NoInlining)] public static void Resize() { }
    [MethodImpl(MethodImplOptions.NoInlining)] public static void Resize(int width) { }
    public static int Height { [MethodImpl(MethodImplOptions.NoInlining)] get => 600; }
    [MethodImpl(MethodImplOptions.NoInlining)] public static void Refresh() { }
}

[HarmonyPatch(typeof(Display), nameof(Display.Resize), typeof(int))]
internal static class Sized
{
    [HarmonyPrefix] private static void BeforeResize() { }

    // Remove an installed hook before the registration call returns.
    internal static Harmony Remove;
    internal static bool Removed;
    [HarmonyCleanup]
    private static void Detach(MethodBase original)
    {
        if (Remove == null || original == null) return;
        bool Installed() => Harmony.GetPatchInfo(original)?.Prefixes.Any(p => p.owner == Remove.Id) == true;
        if (!Installed()) return;
        Remove.Unpatch(original, HarmonyPatchType.Prefix, Remove.Id);
        Removed = !Installed();
    }
}

[HarmonyPatch(typeof(Display))]
internal static class Dimensions
{
    [HarmonyPostfix, HarmonyPatch(nameof(Display.Height), MethodType.Getter)]
    private static void AdjustHeight(ref int __result) => __result++;
}

[HarmonyPatch]
internal static class Selected
{
    internal static int Calls;
    [HarmonyTargetMethods]
    private static MethodBase[] Select()
    {
        Calls++;
        return new MethodBase[] { typeof(Display).GetMethod(nameof(Display.Refresh)) };
    }
    [HarmonyPrefix] private static void DynamicPrefix() { }
}

[HarmonyPatch(typeof(Display), nameof(Display.Resize), new Type[] { })]
internal static class Disabled
{
    internal static int Calls;
    internal static bool Throw;
    [HarmonyPrepare]
    private static bool Enabled()
    {
        Calls++;
        if (Throw) { throw new InvalidOperationException("fixture preparation failed"); }
        return false;
    }
    [HarmonyPostfix] private static void NeverInstalled() { }
}

[BepInEx.BepInPlugin("tests.legacy", "Legacy checks", "1.0.0")]
internal static class Program
{
    private const string Owner = "tests.actual.owner";
    private static void AfterResize() { }

    private static class Decoy
    {
        public static string CreateAndPatchAll(Type type) => type.Name;
    }

    private static void Expect(params string[] tokens)
    {
        if (Lines.Count(line => tokens.All(line.Contains)) != 1)
            throw new Exception($"Expected one message containing {string.Join(", ", tokens)}.");
    }

    private static int ReadHeight() => 902;
    private static readonly List<string> CallWarnings = new();
    private static IEnumerable<CodeInstruction> Rewrite(IEnumerable<CodeInstruction> instructions, MethodBase original) =>
        Ultrawide.TranspilerChecks.ReplaceCall(instructions, original,
            typeof(Display).GetProperty(nameof(Display.Height)).GetGetMethod(),
            typeof(Program).GetMethod(nameof(ReadHeight), BindingFlags.NonPublic | BindingFlags.Static),
            CallWarnings.Add);

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static int ValidCall() => Display.Height;
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static int MissingCall() => 601;
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static int ReplacedCall() => ReadHeight();

    private static void Transpiler()
    {
        var harmony = new Harmony(Owner);
        var rewrite = new HarmonyMethod(typeof(Program), nameof(Rewrite));
        foreach (string method in new[] { nameof(ValidCall), nameof(ReplacedCall), nameof(MissingCall) })
            harmony.Patch(AccessTools.Method(typeof(Program), method), transpiler: rewrite);
        if (ValidCall() != 902 || ReplacedCall() != 902 || MissingCall() != 601 ||
            CallWarnings.Count != 1 || !CallWarnings[0].Contains(nameof(MissingCall)) ||
            !CallWarnings[0].Contains("get_Height"))
            throw new Exception("Unexpected transpiler result: " + string.Join(", ", CallWarnings));
    }

    private static void Run(string name)
    {
        var harmony = new Harmony(Owner);
        switch (name)
        {
            case "transpiler": Transpiler(); return;
            case "assembly":
            case "batch":
                if (name == "batch") harmony.PatchAll(Assembly.GetExecutingAssembly());
                else Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), Owner);
                if (Selected.Calls != 1 || Disabled.Calls != 1)
                    throw new Exception($"Selector ran {Selected.Calls} times, Prepare ran {Disabled.Calls} times.");
                Expect("Unknown registration", "dynamic targets", "DynamicPrefix", "Display.Refresh()", Owner);
                Expect("Unknown registration", "Prepare", "NeverInstalled", "Display.Resize()", Owner);
                break;
            case "type":
                if (Decoy.CreateAndPatchAll(typeof(Sized)) != "Sized") throw new Exception("Rewrote a user method.");
                var installed = Harmony.CreateAndPatchAll(typeof(Sized));
                Expect("Registered", "Prefix", "Sized.BeforeResize", "Display.Resize(System.Int32)", installed.Id);
                break;
            case "instance":
                harmony.PatchAll(typeof(Sized));
                Expect("Registered", "Prefix", "Sized.BeforeResize", "Display.Resize(System.Int32)", Owner);
                break;
            case "removed":
                Sized.Remove = harmony;
                Harmony.CreateAndPatchAll(typeof(Sized), Owner);
                if (!Sized.Removed) throw new Exception("Fixture did not remove the prefix.");
                Expect("Missing registration", "Prefix", "Sized.BeforeResize", "Display.Resize(System.Int32)", Owner);
                break;
            case "processor":
                var methods = harmony.CreateClassProcessor(typeof(Dimensions)).Patch();
                if (methods.Count != 1) throw new Exception("Lost the class processor result.");
                break;
            case "manual":
                var target = typeof(Display).GetMethod(nameof(Display.Resize), Type.EmptyTypes);
                var postfix = new HarmonyMethod(((Action)AfterResize).Method);
                Deferred.Install(harmony, target, postfix);
                Expect("Registered", "Postfix", "Program.AfterResize", "Display.Resize()", Owner);
                break;
            case "partial":
            case "logger":
                Disabled.Throw = true;
                BepInEx.Logging.ManualLogSource.Throw = name == "logger";
                try { harmony.PatchAll(Assembly.GetExecutingAssembly()); }
                catch (Exception e) when (e.GetBaseException().Message == "fixture preparation failed")
                {
                    var earlier = typeof(Display).GetMethod(nameof(Display.Resize), new[] { typeof(int) });
                    if (Harmony.GetPatchInfo(earlier)?.Prefixes.Count(p => p.owner == Owner) != 1)
                        throw new Exception("Earlier registration lost.");
                    if (name == "partial")
                        Expect("Registered", "Sized.BeforeResize", Owner);
                    return;
                }
                throw new Exception("Batch failure was swallowed.");
            case "failure":
                Disabled.Throw = true;
                try { Harmony.CreateAndPatchAll(typeof(Disabled), Owner); }
                catch (Exception e) when (e.GetBaseException().Message == "fixture preparation failed" && Disabled.Calls == 1) { break; }
                throw new Exception("Patch failure was swallowed.");
            default: throw new ArgumentException(name);
        }
        if (name is "assembly" or "batch")
            Expect("Registered", "Prefix", "Sized.BeforeResize", "Display.Resize(System.Int32)", Owner);
        if (name is "assembly" or "batch" or "processor")
        {
            if (Display.Height != 601) throw new Exception("Getter patch did not execute.");
            Expect("Registered", "Postfix", "Dimensions.AdjustHeight", "Display.get_Height()", Owner);
        }
        int count = name is "failure" or "removed" ? 0 : name is "assembly" or "batch" ? 2 : 1;
        if (Lines.Count(line => line.StartsWith("Registered")) != count ||
            Lines.Count(line => line.StartsWith("Missing")) != (name == "removed" ? 1 : 0))
            throw new Exception("Unexpected registration or missing hook.");
    }

    public static int Main(string[] args)
    {
        try
        {
            if (args.Length > 1 && typeof(Harmony).Assembly.GetName().Version.ToString() != args[1])
                throw new Exception("Unexpected HarmonyX version");
            Run(args[0]);
        }
        catch (Exception e)
        {
            Console.Error.WriteLine(string.Join(Environment.NewLine, Lines));
            Console.Error.WriteLine(e);
            return 1;
        }
        Console.WriteLine($"HarmonyX {typeof(Harmony).Assembly.GetName().Version} {args[0]} passed.");
        return 0;
    }
}
