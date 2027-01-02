#pragma once

#define DIGIMON_CAMERA_TARGETS &Camera::Field, &Camera::Battle

// Only the exploring and battle cameras. Story scenes and menus set their own angles elsewhere.
namespace Camera
{
    static Target Field{ "Exploring camera",
        "48 8B C4 48 89 58 10 48 89 70 18 55 57 41 55 41 56 41 57 48 8D A8 88 FE FF FF" };
    static Target Battle{ "Battle camera",
        "48 8B C4 48 89 58 10 57 48 81 EC A0 00 00 00 0F 29 70 E8 0F 29 78 D8 44 0F 29 40 C8 48 8B 05 ? ? ? ?" };

    static constexpr float degrees = 57.29578f;

    static float Scaled(float angle)
    {
        return angle > 0 ? std::min(angle * FovMultiplier(), 170 / degrees) : angle;
    }

    static void Note(const char* which, int& last, float from, float to)
    {
        const int percent = fov;
        if (last == percent) { return; }
        last = percent;
        Log("%s camera angle %.1f to %.1f degrees (x%.2f) at %dx%d.", which, from * degrees, to * degrees,
            percent * .01, clientWidth.load(), clientHeight.load());
    }

    struct FieldAngle
    {
        const void* owner{};
        float original{}, applied{};

        void Restore(const void* camera, float& angle)
        {
            if (owner == camera && angle == applied) { angle = original; }
            owner = nullptr;
        }
    };
    static void (*field)(BYTE*, void*, void*, void*);
    static void FieldUpdate(BYTE* system, void* b, void* c, void* d)
    {
        // The field update sometimes reads the old angle or returns without writing one.
        // Give it back its own value only while our last change is still in place.
        static thread_local FieldAngle previous;
        auto& active = *reinterpret_cast<void***>(system + 0x58);
        if (!system[8] || system[0x90] || system[0xDF4]) { field(system, b, c, d); return; }
        if (active) { previous.Restore(active, *reinterpret_cast<float*>(reinterpret_cast<BYTE*>(active) + 0x5A4)); }
        else { previous = {}; }
        field(system, b, c, d);
        void** camera = active;
        if (!camera) { return; }
        float& angle = *reinterpret_cast<float*>(reinterpret_cast<BYTE*>(camera) + 0x5A4);
        const float stock = angle, wanted = Scaled(stock);
        static int last;
        Note("Exploring", last, stock, wanted);
        if (wanted == stock) { return; }
        previous = { camera, stock, wanted };
        angle = wanted;
        // The game refreshes the camera after setting the angle, so do the same.
        reinterpret_cast<void (*)(void*)>((*reinterpret_cast<void***>(camera))[7])(camera);
    }

    // The camera's name in the game's files. Short names are kept in place, long ones behind a pointer.
    static std::string Name(const BYTE* system)
    {
        const size_t size = *reinterpret_cast<const size_t*>(system + 0x38);
        const size_t room = *reinterpret_cast<const size_t*>(system + 0x40);
        if (size > room || size > 63) { return "?"; }
        return { room > 15 ? *reinterpret_cast<const char* const*>(system + 0x28)
            : reinterpret_cast<const char*>(system + 0x28), size };
    }

    static void (*battle)(BYTE**, const void*);
    static void BattleUpdate(BYTE** system, const void* settings)
    {
        // Ordinary battle views are all called Cam_bt_something. Special attacks and other filmed
        // moves have a camera of their own, or copy one in from elsewhere, and keep their framing.
        const BYTE* state = reinterpret_cast<const BYTE*>(system);
        const std::string name = Name(state);
        if (state[8] || (!name.empty() && _strnicmp(name.c_str(), "Cam_bt_", 7)))
        {
            static std::string last;
            if (name != last)
            {
                last = name;
                Log("Filmed battle camera %s keeps its own %.1f degrees.", name.c_str(),
                    *reinterpret_cast<const float*>(static_cast<const BYTE*>(settings) + 0x38) * degrees);
            }
            battle(system, settings);
            return;
        }
        alignas(16) BYTE copy[0x40]{};
        memcpy(copy, settings, 0x3C);
        float& angle = *reinterpret_cast<float*>(copy + 0x38);
        const float stock = angle;
        angle = Scaled(stock);
        static int last;
        Note("Battle", last, stock, angle);
        battle(system, copy);
    }

    static void Install()
    {
        InstallFeature("Exploring view", { Detour(Field, &FieldUpdate, &field) });
        InstallFeature("Battle view", { Detour(Battle, &BattleUpdate, &battle) });
    }
}
