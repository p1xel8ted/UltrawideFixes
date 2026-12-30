#pragma once

// Namkiat's arena ends on the left. Zooming out can also expose the front and back.
// Add scenery to the existing actors so it unloads with the streamed battle level.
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

    static bool InArena(BYTE* actor, BYTE* context)
    {
        BYTE* level = Outer(actor);
        return Named(Type(level), "Level") && Named(level, "PersistentLevel") &&
            Named(Outer(level), "05Gendai_070NamCat00_Battle_Env") &&
            *reinterpret_cast<BYTE**>(level + 0xb8) == context;
    }

    struct Functions
    {
        BYTE *add, *finish, *destroy, *transform, *mesh, *getMaterial, *setMaterial, *collision, *getCollision, *shadow;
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
        Transform pose;

        template<size_t N, size_t M>
        bool Read(const Functions& fn, const char (&model)[N], const char (&finish)[M],
            float x, float y, float z, float sx, float sy)
        {
            if (!actor) return false;
            root = Reference(actor, 0x130);
            if (!Named(Type(root), "StaticMeshComponent") || Outer(root) != actor ||
                !Named(root, "StaticMeshComponent0")) return false;
            mesh.value = Reference(root, 0x488);
            if (!Named(Type(mesh.value), "StaticMesh") || !Named(mesh.value, model)) return false;
            processEvent(root, fn.getMaterial, &material);
            if (!Named(Type(material.value), "MaterialInstanceConstant") || !Named(material.value, finish)) return false;
            processEvent(root, fn.transform, &pose);
            return fabsf(pose.x - x) < .1f && fabsf(pose.y - y) < .1f && fabsf(pose.z - z) < .1f &&
                fabsf(pose.sx - sx) < .001f && fabsf(pose.sy - sy) < .001f && fabsf(pose.sz - 1) < .001f;
        }
    };

    static void Extend(BYTE* context)
    {
        if (!chunks || !*chunks || !objectCount || *objectCount < 1 || *objectCount > 0x1000000 || !processEvent) return;
        // The main camera returns after every attack. Check the live slot before reusing it.
        static thread_local int index = -1;
        static thread_local BYTE* first;
        if (first && Object(index) == first && Named(Type(first), "StaticMeshComponent") &&
            Named(Outer(first), "SM_PlaneHrCl3x3a57") && InArena(Outer(first), context)) return;

        Functions fn{};
        Surface floor{}, stage{}, trim{}, face{}, stairs{};
        int matches = 0;
        for (int i = 0; i < *objectCount; ++i)
        {
            BYTE* obj = Object(i);
            BYTE* type = Type(obj);
            if (Named(type, "Function")) fn.Find(obj);
            else if (Named(type, "StaticMeshActor") && InArena(obj, context))
            {
                if (Named(obj, "SM_PlaneHrCl3x3a57")) floor.actor = obj;
                else if (Named(obj, "SM_PlaneHrCl3x3a60")) stage.actor = obj;
                else if (Named(obj, "Plane125")) trim.actor = obj;
                else if (Named(obj, "SM_PlaneHrCl3x3a107")) face.actor = obj;
                else if (Named(obj, "Plane131")) stairs.actor = obj;
                else continue;
                ++matches;
            }
        }
        if (!floor.actor) return;
        if (matches != 5 || !fn.Ready() ||
            !floor.Read(fn, "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Groundtile_Opt", -650, 1050, -900, 10, 12) ||
            !stage.Read(fn, "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Stage_Opt", -2010, 2360, -800, 5, 3) ||
            !trim.Read(fn, "Plane", "MI_Gendai_NamCat_Brick_worldAlignAa_Opt", -2760, 2370, -749, 1, 9) ||
            !face.Read(fn, "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Stairside_worldAlignAb_Opt", -2711, 2370, -805.25f, .375f, 3) ||
            !stairs.Read(fn, "Plane", "MI_Gendai_NamCat_StairRightAa_Opt", -4060, 2946.3f, -449.8f, 20, 20))
        {
            Log("Namkiat arena unchanged. Expected functions or scenery missing.");
            return;
        }

        constexpr int left = 5, upper = 6;
        BYTE* made[5 + left + upper]{};
        int count = 0;
        auto place = [&](Surface& source)
        {
            // Manual attachment keeps world coordinates. The raised platform casts a shadow onto the paving.
            Add args{ Type(source.root), true, source.pose, true, nullptr };
            processEvent(source.actor, fn.add, &args);
            BYTE* part = args.result;
            if (!part || Outer(part) != source.actor) return false;
            made[count++] = part;
            if (Type(part) != Type(source.root)) return false;
            BYTE off = 0;
            processEvent(part, fn.collision, &off);
            bool cast = &source == &stage || &source == &trim;
            processEvent(part, fn.shadow, &cast);
            Mesh mesh{ source.mesh.value, false };
            processEvent(part, fn.mesh, &mesh);
            if (!mesh.set) return false;
            processEvent(part, fn.setMaterial, &source.material);
            args.componentClass = part;
            processEvent(source.actor, fn.finish, &args);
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
        };

        // The painted paving ends at Y 2850. Start under the stairs and lift the
        // overlap half a unit so its world-aligned tiles cover the painted edge.
        floor.pose.x = -950;
        floor.pose.sx = 20;
        floor.pose.y = 7350;
        floor.pose.z += .5f;
        // The platform ends at 2810 and the brickwork at 2820. Keep the join under the hedge.
        stage.pose.y = 8210;
        face.pose.y = 8220;
        trim.pose.y = 7760;
        trim.pose.z += .5f;
        floor.pose.sy = stage.pose.sy = face.pose.sy = 36;
        trim.pose.sy = 108;
        bool ok = place(floor) && place(stage) && place(trim) && place(face);
        const Transform top = stairs.pose;
        for (int i = 0; ok && i < left; ++i)
        {
            stairs.pose.y += 2000;
            ok = place(stairs);
        }
        // The front paving ends at different depths on the right. Tuck a course
        // underneath the existing tiles so their painted finish remains visible.
        floor.pose.x = 1300;
        floor.pose.y = -2700;
        floor.pose.z = -900.5f;
        floor.pose.sx = 10;
        floor.pose.sy = 32;
        if (ok) ok = place(floor);
        // Taller windows can look over the rear steps. Continue their 40 degree slope
        // by one 2000-unit flight, keeping each tile at its original scale.
        stairs.pose = top;
        stairs.pose.x -= 1532.089f;
        stairs.pose.z += 1285.575f;
        stairs.pose.y += 2000;
        for (int i = 0; ok && i < upper; ++i)
        {
            ok = place(stairs);
            stairs.pose.y -= 2000;
        }
        if (!ok)
        {
            bool removed = true;
            while (count)
            {
                BYTE* part = made[--count];
                const int slot = *reinterpret_cast<int*>(part + 12);
                processEvent(Outer(part), fn.destroy, &part);
                if (Object(slot) == made[count]) removed = false;
            }
            Log("Namkiat arena extension failed. %s", removed ? "Removed partial scenery." : "Cleanup incomplete.");
            return;
        }
        first = made[0];
        index = *reinterpret_cast<int*>(first + 12);
        Log("Namkiat arena extended with %d scenery components. Collision off.", count);
    }
}
