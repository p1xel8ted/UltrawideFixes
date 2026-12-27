namespace Quackstrain;

// Move controls by their anchors so animation offsets and full-screen raycast targets survive.
internal sealed class LayoutController
{
    private readonly Dictionary<RectTransform, (float left, float right, bool hud)> originals = new();
    private MenuSides sides;

    private void Track(Transform target, bool hud = false)
    {
        if (target is not RectTransform rect || !rect || originals.ContainsKey(rect)) return;
        if (rect.root.name.StartsWith("UniverseLib") || rect.name.IndexOf("sinai", StringComparison.OrdinalIgnoreCase) >= 0) return;
        var left = rect.anchorMin.x;
        var right = rect.anchorMax.x;
        if (left == .5f && right == .5f) return;
        originals.Add(rect, (left, right, hud));
        Log($"Found {(hud ? "HUD" : "menu")} control {rect.parent.name}/{rect.name} at anchors {left:F3} to {right:F3}.");
    }

    private void Controls(Transform parent)
    {
        foreach (Transform child in parent)
        {
            if (child is not RectTransform rect) continue;
            if (child.name is "BG" or "Background" or "Dim" or "Mask" or "BlackScreen" or "Shadow" or "Overlay" or "Blur") continue;
            if (rect.anchorMin == Vector2.zero && rect.anchorMax == Vector2.one && rect.GetComponent<Graphic>() && !rect.GetComponent<Button>())
            {
                Log($"Keeping {parent.name}/{child.name} full width for its background.");
                foreach (Transform control in child)
                {
                    if (control.name is not ("BG" or "Background" or "Top" or "Bottom" or "Image" or "Scroll View")) { Track(control); }
                }
                continue;
            }
            Track(child);
        }
    }

    internal void Discover()
    {
        foreach (var dead in originals.Keys.Where(x => !x).ToArray()) { originals.Remove(dead); }
        foreach (var canvas in UnityEngine.Object.FindObjectsOfType<Canvas>(true))
        {
            if (!canvas.isRootCanvas || canvas.renderMode == RenderMode.WorldSpace) continue;
            var menu = canvas.transform.Find("MainMenuContainer/Menu/MainGroup");
            if (menu)
            {
                Track(menu);
                Track(menu.parent.Find("OptionsPanel"));
                if (!sides)
                {
                    var background = GameObject.Find("Camera/BackgroundCenter/Background");
                    if (background) { sides = background.AddComponent<MenuSides>(); }
                    else { Log("Main menu backdrop was not found."); }
                }
                Track(menu.parent.Find("ModManagerUI/Main"));
                Track(menu.parent.Find("ModManagerUI/BackButton"));
            }
        }
        foreach (var pause in UnityEngine.Object.FindObjectsOfType<PauseMenu>(true)) { Controls(pause.transform); }
        foreach (var skip in UnityEngine.Object.FindObjectsOfType<TaskSkipperUI>(true)) { Track(skip.transform.Find("Content")); }
        foreach (var hud in UnityEngine.Object.FindObjectsOfType<HUDManager>(true))
        {
            Track(hud.transform.Find("AimMarker/DistanceIndicator"), true);
            foreach (Transform item in hud.transform)
            {
                if (item.name is "TimeOfDayDisplay" or "SimpleIndicators" or "HealthBar" or "Buffs" or "ViewButtons" or "TouchOnly")
                {
                    Track(item, true);
                }
            }
        }
        foreach (var ui in UnityEngine.Object.FindObjectsOfType<GameplayUIManager>(true))
        {
            foreach (var view in ui.GetComponentsInChildren<View>(true))
            {
                if (view is ClosureView || view.name is "SleepView" or "BuilderView") continue;
                if (view is Duckov.MiniMaps.UI.MiniMapView)
                {
                    var content = view.transform.Find("Content");
                    if (content)
                    {
                        foreach (Transform child in content)
                        {
                            if (child.name is "Button" or "Slider" or "Compass") { Track(child); }
                        }
                    }
                    Track(view.transform.Find("ExitButton_1"));
                    Track(view.transform.Find("MarkerToolBox"));
                }
                else { Controls(view.transform); }
            }
        }
        Apply();
    }

    internal void Apply(bool restore = false)
    {
        if (restore && sides) { UnityEngine.Object.Destroy(sides); }
        else if (sides) { sides.Resize(); }
        foreach (var (rect, saved) in originals)
        {
            if (!rect) continue;
            var fraction = restore ? 1f : Settings.Fraction(saved.hud);
            var left = .5f + (saved.left - .5f) * fraction;
            var right = .5f + (saved.right - .5f) * fraction;
            if (Mathf.Approximately(rect.anchorMin.x, left) && Mathf.Approximately(rect.anchorMax.x, right)) continue;
            rect.anchorMin = new Vector2(left, rect.anchorMin.y);
            rect.anchorMax = new Vector2(right, rect.anchorMax.y);
            Log($"Applied {rect.name} anchors {saved.left:F3}..{saved.right:F3} to {rect.anchorMin.x:F3}..{rect.anchorMax.x:F3} at {Screen.width}x{Screen.height}.");
        }
        Log($"Checked {originals.Count} controls. HUD and UI use {(restore ? "original anchors" : Settings.Summary)}.");
        if (restore) { originals.Clear(); }
    }
}
