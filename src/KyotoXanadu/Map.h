#pragma once

#include <NativeDisplay.h>
#include <algorithm>
#include <cmath>
#include <intrin.h>
#include "Camera.h"

namespace Map
{
    static Target create{ "Map colour and depth targets",
        "40 55 53 56 57 41 56 48 8D 6C 24 E0 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
        "48 89 45 10 4C 8B F1 C7 44 24 40 64 00 00 00 48 8D 4C 24 50 C7 44 24 44 10 27 00 00 41 8B F0" };
    static Target minimap{ "HUD minimap target dimensions",
        "F3 0F 59 3D ? ? ? ? 48 8B C8 48 89 46 18 F3 0F 59 35 ? ? ? ? "
        "F3 4C 0F 2C C7 F3 48 0F 2C D6 E8 ? ? ? ? 48 8B 0D ? ? ? ? 0F 28 7C 24 30" };
    static Target menuMap{ "Menu map renderer and target dimensions",
        "48 89 8E D8 02 00 00 48 8B 05 ? ? ? ? 8B 50 08 44 8B 40 0C 3B 15 ? ? ? ? "
        "0F 42 15 ? ? ? ? 44 3B 05 ? ? ? ? 44 0F 42 05 ? ? ? ? E8 ? ? ? ? 48 8B 05 ? ? ? ?" };
    static Target setup{ "Initialise map camera and zoom",
        "48 89 5C 24 18 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 0F 29 74 24 40 "
        "48 8B 05 ? ? ? ? 48 33 C4 48 89 44 24 30 48 8B 05 ? ? ? ? 48 8B F2 "
        "4C 8B 2D ? ? ? ? 49 8B E9 F3 0F 10 84 24 B8 00 00 00 4D 8B F0" };
    static Target lens{ "Menu map camera aspect and projection",
        "F3 0F 11 8B 9C 01 00 00 8B 83 D0 01 00 00 89 43 28 8B 83 D4 01 00 00 89 43 2C "
        "8B 83 D8 01 00 00 89 43 30 F3 0F 58 9B D8 01 00 00 48 8B 43 10 "
        "F3 0F 59 D0 0F 28 CA F3 0F 58 8B D0 01 00 00 F3 0F 58 93 D4 01 00 00 "
        "F3 0F 11 5B 20 F3 0F 11 4B 18 F3 0F 11 53 1C FF 50 10" };
    static Target addFloor{ "Register a map floor and its markers",
        "40 53 48 83 EC 60 48 8B 84 24 90 00 00 00 48 89 44 24 40 C6 44 24 50 00 "
        "48 89 54 24 30 4C 89 44 24 48 4C 89 4C 24 38 4D 85 C0 74 ? 48 83 7A 08 00 75 ? "
        "49 8B 80 A0 00 00 00 83 88 BC 00 00 00 01 48 8D 99 C0 02 00 00" };
    static Target cameraClass{ "FDK map camera vtable",
        "48 8D 05 ? ? ? ? 66 0F 6F 15 ? ? ? ? 48 8B D9 C7 41 10 00 00 20 41 "
        "48 C7 41 2C 00 00 80 3F 48 89 01 33 C0 48 89 41 08 48 89 41 18" };

    static BYTE** cameraTable;
    static void (*createTargets)(BYTE*, unsigned, unsigned);
    static void (*setupMap)(BYTE*, BYTE*, BYTE*, BYTE*, BYTE*, float);
    static void (*registerFloor)(BYTE*, BYTE*, BYTE*, BYTE*, BYTE*);

    static bool Aligned(const void* p)
    {
        return p && uintptr_t(p) % alignof(void*) == 0;
    }

    static bool OwnsCamera(BYTE* menu, BYTE* layout)
    {
        return Aligned(menu) && Aligned(layout) && *reinterpret_cast<unsigned*>(layout + 0x84) == 2 &&
            *reinterpret_cast<BYTE**>(layout + 0x90) == menu + 0x10 &&
            *reinterpret_cast<BYTE***>(menu + 0x10) == cameraTable && cameraTable[2] == Camera::update.at;
    }

    static void Create(BYTE* renderer, unsigned width, unsigned height)
    {
        // Only the HUD uses a fixed 512x256 layout. Its camera reads the
        // texture aspect every frame. Scale both dimensions together.
        const void* caller = _ReturnAddress();
        const bool valid = width && height && width <= 32768 && height <= 32768;
        if (valid && caller == minimap.at + 38 && (width + 1 < 2 * height || width > 2 * height + 1))
        {
            const unsigned h = std::max(256u, std::min(height, (width + 1) / 2));
            Log("Minimap target %ux%u uses %ux%u for its 512x256 layout.", width, height, 2 * h, h);
            width = 2 * h;
            height = h;
        }
        else if (valid && caller == menuMap.at + 54 && width * 9 != height * 16)
        {
            // The menu crops strips from a 16:9 camera. A wider target
            // reverses the crop ratio, and a taller one changes the zoom.
            const unsigned units = std::min(width / 16, height / 9);
            if (units)
            {
                Log("Map target %ux%u uses %ux%u for the menu.", width, height, 16 * units, 9 * units);
                width = 16 * units;
                height = 9 * units;
            }
        }
        createTargets(renderer, width, height);
    }

    static void Floor(BYTE* menu, BYTE* data, BYTE* layout, BYTE* icons, BYTE* root)
    {
        registerFloor(menu, data, layout, icons, root);
        // The original floor and the other floors in a dungeon share this
        // camera. Their marker canvases must match the actual colour texture.
        if (!OwnsCamera(menu, layout)) return;
        BYTE* renderer = *reinterpret_cast<BYTE**>(menu + 0x2d8);
        BYTE* target = Aligned(renderer) ? *reinterpret_cast<BYTE**>(renderer + 0x80) : nullptr;
        BYTE* texture = Aligned(target) ? *reinterpret_cast<BYTE**>(target + 8) : nullptr;
        if (!Aligned(texture)) return;
        const unsigned w = *reinterpret_cast<unsigned*>(texture + 0x1c);
        const unsigned h = *reinterpret_cast<unsigned*>(texture + 0x20);
        if (!w || !h || w > 32768 || h > 32768 || w * 9 != h * 16) return;
        *reinterpret_cast<unsigned*>(layout + 0xa8) = w;
        *reinterpret_cast<unsigned*>(layout + 0xac) = h;
    }

    static void Setup(BYTE* menu, BYTE* layout, BYTE* data, BYTE* icons, BYTE* root, float zoom)
    {
        setupMap(menu, layout, data, icons, root, zoom);
        if (!OwnsCamera(menu, layout)) return;
        const unsigned w = *reinterpret_cast<unsigned*>(layout + 0xa8);
        const unsigned h = *reinterpret_cast<unsigned*>(layout + 0xac);
        float& aspect = *reinterpret_cast<float*>(menu + 0x19c);
        if (!w || !h || w > 32768 || h > 32768 || w * 9 != h * 16 ||
            !std::isfinite(aspect) || aspect <= 0 || aspect == 16.f / 9) return;
        // Setup builds its projection from the display again after it
        // registers the floor. Rebuild just that camera at the map aspect.
        BYTE* camera = menu + 0x10;
        auto update = reinterpret_cast<void (*)(BYTE*)>(cameraTable[2]);
        Log("Map camera aspect %.4f uses 16:9 for its %ux%u marker canvas.", aspect, w, h);
        aspect = 16.f / 9;
        update(camera);
    }

    static Target preview{ "Offscreen character camera and texture",
        "48 89 5C 24 10 57 48 83 EC 70 48 8B 05 ? ? ? ? 48 33 C4 48 89 44 24 68 "
        "66 0F 6F 15 ? ? ? ? 48 8D 99 A0 01 00 00 66 0F 6F 1D ? ? ? ? 33 C0 "
        "66 0F 6F 0D ? ? ? ? 0F 57 C0 C7 81 40 05 00 00 01 00 00 01" };
    static Target result{ "Course result character panel",
        "F3 0F 59 CB F3 0F 59 C2 F3 4C 0F 2C C1 49 03 C9 F3 48 0F 2C D0 E8 ? ? ? ? 89 9F D0 02 00 00 0F 57 F6" };
    static Target character{ "Square character panel",
        "48 69 C8 C8 05 00 00 48 81 C1 E0 05 00 00 48 03 CA 41 8B D1 E8 ? ? ? ? "
        "4C 8B 83 08 01 00 00 8B D7 48 8B CE 89 BB 10 01 00 00" };
    static Target pair{ "Paired square character panels",
        "48 69 C8 C8 05 00 00 48 81 C1 E0 05 00 00 48 03 CA 41 8B D1 E8 ? ? ? ? "
        "89 9F 08 01 00 00 48 8B 87 00 01 00 00 48 8B 50 08" };
    static void (*createPreview)(BYTE*, unsigned, unsigned);

    static void Preview(BYTE* renderer, unsigned w, unsigned h)
    {
        // These three callers scale the two axes of a fixed sprite separately.
        // All other users of the offscreen renderer choose their own aspect.
        const void* caller = _ReturnAddress();
        const bool square = caller == character.at + 25 || caller == pair.at + 25;
        if ((square || caller == result.at + 26) && w && h && w <= 32768 && h <= 32768)
        {
            const NativeDisplay::Rect target{ 0, 0, double(w), double(h) };
            const auto fitted = target.fit(square ? 1.0 : 16.0 / 9);
            const unsigned width = unsigned(std::round(fitted.width));
            const unsigned height = unsigned(std::round(fitted.height));
            if (width && height && (width + 1 < w || height + 1 < h))
            {
                Log("Character preview uses %ux%u in place of %ux%u.", width, height, w, h);
                w = width;
                h = height;
            }
        }
        createPreview(renderer, w, h);
    }

    static void Install()
    {
        cameraTable = reinterpret_cast<BYTE**>(AddressIn(cameraClass, 3, 3 * sizeof(BYTE*)));
        InstallFeature("HUD minimap and menu map proportions", {
            Require(minimap), Require(menuMap), Require(lens), Require(cameraClass),
            Require("FDK map projection slot", Aligned(cameraTable) && Found(Camera::update) &&
                cameraTable[2] == Camera::update.at),
            Require("Map renderer callers", Found(create) && AddressIn(minimap, 34) == create.at &&
                AddressIn(menuMap, 50) == create.at),
            Require("Menu camera projection", Found(setup) && lens.at == setup.at + 0x333),
            Detour(addFloor, Floor, &registerFloor),
            Detour(setup, Setup, &setupMap),
            Detour(create, Create, &createTargets)
        });
        InstallFeature("Character preview proportions", {
            Require(result), Require(character), Require(pair),
            Require("Character panels use the offscreen renderer", Found(preview) &&
                AddressIn(result, 22) == preview.at && AddressIn(character, 21) == preview.at &&
                AddressIn(pair, 21) == preview.at),
            Detour(preview, Preview, &createPreview)
        });
    }
}

#define KYOTO_MAP_TARGETS &Map::create, &Map::minimap, &Map::menuMap, &Map::setup, &Map::lens, &Map::addFloor, &Map::cameraClass, \
    &Map::preview, &Map::result, &Map::character, &Map::pair
