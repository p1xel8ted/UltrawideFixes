namespace VampireSurvivors;

/// <summary>
/// Configuration constants for Harmony patches and ultra-wide adjustments.
/// </summary>
internal static class PatchConstants
{
    /// <summary>
    /// UI elements that need horizontal scaling to prevent stretching on ultra-wide displays.
    /// These elements are typically full-screen overlays or transitions.
    /// </summary>
    internal static readonly string[] ScaleTheseUIElements =
    [
        "YellowBackground",
        "Fade",
        "Image - SceneTransition",
        "YellowBackground_ADD"
    ];

    /// <summary>
    /// Minimum time in seconds between toggle key presses to prevent accidental double-toggles.
    /// </summary>
    internal const float ToggleDebounceTime = 0.5f;

    /// <summary>
    /// How much faster the title intro plays when skipping it.
    /// </summary>
    internal const float IntroSpeed = 50f;
}
