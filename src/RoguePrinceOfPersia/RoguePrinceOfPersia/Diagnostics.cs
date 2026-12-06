#if DEBUG
using System.Text;
using UnityEngine.InputSystem;

namespace RoguePrinceOfPersia;

// Debug builds only. F9 writes BepInEx\uw-f9-<time>-<n>.txt and a screenshot with the same name,
// so what is on screen can be matched to the numbers.
internal static class Diagnostics
{
    private static int _count;

    // The game's levels and boss fights, by the names its own debug command takes.
    private static readonly string[] Levels = ["None", "Oasis", "Tutorial", "Troglodyte", "Academy", "Aqueduc", "District", "Garden", "HunsCamp", "Mines", "Palace", "Port", "Temple", "TowerOfOblivion", "Altan", "Bola", "Goatmander", "Mole", "Nogai", "Shahin"];

    private static ConfigEntry<string> _goToLevel;

    internal static void Bind(ConfigFile config)
    {
        _goToLevel = config.Bind("98. Debug", "Go To Level", "None", new ConfigDescription("Test builds only. Loads the chosen level straight away, from the hub or another level.", new AcceptableValueList<string>(Levels)));
        _goToLevel.Value = "None";
        _goToLevel.SettingChanged += OnGoToLevel;
    }

    private static void OnGoToLevel(object sender, EventArgs e)
    {
        var level = _goToLevel.Value;
        if (level == "None") return;

        // The game's own debug command does nothing unless its debug menu is loaded.
        if (!DebugService.TryGetDebugItemStatic(out StateSelectionMenu menu) || !menu)
        {
            Plugin.Logger.LogWarning($"Go To Level: the game's debug menu is not loaded, so '{level}' cannot be loaded.");
        }
        else
        {
            Plugin.Logger.LogInfo($"Go To Level: loading '{level}'.");
            StateSelectionMenu.StateLoadByName(level);
        }

        _goToLevel.Value = "None";
    }

    internal static void Update()
    {
        var keyboard = Keyboard.current;
        if (keyboard == null || !keyboard.f9Key.wasPressedThisFrame) return;

        _count++;
        var name = Path.Combine(Paths.BepInExRootPath, $"uw-f9-{DateTime.Now:HHmmss}-{_count}");
        ScreenCapture.CaptureScreenshot(name + ".png");
        File.WriteAllText(name + ".txt", Describe());
        Plugin.Logger.LogInfo($"F9 dump {Path.GetFileName(name)} written ({Screen.width}x{Screen.height}, scene '{SceneManager.GetActiveScene().name}').");
    }

    private static string PathOf(Transform t)
    {
        var path = t.name;
        while (t.parent)
        {
            t = t.parent;
            path = t.name + "/" + path;
        }

        return path;
    }

    private static string Describe()
    {
        var sb = new StringBuilder();
        sb.AppendLine($"F9 dump {_count} at {Time.realtimeSinceStartup:F1}s: screen {Screen.width}x{Screen.height} {Screen.fullScreenMode}, scene '{SceneManager.GetActiveScene().name}', UI Aspect {Plugin.UiAspect.Value}");

        foreach (var cam in Camera.allCameras)
        {
            sb.AppendLine($"camera {PathOf(cam.transform)}: rect {cam.rect}, aspect {cam.aspect:F3}, ortho {cam.orthographic} size {cam.orthographicSize:F2}, fov {cam.fieldOfView:F2}, depth {cam.depth}");
        }

        var corners = new Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Vector3>(4);
        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>())
        {
            if (!canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) continue;

            var box = canvas.GetComponent<RectTransform>();
            var scaler = canvas.GetComponent<CanvasScaler>();
            sb.AppendLine($"canvas {canvas.name}: rect {box.rect.width:F0}x{box.rect.height:F0}, scale {box.localScale.x:F3}" + (scaler ? $", scaler {scaler.uiScaleMode} {scaler.screenMatchMode} match {scaler.matchWidthOrHeight:F2}" : ""));

            // Anything drawn wider than a quarter of the screen, with where it starts and ends on screen.
            foreach (var graphic in canvas.GetComponentsInChildren<Graphic>())
            {
                if (!graphic.isActiveAndEnabled || graphic.color.a < 0.05f) continue;

                graphic.rectTransform.GetWorldCorners(corners);
                var left = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[0].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[0]).x;
                var right = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[2].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[2]).x;
                if (right - left < Screen.width * 0.25f) continue;

                sb.AppendLine($"    wide {PathOf(graphic.transform)}: x {left:F0} to {right:F0}");
            }
        }

        // Small things drawn outside the middle 16:9, to find HUD pieces UI Aspect does not reach.
        var middleLeft = (Screen.width - Screen.height * 16f / 9f) / 2f;
        var middleRight = Screen.width - middleLeft;
        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>())
        {
            if (!canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace || middleLeft <= 0f) continue;

            foreach (var graphic in canvas.GetComponentsInChildren<Graphic>())
            {
                if (!graphic.isActiveAndEnabled || graphic.color.a < 0.05f) continue;

                graphic.rectTransform.GetWorldCorners(corners);
                var left = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[0].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[0]).x;
                var right = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[2].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[2]).x;
                if (right - left >= Screen.width * 0.25f || (right > middleLeft && left < middleRight)) continue;

                sb.AppendLine($"outside {PathOf(graphic.transform)} (scene '{graphic.gameObject.scene.name}'): x {left:F0} to {right:F0}");
            }
        }

        // Where each button hint sits on screen.
        foreach (var row in UnityEngine.Object.FindObjectsOfType<HorizontalLayoutGroup>())
        {
            if (row.name != "Hrz Layout Group" || !row.isActiveAndEnabled) continue;

            Canvas canvas = null;
            for (var t = row.transform; t; t = t.parent)
            {
                if (t.GetComponent<Canvas>())
                {
                    canvas = t.GetComponent<Canvas>();
                }
            }

            if (!canvas) continue;

            for (var i = 0; i < row.transform.childCount; i++)
            {
                var button = row.transform.GetChild(i).GetComponent<RectTransform>();
                if (!button || !button.gameObject.activeInHierarchy || !button.name.Contains("Button")) continue;

                button.GetWorldCorners(corners);
                var left = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[0].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[0]).x;
                var right = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? corners[2].x : RectTransformUtility.WorldToScreenPoint(canvas.worldCamera, corners[2]).x;
                sb.AppendLine($"hint {PathOf(button.transform)}: x {left:F0} to {right:F0}, row padding {row.padding.left}/{row.padding.right}");
            }
        }

        return sb.ToString();
    }
}
#endif
