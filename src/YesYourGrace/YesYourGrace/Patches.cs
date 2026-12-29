namespace YesYourGrace;

[HarmonyPatch]
internal static class Patches
{
    private static readonly HashSet<string> Scalers = new();

    [HarmonyPrefix]
    [HarmonyPatch(typeof(AC.SceneSettings), nameof(AC.SceneSettings.RunCutsceneOnStart))]
    internal static void SkipSplash(AC.SceneSettings __instance)
    {
        if (__instance.gameObject.scene.name != "MainMenu") return;
        var start = __instance.cutsceneOnStart;
        if (!start || !Plugin.SkipLogos.Value)
        {
            Plugin.Info("Leaving the main menu startup sequence unchanged.");
            return;
        }

        // The return-to-title branch goes straight to the action after the logos.
        foreach (var action in start.actions)
        {
            if (action is not AC.ActionRunActionList run || run.listSource != AC.ActionRunActionList.ListSource.InScene ||
                !run.actionList || run.actionList.name != "SplashScreens" || run.endAction != AC.ResultAction.Continue) continue;
            run.isEnabled = false;
            Plugin.Info("Skipped SplashScreens. The menu fade and cursor setup still run.");
            return;
        }
        Plugin.Warn("The menu startup sequence has no matching SplashScreens action. Playing it unchanged.");
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(AC.MainCamera), nameof(AC.MainCamera.OnAwake))]
    internal static void OpenView(AC.MainCamera __instance)
    {
        // Adventure Creator uses the same setting for the camera, mouse bounds and speech positions.
        var settings = AC.KickStarter.settingsManager;
        if (!settings) return;
        Plugin.Info($"{__instance.gameObject.scene.name} requested a forced aspect of {settings.wantedAspectRatio:F3} " +
                    $"({settings.forceAspectRatio}). Using the whole window for rendering and input.");
        settings.forceAspectRatio = false;
        AC.AdvGame.ClearGameViewCache();
        var camera = __instance.Camera;
        if (!camera || !camera.orthographic || camera.GetComponent<Backdrop>()) return;
        camera.gameObject.AddComponent<Backdrop>();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AC.MainCamera), nameof(AC.MainCamera.ApplyCameraData), typeof(AC.MainCamera.GameCameraData))]
    internal static void FitHeight(AC.MainCamera __instance, AC.MainCamera.GameCameraData cameraData)
    {
        if (!cameraData.isOrthographic) return;
        var backdrop = __instance.Camera.GetComponent<Backdrop>();
        if (backdrop)
        {
            backdrop.Fit(cameraData.orthographicSize);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AC.MainCamera.GameCameraData), MethodType.Constructor, typeof(AC.MainCamera))]
    internal static void PreserveZoom(AC.MainCamera mainCamera, AC.MainCamera.GameCameraData __instance)
    {
        // A blend starting without an attached camera takes its initial size from the output.
        var backdrop = mainCamera.Camera.GetComponent<Backdrop>();
        if (backdrop && __instance.isOrthographic)
        {
            __instance.orthographicSize = backdrop.OriginalSize;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AC.MainCamera), nameof(AC.MainCamera.IsPointInCamera))]
    internal static void CheckWorldPoint(AC.MainCamera __instance, Vector2 point, ref bool __result)
    {
        // Offstage props can have active hotspots. This check doesn't affect the UI raycaster.
        if (!__result || !__instance.Camera.orthographic) return;
        var backdrop = __instance.Camera.GetComponent<Backdrop>();
        if (backdrop)
        {
            __result = backdrop.Contains(point);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(AC.Menu), nameof(AC.Menu.LoadUnityUI))]
    internal static void LoadedMenu(AC.Menu __instance)
    {
        var canvas = __instance.RuntimeCanvas;
        if (!canvas) return;
        Layout.Apply(canvas);
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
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
        if (Scalers.Add(canvas.name))
        {
            Plugin.Info($"Scaling {canvas.name} by height at {size.x}x{size.y} using {reference.x}x{reference.y} units.");
        }
        __instance.SetScaleFactor(size.y / reference.y);
        __instance.SetReferencePixelsPerUnit(__instance.referencePixelsPerUnit);
        return false;
    }
}
