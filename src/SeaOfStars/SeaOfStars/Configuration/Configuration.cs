// Configuration.cs

namespace SeaOfStars.Configuration;

public static class Configuration
{
    internal static ConfigEntry<float> GamePlayRunSpeedMultiplier { get; private set; }
    internal static ConfigEntry<float> WorldMapRunSpeedMultiplier { get; private set; }
    internal static ConfigEntry<bool> EnableDebugLogging { get; private set; }

    public static void SetupConfig(ConfigFile config)
    {
        GamePlayRunSpeedMultiplier = config.Bind(
            "01. Gameplay",
            "Run Speed Multiplier",
            1f,
            new ConfigDescription("Adjust the run/walk speed during game-play (not the world map)", new AcceptableValueRange<float>(1f, 2f), new ConfigurationManagerAttributes { Order = 2 })
        );
        GamePlayRunSpeedMultiplier.SettingChanged += (_, _) =>
        {
            //0.25 increments
            GamePlayRunSpeedMultiplier.Value = Mathf.Round(GamePlayRunSpeedMultiplier.Value * 4) / 4;
        };

        WorldMapRunSpeedMultiplier = config.Bind(
            "01. Gameplay",
            "World Map Run Speed Multiplier",
            1f,
            new ConfigDescription("Adjust the run/walk speed on the world map.", new AcceptableValueRange<float>(1f, 3f), new ConfigurationManagerAttributes { Order = 1 })
        );
        WorldMapRunSpeedMultiplier.SettingChanged += (_, _) =>
        {
            //0.25 increments
            WorldMapRunSpeedMultiplier.Value = Mathf.Round(WorldMapRunSpeedMultiplier.Value * 4) / 4;
        };

        EnableDebugLogging = config.Bind(
            "02. Advanced",
            "Enable Debug Logging",
            false,
            new ConfigDescription("Enable verbose plugin logging for troubleshooting.", null, new ConfigurationManagerAttributes { Order = 1 })
        );

    }
}
