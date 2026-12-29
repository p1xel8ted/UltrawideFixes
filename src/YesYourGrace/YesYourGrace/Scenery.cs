namespace YesYourGrace;

// These two scenes use 640-pixel paintings at 100 pixels per world unit.
// Repeat only the scenery. Actors, hotspots and the menu's single gate stay in the original view.
internal sealed class Scenery
{
    private const int Edge = 320;
    private const float Pixels = 100f;
    private readonly bool _title;
    private readonly int _span;
    private readonly int _sortingLayer;
    private readonly SpriteRenderer[] _layers;
    private readonly List<Strip> _strips = new();
    private int _columns;

    internal Scenery(Transform geometry, bool title)
    {
        _title = title;
        _span = title ? 225 : 137;
        // The game parks characters and clickable props beyond the walls. Cover them with the room.
        _sortingLayer = SortingLayer.layers.OrderByDescending(layer => layer.value).First().id;
        _layers = geometry.GetComponentsInChildren<SpriteRenderer>(true)
            .Where(IsScenery).OrderBy(layer => layer.sortingOrder).ToArray();
    }

    private bool IsScenery(SpriteRenderer layer)
    {
        var parent = layer.transform.parent.name;
        if (!_title)
            return parent is "ThroneRoomDay" or "ThroneRoomNight" && layer.name is "ThroneRoom" or "Frame";

        return parent switch
        {
            "Water" or "Front" => true,
            "_SetGeometry" => layer.name is "Sky" or "Mountains" or "CastleGround",
            "Castle" => layer.name is "Wall" or "Bushes" or "ThroneRoom" or "CastleRightBuilding" or "BackTower"
                        || layer.name.StartsWith("Anim_MediumFlag", StringComparison.Ordinal),
            _ => false
        };
    }

    internal void Draw(float halfWidth)
    {
        var extra = halfWidth * Pixels - Edge;
        if (extra <= 0.01f) return;
        while (_columns * _span < extra)
        {
            AddColumn(_columns++);
        }
        foreach (var strip in _strips) strip.Sync();
    }

    private void AddColumn(int column)
    {
        var outer = (column & 1) == 0;
        var start = Edge + (outer ? column : column + 1) * _span;
        var step = outer ? _span : -_span;
        foreach (var layer in _layers)
        {
            if (!layer) continue;
            if (_title && layer.transform.parent.name == "Castle")
            {
                if (column != 0) continue;
                if (layer.name is "Wall" or "Bushes")
                {
                    // Finish the right bastion, then use the other end of the wall to close the castle.
                    Copy(layer, 320, 222, 320, 418);
                    Copy(layer, 8, -119, 418, 545);
                }
                else Copy(layer, Edge, Edge - _span, start, start + step);
                continue;
            }

            Copy(layer, -Edge, -Edge + _span, -start, -start - step);
            // The land beneath the castle is unfinished. Continue the left hillside on the right.
            if (_title && layer.name is "Mountains" or "CastleGround")
                Copy(layer, -Edge, -Edge + _span, start, start + step);
            else
                Copy(layer, Edge, Edge - _span, start, start + step);
        }
    }

    private void Copy(SpriteRenderer layer, int from, int to, int start, int end)
    {
        var sprite = layer.sprite;
        if (!sprite) return;
        var original = layer.transform;
        var origin = Mathf.RoundToInt(original.position.x * Pixels - sprite.pivot.x);
        var left = Math.Max(origin, Math.Min(from, to));
        var right = Math.Min(origin + Mathf.RoundToInt(sprite.rect.width), Math.Max(from, to));
        if (left >= right) return;

        var flip = (to > from) != (end > start);
        var centre = start + (flip ? -1 : 1) * ((left + right) * 0.5f - from);
        var obj = new GameObject("Scenery", typeof(SpriteRenderer)) { layer = layer.gameObject.layer };
        // Inherit the original layer's vertical parallax, including the menu camera pan.
        obj.transform.SetParent(original, false);
        obj.transform.localPosition = new Vector3(centre / Pixels - original.position.x, 0f, 0f);
        var copy = obj.GetComponent<SpriteRenderer>();
        copy.sortingLayerID = _sortingLayer;
        copy.sortingOrder = 1000 + layer.sortingOrder;
        copy.flipX = flip;
        _strips.Add(new Strip(layer, copy, left - origin, right - left));
    }

    internal void Dispose()
    {
        foreach (var strip in _strips) strip.Dispose();
    }

    private sealed class Strip
    {
        private readonly SpriteRenderer _source, _copy;
        private readonly int _offset, _width;
        private readonly Dictionary<Sprite, Sprite> _frames = new();
        private Sprite _last;

        internal Strip(SpriteRenderer source, SpriteRenderer copy, int offset, int width)
        {
            _source = source;
            _copy = copy;
            _offset = offset;
            _width = width;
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
            if (!_frames.TryGetValue(frame, out var crop))
            {
                // Use the full sprite rect. Unity trims transparent columns from textureRect.
                var rect = frame.rect;
                rect.x += _offset;
                rect.width = _width;
                crop = Sprite.Create(frame.texture, rect, new Vector2(.5f, frame.pivot.y / rect.height),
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
