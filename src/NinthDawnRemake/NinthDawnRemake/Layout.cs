namespace NinthDawnRemake;

public sealed class Layout(IntPtr pointer) : MonoBehaviour(pointer)
{
    private (int, int, string, string, int) previous;
    private int scene = -1;
    private bool pluginsLogged;

    private void LateUpdate()
    {
        if (!pluginsLogged)
        {
            pluginsLogged = true;
            foreach (var other in IL2CPPChainloader.Instance.Plugins.Values)
            {
                Plugin.Info($"Loaded plugin {other.Metadata.Name} {other.Metadata.Version}.");
            }
        }

        var active = SceneManager.GetActiveScene();
        if (scene != active.buildIndex)
        {
            scene = active.buildIndex;
            Plugin.Info($"Entered scene {active.name} ({scene}).");
        }
        Patches.CheckSession();
        var manager = cGUI_Manager.mInstance;
        if (!manager || !manager.mMainContainer || Screen.height <= 0) return;
        var root = manager.mMainContainer.transform;
        var state = (Screen.width, Screen.height, Plugin.Hud.Value, Plugin.Ui.Value, root.GetInstanceID());
        if (previous == state) return;
        previous = state;
        var hud = Inset(Plugin.Hud.Value);
        var ui = Inset(Plugin.Ui.Value);
        Plugin.Info($"At {Screen.width}x{Screen.height} {Screen.fullScreenMode}, HUD and menu side insets are {hud:P1} and {ui:P1}.");

        // These containers stretch across the canvas. Keep safe-area offsets, fades,
        // dialogue backgrounds, dragging and the cursor in their original spaces.
        Fit(root, "Canvas_Game_Passives/MobileSafeZone_01", hud);
        Fit(root, "Canvas_Game_Passives/MobileSafeZone_02", hud);
        Fit(root, "Canvas_Game_Passive_MinimapOnly/MobileSafeZone_03", hud);
        Fit(root, "Canvas_Game_P1/MobileSafeZone", ui);
        Fit(root, "Canvas_SurvivorGame/MobileSafeZone_04", hud);
        Fit(root, "Canvas_SurvivorGame/MobileSafeZone_05", hud);
        FitEdges(root.Find("Canvas_Game_P2"), ui);
        FitEdges(root.Find("Canvas_CardGame"), ui);
        FitEdges(root.Find("Canvas_SurvivorGame"), ui);
    }

    private static float Inset(string aspect)
    {
        var ratio = aspect switch { "16:9" => 16f, "21:9" => 21f, "32:9" => 32f, "48:9" => 48f, _ => 0f };
        return ratio == 0 ? 0 : Mathf.Max(0, (1 - ratio / 9 * Screen.height / Screen.width) / 2);
    }

    private static void Fit(Transform root, string path, float inset)
    {
        var rect = root.Find(path)?.TryCast<RectTransform>();
        if (!rect)
        {
            Plugin.Info($"Could not find {path} on the game's interface.");
            return;
        }
        rect.anchorMin = new Vector2(inset, rect.anchorMin.y);
        rect.anchorMax = new Vector2(1 - inset, rect.anchorMax.y);
    }

    private static void FitEdges(Transform canvas, float inset)
    {
        if (!canvas) return;
        for (var i = 0; i < canvas.childCount; i++)
        {
            var rect = canvas.GetChild(i).TryCast<RectTransform>();
            if (!rect || rect.anchorMin.x != rect.anchorMax.x || rect.anchorMin.x == 0.5f) continue;
            var margin = rect.name.StartsWith("wVS_ChampionStats", StringComparison.Ordinal) ? Inset(Plugin.Hud.Value) : inset;
            var x = rect.anchorMin.x < 0.5f ? margin : 1 - margin;
            rect.anchorMin = new Vector2(x, rect.anchorMin.y);
            rect.anchorMax = new Vector2(x, rect.anchorMax.y);
        }
    }
}
