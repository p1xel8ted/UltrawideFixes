namespace NineSols;

[Harmony]
public static class Patches
{
    private static readonly WriteOnce<Vector3> OriginalScale = new();
    private static readonly Dictionary<int, (CanvasScaler.ScreenMatchMode mode, float match)> OriginalScalerSettings = new();
    private static readonly List<CanvasScaler> Scalers = [];

    // On wide screens, sizes every canvas the mod has seen by screen height, so the UI stays its 16:9 size
    // instead of growing with the width. Otherwise puts back what the game had.
    internal static void UpdateScalers()
    {
        Scalers.RemoveAll(scaler => !scaler);

        foreach (var scaler in Scalers)
        {
            if (!OriginalScalerSettings.TryGetValue(scaler.GetInstanceID(), out var original))
            {
                original = (scaler.screenMatchMode, scaler.matchWidthOrHeight);
                OriginalScalerSettings.Add(scaler.GetInstanceID(), original);
            }

            if (Plugin.MainAspectRatio > Plugin.NativeAspectRatio)
            {
                scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
                scaler.matchWidthOrHeight = 1f;
            }
            else
            {
                scaler.screenMatchMode = original.mode;
                scaler.matchWidthOrHeight = original.match;
            }
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(CanvasScaler __instance)
    {
        // Leave mod tool windows (UnityExplorer and the like) alone.
        if (__instance.name.Contains("sinai")) return;
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;

        if (!Scalers.Contains(__instance))
        {
            Scalers.Add(__instance);
        }

        UpdateScalers();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(RCGUIPanel), nameof(RCGUIPanel.ShowInit))]
    public static void RCGUIPanel_Show(ref RCGUIPanel __instance)
    {
        if (__instance.name is "MenuUIPanel" or "SettingOptionPanel")
        {
            var bg = __instance.transform.Find("Background");
            if (bg)
            {
                bg.gameObject.SetActive(false);
            }
        }

        var bg2 = __instance.transform.Find("Backgound");
        if (bg2)
        {
            var rect = bg2.GetComponent<RectTransform>();
            rect.sizeDelta = rect.sizeDelta with { x = Plugin.MainHeight * 2f, y = Plugin.MainWidth * 2f };
        }

        var bgFade = __instance.transform.Find("BGFade");
        if (bgFade)
        {
            bgFade.transform.localScale = bgFade.localScale with { x = Plugin.PositiveScaleFactor };
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.Play))]
#if Steam
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.StepForward))]
#endif
    [HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.Prepare))]
    public static void VideoPlayer_Play(VideoPlayer __instance)
    {
        __instance.aspectRatio = VideoAspectRatio.FitVertically;
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(VersionText), nameof(VersionText.StartUnityAnalytics))]
    public static bool VersionText_StartUnityAnalytics()
    {
        return false;
    }


    [HarmonyPostfix]
    [HarmonyPatch(typeof(VersionText), nameof(VersionText.Start))]
    public static void VersionText_Start(VersionText __instance)
    {
        __instance.gameObject.SetActive(false);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIControlButton), nameof(UIControlButton.OnEnable))]
    public static void UIControlButton_OnEnable(UIControlButton __instance)
    {
        if (__instance.name is "MainMenuButton_Credit" or "MainMenuButton_Discord")
        {
            __instance.gameObject.SetActive(false);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIManager), nameof(UIManager.Start))]
    [HarmonyPatch(typeof(UIManager), nameof(UIManager.FadeInPlayerUI))]
    [HarmonyPatch(typeof(UIManager), nameof(UIManager.FadeOutPlayerUI))]
    public static void UIManager_Update(UIManager __instance)
    {
        if (__instance.PlayerUI)
        {
            HudLayout.Register(__instance.PlayerUI.transform);
            OriginalScale.Value = __instance.PlayerUI.transform.localScale;
            __instance.PlayerUI.transform.localScale = Plugin.SteamDeck ? new Vector3(0.009f, 0.009f, 0.009f) : OriginalScale.Value;
        }
    }


    [HarmonyPrefix]
    [HarmonyPatch(typeof(CullingManager), nameof(CullingManager.ExtentRect))]
    public static void CullingManager_ExtentRect(ref Rect target, ref float padding)
    {
        target = GetAdjustedRect(target);
        padding = 250;
    }

    private static Rect GetAdjustedRect(Rect baseRect)
    {
        // Only adjust width if the aspect ratio changes
        var adjustedRect = baseRect;

        // if (Mathf.Approximately(Plugin.MainAspectRatio, Plugin.NativeAspectRatio)) return adjustedRect;

        // Calculate the new width while keeping the height the same
        var newWidth = baseRect.height * Plugin.MainAspectRatio;
        var widthDifference = newWidth - baseRect.width;

        // Update the adjusted rect with the new width, keeping it centered
        adjustedRect.width = newWidth;
        adjustedRect.x -= widthDifference / 2; // Center the rect horizontally

        return adjustedRect;
    }


    [HarmonyPostfix]
    [HarmonyPatch(typeof(ResolutionSetting), nameof(ResolutionSetting.IsValidResolution), typeof(int), typeof(int), typeof(int), typeof(int))]
    [HarmonyPatch(typeof(ResolutionSetting), nameof(ResolutionSetting.IsValidResolution), typeof(Resolution))]
    public static void ResolutionSetting_IsValidResolution(ref bool __result)
    {
        __result = true;
    }

    /// <summary>
    /// Fills the in-game resolution list with every size the monitor supports.
    /// The game's own version only keeps 16:9 sizes that run at the monitor's top refresh rate,
    /// and changes the resolution if the current one isn't among them.
    /// </summary>
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ResolutionSetting), nameof(ResolutionSetting.InitImplement))]
    public static bool ResolutionSetting_InitImplement(ResolutionSetting __instance)
    {
        var sizes = new List<Resolution>();

        void Add(int width, int height, RefreshRate refreshRate)
        {
            // The game resets anything narrower than 1024.
            if (width < 1024) return;

            var index = sizes.FindIndex(r => r.width == width && r.height == height);
            if (index < 0)
            {
                sizes.Add(new Resolution { width = width, height = height, refreshRateRatio = refreshRate });
            }
            else if (refreshRate.value > sizes[index].refreshRateRatio.value)
            {
                sizes[index] = new Resolution { width = width, height = height, refreshRateRatio = refreshRate };
            }
        }

        foreach (var resolution in Screen.resolutions)
        {
            Add(resolution.width, resolution.height, resolution.refreshRateRatio);
        }

        // The desktop size and the current size (a custom window size, for example) aren't always reported.
        Add(Display.main.systemWidth, Display.main.systemHeight, Screen.currentResolution.refreshRateRatio);
        Add(Screen.width, Screen.height, Screen.currentResolution.refreshRateRatio);

        sizes.Sort((a, b) => a.width != b.width ? a.width.CompareTo(b.width) : a.height.CompareTo(b.height));

        __instance.list = sizes;
        __instance.CurrentIndex = Mathf.Max(0, sizes.FindIndex(r => r.width == Screen.width && r.height == Screen.height));
        return false;
    }

    /// <summary>
    /// The game switches resolution on every step through the list. With the full list that means a display
    /// change per step, so wait until the player stops on one.
    /// </summary>
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ResolutionSetting), nameof(ResolutionSetting.OnChanged))]
    public static bool ResolutionSetting_OnChanged(Resolution resolution)
    {
        Plugin.QueueResolution(resolution.width, resolution.height);
        return false;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ResolutionSetting), nameof(ResolutionSetting.CheckResolutionSetting))]
    public static void ResolutionSetting_CheckResolutionSetting()
    {
        Plugin.ApplyNativeResolutionOnce();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.GetProCameraSize))]
    public static void CameraManager_GetProCameraSize(ref Vector2 __result)
    {
        __result.x = __result.y * Plugin.MainAspectRatio;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraCore), nameof(CameraCore.Update))]
    public static void CameraCore_Update(CameraCore __instance)
    {
        if (Plugin.MainAspectRatio <= Plugin.NativeAspectRatio) return;

        var mainCam = __instance.theRealSceneCamera;
        if (mainCam == null) return;

        foreach (var cam in __instance.LightMaskCameras)
        {
            if (cam == null) continue;
            cam.projectionMatrix = mainCam.projectionMatrix;

            var rt = cam.targetTexture;
            if (rt != null)
            {
                cam.pixelRect = new Rect(0, 0, rt.width, rt.height);
            }
        }
    }

    // The darkness in dark areas comes from a 16:9 sprite fixed to the scene camera, so it stops short of the
    // sides on wider screens. Depending on the setting it is either widened, or swapped for a copy with black sides.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraCore), nameof(CameraCore.Awake))]
    public static void CameraCore_Awake(CameraCore __instance)
    {
        var mainCam = __instance.theRealSceneCamera;
        if (mainCam == null) return;

        foreach (Transform child in mainCam.transform)
        {
            var vignette = child.GetComponent<SpriteRenderer>();
            if (!vignette || !vignette.sprite) continue;

            Vignettes[vignette] = new VignetteState(vignette.sprite, child.localScale);
            ApplyVignette(vignette);
        }
    }

    private readonly struct VignetteState(Sprite sprite, Vector3 scale)
    {
        public readonly Sprite Sprite = sprite;
        public readonly Vector3 Scale = scale;
    }

    private const int WideSpriteHeight = 1024;
    private static readonly Dictionary<SpriteRenderer, VignetteState> Vignettes = new();
    private static readonly Dictionary<string, Sprite> WideSprites = new();

    // Re-applies the setting after it or the resolution changes.
    internal static void RefreshVignettes()
    {
        foreach (var vignette in Vignettes.Keys.ToList())
        {
            if (!vignette)
            {
                Vignettes.Remove(vignette);
                continue;
            }

            ApplyVignette(vignette);
        }
    }

    private static void ApplyVignette(SpriteRenderer vignette)
    {
        var original = Vignettes[vignette];
        vignette.sprite = original.Sprite;
        vignette.transform.localScale = original.Scale;

        if (Plugin.MainAspectRatio <= Plugin.NativeAspectRatio) return;

        if (Plugin.StretchDarkAreas)
        {
            vignette.transform.localScale = original.Scale with { x = original.Scale.x * Plugin.PositiveScaleFactor };
        }
        else
        {
            vignette.sprite = GetWideSprite(original.Sprite);
        }
    }

    private static Sprite GetWideSprite(Sprite original)
    {
        var key = $"{original.GetInstanceID()}_{Plugin.MainWidth}x{Plugin.MainHeight}";
        if (WideSprites.TryGetValue(key, out var cached) && cached) return cached;

        // Sized so the middle part ends up exactly as big on screen as the original.
        var middleWidth = Mathf.RoundToInt(WideSpriteHeight * original.rect.width / original.rect.height);
        var fullWidth = Mathf.CeilToInt(middleWidth * Plugin.PositiveScaleFactor);
        var left = (fullWidth - middleWidth) / 2;

        var wide = new Texture2D(fullWidth, WideSpriteHeight, TextureFormat.RGBA32, false)
        {
            wrapMode = TextureWrapMode.Clamp
        };
        wide.SetPixels32(Enumerable.Repeat(new Color32(0, 0, 0, 255), fullWidth * WideSpriteHeight).ToArray());

        var rt = RenderTexture.GetTemporary(middleWidth, WideSpriteHeight, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        Graphics.Blit(original.texture, rt);
        var previous = RenderTexture.active;
        RenderTexture.active = rt;
        wide.ReadPixels(new Rect(0, 0, middleWidth, WideSpriteHeight), left, 0);
        wide.Apply();
        RenderTexture.active = previous;
        RenderTexture.ReleaseTemporary(rt);

        var pixelsPerUnit = WideSpriteHeight / original.bounds.size.y;
        var sprite = Sprite.Create(wide, new Rect(0, 0, fullWidth, WideSpriteHeight), new Vector2(0.5f, 0.5f), pixelsPerUnit, 0, SpriteMeshType.FullRect);
        sprite.name = original.name + "_wide";
        WideSprites[key] = sprite;
        return sprite;
    }
}
