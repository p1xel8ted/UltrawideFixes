// SceneHandlers.cs

namespace SeaOfStars.Handlers;

public static class SceneHandlers
{
    public static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        DisplayManager.RefreshDisplayInfo();
        SoSuiManager.RefreshCaches();
        DisplayManager.UpdateDisplay();

        SoSuiManager.ProcessSceneElements();

        SoSuiManager.HandleOverlayUI(UniverseLibPatches.IsAnyUIShowing());
    }
}
