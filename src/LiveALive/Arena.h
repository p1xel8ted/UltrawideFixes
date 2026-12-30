#pragma once

// Scenery belongs to the original actors and unloads with the streamed level.
namespace Arena
{
    struct alignas(16) Transform
    {
        float rotation[4], x, y, z, pad, sx, sy, sz, pad2;
    };
    struct Add
    {
        BYTE* componentClass;
        bool manual;
        Transform transform;
        bool deferred;
        BYTE* result;
    };
    struct Material { int slot; BYTE* value; };
    struct Mesh { BYTE* value; bool set; };
    struct Point
    {
        float x, y, z;
        Point Along(Point v, float t) const { return { x + t*v.x, y + t*v.y, z + t*v.z }; }
        bool Near(Point p) const { return fabsf(x-p.x) < .1f && fabsf(y-p.y) < .1f && fabsf(z-p.z) < .1f; }
    };
    struct Segment { Point start, in, end, out; bool update; };
    static_assert(sizeof(Segment) == 52 && offsetof(Segment, update) == 48);
    static_assert(sizeof(Transform) == 48 && offsetof(Add, deferred) == 64 &&
        offsetof(Add, result) == 72 && sizeof(Add) == 80 && sizeof(Material) == 16 && offsetof(Mesh, set) == 8);

    static BYTE* Type(BYTE* obj) { return obj ? *reinterpret_cast<BYTE**>(obj + 16) : nullptr; }
    static BYTE* Outer(BYTE* obj) { return obj ? *reinterpret_cast<BYTE**>(obj + 32) : nullptr; }

    static BYTE* Object(int i)
    {
        if (i < 0 || i >= *objectCount) return nullptr;
        BYTE* chunk = (*chunks)[i >> 16];
        if (!chunk) return nullptr;
        BYTE* item = chunk + (i & 65535) * 24;
        if (*reinterpret_cast<unsigned*>(item + 8) & 0x30000000) return nullptr;
        BYTE* obj = *reinterpret_cast<BYTE**>(item);
        if (!obj || *reinterpret_cast<int*>(obj + 12) != i || (*reinterpret_cast<unsigned*>(obj + 8) & 0x18010))
            return nullptr;
        return obj;
    }

    // Validate the two layout-dependent references against Unreal's object table.
    static BYTE* Reference(BYTE* owner, int offset)
    {
        BYTE* obj = nullptr;
        int index = -1;
        HANDLE process = GetCurrentProcess();
        if (!ReadProcessMemory(process, owner + offset, &obj, sizeof(obj), nullptr) || !obj ||
            !ReadProcessMemory(process, obj + 12, &index, sizeof(index), nullptr)) return nullptr;
        return Object(index) == obj ? obj : nullptr;
    }

    struct Functions
    {
        BYTE *add, *finish, *destroy, *transform, *mesh, *getMaterial, *setMaterial, *collision, *getCollision, *shadow;
        BYTE *start, *end, *startTangent, *endTangent, *axis, *setAxis, *setCurve;
        bool ambiguous;

        void Find(BYTE* fn)
        {
            BYTE* owner = Outer(fn);
            const auto size = *reinterpret_cast<unsigned short*>(fn + 0xb6);
            auto bind = [&](BYTE*& target) { if (target) ambiguous = true; target = fn; };
            if (Named(owner, "Actor"))
            {
                if (size == sizeof(Add) && Named(fn, "AddComponentByClass")) bind(add);
                if (size == offsetof(Add, deferred) && Named(fn, "FinishAddComponent")) bind(finish);
                if (size == sizeof(BYTE*) && Named(fn, "K2_DestroyComponent")) bind(destroy);
            }
            else if (Named(owner, "PrimitiveComponent"))
            {
                if (size == sizeof(Material) && Named(fn, "GetMaterial")) bind(getMaterial);
                if (size == sizeof(Material) && Named(fn, "SetMaterial")) bind(setMaterial);
                if (size == 1 && Named(fn, "SetCollisionEnabled")) bind(collision);
                if (size == 1 && Named(fn, "GetCollisionEnabled")) bind(getCollision);
                if (size == 1 && Named(fn, "SetCastShadow")) bind(shadow);
            }
            else if (size == sizeof(Transform) && Named(owner, "SceneComponent") &&
                Named(fn, "K2_GetComponentToWorld")) bind(transform);
            else if (size == 9 && Named(owner, "StaticMeshComponent") && Named(fn, "SetStaticMesh")) bind(mesh);
            else if (Named(owner, "SplineMeshComponent"))
            {
                if (size == sizeof(Point) && Named(fn, "GetStartPosition")) bind(start);
                if (size == sizeof(Point) && Named(fn, "GetEndPosition")) bind(end);
                if (size == sizeof(Point) && Named(fn, "GetStartTangent")) bind(startTangent);
                if (size == sizeof(Point) && Named(fn, "GetEndTangent")) bind(endTangent);
                if (size == 1 && Named(fn, "GetForwardAxis")) bind(axis);
                if (size == 2 && Named(fn, "SetForwardAxis")) bind(setAxis);
                if ((size == offsetof(Segment, update) + sizeof(bool) || size == sizeof(Segment)) &&
                    Named(fn, "SetStartAndEnd")) bind(setCurve);
            }
        }

        bool Ready() const
        {
            return !ambiguous && add && finish && destroy && transform && mesh && getMaterial && setMaterial &&
                collision && getCollision && shadow;
        }
    };

    struct Surface
    {
        BYTE* actor;
        BYTE* root;
        Mesh mesh;
        Material material;
        int slots;
        Segment* water;
        Transform pose;

        template<size_t N, size_t M>
        bool Read(const Functions& fn, const char (&model)[N], const char (&finish)[M],
            float x, float y, float z, float sx, float sy, float sz)
        {
            if (!actor) return false;
            root = Reference(actor, 0x130);
            if (!Named(Type(root), "StaticMeshComponent") || Outer(root) != actor ||
                !Named(root, "StaticMeshComponent0")) return false;
            mesh.value = Reference(root, 0x488);
            if (!Named(Type(mesh.value), "StaticMesh") || !Named(mesh.value, model)) return false;
            processEvent(root, fn.getMaterial, &material);
            if (!Named(Type(material.value), "MaterialInstanceConstant") || !Named(material.value, finish))
            {
                Log("Expected scenery material %s was not available.", finish);
                return false;
            }
            processEvent(root, fn.transform, &pose);
            return fabsf(pose.x - x) < .1f && fabsf(pose.y - y) < .1f && fabsf(pose.z - z) < .1f &&
                fabsf(pose.sx - sx) < .001f && fabsf(pose.sy - sy) < .001f && fabsf(pose.sz - sz) < .001f;
        }
    };

    struct Objects
    {
        BYTE** data;
        int count, capacity;

        bool Valid(int limit) const
        {
            return data && count > 0 && count <= capacity && capacity <= limit;
        }
    };

    struct Shape { float x, y, z, sx, sy, sz; };
    struct Set
    {
        static constexpr int maxPieces = 160;
        BYTE* level;
        Objects actors;
        Functions fn;
        Surface parts[maxPieces];
        Segment river[10];
        bool shadows[maxPieces];
        int size;
        bool failed;
        BYTE* made[maxPieces];
        int count;

        // Read and validate the original actor once for every group of matching surfaces.
        template<size_t A, size_t N, size_t M>
        void AddTiles(const char (&actor)[A], const char (&mesh)[N], const char (&material)[M],
            Shape original, std::initializer_list<Shape> tiles, bool shadow = false, int slots = 1)
        {
            if (failed) return;
            if (!size)
            {
                if (!actors.Valid(100000)) { failed = true; return; }
                for (int i = 0; i < *objectCount; ++i)
                {
                    BYTE* obj = Object(i);
                    if (Named(Type(obj), "Function")) fn.Find(obj);
                }
                if (!fn.Ready()) { failed = true; return; }
            }
            Surface source{};
            for (int i = 0; i < actors.count; ++i)
            {
                BYTE* obj = actors.data[i];
                if (!Named(obj, actor) || !Named(Type(obj), "StaticMeshActor") || Outer(obj) != level ||
                    Object(*reinterpret_cast<int*>(obj + 12)) != obj) continue;
                if (source.actor) { failed = true; return; }
                source.actor = obj;
            }
            if (!source.Read(fn, mesh, material, original.x, original.y, original.z, original.sx, original.sy, original.sz) ||
                tiles.size() > static_cast<size_t>(maxPieces - size))
            {
                Log("Scenery source unavailable or changed: %s.", actor);
                failed = true;
                return;
            }
            source.slots = slots;
            for (auto tile : tiles)
            {
                auto& p = source.pose;
                p.x = tile.x;
                p.y = tile.y;
                p.z = tile.z;
                p.sx = tile.sx;
                p.sy = tile.sy;
                p.sz = tile.sz;
                shadows[size] = shadow;
                parts[size++] = source;
            }
        }

        // Reflect Wong village's ridge across the path. Reflect the rotation
        // about Y as well as the mesh so the terraces still meet at each join.
        template<size_t A>
        void MirrorCliff(const char (&actor)[A], Shape original)
        {
            Shape other = original;
            other.y = -other.y;
            other.sy = -other.sy;
            AddTiles(actor, "SM_LucretiaForest_CliffA", "MI_Kunfu_WongTown_CliffA", original, { other });
            if (failed) return;
            auto& rotation = parts[size-1].pose.rotation;
            rotation[0] = -rotation[0];
            rotation[2] = -rotation[2];
        }

        // Riverside's animated water runs along four spline meshes. Continue the
        // first and last segments with the same flow direction and material.
        bool River()
        {
            if (!fn.start || !fn.end || !fn.startTangent || !fn.endTangent || !fn.axis ||
                !fn.setAxis || !fn.setCurve || size + 10 > maxPieces) return false;
            bool found[2]{};
            for (int i = 0; i < *objectCount; ++i)
            {
                BYTE* component = Object(i);
                if (!Named(Type(component), "SplineMeshComponent") || !Named(component, "NODE_AddSplineMeshComponent-0")) continue;
                BYTE* owner = Outer(component);
                if (Outer(owner) != level || !Named(Type(owner), "master_river_spline_C") ||
                    !Named(owner, "master_river_spline2")) continue;
                Point a{}, b{}, tangent{};
                processEvent(component, fn.start, &a);
                processEvent(component, fn.end, &b);
                const bool last = b.Near({ 153.016f, -1467.796f, 44 });
                if (!last && !a.Near({ -59.957f, 646.421f, 41.631f })) continue;
                if (found[last]) return false;
                found[last] = true;
                Surface source{};
                source.actor = owner;
                source.root = component;
                source.slots = 1;
                source.mesh.value = Reference(component, 0x488);
                if (!Named(Type(source.mesh.value), "StaticMesh") || !Named(source.mesh.value, "river-plane-a")) return false;
                BYTE axis = 0;
                processEvent(component, fn.axis, &axis);
                processEvent(component, fn.transform, &source.pose);
                processEvent(component, fn.getMaterial, &source.material);
                processEvent(component, last ? fn.endTangent : fn.startTangent, &tangent);
                if (axis != 1 || !Named(Type(source.material.value), "MaterialInstanceDynamic") ||
                    !tangent.Near(last ? Point{ 43.83f, -167.205f, 0 } : Point{ 2.244f, -234.281f, 0 })) return false;
                const Point join = last ? b : a;
                const Point step = tangent.Along(tangent, 1);
                for (int j = 0; j < 5; ++j)
                {
                    Segment& curve = river[(last ? 5 : 0) + j];
                    const float from = static_cast<float>(last ? j : -j-1);
                    curve = { join.Along(step, from), step, join.Along(step, from+1), step, true };
                    source.water = &curve;
                    parts[size++] = source;
                }
            }
            return found[0] && found[1];
        }

        bool Place(Surface& source, bool cast)
        {
            // Manual attachment keeps world coordinates.
            Add args{ Type(source.root), true, source.pose, true, nullptr };
            processEvent(source.actor, fn.add, &args);
            BYTE* part = args.result;
            if (!part || Outer(part) != source.actor) return false;
            made[count++] = part;
            if (Type(part) != Type(source.root)) return false;
            BYTE off = 0;
            processEvent(part, fn.collision, &off);
            processEvent(part, fn.shadow, &cast);
            Mesh mesh{ source.mesh.value, false };
            processEvent(part, fn.mesh, &mesh);
            if (!mesh.set) return false;
            if (source.water)
            {
                BYTE axis[2] = { 1, 0 };
                processEvent(part, fn.setAxis, axis);
                processEvent(part, fn.setCurve, source.water);
            }
            processEvent(part, fn.setMaterial, &source.material);
            // Trees and houses use separate materials for their bark, walls and roofs.
            for (int i = 1; i < source.slots; ++i)
            {
                Material from{ i, nullptr }, to{ i, nullptr };
                processEvent(source.root, fn.getMaterial, &from);
                if (!from.value) continue;
                processEvent(part, fn.setMaterial, &from);
                processEvent(part, fn.getMaterial, &to);
                if (to.value != from.value) return false;
            }
            args.componentClass = part;
            processEvent(source.actor, fn.finish, &args);
            if (source.water)
            {
                Point a{}, b{};
                BYTE axis = 0;
                processEvent(part, fn.start, &a);
                processEvent(part, fn.end, &b);
                processEvent(part, fn.axis, &axis);
                if (axis != 1 || !source.water->start.Near(a) || !source.water->end.Near(b)) return false;
            }
            Transform actual{};
            processEvent(part, fn.transform, &actual);
            Material material{};
            processEvent(part, fn.getMaterial, &material);
            BYTE collision = 1;
            processEvent(part, fn.getCollision, &collision);
            const auto& pose = source.pose;
            return !collision && material.value == source.material.value &&
                fabsf(actual.x - pose.x) < .1f && fabsf(actual.y - pose.y) < .1f && fabsf(actual.z - pose.z) < .1f &&
                fabsf(actual.sx - pose.sx) < .001f && fabsf(actual.sy - pose.sy) < .001f && fabsf(actual.sz - pose.sz) < .001f;
        }

        bool RollBack()
        {
            bool removed = true;
            while (count)
            {
                BYTE* part = made[--count];
                const int slot = *reinterpret_cast<int*>(part + 12);
                processEvent(Outer(part), fn.destroy, &part);
                if (Object(slot) == made[count]) removed = false;
            }
            return removed;
        }
    };

#include "Scenery.h"

    // Check for new streamed levels, including when the camera stays in the same world.
    // No object search or engine calls are needed while the set stays loaded.
    static void Extend(BYTE* context)
    {
        if (!context || !chunks || !*chunks || !objectCount || *objectCount < 1 || *objectCount > 0x1000000 ||
            !processEvent) return;
        const auto levels = *reinterpret_cast<const Objects*>(context + 0x138);
        if (!levels.Valid(512)) return;
        struct Seen { BYTE* level; BYTE* owner; int slot; BYTE* part; int partSlot; };
        static thread_local Seen seen[512];
        static thread_local int used;
        // A hidden level can return with its original actors intact. Keep a
        // reference to one owned component so we don't build it twice.
        for (int i = used - 1; i >= 0; --i)
        {
            auto& s = seen[i];
            if (Object(s.slot) != s.level || Outer(s.level) != s.owner ||
                (s.part ? Object(s.partSlot) != s.part : *reinterpret_cast<BYTE**>(s.level + 0xb8) != context))
                s = seen[--used];
        }
        for (int i = 0; i < levels.count; ++i)
        {
            BYTE* level = levels.data[i];
            if (!level) continue;
            bool known = false;
            for (int j = 0; j < used; ++j)
                if (seen[j].level == level) { known = true; break; }
            // Streaming can add a level before the engine has registered its actors.
            if (known || used == 512 || !Named(level, "PersistentLevel") || !Named(Type(level), "Level") ||
                *reinterpret_cast<BYTE**>(level + 0xb8) != context || !(level[0x1f4] & 0x20)) continue;
            const int slot = *reinterpret_cast<int*>(level + 12);
            if (Object(slot) != level) continue;
            BYTE* owner = Outer(level);
            Seen& record = seen[used++];
            record = { level, owner, slot, nullptr, -1 };
            Set set{};
            set.level = level;
            set.actors = *reinterpret_cast<Objects*>(level + 0x98);
            const char* label = Plan(set, owner);
            if (!label) continue;
            if (set.failed || !set.size)
            {
                Log("%s scenery unchanged. Expected functions or surfaces missing.", label);
                continue;
            }
            for (int j = 0; j < set.size; ++j)
                if (!set.Place(set.parts[j], set.shadows[j])) { set.failed = true; break; }
            if (set.failed)
                Log("%s scenery extension failed. %s", label, set.RollBack() ? "Removed partial scenery." : "Cleanup incomplete.");
            else
            {
                record.part = set.made[0];
                record.partSlot = *reinterpret_cast<int*>(record.part + 12);
                Log("%s extended with %d scenery component%s. Collision off.", label, set.count, set.count == 1 ? "" : "s");
            }
        }
    }
}
