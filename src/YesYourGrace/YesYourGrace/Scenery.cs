namespace YesYourGrace;

// The game paints 100 pixels per world unit. Only repeat the named scenery layers.
// Actors, interactive props and the camera's input bounds stay in the original room.
internal sealed class Scenery
{
    private const float Pixels = 100f;
    private readonly string _scene;
    private readonly float _edge;
    private readonly int _span;
    private readonly int _sortingLayer;
    private readonly SpriteRenderer[] _layers;
    private readonly List<Strip> _strips = new();
    private float _left, _right;
    private int _columns, _skyColumns;

    internal Scenery(Transform geometry, string scene, float halfWidth)
    {
        _scene = scene;
        _edge = halfWidth * Pixels;
        _left = _right = _edge;
        _span = scene switch
        {
            "MainMenu" => 225,
            "Gardens" => 136,
            "Dungeon" => 233,
            "BedChamber" => 117,
            "CouncilChamber" => 114,
            "CastleWallDay" or "CastleWallIntro" or "CastleWallSiege" => 124,
            "Mountains" => 120,
            "SiegeEnd" => 60,
            _ => 137 // Throne room bays, including the wedding, trial and ending.
        };
        // The game parks characters and clickable props beyond the walls.
        _sortingLayer = SortingLayer.layers.OrderByDescending(layer => layer.value).First().id;
        _layers = geometry.GetComponentsInChildren<SpriteRenderer>(true)
            .Where(IsScenery).OrderBy(layer => layer.sortingOrder).ToArray();
        Plugin.Info($"Extending {scene} with {_layers.Length} background sprites.");
    }

    private bool IsScenery(SpriteRenderer layer)
    {
        var parent = layer.transform.parent;
        var group = parent ? parent.name : "";
        var name = layer.name;
        return _scene switch
        {
            "MainMenu" => group switch
            {
                "Water" or "Front" => true,
                "_SetGeometry" => name is "Sky" or "Mountains" or "CastleGround",
                "Castle" => name is "Wall" or "Bushes" or "ThroneRoom" or "CastleRightBuilding" or "BackTower"
                            || name.StartsWith("Anim_MediumFlag", StringComparison.Ordinal),
                _ => false
            },
            "ThroneRoom" or "ThroneRoomEnding" => group is "ThroneRoomDay" or "ThroneRoomNight" && name is "ThroneRoom" or "Frame",
            "GUIScene" => name == "ThroneRoom",
            "Gardens" => name is "Background" or "Front" or "FrameLeft" or "FrameRight" or "AssetsLeft" or "BuildingCover",
            "Dungeon" => name is "Background" or "Frame",
            "BedChamber" => name is "Background" or "HangingCurtains" or "Materials",
            "CouncilChamber" => name is "Background" or "Materials" or "LeftFrontWall" or "RightFrontWall"
                                or "BlackBackgroundBar" or "TorchHolders",
            "CastleWallDay" or "CastleWallIntro" or "CastleWallSiege" => IsWall(group, name),
            "Mountains" => name is "Sky" or "SkyDark" or "DarkCloudsOverMountains" or "FrontGround" or "FrameLeft" or "FrameRight"
                           || name.StartsWith("Mountain", StringComparison.Ordinal),
            "WeddingScene" => name is "ThroneRoomNight" or "Banners" or "Flowers" or "Fabrics" or "Candles"
                               or "FrameNight" or "ColumnFlowerL" or "ColumnFlowerR",
            "RoyalTrial" => name is "ThroneRoomNight" or "Banners" or "FrameNight",
            "SiegeEnd" => name == "SiegeEndingBG",
            _ => false
        };
    }

    private static bool IsWall(string group, string name)
    {
        // The same parallax group also contains the army and siege engines.
        if (group == "ParallaxBackground")
            return name is "Sky" or "SkyNight" or "Mountains" or "MountainsNight" or "Fields" or "FieldsNight" or "Forests" or "ForestsNight";
        return name is "CastleWall" or "WallDay" or "WallNight" or "WoodenPart" or "WoodenPartNight"
            or "Vegetation" or "VegetationNight" or "CWFrameDay" or "CWFrameNight" or "CastleWallCover"
            or "CastleWallCoverTOP" or "CastleWallCoverNight" or "CastleWallCoverNightTOP"
            or "SkyFading" or "Anim_Tower" or "Anim_TowerNight" or "TowerNight" or "TorchesTop";
    }

    internal void Draw(float halfWidth)
    {
        var limit = halfWidth * Pixels - .01f;
        if (limit <= _edge) return;
        while (_left < limit || _right < limit)
        {
            _left += Extend(-1, _left);
            _right += Extend(1, _right);
            _columns++;
        }
        // In the overhead view the horizon repeats over a longer distance than the wall.
        while (_scene == "SiegeEnd" && _edge + 170 * _skyColumns < limit)
        {
            var odd = (_skyColumns & 1) != 0;
            var start = _edge + 170 * _skyColumns++;
            foreach (var layer in _layers)
            {
                if (!layer) continue;
                var from = odd ? _edge - 170 : _edge;
                var to = odd ? _edge : _edge - 170;
                Copy(layer, -from, -to, -start, -1, true);
                Copy(layer, from, to, start, 1, true);
            }
        }
        foreach (var strip in _strips) strip.Sync();
    }

    // Walk away from either edge. Alternating the direction keeps adjoining pixels together.
    private int Extend(int side, float distance)
    {
        var length = _span;
        var from = side * _edge;
        var to = from - side * length;
        switch (_scene)
        {
            case "Gardens":
                // The rightmost arch contains the only door. Continue the left arcade on both sides.
                length = _columns == 0 ? 193 : 136;
                from = -_edge + 193 - length;
                to = -_edge + 193;
                break;
            case "BedChamber":
                from = -_edge;
                to = from + length;
                break;
            case "CastleWallDay" or "CastleWallIntro" or "CastleWallSiege" when side < 0:
                // Complete the left tower once, then continue the battlements from the right.
                if (_columns == 0)
                {
                    length = 149;
                    to = from + length;
                }
                else
                {
                    from = _edge;
                    to = from - length;
                }
                break;
            case "SiegeEnd" when side < 0:
                // Avoid the tower under the roof and the openings for the moving units.
                length = _columns == 0 ? 22 : 60;
                from = _columns == 0 ? -_edge : -46;
                to = _columns == 0 ? from + length : from - length;
                break;
        }
        var odd = (_columns & 1) != 0;
        var start = side * distance;
        foreach (var layer in _layers)
        {
            if (!layer) continue;
            if (_scene == "MainMenu")
            {
                if (layer.transform.parent.name == "Castle")
                {
                    if (side < 0 || _columns > 0) continue;
                    if (layer.name is "Wall" or "Bushes")
                    {
                        Copy(layer, 320, 222, 320, 1);
                        Copy(layer, 8, -119, 418, 1);
                        continue;
                    }
                }
                if (side > 0 && layer.name is "Mountains" or "CastleGround")
                {
                    Copy(layer, odd ? -95 : -320, odd ? -320 : -95, start, side);
                    continue;
                }
            }
            // Leave gaps between the foreground pines while continuing the mountains behind them.
            if (_scene == "Mountains" && (_columns % 4 is 1 or 2) && (layer.name is "FrameLeft" or "FrameRight")) continue;
            Copy(layer, odd ? to : from, odd ? from : to, start, side);
        }
        return length;
    }

    private void Copy(SpriteRenderer layer, float from, float to, float start, int side, bool sky = false)
    {
        var sprite = layer.sprite;
        if (!sprite) return;
        var original = layer.transform;
        var origin = original.position.x * Pixels - sprite.pivot.x;
        var left = Mathf.RoundToInt(Math.Min(from, to) - origin);
        var right = Mathf.RoundToInt(Math.Max(from, to) - origin);
        if (right <= 0 || left >= sprite.rect.width) return;

        var obj = new GameObject("Scenery", typeof(SpriteRenderer)) { layer = layer.gameObject.layer };
        obj.transform.SetParent(original, false);
        var copy = obj.GetComponent<SpriteRenderer>();
        copy.sortingLayerID = _sortingLayer;
        copy.sortingOrder = 1000 + layer.sortingOrder + (sky ? 1 : 0);
        copy.flipX = (to > from) != (side > 0);
        _strips.Add(new Strip(layer, copy, from, to, start, sky));
    }

    internal void Dispose()
    {
        foreach (var strip in _strips) strip.Dispose();
    }

    private sealed class Strip
    {
        private readonly SpriteRenderer _source, _copy;
        private readonly float _from, _to, _start;
        private readonly bool _sky;
        private readonly Dictionary<Sprite, Sprite> _frames = new();
        private Sprite _last;

        internal Strip(SpriteRenderer source, SpriteRenderer copy, float from, float to, float start, bool sky)
        {
            _source = source;
            _copy = copy;
            _from = from;
            _to = to;
            _start = start;
            _sky = sky;
        }

        internal void Sync()
        {
            if (!_source || !_copy) return;
            var frame = _source.sprite;
            var visible = _source.enabled && frame;
            if (_copy.enabled != visible) _copy.enabled = visible;
            if (!visible) return;
            if (_copy.color != _source.color) _copy.color = _source.color;
            if (frame == _last) return;
            _last = frame;

            // The tower changes dimensions during the siege. Clip each frame to its own rect.
            var rect = frame.rect;
            var x = _source.transform.position.x;
            var origin = x * Pixels - frame.pivot.x;
            var left = Mathf.Max(0, Mathf.RoundToInt(Math.Min(_from, _to) - origin));
            var right = Mathf.Min(Mathf.RoundToInt(rect.width), Mathf.RoundToInt(Math.Max(_from, _to) - origin));
            if (left >= right)
            {
                _copy.sprite = null;
                return;
            }
            var centre = _start + (_copy.flipX ? -1 : 1) * (origin + (left + right) * .5f - _from);
            var y = _sky ? (rect.height - frame.pivot.y) / Pixels : 0f;
            _copy.transform.localPosition = new Vector3(centre / Pixels - x, y, 0f);
            if (!_frames.TryGetValue(frame, out var crop))
            {
                rect.x += left;
                rect.width = right - left;
                if (_sky)
                {
                    rect.y += rect.height - 147;
                    rect.height = 147;
                }
                crop = Sprite.Create(frame.texture, rect, new Vector2(.5f, _sky ? 1f : frame.pivot.y / rect.height),
                    frame.pixelsPerUnit, 0, SpriteMeshType.FullRect);
                _frames.Add(frame, crop);
            }
            _copy.sprite = crop;
        }

        internal void Dispose()
        {
            if (_copy) UnityEngine.Object.Destroy(_copy.gameObject);
            foreach (var crop in _frames.Values) UnityEngine.Object.Destroy(crop);
        }
    }
}
