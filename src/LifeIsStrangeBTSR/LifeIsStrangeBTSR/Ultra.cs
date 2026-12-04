using UnityEngine.Rendering;

namespace LifeIsStrangeBTSR;

// Ultra Graphics: picture settings above the game's own top quality.
[HarmonyPatch]
public static class Ultra
{
    private const float ShadowDistanceScale = 1.5f;
    private const float LodScale = 2f;

    // The game's four quality steps, lowest to highest, for anti-aliasing, effects and shadows,
    // and the engine quality level its Detail mode picks alongside them.
    private const int Highest = 3;

    private static bool _on;
    private static float _gameLodBias;
    private static float _ourLodBias = -1f;
    private static LightShadowResolution _gameSunShadows;
    private static int _gameQualityIndex;
    private static bool _settingGameQuality;
    private static float _nextLook;

    // Each scene's own shadow distance, as the game shipped it.
    private static readonly Dictionary<IntPtr, (IMScene scene, float distance)> Scenes = new();

    // Ultra starts from the game's own top quality whatever the player has picked in its menu, then
    // goes further. Measured on the game's top quality: the sun's shadows stop one step below the
    // sharpest, and shadow and detail distances are never raised. Those three go up. Everything
    // else the engine offers is already at its highest there. The game's values are remembered so
    // turning this off puts them back.
    internal static void ApplyQuality()
    {
        var game = IMGraphicsSettings.s_imGraphicsSettings;
        if (game == null) return;

        if (!Plugin.UltraGraphics.Value)
        {
            if (!_on) return;

            _on = false;
            QualitySettings.lodBias = _gameLodBias;
            game.m_mainDirectionalshadowQuality = _gameSunShadows;
            SetShadowDistances(false);
            SetGameQuality(false);
            Plugin.Logger.LogInfo($"Ultra Graphics off: the game is back on its own choices (shadows {game.m_shadowQuality}, effects {game.fxQuality}, anti-aliasing {game.aaQuality}, engine quality {QualitySettings.GetQualityLevel()}).");
            return;
        }

        if (!_on)
        {
            _on = true;
            _ourLodBias = -1f;
            _gameQualityIndex = QualitySettings.GetQualityLevel();
        }

        var changed = SetGameQuality(true);

        // The game resets detail distance when its quality options change. A value that is not the
        // one put there last is the game's new one.
        var bias = QualitySettings.lodBias;
        if (!Mathf.Approximately(bias, _ourLodBias))
        {
            _gameLodBias = bias;
            _ourLodBias = bias * LodScale;
            QualitySettings.lodBias = _ourLodBias;
            changed = true;
        }

        if (game.m_mainDirectionalshadowQuality != LightShadowResolution.VeryHigh)
        {
            _gameSunShadows = game.m_mainDirectionalshadowQuality;
            game.m_mainDirectionalshadowQuality = LightShadowResolution.VeryHigh;
            changed = true;
        }

        changed |= SetShadowDistances(true);
        if (changed)
        {
            Plugin.Logger.LogInfo($"Ultra Graphics on: game quality at its highest (shadows {game.m_shadowQuality}, effects {game.fxQuality}, anti-aliasing {game.aaQuality}, engine quality {QualitySettings.GetQualityLevel()}), detail distance {_gameLodBias:F2} -> {QualitySettings.lodBias:F2}, sun shadows {_gameSunShadows} -> {game.m_mainDirectionalshadowQuality}, shadow distance {ShadowDistances()}.");
        }
    }

    // Each scene carries its own shadow distance and writes it to the engine every frame, so the
    // scene's value is the one to change. Returns whether any scene's value moved.
    private static bool SetShadowDistances(bool further)
    {
        var changed = false;
        foreach (var scene in UnityEngine.Object.FindObjectsOfType<IMScene>())
        {
            if (!Scenes.TryGetValue(scene.Pointer, out var known))
            {
                known = (scene, scene.m_shadowDistance);
                Scenes[scene.Pointer] = known;
            }

            var wanted = further ? known.distance * ShadowDistanceScale : known.distance;
            if (Mathf.Approximately(scene.m_shadowDistance, wanted)) continue;

            scene.m_shadowDistance = wanted;
            changed = true;
        }

        foreach (var gone in Scenes.Where(s => !s.Value.scene).Select(s => s.Key).ToList())
        {
            Scenes.Remove(gone);
        }

        return changed;
    }

    private static string ShadowDistances()
    {
        var parts = Scenes.Values.Where(s => s.scene).Select(s => $"{s.distance:F0} -> {s.scene.m_shadowDistance:F0}").ToArray();
        return parts.Length == 0 ? "no scene loaded" : string.Join(", ", parts);
    }

    // Puts the game's own quality on its highest, or back on what the player saved in its menu.
    // Nothing is saved here, so the game's menu keeps the player's choices. Returns whether anything moved.
    private static bool SetGameQuality(bool highest)
    {
        var game = IMGraphicsSettings.s_imGraphicsSettings;
        var index = QualitySettings.GetQualityLevel();
        if (highest && index != Highest)
        {
            // A level other than the top one while Ultra is on is the player's new pick in the game's menu.
            _gameQualityIndex = index;
        }

        var wantedIndex = highest ? Highest : _gameQualityIndex;
        var antiAliasing = highest ? Highest : DawnSettingsManager.RenderSettingsManager.GetFXAA();
        var effects = highest ? Highest : DawnSettingsManager.RenderSettingsManager.GetEffectsQuality();
        var shadows = highest ? Highest : DawnSettingsManager.RenderSettingsManager.GetShadowQuality();
        if (index == wantedIndex && (int)game.aaQuality == antiAliasing && (int)game.fxQuality == effects && (int)game.m_shadowQuality == shadows) return false;

        _settingGameQuality = true;
        if (index != wantedIndex)
        {
            QualitySettings.SetQualityLevel(wantedIndex, true);
        }

        DawnSettingsManager.RenderSettingsManager.SetFXAA(antiAliasing, false);
        DawnSettingsManager.RenderSettingsManager.SetEffectsQuality(effects, false);
        DawnSettingsManager.RenderSettingsManager.SetShadowQuality(shadows, false);
        _settingGameQuality = false;
        Plugin.ApplyAnisotropic();
        Plugin.ApplyFrameRate();
        return true;
    }

    // Checked once a second, since nothing tells the fix when the game changes these or loads a scene's settings.
    internal static void Tick()
    {
        if (!_on || Time.realtimeSinceStartup < _nextLook) return;

        _nextLook = Time.realtimeSinceStartup + 1f;
        ApplyQuality();
    }

    // The game puts its own values back, drops forced texture filtering and turns VSync on whenever its quality options change.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetQualityLevel))]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetShadowQuality))]
    [HarmonyPatch(typeof(DawnSettingsManager.RenderSettingsManager), nameof(DawnSettingsManager.RenderSettingsManager.SetEffectsQuality))]
    public static void RenderSettingsManager_QualityChanged()
    {
        if (_settingGameQuality) return;

        Plugin.ApplyAnisotropic();
        Plugin.ApplyFrameRate();
        ApplyQuality();
    }
}
