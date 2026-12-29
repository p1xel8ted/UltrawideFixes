using System;
using System.Linq;
using System.Reflection;
using HarmonyLib;

namespace Ultrawide;

// Run once after each installation batch. Registration says nothing about execution.
internal sealed partial class HookChecks
{
    private readonly string owner;
    private readonly Action<string> log;

    internal HookChecks(Harmony harmony, Action<string> log)
    {
        owner = harmony.Id;
        this.log = log;
    }

    internal void Skip(string purpose, string reason) =>
        WriteCheck($"Skipped optional hook for {purpose} ({reason}).");

    private void WriteCheck(string message)
    {
        // A failing diagnostic sink must not interrupt the next patch batch.
        try { log(message); }
        catch (Exception) { }
    }

    internal void Check(Type type, string name, HarmonyPatchType kind, Delegate callback, string purpose, params Type[] arguments)
    {
        var detail = $"{kind} on {type.FullName}.{name}";
        string status;
        try
        {
            var method = callback.Method;
            var parameters = method.GetParameters().Select(p => p.ParameterType);
            detail = $"{kind} {method.DeclaringType?.FullName}.{method.Name}({Signature(parameters)}) on " +
                     $"{type.FullName}.{name}({Signature(arguments)})";
            status = Inspect(type, name, arguments, kind, method);
        }
        catch (Exception error)
        {
            status = $"Unknown registration ({error.GetType().Name})";
        }
        WriteCheck($"{status} - {detail} for {purpose} (owner {owner}).");
    }

    private static string Signature(System.Collections.Generic.IEnumerable<Type> types) =>
        string.Join(", ", types.Select(t => t.FullName).ToArray());

    private string Inspect(Type type, string name, Type[] arguments, HarmonyPatchType kind, MethodInfo callback)
    {
        const BindingFlags flags = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static |
                                   BindingFlags.Instance | BindingFlags.DeclaredOnly | BindingFlags.ExactBinding;
        var target = type.GetMethod(name, flags, null, arguments, null);
        return Inspect(target, kind, callback);
    }

    private string Inspect(MethodBase target, HarmonyPatchType kind, MethodInfo callback)
    {
        if (target == null) return "Missing target";
        if (target.ContainsGenericParameters) return "Unknown registration (open generic target)";
        if (callback == null || callback.ContainsGenericParameters) return "Unknown registration (unresolved callback)";
        return Registered(target, kind, callback) ? "Registered" : "Missing registration";
    }

    private bool Registered(MethodBase target, HarmonyPatchType kind, MethodInfo callback)
    {
        var info = Harmony.GetPatchInfo(target);
        var patches = kind switch
        {
            HarmonyPatchType.Prefix => info?.Prefixes,
            HarmonyPatchType.Postfix => info?.Postfixes,
            HarmonyPatchType.Transpiler => info?.Transpilers,
            HarmonyPatchType.Finalizer => info?.Finalizers,
            HarmonyPatchType.ILManipulator => info?.ILManipulators,
            _ => throw new NotSupportedException()
        };
        return patches != null && patches.Any(p => p.owner == owner && callback.Equals(p.PatchMethod));
    }
}
