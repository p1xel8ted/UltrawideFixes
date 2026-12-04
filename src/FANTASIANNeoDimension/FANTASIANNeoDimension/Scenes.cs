namespace FANTASIANNeoDimension;

// Each scene is a photo of a model, and the game frames a part of it. On a wide screen the game
// keeps that framing's width and trims the top and bottom. This widens the framing instead, as far
// as the photo goes, even past the model's edge. Any width still missing is trimmed as before.
[HarmonyPatch]
public static class Scenes
{
    private const float GameAspect = 16f / 9f;
    private const float PhotoAspect = 4f / 3f;

    // The scene cameras this applies to, and the part of the game that picks their shots.
    private static readonly Dictionary<IntPtr, FieldCameraSwitcher> Switchers = new();

    // Copy of the setting, since it is read every frame.
    internal static bool Enabled { get; set; }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(FieldCameraSwitcher), nameof(FieldCameraSwitcher.Initialize))]
    public static void FieldCameraSwitcher_Initialize(FieldCameraSwitcher __instance)
    {
        var clipper = __instance.cameraClipper;
        if (clipper == null) return;

        Switchers[clipper.Pointer] = __instance;

        // A new map's HUD has just been built.
        Patches.RefreshUi();
    }

    // The game works out the camera's view here. The framing is widened just for this and put back after.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraClipper), nameof(CameraClipper.FixProjectionMatrix))]
    public static void CameraClipper_FixProjectionMatrix_Prefix(CameraClipper __instance, out (bool Changed, float Size, Vector2 Offset, Vector2 Center) __state)
    {
        __state = default;
        if (!Enabled) return;
        if (!Switchers.TryGetValue(__instance.Pointer, out var switcher) || switcher == null) return;

        var camera = __instance.clipCamera;
        if (camera == null) return;

        var aspect = camera.aspect;
        if (aspect <= GameAspect + 0.01f) return;

        // A photo cut to the framing has nothing beside it to show.
        var shot = switcher.CurrentCameraImageInfo;
        if (shot != null && shot.useTrimedTexture)
        {
            return;
        }

        var size = __instance.useAreaSize;
        var offset = __instance.useAreaOffset;
        var center = __instance.clipCenter;
        var free = __instance.doNotClamp;
        var zoomed = free ? 1f / __instance.zoomRatio : Mathf.Clamp(1f / __instance.zoomRatio, 0.01f, 1f);
        var x = center.x;
        var y = center.y;

        // The game's own limit on how far the view slides sideways.
        if (!free)
        {
            var slideX = Mathf.Max(0f, (1f - zoomed) / 2f);
            x = Mathf.Clamp(x, 0.5f - slideX, 0.5f + slideX);
        }

        // How much photo there is on each side of the framing. Past the photo's edge there is
        // only its last column of pixels smeared outwards, so the widening stops there.
        var shown = size * zoomed;
        var middle = 0.5f + offset.x + (x - 0.5f) * size;
        var roomLeft = Mathf.Max(0f, middle - shown / 2f);
        var roomRight = Mathf.Max(0f, 1f - middle - shown / 2f);

        // The extra width wanted, shared between the two sides as evenly as the photo allows.
        var wanted = shown * (aspect / GameAspect - 1f);
        var left = Mathf.Min(roomLeft, Mathf.Max(wanted / 2f, wanted - roomRight));
        var right = Mathf.Min(roomRight, wanted - left);
        var grow = (shown + left + right) / shown;
        if (grow <= 1.001f)
        {
            return;
        }

        // Up and down, the taller view has to stay inside the photo too.
        if (!free)
        {
            var slideY = Mathf.Max(0f, (1f - grow * zoomed * PhotoAspect / aspect) / 2f);
            y = Mathf.Clamp(y, 0.5f - slideY, 0.5f + slideY);
        }

        __state = (true, size, offset, center);
        __instance.useAreaSize = size * grow;
        __instance.useAreaOffset = new Vector2(offset.x + (right - left) / 2f, offset.y);
        __instance.clipCenter = new Vector2((x - 0.5f) / grow + 0.5f, (y - 0.5f) / grow + 0.5f);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraClipper), nameof(CameraClipper.FixProjectionMatrix))]
    public static void CameraClipper_FixProjectionMatrix_Postfix(CameraClipper __instance, (bool Changed, float Size, Vector2 Offset, Vector2 Center) __state)
    {
        if (!__state.Changed) return;

        __instance.useAreaSize = __state.Size;
        __instance.useAreaOffset = __state.Offset;
        __instance.clipCenter = __state.Center;
    }
}
