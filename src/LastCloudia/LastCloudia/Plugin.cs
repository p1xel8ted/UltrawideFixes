namespace LastCloudia;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.lastcloudia.ultrawide";
    private const string PluginName = "Last Cloudia Ultra-Wide";
    private const string PluginVersion = "0.1.6";

    internal const float SuperWideAspectRatio = 32f / 9f;
    internal const float BaseAspectRatio = 16f / 9f;

    private const string Unlimited = "Unlimited";
    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];
    private static readonly int[] CommonRates = [30, 60, 75, 90, 100, 120, 144, 165, 180, 240, 360];
    private static readonly string[] CutsceneCameras = ["AdapsBgCamera", "AdapsDollsCamera", "AdapsEnvCamera"];

#if DEBUG
    // Test builds can run in a window of a set size: "size 3200x900" in the BepInEx folder's uw-autostart.txt.
    private static int _testWidth;
    private static int _testHeight;
    internal static int MainWidth => _testWidth > 0 ? _testWidth : Display.main.systemWidth;
    internal static int MainHeight => _testHeight > 0 ? _testHeight : Display.main.systemHeight;
    internal static FullScreenMode WindowMode => _testWidth > 0 ? FullScreenMode.Windowed : FullScreenModeConfig.Value;
#else
    internal static int MainWidth => Display.main.systemWidth;
    internal static int MainHeight => Display.main.systemHeight;
    internal static FullScreenMode WindowMode => FullScreenModeConfig.Value;
#endif
    internal static float NativeWidth => MainHeight * BaseAspectRatio;
    internal static float MainAspectRatio => (float)MainWidth / MainHeight;
    internal static float NegativeScaleFactor => BaseAspectRatio / MainAspectRatio;
    internal static float PositiveScaleFactor => MainAspectRatio / BaseAspectRatio;

    // Screen.resolutions throws under Unity 6 IL2CPP, so use the display's current refresh rate.
    internal static RefreshRate DisplayRefresh => Screen.currentResolution.refreshRateRatio;
    internal static int DisplayRefreshRounded => (int)Math.Round(DisplayRefresh.value);

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<FullScreenMode> FullScreenModeConfig { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    internal static ConfigEntry<int> CutsceneFieldOfView { get; private set; }
    internal static ConfigEntry<int> BattleFieldOfView { get; private set; }
    internal static ConfigEntry<HudLayout> HudLayoutOption { get; private set; }
    internal static ConfigEntry<MagicHudLayout> MagicHudLayoutOption { get; private set; }
    internal static ConfigEntry<SpecialSkillPlace> SpecialSkillOption { get; private set; }
    internal static ConfigEntry<SummonHud> SummonHudOption { get; private set; }
    internal static ConfigEntry<bool> UseNewMainMenu { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<RightClickMode> RightClickModeOption { get; private set; }
    internal static ConfigEntry<bool> UseESCBackup { get; private set; }
    internal static ConfigEntry<bool> SpeedIncrease { get; private set; }

    public override void Load()
    {
        Logger = Log;
#if DEBUG
        var testFlag = System.IO.Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        var size = System.Text.RegularExpressions.Regex.Match(System.IO.File.Exists(testFlag) ? System.IO.File.ReadAllText(testFlag) : "", "size ([0-9]+)x([0-9]+)");
        if (size.Success)
        {
            _testWidth = int.Parse(size.Groups[1].Value);
            _testHeight = int.Parse(size.Groups[2].Value);
            Log.LogInfo($"Test build: window held at {_testWidth}x{_testHeight}.");
        }
#endif

        // The game has no full screen option of its own, only a window it keeps close to 16:9.
        FullScreenModeConfig = Config.Bind("01. Display", "Full Screen Mode", FullScreenMode.FullScreenWindow, "How the game fills your monitor. It always runs at your monitor's own resolution.");
        FullScreenModeConfig.SettingChanged += (object _, EventArgs _) => UpdateDisplay();

        // Only aspects the screen can show are offered; wider ones would look the same as Auto.
        // Auto goes first so a saved value that no longer fits falls back to it.
        var uiAspects = new[] { "Auto" }.Concat(new[] { "16:9", "21:9", "32:9" }.Where(a => Patches.AspectOf(a) <= MainAspectRatio + 0.01f)).ToArray();
        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How far apart the battle HUD's edge pieces sit: the boss bar, the menu and auto buttons, the hit counter and the timers. Auto uses the whole screen. Pick 16:9 to bring them into the middle.", new AcceptableValueList<string>(uiAspects)));
        UiAspect.SettingChanged += (object _, EventArgs _) => Patches.RefreshHudAspect();

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing and gives the smoothest motion. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        VSync.SettingChanged += (object _, EventArgs _) => ApplyFrameRate();

        var rates = CommonRates.Append(DisplayRefreshRounded).Where(r => r <= DisplayRefreshRounded).Distinct().OrderByDescending(r => r).Select(r => r.ToString());
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off. The game itself is limited to 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (object _, EventArgs _) => ApplyFrameRate();

        CutsceneFieldOfView = Config.Bind("02. Camera", "Cutscene Field of View", 75, new ConfigDescription("How much of the scene the camera shows in cutscenes. The game's own is around 55.", new AcceptableValueRange<int>(0, 300)));
        BattleFieldOfView = Config.Bind("02. Camera", "Battle Field of View", 75, new ConfigDescription("How much of the scene the camera shows in battles. The game's own is around 55.", new AcceptableValueRange<int>(0, 300)));

        HudLayoutOption = Config.Bind("03. HUD", "HUD Layout", HudLayout.Mix, "Where the battle buttons sit. Default is the game's own layout.");
        HudLayoutOption.SettingChanged += (object _, EventArgs _) => Patches.MoveHud();
        MagicHudLayoutOption = Config.Bind("03. HUD", "Magic HUD Layout", MagicHudLayout.Normal, "Where the magic button sits in the new layouts.");
        MagicHudLayoutOption.SettingChanged += (object _, EventArgs _) => Patches.MoveHud();
        SpecialSkillOption = Config.Bind("03. HUD", "Special Skill Position", SpecialSkillPlace.BesideAttack, "Where the special skill button sits in the New layout. Far Right swaps it with the skill on the far right.");
        SpecialSkillOption.SettingChanged += (object _, EventArgs _) => Patches.MoveHud();
        SummonHudOption = Config.Bind("03. HUD", "HUD During Summon Videos", SummonHud.HideAll, "What is hidden while a summon video plays. Hide All leaves only the video. Hide Bottom Buttons keeps the enemy bar, hit counter and Auto button on screen. Show All hides nothing.");

        UseNewMainMenu = Config.Bind("04. Main Menu", "Use New Main Menu", true, "Use the partially AI generated main menu picture, which fills the screen at 21:9 and 32:9. Takes effect the next time the title screen loads.");

        SkipIntro = Config.Bind("05. General", "Skip Intro", true, "Skips the logo screen when the game starts.");
        RightClickModeOption = Config.Bind("05. General", "Right Click Mode", RightClickMode.Game, "What a right click does. Game presses the game's own back or home button, which is not on every screen. Native presses the Escape key.");
        UseESCBackup = Config.Bind("05. General", "Escape When No Back Button", true, "In Game mode, a right click presses the Escape key when the screen has no back or home button.");

        SpeedIncrease = Config.Bind("06. Potentially Dangerous Settings", "Speed Increase", false, "Speeds the game up 5x, 10x, 15x or 20x while you press 2, 3, 4 or 5. Press 1 to go back to normal. Use with caution.");

        ClassInjector.RegisterTypeInIl2Cpp<Hotkeys>();
        ClassInjector.RegisterTypeInIl2Cpp<BgMaskScaler>();
        ClassInjector.RegisterTypeInIl2Cpp<CameraEffectRootScaler>();
        ClassInjector.RegisterTypeInIl2Cpp<CutsceneCameraFieldOfViewEnforcer>();
        ClassInjector.RegisterTypeInIl2Cpp<BattleCameraFieldOfViewEnforcer>();
        AddComponent<Hotkeys>();

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        Log.LogInfo($"Plugin {PluginName} is loaded! Monitor {MainWidth}x{MainHeight}.");
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        UpdateDisplay();
        UpdateCameras();
        DisableShadowEffects();
        UpdateBgMasks();
    }

    private static void UpdateDisplay()
    {
        Screen.SetResolution(MainWidth, MainHeight, WindowMode, DisplayRefresh);
        ApplyFrameRate();
    }

    internal static void ApplyFrameRate()
    {
        var vsync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        var limit = vsync == 0 && int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
        Logger.LogInfo($"VSync count {QualitySettings.vSyncCount}, frame rate limit {Application.targetFrameRate}.");
    }

    private static List<T> FindAll<T>() where T : Object
    {
        var list = new List<T>();
        list.AddRange(Resources.FindObjectsOfTypeAll(Il2CppType.Of<T>()).Select(obj => obj.TryCast<T>()).Where(o => o));
        return list;
    }

    private static void AddOnce<T>(GameObject go) where T : Component
    {
        if (!go.GetComponent<T>())
        {
            go.AddComponent<T>();
        }
    }

    // The dark masks behind menus are sized for a phone screen, so they get scaled up to cover a wide one.
    private static void UpdateBgMasks()
    {
        foreach (var mesh in FindAll<MeshRenderer>().Where(mesh => mesh.name.Equals("BgMask", StringComparison.OrdinalIgnoreCase)))
        {
            if (mesh.gameObject)
            {
                AddOnce<BgMaskScaler>(mesh.gameObject);
            }
        }

        foreach (var mask in FindAll<UICanvasScalerSimulator>().Where(mask => mask.name.Equals("mask", StringComparison.OrdinalIgnoreCase)))
        {
            if (mask.gameObject)
            {
                AddOnce<BgMaskScaler>(mask.gameObject);
            }
        }
    }

    private static void DisableShadowEffects()
    {
        foreach (var rect in FindAll<RectTransform>().Where(rect => rect.name.Equals("shadow_effect")))
        {
            if (rect.gameObject)
            {
                rect.gameObject.SetActive(false);
            }
        }
    }

    private static void UpdateCameras()
    {
        foreach (var camera in FindAll<Camera>())
        {
            // The targeting camera is left alone.
            if (camera.name.Equals("TargetCamera")) continue;

            if (Patches.PathOf(camera.transform).Contains("CameraRoot/Shake"))
            {
                if (camera.gameObject)
                {
                    AddOnce<BattleCameraFieldOfViewEnforcer>(camera.gameObject);
                }

                camera.pixelRect = new Rect(0, 0, MainWidth, MainHeight);
            }

            if (!CutsceneCameras.Contains(camera.name)) continue;

            // Screen effects in cutscenes are drawn the size of a phone screen, so they get scaled up too.
            var cameraEffects = camera.transform.parent.FindChild("CameraEffectRoot");
            if (cameraEffects && cameraEffects.gameObject)
            {
                AddOnce<CameraEffectRootScaler>(cameraEffects.gameObject);
            }

            if (camera.gameObject)
            {
                AddOnce<CutsceneCameraFieldOfViewEnforcer>(camera.gameObject);
            }
        }
    }

    internal enum HudLayout
    {
        Default,
        New,
        Mix
    }

    internal enum RightClickMode
    {
        Native,
        Game
    }

    internal enum SpecialSkillPlace
    {
        BesideAttack,
        FarRight
    }

    internal enum SummonHud
    {
        HideAll,
        HideBottomButtons,
        ShowAll
    }

    internal enum MagicHudLayout
    {
        Overlap,
        Normal
    }
}
