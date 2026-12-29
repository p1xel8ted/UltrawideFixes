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

    // Controller selection reads "Vsync" and the title reads "VSyncEnabled".
    // Both need the value the settings menu actually saved under "VSync".
    [HarmonyPostfix, HarmonyPatch(typeof(S_Menu_SelectController), nameof(S_Menu_SelectController.Start))]
    [HarmonyPatch(typeof(S_SetTargetFramerate), nameof(S_SetTargetFramerate.Start))]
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
        // Preserve the game's order for saves made before we recorded dimensions.
        foreach (var size in Screen.resolutions.Where(r => r.width >= 1280 && r.height >= 720).Concat(new[] { native }))
        {
            if (size.width <= 0 || size.height <= 0) { continue; }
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
        if (!__instance.splashScreen || S_UI_SettingsManager.settingsInitialized) { return; }
        var sizes = __instance.resolutions;
        if (sizes.Length == 0)
        {
            Plugin.LogLine("No resolutions available. Leaving the saved choice alone.");
            return;
        }
        if (Plugin.Native.Value)
        {
            RestoreSize(sizes);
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

    private static void RestoreSize(Resolution[] sizes)
    {
        var saved = PlayerPrefs.GetInt("ResolutionIndexNr", -1);
        var width = PlayerPrefs.GetInt("KodamaUW.Width", 0);
        var height = PlayerPrefs.GetInt("KodamaUW.Height", 0);
        // Respect a newer choice made without the fix, or an older index-only save.
        var known = saved >= 0 && saved == PlayerPrefs.GetInt("KodamaUW.Index", -1) && width > 0 && height > 0;
        if (!known && (uint)saved < sizes.Length) { return; }
        var index = known ? Array.FindIndex(sizes, r => r.width == width && r.height == height) : -1;
        if (index < 0)
        {
            // Use the game's default if available, then the current size or the first supported mode.
            index = Array.FindIndex(sizes, r => r.width == 1920 && r.height == 1080);
            if (index < 0) { index = Array.FindIndex(sizes, r => r.width == Screen.width && r.height == Screen.height); }
            if (index < 0) { index = 0; }
        }
        if (index == saved) { return; }
        // Let LoadSavedSettings update the label, handle Steam Deck and save the final selection.
        Plugin.LogLine($"Saved resolution {width}x{height} at {saved} maps to {sizes[index].width}x{sizes[index].height} at {index}.");
        PlayerPrefs.SetInt("ResolutionIndexNr", index);
    }

    [HarmonyPrefix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.SetResolution))]
    private static void RememberSize(S_UI_SettingsManager __instance, int index)
    {
        // SetResolution saves PlayerPrefs right after writing its index.
        var size = __instance.resolutions[index];
        PlayerPrefs.SetInt("KodamaUW.Index", index);
        PlayerPrefs.SetInt("KodamaUW.Width", size.width);
        PlayerPrefs.SetInt("KodamaUW.Height", size.height);
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.SetResolution))]
    private static void Selected(S_UI_SettingsManager __instance, int index)
    {
        var r = __instance.resolutions[index];
        Plugin.LogLine($"Game saved resolution {index}, {r.width}x{r.height} in {Screen.fullScreenMode}.");
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.LoadSavedSettings))]
    private static void LogRestoredSize(S_UI_SettingsManager __instance)
    {
        if (!__instance.splashScreen || __instance.resolutions.Length == 0) { return; }
        var menu = __instance.resolutionDropdown;
        Plugin.LogLine($"Resolution menu shows '{menu.captionText?.text}' at {menu.value} after loading settings.");
    }

    private static string lastReason;
    private static Camera camera;
    private static S_MoveCameraToObject pan;
    private static float original, applied;

    // A door can suspend LateUpdate for the whole trip, including the return.
    [HarmonyPrefix, HarmonyPatch(typeof(S_MoveCameraToObject), nameof(S_MoveCameraToObject.MoveToObject))]
    private static void BeginPan(S_MoveCameraToObject __instance)
    {
        pan = __instance;
        if (!camera || camera != pan.mainCamera || !Mathf.Approximately(camera.fieldOfView, applied))
        {
            Plugin.LogLine("Scripted pan started without a fix-owned FOV. Keeping the current view.");
            return;
        }
        Plugin.LogLine($"Scripted pan on {camera.name} restores {applied:F2} to {original:F2} degrees.");
        camera.fieldOfView = original;
        applied = camera.fieldOfView;
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_MoveCameraToObject), nameof(S_MoveCameraToObject.UnpauseGame))]
    private static void EndPan(S_MoveCameraToObject __instance)
    {
        if (pan != __instance) return;
        pan = null;
        Plugin.LogLine("Scripted pan returned. Camera follow controls FOV again.");
    }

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
        var reason = pan && pan.mainCamera == camera ? "scripted pan" :
            !__instance.followPlayer ? "scripted camera" : __instance.binocularMode ? "binoculars" :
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
