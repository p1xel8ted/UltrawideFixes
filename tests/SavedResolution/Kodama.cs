// Only the Unity services touched by the menu. No registry or display access.
public struct Resolution
{
    public int width, height;
    public Resolution(Mode mode) { width = mode.Width; height = mode.Height; }
    public Mode Size => new(width, height);
}

static class Screen
{
    public static Resolution[] resolutions;
    public static int width = 1920, height = 1080, fullScreenMode = 1;
    public static Mode? Requested;
    public static void SetResolution(int w, int h, int mode) { Requested = new(w, h); }
}
class Display
{
    public static Display main = new();
    public int systemWidth, systemHeight;
}
static class PlayerPrefs
{
    public static Dictionary<string, int> Saved = new(), Current = new();
    public static int GetInt(string key, int fallback) => Current.GetValueOrDefault(key, fallback);
    public static void SetInt(string key, int value) { Current[key] = value; }
    public static void Save() { Saved = new(Current); }
}

class Dropdown
{
    public List<string> labels = new();
    public Dropdown onValueChanged => this;
    private Action<int> changed;
    private int selected;
    public int value
    {
        get => selected;
        set
        {
            if (value == selected) { return; }
            selected = value;
            changed?.Invoke(value);
        }
    }
    public void ClearOptions() { labels.Clear(); }
    public void AddOptions(List<string> list) { labels.AddRange(list); }
    public void SetValueWithoutNotify(int index) { selected = index; }
    public void RemoveListener(Action<int> handler) { changed -= handler; }
    public void AddListener(Action<int> handler) { changed += handler; }
    public void RefreshShownValue() { }
}

static class Plugin
{
    public class Flag { public bool Value; }
    public static Flag Native = new();
    public static void LogLine(string text) { }
    public static void LogOnce(string text) { }
}
static class QualitySettings
{
    public static int GetQualityLevel() => 0;
    public static void SetQualityLevel(int level) { }
}
static class SteamAPI { public static bool IsSteamRunning() => true; }
static class SteamManager { public static bool Initialized => true; }
static class SteamUtils
{
    public static bool Deck;
    public static bool IsSteamRunningOnSteamDeck() => Deck;
}
static class Mathf { public static float Abs(float n) => Math.Abs(n); }

partial class S_UI_SettingsManager
{
    public bool splashScreen = true;
    public static bool settingsInitialized;
    public Resolution[] resolutions;
    public Dropdown resolutionDropdown = new(), graphicsDropdown = new();
}

public partial class Kodama : Scenarios
{
    private static S_UI_SettingsManager Start(Mode[] available, Mode monitor)
    {
        PlayerPrefs.Current = new(PlayerPrefs.Saved);
        Screen.resolutions = available.Select(m => new Resolution(m)).ToArray();
        Display.main.systemWidth = monitor.Width;
        Display.main.systemHeight = monitor.Height;
        S_UI_SettingsManager.settingsInitialized = false;
        Screen.Requested = null;
        var menu = new S_UI_SettingsManager();
        BeforeList(menu);
        menu.InitiateResolution();
        AddSizes(menu);
        FirstRun(menu);
        menu.LoadSavedSettings();
        return menu;
    }

    private static Menu Read(S_UI_SettingsManager menu)
    {
        var dropdown = menu.resolutionDropdown;
        var index = dropdown.labels.Count == 0 ? -1 : dropdown.value;
        if (dropdown.labels.Count != menu.resolutions.Length) { throw new Exception("Labels do not match list length"); }
        return new Menu(menu.resolutions.Select(r => r.Size).ToArray(), index,
            index < 0 ? "" : dropdown.labels[index], Screen.Requested);
    }

    protected override Menu Relaunch(Mode[] available, Mode monitor, int? replaceIndex = null)
    {
        PlayerPrefs.Saved.Clear();
        Plugin.Native.Value = true;
        var first = Start(Original, Full);
        int index = Array.FindIndex(first.resolutions, r => r.Size == Wide);
        first.resolutionDropdown.value = index;
        if (Screen.Requested != Wide || PlayerPrefs.Saved.GetValueOrDefault("ResolutionIndexNr", -1) != index)
        {
            throw new Exception("The initial menu did not save the chosen size");
        }
        if (replaceIndex.HasValue) { PlayerPrefs.Saved["ResolutionIndexNr"] = replaceIndex.Value; }
        return Read(Start(available, monitor));
    }

    protected override void AdditionalCases()
    {
        Test("external choice", Small, () => Relaunch(Original, Full, 1));
        Test("first launch", Wide, () =>
        {
            PlayerPrefs.Saved.Clear();
            Plugin.Native.Value = false;
            var result = Read(Start(Original, Wide));
            if (!Plugin.Native.Value) { throw new Exception("First launch was not marked complete"); }
            return result;
        });
        Test("handheld", Handheld, () =>
        {
            SteamUtils.Deck = true;
            try { return Relaunch(new[] { Full, Wide, Handheld }, Handheld); }
            finally { SteamUtils.Deck = false; }
        });
    }
}
