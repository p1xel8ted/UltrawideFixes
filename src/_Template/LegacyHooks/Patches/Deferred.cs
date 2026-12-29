using System.Reflection;
using HarmonyLib;

// Keep a separate, nested source path, as in Sea of Stars.
internal static class Deferred
{
    internal static void Install(Harmony harmony, MethodInfo target, HarmonyMethod postfix)
        => harmony.Patch(target, postfix: postfix);
}
