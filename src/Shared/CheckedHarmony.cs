using System;
using System.Collections.Generic;
using System.Reflection;
using HarmonyLib;

namespace Ultrawide;

// Keep Harmony responsible for creating IDs, applying patches and propagating
// installation failures. Inspect only the batch that just completed.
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
        harmony.PatchAll(assembly);
        Inspect(harmony, checks => InspectAssembly(checks, assembly));
    }

    internal static void PatchAll(Harmony harmony, Type type)
    {
        harmony.PatchAll(type);
        Inspect(harmony, checks => checks.InspectClass(type, false));
    }

    internal static List<MethodInfo> PatchClass(Harmony harmony, Type type)
    {
        var methods = harmony.CreateClassProcessor(type).Patch();
        Inspect(harmony, checks => checks.InspectClass(type, true));
        return methods;
    }

    internal static MethodInfo Patch(Harmony harmony, MethodBase original, HarmonyMethod prefix = null,
        HarmonyMethod postfix = null, HarmonyMethod transpiler = null, HarmonyMethod finalizer = null,
        HarmonyMethod ilmanipulator = null)
    {
        var method = harmony.Patch(original, prefix, postfix, transpiler, finalizer, ilmanipulator);
        Inspect(harmony, checks =>
        {
            checks.InspectPatch(original, HarmonyPatchType.Prefix, prefix);
            checks.InspectPatch(original, HarmonyPatchType.Postfix, postfix);
            checks.InspectPatch(original, HarmonyPatchType.Transpiler, transpiler);
            checks.InspectPatch(original, HarmonyPatchType.Finalizer, finalizer);
            checks.InspectPatch(original, HarmonyPatchType.ILManipulator, ilmanipulator);
        });
        return method;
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
            // A diagnostic failure must never change the result of a successful install.
            try { Diagnostics.Write($"Unknown registration for {harmony.Id} ({error.GetType().Name})."); }
            catch (Exception) { /* The logger itself is unavailable. */ }
        }
    }
}
