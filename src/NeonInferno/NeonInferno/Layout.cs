namespace NeonInferno;

// Menus and gauges are sprites and world-space text under the same camera as the action.
// Move them only while drawing, after the game has finished animating them.
internal static class Layout
{
    private const float PixelsPerUnit = 60f;
    private static readonly List<(Transform Target, bool Scale, Vector3 Before, Vector3 Written)> Changes = new(64);
    private static readonly List<Transform> Covers = new();
    private static readonly List<Transform> Bands = new();
    private static readonly List<HUDManager> Players = new();
    private static readonly List<TitlePortrait> Portraits = new();
    private static readonly List<WhiteFlash> Flashes = new();
    private static Transform _camera, _score, _steam, _skip, _menus, _cab, _midground, _foreground;
    private static OptionsMenu _options;
    private static PreCutsceneTransitioner _transition;
    private static CutscenePlayer _movie;
    private static PreCutsceneOverlay _overlay;
    private static (int Width, int Height, float Hud, float Ui, bool Coop) _last;

    internal static void Bind(Camera camera)
    {
        Clear();
        _camera = camera.transform;
        camera.GetComponentsInChildren(true, Players);
        _score = _camera.Find("HUD/Centered");
        _steam = _camera.Find("SteamBottom");
        _skip = _camera.Find("SkipText");
        _options = camera.GetComponentInChildren<OptionsMenu>(true);
        _transition = UnityEngine.Object.FindAnyObjectByType<PreCutsceneTransitioner>(FindObjectsInactive.Include);
        _movie = UnityEngine.Object.FindAnyObjectByType<CutscenePlayer>(FindObjectsInactive.Include);
        _overlay = UnityEngine.Object.FindAnyObjectByType<PreCutsceneOverlay>();

        foreach (var item in camera.GetComponentsInChildren<HomingOverlay>(true))
        {
            Covers.Add(item.transform);
        }
        var bullet = camera.GetComponentInChildren<BulletTimeUI>(true);
        if (bullet)
        {
            foreach (var sprite in bullet.GetComponentsInChildren<SpriteRenderer>(true))
            {
                Covers.Add(sprite.transform);
            }
        }
        foreach (var path in new[] { "PauseMenu/Menu/OverlayBG", "PauseMenu/Menu/Paused/Background", "OptionsMenu/OverlayBG",
                     "OptionsMenu/SectionHeading/Background", "Subtitle/Background", "CivilianKilled/Background" })
        {
            var band = _camera.Find(path);
            if (band)
            {
                Bands.Add(band);
            }
        }

        foreach (var root in camera.gameObject.scene.GetRootGameObjects())
        {
            var t = root.transform;
            switch (root.name)
            {
                case "Menus" when root.GetComponent<TitleMenusController>():
                    _menus = t;
                    break;
                case "Background" when t.Find("SubwayCab"):
                    _cab = t.Find("SubwayCab");
                    _cab.GetComponentsInChildren(true, Portraits);
                    _midground = t.Find("Midground");
                    _foreground = t.Find("Foreground");
                    Covers.Add(t.Find("FarBackground"));
                    Covers.Add(t.Find("SnowFX"));
                    Covers.Add(t.Find("Black"));
                    Covers.Add(t.Find("DarkenFilter"));
                    break;
                case "GameOver":
                    Covers.Add(t.Find("Overlay"));
                    break;
                case "DateTimeShot":
                    Covers.Add(t.Find("Background"));
                    break;
                case "LanguageSelect":
                    Covers.Add(t.Find("BlackOverlay"));
                    break;
                case "StudioLogos":
                    Covers.Add(t.Find("Background"));
                    Covers.Add(t.Find("BlackBackground"));
                    break;
                case "Intro":
                    foreach (var sprite in root.GetComponentsInChildren<SpriteRenderer>(true))
                    {
                        if (sprite.name is "Black Background" or "BlackOverlay" or "FadeInOverlay" or "FadeOutOverlay")
                        {
                            Covers.Add(sprite.transform);
                        }
                    }
                    break;
            }
        }
        Plugin.Info($"Found {Players.Count} player displays, {Bands.Count} menu and subtitle strips and {Covers.Count} covers. Title menu present = {_menus != null}, options present = {_options != null}.");
    }

    internal static void Begin()
    {
        if (!_camera) return;
        End();
        var hud = (Plugin.HudWidth - 424f) / (2f * PixelsPerUnit);
        var ui = (Plugin.UiWidth - 424f) / (2f * PixelsPerUnit);
        var extraY = (View.Height - 240f) / (2f * PixelsPerUnit);
        var x = View.Width / 424f;
        var y = View.Height / 240f;
        var coop = Globals.PlayerTwoPresent;
        var state = (View.Width, View.Height, hud, ui, coop);
        if (state != _last)
        {
            _last = state;
            Plugin.Info($"At {View.Width}x{View.Height}, each HUD edge moves by {hud * PixelsPerUnit:0.#} pixels, each menu edge by {ui * PixelsPerUnit:0.#} and full-screen covers scale by {x:0.###} x {y:0.###}. Co-op = {coop}.");
        }
        if (x == 1f && y == 1f && hud == 0f && ui == 0f) return;

        foreach (var player in Players)
        {
            if (!player || !player.isActiveAndEnabled) continue;
            Move(player.transform, player.PlayerOne ? -hud : hud, extraY);
            // The weapon and ammo are bottom-aligned children of the top health gauge.
            if (player.Weapon)
            {
                Move(player.Weapon.transform, 0f, -2f * extraY);
            }
            if (player.WeaponBG)
            {
                Move(player.WeaponBG.transform, 0f, -2f * extraY);
            }
        }
        Move(_score, coop ? 0f : hud, extraY);
        Move(_skip, ui, -extraY);
        Move(_steam, 0f, -extraY);
        Scale(_steam, x, 1f);
        Move(_menus, ui, 0f);
        if (_cab)
        {
            Scale(_cab, x, y);
            Scale(_midground, Mathf.Max(1f, View.Width / 758f), y);
            Scale(_foreground, Mathf.Max(1f, View.Width / 1332f), y);
            // The portraits are children of the train window. Keep their original proportions.
            foreach (var portrait in Portraits)
            {
                if (!portrait) continue;
                var t = portrait.transform;
                var pos = t.localPosition;
                Scale(t, 1f / x, 1f / y);
                var extraX = (View.Width - 424f) / (2f * PixelsPerUnit);
                Move(t, (pos.x - extraX) / x - pos.x, (pos.y - extraY) / y - pos.y);
            }
        }
        if (_options && _options.isActiveAndEnabled && ui != 0f)
        {
            MoveOptions(ui);
        }

        foreach (var t in Bands)
        {
            Scale(t, x, 1f);
        }
        foreach (var t in Covers)
        {
            Scale(t, x, y);
        }
        // A stage transition survives the scene load. WhiteFlash.Init parents short flashes to the camera.
        if (_transition && _transition.TransitionOverlay)
        {
            _overlay = _transition.TransitionOverlay;
        }
        if (_movie && _movie.TransitionOverlay)
        {
            _overlay = _movie.TransitionOverlay;
        }
        if (_overlay && _overlay.Overlay)
        {
            Scale(_overlay.Overlay.transform, x, y);
        }
        _camera.GetComponentsInChildren(false, Flashes);
        foreach (var flash in Flashes)
        {
            Scale(flash.transform, x, y);
        }
    }

    private static void MoveOptions(float ui)
    {
        Move(_options.transform, -ui, 0f);
        if (_options.ButtonsLabel)
        {
            Move(_options.ButtonsLabel.transform, -ui, 0f);
        }
        if (_options.UpArrow)
        {
            Move(_options.UpArrow.transform, ui, 0f);
        }
        if (_options.DownArrow)
        {
            Move(_options.DownArrow.transform, ui, 0f);
        }
        // Values are children of the left column. The game creates them when options first open.
        if (_options.level != 1 || _options.selected < 0 || _options.selected >= _options.optionSpecs.Count) return;
        var rows = _options.optionSpecs[_options.selected].Value;
        if (rows == null) return;
        foreach (var row in rows)
        {
            if (row == null || !row.objRef) continue;
            Move(row.objRef.transform, 2f * ui, 0f);
        }
    }

    private static void Move(Transform target, float x, float y)
    {
        if ((x == 0f && y == 0f) || !target || !target.gameObject.activeInHierarchy) return;
        var before = target.localPosition;
        var written = before + new Vector3(x, y, 0f);
        Changes.Add((target, false, before, written));
        target.localPosition = written;
    }

    private static void Scale(Transform target, float x, float y)
    {
        if ((x == 1f && y == 1f) || !target || !target.gameObject.activeInHierarchy) return;
        var before = target.localScale;
        var written = new Vector3(before.x * x, before.y * y, before.z);
        Changes.Add((target, true, before, written));
        target.localScale = written;
    }

    internal static void End()
    {
        for (var i = Changes.Count - 1; i >= 0; i--)
        {
            var (target, scale, before, written) = Changes[i];
            if (!target) continue;
            var current = scale ? target.localScale : target.localPosition;
            if (current.x == written.x)
            {
                current.x = before.x;
            }
            if (current.y == written.y)
            {
                current.y = before.y;
            }
            if (scale)
            {
                target.localScale = current;
            }
            else
            {
                target.localPosition = current;
            }
        }
        Changes.Clear();
    }

    internal static void Clear()
    {
        End();
        Covers.Clear();
        Bands.Clear();
        Players.Clear();
        Portraits.Clear();
        Flashes.Clear();
        _camera = _score = _steam = _skip = _menus = _cab = _midground = _foreground = null;
        _options = null;
        _transition = null;
        _movie = null;
        _overlay = null;
        _last = default;
    }
}
