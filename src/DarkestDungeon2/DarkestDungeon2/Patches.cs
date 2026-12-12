namespace DarkestDungeon2;

[HarmonyPatch]
public static class Patches
{
    // The game only knows 16:9 and 16:10. Anything else is given this unused value.
    private const ResolutionAspectRatio MonitorAspect = (ResolutionAspectRatio)3;
    private const float MaxPhysicsRate = 240f;
    private const int Unlimited = -1;

    private static readonly string[] HiddenButtons = ["PatchNotesButton", "MailingListButton", "FeedbackButton", "CreditsButton"];

#if DEBUG
    internal static int TestMonitorWidth;
    internal static int TestMonitorHeight;

    internal static int MonitorWidth => TestMonitorWidth > 0 ? TestMonitorWidth : Display.main.systemWidth;
    internal static int MonitorHeight => TestMonitorHeight > 0 ? TestMonitorHeight : Display.main.systemHeight;
#else
    internal static int MonitorWidth => Display.main.systemWidth;
    internal static int MonitorHeight => Display.main.systemHeight;
#endif

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    #region Resolution list

    // The resolution option lists the game's own built-in sizes, which are all 16:9 or 16:10.
    // The monitor's size goes on the end of that list, unless it is already there.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(RenderingManager), nameof(RenderingManager.DetermineCurrentScreenResolution))]
    public static void RenderingManager_DetermineCurrentScreenResolution(RenderingManager __instance)
    {
        var list = __instance.supportedScreenResolutions ? __instance.supportedScreenResolutions.screenResolutions : null;
        if (list == null) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        if (list.Any(r => r && r.width == width && r.height == height)) return;

        var resolution = ScriptableObject.CreateInstance<ScreenResolution>();
        resolution.width = width;
        resolution.height = height;
        resolution.aspectRatio = AspectFor(width, height);
        list.Add(resolution);
        Plugin.Log.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    private static ResolutionAspectRatio AspectFor(int width, int height)
    {
        var aspect = width / (float)height;
        if (Mathf.Abs(aspect - 16f / 9f) < 0.01f) return ResolutionAspectRatio.AR_16x9;
        if (Mathf.Abs(aspect - 1.6f) < 0.01f) return ResolutionAspectRatio.AR_16x10;
        return MonitorAspect;
    }

    // The dropdown only shows 16:9 and 16:10 sizes, so the monitor's own size is added after them.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenResolutionWidgetBhv), nameof(ScreenResolutionWidgetBhv.RefreshResolution))]
    public static void ScreenResolutionWidgetBhv_RefreshResolution(ScreenResolutionWidgetBhv __instance, FullScreenMode currentWindowMode)
    {
        __instance.AddResolutionsMatchingAspectRatio(MonitorAspect, currentWindowMode, Screen.resolutions);
        __instance.RefreshDropdownValue();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(ScreenResolutionWidgetBhv), nameof(ScreenResolutionWidgetBhv.DetermineLabel))]
    public static void ScreenResolutionWidgetBhv_DetermineLabel(ScreenResolution resolution, ref string __result)
    {
        if (resolution.aspectRatio != MonitorAspect) return;
        __result += string.Format(CultureInfo.InvariantCulture, " ({0:0.#} : 9)", resolution.width / (float)resolution.height * 9f);
    }

    // Outline thickness is set per resolution. A size the game doesn't know gets the 16:9 settings of the same height.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(RenderingManager), nameof(RenderingManager.ChangeOutlineFeatureResolution))]
    public static void RenderingManager_ChangeOutlineFeatureResolution(RenderingManager __instance)
    {
        var current = __instance.currentScreenResolution;
        if (!current || __instance.m_forwardRenderers == null) return;

        foreach (var renderer in __instance.m_forwardRenderers.Where(r => r))
        {
            foreach (var outline in renderer.rendererFeatures.OfType<OutlineFeature>())
            {
                var entries = outline.outlinePassSettingsPerResolution;
                if (entries == null || entries.Any(e => current.Equals(e.screenResolution))) continue;

                var source = entries.FirstOrDefault(e => e.screenResolution && e.screenResolution.height == current.height && e.screenResolution.aspectRatio == ResolutionAspectRatio.AR_16x9);
                if (source == null) continue;

                outline.outlinePassSettingsPerResolution = entries.Append(new OutlineFeature.OutlinePassSettingsPerResolution
                {
                    screenResolution = current,
                    outlinePassSettings = source.outlinePassSettings
                }).ToArray();
                Plugin.Log.LogInfo($"{renderer.name}: outlines at {current.width}x{current.height} use the {source.screenResolution.width}x{source.screenResolution.height} settings.");
            }
        }
    }

    #endregion

    #region First launch

    // Runs once on the first launch with the fix, after the game has checked its saved resolution.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RedHookSplashSceneBhv), nameof(RedHookSplashSceneBhv.DoMininumResolutionCheck))]
    public static void RedHookSplashSceneBhv_DoMininumResolutionCheck()
    {
        if (Plugin.FirstLaunchDone.Value) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        Screen.SetResolution(width, height, Screen.fullScreenMode);
        PlayerPrefs.SetInt("RHResolutionWidth", width);
        PlayerPrefs.SetInt("RHResolutionHeight", height);
        PlayerPrefs.Save();
        Plugin.FirstLaunchDone.Value = true;
        Plugin.Log.LogInfo($"First launch: resolution set to {width}x{height}.");
    }

    #endregion

    #region Intro

    private static bool _introSkipped;

    // The intro video is drawn to fill the width, which cuts off its top and bottom on a wide screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RedHookSplashSceneBhv), nameof(RedHookSplashSceneBhv.Awake))]
    public static void RedHookSplashSceneBhv_Awake(RedHookSplashSceneBhv __instance)
    {
        if (!__instance.m_VideoPlayer) return;
        __instance.m_VideoPlayer.aspectRatio = VideoAspectRatio.FitInside;
    }

    // Ends the intro video as soon as it starts, the same way the game moves on when it finishes.
    // The game keeps loading behind it either way.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RedHookSplashSceneBhv), nameof(RedHookSplashSceneBhv.Update))]
    public static void RedHookSplashSceneBhv_Update(RedHookSplashSceneBhv __instance)
    {
        if (_introSkipped || !Plugin.SkipIntro.Value) return;

        var video = __instance.m_VideoPlayer;
        if (!video || !video.isPlaying) return;

        _introSkipped = true;
        video.Stop();
        if (__instance.m_EventEmitter)
        {
            __instance.m_EventEmitter.Stop();
        }

        __instance.OnVideoEnd(video);
        Plugin.Log.LogInfo($"Skipped the intro video at {Time.realtimeSinceStartup:F1}s.");
    }

    // The logo card after the video.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(RedHookSplashSceneBhv), nameof(RedHookSplashSceneBhv.ShowPUACard))]
    public static void RedHookSplashSceneBhv_ShowPUACard(RedHookSplashSceneBhv __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        __instance.m_cardDisplayTime = 0f;
        __instance.m_fadeTime = 0f;
        __instance.m_postMovieWaitTime = 0f;
    }

    // The "press any key" message the main menu opens with on every launch. Marking it as already seen
    // makes the game go straight to the menu, the same way it does when you come back from a run.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MainMenuUiScreenBhv), nameof(MainMenuUiScreenBhv.OnGameModeEnterStart))]
    public static void MainMenuUiScreenBhv_OnGameModeEnterStart(GameModeType enteringGameMode)
    {
        if (!Plugin.SkipIntro.Value || enteringGameMode != GameModeType.MAIN_MENU) return;

        var state = SingletonMonoBehaviour<MainMenuUIStateBhv>.Instance;
        if (!state || state.ShowedDisclaimerThisSession) return;

        state.ShowedDisclaimerThisSession = true;
        Plugin.Log.LogInfo("Skipped the opening message on the main menu.");
    }

    #endregion

    #region Frame rate and stagecoach

    // With VSync off the game's frame rate list stops at 120. Adds Unlimited and the monitor's faster refresh rates to it.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MaxFPSDropdownBhv), nameof(MaxFPSDropdownBhv.RefreshDropdownContents))]
    public static void MaxFPSDropdownBhv_RefreshDropdownContents_Prefix(MaxFPSDropdownBhv __instance)
    {
        var choices = __instance.m_noVsyncTargetFPSOptions;
        if (choices == null || choices.Contains(Unlimited)) return;

        var fastest = choices.Count > 0 ? choices.Max() : 0;
        foreach (var rate in Screen.resolutions.Select(r => Mathf.RoundToInt((float)r.refreshRateRatio.value)).Where(r => r > fastest).Distinct().OrderBy(r => r))
        {
            choices.Insert(0, rate);
        }

        choices.Insert(0, Unlimited);
        Plugin.Log.LogInfo($"Frame rate choices with VSync off: {string.Join(", ", choices)}");
    }

    // Names the Unlimited choice, and shows it as picked when it is. The game only remembers picks above zero for this.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MaxFPSDropdownBhv), nameof(MaxFPSDropdownBhv.RefreshDropdownContents))]
    public static void MaxFPSDropdownBhv_RefreshDropdownContents_Postfix(MaxFPSDropdownBhv __instance, int vsyncCount)
    {
        if (vsyncCount > 0) return;

        var dropdown = __instance.Dropdown;
        var choices = __instance.m_noVsyncTargetFPSOptions;
        var unlimited = choices.IndexOf(Unlimited);
        if (unlimited >= 0 && unlimited < dropdown.options.Count)
        {
            dropdown.options[unlimited].text = "Unlimited";
        }

        var current = choices.IndexOf(Application.targetFrameRate);
        if (current >= 0 && current < dropdown.options.Count)
        {
            __instance.m_selectedIndex = current;
            dropdown.SetValueWithoutNotify(current);
        }

        dropdown.RefreshShownValue();
    }

    // The game ties its physics rate to the frame rate but never above 75 a second, and the stagecoach,
    // its horses and the driving camera all move in those steps, so they judder at higher frame rates.
    // Steps physics as often as frames are drawn instead, never less often than the game would.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(PlatformMgr), nameof(PlatformMgr.SetVSyncAndFrameRate))]
    public static void PlatformMgr_SetVSyncAndFrameRate(int vSyncCount, int targetFrameRate)
    {
        if (!UsePhysicsRate) return;

        var gameStep = Time.fixedDeltaTime;
        var refreshRate = (float)Screen.currentResolution.refreshRateRatio.value;
        var frameRate = vSyncCount > 0 ? refreshRate / vSyncCount : targetFrameRate > 0 ? targetFrameRate : refreshRate;
        if (gameStep <= 0f || frameRate <= 0f) return;

        var step = Mathf.Min(gameStep, 1f / Mathf.Min(frameRate, MaxPhysicsRate));
        if (Mathf.Approximately(gameStep, step)) return;

        Time.fixedDeltaTime = step;
        Plugin.Log.LogInfo($"Physics now runs {1f / step:F0} times a second (the game's own rate is {1f / gameStep:F0}).");
    }

    // Two ways of fixing the stagecoach: drawing it between physics steps (used), or running physics as often
    // as frames are drawn. Test runs can pick the second with "physics" in BepInEx\uw-autostart.txt.
    internal static bool UsePhysicsRate = false;

    // Turns on Unity's own in-between drawing for the coach, the wagon and what hangs off it, and adds the
    // part that does the same for the horses and the driving camera.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(StageCoachVehicleControlBhv), nameof(StageCoachVehicleControlBhv.Start))]
    [HarmonyPatch(typeof(StageCoachVehicleControlBhv), nameof(StageCoachVehicleControlBhv.OnStageCoachSkinLoaded))]
    public static void StageCoachVehicleControlBhv_Start(StageCoachVehicleControlBhv __instance)
    {
        if (UsePhysicsRate) return;

        var bodies = __instance.GetComponentsInChildren<Rigidbody>(true).ToList();
        if (__instance.m_coachGObj)
        {
            bodies.AddRange(__instance.m_coachGObj.GetComponentsInChildren<Rigidbody>(true));
        }

        foreach (var body in bodies.Distinct())
        {
            body.interpolation = RigidbodyInterpolation.Interpolate;
        }

        var smoother = __instance.GetComponent<StagecoachSmoother>();
        if (!smoother)
        {
            smoother = __instance.gameObject.AddComponent<StagecoachSmoother>();
            smoother.Coach = __instance;
        }

        Plugin.Log.LogInfo($"Stagecoach smoothing on: {bodies.Distinct().Count()} physics bodies, {__instance.m_HorseBhvs.Count} horses.");
    }

    // Patching the coach's physics step while the game starts up makes loading a save on the road fail
    // (the game stops on its loading screen). Patched once the main menu is up instead, it loads fine.
    private static bool _coachStepPatched;

    internal static void PatchCoachStep()
    {
        if (_coachStepPatched || UsePhysicsRate) return;
        _coachStepPatched = true;

        var step = AccessTools.Method(typeof(StageCoachVehicleControlBhv), nameof(StageCoachVehicleControlBhv.FixedUpdate));
        Plugin.Harmony.Patch(step,
            prefix: new HarmonyMethod(typeof(Patches), nameof(StageCoachVehicleControlBhv_FixedUpdate_Prefix)),
            postfix: new HarmonyMethod(typeof(Patches), nameof(StageCoachVehicleControlBhv_FixedUpdate_Postfix)),
            transpiler: new HarmonyMethod(typeof(Patches), nameof(StageCoachVehicleControlBhv_FixedUpdate_Transpiler)));
    }

    public static void StageCoachVehicleControlBhv_FixedUpdate_Prefix(StageCoachVehicleControlBhv __instance)
    {
        var smoother = __instance.GetComponent<StagecoachSmoother>();
        if (smoother)
        {
            smoother.BeforeStep();
        }
    }

    public static void StageCoachVehicleControlBhv_FixedUpdate_Postfix(StageCoachVehicleControlBhv __instance)
    {
        var smoother = __instance.GetComponent<StagecoachSmoother>();
        if (smoother)
        {
            smoother.AfterStep();
        }
    }

    // With in-between drawing on, the coach's on-screen position lags its physics position. The game's step
    // starts from the on-screen one, so it is pointed at the physics one instead.
    public static IEnumerable<CodeInstruction> StageCoachVehicleControlBhv_FixedUpdate_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var swaps = new Dictionary<MethodInfo, MethodInfo>
        {
            [AccessTools.PropertyGetter(typeof(Transform), nameof(Transform.position))] = AccessTools.Method(typeof(Patches), nameof(PhysicsPosition)),
            [AccessTools.PropertyGetter(typeof(Transform), nameof(Transform.rotation))] = AccessTools.Method(typeof(Patches), nameof(PhysicsRotation)),
            [AccessTools.PropertyGetter(typeof(Transform), nameof(Transform.forward))] = AccessTools.Method(typeof(Patches), nameof(PhysicsForward))
        };

        var swapped = 0;
        foreach (var instruction in instructions)
        {
            if (instruction.operand is MethodInfo method && swaps.TryGetValue(method, out var replacement))
            {
                instruction.opcode = OpCodes.Call;
                instruction.operand = replacement;
                swapped++;
            }

            yield return instruction;
        }

        Plugin.Log.LogInfo($"Stagecoach step reads the physics position in {swapped} places.");
    }

    private static bool TryGetSmoothedBody(Transform transform, out Rigidbody body)
    {
        return transform.TryGetComponent(out body) && body.interpolation != RigidbodyInterpolation.None;
    }

    public static Vector3 PhysicsPosition(Transform transform)
    {
        return TryGetSmoothedBody(transform, out var body) ? body.position : transform.position;
    }

    public static Quaternion PhysicsRotation(Transform transform)
    {
        return TryGetSmoothedBody(transform, out var body) ? body.rotation : transform.rotation;
    }

    public static Vector3 PhysicsForward(Transform transform)
    {
        return PhysicsRotation(transform) * Vector3.forward;
    }

    #endregion

    #region Canvas scaling and UI Aspect

    private sealed class CanvasLayout
    {
        public (int Width, int Height, float Scale, string Aspect, int Children) Key;
        public Dictionary<RectTransform, Vector2> GameAnchors = new();
    }

    private static readonly Dictionary<int, float> GameMatchValues = new();
    private static readonly Dictionary<CanvasScaler, CanvasLayout> Layouts = new();

    // A few canvases are sized partly by screen width, so on a wide screen they grow and run off the top and bottom.
    // Wider than the canvas was made for, they are sized by height instead.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.Handle))]
    public static void CanvasScaler_Handle_Prefix(CanvasScaler __instance)
    {
        if (__instance.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize || __instance.screenMatchMode != CanvasScaler.ScreenMatchMode.MatchWidthOrHeight) return;

        var id = __instance.GetInstanceID();
        if (!GameMatchValues.TryGetValue(id, out var gameMatch))
        {
            gameMatch = __instance.matchWidthOrHeight;
            GameMatchValues.Add(id, gameMatch);
        }

        var reference = __instance.referenceResolution;
        var wide = Screen.width / (float)Screen.height > reference.x / reference.y + 0.01f;
        __instance.matchWidthOrHeight = wide ? 1f : gameMatch;
    }

    // UI Aspect: moves the anchors of HUD groups that sit at the left and right edges in towards the middle.
    // Anchors rather than positions, because the game's menu animations set the positions every frame.
    // Full-screen pictures stay full width, and anything the game places itself is left alone.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.Handle))]
    public static void CanvasScaler_Handle_Postfix(CanvasScaler __instance)
    {
        var canvas = __instance.m_Canvas;
        if (!canvas || !canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) return;

        var aspect = Plugin.UiAspect.Value;
        var known = Layouts.TryGetValue(__instance, out var layout);
        if (!known && aspect == "Auto") return;

        var key = (Screen.width, Screen.height, canvas.scaleFactor, aspect, __instance.transform.childCount);
        if (known && layout.Key == key) return;

        layout ??= new CanvasLayout();

        // Put back the game's anchors first, so the search below sees them as the game made them.
        foreach (var pair in layout.GameAnchors.Where(p => p.Key))
        {
            pair.Key.anchorMin = new Vector2(pair.Value.x, pair.Key.anchorMin.y);
            pair.Key.anchorMax = new Vector2(pair.Value.y, pair.Key.anchorMax.y);
        }

        layout.GameAnchors.Clear();
        layout.Key = key;

        var inset = 0f;
        if (aspect != "Auto" && canvas.scaleFactor > 0f)
        {
            var width = Screen.width / canvas.scaleFactor;
            var height = Screen.height / canvas.scaleFactor;
            inset = Mathf.Max(0f, (width - height * AspectOf(aspect)) / 2f);
        }

        var moved = new List<(RectTransform Rect, float Side)>();
        if (inset > 0f)
        {
            FindEdgeGroups((RectTransform)__instance.transform, 0, moved);
        }

        foreach (var (rect, side) in moved)
        {
            var parentWidth = ((RectTransform)rect.parent).rect.width;
            if (parentWidth <= 0f) continue;

            var shift = side * inset / parentWidth;
            layout.GameAnchors[rect] = new Vector2(rect.anchorMin.x, rect.anchorMax.x);
            rect.anchorMin = new Vector2(rect.anchorMin.x + shift, rect.anchorMin.y);
            rect.anchorMax = new Vector2(rect.anchorMax.x + shift, rect.anchorMax.y);
        }

        if (layout.GameAnchors.Count == 0)
        {
            Layouts.Remove(__instance);
            return;
        }

        Layouts[__instance] = layout;
#if DEBUG
        Plugin.Log.LogInfo($"UI Aspect {aspect} on {__instance.name}: moved in by {inset:F0}: {string.Join(", ", layout.GameAnchors.Keys.Select(r => r.name))}");
#endif
    }

    private static void FindEdgeGroups(RectTransform parent, int depth, List<(RectTransform Rect, float Side)> moved)
    {
        foreach (Transform child in parent)
        {
            if (child is not RectTransform rect) continue;

            // Full-width layers: look inside plain containers, leave pictures and pooled markers as they are.
            if (rect.anchorMin.x <= 0.01f && rect.anchorMax.x >= 0.99f)
            {
                var picture = rect.GetComponent<Graphic>();
                var visible = picture && picture.enabled && picture.color.a > 0.01f;
                if (depth < 4 && !visible && !HasBehaviour(rect, "Pool"))
                {
                    FindEdgeGroups(rect, depth + 1, moved);
                }

                continue;
            }

            if (rect.anchorMax.x - rect.anchorMin.x > 0.01f) continue;

            // Screen-sized blockers, separate canvases, and speech bubbles or markers placed over the world.
            if (rect.rect.width >= parent.rect.width * 0.5f || rect.GetComponent<Canvas>() || HasBehaviour(rect, "Bark") || HasBehaviour(rect, "Follow") || HasBehaviour(rect, "World")) continue;

            var side = rect.anchorMin.x < 0.49f ? 1f : rect.anchorMin.x > 0.51f ? -1f : 0f;
            if (side == 0f) continue;

            // Things the game places from the screen edge every frame (the torch over the coach) sit far from their edge.
            if (Mathf.Abs(rect.anchoredPosition.x) > rect.rect.width * 0.5f + 300f) continue;

            moved.Add((rect, side));
        }
    }
    private static bool HasBehaviour(Component target, string namePart)
    {
        return target.GetComponents<MonoBehaviour>().Any(m => m && m.GetType().Name.Contains(namePart));
    }

    #endregion

    #region Menus

    // Hides the patch notes and mailing list buttons on the main menu.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MainMenuUiScreenBhv), nameof(MainMenuUiScreenBhv.Awake))]
    [HarmonyPatch(typeof(MainMenuUiScreenBhv), nameof(MainMenuUiScreenBhv.Show))]
    public static void MainMenuUiScreenBhv_Show(MainMenuUiScreenBhv __instance)
    {
        PatchCoachStep();

        foreach (var name in new[] { "PatchNotesButton", "MailingListButton" })
        {
            var button = __instance.transform.Find($"MainMenuUIScreen/UI/BottomLeftButtons/{name}");
            if (button)
            {
                button.gameObject.SetActive(false);
            }
        }
    }

    // The feedback and credits buttons, wherever they appear.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ButtonAudioBhv), nameof(ButtonAudioBhv.Awake))]
    public static void ButtonAudioBhv_Awake(ButtonAudioBhv __instance)
    {
        if (HiddenButtons.Contains(__instance.name))
        {
            __instance.gameObject.SetActive(false);
        }
    }

    // Keeps the rest screen's hero slots in a 16:9 area instead of spreading them across the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(RestWidgetBhv), nameof(RestWidgetBhv.OnEnable))]
    public static void RestWidgetBhv_OnEnable(RestWidgetBhv __instance)
    {
        var fitter = __instance.GetComponent<AspectRatioFitter>();
        if (!fitter)
        {
            fitter = __instance.gameObject.AddComponent<AspectRatioFitter>();
        }

        fitter.aspectMode = AspectRatioFitter.AspectMode.HeightControlsWidth;
        fitter.aspectRatio = 16f / 9f;
    }

    // The game over screen's dark vignette is a fixed 16:9 picture, leaving lighter bands at the sides.
    // Stretches it across the whole screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameOverScreenWidgetBhv), nameof(GameOverScreenWidgetBhv.OnScreenOpenStart))]
    public static void GameOverScreenWidgetBhv_OnScreenOpenStart(GameOverScreenWidgetBhv __instance)
    {
        foreach (var image in __instance.GetComponentsInChildren<Image>(true))
        {
            if (!image.sprite || !image.sprite.name.StartsWith("vignette")) continue;

            var screenWidth = ((RectTransform)image.canvas.rootCanvas.transform).rect.width;
            var rect = image.rectTransform;
            if (rect.rect.width >= screenWidth) continue;

            rect.SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal, screenWidth);
            Plugin.Log.LogInfo($"Widened the game over vignette {image.name} to {screenWidth:F0}.");
        }
    }

    #endregion
}
