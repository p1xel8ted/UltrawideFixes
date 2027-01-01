using System;
using System.Collections.Generic;
using System.Reflection;
using HarmonyLib;

namespace Ultrawide;

internal static class TranspilerChecks
{
    // Use only for required calls with matching static signatures. Keep labels and exception blocks.
    internal static IEnumerable<CodeInstruction> ReplaceCall(IEnumerable<CodeInstruction> instructions,
        MethodBase target, MethodInfo expected, MethodInfo replacement, Action<string> warn)
    {
        if (expected == null || replacement == null)
            throw new ArgumentException("Both call sites must resolve before patching.");
        int matches = 0;
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(expected))
            {
                instruction.operand = replacement;
                matches++;
            }
            else if (instruction.Calls(replacement))
                matches++; // Another pass already made the requested change.
            yield return instruction;
        }

        if (matches != 0) yield break;
        try
        {
            warn($"No call to {expected.DeclaringType?.FullName}.{expected.Name} in " +
                 $"{target.DeclaringType?.FullName}.{target}. No instructions changed.");
        }
        catch (Exception) { /* Diagnostics must not prevent another patch from installing. */ }
    }
}
