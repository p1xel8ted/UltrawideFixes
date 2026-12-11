using System.Runtime.CompilerServices;

// The game runs on .NET Framework, which checks member access at run time (Mono doesn't).
// These let the plugin use the private members that libs/ exposes.
[assembly: IgnoresAccessChecksTo("Game")]
[assembly: IgnoresAccessChecksTo("ParisEngine")]

namespace System.Runtime.CompilerServices
{
    [AttributeUsage(AttributeTargets.Assembly, AllowMultiple = true)]
    internal sealed class IgnoresAccessChecksToAttribute : Attribute
    {
        public IgnoresAccessChecksToAttribute(string assemblyName)
        {
            AssemblyName = assemblyName;
        }

        public string AssemblyName { get; }
    }
}

namespace MarvelCosmicInvasion
{
    [BepInPlugin(PluginGuid, PluginName, PluginVersion)]
    public class Plugin : BasePlugin
    {
        internal const string PluginGuid = "p1xel8ted.marvelcosmicinvasion.ultrawide";
        private const string PluginName = "MARVEL Cosmic Invasion Ultra-Wide";
        private const string PluginVersion = "0.1.1";

        internal static ManualLogSource Logger { get; private set; }
        internal static ConfigEntry<bool> SkipIntro { get; private set; }
        private static ConfigEntry<string> UiAspect { get; set; }
        private static Plugin Instance { get; set; }
        private static System.IO.FileSystemWatcher _configWatcher;
        private static volatile bool _configChanged;

        private static readonly Dictionary<string, float> Aspects = new()
        {
            { "16:9", 16f / 9f },
            { "21:9", 21f / 9f },
            { "32:9", 32f / 9f },
            { "48:9", 48f / 9f }
        };

        public override void Load()
        {
            Logger = Log;
            Instance = this;
            SkipIntro = Config.Bind("02. General", "Skip Intro", true, "Skip the logos and the intro video when the game starts.");
            // There is no in-game settings window, so pick up the settings file when it is saved.
            _configWatcher = new System.IO.FileSystemWatcher(System.IO.Path.GetDirectoryName(Config.ConfigFilePath), System.IO.Path.GetFileName(Config.ConfigFilePath));
            _configWatcher.Changed += (_, _) => _configChanged = true;
            _configWatcher.EnableRaisingEvents = true;

            Harmony.CreateAndPatchAll(typeof(Startup), PluginGuid);
            Logger.LogInfo($"Plugin {PluginName} is loaded!");
        }

        // Bound once the monitor's shape is known, so the list only offers what fits on it.
        internal static void BindUiAspect(float monitorAspect)
        {
            var choices = new List<string> { "Auto" };
            choices.AddRange(Aspects.Where(a => a.Value < monitorAspect - 0.01f).Select(a => a.Key));
            UiAspect = Instance.Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the in-game HUD spreads. Auto uses the whole screen. Menus stay 16:9. Ctrl+U in game steps through the choices.", new AcceptableValueList<string>(choices.ToArray())));
        }

        // Ctrl+U: on to the next choice, back round to Auto, and saved.
        internal static void NextUiAspect()
        {
            if (UiAspect == null) return;

            var choices = ((AcceptableValueList<string>)UiAspect.Description.AcceptableValues).AcceptableValues;
            UiAspect.Value = choices[(Array.IndexOf(choices, UiAspect.Value) + 1) % choices.Length];
            Logger.LogInfo($"UI Aspect set to {UiAspect.Value}.");
        }

        // Width of the HUD in game pixels.
        internal static float UiWidth()
        {
            if (_configChanged)
            {
                _configChanged = false;
                Instance.Config.Reload();
            }

            // The picture is narrower than the screen's shape in a small room.
            var picture = ContextManager._displayRenderTarget?.Width ?? Patches.Wide.X;
            if (UiAspect == null || !Aspects.TryGetValue(UiAspect.Value, out var aspect)) return picture;
            return Math.Min(picture, (float)Math.Round(Patches.Stock.Y * aspect));
        }
    }
}