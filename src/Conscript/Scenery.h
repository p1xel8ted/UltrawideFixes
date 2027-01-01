#pragma once

// The entrance and river rooms both finish with four columns of the same
// grass tile. Extend the scenery without copying gameplay objects.
static Builtin b_floorMap{ "layer_tilemap_get_id" }, b_tileSet{ "tilemap_get_tileset" },
    b_tileWidth{ "tilemap_get_tile_width" }, b_columns{ "tilemap_get_width" }, b_rows{ "tilemap_get_height" },
    b_tile{ "tilemap_get" }, b_makeMap{ "layer_tilemap_create" }, b_fill{ "tilemap_clear" },
    b_depth{ "layer_get_depth" }, b_makeLayer{ "layer_create" }, b_removeLayer{ "layer_destroy" },
    b_tree{ "layer_sprite_create" };

static EventFn o_roomStart;
static bool g_checkFloor;
static double g_roomSpan;
static void RoomStart(void* self, void* other)
{
    g_checkFloor = true;
    g_roomSpan = 0;
    o_roomStart(self, other);
}

static void ExtendGround(void* self, void* other)
{
    if (!g_checkFloor || !g_roomSpan) return;
    g_checkFloor = false;
    if (g_roomSpan != 1000 && g_roomSpan != 1280) return;
    auto call = [&](const Builtin& fn, std::initializer_list<RValue> values) {
        RValue result{}, args[6]{};
        if (values.size() > _countof(args)) return RValue{ -1 };
        memcpy(args, values.begin(), values.size() * sizeof(RValue));
        fn.Fn()(&result, self, other, (int)values.size(), args);
        return result;
    };
    auto valid = [](RValue id) { return id.kind == 15 || Number(&id) >= 0; };
    auto number = [](RValue v) { return Number(&v); };
    const char* name = "FloorandWalls";
    RValue floor{};
    floor.kind = 1;
    floor.pointer = &name;
    if (!(number(call(b_layerExists, { floor })) > 0)) return;
    RValue map = call(b_floorMap, { floor });
    if (!valid(map) || number(call(b_tileWidth, { map })) != 16) return;
    int cols = g_roomSpan == 1000 ? 63 : 80;
    int rows = g_roomSpan == 1000 ? 44 : 63;
    if (number(call(b_columns, { map })) != cols || number(call(b_rows, { map })) != rows) return;
    RValue grass = call(b_tile, { map, { 0 }, { 0 } });
    if (!(Number(&grass) > 0)) return;
    for (int y = 0; y < rows; ++y)
    {
        for (int x : { 0, 1, 2, 3, cols-4, cols-3, cols-2, cols-1 })
        {
            if (number(call(b_tile, { map, { double(x) }, { double(y) } })) != Number(&grass)) return;
        }
    }
    for (int x = 0; x < cols; ++x)
    {
        if (number(call(b_tile, { map, { double(x) }, { 0 } })) != Number(&grass) ||
            number(call(b_tile, { map, { double(x) }, { double(rows - 1) } })) != Number(&grass)) return;
    }
    double depth = number(call(b_depth, { floor }));
    RValue set = call(b_tileSet, { map });
    if (!valid(set) || !std::isfinite(depth)) return;
    RValue layer = call(b_makeLayer, { { depth + 2 } });
    if (!valid(layer)) return;
    // Keep the original map intact. The new layer belongs to this room.
    struct Strip { double x, y, width, height; };
    const double across = double(cols), down = double(rows);
    const Strip strips[]{ { -1024, 0, 64, down }, { 16 * across, 0, 64, down },
        { -1024, -320, across + 128, 20 }, { -1024, 16 * down, across + 128, 20 } };
    for (auto strip : strips)
    {
        RValue side = call(b_makeMap, { layer, { strip.x }, { strip.y }, set, { strip.width }, { strip.height } });
        if (valid(side))
        {
            call(b_fill, { side, grass });
            if (number(call(b_tile, { side, { 0 }, { 0 } })) == Number(&grass)) continue;
        }
        call(b_removeLayer, { layer });
        Log("Could not extend the ground. Removed the extra layer.");
        return;
    }
    Log("Extended %dx%d floor with tile %.0f.", cols, rows, Number(&grass));
    if (cols != 63 || !b_tree.Fn() || !b_assetIndex.Fn() || !b_spriteWidth.Fn() || !b_spriteHeight.Fn()) return;
    // The entrance has two kinds of static tree cluster at both edges.
    // Keep them in the scenery layer, behind every interactive object.
    RValue trees[2]{};
    if (!FindSprite(self, other, "spr_deadTree_cluster1", 191, 168, trees[0]) ||
        !FindSprite(self, other, "spr_deadTree_cluster2", 213, 271, trees[1])) return;
    RValue edge = call(b_makeLayer, { { depth + 1 } });
    if (!valid(edge)) return;
    for (int dir : { -1, 1 })
    {
        for (int i = 0; i < 7; ++i)
        {
            for (int j = 0; j < 6; ++j)
            {
                int seed = 13 * i + 7 * j + dir + 1;
                double x = (dir < 0 ? 0 : g_roomSpan) + dir * (116 + 136 * i + seed % 47);
                double y = 52 + j * 148 + (seed * 17) % 73;
                call(b_tree, { edge, { x }, { y }, trees[(seed / 3) % 2] });
            }
        }
    }
}
