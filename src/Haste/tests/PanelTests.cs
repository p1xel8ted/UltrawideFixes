global using UnityEngine;
using System;
using System.Collections.Generic;
using System.Reflection;

namespace UnityEngine
{
    public struct Vector3(float x, float y, float z)
    {
        public float x = x;
        public float y = y;
        public float z = z;
    }

    public class Transform(float x)
    {
        public readonly Dictionary<string, Transform> Children = new();
        public Transform Find(string path) => Children.GetValueOrDefault(path);
        public bool Destroyed;
        public static implicit operator bool(Transform target) => target != null && !target.Destroyed;

        private Vector3 _scale = new(x, 1, 1);
        public Vector3 localScale
        {
            get => Destroyed ? throw new InvalidOperationException("Read destroyed transform") : _scale;
            set => _scale = Destroyed ? throw new InvalidOperationException("Wrote destroyed transform") : value;
        }
    }

    public class MonoBehaviour
    {
        public Transform transform;
    }
}

namespace Haste
{
    public static class Plugin
    {
        public static float CurrentAspect;
    }

    public static class PanelTests
    {
        private const string Box = "Anim/Box";
        private const string Tier = "Anim/TeirDisplay";

        private static void Call(ScaleForcer panel, string callback)
        {
            typeof(ScaleForcer).GetMethod(callback, BindingFlags.Instance | BindingFlags.NonPublic).Invoke(panel, null);
        }

        private static ScaleForcer Create(float main, float box, float tier)
        {
            var root = new Transform(main);
            root.Children[Box] = new Transform(box);
            root.Children[Tier] = new Transform(tier);
            var panel = new ScaleForcer { transform = root };
            Plugin.CurrentAspect = 1920f / 1080;
            Call(panel, "OnEnable");
            return panel;
        }

        private static void Tick(ScaleForcer panel, int width, int height = 1000)
        {
            Plugin.CurrentAspect = (float)width / height;
            Call(panel, "LateUpdate");
        }

        private static void Check(string label, Vector3 actual, float x, float y, float z)
        {
            var values = FormattableString.Invariant($"{label} ({actual.x}, {actual.y}, {actual.z})");
            if (actual.x != x || actual.y != y || actual.z != z)
            {
                throw new Exception($"{values}, expected ({x}, {y}, {z})");
            }
            Console.WriteLine($"PASS {values}");
        }

        private static void CheckPanel(string label, ScaleForcer panel, float main, float box, float tier)
        {
            var root = panel.transform;
            Check(label, new Vector3(root.localScale.x, root.Find(Box).localScale.x, root.Find(Tier).localScale.x), main, box, tier);
        }

        public static void Run()
        {
            var a = Create(1, .9f, 1.1f);
            var b = Create(1.2f, .8f, .95f);
            Tick(a, 1920, 1080);
            CheckPanel("Initial 1920x1080", a, 1, .9f, 1.1f);
            for (var frame = 0; frame < 100; frame++)
            {
                Tick(a, 3840, 1080);
            }
            CheckPanel("100 frames at 3840x1080", a, 1.5f, .7f, .7f);
            Tick(b, 5760, 1080);
            CheckPanel("Concurrent second panel", b, 2.1f, .5f, .5f);
            Tick(a, 1920, 1080);
            CheckPanel("Return to 1920x1080", a, 1, .9f, 1.1f);
            Tick(b, 3200);
            CheckPanel("Second panel at 3.2", b, 1.2f, .8f, .95f);

            foreach (var width in new[] { 2999, 3000, 3001, 3499 })
            {
                Tick(a, 3500);
                CheckPanel("At 3.5", a, 1.5f, .7f, .7f);
                Tick(a, width);
                CheckPanel($"Return to {width}x1000", a, 1, .9f, 1.1f);
            }
            Tick(a, 5299);
            CheckPanel("Below 5.3", a, 1.5f, .7f, .7f);
            Tick(a, 5300);
            CheckPanel("At 5.3", a, 2.1f, .5f, .5f);
            var root = a.transform;
            var oldBox = root.Find(Box);
            oldBox.localScale = new Vector3(.63f, .8f, .4f);
            root.localScale = new Vector3(2.1f, 1.25f, .85f);
            Tick(a, 3500);
            Check("Box XYZ after outside edit while wide", oldBox.localScale, .7f, .8f, .4f);
            root.Find(Tier).localScale = new Vector3(.70001f, 2, 3);
            Tick(a, 3200);
            Check("Root XYZ after wide modes", root.localScale, 1, 1.25f, .85f);
            Check("Box XYZ refreshed baseline", oldBox.localScale, .63f, .8f, .4f);
            Check("Tier XYZ outside edit before narrow", root.Find(Tier).localScale, .70001f, 2, 3);

            Tick(a, 3500);
            root.Children[Box] = new Transform(.82f);
            root.Find(Tier).Destroyed = true;
            root.Children.Remove(Tier);
            Tick(a, 3500);
            Check("Detached box XYZ", oldBox.localScale, .63f, .8f, .4f);
            Check("Replacement box XYZ", root.Find(Box).localScale, .7f, 1, 1);
            root.Children[Tier] = new Transform(.97f);
            Tick(a, 5300);
            CheckPanel("Late tier replacement", a, 2.1f, .5f, .5f);
            root.localScale = new Vector3(.88f, 2, 3);
            Call(a, "OnDisable");
            CheckPanel("Disable after outside root edit", a, .88f, .82f, .97f);
            root.Find(Box).localScale = new Vector3(.5f, 4, 5);
            Call(a, "OnEnable");
            Tick(a, 3500);
            Call(a, "OnDestroy");
            CheckPanel("Destroy after re-enable", a, .88f, .5f, .97f);
            Call(a, "OnDestroy");
            Check("Repeated cleanup box XYZ", root.Find(Box).localScale, .5f, 4, 5);
        }
    }
}
