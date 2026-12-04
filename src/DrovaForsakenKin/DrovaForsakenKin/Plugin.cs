#if BEPINEX
namespace DrovaForsakenKin;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.drovaforsakenkin.ultrawide";
    private const string PluginName = "Drova Forsaken Kin Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    public override void Load()
    {
        Settings.Info = message => Log.LogInfo(message);
        Settings.Warn = message => Log.LogWarning(message);

        var uiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle.", new AcceptableValueList<string>(Settings.AvailableUiAspects())));
        Settings.UiAspect = () => uiAspect.Value;

        var uiScale = Config.Bind("01. Display", "UI Scale (%)", 100, new ConfigDescription("Makes the HUD and menus bigger or smaller. 100 is the game's own size.", new AcceptableValueRange<int>(50, 150)));
        Settings.UiScalePercent = () => uiScale.Value;

        var socials = Config.Bind("02. General", "Main Menu Socials", true, "Shows the social media buttons on the main menu.");
        socials.SettingChanged += OnMainMenuChanged;
        Settings.MainMenuSocials = () => socials.Value;

        var feedback = Config.Bind("02. General", "Feedback Info", true, "Shows the bug report hint and version number.");
        feedback.SettingChanged += OnMainMenuChanged;
        Settings.FeedbackInfo = () => feedback.Value;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Log.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnMainMenuChanged(object sender, EventArgs e)
    {
        Patches.ApplyMainMenu();
    }
}

public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.LateUpdate();
    }
}
#endif

#if MELONLOADER
[assembly: MelonInfo(typeof(DrovaForsakenKin.DrovaMelon), "Drova Forsaken Kin Ultra-Wide (MelonLoader)", "0.1.3", "p1xel8ted")]
[assembly: MelonPlatformDomain(MelonPlatformDomainAttribute.CompatibleDomains.IL2CPP)]

namespace DrovaForsakenKin;

// Limits a text setting to a list of values. Any other value goes back to the first one.
public class AllowedValues : MelonLoader.Preferences.ValueValidator
{
    public string[] Values { get; }

    public AllowedValues(string[] values)
    {
        Values = values;
    }

    public override bool IsValid(object value)
    {
        return value is string text && Values.Contains(text);
    }

    public override object EnsureValid(object value)
    {
        return IsValid(value) ? value : Values[0];
    }
}

public class DrovaMelon : MelonMod
{
    public override void OnInitializeMelon()
    {
        Settings.Info = message => LoggerInstance.Msg(message);
        Settings.Warn = message => LoggerInstance.Warning(message);

        // The settings window in the fix's download groups categories named "Mod: Section" under
        // one button, and draws a dropdown for a setting whose rule lists its allowed values.
        var settings = MelonPreferences.CreateCategory("DrovaUltraWide_Display", "Drova Ultra-Wide: 01. Display");
        var uiAspect = settings.CreateEntry("UIAspect", "Auto", "UI Aspect", "How wide the menus and HUD are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle.", validator: new AllowedValues(Settings.AvailableUiAspects()));
        Settings.UiAspect = () => uiAspect.Value;

        // A range is what makes MelonPrefManager draw a slider.
        var uiScale = settings.CreateEntry("UIScale", 100, "UI Scale (%)", "Makes the HUD and menus bigger or smaller. 100 is the game's own size.", validator: new MelonLoader.Preferences.ValueRange<int>(50, 150));
        Settings.UiScalePercent = () => uiScale.Value;

        var general = MelonPreferences.CreateCategory("DrovaUltraWide_General", "Drova Ultra-Wide: 02. General");
        var socials = general.CreateEntry("MainMenuSocials", true, "Main Menu Socials", "Shows the social media buttons on the main menu.");
        socials.OnEntryValueChanged.Subscribe(OnMainMenuChanged);
        Settings.MainMenuSocials = () => socials.Value;

        var feedback = general.CreateEntry("FeedbackInfo", true, "Feedback Info", "Shows the bug report hint and version number.");
        feedback.OnEntryValueChanged.Subscribe(OnMainMenuChanged);
        Settings.FeedbackInfo = () => feedback.Value;

        LoggerInstance.Msg("Drova Forsaken Kin Ultra-Wide is loaded!");
    }

    private static void OnMainMenuChanged(bool previous, bool current)
    {
        Patches.ApplyMainMenu();
    }

    public override void OnLateUpdate()
    {
        Patches.LateUpdate();
    }
}
#endif
