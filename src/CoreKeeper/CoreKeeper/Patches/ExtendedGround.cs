using Pug.UnityExtensions;
using Unity.Collections;
using Unity.Entities;
using Unity.Mathematics;
using Unity.NetCode;
using Unity.NetCode.LowLevel;

namespace CoreKeeper.Patches;

// Experimental. The game sends each player one strip of ground 64 tiles wide, and that width can't be
// changed. With this on, the host sends two more strips, one each side of the normal one, and the
// client joins all three together before drawing.
[Harmony]
public static class ExtendedGround
{
    // How far left and right of the normal strip the extra ones sit. Less than 64 so they overlap a little.
    private const int SideOffset = 60;
    private const int StripWidth = 64;
    private const int StripHeight = 48;

    // ---------- Host side ----------

    private static World _serverWorld;
    private static readonly Dictionary<Entity, Dictionary<TileCD, Entity>[]> SideStrips = new();
    private static readonly List<Entity> GonePlayers = [];
    private static readonly List<TileCD> GoneLayers = [];
    private static readonly Dictionary<TileCD, int> WorkIndex = new();
    private static ClientSubMapLayerCD[] _work = new ClientSubMapLayerCD[128];
    private static int _workCount;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(CreateClientSubMapSystem), nameof(CreateClientSubMapSystem.OnUpdate))]
    public static void CreateClientSubMapSystem_OnUpdate(CreateClientSubMapSystem __instance)
    {
        if (__instance.World != _serverWorld)
        {
            _serverWorld = __instance.World;
            SideStrips.Clear();
        }

        var em = __instance.EntityManager;
        if (!Plugin.ExtendedGround || __instance.clientSubmapPrefabEntity == Entity.Null)
        {
            RemoveAllSideStrips(em);
            return;
        }

        __instance.CheckedStateRef.Dependency.Complete();

        var chunks = __instance.__query_526967125_4.GetSingleton<SubMapRegistry>().IndexToEntity;
        var players = __instance.__query_526967125_2.ToEntityArray(Allocator.Temp);

        foreach (var player in players)
        {
            var ghost = em.GetComponentData<PlayerGhost>(player);
            if (ghost.connection == Entity.Null || !em.HasComponent<NetworkId>(ghost.connection)) continue;

            var networkId = em.GetComponentData<NetworkId>(ghost.connection).Value;
            if (!SideStrips.TryGetValue(player, out var sides))
            {
                sides = [new Dictionary<TileCD, Entity>(), new Dictionary<TileCD, Entity>()];
                SideStrips.Add(player, sides);
            }

            var centre = ghost.cameraPosition.RoundToInt2();
            for (var side = 0; side < 2; side++)
            {
                var viewPoint = centre + new int2(side == 0 ? -SideOffset : SideOffset, 0);
                BuildStrip(em, chunks, viewPoint, __instance.defaultTiles);
                ApplyStrip(em, __instance.clientSubmapPrefabEntity, sides[side], networkId);
            }
        }

        // Players who have left.
        GonePlayers.Clear();
        foreach (var player in SideStrips.Keys)
        {
            if (!players.Contains(player))
            {
                GonePlayers.Add(player);
            }
        }

        foreach (var player in GonePlayers)
        {
            RemoveSideStrips(em, SideStrips[player]);
            SideStrips.Remove(player);
        }

        players.Dispose();
    }

    // Same work the game does for the normal strip: copy each kind of tile out of the map chunks the
    // strip covers, then fill anywhere with no tile at all with the default ground and wall.
    private static void BuildStrip(EntityManager em, NativeParallelHashMap<int2, Entity> chunks, int2 viewPoint, NativeArray<TileCD> defaultTiles)
    {
        _workCount = 0;
        WorkIndex.Clear();

        var start = viewPoint - new int2(StripWidth, StripHeight) / 2;
        var end = start + new int2(StripWidth, StripHeight) - 1;
        var firstChunk = start >> 6;
        var lastChunk = end >> 6;

        for (var cx = firstChunk.x; cx <= lastChunk.x; cx++)
        {
            for (var cy = firstChunk.y; cy <= lastChunk.y; cy++)
            {
                var chunkIndex = new int2(cx, cy);
                if (!chunks.TryGetValue(chunkIndex, out var chunkEntity)) continue;

                var chunkStart = chunkIndex * 64;
                var overlapStart = math.max(chunkStart, start);
                var overlapEnd = math.min(chunkStart + 63, end);
                var layers = em.GetBuffer<SubMapLayerBuffer>(chunkEntity, true);
                for (var i = 0; i < layers.Length; i++)
                {
                    var source = layers[i].data;
                    var index = WorkSlot(source.layer, viewPoint);
                    CreateClientSubMapSystem.PackSrcIntoDest(overlapStart, overlapEnd, chunkStart, start, ref source, ref _work[index].data);
                }
            }
        }

        if (defaultTiles.Length == 0) return;

        var filled = _workCount;
        var defaults = new int[defaultTiles.Length];
        for (var i = 0; i < defaultTiles.Length; i++)
        {
            defaults[i] = WorkSlot(defaultTiles[i], viewPoint);
        }

        for (var row = 0; row < StripHeight; row++)
        {
            var empty = ulong.MaxValue;
            for (var i = 0; i < filled; i++)
            {
                empty &= ~_work[i].data.Row(row);
            }

            if (empty == 0) continue;

            foreach (var index in defaults)
            {
                _work[index].data.Row(row) |= empty;
            }
        }
    }

    private static int WorkSlot(TileCD layer, int2 viewPoint)
    {
        if (WorkIndex.TryGetValue(layer, out var index)) return index;

        if (_workCount == _work.Length)
        {
            Array.Resize(ref _work, _work.Length * 2);
        }

        index = _workCount++;
        _work[index] = new ClientSubMapLayerCD { layer = layer };
        _work[index].data.viewPoint = viewPoint;
        WorkIndex.Add(layer, index);
        return index;
    }

    private static void ApplyStrip(EntityManager em, Entity prefab, Dictionary<TileCD, Entity> strip, int networkId)
    {
        for (var i = 0; i < _workCount; i++)
        {
            if (CreateClientSubMapSystem.IsEmpty(ref _work[i].data))
            {
                WorkIndex.Remove(_work[i].layer);
                continue;
            }

            if (!strip.TryGetValue(_work[i].layer, out var entity) || !em.Exists(entity))
            {
                entity = em.Instantiate(prefab);
                em.SetComponentData(entity, new OnlyRelevantForConnectionCD { networkId = networkId });
                em.SetComponentData(entity, new GhostOwner { NetworkId = networkId });
                strip[_work[i].layer] = entity;
            }

            em.SetComponentData(entity, _work[i]);
        }

        // Kinds of tile that are no longer anywhere in this strip.
        GoneLayers.Clear();
        foreach (var layer in strip.Keys)
        {
            if (!WorkIndex.ContainsKey(layer))
            {
                GoneLayers.Add(layer);
            }
        }

        foreach (var layer in GoneLayers)
        {
            if (em.Exists(strip[layer]))
            {
                em.DestroyEntity(strip[layer]);
            }

            strip.Remove(layer);
        }
    }

    private static void RemoveAllSideStrips(EntityManager em)
    {
        if (SideStrips.Count == 0) return;

        foreach (var sides in SideStrips.Values)
        {
            RemoveSideStrips(em, sides);
        }

        SideStrips.Clear();
    }

    private static void RemoveSideStrips(EntityManager em, Dictionary<TileCD, Entity>[] sides)
    {
        foreach (var strip in sides)
        {
            foreach (var entity in strip.Values)
            {
                if (em.Exists(entity))
                {
                    em.DestroyEntity(entity);
                }
            }

            strip.Clear();
        }
    }

    // ---------- Client side ----------

    // Every strip is copied into one picture per kind of tile, 256 tiles wide and 64 high, centred on
    // the camera. "Shown" is what has already been drawn, so only the differences are sent on.
    private const int AreaWords = 4;
    private const int AreaWidth = AreaWords * 64;
    private const int AreaHeight = 64;

    private sealed class Area
    {
        public readonly ulong[] Wanted = new ulong[AreaWords * AreaHeight];
        public ulong[] Shown = new ulong[AreaWords * AreaHeight];
    }

    private static World _clientWorld;
    private static readonly Dictionary<TileCD, Area> Areas = new();
    private static readonly List<TileCD> EmptyAreas = [];
    private static ulong[] _scratch = new ulong[AreaWords * AreaHeight];
    private static int2 _areaOrigin;

    [HarmonyPrefix]
    [HarmonyPatch(typeof(SendClientSubMapToPugMapSystem), nameof(SendClientSubMapToPugMapSystem.SetLayerData_Execute))]
    public static bool SendClientSubMapToPugMapSystem_SetLayerData_Execute(
        SendClientSubMapToPugMapSystem __instance,
        SnapshotDataLookupHelper snapshotDataLookupLocal,
        NativeHashMap<int2, NetworkTick> predictedPositions,
        NetworkTime networkTime,
        float2 cameraPos)
    {
        if (!Plugin.ExtendedGround) return true;

        if (__instance.World != _clientWorld)
        {
            _clientWorld = __instance.World;
            Areas.Clear();
        }

        // The game's version runs in the background after the earlier steps. Here they have to be finished first.
        __instance.CheckedStateRef.Dependency.Complete();

        var centre = (int2)math.round(cameraPos);
        MoveAreas(centre - new int2(AreaWidth, AreaHeight) / 2);

        var em = __instance.EntityManager;
        var strips = __instance.__query_526967604_0.ToEntityArray(Allocator.Temp);
        var stripSize = new int2(StripWidth, StripHeight);
        var sawSideStrip = false;

        foreach (var entity in strips)
        {
            var current = em.GetComponentData<ClientSubMapLayerCD>(entity);
            var ghostInstance = em.GetComponentData<GhostInstance>(entity);
            var snapshotData = em.GetComponentData<SnapshotData>(entity);
            var snapshotBuffer = em.GetBuffer<SnapshotDataBuffer>(entity, true);

            // Use the strip as it was at the moment the game is currently showing, like the game does.
            if (!snapshotDataLookupLocal.CreateSnapshotBufferLookup().TryGetComponentDataFromSnapshotHistory<ClientSubMapLayerCD>(
                    ghostInstance.ghostType, snapshotData, in snapshotBuffer, out var shown,
                    networkTime.InterpolationTick, networkTime.InterpolationTickFraction))
            {
                shown = current;
            }

            var offset = shown.data.viewPoint - centre;
            if (math.abs(offset.x) > 200 || math.abs(offset.y) > 64) continue;

            if (math.abs(offset.x) > SideOffset / 2)
            {
                sawSideStrip = true;
            }

            // Tiles the player has just dug or placed show straight away instead of waiting for the server.
            var currentStart = current.data.viewPoint - stripSize / 2;
            var shownStart = shown.data.viewPoint - stripSize / 2;
            foreach (var predicted in predictedPositions)
            {
                var inCurrent = predicted.Key - currentStart;
                var inShown = predicted.Key - shownStart;
                if (math.any(inCurrent < 0) || math.any(inCurrent >= stripSize)) continue;
                if (math.any(inShown < 0) || math.any(inShown >= stripSize)) continue;

                if (current.data.GetByRef(inCurrent))
                {
                    shown.data.Set(inShown);
                }
                else
                {
                    shown.data.Unset(inShown);
                }
            }

            if (!Areas.TryGetValue(shown.layer, out var area))
            {
                area = new Area();
                Areas.Add(shown.layer, area);
            }

            var startInArea = shownStart - _areaOrigin;
            for (var row = 0; row < StripHeight; row++)
            {
                var y = startInArea.y + row;
                if (y < 0 || y >= AreaHeight) continue;

                PlaceRow(area.Wanted, y * AreaWords, shown.data.Row(row), startInArea.x);
            }
        }

        strips.Dispose();

        if (sawSideStrip)
        {
            Plugin.SideGroundSeenFrame = Time.frameCount;
        }

        return false;
    }

    internal static bool GatherTileUpdates(NativeList<SendClientSubMapToPugMapSystem.TileUpdate> tileUpdates, float2 cameraPos)
    {
        SendClientSubMapToPugMapSystem.ComputeShouldBeViewedMemo(cameraPos, out var memo, out var basePos, out var maxViewRect);

        EmptyAreas.Clear();
        foreach (var pair in Areas)
        {
            var wanted = pair.Value.Wanted;
            var shown = pair.Value.Shown;
            var anything = false;
            for (var i = 0; i < wanted.Length; i++)
            {
                var want = wanted[i];
                var have = shown[i];
                wanted[i] = 0;
                if ((want | have) == 0) continue;

                anything = true;

                var rowStart = _areaOrigin + new int2(i % AreaWords * 64, i / AreaWords);
                for (var bit = 0; bit < 64; bit++)
                {
                    var mask = 1UL << bit;
                    var wantTile = (want & mask) != 0;
                    var haveTile = (have & mask) != 0;
                    if (!wantTile && !haveTile) continue;

                    var pos = rowStart + new int2(bit, 0);
                    if (SendClientSubMapToPugMapSystem.ShouldBeViewedCache(pos, basePos, maxViewRect, ref memo))
                    {
                        if (wantTile == haveTile) continue;

                        tileUpdates.Add(new SendClientSubMapToPugMapSystem.TileUpdate
                        {
                            add = wantTile,
                            triggerLightUpdate = true,
                            pos = pos,
                            tileset = pair.Key.tileset,
                            tileType = pair.Key.tileType
                        });
                        have = wantTile ? have | mask : have & ~mask;
                    }
                    else if (haveTile)
                    {
                        tileUpdates.Add(new SendClientSubMapToPugMapSystem.TileUpdate
                        {
                            add = false,
                            triggerLightUpdate = false,
                            pos = pos,
                            tileset = pair.Key.tileset,
                            tileType = pair.Key.tileType
                        });
                        have &= ~mask;
                    }
                }

                shown[i] = have;
            }

            if (!anything)
            {
                EmptyAreas.Add(pair.Key);
            }
        }

        foreach (var layer in EmptyAreas)
        {
            Areas.Remove(layer);
        }

        memo.Dispose();
        tileUpdates.Sort<SendClientSubMapToPugMapSystem.TileUpdate, SendClientSubMapToPugMapSystem.TileUpdateComparer>(default);
        return false;
    }

    // Slides what has been drawn so it lines up with where the camera is now.
    private static void MoveAreas(int2 newOrigin)
    {
        var delta = newOrigin - _areaOrigin;
        _areaOrigin = newOrigin;
        if (math.all(delta == 0)) return;

        var tooFar = math.abs(delta.x) >= AreaWidth || math.abs(delta.y) >= AreaHeight;
        foreach (var area in Areas.Values)
        {
            if (tooFar)
            {
                Array.Clear(area.Shown, 0, area.Shown.Length);
                continue;
            }

            for (var y = 0; y < AreaHeight; y++)
            {
                var from = y + delta.y;
                if (from < 0 || from >= AreaHeight)
                {
                    Array.Clear(_scratch, y * AreaWords, AreaWords);
                    continue;
                }

                ShiftRow(area.Shown, from * AreaWords, _scratch, y * AreaWords, delta.x);
            }

            (area.Shown, _scratch) = (_scratch, area.Shown);
        }
    }

    // New tile x is old tile x + shift.
    private static void ShiftRow(ulong[] source, int sourceStart, ulong[] target, int targetStart, int shift)
    {
        var words = (int)math.floor(shift / 64f);
        var bits = shift - words * 64;
        for (var w = 0; w < AreaWords; w++)
        {
            var i = w + words;
            var low = i >= 0 && i < AreaWords ? source[sourceStart + i] : 0UL;
            var high = i + 1 >= 0 && i + 1 < AreaWords ? source[sourceStart + i + 1] : 0UL;
            target[targetStart + w] = bits == 0 ? low : (low >> bits) | (high << (64 - bits));
        }
    }

    // Adds one 64 tile row of a strip into a row of the area, starting at tile x.
    private static void PlaceRow(ulong[] target, int targetStart, ulong row, int x)
    {
        if (row == 0) return;

        var words = (int)math.floor(x / 64f);
        var bits = x - words * 64;
        if (words >= 0 && words < AreaWords)
        {
            target[targetStart + words] |= row << bits;
        }

        if (bits != 0 && words + 1 >= 0 && words + 1 < AreaWords)
        {
            target[targetStart + words + 1] |= row >> (64 - bits);
        }
    }
}
