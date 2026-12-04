using System.Globalization;
using SenseGame.GameOptions;

namespace AILimit;

[HarmonyPatch]
public static class Patches
{
    private const string ResolutionIndexKey = "GameOptions.Graphics.ResolutionIndex";

    private const int ArrayHeaderSize = 0x20;
    private const int PageSize = 0x10;
    private const int PageDurationOffset = 0x08;

    private const float NativeAspect = 16f / 9f;

    // Header and footer strips the fix has widened, with the width scale the game gave them.
    private static readonly Dictionary<int, (Transform strip, float scale)> Strips = new();

    private const float HudWidth = 3840f;
    private const float HudHeight = 2160f;

    // The parts of the HUD that sit off to one side, and which side. Everything else is centred.
    private static readonly (string path, int side)[] HudSides =
    [
        ("SmallUIGroup/BattleUI/Cash", -1),
        ("SmallUIGroup/BattleUI/PartnerHpList", -1),
        ("PreciseUIGroup/ItemGetCanvas", 1),
        ("PreciseUIGroup/TutorialSide", -1),
        ("HUD_AreaInfo", 1),
        (TutorialPanel, -1)
    ];

    private const string TutorialPanel = "HUD_TutorialView";

    // The tutorial panel is a solid dark picture made to run off the left of the screen.
    // When it is not at the edge, a strip of the same colour covers the gap beside it.
    private static readonly Color32 TutorialPanelColour = new(11, 11, 11, 255);
    private static RectTransform _tutorialFill;

    // Those parts once found, with the position the game gave them.
    private static readonly List<(RectTransform part, float x, float side)> HudParts = [];

    // Darkened backdrops that are widened to the screen, with the width the game gave them
    // and where it put the things drawn on top.
    private static readonly List<(RectTransform box, float width, List<(RectTransform piece, float x, float width)> pieces)> Backdrops = [];

    // How far from the middle of the HUD, in its own units, a slot piece has to sit to count as a side piece.
    private const float SideDistance = 500f;

    private static int MonitorWidth => Display.main.systemWidth;
    private static int MonitorHeight => Display.main.systemHeight;

    private static IntPtr _resolutionList;
    private static int _cameraManagerId;
    private static float _gameFov;
    private static bool _fovChangeWasRunning;

    private static float FovScale => 1f + Plugin.FieldOfView.Value / 100f;

    // The game's resolution list always offers the monitor's own size. It is added to the end,
    // and taken off again if the game already had it, so the game's own entries keep their places.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ResolutionManager), "get_Resolutions")]
    public static void ResolutionManager_Resolutions(Il2CppSystem.Collections.Generic.List<Resolution> __result)
    {
        if (__result == null || __result.Pointer == _resolutionList) return;

        _resolutionList = __result.Pointer;
        var width = MonitorWidth;
        var height = MonitorHeight;
        __result.Add(new Resolution { width = width, height = height, refreshRateRatio = Screen.currentResolution.refreshRateRatio });
        for (var i = 0; i < __result.Count - 1; i++)
        {
            if (__result[i].width != width || __result[i].height != height) continue;

            __result.RemoveAt(__result.Count - 1);
            return;
        }

        Plugin.Logger.LogInfo($"Added {width}x{height} to the game's resolution list.");
    }

    // On its first run the game picks 1920x1080 whatever the monitor is. Switch its own resolution
    // setting to the monitor's size once, when the title screen comes up.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(TitleView), nameof(TitleView.OnShow))]
    public static void TitleView_OnShow(TitleView __instance)
    {
        StretchStrips(__instance.gameObject);

        if (Plugin.MonitorResolutionSet.Value) return;

        var width = MonitorWidth;
        var height = MonitorHeight;
        var list = ResolutionManager.Resolutions;
        var index = -1;
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i].width == width && list[i].height == height) index = i;
        }

        if (index < 0)
        {
            Plugin.Logger.LogWarning($"First run: {width}x{height} is not in the game's resolution list.");
            return;
        }

        Plugin.MonitorResolutionSet.Value = true;
        if (Screen.width == width && Screen.height == height) return;

        PlayerPrefs.SetInt(ResolutionIndexKey, index);
        ResolutionManager.Instance.SetResolution(index);
        Plugin.Logger.LogInfo($"First run: resolution set to {width}x{height}.");
    }

    // A menu has just been created, either to show now or to keep ready.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(ViewManager.__c__DisplayClass10_0), nameof(ViewManager.__c__DisplayClass10_0._Show_b__0))]
    [HarmonyPatch(typeof(ViewManager.__c__DisplayClass9_0), nameof(ViewManager.__c__DisplayClass9_0._AddCapacity_b__0))]
    public static void ViewManager_Show(GameObject handle)
    {
        StretchStrips(handle);
    }

    // Menus are a 16:9 panel in the middle. The plain strips across their top and bottom
    // are widened to reach the edges of the screen.
    private static void StretchStrips(GameObject view)
    {
        if (!view) return;

        FindHudParts(view);
        FindBackdrop(view);

        foreach (var c in view.GetComponentsInChildren(Il2CppType.Of<Transform>(), true))
        {
            var t = c.TryCast<Transform>();
            if (!t || !t.parent) continue;
            if (!IsStrip(t) && !IsDarkening(t, view.transform)) continue;

            Strips.TryAdd(t.GetInstanceID(), (t, t.localScale.x));
        }
    }

    private static bool IsStrip(Transform t)
    {
        return t.name == "Bg" && t.parent.name is ("Header" or "HeaderSimple" or "Footer");
    }

    // The plain darkening a menu or a confirm box lays over the picture, which the game makes 16:9.
    private static bool IsDarkening(Transform t, Transform view)
    {
        if (t.childCount > 0) return false;
        if (t.name != "BigBG" && (t.name != "Bg" || t.parent != view)) return false;

        var rect = t.TryCast<RectTransform>();
        return rect && rect.rect.width >= HudWidth - 1f && t.GetComponent(Il2CppType.Of<Image>());
    }

    // Notes and posters darken the picture behind them, but only across the middle 16:9.
    private static void FindBackdrop(GameObject view)
    {
        if (!view.GetComponent(Il2CppType.Of<PaperView>())) return;

        Backdrops.RemoveAll(b => !b.box);
        var box = view.transform.Find("BG")?.TryCast<RectTransform>();
        if (!box || !box.GetComponent(Il2CppType.Of<Image>()))
        {
            Plugin.Logger.LogWarning($"The darkened backdrop on {view.name} was not found, so it will stay 16:9.");
            return;
        }

        if (Backdrops.Any(b => b.box == box)) return;

        var pieces = new List<(RectTransform piece, float x, float width)>();
        for (var i = 0; i < box.childCount; i++)
        {
            var piece = box.GetChild(i).TryCast<RectTransform>();
            if (piece)
            {
                pieces.Add((piece, piece.anchoredPosition.x, piece.sizeDelta.x));
            }
        }

        Backdrops.Add((box, box.sizeDelta.x, pieces));
    }

    // Widens each backdrop to the screen and keeps what is drawn on it where the game put it.
    internal static void SizeBackdrops()
    {
        var extra = Mathf.Max(0f, HudHeight * Screen.width / Screen.height - HudWidth);
        foreach (var (box, width, pieces) in Backdrops)
        {
            if (!box || Mathf.Approximately(box.sizeDelta.x, width + extra)) continue;

            box.sizeDelta = new Vector2(width + extra, box.sizeDelta.y);
            foreach (var (piece, x, pieceWidth) in pieces)
            {
                if (!piece) continue;

                var spread = piece.anchorMax.x - piece.anchorMin.x;
                var middle = (piece.anchorMin.x + piece.anchorMax.x) / 2f - 0.5f;
                piece.sizeDelta = new Vector2(pieceWidth - spread * extra, piece.sizeDelta.y);
                piece.anchoredPosition = new Vector2(x - middle * extra, piece.anchoredPosition.y);
            }
        }
    }

    internal static float AspectOf(string option)
    {
        var parts = option.Split(':');
        return float.Parse(parts[0], CultureInfo.InvariantCulture) / float.Parse(parts[1], CultureInfo.InvariantCulture);
    }

    private static void FindHudParts(GameObject view)
    {
        if (!view.GetComponent(Il2CppType.Of<UI_HUD>())) return;

        HudParts.RemoveAll(p => !p.part);
        var found = 0;
        foreach (var (path, side) in HudSides)
        {
            var part = view.transform.Find(path)?.TryCast<RectTransform>();
            if (!part) continue;

            found++;
            HudParts.Add((part, part.anchoredPosition.x, side));
            if (path == TutorialPanel)
            {
                AddTutorialFill(part);
            }
        }

        if (found < HudSides.Length)
        {
            Plugin.Logger.LogWarning($"UI Aspect: found {found} of {HudSides.Length} side parts on {view.name}.");
        }

        // The item, weapon and magic slots are the game's slot components, laid out left and right of
        // the middle inside one group. Each piece that sits off to a side is found by where the game put it.
        var slots = 0;
        foreach (var component in view.GetComponentsInChildren(Il2CppType.Of<UI_BaseSlot>(), true))
        {
            var slot = component.TryCast<UI_BaseSlot>();
            if (slot)
            {
                slots += AddSlotPieces(view.transform, slot.transform, 0);
            }
        }

        if (slots == 0)
        {
            Plugin.Logger.LogWarning($"UI Aspect: no item or weapon slots were found off to a side on {view.name}, so they will stay in the middle 16:9.");
        }
    }

    private static void AddTutorialFill(RectTransform panel)
    {
        var fill = new GameObject("UltrawideFill");
        _tutorialFill = fill.AddComponent<RectTransform>();
        _tutorialFill.SetParent(panel, false);
        _tutorialFill.SetAsFirstSibling();

        // Hangs off the panel's left side, a few units under it so no seam shows.
        _tutorialFill.anchorMin = new Vector2(0f, 0f);
        _tutorialFill.anchorMax = new Vector2(0f, 1f);
        _tutorialFill.pivot = new Vector2(1f, 0.5f);
        _tutorialFill.anchoredPosition = new Vector2(4f, 0f);
        _tutorialFill.sizeDelta = Vector2.zero;

        var image = fill.AddComponent<Image>();
        image.color = TutorialPanelColour;
        image.raycastTarget = false;
    }

    private static int AddSlotPieces(Transform hud, Transform piece, int depth)
    {
        var rect = piece.TryCast<RectTransform>();
        if (!rect) return 0;

        // Already moving, or inside something that is.
        if (HudParts.Any(p => p.part && (p.part == rect || piece.IsChildOf(p.part)))) return 0;

        var x = hud.InverseTransformPoint(piece.position).x;
        if (Mathf.Abs(x) > SideDistance)
        {
            // Some of these sit inside a mirrored or scaled group, where moving right means a different
            // number, so the move is worked out in the piece's own surroundings.
            var perUnit = piece.parent ? piece.parent.InverseTransformVector(hud.TransformVector(Vector3.right)).x : 1f;
            HudParts.Add((rect, rect.anchoredPosition.x, Mathf.Sign(x) * perUnit));
            Plugin.Logger.LogInfo($"UI Aspect: slot piece {piece.name} sits {x:F0} from the middle of the HUD, so it follows the {(x < 0 ? "left" : "right")} edge.");
            return 1;
        }

        if (depth >= 3) return 0;

        var found = 0;
        for (var i = 0; i < piece.childCount; i++)
        {
            found += AddSlotPieces(hud, piece.GetChild(i), depth + 1);
        }

        return found;
    }

    // The game lays its HUD out in a 16:9 box in the middle. This moves the side parts out
    // to where they would sit if that box were as wide as the UI Aspect setting.
    internal static void PlaceHud()
    {
        var screen = (float)Screen.width / Screen.height;
        var aspect = screen;
        if (Plugin.UiAspect.Value != "Auto")
        {
            aspect = Mathf.Min(aspect, AspectOf(Plugin.UiAspect.Value));
        }

        var shift = Mathf.Max(0f, (HudHeight * aspect - HudWidth) / 2f);
        var toEdge = Mathf.Max(0f, (HudHeight * screen - HudWidth) / 2f);
        if (_tutorialFill && !Mathf.Approximately(_tutorialFill.sizeDelta.x, toEdge - shift))
        {
            _tutorialFill.sizeDelta = new Vector2(toEdge - shift, 0f);
        }

        foreach (var (part, x, side) in HudParts)
        {
            if (!part) continue;

            var position = part.anchoredPosition;
            var wanted = x + side * shift;
            if (Mathf.Approximately(position.x, wanted)) continue;

            position.x = wanted;
            part.anchoredPosition = position;
        }
    }

    // Some menus put their strips back to the original width while they are open, so the width is kept every frame.
    internal static void SizeStrips()
    {
        var widen = Mathf.Max(1f, (float)Screen.width / Screen.height / NativeAspect);
        foreach (var (strip, scale) in Strips.Values)
        {
            if (!strip) continue;

            var size = strip.localScale;
            if (Mathf.Approximately(size.x, scale * widen)) continue;

            size.x = scale * widen;
            strip.localScale = size;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(LogoAndNoticeView), nameof(LogoAndNoticeView.Awake))]
    public static unsafe void LogoAndNoticeView_Awake(LogoAndNoticeView __instance)
    {
        if (!Plugin.SkipIntro.Value) return;

        var pages = __instance.Pages;
        if (pages == null)
        {
            Plugin.Logger.LogWarning("Skip Intro: the logo screen has no page list.");
            return;
        }

        // Each page is a pointer to its canvas group followed by how long it stays up.
        // Writing a page back through the list crashes the game, so the time is set in place.
        var first = IntPtr.Add(pages._items.Pointer, ArrayHeaderSize);
        for (var i = 0; i < pages.Count; i++)
        {
            *(float*)IntPtr.Add(first, i * PageSize + PageDurationOffset) = 0f;
        }
    }

    // Every field of view change the game makes goes through here.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.SetCameraFOV))]
    public static void CameraManager_SetCameraFOV(ref float fov)
    {
        _gameFov = fov;
        fov = Mathf.Min(fov * FovScale, 170f);
    }

    // A zoom starts from the camera's current field of view, which already has the setting applied.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.ForceFOVChange))]
    public static void CameraManager_ForceFOVChange_Prefix(CameraManager __instance)
    {
        _fovChangeWasRunning = __instance._FOVChangeRunning;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.ForceFOVChange))]
    public static void CameraManager_ForceFOVChange_Postfix(CameraManager __instance)
    {
        if (_fovChangeWasRunning) return;

        __instance._NowFOV /= FovScale;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.OnLoadNewScene))]
    [HarmonyPatch(typeof(CameraManager), nameof(CameraManager.ResetCameraParam))]
    public static void CameraManager_Reset()
    {
        ApplyFieldOfView();
    }

    internal static void ApplyFieldOfView()
    {
        var manager = CameraManager.Instance;
        if (!manager || !manager._RealCameraScript) return;

        // A new camera has the game's own field of view on it. Remember that before changing it.
        if (manager.GetInstanceID() != _cameraManagerId)
        {
            _cameraManagerId = manager.GetInstanceID();
            _gameFov = manager._RealCameraScript.fieldOfView;
        }

        manager.SetCameraFOV(_gameFov);
    }
}
