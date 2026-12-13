namespace Lunacid;

// Fits the game's UI to wide screens: canvas scaling, HUD placement and the menu backdrops.
internal static class Layout
{
    private const float GameAspect = 16f / 9f;

    // HUD pieces left where they are: the reticle, the full-screen flash and the status group (moved piece by piece below).
    private static readonly string[] HudLeftAlone = ["FLASH_FADE", "REDICLE", "STATES"];

    // Dark or tinted panels behind menus, loading and the intro logo. They are 16:9 wide in the game.
    private static readonly string[] Backdrops = ["mask", "waves", "FLASH (1)"];

    private static readonly Dictionary<CanvasScaler, (CanvasScaler.ScreenMatchMode Mode, float Match, Vector2 Reference)> GameScalers = new();
    private static readonly Dictionary<Transform, float> GameHudX = new();
    private static readonly Dictionary<RectTransform, float> GameWidths = new();

    private static float ScreenAspect => Screen.width / (float)Screen.height;
    private static bool Wide => ScreenAspect > GameAspect + 0.01f;

    internal static void Refresh()
    {
        Forget(GameScalers);
        Forget(GameHudX);
        Forget(GameWidths);

        foreach (var scaler in UnityEngine.Object.FindObjectsOfType<CanvasScaler>())
        {
            FitScaler(scaler);
        }
        Canvas.ForceUpdateCanvases();
        SpreadHud();
        WidenBackdrops();
    }

    // Drops entries for objects that went with the last scene.
    private static void Forget<TKey, TValue>(Dictionary<TKey, TValue> map) where TKey : UnityEngine.Object
    {
        foreach (var gone in map.Keys.Where(k => !k).ToList())
        {
            map.Remove(gone);
        }
    }

    // On wide screens every canvas is scaled by height. The reference height is picked so a 16:9 screen looks
    // exactly as the game had it (the mouse cursor and skip prompt were scaled by width and drew too big).
    internal static void FitScaler(CanvasScaler scaler)
    {
        if (scaler.uiScaleMode != CanvasScaler.ScaleMode.ScaleWithScreenSize) return;

        if (!GameScalers.TryGetValue(scaler, out var game))
        {
            game = (scaler.screenMatchMode, scaler.matchWidthOrHeight, scaler.referenceResolution);
            GameScalers[scaler] = game;
        }

        if (!Wide)
        {
            scaler.screenMatchMode = game.Mode;
            scaler.matchWidthOrHeight = game.Match;
            scaler.referenceResolution = game.Reference;
            return;
        }

        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = 1f;
        scaler.referenceResolution = new Vector2(game.Reference.x, 1f / ScaleAt16By9(game));
    }

    // How big one canvas unit is on a 16:9 screen one unit high, worked out the way Unity's CanvasScaler does.
    private static float ScaleAt16By9((CanvasScaler.ScreenMatchMode Mode, float Match, Vector2 Reference) game)
    {
        var byWidth = GameAspect / game.Reference.x;
        var byHeight = 1f / game.Reference.y;
        return game.Mode switch
        {
            CanvasScaler.ScreenMatchMode.Expand => Mathf.Min(byWidth, byHeight),
            CanvasScaler.ScreenMatchMode.Shrink => Mathf.Max(byWidth, byHeight),
            _ => Mathf.Pow(2f, Mathf.Lerp(Mathf.Log(byWidth, 2f), Mathf.Log(byHeight, 2f), game.Match))
        };
    }

    // The HUD is laid out for 16:9 around the middle of the screen. Each piece left or right of the middle is
    // moved out by the extra width, so it sits at the edges of the chosen UI Aspect.
    private static void SpreadHud()
    {
        var hud = GameObject.Find("PLAYER/Canvas/HUD/GAME");
        if (!hud) return;

        var canvas = hud.GetComponentInParent<Canvas>().rootCanvas.GetComponent<RectTransform>();
        var aspect = Plugin.UiAspect.Value == "Auto" ? ScreenAspect : Mathf.Min(ScreenAspect, Plugin.AspectOf(Plugin.UiAspect.Value));
        var shift = Mathf.Max(0f, (canvas.rect.height * aspect - canvas.rect.height * GameAspect) / 2f);

        foreach (Transform piece in hud.transform)
        {
            if (HudLeftAlone.Contains(piece.name)) continue;
            Move(piece, 0, shift);
        }

        // The status effect texts sit left of the middle inside a group that also holds full-screen colour flashes.
        var states = hud.transform.Find("STATES");
        if (!states) return;

        foreach (Transform piece in states)
        {
            if (piece.name.StartsWith("STATE_EFF"))
            {
                Move(piece, Math.Sign(states.localPosition.x), shift);
            }
        }
    }

    private static void Move(Transform piece, int side, float shift)
    {
        if (!GameHudX.TryGetValue(piece, out var gameX))
        {
            gameX = piece.localPosition.x;
            GameHudX[piece] = gameX;
        }

        if (side == 0)
        {
            side = Math.Sign(gameX);
        }

        var position = piece.localPosition;
        piece.localPosition = new Vector3(gameX + side * shift, position.y, position.z);
    }

    // Backdrops are widened to cover the whole screen, keeping their height.
    private static void WidenBackdrops()
    {
        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>())
        {
            if (!canvas.isRootCanvas) continue;

            var root = canvas.GetComponent<RectTransform>();
            foreach (var backdrop in canvas.GetComponentsInChildren<RectTransform>(true))
            {
                if (!Backdrops.Contains(backdrop.name) || backdrop.anchorMin.x != backdrop.anchorMax.x) continue;

                var scale = backdrop.lossyScale.x / root.lossyScale.x;
                if (scale <= 0f) continue;

                if (!GameWidths.TryGetValue(backdrop, out var gameWidth))
                {
                    // Only the ones that already fill a 16:9 screen.
                    if (backdrop.rect.width * scale < root.rect.height * GameAspect - 1f) continue;

                    gameWidth = backdrop.rect.width;
                    GameWidths[backdrop] = gameWidth;
                }

                var needed = root.rect.width / scale + 4f;
                backdrop.SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal, Mathf.Max(gameWidth, needed));
            }
        }
    }
}
