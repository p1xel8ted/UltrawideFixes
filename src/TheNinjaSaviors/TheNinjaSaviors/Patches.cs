namespace TheNinjaSaviors;

[HarmonyPatch]
public static class Patches
{
    private const float NativeAspect = 16f / 9f;
    private const int NativeWidth = 426;
    private const float NativeHalfWidth = NativeWidth / 2f;

    // The furthest the player can walk from the middle of the picture in the original game.
    private const float NativeBorder = 197f;

    // The size the game's menus were laid out for.
    private const float MenuWidth = 800f;
    private const float MenuHeight = 600f;

    // The game's black side bars start here, in its own 1920x1080 layout.
    private const float BarEdge = 960f;
    private const float BarHidden = 100000f;
    private const float BarUnitsPerPixel = 4f;

    private const int BackgroundPageWidth = 256;

    // How fast the view slides over when a stage opens up more room, in game pixels per frame at 60 fps.
    private const float PanSpeed = 3f;

    private static RenderTexture _picture;
    private static bool _pictureMissing;
    private static int _pictureWidth = NativeWidth;

    private static GameObject _bars;
    private static RectTransform _barLeft;
    private static RectTransform _barRight;
    private static bool _barsMissing;

    private static IntPtr _stage;
    private static float _seenMin;
    private static float _seenMax;
    private static bool _panning;
    private static float _shift;
    private static float _voidLeft;
    private static float _voidRight;
    private static Border _playerBorder;
    private static Border _enemyBorder;
    private static readonly float[] FadeWidths = new float[3];
    private static readonly List<BGScroll> Layers = [];
    private static readonly List<Renderer[]> LayerImages = [];
    private static readonly List<float> LayerPlaces = [];

    private static Renderer _backdrop;
    private static float _backdropWidth;
    private static float _backdropRepeat;

    private static float ScreenAspect => Screen.width / (float)Screen.height;
    // The widest the picture may go, from the UI Aspect setting. Zero means as wide as the screen.
    private static float _widestAspect;
    private static float PictureAspect => _widestAspect > 0f ? Mathf.Min(_widestAspect, ScreenAspect) : ScreenAspect;

    internal static void UiAspectChanged()
    {
        _widestAspect = Plugin.UiAspect.Value == "Auto" ? 0f : AspectOf(Plugin.UiAspect.Value);
    }

    internal static int MonitorWidth => Display.main.systemWidth;
    internal static int MonitorHeight => Display.main.systemHeight;

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    private static float Wider => Mathf.Max(1f, ScreenAspect / NativeAspect);

    // How many more game pixels there are on each side of the picture than in the original.
    private static float Extra => (_pictureWidth - NativeWidth) / 2f;

    // How much further than in the original the visible stage reaches on each side of the game's camera. It allows
    // for the view sitting off the camera and for any part hidden under the side bars.
    private static float MoreLeft => Mathf.Max(0f, Extra - Shift - _voidLeft);
    private static float MoreRight => Mathf.Max(0f, Extra + Shift - _voidRight);

    // How far the drawn view sits from where the game has its camera.
    private static float Shift => Mathf.Round(_shift);

    private struct Border
    {
        public float RawLeft, SetLeft, RawRight, SetRight;

        public static Border Unknown => new() { RawLeft = float.NaN, SetLeft = float.NaN, RawRight = float.NaN, SetRight = float.NaN };
    }

    // The game draws everything into one small picture, then sizes that picture on screen every frame from its own
    // Display options. This makes the picture as wide as the screen.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(Common), nameof(Common.Update))]
    public static void Common_Update(Common __instance)
    {
        var quad = __instance.m_DipsQuad;
        if (!quad) return;

        var scale = quad.transform.localScale;
        var wanted = scale.y * PictureAspect;
        var width = NativeWidth;
        if (wanted > scale.x + 0.01f)
        {
            width = Mathf.CeilToInt(NativeWidth * wanted / scale.x / 2f - 0.01f) * 2;
        }

        FitPicture(quad, width);
        if (_pictureWidth != NativeWidth)
        {
            quad.transform.localScale = new Vector3(scale.x * _pictureWidth / NativeWidth, scale.y, scale.z);
        }

        FitBackdrop(quad.transform.parent);
        FitBars(__instance, scale.x / NativeWidth);
        WatchStage();
    }

    // With the game's Screen Size option below 100 a patterned backdrop shows around the picture. It is only as wide
    // as a 16:9 screen, so stretch it across and carry its pattern on mirrored at either side.
    private static void FitBackdrop(Transform masterCamera)
    {
        if (!_backdrop)
        {
            var found = masterCamera ? masterCamera.Find("BorderQuad") : null;
            if (!found) return;

            _backdrop = found.GetComponent<Renderer>();
            if (!_backdrop) return;

            _backdropWidth = found.localScale.x;
            _backdropRepeat = _backdrop.material.mainTextureScale.x;
        }

        var width = _backdropWidth * Wider;
        var size = _backdrop.transform.localScale;
        if (Mathf.Abs(size.x - width) < 0.01f) return;

        _backdrop.transform.localScale = new Vector3(width, size.y, size.z);
        var material = _backdrop.material;
        material.mainTexture.wrapModeU = TextureWrapMode.Mirror;
        material.mainTextureScale = new Vector2(_backdropRepeat * Wider, material.mainTextureScale.y);
        material.mainTextureOffset = new Vector2(_backdropRepeat * (1f - Wider) / 2f, material.mainTextureOffset.y);
    }

    private static void FitPicture(Renderer quad, int width)
    {
        if (!_picture)
        {
            if (_pictureMissing) return;

            var material = quad.sharedMaterial;
            var texture = material ? material.mainTexture : null;
            _picture = texture ? texture.TryCast<RenderTexture>() : null;
            if (!_picture)
            {
                _pictureMissing = true;
                Plugin.Logger.LogWarning("The game's picture was not found, so it stays 16:9.");
                return;
            }
        }

        if (_picture.width != width)
        {
            _picture.Release();
            _picture.width = width;
            _picture.Create();
            Plugin.Logger.LogInfo($"Picture is now {_picture.width}x{_picture.height}.");
        }

        _pictureWidth = width;
    }

    // The game hides everything outside 16:9 with black bars of its own. Menus were drawn for 16:9, so the bars stay
    // there. In a stage they only cover the part of the view that is past the end of the stage.
    private static void FitBars(Common common, float unitsPerPixel)
    {
        if (!_bars)
        {
            if (_barsMissing) return;

            var found = common.transform.root.Find("Canvas/LetterBox");
            var left = found ? found.Find("Left") : null;
            var right = found ? found.Find("Right") : null;
            if (!left || !right)
            {
                _barsMissing = true;
                Plugin.Logger.LogWarning("The game's black side bars were not found.");
                return;
            }

            _bars = found.gameObject;
            _barLeft = left.GetComponent<RectTransform>();
            _barRight = right.GetComponent<RectTransform>();

            // The bars are too short to reach the edge of a very wide screen.
            _barLeft.sizeDelta = new Vector2(BarHidden, _barLeft.sizeDelta.y);
            _barRight.sizeDelta = new Vector2(BarHidden, _barRight.sizeDelta.y);
        }

        var leftEdge = BarEdge;
        var rightEdge = BarEdge;
        if (_pictureWidth != NativeWidth && InStage)
        {
            var pixel = unitsPerPixel * BarUnitsPerPixel;
            var edge = _pictureWidth / 2f * pixel;
            leftEdge = _voidLeft > 0f ? edge - _voidLeft * pixel : BarHidden;
            rightEdge = _voidRight > 0f ? edge - _voidRight * pixel : BarHidden;
        }

        if (_barLeft.anchoredPosition.x != -leftEdge)
        {
            _barLeft.anchoredPosition = new Vector2(-leftEdge, _barLeft.anchoredPosition.y);
        }

        if (_barRight.anchoredPosition.x != rightEdge)
        {
            _barRight.anchoredPosition = new Vector2(rightEdge, _barRight.anchoredPosition.y);
        }
    }

    private static bool InStage
    {
        get
        {
            var game = GameMain.m_Instance;
            return game && game.Pointer == _stage && game.m_GameCamera && game.m_GameCamera.isActiveAndEnabled;
        }
    }

    // Puts the view mover on each new stage's camera.
    private static void WatchStage()
    {
        var game = GameMain.m_Instance;
        if (!game || !game.m_GameCamera) return;
        if (game.m_GameCamera.GetComponent<StageView>()) return;
        game.m_GameCamera.gameObject.AddComponent<StageView>();
    }

    // Runs just before the stage is drawn. The game's own camera is left where the game put it, because stage scripts
    // wait for it to reach certain spots. Only the drawn view moves, so it never shows past the ends of the stage.
    internal static void FitStage(Camera camera)
    {
        var game = GameMain.m_Instance;
        if (!game || game.m_GameCamera != camera) return;

        var extra = Extra;
        var min = game.m_CameraLimitMin.x;
        var max = game.m_CameraLimitMax.x;
        var x = camera.transform.position.x;

        if (game.Pointer != _stage)
        {
            _stage = game.Pointer;
            _seenMin = float.MaxValue;
            _seenMax = float.MinValue;
            _playerBorder = Border.Unknown;
            _enemyBorder = Border.Unknown;
            RememberFades(game);
        }

        // A jump to limits that don't touch the old ones is a different part of the stage.
        var fresh = min > _seenMax || max < _seenMin;
        if (fresh)
        {
            _seenMin = min;
            _seenMax = max;
        }
        else if (min < _seenMin || max > _seenMax)
        {
            _seenMin = Mathf.Min(_seenMin, min);
            _seenMax = Mathf.Max(_seenMax, max);
            _panning = true;
        }

        var known = x >= _seenMin && x <= _seenMax;
        var centre = x;
        if (known)
        {
            var low = _seenMin + extra;
            var high = _seenMax - extra;
            centre = low > high ? Mathf.Round((_seenMin + _seenMax) / 2f) : Mathf.Clamp(x, low, high);
        }

        var shift = centre - x;
        if (fresh || !_panning)
        {
            _shift = shift;
            _panning = false;
        }
        else
        {
            _shift = Mathf.MoveTowards(_shift, shift, PanSpeed * 60f * Time.deltaTime);
            _panning = _shift != shift;
        }

        var half = NativeHalfWidth + extra;
        camera.ResetWorldToCameraMatrix();
        if (Shift != 0f)
        {
            var view = camera.worldToCameraMatrix;
            view.m03 -= Shift * view.m00;
            view.m13 -= Shift * view.m10;
            view.m23 -= Shift * view.m20;
            camera.worldToCameraMatrix = view;
        }

        var drawn = x + Shift;
        _voidLeft = known ? Mathf.Max(0f, _seenMin - NativeHalfWidth - (drawn - half)) : 0f;
        _voidRight = known ? Mathf.Max(0f, drawn + half - (_seenMax + NativeHalfWidth)) : 0f;

        if (known && extra > 0f)
        {
            MoveLayers(x + Shift - half, x + Shift + half);
        }

        MoveBorder(game.m_PlayerBorderX, ref _playerBorder);
        MoveBorder(game.m_EnemyBorderX, ref _enemyBorder);
        WidenFade(game.m_FlashQuad, 0);
        WidenFade(game.m_MaskFade, 1);
        WidenFade(game.m_GameOverMaskFade, 2);
    }

    // Far background layers slide along at a fraction of the camera's speed, and the game has just placed them for
    // its own camera. Place them for the middle of the view instead. A layer that is one long image is then slid back
    // if that would leave the view looking past its end.
    private static void MoveLayers(float viewLeft, float viewRight)
    {
        LayerPlaces.Clear();
        for (var i = Layers.Count - 1; i >= 0; i--)
        {
            if (!Layers[i])
            {
                Layers.RemoveAt(i);
                LayerImages.RemoveAt(i);
            }
        }

        for (var i = 0; i < Layers.Count; i++)
        {
            var layer = Layers[i];
            var place = layer.transform.position.x;
            if (layer.m_ScrollScale <= 0f || !layer.isActiveAndEnabled)
            {
                LayerPlaces.Add(place);
                continue;
            }

            var move = Mathf.Round(Shift * layer.m_ScrollScale);
            var left = float.MaxValue;
            var right = float.MinValue;
            foreach (var image in LayerImages[i])
            {
                if (!image) continue;
                left = Mathf.Min(left, image.bounds.min.x + move);
                right = Mathf.Max(right, image.bounds.max.x + move);
            }

            if (right - left >= viewRight - viewLeft)
            {
                move += Mathf.Min(0f, viewLeft - left) + Mathf.Max(0f, viewRight - right);
            }

            LayerPlaces.Add(place + move);
        }

        // Layers can sit inside other layers, so moving one drags the ones inside it. Going over them twice leaves
        // every one where it was meant to be.
        for (var pass = 0; pass < 2; pass++)
        {
            for (var i = 0; i < Layers.Count; i++)
            {
                var spot = Layers[i].transform.position;
                if (spot.x == LayerPlaces[i]) continue;
                Layers[i].transform.position = new Vector3(LayerPlaces[i], spot.y, spot.z);
            }
        }
    }

    // The walls that keep players and enemies on screen are measured from the game's camera. A wall at the edge of
    // the original picture moves out to the edge of the wider one. Stages change the walls as they go, so the game's
    // own number is remembered each time it changes.
    private static void MoveBorder(GameMain.GameScroll border, ref Border memory)
    {
        if (border == null) return;

        if (border.m_TgtL != memory.SetLeft)
        {
            memory.RawLeft = border.m_TgtL;
        }

        if (border.m_TgtR != memory.SetRight)
        {
            memory.RawRight = border.m_TgtR;
        }

        memory.SetLeft = memory.RawLeft <= -NativeBorder + 0.5f ? memory.RawLeft - MoreLeft : memory.RawLeft;
        memory.SetRight = memory.RawRight >= NativeBorder - 0.5f ? memory.RawRight + MoreRight : memory.RawRight;
        border.m_TgtL = memory.SetLeft;
        border.m_TgtR = memory.SetRight;
    }

    private static void RememberFades(GameMain game)
    {
        FadeWidths[0] = game.m_FlashQuad ? game.m_FlashQuad.transform.localScale.x : 0f;
        FadeWidths[1] = game.m_MaskFade ? game.m_MaskFade.transform.localScale.x : 0f;
        FadeWidths[2] = game.m_GameOverMaskFade ? game.m_GameOverMaskFade.transform.localScale.x : 0f;
    }

    // The flash and fade covers are only as wide as the original picture.
    private static void WidenFade(MeshRenderer fade, int index)
    {
        if (!fade || FadeWidths[index] == 0f) return;

        var scale = fade.transform.localScale;
        var wide = FadeWidths[index] * _pictureWidth / NativeWidth;
        if (scale.x == wide) return;
        fade.transform.localScale = new Vector3(wide, scale.y, scale.z);
    }

    // Far background layers slide with the camera and are only long enough for a 16:9 view. The game already draws
    // them as a repeating strip, so start the strip further left and repeat it more times.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(BGScroll), nameof(BGScroll.Start))]
    public static void BGScroll_Start(BGScroll __instance)
    {
        Layers.Add(__instance);
        LayerImages.Add(__instance.GetComponentsInChildren<Renderer>(true));
        var layer = __instance.GetComponent<SFCGScreenRenderer>();
        if (Extra <= 0f || !layer || !layer.m_ScreenAsset) return;

        var length = layer.m_ScreenAsset.PageInScreenW * BackgroundPageWidth;
        if (length <= 0) return;

        var more = Mathf.CeilToInt(2f * Extra / length);
        var start = __instance.m_StartPos;
        __instance.m_StartPos = new Vector3(start.x - more * length, start.y, start.z);
        layer.m_LoopX += more * 2;
    }

    // Enemies that are sent in from just off screen would otherwise appear inside the wider view.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(nwObjEnemy), nameof(nwObjEnemy.Gen))]
    public static void nwObjEnemy_Gen(ref Vector3 CameraOfs)
    {
        if (CameraOfs.x >= NativeHalfWidth)
        {
            CameraOfs.x += MoreRight;
        }
        else if (CameraOfs.x <= -NativeHalfWidth)
        {
            CameraOfs.x -= MoreLeft;
        }
    }

    // Waiting enemies wake up when they are 250 pixels from the camera, which is just off screen in the original.
    // Moving the enemy closer for the length of the check makes it wake the same distance outside the wider view.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(nwObjZako), nameof(nwObjZako.StepScreenOut))]
    public static void nwObjZako_StepScreenOut_Prefix(nwObjZako __instance, out float __state)
    {
        __state = float.NaN;
        var game = GameMain.m_Instance;
        if (Extra <= 0f || !game || !game.m_GameCamera) return;

        var camera = game.m_GameCamera.transform.position.x;
        var position = __instance.m_Pos;
        var distance = position.x - camera;
        __state = position.x;
        position.x = distance > 0f ? camera + Mathf.Max(0f, distance - MoreRight) : camera + Mathf.Min(0f, distance + MoreLeft);
        __instance.m_Pos = position;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(nwObjZako), nameof(nwObjZako.StepScreenOut))]
    public static void nwObjZako_StepScreenOut_Postfix(nwObjZako __instance, float __state)
    {
        if (float.IsNaN(__state)) return;

        var position = __instance.m_Pos;
        position.x = __state;
        __instance.m_Pos = position;
    }

    // The game boxes the final picture to 16:9. Tell it the box is as wide as the screen.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(AspectCamera), nameof(AspectCamera.Update))]
    public static void AspectCamera_Update(AspectCamera __instance)
    {
        __instance.width = __instance.height * Mathf.Max(ScreenAspect, NativeAspect);
    }

    // The game's menu text scales with the screen's width, so on a wide screen it would come out too big.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CanvasScaler), nameof(CanvasScaler.HandleScaleWithScreenSize))]
    public static void CanvasScaler_HandleScaleWithScreenSize(CanvasScaler __instance)
    {
        if (__instance.screenMatchMode != CanvasScaler.ScreenMatchMode.MatchWidthOrHeight || __instance.matchWidthOrHeight != 0f) return;

        var reference = __instance.referenceResolution;
        if (reference.y != MenuHeight) return;

        var width = MenuWidth * Wider;
        if (Mathf.Abs(reference.x - width) < 0.01f) return;
        __instance.referenceResolution = new Vector2(width, MenuHeight);
    }

    // The game's resolution list only has what the graphics driver reports. Make sure the monitor's own size is in it.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(OptionMenuPanelScreen), nameof(OptionMenuPanelScreen.GetResolutions))]
    public static void OptionMenuPanelScreen_GetResolutions(Il2CppSystem.Collections.Generic.List<Resolution> __result)
    {
        if (__result == null) return;

        foreach (var entry in __result)
        {
            if (entry.width == MonitorWidth && entry.height == MonitorHeight) return;
        }

        __result.Add(new Resolution { width = MonitorWidth, height = MonitorHeight });
        Plugin.Logger.LogInfo($"Added {MonitorWidth}x{MonitorHeight} to the game's resolution list.");
    }

    // The logo screen counts through its steps; send it straight to the one that leaves for the title screen.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(MakerLogo), nameof(MakerLogo.Update))]
    public static void MakerLogo_Update(MakerLogo __instance)
    {
        if (!Plugin.SkipIntroLogos.Value) return;
        if (__instance.m_Step >= MakerLogo.Step.Exit) return;

        if (!UnityEngine.Rendering.SplashScreen.isFinished)
        {
            UnityEngine.Rendering.SplashScreen.Stop(UnityEngine.Rendering.SplashScreen.StopBehavior.StopImmediate);
        }

        __instance.m_Step = MakerLogo.Step.Exit;
    }
}
