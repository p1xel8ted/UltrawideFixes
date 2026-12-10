namespace MarvelCosmicInvasion;

// The only patch applied when the plugin loads. Everything else waits for it, because patching
// the game's screen manager any earlier loads Steamworks.NET before the game's crash reporter
// starts, and the reporter then fails listing its types and takes the game down.
[HarmonyPatch]
public static class Startup
{
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Renderer), nameof(Renderer.CreateSingleton))]
    public static void Renderer_CreateSingleton(ref WindowDisplayMode startDisplayMode)
    {
        if (startDisplayMode == WindowDisplayMode.ExclusiveFullscreen)
        {
            startDisplayMode = WindowDisplayMode.BorderlessFullscreen;
        }
        Patches.Stock = EngineSettings.Singleton.GameResolution;
        var display = GraphicsAdapter.DefaultAdapter.CurrentDisplayMode;
        var displayWidth = display.Width;
        var displayHeight = display.Height;
        // Kept even: the game's small text comes out with wrong letters on a picture of odd width.
        var width = (float)Math.Ceiling(Patches.Stock.Y * displayWidth / displayHeight / 2f) * 2f;
        Patches.Wide = new Vector2(Math.Max(width, Patches.Stock.X), Patches.Stock.Y);
        Patches.Active = Patches.Wide.X > Patches.Stock.X;
        Plugin.Logger.LogInfo($"Game picture {Patches.Stock.X}x{Patches.Stock.Y}, monitor {displayWidth}x{displayHeight}, gameplay picture {Patches.Wide.X}x{Patches.Wide.Y}.");

        Plugin.BindUiAspect((float)displayWidth / displayHeight);

        Harmony.CreateAndPatchAll(typeof(Patches), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(HudSpread), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(MenuSides), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(BossIntroBars), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(BannerEdge), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(NoExclusiveFullScreen), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(UiAspectKey), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(WindowSize), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(FullHeight), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(HudLayout), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(HudDraw), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(HudWorldParts), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(HudDim), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(FightZone), Plugin.PluginGuid);
        Harmony.CreateAndPatchAll(typeof(BossArena), Plugin.PluginGuid);
    }
}

[HarmonyPatch]
public static class Patches
{
    // The game draws everything at one fixed size (480x270) and scales that up to fit the screen.
    // Stock is that size; Wide is the same height stretched to the monitor's shape.
    internal static Vector2 Stock;
    internal static Vector2 Wide;
    internal static bool Active;

    // Set while a screen is being loaded on this thread: 1 for a menu-type screen, 2 for gameplay.
    [ThreadStatic] private static int _loading;
    [ThreadStatic] internal static int ForceWide;

    // Above zero while the in-level HUD is working out or drawing its layout.
    [ThreadStatic] internal static int Hud;

    // Gameplay gets the wide picture. Menus, cutscenes and videos are laid out for the stock one,
    // so they keep it and sit in the middle of the screen as they do without the fix.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(EngineSettings), nameof(EngineSettings.GameResolution), MethodType.Getter)]
    public static void EngineSettings_GameResolution(ref Vector2 __result)
    {
        if (!Active) return;
        if (!UseWide())
        {
            __result = Stock;
        }
        else
        {
            __result = ForceWide > 0 || _roomWidth <= 0f ? Wide : new Vector2(_roomWidth, Wide.Y);
        }
    }

    // Width of the gameplay picture in a room that is narrower than the screen's shape, else zero.
    private static float _roomWidth;

    // A room smaller than the wide picture would be drawn with empty space beside it, so there
    // the picture is only as wide as the room and sits in the middle of the screen.
    private static void MeasureRoom(ContextManager manager)
    {
        // Rooms are made active one by one while a stage loads, so they are only measured after.
        _roomWidth = 0f;
        if (manager.Loading) return;
        var layer = Scene2d.Active?.Playfield?.CollisionLayer;
        if (layer == null || !IsGameplay(manager.CurrentContext?.GetType())) return;

        var width = (float)Math.Floor(layer.Size.X * layer.TileScale / 2f) * 2f;
        if (width >= Wide.X) return;

        _roomWidth = Math.Max(width, Stock.X);
    }

    private static bool UseWide()
    {
        if (ForceWide > 0) return true;
        if (Hud > 0) return false;
        if (_loading != 0) return _loading == 2;
        return IsGameplay(ContextManager.Singleton?.CurrentContext?.GetType());
    }

    private static bool IsGameplay(Type type)
    {
        if (type == null) return false;
        return typeof(Stage).IsAssignableFrom(type) || typeof(Scene2d).IsAssignableFrom(type) || type == typeof(Paris.Game.System.CastleDoomContext);
    }

    // A screen is loaded on its own thread while the previous one may still be showing, so the
    // loading thread has to see the size the new screen will use.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ContextManager), nameof(ContextManager.LoadContext), typeof(bool))]
    public static void ContextManager_LoadContext_Prefix(ContextManager __instance, bool preload)
    {
        var name = preload ? __instance.preloadContext : __instance._nextContext;
        if (string.IsNullOrEmpty(name))
        {
            _loading = 0;
            return;
        }

        // A name that isn't a class is a level file, which is always gameplay.
        var type = Helpers.GetType(name);
        _loading = type == null || IsGameplay(type) ? 2 : 1;
    }

    [HarmonyFinalizer]
    [HarmonyPatch(typeof(ContextManager), nameof(ContextManager.LoadContext), typeof(bool))]
    public static void ContextManager_LoadContext_Finalizer()
    {
        _loading = 0;
    }

    // The surfaces each frame is drawn into are made once at start-up, so remake them when the
    // picture size changes between a menu and gameplay.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(ContextManager), nameof(ContextManager.Render))]
    public static void ContextManager_Render(ContextManager __instance)
    {
        if (!Active || ContextManager._displayRenderTarget == null) return;

        MeasureRoom(__instance);
        var size = EngineSettings.Singleton.GameResolution;
        if (IsGameplay(__instance.CurrentContext?.GetType()))
        {
            RemakeLevelSurfaces(size);
        }
        if (ContextManager._displayRenderTarget.Width == (int)size.X) return;

        var device = Renderer.Singleton.GraphicsDevice;
        ContextManager._postRenderTarget.Dispose();
        ContextManager._displayRenderTarget.Dispose();
        ContextManager._postRenderTarget = new RenderTarget2D(device, (int)size.X, (int)size.Y, false, SurfaceFormat.Color, DepthFormat.Depth24, 0, RenderTargetUsage.PreserveContents);
        ContextManager._displayRenderTarget = new RenderTarget2D(device, (int)size.X, (int)size.Y, false, SurfaceFormat.Color, DepthFormat.Depth24, 0, RenderTargetUsage.PreserveContents);
        ContextManager._contextRenderViewport = new Viewport(0, 0, (int)size.X, (int)size.Y);
        ContextManager._contextRenderProjection = Matrix.CreateOrthographicOffCenter(0f, size.X, size.Y, 0f, 0f, 1f) * Matrix.CreateScale(1f, 1f, -1f);
        __instance._loadingAnimation.SetPosition(size / 2f);
        Renderer.Singleton.SetViewport();
        Plugin.Logger.LogInfo($"Picture is now {size.X}x{size.Y} for {__instance.CurrentContext?.GetType().Name}.");
    }

    // A level draws its markers, damage numbers and HUD into surfaces of its own that are made
    // once. Left at another width they get squeezed to fit, so they follow the picture too.
    private static void RemakeLevelSurfaces(Vector2 size)
    {
        var views = Scene2d._hudViews;
        if (views == null || views[0] == null || views[0].Width == (int)size.X) return;

        var device = Renderer.Singleton.GraphicsDevice;
        for (var i = 0; i < views.Length; i++)
        {
            views[i]?.Dispose();
            views[i] = new RenderTarget2D(device, (int)size.X, (int)size.Y, false, SurfaceFormat.Color, DepthFormat.Depth24, 0, RenderTargetUsage.PreserveContents);
            Scene2d._wipeTransitionViews[i]?.Dispose();
            Scene2d._wipeTransitionViews[i] = new RenderTarget2D(device, (int)size.X, (int)size.Y, false, SurfaceFormat.Color, DepthFormat.Depth24, 0, RenderTargetUsage.PreserveContents);
        }
        Plugin.Logger.LogInfo($"Level overlay surfaces remade at {size.X}x{size.Y}.");
    }

    private static bool _skippedIntro;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoScreen), nameof(LogoScreen.Init))]
    public static void LogoScreen_Init()
    {
        _skippedIntro = false;
    }

    // Goes from the first logo straight to the main menu, past the other logos and the intro
    // video. Like the game's own skip, it waits for the save file to finish loading.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(LogoScreen), nameof(LogoScreen.Tick))]
    public static bool LogoScreen_Tick(LogoScreen __instance)
    {
        if (!Plugin.SkipIntro.Value) return true;
        if (_skippedIntro) return false;

        var manager = ContextManager.Singleton;
        if (manager.Fadestate != FadeState.FadedIn || SaveSystemBase.Singleton.Loading) return true;

        _skippedIntro = true;
        AudioManagerBase.Singleton.StopSound(__instance.CurrentLogo.SFX);
        manager.SwitchToContext(GameSettings.Singleton.GameContextMainMenu, 0.1f, __instance.ClearColor);
        return false;
    }
}

// The window is always sized for the wide picture, so it doesn't change size between a menu and
// gameplay.
[HarmonyPatch]
public static class WindowSize
{
    public static IEnumerable<MethodBase> TargetMethods()
    {
        yield return AccessTools.Method(typeof(Renderer), nameof(Renderer.SetBackBuffer));
        yield return AccessTools.Method(typeof(Options), nameof(Options.ResolutionScaleChanged));
        yield return AccessTools.Method(typeof(Options), nameof(Options.RefreshResolution));
        yield return AccessTools.Method(typeof(Options), nameof(Options.ResetToDefaults));
    }

    public static void Prefix()
    {
        Patches.ForceWide++;
    }

    public static void Finalizer()
    {
        Patches.ForceWide--;
    }
}

// The gameplay picture is rounded up to an even width, so it can come out a fraction of a pixel
// wider than the screen's shape. The game then shrinks it to fit and leaves thin black lines at the
// top and bottom, so the picture is stretched by those few lines to fill the height.
[HarmonyPatch]
public static class FullHeight
{
    private static bool _logged;

    // Height of the picture on screen, when it falls short of the screen by less than a game pixel.
    private static bool ShortBy(Renderer renderer, out int screenHeight, out float pictureHeight)
    {
        screenHeight = renderer.GraphicsMgr?.PreferredBackBufferHeight ?? 0;
        pictureHeight = Patches.Stock.Y * renderer.GameScale;
        var gap = screenHeight - pictureHeight;
        return Patches.Active && gap > 0.01f && gap <= renderer.GameScale;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Renderer), nameof(Renderer.CreateDefaultViewPort))]
    public static void Viewport(Renderer __instance, ref Viewport __result)
    {
        if (!ShortBy(__instance, out var screenHeight, out _)) return;

        if (!_logged)
        {
            _logged = true;
            Plugin.Logger.LogInfo($"Picture stretched by {screenHeight - __result.Height} lines to fill the screen's height.");
        }
        __result.Y = 0;
        __result.Height = screenHeight;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Renderer), nameof(Renderer.GetViewportProjection))]
    public static void Projection(Renderer __instance, Viewport viewport, ref Matrix __result)
    {
        if (!ShortBy(__instance, out var screenHeight, out var pictureHeight) || viewport.Height != screenHeight) return;

        __result = Matrix.CreateOrthographicOffCenter(0f, viewport.Width, pictureHeight, 0f, 0f, 1f);
        __result.M33 = 1f;
    }

    // A level keeps its camera's size on screen in whole pixels, rounded down. At a scale that isn't
    // a whole number that loses the last row of the level, which then shows as a dark line.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(GameCamera2d), nameof(GameCamera2d.SetRenderView))]
    public static void CameraView(GameCamera2d __instance, int width, int height)
    {
        if (!Patches.Active) return;

        var scale = Renderer.Singleton.TotalScale;
        var view = __instance.RenderView;
        view.Width = (int)Math.Ceiling(width * scale - 0.01f);
        view.Height = (int)Math.Ceiling(height * scale - 0.01f);
        __instance.RenderView = view;
    }
}

// The in-level HUD (player panels, pause menu, results) is laid out for the stock picture, so it
// keeps that layout.
[HarmonyPatch]
public static class HudLayout
{
    public static IEnumerable<MethodBase> TargetMethods()
    {
        yield return AccessTools.Method(typeof(MainHUD), nameof(MainHUD.Init));
        yield return AccessTools.Method(typeof(MainHUD), nameof(MainHUD.Reset));
        yield return AccessTools.Method(typeof(MainHUD), nameof(MainHUD.Tick));
        yield return AccessTools.Method(typeof(MainHUD), nameof(MainHUD.Render));
        yield return AccessTools.Method(typeof(GameContextManager), nameof(GameContextManager.RenderBehindFade));
        yield return AccessTools.Method(typeof(Paris.Engine.Popup), nameof(Paris.Engine.Popup.PreparePopup));
        yield return AccessTools.Method(typeof(Paris.Engine.Popup), nameof(Paris.Engine.Popup.Tick));
        yield return AccessTools.Method(typeof(Paris.Engine.Popup), nameof(Paris.Engine.Popup.Render));
    }

    public static void Prefix()
    {
        Patches.Hud++;
    }

    public static void Finalizer()
    {
        Patches.Hud--;
    }
}

// Draws the HUD, and the popups and overlays that go on top of a level, in the middle of the wide
// picture.
[HarmonyPatch]
public static class HudDraw
{
    // How much wider the picture being drawn is than the stock one. Zero in menus.
    internal static int Extra => Patches.Active && ContextManager._displayRenderTarget != null ? Math.Max(0, ContextManager._displayRenderTarget.Width - (int)Patches.Stock.X) : 0;

    internal static Vector2 Shift => new Vector2(Extra / 2, 0f);

    public static IEnumerable<MethodBase> TargetMethods()
    {
        yield return AccessTools.Method(typeof(MainHUD), nameof(MainHUD.Render));
        yield return AccessTools.Method(typeof(GameContextManager), nameof(GameContextManager.RenderBehindFade));
        yield return AccessTools.Method(typeof(Paris.Engine.Popup), nameof(Paris.Engine.Popup.Render));
    }

    public static void Prefix(out Vector2 __state)
    {
        __state = Shift;
        Renderer.Singleton.Offset += __state;
    }

    public static void Finalizer(Vector2 __state)
    {
        Renderer.Singleton.Offset -= __state;
    }
}

// Speech bubbles and markers over characters belong to the level, not the HUD box, so they are
// drawn where the level is.
[HarmonyPatch]
public static class HudWorldParts
{
    public static IEnumerable<MethodBase> TargetMethods()
    {
        yield return AccessTools.Method(typeof(GameHUD), nameof(GameHUD.RenderGameObjectForHUD));
        yield return AccessTools.Method(typeof(DialogBubble), nameof(DialogBubble.Render));
    }

    public static void Prefix(out int __state)
    {
        __state = Patches.Hud;
        if (__state == 0) return;
        Patches.Hud = 0;
        Renderer.Singleton.Offset -= HudDraw.Shift;
    }

    public static void Finalizer(int __state)
    {
        if (__state == 0) return;
        Patches.Hud = __state;
        Renderer.Singleton.Offset += HudDraw.Shift;
    }
}

// A HUD box that fills the stock picture (the dimming behind the pause menu) is stretched to
// fill the wide one.
[HarmonyPatch(typeof(ColoredBoxControl), nameof(ColoredBoxControl.Render))]
public static class HudDim
{
    public static void Prefix(ColoredBoxControl __instance, out Rectangle? __state)
    {
        __state = null;
        if (Patches.Hud == 0) return;

        var box = __instance.Dimensions;
        if (box.X > 0 || box.Y > 0 || box.Right < Patches.Stock.X || box.Bottom < Patches.Stock.Y) return;

        var extra = HudDraw.Extra;
        if (extra == 0) return;

        __state = box;
        __instance.Dimensions = new Rectangle(box.X - extra / 2, box.Y, box.Width + extra + 1, box.Height);
    }

    public static void Finalizer(ColoredBoxControl __instance, Rectangle? __state)
    {
        if (__state.HasValue)
        {
            __instance.Dimensions = __state.Value;
        }
    }
}

// A fight locks the camera to a zone the size of the picture, placed by its left edge. Wide, that
// grows it to the right only, so it is moved back to sit centred on the stock zone, but kept
// inside the level (the camera can't go past the level's edge to reach it) and inside the boss's arena.
[HarmonyPatch(typeof(CameraBlockTrigger), nameof(CameraBlockTrigger.Zone), MethodType.Getter)]
public static class FightZone
{
    public static void Postfix(CameraBlockTrigger __instance, ref Rectangle __result)
    {
        if (!Patches.Active || !__instance.InstanceZone.IsEmpty) return;
        __result.X -= (__result.Width - (int)Patches.Stock.X) / 2;

        // The fight's own room: while a stage loads, the active room may be another one.
        var layer = __instance.Scene?.Playfield?.CollisionLayer;
        if (layer == null) return;
        var right = (int)(layer.Size.X * layer.TileScale);
        if (BossArena.RightEdge(__instance.Scene, out var edge))
        {
            right = Math.Min(right, (int)edge);
        }
        var left = (int)__instance.Position.X + __result.X;
        if (left + __result.Width > right)
        {
            __result.X -= left + __result.Width - right;
            left = (int)__instance.Position.X + __result.X;
        }
        if (left < 0)
        {
            __result.X -= left;
        }
    }
}

// Some boss rooms have no artwork past the right edge of the boss's arena, though the level carries
// on. The stock picture never goes further than that edge, so the wide one stops there too until
// the boss is beaten.
[HarmonyPatch(typeof(Paris.Game.Camera.BeatEmUpCamera), nameof(Paris.Game.Camera.BeatEmUpCamera.ClampPositionToBoundaries))]
public static class BossArena
{
    private static Scene2d _scene;
    private static CameraBlockTrigger _fight;

    public static void Postfix(Paris.Game.Camera.BeatEmUpCamera __instance, ref Vector3 __result)
    {
        if (!Patches.Active || !RightEdge(Scene2d.Active, out var edge)) return;

        var furthest = edge - __instance.Size.X / __instance.Zoom;
        if (furthest >= 0f && __result.X > furthest)
        {
            __result.X = furthest;
        }
    }

    // Right edge of the stock arena of the boss in this room, while its fight isn't over.
    internal static bool RightEdge(Scene2d scene, out float edge)
    {
        edge = 0f;
        if (scene == null) return false;

        var fight = _fight;
        if (scene != _scene)
        {
            fight = FindFight(scene);
            // The room's objects aren't all there until the stage has loaded, so the answer is only kept after.
            if (ContextManager.Singleton != null && !ContextManager.Singleton.Loading)
            {
                _scene = scene;
                _fight = fight;
                if (fight != null)
                {
                    Plugin.Logger.LogInfo($"Boss arena ends at x {fight.Position.X + Patches.Stock.X}.");
                }
            }
        }
        if (fight == null || fight._fsm.CurrentStateName == nameof(CameraBlockTrigger.StateDone)) return false;

        edge = fight.Position.X + Patches.Stock.X;
        return true;
    }

    // The fight whose stock zone the boss stands in.
    private static CameraBlockTrigger FindFight(Scene2d scene)
    {
        var objects = scene.GameObject2dList.Select(e => e.GameObject).ToList();
        var boss = objects.OfType<Paris.Game.Actor.Boss>().FirstOrDefault();
        if (boss == null) return null;

        return objects.OfType<CameraBlockTrigger>().FirstOrDefault(f => f.InstanceZone.IsEmpty && boss.Position2D.X >= f.Position.X && boss.Position2D.X <= f.Position.X + Patches.Stock.X);
    }
}

// UI Aspect: the HUD is laid out for the stock picture and drawn in the middle of the wide one.
// This moves the parts that belong at its edges (player panels, the GO arrow, the challenge
// banner, the results banner) out to the edges of the chosen width. Full-screen parts such as the pause menu stay put.
[HarmonyPatch(typeof(MainHUD), nameof(MainHUD.Render))]
public static class HudSpread
{
    // Where each part sits in the stock game, noted the first time it is seen.
    private static readonly System.Runtime.CompilerServices.ConditionalWeakTable<MenuObject, object> StockX = new();
    private static float _logged = -1f;

    public static void Prefix(MainHUD __instance)
    {
        if (!Patches.Active || __instance._hud == null) return;

        var extra = Plugin.UiWidth() - Patches.Stock.X;
        var panels = __instance._playerPanels?.Children;
        if (panels != null && panels.Count > 1)
        {
            for (var i = 0; i < panels.Count; i++)
            {
                Place(panels[i] as MenuObject, -extra / 2f + extra * i / (panels.Count - 1));
            }
        }
        Place(__instance._goArrowAnim, extra / 2f);
        Place(__instance._challengeUpdateGroup, -extra / 2f);

        // The MISSION CLEAR / GAME OVER banner starts at the left edge, but no further out than 21:9 so
        // it stays in view on wider screens. BannerEdge fills in the bar from the screen's edge.
        var results = __instance._endResultHUD;
        if (results != null && results._endResult.Visible)
        {
            var banner = BannerSpread() / 2f;
            BannerEdge.Banner = results._endResult.GetChildObject("HeaderBanner") as MenuObject;
            Place(BannerEdge.Banner, -banner);
            Place(results._missionClear, -banner);
            Place(results._gameOver, -banner);
        }

        if (_logged == extra) return;
        _logged = extra;
        if (panels == null || panels.Count < 2)
        {
            Plugin.Logger.LogWarning("Player panels not found in the HUD, UI Aspect can't place them.");
        }
        Plugin.Logger.LogInfo($"HUD set to {Plugin.UiWidth()} wide.");
    }

    // How far the banners that belong at the edges spread: as UI Aspect says, up to 21:9.
    internal static float BannerSpread()
    {
        return Math.Min(Plugin.UiWidth(), (float)Math.Round(Patches.Stock.Y * 21f / 9f)) - Patches.Stock.X;
    }

    internal static void Place(MenuObject part, float offset)
    {
        if (part == null) return;

        var stock = (float)StockX.GetValue(part, p => p.Position.X);
        var wanted = stock + (float)Math.Round(offset);
        if (part.Position.X == wanted) return;
        part.Position = new Vector3(wanted, part.Position.Y, part.Position.Z);
    }
}

// Menus stay 16:9 and their artwork is only that wide, so the bars beside them are filled with a
// blurred, darkened copy of the menu itself. It uses the last finished frame, drawn before the
// game puts the sharp picture on top.
[HarmonyPatch(typeof(ContextManager), nameof(ContextManager.Render))]
public static class MenuSides
{
    private static SpriteBatch _batch;
    private static RenderTarget2D _small;
    private static readonly Color Dim = new(90, 90, 90);

    [HarmonyPriority(Priority.Last)]
    public static void Prefix(ContextManager __instance)
    {
        var picture = ContextManager._displayRenderTarget;
        if (!Patches.Active || picture == null || __instance.EditorMode || __instance.HasCustomRenderPass) return;
        if (picture.Width >= (int)Patches.Wide.X) return;

        var device = Renderer.Singleton.GraphicsDevice;
        _batch ??= new SpriteBatch(device);
        _small ??= new RenderTarget2D(device, picture.Width / 8, picture.Height / 8);

        // Shrinking it first is what blurs it.
        var view = device.Viewport;
        device.SetRenderTarget(_small);
        _batch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.LinearClamp, DepthStencilState.None, RasterizerState.CullNone);
        _batch.Draw(picture, new Rectangle(0, 0, _small.Width, _small.Height), Color.White);
        _batch.End();
        device.SetRenderTarget(null);

        var width = device.PresentationParameters.BackBufferWidth;
        var height = device.PresentationParameters.BackBufferHeight;
        var zoom = Math.Max((float)width / picture.Width, (float)height / picture.Height);
        var w = (int)Math.Ceiling(picture.Width * zoom);
        var h = (int)Math.Ceiling(picture.Height * zoom);
        device.Viewport = new Viewport(0, 0, width, height);
        _batch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.LinearClamp, DepthStencilState.None, RasterizerState.CullNone);
        _batch.Draw(_small, new Rectangle((width - w) / 2, (height - h) / 2, w, h), Dim);
        _batch.End();
        device.Viewport = view;
    }
}

// The black bars of a boss intro are artwork made for the stock picture, with the boss's name at
// the left end and a corner piece at the right. The two pieces go to the edges of the HUD width
// like the player panels, and plain bar is drawn across the whole picture behind them.
[HarmonyPatch(typeof(MainHUD), nameof(MainHUD.Render))]
public static class BossIntroBars
{
    private const int BarHeight = 32;
    private const int LineHeight = 2;
    private static readonly Color Line = new(194, 31, 45);

    // After the HUD has been moved into the middle of the picture.
    [HarmonyPriority(Priority.Low)]
    public static void Prefix(MainHUD __instance)
    {
        var extra = HudDraw.Extra;
        if (extra == 0 || __instance._bossIntro == null || !__instance._bossIntro.Visible) return;

        var spread = HudSpread.BannerSpread();
        HudSpread.Place(__instance._letterboxTop, -spread / 2f);
        HudSpread.Place(__instance._letterboxBottom, spread / 2f);

        var left = -extra / 2 - 1;
        var width = (int)Patches.Stock.X + extra + 2;
        var height = (int)Patches.Stock.Y;
        var top = (int)Math.Round(__instance._letterboxTop.Position.Y) + BarHeight;
        var bottom = height - BarHeight + (int)Math.Round(__instance._letterboxBottom.Position.Y);
        if (top > 0)
        {
            Renderer.Singleton.DrawBox(new Rectangle(left, 0, width, top - LineHeight), Color.Black);
            Renderer.Singleton.DrawBox(new Rectangle(left, top - LineHeight, width, LineHeight), Line);
        }
        if (bottom < height)
        {
            Renderer.Singleton.DrawBox(new Rectangle(left, bottom, width, LineHeight), Line);
            Renderer.Singleton.DrawBox(new Rectangle(left, bottom + LineHeight, width, height - bottom - LineHeight), Color.Black);
        }
    }
}

// The results banner is artwork whose left end is meant to touch the screen's edge. Where it has been
// moved in from the edge, a plain column from the middle of it is stretched out to the edge first.
[HarmonyPatch(typeof(AnimatedObjectControl), nameof(AnimatedObjectControl.Render))]
public static class BannerEdge
{
    internal static MenuObject Banner;

    public static void Prefix(AnimatedObjectControl __instance)
    {
        if (__instance != Banner || !__instance.Visible || __instance.Animator.AnimationData == null) return;

        var frame = __instance.Animator.CurrentFrame;
        var scale = __instance.Scale;
        var at = __instance.Position2D;
        var edge = -HudDraw.Extra / 2f - 1f;
        // One pixel into the banner, so no gap shows between the two.
        var width = at.X + frame.Pos.X * scale + 1f - edge;
        if (width <= 0f || frame.Rect.Width < 2) return;

        var source = frame.Rect.Origin2D() + new Vector2(frame.Rect.Width / 2, 0f);
        var height = frame.Rect.Height;
        Renderer.Singleton.DrawTexture(__instance.Animator.AnimationData.Textures[0], source, new Vector2(1f, height), new Vector2(edge, at.Y), new Vector2(width, height * scale), 0f, new Vector2(0f, -frame.Pos.Y), SpriteEffects.None, __instance.Animator.AnimColor, __instance.GetRenderPriority());
    }
}
// Exclusive full screen is swapped for borderless full screen, which looks the same and switches
// away from the game cleanly. It is also taken out of the Window Mode list in the game's options.
[HarmonyPatch]
public static class NoExclusiveFullScreen
{
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Renderer), nameof(Renderer.DisplayMode), MethodType.Setter)]
    public static void DisplayMode(ref WindowDisplayMode value)
    {
        if (value == WindowDisplayMode.ExclusiveFullscreen)
        {
            value = WindowDisplayMode.BorderlessFullscreen;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Paris.Game.Menu.Options), nameof(Paris.Game.Menu.Options.SetupOptions))]
    public static void WindowModeList(Paris.Game.Menu.Options __instance)
    {
        var modes = __instance._windowMode?._optionsLocID;
        if (modes == null || modes.Count <= (int)WindowDisplayMode.ExclusiveFullscreen) return;

        modes.RemoveAt((int)WindowDisplayMode.ExclusiveFullscreen);
    }
}

// Ctrl+U steps the UI Aspect setting, since this game has no in-game settings window for it.
[HarmonyPatch(typeof(ContextManager), nameof(ContextManager.Tick))]
public static class UiAspectKey
{
    private static bool _held;

    public static void Postfix()
    {
        var keys = Microsoft.Xna.Framework.Input.Keyboard.GetState();
        var down = keys.IsKeyDown(Microsoft.Xna.Framework.Input.Keys.U) && (keys.IsKeyDown(Microsoft.Xna.Framework.Input.Keys.LeftControl) || keys.IsKeyDown(Microsoft.Xna.Framework.Input.Keys.RightControl));
        if (down && !_held)
        {
            Plugin.NextUiAspect();
        }
        _held = down;
    }
}