#pragma once
#include <cmath>
#include <intrin.h>

namespace Camera
{
    // The field and event controllers share one tx2 camera. Other fdk cameras
    // also call this function, including the minimap and model previews.
    static Target update = { "Build camera projection",
        "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D A8 08 FF FF FF 48 81 EC E0 01 00 00 0F 29 70 D8" };
    static Target owner = { "Camera manager and active controller",
        "48 8B 0D ?? ?? ?? ?? F6 81 94 05 00 00 01 74 ?? 44 8B 81 90 05 00 00 E8 ?? ?? ?? ?? EB ??" };
    static Target world = { "World camera vtable and manager slot",
        "48 8D 05 ?? ?? ?? ?? 48 89 03 EB 03 49 8B DC 48 89 9F F0 04 00 00 C7 83 90 01 00 00 CD CC CC 3D" };
    static Target projection = { "Perspective angle and clip distances",
        "F3 41 0F 10 8F 88 01 00 00 F3 0F 59 0D ?? ?? ?? ?? F3 0F 5C C1 E8 ?? ?? ?? ?? F3 41 0F 10 A7 90 01 00 00" };
    static Target aspect = { "Horizontal projection scale",
        "F3 41 0F 5E 8F 8C 01 00 00 F3 0F 5E E2 0F 10 44 24 20 49 8D 8F A8 00 00 00" };
    static Target controller = { "Controller projection call",
        "48 8B 8B F0 04 00 00 48 8B 01 FF 50 10 48 8B 4D A8 48 33 CC" };
    static Target tick = { "Update controller lens",
        "4C 8B DC 55 53 49 8D 6B 88 48 81 EC 68 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 A8 49 89 73 20" };
    static Target field = { "Field manager used by the camera",
        "48 8B 35 ?? ?? ?? ?? 48 8B 86 E0 07 00 00 8B 88 40 01 00 00 3B 8B 0C 09 00 00" };
    static Target current = { "Current field state",
        "48 63 83 84 01 00 00 48 8D 0C 40 8B 94 8B C0 00 00 00 8D 42 FF 83 F8 01 76 ?? 8D 42 F4 83 F8 02" };
    static Target playing = { "Field and event checks for gameplay FOV",
        "48 63 86 80 01 00 00 48 8D 0C 40 83 BC 8E C4 00 00 00 02 75 ?? 4C 8B 86 E0 07 00 00 49 63 80 1C 01 00 00 48 8D 0C 40 41 83 7C 88 58 00 74 ?? 41 83 B8 40 01 00 00 04" };
    static Target grid = { "Build visible light grid",
        "48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 30 01 00 00 0F 29 70 B8" };
    static Target gridLens = { "Light grid camera and cached FOV",
        "48 8B 41 78 4C 8B A0 48 03 00 00 4C 89 A4 24 88 00 00 00 F3 45 0F 10 9C 24 88 01 00 00 F3 0F 10 81 D8 09 00 00" };

    static BYTE** manager;
    static BYTE** fieldManager;
    static BYTE* worldTable;
    static void (*original)(BYTE*);
    static void (*originalTick)(BYTE*, float, int);
    static void (*originalGrid)(BYTE*, void*);

    struct State
    {
        BYTE* camera;
        float native, applied, multiplier;
        int width, height, controller, field, event;
        bool driven;
    };
    static State last{};

    static bool Aligned(const void* p)
    {
        return p && !(reinterpret_cast<uintptr_t>(p) % alignof(void*));
    }

    // The title menu (state 1) uses the same controller as the player.
    // Both state stacks contain 16 entries of three ints each.
    static bool InPlay(int& state, int& event)
    {
        BYTE* map = fieldManager ? *fieldManager : nullptr;
        if (!Aligned(map)) return false;
        unsigned now = *reinterpret_cast<unsigned*>(map + 0x184);
        unsigned next = *reinterpret_cast<unsigned*>(map + 0x180);
        if (now >= 16 || next >= 16) return false;
        state = *reinterpret_cast<int*>(map + 0xc0 + now * 12);
        if (state != 2 || *reinterpret_cast<int*>(map + 0xc4 + next * 12) != 2) return false;

        BYTE* events = *reinterpret_cast<BYTE**>(map + 0x7e0);
        if (!Aligned(events)) return false;
        unsigned slot = *reinterpret_cast<unsigned*>(events + 0x11c);
        if (slot >= 16) return false;
        event = *reinterpret_cast<int*>(events + 0x58 + slot * 12);
        return event == 0 || *reinterpret_cast<int*>(events + 0x140) == 4;
    }

    static void Tick(BYTE* active, float seconds, int index)
    {
        // When taking over a scripted shot, the field controller copies the
        // previous angle into its own animation. Give it the unmodified lens.
        if (active && active == *manager && last.camera &&
            *reinterpret_cast<BYTE**>(active + 0x4f0) == last.camera &&
            *reinterpret_cast<BYTE**>(last.camera) == worldTable && !(*reinterpret_cast<unsigned*>(active + 0x594) & 2))
        {
            float& angle = *reinterpret_cast<float*>(last.camera + 0x188);
            if (angle == last.applied && angle != last.native)
            {
                angle = last.native;
            }
        }
        originalTick(active, seconds, index);
    }

    static void Update(BYTE* camera)
    {
        if (!camera || *reinterpret_cast<BYTE**>(camera) != worldTable)
        {
            original(camera);
            return;
        }

        BYTE* active = *manager;
        int width = ScreenWidth(), height = ScreenHeight();
        if (!Aligned(active) ||
            *reinterpret_cast<BYTE**>(active + 0x4f0) != camera || width <= 0 || height <= 0)
        {
            original(camera);
            return;
        }

        // The manager writes a fresh vertical angle after applying the game's
        // FOV option. A paused update can rebuild the same projection again.
        int index = *reinterpret_cast<int*>(active + 0x590);
        unsigned flags = *reinterpret_cast<unsigned*>(active + 0x594);
        bool fresh = _ReturnAddress() == controller.at + 13 && !(flags & 2);
        float& angle = *reinterpret_cast<float*>(camera + 0x188);
        float& ratio = *reinterpret_cast<float*>(camera + 0x18c);
        bool reused = !fresh && last.camera == camera && angle == last.applied;
        float native = reused ? last.native : angle;
        int state = -1, event = -1;
        bool driven = InPlay(state, event) && index == 0 && (flags & 3) == 1 && (fresh || (reused && last.driven));
        float multiplier = driven ? FovMultiplier() : 1.0f;
        float screen = float(width) / height;
        if (!(native > 0 && native < 3.141593f && screen > 0 && ratio > 0 && std::isfinite(ratio)))
        {
            original(camera);
            return;
        }

        // Retain the 16:9 width on taller displays. Leave the resulting lens
        // on the camera for culling, lighting and projected markers.
        constexpr float reference = 16.0f / 9.0f;
        float before = ratio;
        float corrected = native;
        if (screen < reference)
        {
            corrected = 2.0f * std::atan(std::tan(native * 0.5f) * reference / screen);
        }
        float adjusted = corrected * multiplier;
        if (multiplier > 1.0f && adjusted > 3.0543262f)
        {
            adjusted = 3.0543262f; // Keep the perspective lens below 180 degrees.
        }
        ratio = screen;
        angle = adjusted;
        original(camera);

        if (last.camera != camera || last.width != width || last.height != height ||
            last.controller != index || last.driven != driven || last.multiplier != multiplier ||
            last.field != state || last.event != event)
        {
            constexpr float degrees = 57.2957795f;
            Log("World camera %d at %dx%d: aspect %.5f to %.5f, vertical FOV %.3f to %.3f degrees "
                "(corrected %.3f, %s, %.2fx). Projection X %.5f, Y %.5f. Field %d, event %d.",
                index, width, height, before, ratio, native * degrees, angle * degrees, corrected * degrees,
                driven ? "gameplay" : state == 1 ? "title menu" : "scripted or inactive", multiplier,
                *reinterpret_cast<float*>(camera + 0xa8), *reinterpret_cast<float*>(camera + 0xbc), state, event);
        }
        last = { camera, native, adjusted, multiplier, width, height, index, state, event, driven };
    }

    // The grid uses both lens values but only compares the previous FOV.
    // An aspect-only resize must also rebuild its planes before culling.
    static void UpdateGrid(BYTE* renderer, void* context)
    {
        static BYTE* previousRenderer;
        static BYTE* previousScene;
        static BYTE* previousCamera;
        static float previous;
        BYTE* scene = Aligned(renderer) ? *reinterpret_cast<BYTE**>(renderer + 0x78) : nullptr;
        BYTE* camera = Aligned(scene) ? *reinterpret_cast<BYTE**>(scene + 0x348) : nullptr;
        if (!Aligned(camera) || !Aligned(context))
        {
            originalGrid(renderer, context);
            return;
        }
        BYTE* active = *manager;
        if (Aligned(active) && *reinterpret_cast<BYTE**>(active + 0x4f0) == camera &&
            *reinterpret_cast<BYTE**>(camera) == worldTable)
        {
            float ratio = *reinterpret_cast<float*>(camera + 0x18c);
            float angle = *reinterpret_cast<float*>(camera + 0x188);
            float& cached = *reinterpret_cast<float*>(renderer + 0x9d8);
            if (renderer == previousRenderer && scene == previousScene && camera == previousCamera &&
                previous > 0 && ratio > 0 && std::isfinite(ratio) && ratio != previous &&
                angle > 0 && std::isfinite(angle) && std::fabs(cached - angle) <= 1.1920929e-7f)
            {
                cached = 0;
                Log("Rebuilding the light grid after the camera aspect changed from %.5f to %.5f.", previous, ratio);
            }
            previousRenderer = renderer;
            previousScene = scene;
            previousCamera = camera;
            previous = ratio;
        }
        originalGrid(renderer, context);
    }

    static bool Install()
    {
        manager = reinterpret_cast<BYTE**>(AddressIn(owner, 3, sizeof(BYTE*)));
        worldTable = AddressIn(world, 3, 3 * sizeof(BYTE*));
        fieldManager = reinterpret_cast<BYTE**>(AddressIn(field, 3, sizeof(BYTE*)));
        if (!Aligned(fieldManager) || !Found(current) || !Found(playing))
        {
            fieldManager = nullptr;
            Log("Could not verify the gameplay state. Keeping the game's FOV multiplier with aspect correction.");
        }
        if (!InstallFeature("World camera", {
            Require(owner), Require(world), Require(projection), Require(aspect), Require(controller),
            Require("Manager calls the controller update", Found(tick) && AddressIn(owner, 24) == tick.at),
            Require("Camera manager pointer", Aligned(manager)),
            Require("Camera update slot", worldTable && *reinterpret_cast<BYTE**>(worldTable + 16) == update.at),
            Detour(tick, &Tick, &originalTick), Detour(update, &Update, &original)
        })) return false;
        InstallFeature("Light grid resize", {
            Require(gridLens), Require("Grid lens lookup in builder", Found(grid) && grid.at + 0x4e == gridLens.at),
            Detour(grid, &UpdateGrid, &originalGrid)
        });
        return true;
    }
}

#define KYOTO_CAMERA_TARGETS &Camera::update, &Camera::owner, &Camera::world, \
    &Camera::projection, &Camera::aspect, &Camera::controller, &Camera::tick, \
    &Camera::field, &Camera::current, &Camera::playing, &Camera::grid, &Camera::gridLens
