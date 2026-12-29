global using HarmonyLib;
global using UnityEngine;
global using UnityEngine.UI;
using System.Runtime.CompilerServices;

namespace UnityEngine
{
    public static class Screen
    {
        public static int width, height;
    }

    public struct Vector2(float width, float height)
    {
        public float x = width;
        public float y = height;
    }

    public class Display
    {
        public static Display[] displays = { new(), new() };
        public int renderingWidth, renderingHeight;
    }

    public enum RenderMode { ScreenSpaceOverlay, ScreenSpaceCamera, WorldSpace }

    public class Transform
    {
        public string name = "Root";
        public Transform root => this;
    }

    public class Canvas
    {
        public bool isRootCanvas = true;
        public RenderMode renderMode;
        public string name = "HUD";
        public Transform transform = new();
        public int targetDisplay;
        public static implicit operator bool(Canvas canvas) => canvas is not null;
    }
}

namespace UnityEngine.UI
{
    // Simulate Unity's dispatch. Record the applied scale separately from the game's settings.
    public class CanvasScaler
    {
        public enum ScaleMode { ConstantPixelSize, ScaleWithScreenSize, ConstantPhysicalSize }
        public enum ScreenMatchMode { MatchWidthOrHeight, Expand, Shrink }

        public Canvas m_Canvas = new();
        public Vector2 referenceResolution = new(1920, 1080);
        public ScaleMode uiScaleMode = ScaleMode.ScaleWithScreenSize;
        public ScreenMatchMode screenMatchMode = ScreenMatchMode.Shrink;
        public float matchWidthOrHeight = 0.35f;
        public float referencePixelsPerUnit = 137f;
        public (ScaleMode, ScreenMatchMode, float) Settings => (uiScaleMode, screenMatchMode, matchWidthOrHeight);
        public float AppliedScale, AppliedPixelsPerUnit;
        public Action DuringScale;
        public bool UsedOriginal;
        public int GetInstanceID() => GetHashCode();

        [MethodImpl(MethodImplOptions.NoInlining)]
        public void Handle()
        {
            UsedOriginal = false;
            if (m_Canvas && m_Canvas.isRootCanvas && m_Canvas.renderMode != RenderMode.WorldSpace &&
                uiScaleMode == ScaleMode.ScaleWithScreenSize)
            {
                HandleScaleWithScreenSize();
            }
            else
            {
                UsedOriginal = true;
            }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        public void HandleScaleWithScreenSize(int unused) { }

        [MethodImpl(MethodImplOptions.NoInlining)]
        public void HandleScaleWithScreenSize()
        {
            UsedOriginal = true;
            var x = Screen.width / referenceResolution.x;
            var y = Screen.height / referenceResolution.y;
            SetScaleFactor(screenMatchMode switch
            {
                ScreenMatchMode.Expand => Math.Min(x, y),
                ScreenMatchMode.Shrink => Math.Max(x, y),
                _ => (float)(Math.Pow(x, 1 - matchWidthOrHeight) * Math.Pow(y, matchWidthOrHeight))
            });
            SetReferencePixelsPerUnit(referencePixelsPerUnit);
        }

        public void SetScaleFactor(float value)
        {
            AppliedScale = value;
            DuringScale?.Invoke();
        }

        public void SetReferencePixelsPerUnit(float value) => AppliedPixelsPerUnit = value;

        [MethodImpl(MethodImplOptions.NoInlining)]
        public void OnDisable() { }
    }
}
