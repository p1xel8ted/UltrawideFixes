using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using HarmonyLib;

namespace Ultrawide;

internal sealed partial class HookChecks
{
    internal void InspectPatch(MethodBase target, HarmonyPatchType kind, HarmonyMethod patch)
    {
        if (patch == null) return;
        try { CheckTarget(target, kind, patch.method, false); }
        catch (Exception error) { Unavailable(kind.ToString(), error); }
    }

    internal void InspectClass(Type type, bool assemblyScan)
    {
        try
        {
            // PatchAll(Type) also accepts a class without any class-level annotations.
            if (assemblyScan && !type.IsDefined(typeof(HarmonyAttribute), true)) return;
            var defaults = HarmonyMethod.Merge(Annotations(type));
            var methods = type.GetMethods(AccessTools.all);
            var conditional = methods.Any(m => m.ReturnType == typeof(bool) &&
                (m.Name == "Prepare" || m.IsDefined(typeof(HarmonyPrepare), true)));
            var selector = methods.Any(m => m.Name == "TargetMethod" || m.Name == "TargetMethods" ||
                m.IsDefined(typeof(HarmonyTargetMethod), true) || m.IsDefined(typeof(HarmonyTargetMethods), true));
            var all = type.IsDefined(typeof(HarmonyPatchAll), true);
            foreach (var callback in methods.Where(m => m.DeclaringType == type))
            {
                try
                {
                    var kind = PatchKind(callback);
                    if (kind == null) continue;
                    if (kind == HarmonyPatchType.ReversePatch)
                    {
                        WriteCheck($"Unknown registration (reverse patch) - {Describe(callback)} (owner {owner}).");
                    }
                    else if (all && defaults.declaringType != null)
                    {
                        var targets = AccessTools.GetDeclaredConstructors(defaults.declaringType).Cast<MethodBase>()
                            .Concat(AccessTools.GetDeclaredMethods(defaults.declaringType).Cast<MethodBase>());
                        foreach (var target in targets) { CheckTarget(target, kind.Value, callback, conditional); }
                    }
                    else if (selector || all)
                    {
                        // Never run a target selector twice. The registry can show what landed, not what was intended.
                        var observed = Harmony.GetAllPatchedMethods().Where(m => Registered(m, kind.Value, callback))
                            .Select(Describe).ToArray();
                        var names = observed.Length == 0 ? "none" : string.Join(", ", observed);
                        WriteCheck($"Unknown registration (dynamic targets) - {kind} {Describe(callback)} observed on {names} (owner {owner}).");
                    }
                    else
                    {
                        foreach (var spec in Targets(defaults, Annotations(callback)))
                        {
                            var label = $"{spec.declaringType?.FullName}.{spec.methodName ?? spec.methodType?.ToString()}";
                            try { CheckTarget(Resolve(spec), kind.Value, callback, conditional, label); }
                            catch (Exception error) { Unavailable($"{kind} {Describe(callback)} on {label}", error); }
                        }
                    }
                }
                catch (Exception error) { Unavailable($"{type.FullName}.{callback.Name}", error); }
            }
        }
        catch (Exception error) { Unavailable(type?.FullName, error); }
    }

    private void CheckTarget(MethodBase target, HarmonyPatchType kind, MethodInfo callback, bool conditional, string label = null)
    {
        var status = Inspect(target, kind, callback);
        if (conditional && (status == "Missing registration" || status == "Missing target"))
        {
            status = "Unknown registration (Prepare may have skipped this hook)";
        }
        WriteCheck($"{status} - {kind} {Describe(callback)} on {(target == null ? label : Describe(target))} (owner {owner}).");
    }

    private void Unavailable(string detail, Exception error) =>
        WriteCheck($"Unknown registration ({error.GetType().Name}) - {detail} (owner {owner}).");

    private static string Describe(MethodBase method) => method == null ? "(unknown)" :
        $"{method.DeclaringType?.FullName}.{method.Name}({Signature(method.GetParameters().Select(p => p.ParameterType))})";

    private static HarmonyPatchType? PatchKind(MethodInfo method)
    {
        if (method.Name == "Prefix" || method.IsDefined(typeof(HarmonyPrefix), true)) return HarmonyPatchType.Prefix;
        if (method.Name == "Postfix" || method.IsDefined(typeof(HarmonyPostfix), true)) return HarmonyPatchType.Postfix;
        if (method.Name == "Transpiler" || method.IsDefined(typeof(HarmonyTranspiler), true)) return HarmonyPatchType.Transpiler;
        if (method.Name == "Finalizer" || method.IsDefined(typeof(HarmonyFinalizer), true)) return HarmonyPatchType.Finalizer;
        if (method.Name == "ReversePatch" || method.IsDefined(typeof(HarmonyReversePatch), true)) return HarmonyPatchType.ReversePatch;
        if (method.Name == "ILManipulator" || method.IsDefined(typeof(HarmonyILManipulator), true)) return HarmonyPatchType.ILManipulator;
        return null;
    }

    private static List<HarmonyMethod> Annotations(MemberInfo member)
    {
        // HarmonyX hides string-based type names. Never fall back to an unrelated class default.
        foreach (var attr in CustomAttributeData.GetCustomAttributes(member))
        {
            if (attr.Constructor.DeclaringType != typeof(HarmonyPatch)) continue;
            var args = attr.ConstructorArguments;
            if (args.Count >= 2 && args[0].ArgumentType == typeof(string) && args[1].ArgumentType == typeof(string))
            {
                throw new NotSupportedException("String-based declaring type");
            }
        }
        return member.GetCustomAttributes(typeof(HarmonyAttribute), true).Cast<HarmonyAttribute>()
            .Select(a => a.info).ToList();
    }

    private static IEnumerable<HarmonyMethod> Targets(HarmonyMethod defaults, List<HarmonyMethod> attributes)
    {
        // HarmonyX merges fragments but expands repeated complete target annotations into separate jobs.
        var named = attributes.Where(a => a.methodName != null &&
            (a.declaringType != null || defaults.declaringType != null)).ToList();
        if (named.Count < 2)
        {
            yield return defaults.Merge(HarmonyMethod.Merge(attributes));
            yield break;
        }
        var common = attributes.Where(a => !named.Contains(a)).ToList();
        foreach (var target in named)
        {
            yield return defaults.Merge(HarmonyMethod.Merge(new List<HarmonyMethod>(common) { target }));
        }
    }

    private static MethodBase Resolve(HarmonyMethod spec)
    {
        var type = spec.declaringType;
        var name = spec.methodName;
        var args = spec.argumentTypes;
        if (type == null) { throw new NotSupportedException("No declaring type"); }
        switch (spec.methodType ?? MethodType.Normal)
        {
            case MethodType.Getter: return AccessTools.DeclaredPropertyGetter(type, name);
            case MethodType.Setter: return AccessTools.DeclaredPropertySetter(type, name);
            case MethodType.StaticConstructor: return type.TypeInitializer;
            case MethodType.Constructor: return Exact(AccessTools.DeclaredConstructor(type, args), args);
            case MethodType.Normal: return Exact(AccessTools.DeclaredMethod(type, name, args), args);
            case MethodType.Enumerator:
                var method = Exact(AccessTools.DeclaredMethod(type, name, args), args);
                return method == null ? null : AccessTools.EnumeratorMoveNext(method);
            default: throw new NotSupportedException();
        }
    }

    // The default reflection binder may widen arguments. An implicit conversion is not an exact overload.
    private static T Exact<T>(T target, Type[] args) where T : MethodBase =>
        target != null && args != null && !target.GetParameters().Select(p => p.ParameterType).SequenceEqual(args)
            ? null : target;
}
