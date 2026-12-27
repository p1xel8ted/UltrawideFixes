using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.UI;

namespace Kodama;

[HarmonyPatch]
internal static class MenuMouse
{
    private static bool frontEnd;
    private static bool enabled;
    private static bool? lastVisible;
    private static InputSystemUIInputModule module;
    private static InputActionReference point, click, scroll;

    internal static void SceneChanged(Scene previous, Scene current)
    {
        frontEnd = current.name is "ControllerSelect" or "SplashScreen" or "DifficultySelection" or "DemoEnd";
        Invalidate();
    }

    [HarmonyPostfix, HarmonyPatch(typeof(S_SetCursor), nameof(S_SetCursor.Start))]
    [HarmonyPatch(typeof(S_AltTabPause), nameof(S_AltTabPause.OnApplicationFocus))]
    [HarmonyPatch(typeof(S_UI_SettingsManager), nameof(S_UI_SettingsManager.OnMenuCursorChanged))]
    private static void Invalidate()
    {
        enabled = PlayerPrefs.GetInt("EnableMouseInMenu", 1) == 1;
        lastVisible = null;
    }

    internal static void Refresh()
    {
        var game = S_GameManager.Instance;
        if (!Application.isFocused || (game && game.gameLostFocus))
        {
            Plugin.LogOnce("Leaving the pointer to the operating system while the game is unfocused.");
            return;
        }

        // Only change the pointer on transitions so overlays can own it while open.
        var show = enabled && (frontEnd || (game && (game.inOptionsMenu || game.inPlayerMenu)));
        var current = show && EventSystem.current ? EventSystem.current.currentInputModule as InputSystemUIInputModule : null;
        if (show == lastVisible && module == current) return;
        var previous = Cursor.visible;
        var previousLock = Cursor.lockState;
        lastVisible = show;
        if (module && module != current)
        {
            Plugin.LogLine($"Removing fix-owned mouse bindings from {module.name}.");
            if (module.point == point) { module.point = null; }
            if (module.leftClick == click) { module.leftClick = null; }
            if (module.scrollWheel == scroll) { module.scrollWheel = null; }
        }
        module = current;
        if (show)
        {
            Cursor.lockState = CursorLockMode.None;
            if (module) { BindMouse(); }
        }
        Cursor.visible = show;
        Plugin.LogLine($"Menu cursor visibility {previous} to {show}, lock {previousLock} to {Cursor.lockState} in {SceneManager.GetActiveScene().name}. Menu preference={enabled}, front end={frontEnd}, module={module?.name ?? "none"}.");
    }

    private static void BindMouse()
    {
        // Keep the game's navigation, submit and cancel actions intact.
        if (!point)
        {
            var ui = new DefaultInputActions().UI;
            point = InputActionReference.Create(ui.Point);
            click = InputActionReference.Create(ui.Click);
            scroll = InputActionReference.Create(ui.ScrollWheel);
        }
        Plugin.LogLine($"Mouse input on {module.name} uses {module.point?.name ?? "added Point"}, {module.leftClick?.name ?? "added Click"}, {module.scrollWheel?.name ?? "added ScrollWheel"}.");
        if (!module.point) { module.point = point; }
        if (!module.leftClick) { module.leftClick = click; }
        if (!module.scrollWheel) { module.scrollWheel = scroll; }
    }
}
