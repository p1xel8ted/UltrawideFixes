namespace Kodama;

[HarmonyPatch]
internal static class Patches
{
    [HarmonyPrefix, HarmonyPatch(typeof(S_Menu_SelectController), nameof(S_Menu_SelectController.Start))]
    private static void SetDestination(S_Menu_SelectController __instance)
    {
        var originalScene = __instance.sceneName;
        if (Plugin.Skip.Value && __instance.sceneName == "SaveExplanation")
        {
            __instance.sceneName = "SplashScreen";
        }
        Plugin.LogLine($"Controller selection destination {originalScene} to {__instance.sceneName}. Skip Intro is {Plugin.Skip.Value} and only SaveExplanation is redirected.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_SetTargetFramerate), nameof(S_SetTargetFramerate.Start))]
    [HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.SetGraphicsQuality))]
    [HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.ApplyVSyncSetting))]
    internal static void Pace()
    {
        var before = Application.targetFrameRate;
        var sync = QualitySettings.vSyncCount;
        QualitySettings.vSyncCount = PlayerPrefs.GetInt("VSync", 1);
        Application.targetFrameRate = QualitySettings.vSyncCount == 0 && int.TryParse(Plugin.Limit.Value, out var limit) ? limit : -1;
        Plugin.LogLine($"VSync {sync} to {QualitySettings.vSyncCount}, frame target {before} to {Application.targetFrameRate}. Quality index {QualitySettings.GetQualityLevel()}, requested limit {Plugin.Limit.Value}. VSync takes priority when enabled.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.InitiateResolution))]
    private static void BeforeList(S_UI_SettingsManager __instance)
    {
        Plugin.LogLine("Removing any prior resolution listener before rebuilding the dropdown.");
        // Each opening rebuilds the dropdown and subscribes again.
        __instance.resolutionDropdown.onValueChanged.RemoveListener(__instance.SetResolution);
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.InitiateResolution))]
    private static void AddSizes(S_UI_SettingsManager __instance)
    {
        var menu = __instance;
        var sizes = menu.resolutions.ToList();
        var oldCount = sizes.Count;
        var native = Monitor;
        // Keep the original indices. The game stores an index, not dimensions.
        foreach (var size in Screen.resolutions.Where(r => r.width >= 1280 && r.height >= 720).Concat(new[] { native }))
        {
            if (!sizes.Any(r => r.width == size.width && r.height == size.height)) { sizes.Add(size); }
        }
        menu.resolutions = sizes.ToArray();
        menu.resolutionDropdown.AddOptions(sizes.Skip(oldCount).Select(r => $"{r.width} x {r.height}").ToList());
        var selected = sizes.FindIndex(r => r.width == Screen.width && r.height == Screen.height);
        if (selected >= 0) { menu.resolutionDropdown.SetValueWithoutNotify(selected); }
        else { Plugin.LogLine($"No list entry matches {Screen.width}x{Screen.height}. Keeping the game selection."); }
        Plugin.LogLine($"Resolution list changed from {oldCount} to {sizes.Count} entries. Monitor {native.width}x{native.height}, current index {selected}.");
    }

    [HarmonyPrefix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.LoadSavedSettings))]
    private static void FirstRun(S_UI_SettingsManager __instance)
    {
        if (!__instance.splashScreen || S_UI_SettingsManager.settingsInitialized || Plugin.Native.Value)
        {
            Plugin.LogOnce($"Keeping saved resolution index {PlayerPrefs.GetInt("ResolutionIndexNr", -1)}. Title={__instance.splashScreen}, initialized={S_UI_SettingsManager.settingsInitialized}, monitor already set={Plugin.Native.Value}.");
            return;
        }
        var native = Monitor;
        var index = Array.FindIndex(__instance.resolutions, r => r.width == native.width && r.height == native.height);
        if (index < 0)
        {
            Plugin.LogLine($"Cannot select {native.width}x{native.height} from {__instance.resolutions.Length} resolutions. Leaving selection unchanged.");
            return;
        }
        Plugin.LogLine($"Selecting monitor index {index} instead of {PlayerPrefs.GetInt("ResolutionIndexNr", -1)} on first launch.");
        __instance.SetResolution(index);
        Plugin.Native.Value = PlayerPrefs.GetInt("ResolutionIndexNr", -1) == index;
    }

    private static Resolution Monitor => new Resolution { width = Display.main.systemWidth, height = Display.main.systemHeight };

    [HarmonyPostfix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.SetResolution))]
    private static void Selected(S_UI_SettingsManager __instance, int index)
    {
        var r = __instance.resolutions[index];
        Plugin.LogLine($"Game saved resolution {index}, {r.width}x{r.height} in {Screen.fullScreenMode}.");
    }

    private static string lastReason;
    private static Camera camera;
    private static float original, applied;

    [HarmonyPostfix, HarmonyPatch(typeof(S_CameraFollowPlayer), nameof(S_CameraFollowPlayer.LateUpdate))]
    private static void Follow(S_CameraFollowPlayer __instance)
    {
        if (!camera || camera.transform != __instance.transform)
        {
            camera = __instance.GetComponent<Camera>();
            if (!camera)
            {
                Plugin.LogOnce($"No Camera found on {__instance.name}. Skipping FOV adjustment.");
                return;
            }
            lastReason = null;
            original = applied = camera.fieldOfView;
            Plugin.LogLine($"Player camera {camera.name} uses {original:F2} degrees. Keeping native vertical framing.");
        }
        if (!Mathf.Approximately(camera.fieldOfView, applied)) { original = camera.fieldOfView; }
        var game = S_GameManager.Instance;
        var reason = !__instance.followPlayer ? "scripted camera" : __instance.binocularMode ? "binoculars" :
            !__instance.playerStats || !__instance.playerStats.gameStarted ? "before gameplay" :
            !game ? "no game manager" : game.gamePaused ? "paused" : game.inEvent ? "event" :
            game.inDialogue ? "dialogue" : game.inMap ? "map" : game.changingLevel ? "level transition" : "gameplay";
        var playing = reason == "gameplay";
        var next = playing ? original * Plugin.Fov.Value : original;
        if (lastReason != reason)
        {
            lastReason = reason;
            Plugin.LogLine($"Camera state is {reason} at {Screen.width}x{Screen.height}. FOV multiplier {Plugin.Fov.Value} is {(playing ? "applied" : "bypassed")}, original {original:F2}°, target {next:F2}°.");
        }
        if (Mathf.Approximately(next, camera.fieldOfView)) return;
        Plugin.LogLine($"Player camera {camera.fieldOfView:F2} to {next:F2} degrees, following player: {playing}.");
        camera.fieldOfView = next;
        applied = camera.fieldOfView;
    }
}
