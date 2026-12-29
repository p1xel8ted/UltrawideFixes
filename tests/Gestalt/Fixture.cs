using System;

// Test doubles for the subset of Unity, BepInEx and ProCamera used by the extracted methods.
namespace UnityEngine
{
    class Object
    {
        public static implicit operator bool(Object value) => value != null;
        public static T FindObjectOfType<T>() where T : class => ProCamera2D.Instance as T;
    }
}

static class Screen { public static int width = 1600, height = 900; }
static class Mathf
{
    public static float Abs(float a) => Math.Abs(a);
    public static float Max(float a, float b) => Math.Max(a, b);
}
record struct Rect(float x, float y, float width, float height);
class Camera : UnityEngine.Object
{
    public Rect rect = new(0, 0, 1, 1);
    public Camera gameObject => this;
    public void SetActive(bool active) { }
}
class CameraHandleNonPixelResolutions : UnityEngine.Object
{
    public object transform => this;
    public Camera pillarboxCamera = new();
    public ProCamera2DRooms rooms => ProCamera2D.Instance.Rooms;
}
static partial class Patches
{
    static void RefreshUi() { }
    static void HidePillarBoxes() { }
    static void RestoreCameraOverlays(object transform) { }
    static void StretchCameraOverlays(object transform, (float x, float y) view) { }
}
static partial class Plugin
{
    public static class Logger
    {
        public static void LogInfo(string message) { }
        public static void LogWarning(string message) { }
    }
    public static class NarrowRooms
    {
        public static event EventHandler SettingChanged;
        public static string Value { get; private set; } = NarrowRoomsBlackBars;
        public static void Select(string mode)
        {
            GestaltFixture.Require(Value != mode, "Test must change the mode");
            Value = mode;
            SettingChanged?.Invoke(null, EventArgs.Empty);
        }
    }
}

class ProCamera2DNumericBoundaries : UnityEngine.Object
{
    public ProCamera2D ProCamera2D => ProCamera2D.Instance;
    public bool enabled = true, UseNumericBoundaries = true, UseLeftBoundary = true, UseRightBoundary = true;
    public float LeftBoundary = 7, RightBoundary = 27;

    public void Check(float width, string stage)
    {
        GestaltFixture.Near(LeftBoundary, 17 - width / 2, stage + " left boundary");
        GestaltFixture.Near(RightBoundary, 17 + width / 2, stage + " right boundary");
    }
}

enum EaseType { EaseInOut }
class ProCamera2D : UnityEngine.Object
{
    public static ProCamera2D Instance = new();
    public Camera GameCamera = new();
    public ProCamera2DRooms Rooms = new();
    public T GetComponent<T>() where T : class => Rooms as T;
    public (float x, float y) StartScreenSizeInWorldCoordinates => (16, 10);
    public (float x, float y) ScreenSizeInWorldCoordinates;
    public float Size = 4.5f;
    public int Fallbacks;
    public void UpdateScreenSize(float size, float duration, EaseType ease)
    {
        GestaltFixture.Near(duration, 0, "Fallback duration");
        Fallbacks++;
        Size = size;
        CalculateScreenSize();
    }
    public void CalculateScreenSize() =>
        ScreenSizeInWorldCoordinates = (Size * 2 * Screen.width / Screen.height * GameCamera.rect.width, Size * 2);
}

class ProCamera2DRooms : UnityEngine.Object
{
    public int CurrentRoomIndex = 3, Refreshes;
    public float OriginalSize = 4.5f;
    readonly ProCamera2DNumericBoundaries limits = new();

    public void EnterRoom(int index, bool transition, bool force)
    {
        GestaltFixture.Require(index == 3 && !transition && force, "Expected immediate refresh of the current room");
        Refreshes++;
        CalculateRoom();
    }

    // A simulated physical entrance discards the previous zoom. Model only the horizontal
    // width constraint and inspect both real patch pairs around the game's calculations.
    public void CalculateRoom()
    {
        var camera = ProCamera2D.Instance;
        float aspect = (float)Screen.width / Screen.height;
        float width = 2 * OriginalSize * aspect;
        bool outside = Plugin.NarrowRooms.Value == Plugin.NarrowRoomsShowOutside;
        float limitWidth = outside ? Math.Max(20, width) : 20;

        Patches.ProCamera2DNumericBoundaries_OverrideSize_Prefix(limits, OriginalSize);
        limits.Check(limitWidth, "OverrideSize");
        camera.Size = Math.Min(OriginalSize, (limits.RightBoundary - limits.LeftBoundary) / (2 * aspect));
        Patches.ProCamera2DNumericBoundaries_OverrideSize_Postfix();
        limits.Check(20, "After OverrideSize");
        camera.CalculateScreenSize();

        Patches.ProCamera2DNumericBoundaries_AdjustDelta_Prefix(limits);
        limits.Check(limitWidth, "AdjustDelta");
        Patches.ProCamera2DNumericBoundaries_AdjustDelta_Postfix();
        limits.Check(20, "After AdjustDelta");
    }
}

public static class GestaltFixture
{
    internal static void Require(bool condition, string message)
    {
        if (!condition) throw new InvalidOperationException(message);
    }
    internal static void Near(float actual, float expected, string stage) =>
        Require(Math.Abs(actual - expected) < 0.001f, $"{stage}: expected {expected}, got {actual}");

    static float CheckView(float width, float height, string stage)
    {
        var camera = ProCamera2D.Instance;
        Near(camera.GameCamera.rect.width, 1, stage + " viewport");
        Near(camera.ScreenSizeInWorldCoordinates.x, width, stage + " width");
        Near(camera.ScreenSizeInWorldCoordinates.y, height, stage + " height");
        return camera.ScreenSizeInWorldCoordinates.y;
    }

    public static void Run()
    {
        var camera = ProCamera2D.Instance;
        var handler = new CameraHandleNonPixelResolutions();
        var rooms = camera.Rooms;
        Plugin.Subscribe();
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsShowOutside);
        var normal = CheckView(16, 9, "16:9 reference");

        (Screen.width, Screen.height) = (3200, 600);
        Patches.CameraHandleNonPixelResolutions_SetCamera(handler);
        CheckView(48, normal, "48:9 resize");
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsZoomIn);
        CheckView(20, 20 * 9f / 48, "First zoom");
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsShowOutside);
        var first = CheckView(48, normal, "Before doorway at 48:9");

        Screen.height = 900;
        Patches.CameraHandleNonPixelResolutions_SetCamera(handler);
        CheckView(32, normal, "32:9 resize");
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsZoomIn);
        CheckView(20, 20 * 9f / 32, "Second zoom");
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsShowOutside);
        var second = CheckView(32, normal, "Before doorway at 32:9");
        Require(rooms.Refreshes == 7 && camera.Fallbacks == 0, "Missed or extra room refresh");

        rooms.CalculateRoom();
        CheckView(32, second, "Re-entry at 32:9");
        Screen.height = 600;
        Patches.CameraHandleNonPixelResolutions_SetCamera(handler);
        rooms.CalculateRoom();
        CheckView(48, first, "Re-entry at 48:9");

        rooms.CurrentRoomIndex = -1;
        camera.Size = 1;
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsZoomIn);
        Near(camera.Size, rooms.OriginalSize, "Unknown room");
        rooms.OriginalSize = 0;
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsShowOutside);
        Near(camera.Size, 5, "No recorded size");
        camera.Rooms = null;
        camera.Size = 1;
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsZoomIn);
        Near(camera.Size, 5, "No room component");
        ProCamera2D.Instance = null;
        Plugin.NarrowRooms.Select(Plugin.NarrowRoomsShowOutside);
        Require(camera.Fallbacks == 3 && rooms.Refreshes == 8, "Unexpected fallback or room refresh");
    }
}
