using System;
using System.Collections.Generic;
using System.Reflection;
using HarmonyLib;

namespace Ultrawide;

// Keep Harmony responsible for creating IDs, applying patches and propagating
// installation failures. A failed factory call never gives us an owner to inspect.
internal static class CheckedHarmony
{
    internal static Harmony CreateAndPatchAll(Assembly assembly, string harmonyInstanceId = null)
    {
        var harmony = Harmony.CreateAndPatchAll(assembly, harmonyInstanceId);
        Inspect(harmony, checks => InspectAssembly(checks, assembly));
        return harmony;
    }

    internal static Harmony CreateAndPatchAll(Type type, string harmonyInstanceId = null)
    {
        var harmony = Harmony.CreateAndPatchAll(type, harmonyInstanceId);
        Inspect(harmony, checks => checks.InspectClass(type, false));
        return harmony;
    }

    internal static void PatchAll(Harmony harmony) => PatchAll(harmony, typeof(CheckedHarmony).Assembly);

    internal static void PatchAll(Harmony harmony, Assembly assembly)
    {
        try { harmony.PatchAll(assembly); }
        finally { Inspect(harmony, checks => InspectAssembly(checks, assembly)); }
    }

    internal static void PatchAll(Harmony harmony, Type type)
    {
        try { harmony.PatchAll(type); }
        finally { Inspect(harmony, checks => checks.InspectClass(type, false)); }
    }

    internal static List<MethodInfo> PatchClass(Harmony harmony, Type type)
    {
        try { return harmony.CreateClassProcessor(type).Patch(); }
        finally { Inspect(harmony, checks => checks.InspectClass(type, true)); }
    }

    internal static MethodInfo Patch(Harmony harmony, MethodBase original, HarmonyMethod prefix = null,
        HarmonyMethod postfix = null, HarmonyMethod transpiler = null, HarmonyMethod finalizer = null,
        HarmonyMethod ilmanipulator = null)
    {
        try { return harmony.Patch(original, prefix, postfix, transpiler, finalizer, ilmanipulator); }
        finally
        {
            Inspect(harmony, checks =>
            {
                checks.InspectPatch(original, HarmonyPatchType.Prefix, prefix);
                checks.InspectPatch(original, HarmonyPatchType.Postfix, postfix);
                checks.InspectPatch(original, HarmonyPatchType.Transpiler, transpiler);
                checks.InspectPatch(original, HarmonyPatchType.Finalizer, finalizer);
                checks.InspectPatch(original, HarmonyPatchType.ILManipulator, ilmanipulator);
            });
        }
    }

    private static void InspectAssembly(HookChecks checks, Assembly assembly)
    {
        foreach (var type in AccessTools.GetTypesFromAssembly(assembly))
            checks.InspectClass(type, true);
    }

    private static class Diagnostics
    {
        internal static readonly Action<string> Write = BepInEx.Logging.Logger.CreateLogSource("HookChecks").LogInfo;
    }

    private static void Inspect(Harmony harmony, Action<HookChecks> inspect)
    {
        try
        {
            inspect(new HookChecks(harmony, Diagnostics.Write));
        }
        catch (Exception error)
        {
            // A diagnostic failure must never change the installation result or mask its exception.
            try { Diagnostics.Write($"Unknown registration for {harmony.Id} ({error.GetType().Name})."); }
            catch (Exception) { /* The logger itself is unavailable. */ }
        }
    }
}
