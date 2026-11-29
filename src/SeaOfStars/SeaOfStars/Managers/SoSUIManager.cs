// SoSuiManager.cs

namespace SeaOfStars.Managers;

public static class SoSuiManager
{
    private static readonly List<CanvasUpscaleViewport> CanvasUpscaleViewports = [];
    private static EventSystemSwitcher _eventSystemSwitcher;

    internal static void RefreshCaches()
    {
        CanvasUpscaleViewports.Clear();
        CanvasUpscaleViewports.AddRange(Utilities.Utilities.FindIl2CppType<CanvasUpscaleViewport>());
    }

    internal static void RegisterCanvasUpscaleViewport(CanvasUpscaleViewport viewport)
    {
        if (!CanvasUpscaleViewports.Contains(viewport))
        {
            CanvasUpscaleViewports.Add(viewport);
        }
    }

    public static void ProcessSceneElements()
    {
        AdjustOceanScale();
    }
    
    // The game draws all UI into its small pixel-art buffer, which makes the config window blurry.
    // While the window is open, use the game's own option to draw UI after the upscale instead.
    public static void HandleOverlayUI(bool isVisible)
    {
        // EventSystem focus-based switching
        if (isVisible)
        {
            if (!_eventSystemSwitcher)
            {
                var go = new GameObject();
                go.name = "EventSystemSwitcher";
                Object.DontDestroyOnLoad(go);
                _eventSystemSwitcher = go.AddComponent<EventSystemSwitcher>();
            }

            _eventSystemSwitcher.enabled = true;
        }
        else if (_eventSystemSwitcher)
        {
            _eventSystemSwitcher.enabled = false;
        }

        for (var i = CanvasUpscaleViewports.Count - 1; i >= 0; i--)
        {
            var vp = CanvasUpscaleViewports[i];
            if (!vp)
            {
                CanvasUpscaleViewports.RemoveAt(i);
                continue;
            }

            vp.customCanvasPos = Vector2.zero;
            vp.customCanvasSize = new Vector2(Screen.width, Screen.height);
            vp.SetRenderOverlayUIPassAfterFinalBlit(isVisible);
        }
    }


    private static void AdjustOceanScale()
    {
        if (!DisplayManager.IsUltrawide) return;

        var ocean = GameObject.Find(Core.Constants.SosOcean);
        if (ocean)
        {
            ocean.transform.localScale = new Vector3(DisplayManager.PositiveScaleFactor, 1f, 1f);
        }
    }


}
