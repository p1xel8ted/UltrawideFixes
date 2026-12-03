namespace NeverGrave;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;

    // The game's resolution option is a fixed list of six sizes. The monitor's own size is
    // offered as one more choice after them, unless it is already one of the six.
    private const int MonitorChoice = 6;
    private static readonly (int width, int height)[] GameSizes = [(1280, 720), (1280, 800), (1600, 900), (1920, 1080), (2560, 1440), (3840, 2160)];

    private static MvMng_Setting _settings;

#if DEBUG
    // Test runs can pretend the monitor is another size.
    internal static int TestWidth;
    internal static int TestHeight;

    private static int MonitorWidth => TestWidth > 0 ? TestWidth : Display.main.systemWidth;
    private static int MonitorHeight => TestHeight > 0 ? TestHeight : Display.main.systemHeight;
#else
    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;
#endif

    private static float ScreenAspect => (float)Screen.width / Screen.height;

    // Which of the game's choices is the monitor's size: one of its own six, or the extra one.
    private static int MonitorIndex()
    {
        for (var i = 0; i < GameSizes.Length; i++)
        {
            if (GameSizes[i].width == MonitorWidth && GameSizes[i].height == MonitorHeight) return i;
        }

        return MonitorChoice;
    }

    // The opening and ending are paintings made for 16:9: wider than that and the camera sees past
    // their edges. Those two scenes keep the game's own 16:9 picture and side bars.
    internal static bool InStoryScene { get; set; }

    // Every camera asks this each frame and is boxed to 16:9. On a wider screen it gets the whole screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvUtil), nameof(MvUtil.calcAspect_Cam))]
    public static void MvUtil_calcAspect_Cam(Camera cam)
    {
        if (!cam || ScreenAspect <= NativeAspect || InStoryScene) return;

        cam.rect = new Rect(0f, 0f, 1f, 1f);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvMng_Setting), nameof(MvMng_Setting.Awake))]
    public static void MvMng_Setting_Awake(MvMng_Setting __instance)
    {
        _settings = __instance;
    }

    // The game sets its frame rate limit and vsync every frame, so the fix's settings go in after it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvMng_Setting), nameof(MvMng_Setting.LateUpdate))]
    public static void MvMng_Setting_LateUpdate()
    {
        Plugin.ApplyFrameRate();
    }

    // When the extra choice is picked the game falls back to 1920x1080, which is swapped for the monitor's size here.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Screen), nameof(Screen.SetResolution), typeof(int), typeof(int), typeof(FullScreenMode), typeof(int))]
    public static void Screen_SetResolution(ref int width, ref int height)
    {
        var info = _settings ? _settings.InfoSetting : null;
        if (info == null || (int)info.Resolution < MonitorChoice) return;

        width = MonitorWidth;
        height = MonitorHeight;
    }

    // The settings menu steps through the six sizes and stops. One more step is added after the last.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MvUI_SettingSelect), nameof(MvUI_SettingSelect.refreshElem))]
    public static void MvUI_SettingSelect_refreshElem_Prefix(MvUI_SettingSelect.eSettingType type, out int __state)
    {
        var info = _settings ? _settings.InfoSetting : null;
        __state = type == MvUI_SettingSelect.eSettingType.Resolution && info != null ? (int)info.Resolution : -1;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvUI_SettingSelect), nameof(MvUI_SettingSelect.refreshElem))]
    public static void MvUI_SettingSelect_refreshElem_Postfix(MvUI_SettingSelect __instance, MvUI_SettingSelect.eSettingType type, int addNum, int __state)
    {
        if (type != MvUI_SettingSelect.eSettingType.Resolution || __state < 0 || MonitorIndex() != MonitorChoice) return;

        var info = _settings.InfoSetting;
        var last = GameSizes.Length - 1;
        if ((__state == last && addNum > 0) || (__state >= MonitorChoice && addNum >= 0))
        {
            info.Resolution = (eSetting_Resolution)MonitorChoice;
        }

        var onExtra = (int)info.Resolution >= MonitorChoice;
        if (onExtra && __instance._Txt_Elem_Resolution)
        {
            __instance._Txt_Elem_Resolution.text = $"{MonitorWidth} x {MonitorHeight}";
        }

        // The arrows either side show whether there is anything further in that direction.
        if ((onExtra || (int)info.Resolution == last) && __instance._Img_DecoR_Resolution)
        {
            __instance._Img_DecoR_Resolution.enabled = !onExtra;
        }

        if (onExtra && __instance._Img_DecoL_Resolution)
        {
            __instance._Img_DecoL_Resolution.enabled = true;
        }
    }

    // On its first run the game picks one of its own sizes. Once it has loaded its settings, switch
    // them to the monitor's size and have the game save that.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvMng_Save), nameof(MvMng_Save.Start))]
    public static void MvMng_Save_Start(MvMng_Save __instance)
    {
        if (Plugin.MonitorResolutionSet.Value) return;

        var info = _settings ? _settings.InfoSetting : null;
        if (info == null)
        {
            Plugin.Logger.LogWarning("First run: the game's settings were not found, resolution left alone.");
            return;
        }

        Plugin.MonitorResolutionSet.Value = true;
        info.Resolution = (eSetting_Resolution)MonitorIndex();
        _settings.refreshSetting();
        __instance.save_SaveDataSetting();
        Plugin.Logger.LogInfo($"First run: resolution set to {MonitorWidth}x{MonitorHeight}.");
    }

    // Backdrops the game sizes for 16:9: the controller prompt, the save menu's black, the fade and the pause menu.
    private static readonly string[] Backdrops = ["InfoCtrlRecommend/Img_Bg", "Menu_Save/Img_Black", "Fade/ImgFade", "MvUI_MenuBG/Img_Bg"];

    // The game lays its UI out 1080 units high whatever the screen.
    private const float UiHeight = 1080f;

    // Each canvas is checked for those backdrops as it comes up, and they are widened to reach the screen edges.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UnityEngine.UI.CanvasScaler), nameof(UnityEngine.UI.CanvasScaler.OnEnable))]
    public static void CanvasScaler_OnEnable(UnityEngine.UI.CanvasScaler __instance)
    {
        foreach (var path in Backdrops)
        {
            var backdrop = __instance.transform.Find(path);
            if (!backdrop) continue;

            // Wide enough to cross the whole screen from wherever it starts, with a little to spare.
            var box = backdrop.TryCast<RectTransform>();
            var width = box && box.rect.width > 1f ? box.rect.width : UiHeight * NativeAspect;
            var scale = backdrop.localScale;
            backdrop.localScale = new Vector3(Mathf.Max(1f, UiHeight * ScreenAspect / width * 1.05f), scale.y, scale.z);
        }

        // The pause menu's backdrop is also set off to one side.
        var menu = __instance.transform.Find("MvUI_MenuBG");
        if (menu && ScreenAspect > NativeAspect)
        {
            var position = menu.position;
            menu.position = new Vector3(0f, position.y, position.z);
        }
    }

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // Where the game put each HUD piece sideways, and where this fix last put it.
    private static readonly System.Collections.Generic.Dictionary<int, (float game, float ours)> HudPlaces = new();

    // UI Aspect: the game keeps the HUD's left and right groups at the edges of a 16:9 box in the
    // middle. They are moved out to the edges of the chosen shape; pieces in the middle stay put.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvHud), nameof(MvHud.lateMove))]
    public static void MvHud_lateMove(MvHud __instance)
    {
        var root = __instance.transform.Find("Canvas/Root");
        if (!root) return;

        var aspect = Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, AspectOf(Plugin.UiAspect.Value));
        var shift = Mathf.Max(0f, UiHeight * (aspect - NativeAspect) / 2f);
        for (var i = 0; i < root.childCount; i++)
        {
            var piece = root.GetChild(i).TryCast<RectTransform>();
            if (!piece) continue;

            var side = piece.anchorMin.x < 0.25f ? -1f : piece.anchorMin.x > 0.75f ? 1f : 0f;
            if (side == 0f) continue;

            var id = piece.GetInstanceID();
            var now = piece.anchoredPosition;
            if (!HudPlaces.TryGetValue(id, out var known) || !Mathf.Approximately(known.ours, now.x))
            {
                known = (now.x, now.x);
            }

            var wanted = known.game + side * shift;
            HudPlaces[id] = (known.game, wanted);
            if (!Mathf.Approximately(now.x, wanted))
            {
                piece.anchoredPosition = new Vector2(wanted, now.y);
            }
        }
    }

    // Item popups wait just off the 16:9 picture, where the black bars used to hide them.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(MvToast), nameof(MvToast.lateMove))]
    public static void MvToast_lateMove(MvToast __instance)
    {
        if (!__instance) return;

        var hidden = ScreenAspect > NativeAspect && __instance._ToastPhase == MvToast.eToastPhase.Hide;
        var toast = __instance.gameObject;
        if (toast.activeSelf == hidden)
        {
            toast.SetActive(!hidden);
        }
    }

    // The fades between rooms are sprites sized for 16:9.
    internal static void WidenFades()
    {
        if (ScreenAspect <= NativeAspect) return;

        foreach (var o in Resources.FindObjectsOfTypeAll(Il2CppType.Of<SpriteRenderer>()))
        {
            var sprite = o.TryCast<SpriteRenderer>();
            if (!sprite || sprite.name != "Spr_Fade") continue;

            var scale = sprite.transform.localScale;
            sprite.transform.localScale = new Vector3(100f, scale.y, scale.z);
        }
    }

    private const string SideBarsPath = "MvMng_Resident(Clone)/Canvas/MvImg_LatterBox";
    private static GameObject _sideBars;
    private static bool _sideBarsMissing;

    // The game draws black bars over everything outside 16:9. They come off on a wider screen.
    internal static void LateUpdate()
    {
        if (!_sideBars)
        {
            if (_sideBarsMissing || !_settings) return;

            _sideBars = GameObject.Find(SideBarsPath);
            if (!_sideBars)
            {
                // GameObject.Find only sees active objects, so only give up once the bars could be showing.
                if (Time.realtimeSinceStartup < 30f) return;

                _sideBarsMissing = true;
                Plugin.Logger.LogWarning("The game's side bars were not found, they may still cover the picture.");
                return;
            }
        }

        var wanted = ScreenAspect <= NativeAspect || InStoryScene;
        if (_sideBars.activeSelf != wanted)
        {
            _sideBars.SetActive(wanted);
        }
    }

    // The title screen holds on "Best played with a controller" for a couple of seconds and then fades.
    // Run its timers out so the game moves on to the menu by itself.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MvUI_Title), nameof(MvUI_Title.Update))]
    public static void MvUI_Title_Update(MvUI_Title __instance)
    {
        if (!Plugin.SkipIntro.Value || __instance._TitlePhase == MvUI_Title.eTitlePhase.Menu) return;

        __instance._WaitTimer = Mathf.Min(__instance._WaitTimer, 0.001f);
        __instance._FadeTimer = Mathf.Min(__instance._FadeTimer, 0.001f);

        // The game still switches the notice on for a frame, so it is also shrunk to nothing.
        var notice = __instance._Info_CtrlRecommend_OnlyPC;
        if (notice)
        {
            notice.transform.localScale = Vector3.zero;
        }
    }
}
