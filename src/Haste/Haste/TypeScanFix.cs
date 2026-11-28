using System.Reflection.Emit;

namespace Haste;

// The game looks through every loaded assembly when a dialogue starts. With BepInEx loaded, the game's own
// MonoMod assemblies can't fully load (BepInEx brings an older MonoMod.Utils), so that scan throws and the
// dialogue never starts. Use the types that did load and skip the rest.
[Harmony]
public static class TypeScanFix
{
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(ReflectionUtility), nameof(ReflectionUtility.GetClassesThatDeriveFrom))]
    public static IEnumerable<CodeInstruction> ReflectionUtility_GetClassesThatDeriveFrom_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var getTypes = AccessTools.Method(typeof(Assembly), nameof(Assembly.GetTypes), Type.EmptyTypes);
        var safeGetTypes = AccessTools.Method(typeof(TypeScanFix), nameof(SafeGetTypes));
        var found = false;

        foreach (var instruction in instructions)
        {
            if (instruction.Calls(getTypes))
            {
                instruction.opcode = OpCodes.Call;
                instruction.operand = safeGetTypes;
                found = true;
            }

            yield return instruction;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("Couldn't find the assembly scan in ReflectionUtility.GetClassesThatDeriveFrom, dialogue may softlock");
        }
    }

    public static Type[] SafeGetTypes(Assembly assembly)
    {
        try
        {
            return assembly.GetTypes();
        }
        catch (ReflectionTypeLoadException e)
        {
            return e.Types.Where(t => t != null).ToArray();
        }
    }
}
