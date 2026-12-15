namespace WildWoods;

public static class QualSettings
{
    // The quality values Maximum Quality changes, saved per quality level before the first change so turning it off puts them back.
    private static readonly string[] QualityProperties =
    [
        nameof(QualitySettings.pixelLightCount), nameof(QualitySettings.shadows), nameof(QualitySettings.shadowProjection),
        nameof(QualitySettings.shadowCascades), nameof(QualitySettings.shadowDistance), nameof(QualitySettings.shadowResolution),
        nameof(QualitySettings.shadowmaskMode), nameof(QualitySettings.shadowNearPlaneOffset), nameof(QualitySettings.shadowCascade2Split),
        nameof(QualitySettings.shadowCascade4Split), nameof(QualitySettings.lodBias), nameof(QualitySettings.anisotropicFiltering),
        nameof(QualitySettings.globalTextureMipmapLimit), nameof(QualitySettings.maximumLODLevel), nameof(QualitySettings.enableLODCrossFade),
        nameof(QualitySettings.particleRaycastBudget), nameof(QualitySettings.softParticles), nameof(QualitySettings.softVegetation),
        nameof(QualitySettings.realtimeGICPUUsage), nameof(QualitySettings.realtimeReflectionProbes), nameof(QualitySettings.terrainPixelError),
        nameof(QualitySettings.terrainDetailDensityScale), nameof(QualitySettings.terrainBasemapDistance), nameof(QualitySettings.terrainDetailDistance),
        nameof(QualitySettings.terrainTreeDistance), nameof(QualitySettings.terrainBillboardStart), nameof(QualitySettings.terrainFadeLength),
        nameof(QualitySettings.terrainMaxTrees), nameof(QualitySettings.skinWeights), nameof(QualitySettings.streamingMipmapsActive),
        nameof(QualitySettings.streamingMipmapsMemoryBudget), nameof(QualitySettings.streamingMipmapsRenderersPerFrame),
        nameof(QualitySettings.streamingMipmapsMaxLevelReduction), nameof(QualitySettings.streamingMipmapsAddAllCameras),
        nameof(QualitySettings.streamingMipmapsMaxFileIORequests), nameof(QualitySettings.asyncUploadTimeSlice),
        nameof(QualitySettings.asyncUploadBufferSize), nameof(QualitySettings.asyncUploadPersistentBuffer)
    ];

    private static readonly Dictionary<int, Dictionary<string, object>> GameQuality = new();
    private static readonly Dictionary<int, string> GameAssets = new();
    private static string _lastSummary;

    internal static void UpdateSettings()
    {
        SaveGameValues();

        QualitySettings.antiAliasing = Plugin.Msaa.Value;
        if (Plugin.MaximumQuality.Value)
        {
            SetMaximumQuality();
        }
        else
        {
            foreach (var value in GameQuality[QualitySettings.GetQualityLevel()])
            {
                typeof(QualitySettings).GetProperty(value.Key)!.SetValue(null, value.Value);
            }
        }

        var summary = $"Graphics at quality level {QualitySettings.GetQualityLevel()}: Maximum Quality {(Plugin.MaximumQuality.Value ? "on" : "off, game values")}, MSAA {Plugin.Msaa.Value}, render scale {Plugin.RenderScale.Value}, shadow distance {QualitySettings.shadowDistance:F0}, LOD bias {QualitySettings.lodBias:F1}.";
        if (summary != _lastSummary)
        {
            _lastSummary = summary;
            Plugin.LogLine(summary);
        }
        foreach (var asset in Resources.FindObjectsOfTypeAll<UniversalRenderPipelineAsset>())
        {
            if (Plugin.MaximumQuality.Value)
            {
                SetMaximumQuality(asset);
            }
            else
            {
                JsonUtility.FromJsonOverwrite(GameAssets[asset.GetInstanceID()], asset);
            }

            asset.msaaSampleCount = Plugin.Msaa.Value;
            asset.renderScale = Plugin.RenderScale.Value;
        }
    }

    private static void SaveGameValues()
    {
        var level = QualitySettings.GetQualityLevel();
        if (!GameQuality.ContainsKey(level))
        {
            GameQuality[level] = QualityProperties.ToDictionary(p => p, p => typeof(QualitySettings).GetProperty(p)!.GetValue(null));
        }

        foreach (var asset in Resources.FindObjectsOfTypeAll<UniversalRenderPipelineAsset>())
        {
            if (GameAssets.ContainsKey(asset.GetInstanceID())) continue;
            GameAssets[asset.GetInstanceID()] = JsonUtility.ToJson(asset);
            Plugin.LogLine($"Render settings '{asset.name}': game MSAA {asset.msaaSampleCount}, render scale {asset.renderScale}.");
        }
    }

    private static void SetMaximumQuality()
    {
        QualitySettings.pixelLightCount = 8;
        QualitySettings.shadows = ShadowQuality.All;
        QualitySettings.shadowProjection = ShadowProjection.StableFit;
        QualitySettings.shadowCascades = 4;
        QualitySettings.shadowDistance = 300f;
        QualitySettings.shadowResolution = ShadowResolution.VeryHigh;
        QualitySettings.shadowmaskMode = ShadowmaskMode.DistanceShadowmask;
        QualitySettings.shadowNearPlaneOffset = 1f;
        QualitySettings.shadowCascade2Split = 0.5f;
        QualitySettings.shadowCascade4Split = new Vector3(0.07f, 0.2f, 0.47f);
        QualitySettings.lodBias = 4f;
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
        QualitySettings.globalTextureMipmapLimit = 0;
        QualitySettings.maximumLODLevel = 0;
        QualitySettings.enableLODCrossFade = true;
        QualitySettings.particleRaycastBudget = 2048;
        QualitySettings.softParticles = true;
        QualitySettings.softVegetation = true;
        QualitySettings.realtimeGICPUUsage = 100;
        QualitySettings.realtimeReflectionProbes = true;
        QualitySettings.terrainPixelError = 1;
        QualitySettings.terrainDetailDensityScale = 1;
        QualitySettings.terrainBasemapDistance = 2000f;
        QualitySettings.terrainDetailDistance = 200f;
        QualitySettings.terrainTreeDistance = 5000f;
        QualitySettings.terrainBillboardStart = 50f;
        QualitySettings.terrainFadeLength = 5f;
        QualitySettings.terrainMaxTrees = 2000;
        QualitySettings.skinWeights = SkinWeights.FourBones;
        QualitySettings.streamingMipmapsActive = false;
        QualitySettings.streamingMipmapsMemoryBudget = 2048;
        QualitySettings.streamingMipmapsRenderersPerFrame = 1024;
        QualitySettings.streamingMipmapsMaxLevelReduction = 0;
        QualitySettings.streamingMipmapsAddAllCameras = true;
        QualitySettings.streamingMipmapsMaxFileIORequests = 2048;
        QualitySettings.asyncUploadTimeSlice = 4;
        QualitySettings.asyncUploadBufferSize = 32;
        QualitySettings.asyncUploadPersistentBuffer = true;
    }

    private static void SetMaximumQuality(UniversalRenderPipelineAsset asset)
    {
        asset.supportsCameraDepthTexture = true;
        asset.supportsCameraOpaqueTexture = true;
        asset.m_OpaqueDownsampling = Downsampling.None;
        asset.shadowDistance = 500f;
        asset.shadowCascadeCount = 4;
        asset.cascade4Split = new Vector3(0.05f, 0.15f, 0.3f);
        asset.shadowDepthBias = 0.005f;
        asset.shadowNormalBias = 0.002f;
        asset.mainLightShadowmapResolution = 4096;
        asset.additionalLightsShadowmapResolution = 2048;
        asset.additionalLightsShadowResolutionTierLow = 512;
        asset.additionalLightsShadowResolutionTierMedium = 1024;
        asset.additionalLightsShadowResolutionTierHigh = 2048;
        asset.supportsSoftShadows = true;
        asset.softShadowQuality = SoftShadowQuality.High;
        asset.mainLightRenderingMode = LightRenderingMode.PerPixel;
        asset.supportsMainLightShadows = true;
        asset.additionalLightsRenderingMode = LightRenderingMode.PerPixel;
        asset.maxAdditionalLightsCount = 8;
        asset.supportsAdditionalLightShadows = true;
        asset.reflectionProbeBlending = true;
        asset.reflectionProbeBoxProjection = true;
        asset.colorGradingMode = ColorGradingMode.LowDynamicRange;
        asset.colorGradingLutSize = 65;
        asset.m_EnableLODCrossFade = true;
        asset.m_LODCrossFadeDitheringType = LODCrossFadeDitheringType.BlueNoise;
        asset.upscalingFilter = UpscalingFilterSelection.Linear;
        asset.fsrOverrideSharpness = false;
        asset.fsrSharpness = 0f;
        asset.m_SupportsTerrainHoles = true;
        asset.useSRPBatcher = true;
        asset.supportsDynamicBatching = true;
        asset.storeActionsOptimization = StoreActionsOptimization.Store;
        asset.m_VolumeFrameworkUpdateMode = VolumeFrameworkUpdateMode.EveryFrame;
        asset.useAdaptivePerformance = false;
        asset.numIterationsEnclosingSphere = 128;
        asset.conservativeEnclosingSphere = false;
    }
}
