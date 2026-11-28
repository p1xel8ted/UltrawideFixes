namespace LumenTale;

// Skips the "don't quit while saving" warning on start-up. It's a timed fade with no input,
// so hide it and run the game faster until the fade has finished.
public static class SaveWarningSkip
{
    private const float FastTimeScale = 20f;
    private const float MaxRealSeconds = 5f;

    private static bool _running;
    private static bool _done;
    private static bool _seenVisible;
    private static float _startedAt;
    private static float _oldTimeScale = 1f;

    internal static void Tick()
    {
        if (_done) return;

        var title = TitleScreen.Instance;
        if (!title || !title.DisclaimerGroup) return;

        var warning = title.DisclaimerGroup;
        if (!_running)
        {
            if (!warning.gameObject.activeInHierarchy || TitleScreen.PlayerEngaged) return;

            _running = true;
            _startedAt = Time.realtimeSinceStartup;
            _oldTimeScale = Time.timeScale;
            warning.transform.localScale = Vector3.zero;
            Time.timeScale = FastTimeScale;
            Plugin.Logger.LogInfo("Skipping the save warning");
            return;
        }

        // It sits at 0 for a moment before fading in, so it's only finished once it has shown and gone back to 0.
        if (warning.alpha > 0f) _seenVisible = true;
        var faded = _seenVisible && warning.alpha <= 0f;
        if (!faded && Time.realtimeSinceStartup - _startedAt < MaxRealSeconds) return;

        Time.timeScale = _oldTimeScale;
        warning.transform.localScale = Vector3.one;
        _running = false;
        _done = true;
    }
}
