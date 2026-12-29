// The game supplies both callbacks. Only the menu's input and Unity services are simulated.
public partial class AutoMenu : Scenarios
{
    private readonly record struct Resolution(int width, int height);

    private sealed class Dropdown
    {
        public int value = -1;
        public void SetValueWithoutNotify(int index) { value = index; }
        public void RefreshShownValue() { }
    }

    private static class PlayerPrefs
    {
        public static readonly Dictionary<string, int> Values = new();
        public static int GetInt(string key, int fallback = 0) => Values.GetValueOrDefault(key, fallback);
        public static void SetInt(string key, int value) { Values[key] = value; }
        public static void Save() { }
    }

    private static class Screen
    {
        public static Mode? Request;
        public static bool fullScreen => false;
        public static FullScreenMode fullScreenMode => FullScreenMode.Windowed;
        public static void SetResolution(int width, int height, FullScreenMode mode)
        {
            Request = new(width, height);
        }
        public static void SetResolution(int width, int height, bool fullScreen)
        {
            Request = new(width, height);
        }
    }

    private enum FullScreenMode { Windowed, FullScreenWindow }

    private static class Mathf
    {
        public static int Clamp(int value, int min, int max) => Math.Clamp(value, min, max);
    }

    protected override Menu Relaunch(Mode[] available, Mode monitor, int? replaceIndex = null)
    {
        PlayerPrefs.Values.Clear();
        var first = Original.Distinct().ToArray();
        var chosen = Array.IndexOf(first, Wide);
        var initial = new Callbacks(first);
        initial.Choose(chosen);
        if (PlayerPrefs.GetInt(Callbacks.SavedPositionKey, -1) != chosen)
        {
            throw new Exception("The save callback did not persist the selected dropdown index.");
        }
        if (replaceIndex.HasValue) { PlayerPrefs.SetInt(Callbacks.SavedPositionKey, replaceIndex.Value); }

        // A standard dropdown exposes the label at its actual selected index.
        // Custom label formatting or mode construction needs a game-specific test.
        var options = available.Distinct().ToArray();
        var menu = new Callbacks(options);
        Screen.Request = null;
        var index = menu.Reopen();
        string label = (uint)index < options.Length ? options[index].ToString() : "";
        return new Menu(options, index, label, Screen.Request);
    }
}
