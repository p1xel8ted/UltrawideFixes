namespace xRESIST;

[HarmonyPatch]
internal static class Patches
{
    private const float BaseAspect = 16f / 9f;

    private static readonly List<Canvas> Canvases = [];
    private static readonly Dictionary<int, float> ScalerMatches = new();
    private static readonly Dictionary<int, (Vector2 Min, Vector2 Max)> RectOffsets = new();
    private static readonly Dictionary<int, (float X, float Dead, float Soft)> Framing = new();
    internal static readonly Dictionary<int, RectMask2D> Clips = new();
    internal static readonly Dictionary<int, bool> Maskables = new();

    private static int _screenWidth;
    private static int _screenHeight;
    private static bool _warnedResolutionList;

    private static bool Wide => ScreenAspect > BaseAspect + 0.01f;
    private static int ScreenHeight => _screenHeight > 0 ? _screenHeight : Screen.height;
    private static float ScreenAspect => _screenHeight > 0 ? _screenWidth / (float)_screenHeight : Screen.width / (float)Screen.height;

    // The game shrinks whatever resolution is picked down to 16:9. Passing 0 turns that off.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(SunsetVisitor.Core.GraphicsSettings), nameof(SunsetVisitor.Core.GraphicsSettings.Apply))]
    private static void GraphicsSettings_Apply(ref float forcedAspectRatio)
    {
        forcedAspectRatio = 0f;
    }

    // Runs with the new size every time the game applies its graphics settings.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MainRenderTargetManager), nameof(MainRenderTargetManager.Resize))]
    private static void MainRenderTargetManager_Resize(int width, int height)
    {
        if (width <= 0 || height <= 0) return;

        if (UseMonitorResolution(width, height)) return;

        _screenWidth = width;
        _screenHeight = height;
        Plugin.Logger.LogInfo($"Game resolution set to {width}x{height}");

        RefreshUi();
        RefreshCameras();
    }

    // The first time the fix runs, switch the game to the monitor's own resolution and save it.
    private static bool UseMonitorResolution(int width, int height)
    {
        if (Plugin.MonitorResolutionSet.Value) return false;
        Plugin.MonitorResolutionSet.Value = true;

        var monitorWidth = Display.main.systemWidth;
        var monitorHeight = Display.main.systemHeight;
        if (width == monitorWidth && height == monitorHeight) return false;

        var save = SaveController.s_instance;
        var device = save && save._saveData != null ? save._saveData.DeviceSave : null;
        if (device == null)
        {
            Plugin.Logger.LogWarning("Could not find the game's saved graphics settings, leaving the resolution alone.");
            return false;
        }

        var settings = device.GraphicsSettings;
        settings.Resolution.Width = monitorWidth;
        settings.Resolution.Height = monitorHeight;
        Plugin.Logger.LogInfo($"First run: switching from {width}x{height} to the monitor's {monitorWidth}x{monitorHeight}");
        SaveController.SetGraphicsSettings(settings);
        settings.Apply(0f);
        return true;
    }

    // The game's resolution list always offers the monitor's own size. It is added to the end,
    // and taken off again if the game already had it, so the game's own entries keep their places.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SunsetVisitor.Core.GraphicsUtils), nameof(SunsetVisitor.Core.GraphicsUtils.GetScreenResolutionsIgnoringRefreshRate))]
    private static void GraphicsUtils_GetScreenResolutions(Il2CppSystem.Collections.Generic.IList<Resolution> __result)
    {
        var list = __result?.TryCast<Il2CppSystem.Collections.Generic.List<Resolution>>();
        if (list == null)
        {
            if (!_warnedResolutionList) Plugin.Logger.LogWarning("The game's resolution list is not the kind expected, the monitor's size was not added.");
            _warnedResolutionList = true;
            return;
        }

        var width = Display.main.systemWidth;
        var height = Display.main.systemHeight;
        list.Add(new Resolution { width = width, height = height, refreshRateRatio = Screen.currentResolution.refreshRateRatio });
        for (var i = 0; i < list.Count - 1; i++)
        {
            if (list[i].width != width || list[i].height != height) continue;

            list.RemoveAt(list.Count - 1);
            return;
        }

        if (!_warnedResolutionList) Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
        _warnedResolutionList = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    private static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        FitCanvas(__instance.m_Canvas);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UICameraCanvas), nameof(UICameraCanvas.Start))]
    private static void UICameraCanvas_Start(UICameraCanvas __instance)
    {
        FitCanvas(__instance._canvas);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SystemUICameraCanvas), nameof(SystemUICameraCanvas.Start))]
    private static void SystemUICameraCanvas_Start(SystemUICameraCanvas __instance)
    {
        FitCanvas(__instance._canvas);
    }

    internal static void RefreshUi()
    {
        Canvases.RemoveAll(c => !c);
        foreach (var canvas in Canvases.ToArray())
        {
            FitCanvas(canvas);
        }
    }

    // The game lays its UI out from the left edge of a 16:9 frame. Keep the canvas the same height
    // as on a 16:9 screen and pull its contents into the middle. Backgrounds and fades still cover
    // the whole screen.
    private static void FitCanvas(Canvas canvas)
    {
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return;
        if (canvas.transform.root.name.StartsWith("UniverseLib")) return;

        if (!Canvases.Contains(canvas))
        {
            Canvases.Add(canvas);
        }

        var wide = Wide;
        var canvasHeight = ScreenHeight / Mathf.Max(canvas.scaleFactor, 0.01f);
        var scaler = canvas.gameObject.GetComponent(Il2CppType.Of<CanvasScaler>())?.TryCast<CanvasScaler>();
        if (scaler && scaler.uiScaleMode == CanvasScaler.ScaleMode.ScaleWithScreenSize)
        {
            var id = scaler.GetInstanceID();
            if (!ScalerMatches.TryGetValue(id, out var match))
            {
                match = scaler.matchWidthOrHeight;
                ScalerMatches[id] = match;
            }

            scaler.matchWidthOrHeight = wide ? 1f : match;
            canvasHeight = wide ? scaler.referenceResolution.y : scaler.referenceResolution.x / ScreenAspect;
        }

        var inset = Mathf.Max(0f, canvasHeight * (ScreenAspect - BaseAspect) / 2f);
        var root = canvas.transform;
        for (var i = 0; i < root.childCount; i++)
        {
            PullIn(root.GetChild(i).TryCast<RectTransform>(), inset);
        }
    }

    private static void PullIn(RectTransform rect, float inset)
    {
        // The video panel sizes its own picture.
        if (!rect || rect.name == "FullscreenVideoPanel") return;

        var original = OriginalOffsets(rect);
        if (IsStretched(rect))
        {
            if (IsBackground(rect))
            {
                SetOffsets(rect, original.Min.x, original.Max.x);
                LetFillScreen(rect, inset > 0f);
                return;
            }

            SetOffsets(rect, original.Min.x + inset, original.Max.x - inset);
            Clip(rect, inset > 0f);
            for (var i = 0; i < rect.childCount; i++)
            {
                PushOut(rect.GetChild(i).TryCast<RectTransform>(), inset);
            }

            return;
        }

        if (!Mathf.Approximately(rect.anchorMin.x, rect.anchorMax.x)) return;

        // Pinned to one side of the screen: move it in by the same amount.
        var shift = (0.5f - rect.anchorMin.x) * 2f * inset;
        SetOffsets(rect, original.Min.x + shift, original.Max.x + shift);
    }

    // Full-screen pictures inside a pulled-in group go back out to the screen edges.
    private static void PushOut(RectTransform rect, float inset)
    {
        if (!rect || !IsStretched(rect)) return;

        if (IsBackground(rect))
        {
            var original = OriginalOffsets(rect);
            SetOffsets(rect, original.Min.x - inset, original.Max.x + inset);
            LetFillScreen(rect, inset > 0f);
            return;
        }

        // A canvas inside a canvas is not cut off by its parent, so it needs its own.
        if (rect.GetComponent(Il2CppType.Of<Canvas>()))
        {
            Clip(rect, inset > 0f);
        }

        for (var i = 0; i < rect.childCount; i++)
        {
            PushOut(rect.GetChild(i).TryCast<RectTransform>(), inset);
        }
    }

    // The game parks things like the task notifications just off the side of a 16:9 screen.
    // Cutting each pulled-in group off at its edges keeps them hidden.
    private static void Clip(RectTransform rect, bool on)
    {
        var id = rect.GetInstanceID();
        if (!Clips.TryGetValue(id, out var mask) || !mask)
        {
            if (!on || rect.GetComponent(Il2CppType.Of<RectMask2D>())) return;

            mask = rect.gameObject.AddComponent(Il2CppType.Of<RectMask2D>()).TryCast<RectMask2D>();
            Clips[id] = mask;
        }

        mask.enabled = on;

        // The game turns clipping off on nearly all of its UI, so turn it on for what sits in here.
        foreach (var component in rect.GetComponentsInChildren(Il2CppType.Of<MaskableGraphic>(), true))
        {
            var graphic = component.TryCast<MaskableGraphic>();
            var graphicId = graphic.GetInstanceID();
            if (!Maskables.TryGetValue(graphicId, out var original))
            {
                original = graphic.maskable;
                Maskables[graphicId] = original;
            }

            var wanted = original || (on && !UnderGameMask(graphic.transform, rect));
            if (graphic.maskable == wanted) continue;

            graphic.maskable = wanted;
            graphic.RecalculateClipping();
        }
    }

    // Some things sit inside one of the game's own masks with clipping off on purpose (markers on
    // the compass bar). Turning it on would make that mask cut them, so those are left alone.
    private static bool UnderGameMask(Transform graphic, Transform group)
    {
        for (var t = graphic.parent; t && t != group; t = t.parent)
        {
            if (t.GetComponent(Il2CppType.Of<Mask>())) return true;

            var rectMask = t.GetComponent(Il2CppType.Of<RectMask2D>());
            if (rectMask && !Clips.ContainsKey(t.GetInstanceID())) return true;
        }

        return false;
    }

    // Backgrounds and fades are left out of the clipping so they still reach the screen edges.
    private static void LetFillScreen(RectTransform rect, bool fill)
    {
        foreach (var component in rect.GetComponentsInChildren(Il2CppType.Of<MaskableGraphic>(), true))
        {
            var graphic = component.TryCast<MaskableGraphic>();
            var id = graphic.GetInstanceID();
            if (!Maskables.TryGetValue(id, out var original))
            {
                original = graphic.maskable;
                Maskables[id] = original;
            }

            var wanted = !fill && original;
            if (graphic.maskable == wanted) continue;

            graphic.maskable = wanted;
            graphic.RecalculateClipping();
        }
    }

    private static (Vector2 Min, Vector2 Max) OriginalOffsets(RectTransform rect)
    {
        var id = rect.GetInstanceID();
        if (!RectOffsets.TryGetValue(id, out var original))
        {
            original = (rect.offsetMin, rect.offsetMax);
            RectOffsets[id] = original;
        }

        return original;
    }

    private static void SetOffsets(RectTransform rect, float left, float right)
    {
        rect.offsetMin = new Vector2(left, rect.offsetMin.y);
        rect.offsetMax = new Vector2(right, rect.offsetMax.y);
    }

    private static bool IsStretched(RectTransform rect)
    {
        return rect.anchorMin.x <= 0.001f && rect.anchorMax.x >= 0.999f;
    }

    // A picture that fills the canvas, with nothing inside it except more of the same.
    private static bool IsBackground(RectTransform rect)
    {
        return rect.GetComponent(Il2CppType.Of<Graphic>()) && AllStretched(rect);
    }

    private static bool AllStretched(RectTransform rect)
    {
        for (var i = 0; i < rect.childCount; i++)
        {
            var child = rect.GetChild(i).TryCast<RectTransform>();
            if (!child || !IsStretched(child) || !AllStretched(child)) return false;
        }

        return true;
    }

    // The game places subtitles, the dialogue wheel, waypoints and the reticle with
    // "position in the camera's view x canvas size". Hand it the size of the 16:9 area, and let it
    // see the view as a 16:9 one while it does that maths, so the results land inside that area.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(SunsetVisitor.Core.RootCanvas), "get_Size")]
    private static void RootCanvas_Size(ref Vector2 __result)
    {
        if (!Wide) return;
        __result = new Vector2(__result.y * BaseAspect, __result.y);
    }

    private static int _viewDepth;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(FloatingSubtitleFitController), nameof(FloatingSubtitleFitController.LateUpdate))]
    [HarmonyPatch(typeof(FloatingResponseMenuSwitcher), nameof(FloatingResponseMenuSwitcher.Setup))]
    [HarmonyPatch(typeof(FloatingResponseMenu), nameof(FloatingResponseMenu.Reposition))]
    [HarmonyPatch(typeof(WaypointPanel_V2), nameof(WaypointPanel_V2.LateUpdate))]
    [HarmonyPatch(typeof(ZipReticlePanel), nameof(ZipReticlePanel.Update))]
    private static void UseBaseView()
    {
        if (!Wide || _viewDepth++ > 0) return;

        var camera = MainCamera.Camera;
        if (camera)
        {
            camera.aspect = BaseAspect;
        }
    }

    // A finalizer runs even when the game's own code throws, so the camera is never left at 16:9.
    [HarmonyFinalizer]
    [HarmonyPatch(typeof(FloatingSubtitleFitController), nameof(FloatingSubtitleFitController.LateUpdate))]
    [HarmonyPatch(typeof(FloatingResponseMenuSwitcher), nameof(FloatingResponseMenuSwitcher.Setup))]
    [HarmonyPatch(typeof(FloatingResponseMenu), nameof(FloatingResponseMenu.Reposition))]
    [HarmonyPatch(typeof(WaypointPanel_V2), nameof(WaypointPanel_V2.LateUpdate))]
    [HarmonyPatch(typeof(ZipReticlePanel), nameof(ZipReticlePanel.Update))]
    private static void RestoreView()
    {
        if (_viewDepth == 0 || --_viewDepth > 0) return;

        var camera = MainCamera.Camera;
        if (camera)
        {
            camera.ResetAspect();
        }
    }

    // The splash plays a timeline and only then lets loading carry on. Tell it the splash is over
    // as soon as it exists; the game takes the splash down itself once loading is done.
    internal static void SkipSplash()
    {
        if (SunsetVisitor.Core.SplashScreen.s_splashFinished) return;

        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<SunsetVisitor.Core.SplashScreen>()))
        {
            var splash = o.TryCast<SunsetVisitor.Core.SplashScreen>();
            if (!splash || !splash.ContinueBoot) continue;

            splash.Signal_OnSplashFinished();
            HideSplash(splash);
            Plugin.Logger.LogInfo("Skipped the splash screen");
            return;
        }
    }

    // The logo stays on screen until loading is done. It lives in a scene of its own, so everything
    // drawn from that scene is switched off; the game unloads the scene itself afterwards.
    private static void HideSplash(SunsetVisitor.Core.SplashScreen splash)
    {
        var scene = SceneManager.GetSceneByName(splash.SplashScene);
        if (!scene.IsValid() || !scene.isLoaded)
        {
            Plugin.Logger.LogWarning($"The logo's scene '{splash.SplashScene}' is not loaded, the logo may show while the game loads.");
            return;
        }

        var hidden = 0;
        foreach (var root in scene.GetRootGameObjects())
        {
            foreach (var component in root.GetComponentsInChildren(Il2CppType.Of<Renderer>(), true))
            {
                component.TryCast<Renderer>().enabled = false;
                hidden++;
            }

            foreach (var component in root.GetComponentsInChildren(Il2CppType.Of<Canvas>(), true))
            {
                component.TryCast<Canvas>().enabled = false;
                hidden++;
            }
        }

        Plugin.Logger.LogInfo($"Logo scene '{scene.name}': {hidden} pieces switched off.");
    }

    // The controls screen waits for a button press or its longest time. Make that time run out at once.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ControlsSplash), nameof(ControlsSplash.Start))]
    private static void ControlsSplash_Start(ControlsSplash __instance)
    {
        __instance._minDurationTimer = 0.01f;
        __instance._maxDurationTimer = 0.01f;

        // Marked as already shown, so it never puts itself up and never blocks the controls.
        __instance._shown = true;
        Plugin.Logger.LogInfo("Controls screen skipped.");
    }

    // The game starts with every control blocked and lets go at the end of its start-up screens.
    // With those skipped nothing lets go, which left the game deaf to all input. Do it when the
    // main menu comes up, which is where the game itself would have by then.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainMenu), nameof(MainMenu.OnShown))]
    private static void MainMenu_OnShown()
    {
        var controls = ControlsManager.s_instance;
        if (!controls || !controls._blockAllControls) return;

        ControlsManager.UnblockAllControls();
        Plugin.Logger.LogInfo("Main menu came up with the controls still blocked, unblocked them.");
    }

    // Videos are 16:9 and the game stretches them over the whole screen. Show them at their own
    // shape with black either side.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(FullscreenVideoPanel), nameof(FullscreenVideoPanel.Show))]
    private static void FullscreenVideoPanel_Show(RenderTexture fullscreenVideoTexture)
    {
        var panel = FullscreenVideoPanel.s_instance;
        if (!panel || !panel._image || !fullscreenVideoTexture) return;

        var rect = panel._image.transform.TryCast<RectTransform>();
        var parent = rect.parent.TryCast<RectTransform>();
        if (!parent) return;

        var backdrop = parent.Find(VideoBackdrop);
        var videoAspect = fullscreenVideoTexture.width / (float)fullscreenVideoTexture.height;
        if (ScreenAspect <= videoAspect + 0.01f)
        {
            rect.anchorMin = Vector2.zero;
            rect.anchorMax = Vector2.one;
            rect.sizeDelta = Vector2.zero;
            rect.anchoredPosition = Vector2.zero;
            if (backdrop)
            {
                backdrop.gameObject.SetActive(false);
            }

            return;
        }

        var height = parent.rect.height;
        rect.anchorMin = new Vector2(0.5f, 0f);
        rect.anchorMax = new Vector2(0.5f, 1f);
        rect.sizeDelta = new Vector2(height * videoAspect, 0f);
        rect.anchoredPosition = Vector2.zero;

        if (!backdrop)
        {
            var go = new GameObject(VideoBackdrop);
            go.layer = rect.gameObject.layer;
            backdrop = go.AddComponent(Il2CppType.Of<RectTransform>()).TryCast<RectTransform>();
            backdrop.SetParent(parent, false);
            backdrop.SetAsFirstSibling();
            var image = go.AddComponent(Il2CppType.Of<Image>()).TryCast<Image>();
            image.color = Color.black;
            image.raycastTarget = false;
            image.maskable = false;
            image.RecalculateClipping();
        }

        var backdropRect = backdrop.TryCast<RectTransform>();
        backdropRect.anchorMin = new Vector2(0.5f, 0f);
        backdropRect.anchorMax = new Vector2(0.5f, 1f);
        backdropRect.sizeDelta = new Vector2(height * ScreenAspect + 4f, 0f);
        backdropRect.anchoredPosition = Vector2.zero;
        backdrop.gameObject.SetActive(true);
    }

    private const string VideoBackdrop = "Ultrawide Video Backdrop";

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CinemachineVirtualCamera), nameof(CinemachineVirtualCamera.OnEnable))]
    private static void CinemachineVirtualCamera_OnEnable(CinemachineVirtualCamera __instance)
    {
        foreach (var component in __instance.gameObject.GetComponentsInChildren(Il2CppType.Of<CinemachineComponentBase>(), true))
        {
            Reframe(component);
        }
    }

    // Cameras place their subject by a fraction of the screen's width, so on a wider screen the
    // subject ends up further from the middle. Shrinking the fraction puts it back.
    internal static void RefreshCameras()
    {
        foreach (var component in Resources.FindObjectsOfTypeAll(Il2CppType.Of<CinemachineComponentBase>()))
        {
            Reframe(component);
        }
    }

    private static void Reframe(UnityEngine.Object component)
    {
        var scale = Wide ? BaseAspect / ScreenAspect : 1f;
        var id = component.GetInstanceID();

        var composer = component.TryCast<CinemachineComposer>();
        if (composer)
        {
            if (!Framing.TryGetValue(id, out var original))
            {
                original = (composer.m_ScreenX, composer.m_DeadZoneWidth, composer.m_SoftZoneWidth);
                Framing[id] = original;
            }

            composer.m_ScreenX = 0.5f + (original.X - 0.5f) * scale;
            composer.m_DeadZoneWidth = original.Dead * scale;
            composer.m_SoftZoneWidth = original.Soft * scale;
            return;
        }

        var framing = component.TryCast<CinemachineFramingTransposer>();
        if (framing)
        {
            if (!Framing.TryGetValue(id, out var original))
            {
                original = (framing.m_ScreenX, framing.m_DeadZoneWidth, framing.m_SoftZoneWidth);
                Framing[id] = original;
            }

            framing.m_ScreenX = 0.5f + (original.X - 0.5f) * scale;
            framing.m_DeadZoneWidth = original.Dead * scale;
            framing.m_SoftZoneWidth = original.Soft * scale;
            return;
        }
    }
}
