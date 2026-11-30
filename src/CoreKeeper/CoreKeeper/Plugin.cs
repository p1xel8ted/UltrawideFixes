using BepInEx.Unity.Mono;
using CoreKeeper.Helpers;
using CoreKeeper.Misc;
using Pug.RP;
using Screen = UnityEngine.Device.Screen;

namespace CoreKeeper;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    // Plugin Metadata
    private const string PluginGuid = "p1xel8ted.corekeeper.uwfixes";
    private const string PluginName = "Core Keeper Ultra-Wide";
    private const string PluginVersion = "0.2.0";
    internal static ManualLogSource Log { get; private set; }

    private static ConfigurationManager.ConfigurationManager ConfigurationManager =>
        global::ConfigurationManager.ConfigurationManager.Instance;

#if DEBUG
    internal static ConfigEntry<bool> SixteenTenTesting { get; set; }
    internal static ConfigEntry<bool> ThirtyTwoNineTesting { get; set; }
    internal static ConfigEntry<bool> FourtyEightNineTesting { get; set; }
#endif


    internal static ConfigEntry<string> Resolution { get; private set; }


    internal static ConfigEntry<bool> MatchAspectRatio { get; private set; }
    private static bool RequiresUpdate { get; set; }


    /// <summary>
    /// Initializes the plugin, setting up configuration entries, debug options, and event handlers.
    /// </summary>
    private void Awake()
    {
        Log = Logger;

#if DEBUG
        SetupDebugConfigurations();
#endif

        SetupDisplayConfigurations(); //01
        SetupAspectConfigurations(); //02


        RequiresUpdate = true;

        SceneManager.sceneLoaded += SceneManagerOnSceneLoaded;


        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Log.LogInfo($"Plugin {PluginName} is loaded!");
    }

    internal static ConfigEntry<int> CustomViewPortWidth { get; private set; }

    private const int ViewPortHeight = 270;

    // The game only ever gives the player a 64 tile wide strip of ground, and the tiles at the ends of
    // it are drawn wrong until their neighbours arrive. 896 pixels is 56 tiles, which keeps four tiles
    // each side off screen. Screens wider than that are filled by zooming in a little instead.
    internal const int MaxViewPortWidth = 896;

    // Menus and the HUD have no such limit.
    internal const int MaxUiWidth = 4096;

    private const float PixelsPerTile = 16f;

    // Half the width of the screen the game assumes when deciding what to send the player (30 tiles).
    private const float AssumedHalfScreenTiles = 15f;

    /// <summary>
    /// Height of the game picture in its own pixels. 270 normally, less on screens too wide to fill
    /// at the widest view, which zooms the picture in so there are no bars and nothing is stretched.
    /// </summary>
    private static int GetHeight()
    {
        var aspect = Resolutions.MainWidth / (float)Resolutions.MainHeight;
        if (aspect * ViewPortHeight <= MaxViewPortWidth) return ViewPortHeight;

        var height = Mathf.FloorToInt(MaxViewPortWidth / aspect);
        return height % 2 != 0 ? height - 1 : height;
    }

    /// <summary>
    /// Sets how wide and tall the world camera's picture can be.
    /// </summary>
    internal static void ApplyGameCameraLimits(PugCamera cam)
    {
        if (!cam) return;

        cam.m_maxOutputWidth = MaxViewPortWidth;
        cam.m_outputHeight = MatchAspectRatio.Value ? GetHeight() : ViewPortHeight;
        WidenLighting(cam);
    }

    private const int AssumedScreenTiles = 30;

    /// <summary>
    /// How many tiles wider the view is than the 30 tile screen the game's lighting, water and
    /// shadow areas are sized around. Each of those is widened by this much.
    /// </summary>
    internal static int ExtraViewTiles => Mathf.Max(0, Mathf.CeilToInt(HalfScreenTiles * 2f) - AssumedScreenTiles);

    private static Vector2 _originalLightSize;
    private static Vector2Int _originalLightResolution;
    private static Vector3 _originalVolumetricSize;
    private static int _lightingSetFor = -1;

    // The game lights a fixed-size area around the camera (48 tiles wide for a 30 tile screen).
    // Widen it by the extra screen width, keeping the same detail per tile.
    private static void WidenLighting(PugCamera cam)
    {
        if (_originalLightResolution.x == 0)
        {
            _originalLightSize = cam.indirectLightSize;
            _originalLightResolution = cam.indirectLightResolution;
            _originalVolumetricSize = cam.volumetricLightSize;
            Log.LogInfo($"Game lighting covers {_originalLightSize.x}x{_originalLightSize.y} tiles at {_originalLightResolution.x}x{_originalLightResolution.y}, passes {cam.indirectLightPassCount}. " +
                        $"Light shafts cover {_originalVolumetricSize.x}x{_originalVolumetricSize.y} at {cam.volumetricLightPPU} per tile ({cam.volumetricLight}).");
        }

        var extra = ExtraViewTiles;
        WidenWater(extra);
        if (extra == _lightingSetFor) return;
        _lightingSetFor = extra;

        // The lighting is worked out in several passes that each halve the size, so the width
        // has to stay a multiple of this.
        var step = 1 << cam.indirectLightPassCount;
        var tilesPerPixel = _originalLightSize.x / _originalLightResolution.x;
        var width = Mathf.CeilToInt((_originalLightSize.x + extra) / tilesPerPixel / step) * step;
        cam.indirectLightResolution = new Vector2Int(width, _originalLightResolution.y);
        cam.indirectLightSize = new Vector2(width * tilesPerPixel, _originalLightSize.y);

        // The game refuses light shaft buffers over 1024 pixels wide.
        var maxShaftTiles = 1024f / cam.volumetricLightPPU;
        cam.volumetricLightSize = new Vector3(Mathf.Min(maxShaftTiles, _originalVolumetricSize.x + extra), _originalVolumetricSize.y, _originalVolumetricSize.z);

        Log.LogInfo($"View is {HalfScreenTiles * 2f:F1} tiles wide. Lighting now {cam.indirectLightSize.x} tiles ({width} pixels), light shafts {cam.volumetricLightSize.x} tiles.");
    }

    // Water ripples are worked out on a 48 tile wide grid around the camera, at 8 or 16 points per tile.
    private static void WidenWater(int extra)
    {
        var water = Manager.main && Manager.camera ? Manager.camera.waterSim : null;
        if (!water || water.texelSize <= 0f) return;

        var width = Mathf.CeilToInt((48 + extra) / water.texelSize / 8f) * 8;
        if (water.resolution.x == width) return;

        water.resolution = new Vector2Int(width, water.resolution.y);
    }

    private static readonly Dictionary<int, float> OriginalShadowWidths = new();

    /// <summary>
    /// Sunlight and its shadows are drawn into an area of a set width around the camera. Widens it.
    /// </summary>
    internal static void WidenDirectionalLight(PugLight light)
    {
        var id = light.GetInstanceID();
        if (!OriginalShadowWidths.TryGetValue(id, out var original))
        {
            original = light.directionalTextureSize.x;
            OriginalShadowWidths[id] = original;
            Log.LogInfo($"Light '{light.name}' covers {light.directionalTextureSize.x}x{light.directionalTextureSize.y} tiles at {light.directionalTexturePPM} per tile.");
        }

        light.directionalTextureSize.x = original + ExtraViewTiles;
    }

    private static int GetWidth()
    {
        var num = Mathf.Clamp(Mathf.CeilToInt(Resolutions.MainWidth / (float)Resolutions.MainHeight * ViewPortHeight), 360, MaxViewPortWidth);
        return num % 2 != 0 ? num + 1 : num;
    }

    // The game draws ground this many tiles either side of the camera.
    internal const int DefaultGroundHalfTiles = 20;

    private static float HalfScreenTiles => (MatchAspectRatio.Value ? GetWidth() : CustomWidth) / PixelsPerTile / 2f;

    // The game's own widths are always even.
    internal static int CustomWidth => CustomViewPortWidth.Value & ~1;

    /// <summary>
    /// How many tiles of ground to draw either side of the camera. The game's 20 suits its own
    /// 30 tile wide screen and is left alone there. Wider views get the extra width, plus a little
    /// more because the game shows and hides ground in steps of four tiles and can stop a step short.
    /// </summary>
    internal static int GroundHalfTiles
    {
        get
        {
            var extra = Mathf.CeilToInt(HalfScreenTiles - AssumedHalfScreenTiles);
            return extra <= 0 ? DefaultGroundHalfTiles : DefaultGroundHalfTiles + extra + 3;
        }
    }

    // How much further out, left and right, creatures and objects are sent than the game's 30 tile screen.
    // Sized for the widest view the mod allows, not this screen, because in multiplayer the host sets it
    // for everyone and can't know how wide the other players' screens are.
    internal const float ExtraSideTiles = MaxViewPortWidth / PixelsPerTile / 2f - AssumedHalfScreenTiles;

    private void SetupAspectConfigurations()
    {
        var width = GetWidth();
        MatchAspectRatio = Config.Bind("02. Viewable Area", "Match Aspect Ratio", true,
            new ConfigDescription(
                "On: the game world fills your screen, so you see more to the left and right. " +
                "The game can only show so much ground at once, so on screens wider than about 3.3:1 (32:9 for example) " +
                "the picture also zooms in a little to fill the screen without bars or stretching.\n" +
                "Off: the world is as wide as the Viewable Area setting below.", null, new ConfigurationManagerAttributes { Order = 99 }));

        MatchAspectRatio.SettingChanged += UpdateCameras;
        CustomViewPortWidth = Config.Bind("02. Viewable Area", "Viewable Area", width, new ConfigDescription(
            "Only used when Match Aspect Ratio is off. How wide the game world is, in the game's own pixels. " +
            "There are 16 to a tile and 480 is the game's normal view. " +
            "If the width does not suit the shape of your screen, black bars fill the rest.",
            new AcceptableValueRange<int>(360, MaxViewPortWidth), new ConfigurationManagerAttributes { Order = 98 }));
        CustomViewPortWidth.SettingChanged += UpdateCameras;
    }

    private static void UpdateCameras(object sender, EventArgs e)
    {
        var cameras = Resources.FindObjectsOfTypeAll<PugCamera>().ToList();
        foreach (var cam in cameras)
        {
            cam.m_maxOutputWidth = MaxUiWidth;
            if (MatchAspectRatio.Value)
            {
                cam.SetPreferredOutputMode(OutputMode.MatchAspect);
            }
            else
            {
                cam.SetPreferredOutputMode(OutputMode.Fixed);
                cam.outputWidth = CustomWidth;
            }
        }

        if (Manager.main && Manager.camera)
        {
            ApplyGameCameraLimits(Manager.camera.m_gamePugCamera);
        }
    }

#if DEBUG
    /// <summary>
    /// Sets up debug configurations for aspect ratio testing.
    /// </summary>
    private void SetupDebugConfigurations()
    {
        SixteenTenTesting = Config.Bind("00. Testing", "16:10 Testing", false,
            new ConfigDescription("Enable this option to test 16:10 aspect ratio."));
        SixteenTenTesting.SettingChanged += (_, _) =>
        {
            if (SixteenTenTesting.Value)
            {
                ThirtyTwoNineTesting.Value = false;
                FourtyEightNineTesting.Value = false;
            }

            UpdateAll(true);
        };

        ThirtyTwoNineTesting = Config.Bind("00. Testing", "32:9 Testing", false,
            new ConfigDescription("Enable this option to test 32:9 aspect ratio."));
        ThirtyTwoNineTesting.SettingChanged += (_, _) =>
        {
            if (ThirtyTwoNineTesting.Value)
            {
                SixteenTenTesting.Value = false;
                FourtyEightNineTesting.Value = false;
            }

            UpdateAll(true);
        };

        FourtyEightNineTesting = Config.Bind("00. Testing", "48:9 Testing", false,
            new ConfigDescription("Enable this option to test 48:9 aspect ratio."));
        FourtyEightNineTesting.SettingChanged += (_, _) =>
        {
            if (FourtyEightNineTesting.Value)
            {
                SixteenTenTesting.Value = false;
                ThirtyTwoNineTesting.Value = false;
            }

            UpdateAll(true);
        };
    }
#endif


    /// <summary>
    /// Sets up configurations related to display settings.
    /// </summary>
    private void SetupDisplayConfigurations()
    {
        Resolution = Config.Bind("01. Display", "Resolution", $"{Resolutions.MainWidth}x{Resolutions.MainHeight}",
            new ConfigDescription(
                "The resolution the game runs at. The list comes from what your monitor supports.",
                new AcceptableValueList<string>(Resolutions.GetResolutions()),
                new ConfigurationManagerAttributes { Order = 99 }));
        Resolution.SettingChanged += (_, _) => UpdateAll(true);
    }

    /// <summary>
    /// Updates all systems based on configuration changes.
    /// </summary>
    private static void UpdateAll(bool force = false)
    {
        UpdateDisplay(force);
        UpdateCameras(null, null);
    }

    private static void SceneManagerOnSceneLoaded(Scene arg0, LoadSceneMode arg1)
    {
        var force = Screen.width != Resolutions.SelectedResolution.width || Screen.height != Resolutions.SelectedResolution.height;
        UpdateDisplay(force);
    }

    private static void UpdateDisplay(bool force = false)
    {
        if (force)
        {
            RequiresUpdate = true;
        }

        if (!RequiresUpdate) return;

        Screen.SetResolution(Resolutions.SelectedResolution.width, Resolutions.SelectedResolution.height, Screen.fullScreenMode);
        Log.LogInfo($"Resolution updated: {Resolutions.SelectedResolution.width}x{Resolutions.SelectedResolution.height}, Full Screen Mode={Screen.fullScreenMode}");

        if (ConfigurationManager && ConfigurationManager.DisplayingWindow)
        {
            ConfigurationManager.CloseWindow();
            ConfigurationManager.OpenWindow();
        }

        RequiresUpdate = false;
    }
}