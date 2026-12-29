namespace LittleGoodyTwoShoes;

[HarmonyPatch]
internal static class Layout
{
    private static readonly Dictionary<RectTransform, (float left, float right)> Anchors = new();
    private static RectTransform leftEdge, rightEdge;
    private static int width, height;

    private delegate void ScalePrefix(CanvasScaler scaler, out (CanvasScaler.ScreenMatchMode, float) state);

    internal static void CheckHooks(Ultrawide.HookChecks hooks)
    {
        hooks.Check(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), HarmonyPatchType.Prefix,
            (ScalePrefix)MatchHeight, "UI height scaling");
        hooks.Check(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize), HarmonyPatchType.Postfix,
            (Action<CanvasScaler, (CanvasScaler.ScreenMatchMode, float)>)RestoreScaler, "restoring UI scaling settings");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
    private static void MatchHeight(CanvasScaler __instance, out (CanvasScaler.ScreenMatchMode mode, float match) __state)
    {
        __state = (__instance.screenMatchMode, __instance.matchWidthOrHeight);
        var reference = __instance.referenceResolution;
        if (Screen.width * reference.y <= Screen.height * reference.x) return;
        __instance.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        __instance.matchWidthOrHeight = 1f;
    }

    [HarmonyPostfix, HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
    private static void RestoreScaler(CanvasScaler __instance, (CanvasScaler.ScreenMatchMode mode, float match) __state)
    {
        __instance.screenMatchMode = __state.mode;
        __instance.matchWidthOrHeight = __state.match;
    }

    internal static void Loaded(Scene scene, LoadSceneMode mode)
    {
        foreach (var key in Anchors.Keys.Where(t => !t).ToArray())
        {
            Anchors.Remove(key);
        }
        // The title illustration, story pictures and shop scenes are drawn for 16:9. Past their edges the camera
        // sees loose branches or nothing, so the sides show a blurred, darkened copy of the picture instead.
        if (scene.name == nameof(SceneEnum.TitleScreen) || scene.name.Contains("CG") || scene.name.StartsWith("Shop_"))
        {
            var canvas = new GameObject("Picture margins", typeof(Canvas), typeof(TitleSides)).GetComponent<Canvas>();
            SceneManager.MoveGameObjectToScene(canvas.gameObject, scene);
            canvas.renderMode = RenderMode.ScreenSpaceOverlay;
            canvas.sortingOrder = -10;
            leftEdge = Margin(canvas, "Left");
            rightEdge = Margin(canvas, "Right");
        }
        Refresh();
    }

    private static RectTransform Margin(Canvas canvas, string name)
    {
        var image = new GameObject(name, typeof(RectTransform), typeof(RawImage)).GetComponent<RawImage>();
        image.transform.SetParent(canvas.transform, false);
        image.texture = canvas.GetComponent<TitleSides>().Blurred;
        image.color = new Color(0.45f, 0.45f, 0.45f);
        image.raycastTarget = false;
        return image.rectTransform;
    }

    internal static void CheckSize()
    {
        if (width != Screen.width || height != Screen.height)
        {
            Refresh();
        }
    }

    internal static void Refresh()
    {
        width = Screen.width;
        height = Screen.height;
        if (width <= 0 || height <= 0) return;
        var aspect = width / (float)height;
        var ui = Mathf.Min(1, Plugin.Aspect(Plugin.UiAspect.Value) / aspect);
        var menu = Mathf.Min(1, Plugin.Native / aspect);
        if (leftEdge && rightEdge)
        {
            leftEdge.anchorMin = Vector2.zero;
            leftEdge.anchorMax = new Vector2((1 - menu) / 2, 1);
            rightEdge.anchorMin = new Vector2((1 + menu) / 2, 0);
            rightEdge.anchorMax = Vector2.one;
            leftEdge.offsetMin = leftEdge.offsetMax = rightEdge.offsetMin = rightEdge.offsetMax = Vector2.zero;

            // The blurred copy is the illustration stretched to the full screen width, cut to the screen height.
            var side = (1 - menu) / 2;
            var tall = menu;
            leftEdge.GetComponent<RawImage>().uvRect = new Rect(0, (1 - tall) / 2, side, tall);
            rightEdge.GetComponent<RawImage>().uvRect = new Rect(1 - side, (1 - tall) / 2, side, tall);
        }

        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>(true))
        {
            if (!canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) continue;
            var root = canvas.transform;
            switch (canvas.name)
            {
                case "DialogueWindow":
                    Fit(root.Find("Stage"), ui);
                    Fit(root.Find("Dialogue"), ui);
                    Fit(root.Find("ChoiceMenu"), ui);
                    break;
                case "BaseStatusHUD":
                case "TimeofDayHUD":
                case "ItemStatus":
                case "SuspicionHUD":
                case "SusUpdateHUD":
                    foreach (Transform child in root)
                    {
                        if (child.name != "Image") Fit(child, ui);
                    }
                    break;
                case "ToastManager":
                    // This group is scaled to 76%. A stretched anchor leaves the three
                    // waiting quest notifications visible inside the right edge.
                    var toastWidth = Mathf.Max(1920, aspect * 1080f);
                    var padding = toastWidth * (1f - ui) / 2;
                    foreach (Transform child in root)
                    {
                        if (child.name == "QuestGoalUpdate" && child is RectTransform group)
                        {
                            var right = (1 + ui) / 2;
                            group.anchorMin = new Vector2(right, 0);
                            group.anchorMax = new Vector2(right, 1);
                            group.sizeDelta = new Vector2(1920, 0);
                            group.anchoredPosition = new Vector2(226 - 960, 0);
                        }
                        else
                        {
                            Fit(child, ui);
                        }
                    }
                    if (!canvas.TryGetComponent<RectMask2D>(out var mask))
                    {
                        mask = canvas.gameObject.AddComponent<RectMask2D>();
                    }
                    mask.padding = new Vector4(padding, 0, padding, 0);
                    break;
                case "PauseMenu":
                    foreach (Transform page in root)
                    {
                        if (page.name != "HomeMenu")
                        {
                            Fit(page, menu);
                            continue;
                        }
                        foreach (Transform child in page)
                        {
                            if (child.name != "BGBlur") Fit(child, menu);
                        }
                        var frame = page.Find("Frame/Background");
                        if (frame)
                        {
                            frame.gameObject.SetActive(Plugin.PauseFrame.Value);
                        }
                        else
                        {
                            Plugin.Log.LogWarning("Pause menu frame was not found.");
                        }
                    }
                    break;
                case "ShopUI":
                    foreach (Transform child in root)
                    {
                        Fit(child, menu);
                    }
                    break;
                case "SceneFader":
                    if (root.Find("Fader") is RectTransform fade)
                    {
                        fade.sizeDelta = new Vector2(Mathf.Max(2800f, 1080f * aspect + 2f), fade.sizeDelta.y);
                    }
                    break;
            }
        }
        Plugin.Log.LogInfo($"Layout at {width}x{height}, UI width {Mathf.RoundToInt(ui * width)}.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(VideoPlayer), nameof(VideoPlayer.Play))]
    private static void FitMovie(VideoPlayer __instance)
    {
        if (__instance.renderMode == VideoRenderMode.CameraNearPlane || __instance.renderMode == VideoRenderMode.CameraFarPlane)
        {
            __instance.aspectRatio = VideoAspectRatio.FitInside;
        }
    }

    // Moving the anchors leaves the game's animated positions alone.
    private static void Fit(Transform child, float fraction)
    {
        if (child is not RectTransform rect) return;
        if (!Anchors.TryGetValue(rect, out var original))
        {
            original = (rect.anchorMin.x, rect.anchorMax.x);
            Anchors.Add(rect, original);
        }
        var inset = (1 - fraction) / 2;
        rect.anchorMin = new Vector2(inset + original.left * fraction, rect.anchorMin.y);
        rect.anchorMax = new Vector2(inset + original.right * fraction, rect.anchorMax.y);
    }
}

// Keeps a small, soft copy of the middle 16:9 of the screen for the side areas.
internal class TitleSides : MonoBehaviour
{
    internal RenderTexture Blurred;

    private void Awake()
    {
        Blurred = new RenderTexture(400, 224, 0) { filterMode = FilterMode.Bilinear };
    }

    private System.Collections.IEnumerator Start()
    {
        var end = new WaitForEndOfFrame();
        while (true)
        {
            yield return end;
            var full = RenderTexture.GetTemporary(Screen.width, Screen.height, 0);
            ScreenCapture.CaptureScreenshotIntoRenderTexture(full);
            var menu = Mathf.Min(1, Plugin.Native * Screen.height / Screen.width);
            var flip = SystemInfo.graphicsUVStartsAtTop;

            // Halving one step at a time averages every pixel, so the result stays steady while the picture moves.
            var w = Mathf.RoundToInt(Screen.width * menu / 2);
            var h = Screen.height / 2;
            var step = RenderTexture.GetTemporary(w, h, 0);
            Graphics.Blit(full, step, new Vector2(menu, flip ? -1 : 1), new Vector2((1 - menu) / 2, flip ? 1 : 0));
            RenderTexture.ReleaseTemporary(full);
            while (w > 50)
            {
                w /= 2;
                h /= 2;
                Resize(ref step, w, h);
            }

            // Doubling back up in steps softens the blocks a single big stretch would show.
            while (w * 2 < Blurred.width)
            {
                w *= 2;
                h *= 2;
                Resize(ref step, w, h);
            }
            Graphics.Blit(step, Blurred);
            RenderTexture.ReleaseTemporary(step);
        }
    }

    private static void Resize(ref RenderTexture texture, int w, int h)
    {
        var resized = RenderTexture.GetTemporary(w, h, 0);
        Graphics.Blit(texture, resized);
        RenderTexture.ReleaseTemporary(texture);
        texture = resized;
    }

    private void OnDestroy()
    {
        Blurred.Release();
    }
}
