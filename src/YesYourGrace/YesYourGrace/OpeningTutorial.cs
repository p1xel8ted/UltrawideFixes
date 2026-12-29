namespace YesYourGrace;

// The opening uses the cinematic bars to cover the HUD until the king picks up his crown.
// Keep the game's menus running so their animations and the inventory tutorial still work.
internal sealed class OpeningTutorial
{
    private readonly Transform _night;
    private readonly List<Action> _restore = new();
    private AC.Menu _cinematic;
    private Canvas _hint;
    private bool _finished;

    internal static bool Active { get; private set; }

    internal OpeningTutorial(Transform night) => _night = night;

    internal void Update()
    {
        if (_finished) return;
        if (_restore.Count > 0)
        {
            if (!_cinematic || _cinematic.IsOff()) Restore();
            return;
        }

        if (!_night || !_night.gameObject.activeInHierarchy) return;
        var player = AC.KickStarter.playerMenus;
        if (!player || player.menus == null || player.menus.Count == 0) return;
        if (AC.GlobalVariables.GetVariable(0) is not { label: "turnCount", val: 0 } ||
            AC.GlobalVariables.GetVariable(52) is not { label: "isWearingCrown", val: 0 })
        {
            _finished = true;
            return;
        }

        var bars = AC.PlayerMenus.GetMenuWithName("Cinematic Mode");
        if (!bars || bars.IsOff() || !bars.RuntimeCanvas) return;
        var resources = AC.PlayerMenus.GetMenuWithName("Resource Panel")?.RuntimeCanvas;
        var notifications = AC.PlayerMenus.GetMenuWithName("Notification Panel")?.RuntimeCanvas;
        if (!resources || !notifications) return;

        _cinematic = bars;
        Hide(bars.RuntimeCanvas);
        Hide(resources);
        Hide(notifications);
        Active = true;
        _hint = AC.PlayerMenus.GetMenuWithName("Tutorial Box")?.RuntimeCanvas;
        Layout.Apply(_hint);
        Plugin.Info("Hid the cinematic bars and HUD for the opening throne room tutorial.");
    }

    private void Hide(Canvas canvas)
    {
        var group = canvas.GetComponent<CanvasGroup>();
        var added = !group;
        if (added) group = canvas.gameObject.AddComponent<CanvasGroup>();
        var alpha = group.alpha;
        var blocks = group.blocksRaycasts;
        group.alpha = 0f;
        group.blocksRaycasts = false;
        _restore.Add(() =>
        {
            if (!group) return;
            group.alpha = alpha;
            group.blocksRaycasts = blocks;
            if (added) UnityEngine.Object.Destroy(group);
        });
    }

    internal void Restore()
    {
        _finished = true;
        if (_restore.Count == 0) return;
        foreach (var restore in _restore) restore();
        _restore.Clear();
        Active = false;
        Layout.Apply(_hint);
        Plugin.Info("Restored the HUD after the opening throne room tutorial.");
    }
}
