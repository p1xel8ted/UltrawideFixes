namespace NeonInferno;

// These scenes stop drawing at the original camera edge. Extend only the opaque
// margins and the scrolling road. All added renderers share the scene's textures.
internal static class Scenery
{
    private static readonly List<GameObject> Panels = new();
    private static readonly List<Sprite> Strips = new();
    private static Texture2D _backdrop;
    private static S6MCShot5 _closingLine;
    private static ChildAlphaController _portrait;
    private static readonly List<SpriteRenderer> Margins = new(2);
    private static int _width, _height;

    internal static void Clear()
    {
        foreach (var panel in Panels)
        {
            if (panel)
            {
                UnityEngine.Object.Destroy(panel);
            }
        }
        foreach (var strip in Strips)
        {
            if (strip)
            {
                UnityEngine.Object.Destroy(strip);
            }
        }
        Panels.Clear();
        Margins.Clear();
        _closingLine = null;
        _portrait = null;
        Strips.Clear();
        if (_backdrop)
        {
            UnityEngine.Object.Destroy(_backdrop);
        }
        _backdrop = null;
        _width = _height = 0;
    }

    // Wait for ScrollTexture.Start to create the materials which it animates.
    internal static void Fit(Camera camera)
    {
        if (_width == View.Width && _height == View.Height)
        {
            FadeMargins();
            return;
        }
        Clear();
        _width = View.Width;
        _height = View.Height;
        if (_width == 424 && _height == 240) return;
        if (camera.clearFlags == CameraClearFlags.Skybox)
        {
            Backdrop(camera);
        }
        if (_width == 424) return;

        switch (SceneManager.GetActiveScene().name)
        {
            case "S4_Lounge":
                var wall = UnityEngine.Object.FindAnyObjectByType<LoungeController>()?.StageMesh;
                if (!wall)
                {
                    wall = GameObject.Find("Lounge/SceneBase")?.GetComponent<MeshRenderer>();
                }
                if (wall && wall.sharedMaterial && wall.sharedMaterial.HasProperty("Albedo") &&
                    wall.sharedMaterial.GetTexture("Albedo") is Texture2D { width: 1952, height: 240 } room)
                {
                    // The stage starts here. The other end leads into the lift.
                    Extend(wall, room, 54, -1);
                }
                break;
            case "S1_Highway":
            case "S1_Boss":
                var sky = GameObject.Find("Sky")?.GetComponent<SpriteRenderer>();
                var city = UnityEngine.Object.FindAnyObjectByType<CityBase>()?.GetComponent<SpriteRenderer>();
                if (sky && sky.sprite && sky.sprite.texture is { width: 576, height: 272 } night)
                {
                    Extend(sky, night, 128, -1);
                    Extend(sky, night, 128, 1);
                }
                if (city && city.sprite && city.sprite.texture is { width: 996, height: 272 } water)
                {
                    Extend(city, water, 96, -1);
                    Extend(city, water, 96, 1);
                }
                var road = GameObject.Find("RoadTile")?.GetComponent<MeshRenderer>();
                if (road && road.TryGetComponent<MeshFilter>(out var mesh) && mesh.sharedMesh)
                {
                    var lights = road.GetComponentInChildren<SpriteRenderer>();
                    var span = road.bounds.size.x;
                    if (span <= 0) break;
                    for (int i = 0; i * span < (_width - 424) / 120f; i++)
                    {
                        ContinueRoad(road, mesh, lights, (i + 1) * span);
                        ContinueRoad(road, mesh, lights, -(i + 1) * span);
                    }
                }
                break;
            default:
                return;
        }
        Plugin.Info($"Extended the background beyond 424 pixels with {Panels.Count} renderers.");
    }

    // Fixed illustrations have no art outside the centre. Cover only the sky
    // behind those margins, leaving any real scenery and the original frame alone.
    private static void Backdrop(Camera camera)
    {
        _backdrop = new Texture2D(1, 64, TextureFormat.RGBA32, false) { wrapMode = TextureWrapMode.Clamp };
        var top = new Color32(13, 11, 33, 255);
        var centre = new Color32(51, 21, 48, 255);
        var bottom = new Color32(11, 12, 26, 255);
        for (int y = 0; y < 64; y++)
        {
            float t = y / 63f;
            var colour = Color.Lerp(bottom, top, t);
            _backdrop.SetPixel(0, y, Color.Lerp(colour, centre, Mathf.Pow(Mathf.Sin(Mathf.PI * t), 3f)));
        }
        _backdrop.Apply(false, true);
        var gradient = Sprite.Create(_backdrop, new Rect(0, 0, 1, 64), new Vector2(.5f, .5f), 60f, 0, SpriteMeshType.FullRect);
        Strips.Add(gradient);
        bool wide = _width > 424;
        var margin = (wide ? _width - 424f : _height - 240f) / 2;
        for (int side = -1; side <= 1; side += 2)
        {
            var panel = new GameObject("Stage backdrop");
            Panels.Add(panel);
            panel.transform.SetParent(camera.transform, false);
            float x = wide ? side * (212f + margin / 2) : 0;
            float y = wide ? 0 : side * (120f + margin / 2);
            panel.transform.localPosition = new Vector3(x / 60f, y / 60f, camera.farClipPlane - 1);
            panel.transform.localScale = wide ? new Vector3(margin, 240f / 64f, 1) : new Vector3(424, margin / 64f, 1);
            var sprite = panel.AddComponent<SpriteRenderer>();
            sprite.sortingOrder = short.MinValue;
            sprite.sprite = gradient;
            Margins.Add(sprite);
        }
        if (SceneManager.GetActiveScene().name == "S6_MidCutscene")
        {
            _closingLine = UnityEngine.Object.FindAnyObjectByType<S6MCShot5>(FindObjectsInactive.Include);
            var shot = UnityEngine.Object.FindAnyObjectByType<S6MCShot4>(FindObjectsInactive.Include);
            _portrait = shot ? shot.GetComponent<ChildAlphaController>() : null;
            FadeMargins();
        }
        Plugin.Info("Added a backdrop outside the original frame where the default sky would show through.");
    }

    // The last line appears over black as the preceding portrait dissolves.
    // The game destroys the portrait when its alpha reaches zero.
    private static void FadeMargins()
    {
        if (!_closingLine || !_closingLine.isActiveAndEnabled) return;
        var colour = Color.Lerp(Color.black, Color.white, _portrait ? _portrait.Alpha : 0f);
        foreach (var margin in Margins)
        {
            if (margin && margin.color != colour)
            {
                margin.color = colour;
            }
        }
    }

    private static GameObject Panel(Renderer source)
    {
        var panel = new GameObject("Scenery margin") { layer = source.gameObject.layer };
        Panels.Add(panel);
        return panel;
    }

    private static void Extend(Renderer source, Texture2D texture, int columns, int side)
    {
        var strip = Sprite.Create(texture, new Rect(side < 0 ? 0 : texture.width - columns, 0, columns, texture.height),
            new Vector2(.5f, .5f), 60f, 0, SpriteMeshType.FullRect);
        Strips.Add(strip);
        var bounds = source.bounds;
        var width = _width / 120f;
        var panel = Panel(source);
        panel.transform.position = new Vector3(bounds.center.x + side * (bounds.extents.x + width / 2 - 1f / 60),
            bounds.center.y, bounds.max.z + .05f);
        panel.transform.localScale = new Vector3(width * 60 / columns, bounds.size.y * 60 / texture.height, 1);
        panel.transform.SetParent(source.transform, true);
        var sprite = panel.AddComponent<SpriteRenderer>();
        sprite.sprite = strip;
        sprite.sortingLayerID = source.sortingLayerID;
        sprite.sortingOrder = source.sortingOrder - 1;
        if (source is MeshRenderer)
        {
            sprite.color = new Color(.45f, .36f, .4f);
        }
    }

    private static void ContinueRoad(MeshRenderer road, MeshFilter mesh, SpriteRenderer lights, float offset)
    {
        var panel = Panel(road);
        panel.transform.SetParent(road.transform, false);
        panel.transform.position += Vector3.right * offset;
        panel.AddComponent<MeshFilter>().sharedMesh = mesh.sharedMesh;
        panel.AddComponent<MeshRenderer>().sharedMaterial = road.sharedMaterial;
        if (!lights || !lights.sprite) return;
        var glow = Panel(lights);
        glow.transform.SetParent(lights.transform, false);
        glow.transform.position += Vector3.right * offset;
        var neon = glow.AddComponent<SpriteRenderer>();
        neon.sprite = lights.sprite;
        neon.sharedMaterial = lights.sharedMaterial;
        neon.sortingLayerID = lights.sortingLayerID;
        neon.sortingOrder = lights.sortingOrder;
        neon.color = lights.color;
    }
}
