using System;
using System.Collections.Generic;

// Known owners deliberately differ from the window and the other display settings.
public static class Screen
{
    public static int width, height;
    public static (int width, int height) currentResolution;
}

public static class Plugin
{
    public static int CurrentWidth => Screen.currentResolution.width;
    public static int CurrentHeight => Screen.currentResolution.height;
    public static (int width, int height) SelectedResolution;
    public static readonly Logger Log = new();
    public sealed class Logger { public void LogInfo(string message) { } }
}

public static class Mod
{
    public static int NativeDisplayWidth, NativeDisplayHeight;
}

public enum VideoAspectRatio { NoScaling, FitVertically }
public enum VideoRenderMode { CameraNearPlane, RenderTexture }

public sealed class VideoPlayer
{
    public string name;
    public VideoAspectRatio aspectRatio;
    public VideoRenderMode renderMode;
    public RenderTexture targetTexture;
}

public sealed class RenderTexture(int w, int h)
{
    public static implicit operator bool(RenderTexture value) => value != null;
    public string name;
    public int width = w, height = h;
    public int releases, creates;
    public (int width, int height) buffer = (w, h);
    public void Release() { releases++; buffer = default; }
    public bool Create() { creates++; buffer = (width, height); return true; }
}

public static class Playback
{
    public static string[] Check(Action<VideoPlayer> play, bool checkDescription, string game)
    {
        var results = new List<string>();
        void Run(string label, int w, int h, int requestedW, int requestedH,
                 bool resize, bool render = true, string name = "Fullscreen", string texture = "Movie")
        {
            var requested = (requestedW, requestedH);
            bool current = game is "Constance" or "ArkhamHorrorMothersEmbrace";
            bool native = game == "ByeSweetCarole";
            bool selected = game == "TinyTerrysTurboTrip";
            bool unknown = !(current || native || selected);
            (Screen.width, Screen.height) = unknown ? requested : (1280, 720);
            Screen.currentResolution = current || unknown ? requested : (2560, 1440);
            (Mod.NativeDisplayWidth, Mod.NativeDisplayHeight) = native || unknown ? requested : (3840, 2160);
            Plugin.SelectedResolution = selected || unknown ? requested : (1600, 900);
            var tex = w == 0 ? null : new RenderTexture(w, h) { name = texture };
            var player = new VideoPlayer
            {
                name = name,
                renderMode = render ? VideoRenderMode.RenderTexture : VideoRenderMode.CameraNearPlane,
                targetTexture = tex
            };
            var expected = resize ? (requestedW, requestedH) : (w, h);
            int count = resize ? 1 : 0;
            try
            {
                // Check immediately on entry and again when replaying the clip.
                for (int pass = 0; pass < 2; pass++)
                {
                    play(player);
                    if (player.targetTexture != tex)
                        throw new Exception("target reference changed");
                    if (tex != null && (tex.buffer != expected || (tex.width, tex.height) != expected ||
                                        tex.releases != count || tex.creates != count))
                        throw new Exception($"expected {expected} with {count} resize(s), got {tex.buffer}, " +
                                            $"Release={tex.releases} Create={tex.creates}");
                    if (name == "video_Desc" && player.aspectRatio != VideoAspectRatio.NoScaling)
                        throw new Exception("fixed-size clip aspect changed");
                    if (name == "Fullscreen" && render && tex != null &&
                        player.aspectRatio != VideoAspectRatio.FitVertically)
                        throw new Exception("expected FitVertically");
                }
                results.Add($"PASS {label} {w}x{h} -> {expected}");
            }
            catch (Exception error) { results.Add($"FAIL {label} {error.Message}"); }
        }

        Run("matching", 1920, 1200, 1920, 1200, false);
        Run("width", 1600, 1200, 1920, 1200, true);
        Run("height", 1920, 1080, 1920, 1200, true);
        if (!string.IsNullOrEmpty(game))
            Run("height-shorter", 3840, 2160, 3840, 1600, true);
        Run("both", 1920, 1200, 3440, 1440, true);
        Run("camera", 640, 360, 1920, 1200, false, render: false);
        Run("missing-target", 0, 0, 1920, 1200, false);
        if (checkDescription)
            Run("fixed", 640, 360, 1920, 1200, false, name: "video_Desc");
        if (game == "ByeSweetCarole")
        {
            Run("tutorial", 1920, 1080, 1920, 1200, false, name: "VideoComplete", texture: "Tutorial");
            Run("tutorial-pair", 1920, 1080, 1920, 1200, false, name: "VideoPart1", texture: "Tutorial 1");
        }
        return results.ToArray();
    }
}
