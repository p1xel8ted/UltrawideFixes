namespace Quackstrain;

[BepInPlugin(Id, "Escape from Duckov Ultra-Wide", "0.1.0")]
public sealed class Plugin : BaseUnityPlugin
{
    private const string Id = "p1xel8ted.escapefromduckov.ultrawide";
    private readonly LayoutController layout = new();
    private Harmony harmony;
    private (int, int, FullScreenMode) screen;
    private bool discover;

    private void Awake()
    {
        Tools.Source = Logger;
        Settings.Load(Config, () => layout.Apply());
        Header();
        harmony = new Harmony(Id);
        foreach (var patch in new[] { typeof(Patches.WorkshopScan), typeof(Patches.WorkshopActivation), typeof(Patches.FieldOfView),
                     typeof(Patches.Resolutions), typeof(Patches.StartMenu), typeof(Patches.WindowMode), typeof(Patches.Effects) })
        {
            try
            {
                var methods = harmony.CreateClassProcessor(patch).Patch();
                Log($"Installed {patch.Name} on {string.Join(", ", methods.Select(m => m.Name))}.");
            }
            catch (Exception e)
            {
                Log($"{patch.Name} unavailable because {e.GetBaseException().GetType().Name} occurred.");
            }
        }
        SceneManager.sceneLoaded += SceneLoaded;
        ModManager.OnModActivated += Activated;
    }

    private static void Activated(ModInfo mod, Duckov.Modding.ModBehaviour instance) => Log($"Loaded mod {mod.name} {mod.version}.");

    private void SceneLoaded(Scene scene, LoadSceneMode mode)
    {
        if (scene.name == "Startup")
        {
            Log($"Duckov reports version {Duckov.GameMetaData.Instance.Version}.");
            Patches.FirstRun();
        }
        Log($"Loaded {scene.name} in {mode} mode.");
        discover = true;
    }

    private void LateUpdate()
    {
        var current = (Screen.width, Screen.height, Screen.fullScreenMode);
        if (screen != current)
        {
            screen = current;
            DisplayInfo();
            if (!discover) { layout.Apply(); }
        }
        if (discover)
        {
            discover = false;
            layout.Discover();
        }
    }

    private void OnDestroy()
    {
        SceneManager.sceneLoaded -= SceneLoaded;
        ModManager.OnModActivated -= Activated;
        harmony?.UnpatchSelf();
        Patches.Restore();
        layout.Apply(true);
        Log("Removed patches and restored the game layout.");
    }
}
