#if PROBE
namespace KazeWildMasks;

// Temporary test driver. Not part of the release.
public class Probe : MonoBehaviour
{
    private bool _sized;
    private float _nextDump = 8f;
    private int _shot;
    private string _scenes = "";

    internal static void Install(BasePlugin plugin)
    {
        ClassInjector.RegisterTypeInIl2Cpp<Probe>();
        plugin.AddComponent<Probe>();
        var monitor = Read("probe-monitor.txt").Split('x');
        if (monitor.Length == 2)
        {
            Patches.TestMonitorWidth = int.Parse(monitor[0]);
            Patches.TestMonitorHeight = int.Parse(monitor[1]);
            Plugin.Logger.LogInfo($"[Probe] pretending the monitor is {monitor[0]}x{monitor[1]}");
        }
    }

    private static string Read(string name)
    {
        var path = Path.Combine(Paths.BepInExRootPath, name);
        return File.Exists(path) ? File.ReadAllText(path).Trim() : "";
    }

    private static string PathOf(Transform t)
    {
        var path = t.name;
        while (t.parent != null)
        {
            t = t.parent;
            path = t.name + "/" + path;
        }

        return path;
    }

    internal static readonly Dictionary<int, Il2CppSystem.Action> Submit = new();
    internal static Il2CppSystem.Action Any;
    private float _nextPress = 20f;
    private float _levelSince = -1f;
    private float _gameT0, _realT0;
    private int _frame0;

    private void Drive(float now)
    {
        if (Read("probe-drive.txt") == "" || now < _nextPress) return;
        _nextPress = now + 3f;
        var inLevel = GameplayManager._instance != null;
        if (inLevel)
        {
            if (_levelSince < 0f)
            {
                _levelSince = now;
                Plugin.Logger.LogInfo($"[Probe] in level at {now:F1}");
            }

            return;
        }

        var what = "";
        var es = UnityEngine.EventSystems.EventSystem.current;
        var sel = es ? es.currentSelectedGameObject : null;
        if (Any != null)
        {
            what += "any ";
            Any.Invoke();
        }

        if (sel)
        {
            what += "ui " + PathOf(sel.transform) + " ";
            UnityEngine.EventSystems.ExecuteEvents.Execute(sel, new UnityEngine.EventSystems.BaseEventData(es), UnityEngine.EventSystems.ExecuteEvents.submitHandler);
        }
        else if (Submit.Count > 0)
        {
            what += "submit x" + Submit.Count;
            var last = Submit.Values.Last();
            Submit.Clear();
            last.Invoke();
        }

        Plugin.Logger.LogInfo($"[Probe] press {what} at {now:F1}");
    }

    private void Level(float now)
    {
        var cm = CameraManager.mycam;
        var gm = GameplayManager._instance;
        if (!gm || !cm) return;
        var mgr = cm.GetComponentInParent<CameraManager>();
        if (!mgr) mgr = UnityEngine.Object.FindObjectOfType<CameraManager>();
        if (_frame0 == 0)
        {
            _frame0 = Time.frameCount;
            _gameT0 = Time.time;
            _realT0 = now;
        }

        var hudGo = GameObject.Find("Game(Clone)/GameHUDManager/HighResolutionCanvas/InGameHud");
        if (hudGo)
        {
            var hr = hudGo.GetComponent<RectTransform>();
            var cr = hr.parent.GetComponent<RectTransform>();
            var l = cr.InverseTransformPoint(hr.TransformPoint(new Vector3(hr.rect.xMin, 0f, 0f)));
            var r = cr.InverseTransformPoint(hr.TransformPoint(new Vector3(hr.rect.xMax, 0f, 0f)));
            var text = $"[Probe] hud canvas {cr.rect.width:F0} InGameHud anchors {hr.anchorMin.x:F3}..{hr.anchorMax.x:F3} size {hr.sizeDelta.x:F0} width {hr.rect.width:F0} scale {hr.localScale.x:F2} spans {l.x:F0}..{r.x:F0}:";
            for (var i = 0; i < hr.childCount; i++)
            {
                var k = hr.GetChild(i).GetComponent<RectTransform>();
                if (!k) continue;
                var p0 = cr.InverseTransformPoint(k.position);
                text += $" {k.name} x {p0.x:F0} pos {k.anchoredPosition.x:F0} a {k.anchorMin.x:F1}..{k.anchorMax.x:F1};";
            }

            Plugin.Logger.LogInfo(text);
        }

        var d = mgr ? mgr._targetData : null;
        Plugin.Logger.LogInfo($"[Probe] level cam {cm.position.x:F2},{cm.position.y:F2} zoom {(mgr ? mgr._currentZoom : -1f)} ortho0 {(mgr ? mgr._cameraDefaultOrtographicSize : -1f)} rect {(mgr ? mgr._calculatedRect.ToString() : "")} limits {(d != null ? $"x {d.useMinX}/{d.minX}..{d.useMaxX}/{d.maxX} y {d.useMinY}/{d.minY}..{d.useMaxY}/{d.maxY} zoom {d.zoom}" : "none")} speed {(Time.time - _gameT0) / Mathf.Max(0.001f, now - _realT0):F3} fps {(Time.frameCount - _frame0) / Mathf.Max(0.001f, now - _realT0):F1}");
    }

    private int _change;

    private void Update()
    {
        Application.runInBackground = true;
        if (Read("probe-novsync.txt") != "") QualitySettings.vSyncCount = 0;
        var now = Time.realtimeSinceStartup;
        Drive(now);
        if (!_sized)
        {
            _sized = true;
            var size = Read("probe-size.txt").Split('x');
            if (size.Length == 2) Screen.SetResolution(int.Parse(size[0]), int.Parse(size[1]), FullScreenMode.Windowed);
        }

        if (now < _nextDump) return;
        _nextDump = now + 8f;
        _shot++;
        Directory.CreateDirectory(Path.Combine(Paths.BepInExRootPath, "probe"));
        ScreenCapture.CaptureScreenshot(Path.Combine(Paths.BepInExRootPath, "probe", $"shot{_shot}.png"));
        var log = Plugin.Logger;
        var scenes = "";
        for (var i = 0; i < SceneManager.sceneCount; i++)
        {
            scenes += SceneManager.GetSceneAt(i).name + " ";
        }

        log.LogInfo($"[Probe] ---- dump {_shot} at {now:F1} scenes {scenes}screen {Screen.width}x{Screen.height} {Screen.fullScreenMode} vsync {QualitySettings.vSyncCount} target {Application.targetFrameRate} fixedDt {Time.fixedDeltaTime} frames {Time.frameCount} timescale {Time.timeScale}");
        Level(now);
        if (_shot == 2)
        {
            var list = new VideoUtility().GetPossibleResolutions();
            var text = "";
            foreach (var r in list)
            {
                text += $"{r.width}x{r.height} ";
            }

            log.LogInfo($"[Probe] game resolution list ({list.Length}): {text}");
        }

        var roots = new List<GameObject>();
        for (var i = 0; i < SceneManager.sceneCount; i++)
        {
            roots.AddRange(SceneManager.GetSceneAt(i).GetRootGameObjects());
        }

        var keep = new GameObject("probe-ddol");
        DontDestroyOnLoad(keep);
        roots.AddRange(keep.scene.GetRootGameObjects());
        Destroy(keep);
        var key = string.Join("|", roots.Select(r => r.name).Where(n => n != "probe-ddol").OrderBy(n => n));
        if (Read("probe-layout.txt") != "")
        {
            var main = Camera.main;
            foreach (var root in roots)
            {
                if (root.name.StartsWith("UniverseLib")) continue;
                foreach (var sr in root.GetComponentsInChildren<SpriteRenderer>(false))
                {
                    var b = sr.bounds;
                    if (b.size.x < 20f) continue;
                    log.LogInfo($"[Probe] sprite {PathOf(sr.transform)} x {b.min.x:F1}..{b.max.x:F1} y {b.min.y:F1}..{b.max.y:F1} scale {sr.transform.lossyScale.x:F2} layer {sr.sortingLayerName}/{sr.sortingOrder} draw {sr.drawMode}");
                }

                foreach (var g in root.GetComponentsInChildren<Graphic>(false))
                {
                    var rt = g.rectTransform;
                    var r = rt.rect;
                    var canvas = g.canvas;
                    if (!canvas) continue;
                    var cr = canvas.GetComponent<RectTransform>();
                    var corners = new Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Vector3>(4);
                    rt.GetWorldCorners(corners);
                    var a = cr.InverseTransformPoint(corners[0]);
                    var c = cr.InverseTransformPoint(corners[2]);
                    if (Mathf.Abs(c.x - a.x) < 500f && Mathf.Abs(a.x) < 700f && Mathf.Abs(c.x) < 700f) continue;
                    log.LogInfo($"[Probe] ui {PathOf(g.transform)} canvas {cr.rect.width:F0} x {a.x:F0}..{c.x:F0} y {a.y:F0}..{c.y:F0} anchors {rt.anchorMin.x:F2}..{rt.anchorMax.x:F2} alpha {g.color.a:F2} {g.GetIl2CppType().Name}");
                }
            }
        }

        var es0 = UnityEngine.EventSystems.EventSystem.current;
        key += es0 && es0.currentSelectedGameObject ? es0.currentSelectedGameObject.transform.parent.name : "";
        if (key == _scenes) return;
        _scenes = key;
        _change++;
        ScreenCapture.CaptureScreenshot(Path.Combine(Paths.BepInExRootPath, "probe", $"change{_change}.png"));
        log.LogInfo($"[Probe] change {_change} at {now:F1}");
        log.LogInfo($"[Probe] roots {key}");

        foreach (var root in roots)
        {
            foreach (var s in root.GetComponentsInChildren<CanvasScaler>(true))
            {
                var c = s.GetComponent<Canvas>();
                var r = s.GetComponent<RectTransform>().rect;
                log.LogInfo($"[Probe] scaler {PathOf(s.transform)} on {s.gameObject.activeInHierarchy} mode {s.uiScaleMode} ref {s.referenceResolution.x}x{s.referenceResolution.y} match {s.screenMatchMode}/{s.matchWidthOrHeight} render {c.renderMode} cam {(c.worldCamera ? c.worldCamera.name : "none")} rect {r.width:F0}x{r.height:F0}");
            }

            foreach (var cam in root.GetComponentsInChildren<Camera>(true))
            {
                var comps = "";
                foreach (var m in cam.GetComponents<MonoBehaviour>())
                {
                    comps += m.GetIl2CppType().Name + ",";
                }

                log.LogInfo($"[Probe] camera {PathOf(cam.transform)} on {cam.gameObject.activeInHierarchy}/{cam.enabled} depth {cam.depth} rect {cam.rect.x:F3},{cam.rect.y:F3},{cam.rect.width:F3},{cam.rect.height:F3} pixel {cam.pixelWidth}x{cam.pixelHeight} aspect {cam.aspect:F3} ortho {cam.orthographic}/{cam.orthographicSize:F2} target {(cam.targetTexture ? cam.targetTexture.width + "x" + cam.targetTexture.height : "screen")} [{comps}]");
            }

            foreach (var f in root.GetComponentsInChildren<AspectRatioFitter>(true))
            {
                log.LogInfo($"[Probe] fitter {PathOf(f.transform)} on {f.gameObject.activeInHierarchy} {f.aspectMode} {f.aspectRatio:F3}");
            }

            foreach (var e in root.GetComponentsInChildren<AspectRatioEnforcer>(true))
            {
                log.LogInfo($"[Probe] enforcer {PathOf(e.transform)} on {e.gameObject.activeInHierarchy}/{e.enabled} target {e._targetAspect} last {e._lastScreenWidth}x{e._lastScreenHeight}");
            }

            foreach (var p in root.GetComponentsInChildren<UnityEngine.U2D.PixelPerfectCamera>(true))
            {
                log.LogInfo($"[Probe] pixelperfect {PathOf(p.transform)} on {p.gameObject.activeInHierarchy}/{p.enabled} ref {p.refResolutionX}x{p.refResolutionY} ppu {p.assetsPPU} crop {p.cropFrameX}/{p.cropFrameY} stretch {p.stretchFill} upscale {p.upscaleRT} snap {p.pixelSnapping}");
            }

            foreach (var l in root.GetComponentsInChildren<LowResolutionRender>(true))
            {
                log.LogInfo($"[Probe] lowres {PathOf(l.transform)} on {l.gameObject.activeInHierarchy}/{l.enabled} tex {(l._lowResolutionTexture ? l._lowResolutionTexture.width + "x" + l._lowResolutionTexture.height : "none")}");
            }

            foreach (var g in root.GetComponentsInChildren<Graphic>(false))
            {
                var r = g.rectTransform.rect;
                if (r.width < 1200f && r.height < 700f) continue;
                var corners = new Il2CppInterop.Runtime.InteropTypes.Arrays.Il2CppStructArray<Vector3>(4);
                g.rectTransform.GetWorldCorners(corners);
                log.LogInfo($"[Probe] big ui {PathOf(g.transform)} rect {r.width:F0}x{r.height:F0} world x {corners[0].x:F0}..{corners[2].x:F0} colour {g.color} tex {(g.mainTexture ? g.mainTexture.name + " " + g.mainTexture.width + "x" + g.mainTexture.height : "none")} {g.GetIl2CppType().Name} type {(g.TryCast<Image>() != null ? g.TryCast<Image>().type.ToString() : "")}");
            }
        }
    }
}

[HarmonyPatch]
public static class ProbePatches
{
    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.ListenInput), typeof(KazeInput.InputActionType), typeof(Il2CppSystem.Action))]
    public static void Listen(KazeInput.InputActionType p_action, Il2CppSystem.Action p_callback)
    {
        if (p_action == KazeInput.InputActionType.SUBMIT) Probe.Submit[p_callback.GetHashCode()] = p_callback;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.ListenInput), typeof(KazeInput.InputActionType), typeof(Vox.InControl.Input.InputEventType), typeof(Il2CppSystem.Action))]
    public static void ListenEvent(KazeInput.InputActionType p_action, Vox.InControl.Input.InputEventType p_eventType, Il2CppSystem.Action p_callback)
    {
        if (p_action == KazeInput.InputActionType.SUBMIT && p_eventType == Vox.InControl.Input.InputEventType.PRESS) Probe.Submit[p_callback.GetHashCode()] = p_callback;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.ListenInput), typeof(Il2CppSystem.Action))]
    public static void ListenAny(Il2CppSystem.Action p_callback)
    {
        Probe.Any = p_callback;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.RemoveInput), typeof(KazeInput.InputActionType))]
    public static void Remove(KazeInput.InputActionType p_action)
    {
        if (p_action == KazeInput.InputActionType.SUBMIT) Probe.Submit.Clear();
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.RemoveInput), typeof(Il2CppSystem.Action))]
    public static void RemoveAny()
    {
        Probe.Any = null;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(KazeInput.InputHandler.KazeInputHandler), nameof(KazeInput.InputHandler.KazeInputHandler.ClearInputs))]
    public static void Clear()
    {
        Probe.Submit.Clear();
        Probe.Any = null;
    }
}
#endif
