// The game shows refresh rates. Exercise multiple rates separately from the size-only cases.
struct RefreshRate
{
    public uint numerator, denominator;
    public double value => (double)numerator / denominator;
    public bool Equals(RefreshRate other) => value == other.value;
}
struct Resolution
{
    public int width, height;
    public RefreshRate refreshRateRatio;
    public Resolution(Mode size, uint rate = 60, uint divisor = 1)
    {
        width = size.Width;
        height = size.Height;
        refreshRateRatio = new RefreshRate { numerator = rate, denominator = divisor };
    }
    public Mode Size => new(width, height);
}

static class Screen
{
    public static Resolution[] resolutions;
    public static Resolution currentResolution;
    public static Mode? Requested;
    public static void SetResolution(int width, int height, int mode) => Requested = new(width, height);
}

static class Plugin
{
    public static int MonitorWidth, MonitorHeight;
    public static void LogLine(string text) { }
}

static class Singleton<T> where T : new()
{
    public static bool IsValid => true;
    public static T Instance = new();
}

class PlayerPreferencesSystem
{
    private readonly Dictionary<string, int> values = new();
    public bool HasKey(string key) => values.ContainsKey(key);
    public int GetInt(string key) => values.GetValueOrDefault(key);
    public void SetInt(string key, int value) => values[key] = value;
}

static partial class PlayerSaveHelper
{
    public const string QualityResolutionIndex = "QualityResolutionIndex";
    public const string QualityFullscreenModeIndex = "QualityFullscreenModeIndex";
}

static class LocalizationSettings { public static Action SelectedLocaleChanged; }

namespace TMPro
{
    class TMP_Dropdown
    {
        public record OptionData(string text);
        public List<OptionData> options = new();
        public TMP_Dropdown onValueChanged => this;
        private Action<int> changed;
        public void AddListener(Action<int> listener) => changed += listener;
        public void RemoveListener(Action<int> listener) => changed -= listener;
        public int value { get; private set; }
        public void SetValueWithoutNotify(int index)
        {
            if (options.Count > 0) { value = Math.Clamp(index, 0, options.Count - 1); }
        }
        public void Select(int index)
        {
            SetValueWithoutNotify(index);
            changed?.Invoke(value);
        }
    }
}

class TMP_Dropdown : TMPro.TMP_Dropdown { }

partial class UIResolutionDropdown
{
    public TMP_Dropdown resolutionDropdown = new(), fullscreenModeDropdown = new();
    public Resolution[] resolutions;
    public int currentResolutionIndex, currentFullScreenModeIndex;
    public int[] fullScreenModes = { 0, 1 };
    private void RefreshFullScreenOptions()
    {
        fullscreenModeDropdown.options.Add(new("Windowed"));
        fullscreenModeDropdown.options.Add(new("Borderless"));
    }
    private void OnLocaleChanged() { }
    private void UpdateLocalizedLabel(int index) { }
}

public class WildWoods : Scenarios
{
    private static UIResolutionDropdown Open(Mode[] available, Mode monitor)
        => Open(available.Distinct().Select(size => new Resolution(size)).ToArray(), monitor);

    private static UIResolutionDropdown Open(Resolution[] available, Mode monitor)
    {
        Plugin.MonitorWidth = monitor.Width;
        Plugin.MonitorHeight = monitor.Height;
        Screen.resolutions = available;
        Screen.currentResolution = new(Full);
        Screen.Requested = null;
        var menu = new UIResolutionDropdown();
        menu.Initialize();
        return menu;
    }

    protected override Menu Relaunch(Mode[] available, Mode monitor, int? replaceIndex = null)
    {
        var prefs = Singleton<PlayerPreferencesSystem>.Instance = new();
        var first = Open(Original, Full);
        int picked = Array.FindIndex(first.resolutions, r => r.Size == Wide);
        if (picked < 0) { throw new Exception("Wide size missing from the original menu"); }
        first.resolutionDropdown.Select(picked);
        if (Screen.Requested != Wide || prefs.GetInt(PlayerSaveHelper.QualityResolutionIndex) != picked)
        {
            throw new Exception("Initial selection was not applied and saved");
        }
        first.OnDestroy();
        if (replaceIndex.HasValue) { prefs.SetInt(PlayerSaveHelper.QualityResolutionIndex, replaceIndex.Value); }

        return Apply(Open(available, monitor));
    }

    private static Menu Apply(UIResolutionDropdown next)
    {
        try
        {
            var dropdown = next.resolutionDropdown;
            var options = next.resolutions.Select(r => r.Size).ToArray();
            if (dropdown.options.Count != options.Length) { throw new Exception("Label count differs from size count"); }
            // Opening the menu only restores its selection. Changing window mode applies that size.
            next.fullscreenModeDropdown.Select(1);
            if (options.Length == 0) { return new Menu(options, -1, "", Screen.Requested); }
            int index = dropdown.value;
            string label = dropdown.options[index].text;
            const string suffix = " (60hz)";
            if (!label.EndsWith(suffix)) { throw new Exception($"Unexpected resolution label '{label}'"); }
            return new Menu(options, index, label[..^suffix.Length], Screen.Requested);
        }
        catch (IndexOutOfRangeException error)
        {
            throw new Exception($"Window mode change used resolution index {next.currentResolutionIndex} with {next.resolutions.Length} entries", error);
        }
        finally { next.OnDestroy(); }
    }

    protected override void AdditionalCases()
    {
        Test("external choice", Small, () => Relaunch(Original, Full, 1));
        Test("legacy choice", Small, () =>
        {
            var prefs = Singleton<PlayerPreferencesSystem>.Instance = new();
            prefs.SetInt(PlayerSaveHelper.QualityResolutionIndex, 1);
            return Apply(Open(Original, Full));
        });
        Test("monitor added", Wide, () => Relaunch(new[] { Full, Small }, Wide));
        Test("refresh rate removed", Wide, () =>
        {
            Singleton<PlayerPreferencesSystem>.Instance = new();
            var sixty = new Resolution(Wide);
            var fractional = new Resolution(Wide, 60000, 1001);
            var first = Open(new[] { new Resolution(Full), sixty, fractional }, Full);
            first.resolutionDropdown.Select(2);
            first.OnDestroy();
            var swapped = Open(new[] { new Resolution(Full), fractional, sixty }, Full);
            try
            {
                swapped.fullscreenModeDropdown.Select(1);
                if (swapped.currentResolutionIndex != 1 || swapped.resolutionDropdown.value != 1 ||
                    swapped.resolutionDropdown.options[1].text != "2560x1080 (59hz)" || Screen.Requested != Wide)
                    throw new Exception("Lost the 60000/1001 Hz choice when two refresh rates exchanged positions");
                Console.WriteLine("PASS refresh rate reordered: 60000/1001 Hz selected instead of 60 Hz.");
            }
            finally { swapped.OnDestroy(); }
            return Apply(Open(new[] { new Resolution(Full), sixty }, Full));
        });
    }
}
