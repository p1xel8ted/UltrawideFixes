using System.Collections;
using System.Reflection.Emit;
using Pug.Conversion;
using Pug.UnityExtensions;
using Unity.Collections;
using Unity.Mathematics;
using Unity.NetCode;
using CoreKeeper.Helpers;
using Pug.RP;

namespace CoreKeeper.Patches;

[Harmony]
public static class Patches
{
    private static readonly Dictionary<int, CanvasScaler.ScreenMatchMode> OriginalScreenMatchModes = new();
    private static readonly List<CanvasScaler> CanvasScalers = [];

    private static void UpdateScalers()
    {
        foreach (var scaler in CanvasScalers.Where(scaler => scaler))
        {
            if (!OriginalScreenMatchModes.TryGetValue(scaler.GetInstanceID(), out var originalMode))
            {
                OriginalScreenMatchModes.Add(scaler.GetInstanceID(), scaler.screenMatchMode);
                originalMode = scaler.screenMatchMode;
            }

            scaler.screenMatchMode = Resolutions.CurrentAspect > Resolutions.NativeAspect ? CanvasScaler.ScreenMatchMode.Expand : originalMode;
        }
    }



    [HarmonyPostfix]
    [HarmonyPatch(typeof(PugCamera), nameof(PugCamera.OnEnable))]
    public static void PugCamera_OnEnable(PugCamera __instance)
    {
        __instance.m_maxOutputWidth = Plugin.MaxUiWidth;
        if (Plugin.MatchAspectRatio.Value)
        {
            __instance.SetPreferredOutputMode(OutputMode.MatchAspect);
        }
        else
        {
            __instance.SetPreferredOutputMode(OutputMode.Fixed);
            __instance.outputWidth = Plugin.CustomWidth;
        }
        
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(PugLight), nameof(PugLight.SnapDirectional))]
    public static void PugLight_SnapDirectional(PugLight __instance)
    {
        Plugin.WidenDirectionalLight(__instance);
    }

    // The world camera gets its own limits, set just before the game works out how much it shows.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.UpdateOrthographicSize))]
    public static void CameraManager_UpdateOrthographicSize(CameraManager __instance)
    {
        Plugin.ApplyGameCameraLimits(__instance.m_gamePugCamera);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.Awake))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.Start))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.Init))]
    public static void CameraManager_Start(CameraManager __instance)
    {
        __instance.cameraMovementStyle = CameraManager.CameraMovementStyle.Smooth;
    }

    // Skips the two studio logos shown after the loading bar.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LoadingScene), nameof(LoadingScene.ShowLogo))]
    public static bool LoadingScene_ShowLogo(ref IEnumerator __result)
    {
        __result = Enumerable.Empty<object>().GetEnumerator();
        return false;
    }

    // The server only sends creatures and objects that are near a 30 tile wide screen, however wide
    // the real one is, so on a wider screen they pop in at the sides. That code can't be patched, but
    // each object can carry its own extra distance, and that is set here when the game builds its prefabs.
    // The extra is the same on every screen, so a host on 16:9 still covers a friend on an ultrawide.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(SyncGhostToClientConverter), nameof(SyncGhostToClientConverter.Convert), typeof(GhostAuthoringComponent))]
    public static IEnumerable<CodeInstruction> SyncGhostToClientConverter_Convert_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var replacement = AccessTools.Method(typeof(Patches), nameof(AddWidenedSyncDistance));
        var found = false;
        foreach (var instruction in instructions)
        {
            if (instruction.operand is MethodInfo { Name: nameof(Converter.AddComponentData), IsGenericMethod: true } method
                && method.GetGenericArguments()[0] == typeof(OverrideClientSyncDistanceCD)
                && method.GetParameters().Length == 1)
            {
                found = true;
                yield return new CodeInstruction(OpCodes.Call, replacement).WithLabels(instruction.labels);
                continue;
            }

            yield return instruction;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("Could not find the sync distance in SyncGhostToClientConverter.Convert. Objects may pop in at the sides.");
        }
    }

    private static void AddWidenedSyncDistance(Converter converter, OverrideClientSyncDistanceCD data)
    {
        data.SyncAtDistanceToScreenEdge.x += Plugin.ExtraSideTiles;
        converter.AddComponentData(data);
    }

    // Most objects don't get their own distance at all and use the game's default. Give those one too.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SyncGhostToClientConverter), nameof(SyncGhostToClientConverter.Convert), typeof(GhostAuthoringComponent))]
    public static void SyncGhostToClientConverter_Convert(SyncGhostToClientConverter __instance)
    {
        if (__instance.ConversionManager.HasComponent<OverrideClientSyncDistanceCD>(__instance.PrimaryEntity)) return;

        // Zero distance and a half tile offset is what the game uses for objects without this.
        __instance.AddComponentData(new OverrideClientSyncDistanceCD
        {
            SyncAtDistanceToScreenEdge = new float2(Plugin.ExtraSideTiles, 0f),
            CenterOffsetFromPosition = new float2(0.5f, 0.5f)
        });
    }

    // Ground is only drawn within 20 tiles either side of the camera, which is where it pops in and out
    // on a wide screen. The game does that work in code that can't be patched, so when the screen is
    // wider than that, run the same work here instead, where the patch below can change the number.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SendClientSubMapToPugMapSystem), nameof(SendClientSubMapToPugMapSystem.GatherTileUpdates_Execute))]
    public static bool SendClientSubMapToPugMapSystem_GatherTileUpdates_Execute(
        SendClientSubMapToPugMapSystem __instance,
        NativeList<SendClientSubMapToPugMapSystem.LayerData> layerDataListLocal,
        NativeList<SendClientSubMapToPugMapSystem.TileUpdate> tileUpdatesLocal,
        float2 cameraPos,
        int2 subMapSize)
    {
        if (Plugin.GroundHalfTiles <= Plugin.DefaultGroundHalfTiles) return true;

        // The game's version runs in the background after the earlier steps. Here they have to be finished first.
        __instance.CheckedStateRef.Dependency.Complete();

        var job = new SendClientSubMapToPugMapSystem.GatherTileUpdates_Job
        {
            layerDataListLocal = layerDataListLocal,
            tileUpdatesLocal = tileUpdatesLocal,
            cameraPos = cameraPos,
            subMapSize = subMapSize
        };
        job.Execute();
        return false;
    }

    [HarmonyTranspiler]
    [HarmonyPatch(typeof(SendClientSubMapToPugMapSystem), nameof(SendClientSubMapToPugMapSystem.ComputeShouldBeViewedMemo))]
    public static IEnumerable<CodeInstruction> SendClientSubMapToPugMapSystem_ComputeShouldBeViewedMemo_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var getHalfTiles = AccessTools.PropertyGetter(typeof(Plugin), nameof(Plugin.GroundHalfTiles));
        var codes = instructions.ToList();
        var found = false;
        for (var i = 0; i < codes.Count - 1; i++)
        {
            // new int2(20, 16): the half width and half height of the drawn ground.
            if (!codes[i].LoadsConstant(Plugin.DefaultGroundHalfTiles) || !codes[i + 1].LoadsConstant(16)) continue;

            codes[i] = new CodeInstruction(OpCodes.Call, getHalfTiles).WithLabels(codes[i].labels);
            found = true;
            break;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("Could not find the ground draw distance in ComputeShouldBeViewedMemo. Ground may pop in at the sides.");
        }

        return codes;
    }

    // The game tells the server where the player is, and the server sends ground and objects around that
    // spot. The camera trails behind the player, so on a very wide screen the far edge runs out of ground.
    // Send where the camera really is instead.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(SendClientInputSystem), nameof(SendClientInputSystem.OnUpdate))]
    public static IEnumerable<CodeInstruction> SendClientInputSystem_OnUpdate_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var cameraPosition = AccessTools.Field(typeof(ClientInput), nameof(ClientInput.cameraPosition));
        var useRealCamera = AccessTools.Method(typeof(Patches), nameof(RealCameraPosition));
        var found = false;
        foreach (var instruction in instructions)
        {
            if (instruction.StoresField(cameraPosition))
            {
                found = true;
                yield return new CodeInstruction(OpCodes.Call, useRealCamera);
            }

            yield return instruction;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("Could not find the camera position in SendClientInputSystem.OnUpdate. Ground may pop in at the sides on very wide screens.");
        }
    }

    private static float2 RealCameraPosition(float2 original)
    {
        if (Plugin.GroundHalfTiles <= Plugin.DefaultGroundHalfTiles) return original;
        if (Manager.camera.currentCameraStyle != CameraManager.CameraControlStyle.FollowPlayer) return original;

        return Manager.camera.GetCameraCurrentPosition().ToFloat2();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        //unity explorer
        if (__instance.name.Contains("sinai")) return;
  
        CanvasScalers.Add(__instance);

        UpdateScalers();
    }
}