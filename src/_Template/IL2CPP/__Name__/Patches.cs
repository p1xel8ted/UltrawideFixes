namespace __Name__;

[HarmonyPatch]
public static class Patches
{
    internal static void CheckHooks(Ultrawide.HookChecks hooks) =>
        hooks.Check(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), HarmonyPatchType.Prefix,
            (Func<CanvasScaler, bool>)MatchHeight, "UI scaling");

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), new Type[] { })]
    public static bool MatchHeight(CanvasScaler __instance)
    {
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return true;
        var canvas = __instance.m_Canvas;
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return true;

        var size = new Vector2(Screen.width, Screen.height);
        var target = canvas.targetDisplay;
        if (target > 0 && target < Display.displays.Length)
        {
            var display = Display.displays[target];
            size = new Vector2(display.renderingWidth, display.renderingHeight);
        }

        var reference = __instance.referenceResolution;
        if (size.x <= 0f || size.y <= 0f || reference.x <= 0f || reference.y <= 0f) return true;
        if (size.x * reference.y <= size.y * reference.x) return true;

        if (canvas.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0 ||
            canvas.transform.root.name.StartsWith("UniverseLib", StringComparison.Ordinal)) return true;

        // Same scale as matchWidthOrHeight = 1f, without overwriting the game's settings.
        __instance.SetScaleFactor(size.y / reference.y);
        __instance.SetReferencePixelsPerUnit(__instance.referencePixelsPerUnit);
        return false;
    }
}
