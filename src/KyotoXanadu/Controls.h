#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

#define KYOTO_CONTROLS_TARGETS &Controls::OpenVideo, &Controls::KeyboardTick, &Controls::KeyConfig

namespace Controls
{
    static Target OpenVideo{ "FDK video manager",
        "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? "
        "48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 41 8B D9 41 8B F0 44 89 44 24 ? "
        "4C 8B EA 4C 8B F1 41 83 F9 FF" };
    static Target KeyboardTick{ "FDK Steam keyboard update",
        "4C 8B 0D ? ? ? ? 48 8D 51 0C 45 33 C0 0F 57 D2 49 81 C1 91 7A 00 00" };
    static Target KeyConfig{ "Gameplay and menu key tables",
        "48 8D 0D ? ? ? ? 48 89 0D ? ? ? ? 89 1D ? ? ? ? 48 8D 05 ? ? ? ? "
        "48 89 05 ? ? ? ? E8 ? ? ? ? 90 89 1D" };

    static unsigned (*openVideo)(void*, const char*, unsigned, unsigned);
    static unsigned Open(void* manager, const char* name, unsigned flags, unsigned slot)
    {
        // Both logo states handle a missing video themselves. Let them finish the
        // fades and advance to the next state. The opening movie is a story event.
        if (name && !flags && slot == UINT32_MAX &&
            (!strcmp(name, "tx2_logo") || !strcmp(name, "cle_logo")))
        {
            const bool skip = SkipIntro();
            Log("%s the startup movie %s.", skip ? "Skipping" : "Playing", name);
            if (skip) return UINT32_MAX;
        }
        else
        {
            Log("Playing %s with flags 0x%X and slot %u.",
                name && !strcmp(name, "tx2_op") ? "the opening film" : "a game movie", flags, slot);
        }
        return openVideo(manager, name, flags, slot);
    }

    // KeyConfig stores a pair of FDK key numbers and three fields for controllers
    // and linked actions. The game keeps each table in its own inline storage.
    struct Binding
    {
        unsigned main, alternate, other[3];
    };
    template<size_t N>
    struct Table
    {
        Binding entries[N];
        Binding* data;
        unsigned count;

        bool ready() const { return data == entries && count == N; }
    };
    using Gameplay = Table<30>;
    using Menus = Table<99>;
    static_assert(offsetof(Gameplay, data) == 0x258 && offsetof(Menus, data) == 0x7C0, "Unexpected KeyConfig layout");
    static const Gameplay* gameplay;
    static const Menus* menus;
    static BYTE** input;

    struct Key
    {
        unsigned code;
        int vk;
        const char* name;
    };
    static const Key modifiers[] = {
        {98, VK_RCONTROL, "Right Ctrl"}, {97, VK_LCONTROL, "Left Ctrl"},
        {99, VK_LMENU, "Left Alt"}, {100, VK_RMENU, "Right Alt"},
        {96, VK_RSHIFT, "Right Shift"}, {95, VK_LSHIFT, "Left Shift"}
    };
    // FDK translates the scan codes before updating its keyboard. The US
    // equals key (0x0D) becomes 0x0E and minus (0x0C) becomes 0xBB.
    static const Key defaults[] = {
        {39, 'U', "U"}, {27, 'I', "I"}, {120, 0x0E, "Plus"},
        {105, 0xBB, "Minus"}, {62, '0', "0"}
    };
    static const Key keypad[] = {
        {55, VK_ADD, "Num +"}, {56, VK_SUBTRACT, "Num -"}, {45, VK_NUMPAD0, "Num 0"}
    };
    static const Key alternatives[] = {
        // F5 opens the shared settings window.
        {77, VK_F6, "F6"}, {78, VK_F7, "F7"}, {79, VK_F8, "F8"},
        {80, VK_F9, "F9"}, {81, VK_F10, "F10"}, {82, VK_F11, "F11"},
        {25, 'G', "G"}, {26, 'H', "H"}, {29, 'K', "K"}, {33, 'O', "O"}, {34, 'P', "P"}
    };

    // Code 125 means unbound.
    static bool used[125];
    template<size_t N>
    static void ReadKeys(const Table<N>& table)
    {
        for (const auto& binding : table.entries)
        {
            if (binding.main < _countof(used)) used[binding.main] = true;
            if (binding.alternate < _countof(used)) used[binding.alternate] = true;
        }
    }

    struct Shortcut
    {
        const Key* key;
        const Key* alias;
    };
    static const Key* modifier;
    static Shortcut actions[_countof(defaults)];
    static void RefreshKeys()
    {
        memset(used, 0, sizeof(used));
        ReadKeys(*gameplay);
        ReadKeys(*menus);
        const Key* selected = nullptr;
        for (const auto& key : modifiers)
        {
            if (!used[key.code])
            {
                selected = &key;
                break;
            }
        }
        bool changed = selected != modifier;
        modifier = selected;
        size_t next = 0;
        const char* names[] = { "HUD aspect", "UI aspect", "Increase FOV", "Decrease FOV", "Reset FOV" };
        for (size_t i = 0; i < _countof(actions); ++i)
        {
            const Key* primary = &defaults[i];
            const Key* alias = i >= 2 ? &keypad[i - 2] : nullptr;
            if (alias && used[alias->code]) alias = nullptr;
            if (!modifier || used[primary->code])
            {
                primary = modifier ? alias : nullptr;
                alias = nullptr;
                while (!primary && next < _countof(alternatives))
                {
                    const Key& key = alternatives[next++];
                    if (!used[key.code]) primary = &key;
                }
            }
            if (!changed && primary == actions[i].key && alias == actions[i].alias) continue;
            actions[i] = { primary, alias };
            if (primary)
            {
                Log("%s uses %s%s%s%s%s after checking the current game bindings.", names[i],
                    modifier ? modifier->name : "", modifier ? " + " : "", primary->name,
                    alias ? " or " : "", alias ? alias->name : "");
            }
            else
            {
                Log("%s has no unused shortcut in the current game bindings.", names[i]);
            }
        }
    }

    struct KeyState
    {
        BYTE down, previous;
        float held, previousHeld, delta;
    };
    static_assert(sizeof(KeyState) == 16, "Unexpected keyboard state size");
    static void (*keyboardTick)(BYTE*, float);
    static void Tick(BYTE* keyboard, float delta)
    {
        keyboardTick(keyboard, delta);
        PollSettings(GetTickCount64());
        const BYTE* device = *input;
        if (!device || !device[0x7B92] || device[0x7B93] || device[0x65]) return;
        if (*reinterpret_cast<const unsigned*>(device + 0x18) != 1) return;
        const auto list = *reinterpret_cast<BYTE* const* const*>(device + 0x10);
        if (!list || *list != keyboard || !gameplay->ready() || !menus->ready()) return;

        // Check the game's current and previous raw key states once per update.
        // Left Ctrl is dodge and high speed on the default bindings.
        RefreshKeys();
        const auto keys = reinterpret_cast<const KeyState*>(keyboard + 8);
        if (modifier && !keys[modifier->vk].down) return;
        if (keys[VK_LWIN].down || keys[VK_RWIN].down) return;
        bool shifted = false;
        for (const auto& key : modifiers)
        {
            if (&key == modifier || !keys[key.vk].down) continue;
            if (!modifier || used[key.code] || (key.vk != VK_RSHIFT && key.vk != VK_LSHIFT)) return;
            shifted = true;
        }
        auto pressed = [keys, shifted](const Key* key)
        {
            if (!key || (shifted && key != &defaults[2])) return false;
            return keys[key->vk].down && !keys[key->vk].previous;
        };
        for (size_t i = 0; i < _countof(actions); ++i)
        {
            if (!pressed(actions[i].key) && !pressed(actions[i].alias)) continue;
            if (i < 2)
            {
                CycleAspect(i == 0);
            }
            else
            {
                ChangeFov(i == 2 ? 1 : i == 3 ? -1 : 0);
            }
        }
    }

    static void Install()
    {
        InstallFeature("Startup logos", { Detour(OpenVideo, &Open, &openVideo) });
        input = reinterpret_cast<BYTE**>(AddressIn(KeyboardTick, 3, sizeof(BYTE*)));
        gameplay = reinterpret_cast<const Gameplay*>(AddressIn(KeyConfig, 3, sizeof(Gameplay)));
        menus = reinterpret_cast<const Menus*>(AddressIn(KeyConfig, 23, sizeof(Menus)));
        const auto first = AddressIn(KeyConfig, 10, sizeof(Binding*));
        const auto second = AddressIn(KeyConfig, 30, sizeof(Binding*));
        InstallFeature("HUD, menu and FOV shortcuts", {
            Require(KeyConfig), Require("Input manager", input && uintptr_t(input) % alignof(BYTE*) == 0),
            Require("Gameplay bindings", gameplay && uintptr_t(gameplay) % alignof(Gameplay) == 0 &&
                first == reinterpret_cast<const BYTE*>(&gameplay->data)),
            Require("Menu bindings", menus && uintptr_t(menus) % alignof(Menus) == 0 &&
                second == reinterpret_cast<const BYTE*>(&menus->data)),
            Detour(KeyboardTick, &Tick, &keyboardTick)
        });
    }
}
