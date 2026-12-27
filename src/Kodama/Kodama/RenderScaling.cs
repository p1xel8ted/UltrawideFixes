using System.Reflection.Emit;
using UnityEngine.Rendering.Universal;

namespace Kodama;

[HarmonyPatch]
internal static class RenderScaling
{
    private static readonly Dictionary<Camera, (float stock, float applied, int width, int height)> Last = new();

    internal static void Clear() => Last.Clear();

    private static void Apply(UniversalCameraData data, float stock, Camera camera)
    {
        data.renderScale = data.cameraType == CameraType.Game ? Plugin.RenderScale.Value / 100f : stock;
        if (!camera) return;
        var state = (stock, data.renderScale, data.pixelWidth, data.pixelHeight);
        if (Last.TryGetValue(camera, out var last) && last == state) return;
        Last[camera] = state;
        var reason = data.cameraType == CameraType.Game ? "configured scale" : "non-game camera keeps the original scale";
        Plugin.LogLine($"{camera.name} ({data.cameraType}) at {data.pixelWidth}x{data.pixelHeight} uses render scale {stock:P0} to {data.renderScale:P0} ({reason}).");
    }

    // Override the result after URP snaps values close to 100%, before it chooses the scaling filter.
    [HarmonyTranspiler, HarmonyPatch(typeof(UniversalRenderPipeline), nameof(UniversalRenderPipeline.InitializeStackedCameraData))]
    private static IEnumerable<CodeInstruction> SetScale(IEnumerable<CodeInstruction> instructions)
    {
        var field = AccessTools.Field(typeof(UniversalCameraData), nameof(UniversalCameraData.renderScale));
        var code = instructions.ToList();
        var writes = code.Where(i => i.StoresField(field)).ToList();
        Plugin.LogLine($"Found {writes.Count} URP render scale assignments. Applying {Plugin.RenderScale.Value}% only with one match.");
        if (writes.Count == 1)
        {
            // URP assigns data.camera later. Pass the base camera at the original store site.
            writes[0].opcode = OpCodes.Ldarg_0;
            writes[0].operand = null;
            code.Insert(code.IndexOf(writes[0]) + 1, new CodeInstruction(OpCodes.Call, AccessTools.Method(typeof(RenderScaling), nameof(Apply))));
        }
        return code;
    }
}
