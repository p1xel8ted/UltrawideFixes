#if DEBUG
namespace SonicSuperstars;

// Test runs only. BepInEx\uw-autostart.txt: "uiaspect 16:9" picks that UI Aspect for the run,
// "uiswap 21:9 50" changes to that UI Aspect 50 seconds in, "keepintro" leaves the logos and movie in,
// "areawidth 0.1" makes the camera box that switches area objects on that wide,
// "level 10100 16" picks that level in the level select 16 seconds in, "special SpecialStage1 30" and
// "bonus BonusGame1 30" pick those the same way.
[Harmony]
internal static class Diagnostics
{
    private static string _swapTo;
    private static float _swapAt;

    internal static float AreaWidth;

    internal static void ReadTestValues()
    {
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var text = File.ReadAllText(flag);
        var aspect = System.Text.RegularExpressions.Regex.Match(text, "(?m)^uiaspect ([0-9.:]+|Auto)");
        if (aspect.Success)
        {
            Plugin.UiAspect.Value = aspect.Groups[1].Value;
            Plugin.Logger.LogInfo($"Test run: UI Aspect set to {Plugin.UiAspect.Value}");
        }

        if (text.Contains("keepintro"))
        {
            Plugin.SkipIntro.Value = false;
            Plugin.Logger.LogInfo("Test run: intro left in");
        }

        var area = System.Text.RegularExpressions.Regex.Match(text, "(?m)^areawidth ([0-9.]+)");
        if (area.Success)
        {
            AreaWidth = float.Parse(area.Groups[1].Value, CultureInfo.InvariantCulture);
            Plugin.Logger.LogInfo($"Test run: area camera box forced to {AreaWidth} wide");
        }

        var level = System.Text.RegularExpressions.Regex.Match(text, "(?m)^level ([0-9]+) ([0-9]+)");
        if (level.Success)
        {
            _levelId = int.Parse(level.Groups[1].Value);
            _levelAt = int.Parse(level.Groups[2].Value);
        }

        var special = System.Text.RegularExpressions.Regex.Match(text, "(?m)^special (\\w+) ([0-9]+)");
        if (special.Success)
        {
            _specialName = special.Groups[1].Value;
            _specialAt = int.Parse(special.Groups[2].Value);
        }

        var bonus = System.Text.RegularExpressions.Regex.Match(text, "(?m)^bonus (\\w+) ([0-9]+)");
        if (bonus.Success)
        {
            _bonusName = bonus.Groups[1].Value;
            _bonusAt = int.Parse(bonus.Groups[2].Value);
        }

        var swap = System.Text.RegularExpressions.Regex.Match(text, "(?m)^uiswap ([0-9.:]+|Auto) ([0-9]+)");
        if (swap.Success)
        {
            _swapTo = swap.Groups[1].Value;
            _swapAt = int.Parse(swap.Groups[2].Value);
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SysDesktopManager), nameof(SysDesktopManager.GraphicsSettingSetup))]
    public static void SysDesktopManager_GraphicsSettingSetup(SysPlatformSaveOption option)
    {
        Plugin.Logger.LogInfo($"Test run: game applies its display options at {Time.realtimeSinceStartup:F1}s: resolution {option.UseResolution.x}x{option.UseResolution.y}, window {option.UseWindowSize.x}x{option.UseWindowSize.y}, mode {option.FullScreenMode}, display {option.UseDisplayIndex}; screen is {Screen.width}x{Screen.height} {Screen.fullScreenMode}");
    }

    [HarmonyPrefix]
    [HarmonyPatch(typeof(DesktopGraphicsSettings), nameof(DesktopGraphicsSettings.ChangeResolution))]
    public static void DesktopGraphicsSettings_ChangeResolution(int width, int height, DesktopGraphicsSettings.ScreenMode screenMode)
    {
        Plugin.Logger.LogInfo($"Test run: game sets {width}x{height} {screenMode} at {Time.realtimeSinceStartup:F1}s");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(SysSceneManager), nameof(SysSceneManager.Update))]
    public static void SysSceneManager_Update()
    {
        RunLevelSelect();
        if (_swapTo == null || Time.realtimeSinceStartup < _swapAt) return;

        Plugin.UiAspect.Value = _swapTo;
        Plugin.Logger.LogInfo($"Test run: UI Aspect changed to {_swapTo} while running");
        _swapTo = null;
    }

    // Level select for the config window (F5). Picking an entry loads it straight away.
    private const string NoLevel = "Pick a level";
    private const string NoStage = "Off";

    private static readonly string[] Levels =
    [
        NoLevel,
        "Bridge Island 1-1 [10100]",
        "Bridge Island 1-2 [10200]",
        "Speed Jungle 2-1 [20100]",
        "Speed Jungle 2-3 [20200]",
        "Speed Jungle 2-2 [20300]",
        "Sky Castle Zephyr 3-1 [30100]",
        "Pinball Carnival 4-1 [40100]",
        "Pinball Carnival 4-2 [40200]",
        "Water Ruins 5-1 [50100]",
        "Water Ruins 5-3 [50200]",
        "Water Ruins 5-2 [50300]",
        "Sandy Temple 6-1 [60100]",
        "Press Shop 7-1 [70100]",
        "Press Shop 7-2 [70200]",
        "Gold Rush Pavilion 8-1 [80100]",
        "Gold Rush Pavilion 8-3 [80200]",
        "Gold Rush Pavilion 8-2 [80300]",
        "Cyber Station 9-1 [90100]",
        "Jungle Spaceport 10-1 [100100]",
        "Jungle Spaceport 10-3 [100200]",
        "Jungle Spaceport 10-2 [100300]",
        "Jungle Spaceport 10-2 [100301]",
        "Egg Fortress 11-1 [110100]",
        "Egg Fortress 11-2 [110200]",
        "Different Dimension 12-1 [120100]",
        "Bridge Island boss (Zone01_Act1_Boss) [990113]",
        "Bridge Island boss (Zone01_Act2_Boss) [990114]",
        "Speed Jungle boss (Zone02_Act1_Boss) [990115]",
        "Speed Jungle boss (Zone02_ActSonic_Boss) [990116]",
        "Speed Jungle boss (Zone02_Act2_Boss) [990117]",
        "Sky Castle Zephyr boss (Zone03_Act1_Boss) [990119]",
        "Pinball Carnival boss (Zone04_Act1_Boss) [990120]",
        "Pinball Carnival boss (Zone04_Act2_Boss) [990121]",
        "Water Ruins boss (Zone05_Act1_Boss) [990122]",
        "Water Ruins boss (Zone05_ActAmy_Boss) [990123]",
        "Water Ruins boss (Zone05_Act2_Boss) [990124]",
        "Sandy Temple boss (Zone06_Act1_Boss) [990126]",
        "Press Shop boss (Zone07_Act1_Boss) [990127]",
        "Press Shop boss (Zone07_Act2_Boss) [990128]",
        "Gold Rush Pavilion boss (Zone08_Act1_Boss) [990129]",
        "Gold Rush Pavilion boss (Zone08_ActKnuckles_Boss) [990130]",
        "Gold Rush Pavilion boss (Zone08_Act2_Boss) [990131]",
        "Cyber Station boss (Zone09_Act1_Boss) [990133]",
        "Jungle Spaceport boss (Zone10_Act1_Boss) [990135]",
        "Jungle Spaceport boss (Zone10_ActTails_Boss) [990136]",
        "Jungle Spaceport boss (Zone10_Act2_Boss) [990137]",
        "Egg Fortress boss (Zone11_Act1_Boss) [990138]",
        "Different Dimension boss (Black Dragon) [990139]",
        "Egg Fortress boss (Zone11_Act2_Boss) [990140]",
        "WorldMap [990000]",
        "WorldMapTrip [990001]",
        "WorldMapBlackDragon [990002]",
        "NormalEnding [990011]",
        "TripEnding [990012]",
        "TrueEnding [990013]",
        "Prologue_Sonic_Tails [300001]",
        "Prologue_Knuckles [300002]",
        "Prologue_Amy [300003]",
        "Prologue_Trip [300004]",
        "SpecialStage_01 [400100]",
        "SpecialStage_02 [400200]",
        "SpecialStage_03 [400300]",
        "SpecialStage_04 [400400]",
        "SpecialStage_05 [400500]",
        "SpecialStage_06 [400600]",
        "SpecialStage_07 [400700]",
        "BonusStage_01 [500100]",
        "BonusStage_02 [500200]",
        "BonusStage_03 [500300]",
        "BonusStage_04 [500400]",
        "BonusStage_05 [500500]",
        "BonusStage_06 [500600]",
        "BonusStage_07 [500700]",
        "BonusStage_08 [500800]",
        "BonusStage_09 [500900]",
        "BonusStage_10 [501000]",
        "BonusStage_11 [501100]",
        "BonusStage_12 [501200]",
        "Zone01_ActFruits_a [600101]",
        "Zone01_ActFruits_b [600102]",
        "Zone01_ActFruits_c [600103]",
        "Zone04_ActFruits_a [600401]",
        "Zone04_ActFruits_b [600402]",
        "Zone04_ActFruits_c [600403]",
        "Zone07_ActFruits_a [600701]",
        "Zone07_ActFruits_b [600702]",
        "Zone07_ActFruits_c [600703]",
        "EmeraldTutorial_Bullet [700100]",
        "EmeraldTutorial_Avatar [700200]",
        "EmeraldTutorial_Ivy [700300]",
        "EmeraldTutorial_Time [700400]",
        "EmeraldTutorial_Water [700500]",
        "EmeraldTutorial_Extra [700600]",
        "EmeraldTutorial_Vision [700700]",
        "CharaSkill_Sonic [701000]",
        "CharaSkill_Tails [701001]",
        "CharaSkill_Knuckles [701002]",
        "CharaSkill_Amy [701003]",
        "CharaSkill_Trip [701004]"
    ];

    private static ConfigEntry<string> _level;
    private static ConfigEntry<string> _special;
    private static ConfigEntry<string> _bonus;
    private static int _levelAt;
    private static int _specialAt;
    private static int _bonusAt;

    internal static void AddLevelSelect(ConfigFile config)
    {
        _level = config.Bind("98. Testing", "Level Select", NoLevel, new ConfigDescription("Debug build only. Loads the picked level or boss with one player. Works from the title screen onwards.", new AcceptableValueList<string>(Levels)));
        _special = config.Bind("98. Testing", "Start Special Stage", NoStage, new ConfigDescription("Debug build only. Starts a special stage from inside the level you are in.", new AcceptableValueList<string>(new[] { NoStage }.Concat(Enum.GetNames(typeof(GameSceneController.EStartSpecialStageType)).Skip(1)).ToArray())));
        _bonus = config.Bind("98. Testing", "Start Bonus Stage", NoStage, new ConfigDescription("Debug build only. Starts a bonus stage from inside the level you are in.", new AcceptableValueList<string>(new[] { NoStage }.Concat(Enum.GetNames(typeof(GameSceneController.EStartBonusGameType)).Skip(1)).ToArray())));
        _level.Value = NoLevel;
        _special.Value = NoStage;
        _bonus.Value = NoStage;
    }

    private static void StartLevel(int id)
    {
        DB_StageSelectInfo.Param stage = null;
        foreach (var entry in DataBaseSingleton<DB_StageSelectInfo>.Instance.m_list)
        {
            if (entry.ID == id) stage = entry;
        }

        if (stage == null)
        {
            Plugin.Logger.LogWarning($"Level select: the game has no level {id}");
            return;
        }

        var passing = new GameScenePassing
        {
            ID = id,
            MaxPlayers = 1,
            SelectMode = GameScenePassing.ESelectMode.DbgStageSelect,
            SceneName = stage.StageName
        };
        GameSceneControllerBase.SetTransitionBeforeSetting();
        SysSceneManager.Transition(string.IsNullOrEmpty(stage.GameMainSceenName) ? "GameMain" : stage.GameMainSceenName, passing, DB_Transitions.EType.Fade);
        Plugin.Logger.LogInfo($"Level select: loading {id} '{stage.StageName}'");
    }

    private static void StartSpecialStage(GameSceneController.EStartSpecialStageType type)
    {
        var level = UnityEngine.Object.FindObjectOfType<GameSceneController>();
        if (!level)
        {
            Plugin.Logger.LogWarning("Level select: special stages start from inside a level, load one first");
            return;
        }

        level.StartCoroutine(level.StartSpecialStageFadeOutCore(type));
        Plugin.Logger.LogInfo($"Level select: starting {type}");
    }

    private static void StartBonusStage(GameSceneController.EStartBonusGameType type)
    {
        var level = UnityEngine.Object.FindObjectOfType<GameSceneController>();
        if (!level)
        {
            Plugin.Logger.LogWarning("Level select: bonus stages start from inside a level, load one first");
            return;
        }

        level.StartCoroutine(level.StartBonusStageFadeOutCore(type));
        Plugin.Logger.LogInfo($"Level select: starting {type}");
    }

    // Picks are acted on here, in the game's own update, not from inside the config window's drawing.
    private static void RunLevelSelect()
    {
        var now = Time.realtimeSinceStartup;
        if (_levelAt > 0 && now > _levelAt)
        {
            _level.Value = Levels.First(l => l.EndsWith($"[{_levelId}]"));
            _levelAt = 0;
        }

        if (_specialAt > 0 && now > _specialAt)
        {
            _special.Value = _specialName;
            _specialAt = 0;
        }

        if (_bonusAt > 0 && now > _bonusAt)
        {
            _bonus.Value = _bonusName;
            _bonusAt = 0;
        }

        if (_level.Value != NoLevel)
        {
            var pick = _level.Value;
            _level.Value = NoLevel;
            StartLevel(int.Parse(pick[(pick.LastIndexOf('[') + 1)..^1]));
        }

        if (_special.Value != NoStage)
        {
            var pick = _special.Value;
            _special.Value = NoStage;
            StartSpecialStage(Enum.Parse<GameSceneController.EStartSpecialStageType>(pick));
        }

        if (_bonus.Value != NoStage)
        {
            var pick = _bonus.Value;
            _bonus.Value = NoStage;
            StartBonusStage(Enum.Parse<GameSceneController.EStartBonusGameType>(pick));
        }
    }

    private static int _levelId;
    private static string _specialName;
    private static string _bonusName;
}
#endif
