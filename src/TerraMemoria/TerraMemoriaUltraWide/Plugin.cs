namespace TerraMemoriaUltraWide;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.terramemoria.ultrawide";
    private const string PluginName = "Terra Memoria Ultra-Wide";
    private const string PluginVersion = "0.1.5";

#if DEBUG
    internal const int TestWidth = 3200;
    internal const int TestHeight = 900;
#endif

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipSplashScreens { get; private set; }
    internal static ConfigEntry<bool> UltraQuality { get; private set; }
    private static ConfigEntry<float> UltraRenderScale { get; set; }
    private static ConfigEntry<bool> SmootherMovement { get; set; }
    private static ConfigEntry<string> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }

    private const string Unlimited = "Unlimited";
    private static readonly string[] VSyncChoices = ["Off", "On (Every Refresh)", "On (Every 2nd Refresh)"];
    private static float _gameMovementStep;
    private static float _renderScaleDue;
    private static (float RenderScale, int Msaa, int ShadowMap, int ExtraLightShadowMap, float ShadowDistance, int Cascades, int ExtraLights)? _gameHighRenderer;
    private static (UnityEngine.ShadowResolution Shadows, int AntiAliasing, bool ReflectionProbes, bool SoftParticles, int ParticleBudget, AnisotropicFiltering Anisotropic, float LodBias, int MaxLod)? _gameHighQuality;

    // Copies of the settings that are read every frame.
    internal static int ExtraFieldOfView { get; private set; }
    internal static bool Vignette { get; private set; }
    internal static bool DepthOfField { get; private set; }
    internal static bool ChromaticAberration { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
#if DEBUG
        const float displayAspect = TestWidth / (float)TestHeight;
#else
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
#endif
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    public override void Load()
    {
        Logger = Log;
#if DEBUG
        ReadTestMonitor();
#endif

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));
        UiAspect.SettingChanged += (_, _) => Patches.RefreshUi();

        // The game has no vsync or frame rate option of its own.
        var rates = Screen.resolutions.Select(m => Mathf.RoundToInt((float)m.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();

        VSync = Config.Bind("01. Display", "VSync", VSyncChoices[0], new ConfigDescription("Matches the game's frames to your monitor, which stops tearing and gives the smoothest motion. While it is on, the frame rate limit below is not used.", new AcceptableValueList<string>(VSyncChoices)));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();

        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The most frames a second the game draws. Only used while VSync is off.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();
        ApplyFrameRate();

        SkipSplashScreens = Config.Bind("02. General", "Skip Splash Screens", true, "Skips the logos when the game starts.");
        SmootherMovement = Config.Bind("02. General", "Smoother Movement", true, "The game moves characters at a fixed rate, which can look jerky on a fast monitor. This runs movement at your monitor's refresh rate.");
        SmootherMovement.SettingChanged += (_, _) => ApplyMovementRate();

        var vignette = Config.Bind("03. Post-Processing", "Vignette", true, "The darkened corners of the screen.");
        var depthOfField = Config.Bind("03. Post-Processing", "Depth Of Field", true, "The blur on things far from the camera's focus.");
        var chromaticAberration = Config.Bind("03. Post-Processing", "Chromatic Aberration", true, "The colour fringing towards the edges of the screen.");
        Vignette = vignette.Value;
        DepthOfField = depthOfField.Value;
        ChromaticAberration = chromaticAberration.Value;
        vignette.SettingChanged += (_, _) => Vignette = vignette.Value;
        depthOfField.SettingChanged += (_, _) => DepthOfField = depthOfField.Value;
        chromaticAberration.SettingChanged += (_, _) => ChromaticAberration = chromaticAberration.Value;

        var fieldOfView = Config.Bind("04. Camera", "Field Of View", 0, new ConfigDescription("Widens the camera's view by this many degrees. 0 leaves it as the game sets it.", new AcceptableValueRange<int>(0, 50)));
        ExtraFieldOfView = fieldOfView.Value;
        fieldOfView.SettingChanged += (_, _) => ExtraFieldOfView = fieldOfView.Value;

        UltraQuality = Config.Bind("05. Ultra Graphics", "Ultra Graphics Quality", false, "The game's own Graphics Quality option gets an Ultra choice above High: sharper and longer shadows, smoother edges, more detail at a distance, more lights and particles. This is on while Ultra is picked there. Needs a strong graphics card.");
        UltraQuality.SettingChanged += (_, _) =>
        {
            // Changed from the game's own menu: the game is already applying it.
            if (Patches.ChoosingQuality) return;

            // The game puts its own values back first, so turning this off undoes Ultra.
            SavesManager.ApplyGraphicsQualityToDisplay();
        };

        UltraRenderScale = Config.Bind("05. Ultra Graphics", "Render Scale", 1f, new ConfigDescription("Only used on Ultra. The game is drawn this many times larger than the screen and scaled down, which gives a cleaner picture. 1 turns it off. This is the most demanding Ultra setting, so lower it first if the game runs slowly.", new AcceptableValueRange<float>(1f, 2f)));
        UltraRenderScale.SettingChanged += (_, _) =>
        {
            // Snap to steps of 0.1. Setting the value runs this again with the snapped number.
            var snapped = Mathf.Round(UltraRenderScale.Value * 10f) / 10f;
            if (!Mathf.Approximately(snapped, UltraRenderScale.Value))
            {
                UltraRenderScale.Value = snapped;
                return;
            }

            // Wait until the slider has been left alone for a second before changing the picture.
            _renderScaleDue = Time.realtimeSinceStartup + 1f;
        };

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);

        Logger.LogInfo($"Plugin {PluginName} is loaded! Monitor {Display.main.systemWidth}x{Display.main.systemHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

#if DEBUG
    private static void ReadTestMonitor()
    {
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var size = System.Text.RegularExpressions.Regex.Match(File.ReadAllText(flag), "monitor ([0-9]+)x([0-9]+)");
        if (!size.Success) return;

        Patches.TestMonitorWidth = int.Parse(size.Groups[1].Value);
        Patches.TestMonitorHeight = int.Parse(size.Groups[2].Value);
        Logger.LogInfo($"Test run: pretending the monitor is {Patches.TestMonitorWidth}x{Patches.TestMonitorHeight}");
    }
#endif

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        ApplyUltraQuality();
        ApplyMovementRate();
        ApplyFrameRate();
    }

    // Unity ignores the frame rate limit whenever vsync is on, so only one of the two is set.
    private static void ApplyFrameRate()
    {
        var vsync = Mathf.Max(0, Array.IndexOf(VSyncChoices, VSync.Value));
        var limit = vsync == 0 && int.TryParse(FrameRateLimit.Value, out var chosen) ? chosen : -1;
        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
        Logger.LogInfo($"VSync count {QualitySettings.vSyncCount}, frame rate limit {Application.targetFrameRate}.");
    }

    // Ultra is the game's High with a few things pushed further. The game only ever saves High;
    // whether Ultra was picked is remembered in this mod's own settings.
    internal static bool IsUltraQuality()
    {
        var preferences = SavesManager.ArckhaniaSaves?.LocalPreferences;
        return UltraQuality.Value && preferences != null && preferences.GraphicsQuality == ArckhaniaLocalPreferences.GraphicsQualityLevel.High;
    }

    internal static void ApplyUltraQuality()
    {
        if (!IsUltraQuality())
        {
            RestoreHighQuality();
            return;
        }

        // Unity keeps changed values for the rest of the session, so note what High really is before the first change.
        _gameHighQuality ??= (QualitySettings.shadowResolution, QualitySettings.antiAliasing, QualitySettings.realtimeReflectionProbes, QualitySettings.softParticles, QualitySettings.particleRaycastBudget, QualitySettings.anisotropicFiltering, QualitySettings.lodBias, QualitySettings.maximumLODLevel);

        QualitySettings.shadowResolution = UnityEngine.ShadowResolution.VeryHigh;
        QualitySettings.antiAliasing = 8;
        QualitySettings.realtimeReflectionProbes = true;
        QualitySettings.softParticles = true;
        QualitySettings.particleRaycastBudget = 4096;
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
        QualitySettings.lodBias = 10.0f;
        QualitySettings.maximumLODLevel = 0;
        Logger.LogInfo($"Ultra quality applied: anti-aliasing {QualitySettings.antiAliasing}, LOD bias {QualitySettings.lodBias}, aniso {QualitySettings.anisotropicFiltering}, particle budget {QualitySettings.particleRaycastBudget}.");

        // Shadows, edge smoothing and light counts come from the renderer's own settings for High.
        var renderer = GraphicsSettings.currentRenderPipeline?.TryCast<UniversalRenderPipelineAsset>();
        if (renderer == null)
        {
            Logger.LogWarning("The game's renderer settings were not found, Ultra is missing its shadow and anti-aliasing changes.");
            return;
        }

        _gameHighRenderer ??= (renderer.renderScale, renderer.msaaSampleCount, renderer.mainLightShadowmapResolution, renderer.additionalLightsShadowmapResolution, renderer.shadowDistance, renderer.shadowCascadeCount, renderer.maxAdditionalLightsCount);
        renderer.renderScale = UltraRenderScale.Value;
        renderer.msaaSampleCount = 8;
        renderer.mainLightShadowmapResolution = 4096;
        renderer.additionalLightsShadowmapResolution = 4096;
        renderer.shadowDistance = Mathf.Max(renderer.shadowDistance, 250f);
        renderer.shadowCascadeCount = 4;
        renderer.maxAdditionalLightsCount = 8;
        LogRenderer("Ultra renderer settings", renderer);
    }

    // Called every frame. Applies a new render scale once the slider has settled.
    internal static void ApplyRenderScaleWhenSettled()
    {
        if (_renderScaleDue <= 0f || Time.realtimeSinceStartup < _renderScaleDue) return;

        _renderScaleDue = 0f;
        ApplyUltraQuality();
    }

    private static void LogRenderer(string what, UniversalRenderPipelineAsset renderer)
    {
        Logger.LogInfo($"{what}: render scale {renderer.renderScale}, MSAA {renderer.msaaSampleCount}, shadow map {renderer.mainLightShadowmapResolution}, extra light shadow map {renderer.additionalLightsShadowmapResolution}, shadow distance {renderer.shadowDistance}, cascades {renderer.shadowCascadeCount}, extra lights {renderer.maxAdditionalLightsCount}.");
    }

    // Puts the game's own High values back after Ultra was used this session.
    private static void RestoreHighQuality()
    {
        if (_gameHighQuality is not { } high) return;

        var preferences = SavesManager.ArckhaniaSaves?.LocalPreferences;
        if (preferences == null || preferences.GraphicsQuality != ArckhaniaLocalPreferences.GraphicsQualityLevel.High) return;

        QualitySettings.shadowResolution = high.Shadows;
        QualitySettings.antiAliasing = high.AntiAliasing;
        QualitySettings.realtimeReflectionProbes = high.ReflectionProbes;
        QualitySettings.softParticles = high.SoftParticles;
        QualitySettings.particleRaycastBudget = high.ParticleBudget;
        QualitySettings.anisotropicFiltering = high.Anisotropic;
        QualitySettings.lodBias = high.LodBias;
        QualitySettings.maximumLODLevel = high.MaxLod;
        Logger.LogInfo($"High quality restored: anti-aliasing {QualitySettings.antiAliasing}, LOD bias {QualitySettings.lodBias}, aniso {QualitySettings.anisotropicFiltering}, particle budget {QualitySettings.particleRaycastBudget}.");

        var renderer = GraphicsSettings.currentRenderPipeline?.TryCast<UniversalRenderPipelineAsset>();
        if (renderer == null || _gameHighRenderer is not { } highRenderer) return;

        renderer.renderScale = highRenderer.RenderScale;
        renderer.msaaSampleCount = highRenderer.Msaa;
        renderer.mainLightShadowmapResolution = highRenderer.ShadowMap;
        renderer.additionalLightsShadowmapResolution = highRenderer.ExtraLightShadowMap;
        renderer.shadowDistance = highRenderer.ShadowDistance;
        renderer.shadowCascadeCount = highRenderer.Cascades;
        renderer.maxAdditionalLightsCount = highRenderer.ExtraLights;
        LogRenderer("High renderer settings restored", renderer);
    }

    private static void ApplyMovementRate()
    {
        // Remember the game's own rate the first time so the setting can be turned back off.
        if (_gameMovementStep <= 0f)
        {
            _gameMovementStep = Time.fixedDeltaTime;
        }

        var refreshRate = (float)Screen.currentResolution.refreshRateRatio.value;
        var step = SmootherMovement.Value && refreshRate > 0f ? Mathf.Min(_gameMovementStep, 1f / refreshRate) : _gameMovementStep;
        if (Mathf.Approximately(Time.fixedDeltaTime, step)) return;

        Time.fixedDeltaTime = step;
        Logger.LogInfo($"Movement now runs {1f / Time.fixedDeltaTime:F0} times a second (the game's own rate is {1f / _gameMovementStep:F0}, monitor is {refreshRate:F0} Hz).");
    }
}
