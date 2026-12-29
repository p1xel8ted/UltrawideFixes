#pragma once

namespace Display
{
    static Target resize{ "FDK client resize",
        "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 80 B9 D8 00 00 00 00 48 8B D9 41 8B F0 8B FA "
        "0F 85 ? ? ? ? 85 D2 0F 84 ? ? ? ? 45 85 C0 0F 84 ? ? ? ? F3 0F 10 81 E0 00 00 00" };
    static Target lower{ "Minimum viewport aspect",
        "F3 0F 10 8B DC 00 00 00 0F 2F CE 0F 28 74 24 ? 76 ? 0F 57 C0 8B C7" };
    static Target offsets{ "Viewport and mouse origin",
        "89 83 44 01 00 00 44 8B C8 41 8B C6 4C 8B 74 24 ? 99 2B C2 D1 F8 89 83 48 01 00 00 48 8B 91 40 1A 00 00" };
    static Target owners{ "Application and render device",
        "48 8B 0D ? ? ? ? 44 8B C7 8B D3 48 8B 01 FF 50 48 84 C0 74 ? 48 8B 0D ? ? ? ? "
        "44 8B C7 8B D3 48 8B 01 FF 50 18" };
    static Target mode{ "FDK window mode",
        "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? "
        "0F 29 70 D8 0F 29 78 C8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F9 48 8D B1 78 03 00 00 "
        "0F 10 36 0F 11 74 24 ? 0F 10 7E 10 0F 11 7C 24 ? 8B 5E 20 89 5C 24 ? 44 8B B1 9C 03 00 00 83 B9 A0 03 00 00 01" };
    static Target enumerate{ "Monitor resolution list",
        "4C 8B DC 53 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 49 89 6B 08 "
        "49 8B D8 4D 89 6B D8 41 BD 9C 00 00 00 4D 89 73 D0 4C 8B F2 4D 89 7B C8 BA FE FF FF FF" };
    static Target reserve{ "Reserve display modes",
        "48 89 5C 24 10 57 48 83 EC 30 48 8B FA 48 8B D9 48 3B 51 10 0F 86 ? ? ? ? "
        "48 8B 0D ? ? ? ? 48 83 C1 08 48 C1 E2 04 48 89 74 24 40 E8 ? ? ? ? 48 8B 13 48 8B F0" };

    static BYTE** application;
    static BYTE** device;
    static void (*setMode)(BYTE*);
    static bool (*setSize)(BYTE*, unsigned, unsigned);

    struct Mode { unsigned width, height, hz, current; };
    struct Modes { Mode* data; size_t count, capacity; };
    static void (*getModes)(BYTE*, const char*, Modes*);
    static_assert(sizeof(Mode) == 16 && sizeof(Modes) == 24);

    static void GetModes(BYTE* render, const char* name, Modes* list)
    {
        getModes(render, name, list);
        if (!render || render != *device || !list || uintptr_t(list->data) % alignof(Mode) || list->count > list->capacity ||
            list->capacity > 65536 || !list->data || !list->count) return;
        DEVMODEA current{};
        current.dmSize = sizeof(current);
        if (!EnumDisplaySettingsA(name, ENUM_CURRENT_SETTINGS, &current)) return;
        const unsigned w = current.dmPelsWidth, h = current.dmPelsHeight;
        if (!w || !h || w > 32768 || h > 32768) return;
        for (size_t i = 0; i < list->count; ++i)
        {
            if (list->data[i].width == w && list->data[i].height == h)
            {
                static unsigned lastW, lastH;
                if (lastW != w || lastH != h)
                {
                    Log("The game's %zu modes include %ux%u. Keeping the original list.", list->count, w, h);
                    lastW = w;
                    lastH = h;
                }
                return;
            }
        }
        if (list->count == list->capacity)
        {
            reinterpret_cast<void(*)(Modes*, size_t)>(reserve.at)(list, list->count + 1);
        }
        if (list->data && list->count < list->capacity)
        {
            list->data[list->count++] = { w, h, current.dmDisplayFrequency, 1 };
            Log("Added the missing %ux%u desktop mode at %lu Hz.", w, h, current.dmDisplayFrequency);
        }
    }

    static void ApplyMode(BYTE* render)
    {
        if (!render || render != *device)
        {
            setMode(render);
            return;
        }
        // Mode 1 changes the desktop resolution. Mode 2 reads the monitor
        // bounds and uses a borderless window. Leave windowed sizes alone.
        int& choice = *reinterpret_cast<int*>(render + 0x3a0);
        int requested = choice;
        if (requested == 1) { choice = 2; }
        setMode(render);
        Log("Display mode %d applied as %d at %dx%d, %d Hz, frame limit %d, VSync %d.", requested, choice,
            *reinterpret_cast<int*>(render + 0x3a4), *reinterpret_cast<int*>(render + 0x3a8),
            *reinterpret_cast<int*>(render + 0x3ac), *reinterpret_cast<int*>(render + 0x3b4), int(render[0x3b8]));
    }

    // HUD and menu anchors use the visible part of the expanded FDK canvas.
    // On tall displays the full 1920-unit width stays visible.
    static NativeDisplay::Mapping Bounds(NativeDisplay::Rect client, float aspect)
    {
        const auto box = client.fit(16.0 / 9);
        const double scale = box.height / 1080;
        const auto pixels = client.fit(aspect);
        return { {pixels.x / scale, pixels.y / scale, pixels.width / scale, pixels.height / scale}, pixels };
    }

    static bool Resize(BYTE* app, unsigned w, unsigned h)
    {
        if (!app || app != *application || app[0xd8] || !w || !h || w > 32768 || h > 32768)
            return setSize(app, w, h);
        const HWND window = *reinterpret_cast<HWND*>(app + 0xe8);
        static NativeDisplay::WindowMonitor monitor;
        monitor.report(window, Log);
        RECT rect{};
        if (!window || IsIconic(window) || !GetClientRect(window, &rect) ||
            rect.right != int(w) || rect.bottom != int(h)) return setSize(app, w, h);

        float& low = *reinterpret_cast<float*>(app + 0xdc);
        float& high = *reinterpret_cast<float*>(app + 0xe0);
        constexpr float original = 16.f/9;
        const float aspect = float(w) / h;
        if (low != original || high != original || aspect < .5f || aspect > 10.f)
        {
            Log("Leaving the viewport unchanged at %ux%u with aspect limits %.5f and %.5f.", w, h, low, high);
            return setSize(app, w, h);
        }
        static bool first = true;
        if (first)
        {
            first = false;
            LogWhatIsLoaded();
        }
        clientWidth = w;
        clientHeight = h;
        // FDK computes the render area, mouse bounds and all the child
        // canvases together. Keep its original limits outside that calculation.
        low = high = aspect;
        const bool changed = setSize(app, w, h);
        if (low == aspect) { low = original; }
        if (high == aspect) { high = original; }

        static NativeDisplay::Diagnostics view;
        static unsigned generation;
        NativeDisplay::Frame frame{};
        frame.client = { 0, 0, double(w), double(h) };
        frame.viewport = { double(*reinterpret_cast<int*>(app + 0x144)), double(*reinterpret_cast<int*>(app + 0x148)),
            double(*reinterpret_cast<unsigned*>(app + 0xd0)), double(*reinterpret_cast<unsigned*>(app + 0xd4)) };
        frame.hud = Bounds(frame.client, HudAspect());
        frame.menu = Bounds(frame.client, UiAspect());
        if (changed) { ++generation; }
        frame.rebuild = generation;
        view.report(frame, Log);
        return changed;
    }

    static void InstallMode()
    {
        application = reinterpret_cast<BYTE**>(AddressIn(owners, 3, sizeof(BYTE*)));
        device = reinterpret_cast<BYTE**>(AddressIn(owners, 25, sizeof(BYTE*)));
        const auto render = Require("Render device", device && uintptr_t(device) % alignof(void*) == 0);
        InstallFeature("Borderless fullscreen", { Require(owners), render, Detour(mode, ApplyMode, &setMode) });
        InstallFeature("Desktop resolution", { Require(owners), render, Require(reserve), Detour(enumerate, GetModes, &getModes) });
    }

    static void InstallViewport(bool camera, bool layout)
    {
        InstallFeature("Full client viewport", {
            Require(owners), Require("Application", application && uintptr_t(application) % alignof(void*) == 0),
            Require(lower), Require(offsets), Require("Viewport fields belong to resize",
                Found(resize) && lower.at == resize.at + 0x87 && offsets.at == resize.at + 0xd5),
            Require("Camera correction", camera), Require("Layout correction", layout),
            Detour(resize, Resize, &setSize)
        });
    }
}

#define KYOTO_DISPLAY_TARGETS &Display::resize, &Display::lower, &Display::offsets, &Display::owners, \
    &Display::mode, &Display::enumerate, &Display::reserve
