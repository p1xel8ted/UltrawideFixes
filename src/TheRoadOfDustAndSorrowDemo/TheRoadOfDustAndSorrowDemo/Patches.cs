using UnityEngine.Rendering;
using PixelCamera = UnityEngine.Experimental.Rendering.Universal.PixelPerfectCamera;
using static TheRoadOfDustAndSorrowDemo.Plugin;

namespace TheRoadOfDustAndSorrowDemo;

internal static class Patches
{
    [HarmonyPatch(typeof(VersionLabel), nameof(VersionLabel.Start))]
    public static class VersionLabel_Start
    {
        [HarmonyPostfix]
        public static void ReadVersion(VersionLabel __instance)
        {
            Report(__instance.label ? $"The title label shows {__instance.label.text}." : "No version label was assigned.");
        }
    }

    [HarmonyPatch(typeof(HUD.DisplayPanelManager), nameof(HUD.DisplayPanelManager.OpenPanel))]
    public static class DisplayPanelManager_OpenPanel
    {
        [HarmonyPostfix]
        public static void ReadPanel(HUD.DisplayPanelManager __instance, string panelName)
        {
            var current = __instance.Current;
            Report(current ? $"Requested {panelName}. Current panel is {current.PanelName} ({current.GetType().Name}), active {current.gameObject.activeInHierarchy}." :
                $"No current panel after requesting {panelName}.");
        }
    }

    private static readonly Dictionary<int, (int ppu, PixelCamera.CropFrame crop, int x, int y, Rect rect)> Cameras = new();
    private static readonly Dictionary<int, (bool active, bool allowed)> Decisions = new();

    internal static void ResetSceneLog()
    {
        Cameras.Clear();
        Decisions.Clear();
    }

    [HarmonyPatch(typeof(PixelCamera), nameof(PixelCamera.UpdateCameraProperties))]
    public static class PixelPerfectCamera_UpdateCameraProperties
    {
        [HarmonyPrefix]
        public static void Fit(PixelCamera __instance)
        {
            var camera = __instance;
            if (camera.assetsPPU != 6 || camera.cropFrame != PixelCamera.CropFrame.StretchFill)
            {
                return;
            }
            // Keep the authored 640 by 360 view inside the larger frame.
            var width = Mathf.Max(640, Mathf.RoundToInt(360 * Ratio));
            var height = Mathf.Max(360, Mathf.RoundToInt(640 / Ratio));
            if (camera.refResolutionX != width || camera.refResolutionY != height)
            {
                Report($"Pixel camera reference {camera.refResolutionX}x{camera.refResolutionY} becomes {width}x{height} at {Screen.width}x{Screen.height}.");
                camera.refResolutionX = width;
                camera.refResolutionY = height;
            }
        }

        [HarmonyPostfix]
        public static void Fill(PixelCamera __instance)
        {
            if (__instance.assetsPPU == 6 && __instance.cropFrame == PixelCamera.CropFrame.StretchFill)
            {
                // Fractional reference pixels can leave a seam after the final blit.
                var camera = __instance.GetComponent<Camera>();
                var before = camera.rect;
                camera.rect = new Rect(0, 0, 1, 1);
                if (Changed(__instance, before))
                {
                    Report($"{camera.name} uses {__instance.refResolutionX}x{__instance.refResolutionY}, orthographic size {__instance.orthographicSize:F2}, offscreen texture {__instance.offscreenRTSize}. " +
                        (before == camera.rect ? "Viewport already covers the screen." : $"Viewport changed from {before:F4} to {camera.rect:F4}."));
                }
            }
            else if (Changed(__instance, default))
            {
                Report($"Left {__instance.name} unchanged at {__instance.assetsPPU} pixels per unit and crop {__instance.cropFrame}. Expected 6 and StretchFill.");
            }
        }

        private static bool Changed(PixelCamera camera, Rect rect)
        {
            var id = camera.GetInstanceID();
            var state = (camera.assetsPPU, camera.cropFrame, camera.refResolutionX, camera.refResolutionY, rect);
            if (Cameras.TryGetValue(id, out var previous) && previous.Equals(state))
            {
                return false;
            }
            Cameras[id] = state;
            return true;
        }
    }

    [HarmonyPatch(typeof(CameraFollowController), nameof(CameraFollowController.Start))]
    public static class CameraFollowController_Start
    {
        [HarmonyPostfix]
        public static void Refresh(CameraFollowController __instance) => SetBounds(__instance);
    }

    private static void SetBounds(CameraFollowController follow)
    {
        var width = Mathf.Max(Plugin.Original, Ratio) * 30;
        Report($"Camera tracking half width changes from {follow.HalfWidth:F2} to {width:F2}.");
        follow.HalfWidth = width;
    }

    [HarmonyPatch(typeof(ConsoleCommands), nameof(ConsoleCommands.SetResolution))]
    public static class ConsoleCommands_SetResolution
    {
        [HarmonyPrefix]
        public static bool Borderless(int index)
        {
            var modes = Screen.resolutions;
            if (index >= 0 && index < modes.Length)
            {
                var selected = modes[index];
                Screen.SetResolution(selected.width, selected.height, FullScreenMode.FullScreenWindow, selected.refreshRateRatio);
                Report($"Console requested {selected.width}x{selected.height} exclusive. Applied borderless.");
            }
            else
            {
                Report($"Ignored resolution index {index}. The game lists {modes.Length} modes.");
            }
            return false;
        }
    }

    internal static void ExtendLandscape()
    {
        // These layers already tile. Add whole repeats on each side to preserve the centre.
        var layers = 0;
        foreach (var source in UnityEngine.Object.FindObjectsOfType<SpriteRenderer>())
        {
            var parent = source.transform.parent;
            if (!parent || (parent.name != "Background" && parent.name != "Foreground") ||
                source.drawMode != SpriteDrawMode.Tiled || !source.sprite || !source.enabled)
            {
                continue;
            }
            layers++;
            var tile = source.sprite.rect.width / source.sprite.pixelsPerUnit;
            var size = source.size;
            var pairs = Mathf.CeilToInt((60 * 48 / 9f + 16 - size.x) / (2 * tile));
            if (pairs > 0)
            {
                source.size = new Vector2(size.x + 2 * pairs * tile, size.y);
                Report($"Extended {source.name} from {size.x:F1} to {source.size.x:F1} units with {pairs} extra tiles on each side.");
            }
            else
            {
                Report($"Left {source.name} at {size.x:F1} units because it already covers the menu.");
            }
        }
        Report($"Found {layers} active tiled menu layers.");
    }

    internal static void Layout()
    {
        var tracking = UnityEngine.Object.FindObjectsOfType<CameraFollowController>();
        var targets = 0;
        foreach (var follow in tracking)
        {
            SetBounds(follow);
        }
        foreach (var scaler in UnityEngine.Object.FindObjectsOfType<CanvasScaler>(true))
        {
            if (scaler.name != "HUD" && scaler.name != "Main Menu HUD" || scaler.transform.root.name.StartsWith("UniverseLib"))
            {
                continue;
            }
            targets++;
            var match = Ratio >= Original ? 1f : 0f;
            Report($"{scaler.name} at {scaler.referenceResolution} changes scale match {scaler.matchWidthOrHeight} to {match}. Fades and vignette retain full width.");
            scaler.matchWidthOrHeight = match;
            var panels = scaler.transform.Find("Panels");
            if (panels)
            {
                foreach (RectTransform panel in panels)
                {
                    var choice = panel.name == "Gameplay Panel" ? Hud.Value : Ui.Value;
                    var inset = Inset(panel, choice);
                    if (panel.Find("Background") is RectTransform background && background.anchorMin.x <= 0 && background.anchorMax.x >= 1)
                    {
                        var extension = inset / (1 - 2 * inset);
                        Anchors(background, -extension);
                    }
                }
            }
            if (scaler.transform.Find("Dialogue") is RectTransform dialogue)
            {
                Inset(dialogue, Ui.Value);
            }
        }
        Report($"Found {tracking.Length} tracking controllers and {targets} HUD scalers. Other canvases keep their own sizing.");
    }

    private static float Inset(RectTransform panel, string choice)
    {
        var inset = Mathf.Max(0, (1 - Aspect(choice) / Ratio) / 2);
        Anchors(panel, inset);
        Report($"{panel.name} uses {choice} with {inset:P1} inset on each side.");
        return inset;
    }

    private static void Anchors(RectTransform item, float inset)
    {
        if (item.anchorMin.x != inset || item.anchorMax.x != 1 - inset)
        {
            Report($"{item.name} horizontal anchors change from {item.anchorMin.x:F3}..{item.anchorMax.x:F3} to {inset:F3}..{1 - inset:F3}.");
        }
        item.anchorMin = new Vector2(inset, item.anchorMin.y);
        item.anchorMax = new Vector2(1 - inset, item.anchorMax.y);
    }

    private static readonly Dictionary<Type, ConfigEntry<bool>> Effects = new();

    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    public static class VolumeManager_OverrideData
    {
        [HarmonyTranspiler]
        public static IEnumerable<CodeInstruction> Filter(IEnumerable<CodeInstruction> instructions)
        {
            var matcher = new CodeMatcher(instructions).MatchForward(false,
                new CodeMatch(i => i.LoadsField(AccessTools.Field(typeof(VolumeComponent), nameof(VolumeComponent.active)))));
            matcher.ThrowIfInvalid("Volume active check missing");
            return matcher.SetInstruction(new CodeInstruction(System.Reflection.Emit.OpCodes.Call,
                AccessTools.Method(typeof(VolumeManager_OverrideData), nameof(Enabled)))).InstructionEnumeration();
        }

        public static bool Enabled(VolumeComponent component)
        {
            var type = component.GetType();
            if (!Effects.TryGetValue(type, out var option))
            {
                var name = System.Text.RegularExpressions.Regex.Replace(type.Name, "(?<!^)[A-Z]", " $0");
                option = Instance.Bind("03. Post-Processing", name, true, $"Allow the game to use {name}.", Effects.Count + 1);
                Effects.Add(type, option);
                Report($"Found {name} with game active state {component.active}.");
            }
            var id = component.GetInstanceID();
            var state = (component.active, option.Value);
            if (!Decisions.TryGetValue(id, out var previous) || !previous.Equals(state))
            {
                Decisions[id] = state;
                var result = !component.active ? "Skipped because the game disabled it." :
                    option.Value ? "Allowed the game effect." : "Blocked by the fix setting.";
                Report($"{option.Definition.Key} component {id} has game active {component.active} and setting {option.Value}. {result}");
            }
            return component.active && option.Value;
        }
    }
}
