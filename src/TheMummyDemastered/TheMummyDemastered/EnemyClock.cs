using System.Linq;

namespace TheMummyDemastered;

// Most enemies move and count down their timers by a fixed amount each frame, written for 60
// frames a second. The game asks for 60 but its VSync overrides that, so on a 144 Hz monitor
// they ran well over twice as fast. Their updates are run 60 times a second here instead, and
// any frame time they read is one sixtieth of a second, so they keep the speed they were made for.
[HarmonyPatch]
[SuppressMessage("ReSharper", "InconsistentNaming")]
internal static class EnemyClock
{
    private const float Step = 1f / 60f;

    // Things outside the enemy classes that also step by a fixed amount each frame.
    private static readonly Type[] OtherFrameStepped = [typeof(SlaveSpear), typeof(GeroBeam), typeof(ShotParticle_Scale), typeof(Flash), typeof(JarGlass), typeof(MultiShooter), typeof(SpiderWeb), typeof(WaspSpawner), typeof(TitleScreen)];

    private static readonly Dictionary<int, float> Owed = [];
    private static int _depth;

    private static IEnumerable<Type> SteppedTypes()
    {
        return typeof(Enemy).Assembly.GetTypes()
            .Where(t => typeof(Enemy).IsAssignableFrom(t) || typeof(BossBase).IsAssignableFrom(t))
            .Concat(OtherFrameStepped)
            .Distinct();
    }

    private static MethodInfo DeclaredUpdate(Type type)
    {
        return type.GetMethod("Update", BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly, null, Type.EmptyTypes, null);
    }

    internal static float DeltaTime()
    {
        return _depth > 0 ? Step : Time.deltaTime;
    }

    [HarmonyTargetMethods]
    private static IEnumerable<MethodBase> UpdateMethods()
    {
        var methods = SteppedTypes().Select(DeclaredUpdate).Where(m => m != null).Cast<MethodBase>().ToList();
        Plugin.Log.LogInfo($"Enemy speed: {methods.Count} enemy and effect updates now run 60 times a second.");
        return methods;
    }

    [HarmonyPrefix]
    private static bool Update_Prefix(MonoBehaviour __instance, MethodBase __originalMethod, out bool __state)
    {
        __state = false;
        if (!Plugin.SteadyEnemySpeed.Value) return true;

        // Already inside a step, for example a base class's update.
        if (_depth > 0)
        {
            _depth++;
            __state = true;
            return true;
        }

        var id = __instance.GetInstanceID();
        Owed.TryGetValue(id, out var owed);
        owed += Time.deltaTime;
        if (owed < Step * 0.999f)
        {
            Owed[id] = owed;

            // Some bosses are driven by a coroutine that asks for a new state and checks a frame
            // later that it took. Switch state on every frame as the game would, or they get stuck.
            if (__instance is Entity entity)
            {
                entity.CheckStateChange();
            }

            return false;
        }

        // Catch up when the game runs below 60, but not without limit after a long stall.
        var steps = Mathf.Min((int)(owed / (Step * 0.999f)), 4);
        Owed[id] = steps == 4 ? 0f : Mathf.Max(0f, owed - steps * Step);

        _depth = 1;
        __state = true;
        try
        {
            for (var i = 1; i < steps; i++)
            {
                __originalMethod.Invoke(__instance, null);
            }
        }
        catch (Exception e)
        {
            Plugin.Log.LogWarning($"Enemy speed: an extra update of '{__instance.name}' failed: {e.InnerException?.Message ?? e.Message}");
        }

        return true;
    }

    [HarmonyFinalizer]
    private static void Update_Finalizer(bool __state)
    {
        if (__state)
        {
            _depth--;
        }
    }

    internal static void Reset()
    {
        Owed.Clear();
        _depth = 0;
    }

    // Frame time read by the enemies and the classes they are built on.
    [HarmonyPatch]
    private static class FrameTimeReads
    {
        private static readonly MethodInfo GetDeltaTime = AccessTools.PropertyGetter(typeof(Time), nameof(Time.deltaTime));

        [HarmonyTargetMethods]
        private static IEnumerable<MethodBase> Methods()
        {
            var types = new HashSet<Type>();
            foreach (var type in SteppedTypes())
            {
                for (var t = type; t != null && t.Assembly == typeof(Enemy).Assembly; t = t.BaseType)
                {
                    types.Add(t);
                }
            }

            var found = new List<MethodBase>();
            foreach (var type in types)
            {
                foreach (var method in type.GetMethods(BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly))
                {
                    if (method.IsAbstract || method.ContainsGenericParameters || method.GetMethodBody() == null) continue;

                    List<CodeInstruction> code;
                    try
                    {
                        code = PatchProcessor.GetOriginalInstructions(method);
                    }
                    catch
                    {
                        continue;
                    }

                    if (code.Any(c => c.Calls(GetDeltaTime)))
                    {
                        found.Add(method);
                    }
                }
            }

            return found;
        }

        [HarmonyTranspiler]
        private static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> instructions)
        {
            var ours = AccessTools.Method(typeof(EnemyClock), nameof(DeltaTime));
            foreach (var instruction in instructions)
            {
                if (instruction.Calls(GetDeltaTime))
                {
                    instruction.operand = ours;
                }

                yield return instruction;
            }
        }
    }
}
