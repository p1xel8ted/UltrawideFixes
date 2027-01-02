#pragma once

#define DIGIMON_DISPLAY_TARGETS &Display::Picture, &Display::FrameLimit, &Display::Sizes, \
    &Display::LogoEnter, &Display::ResolutionUpdate

namespace Display
{
    static Target Picture{ "Picture shape update",
        "48 8B C4 48 89 58 10 48 89 70 18 57 48 81 EC D0 00 00 00 0F 29 70 E8 0F 29 78 D8 44 0F 29 40 C8 48 8B 05 ? ? ? ?" };
    static Target ResolutionUpdate{ "Renderer size write",
        "48 8B 05 ? ? ? ? 48 8B 88 40 98 01 00 89 51 04 44 89 41 08 66 0F 6E 41 1C" };
    static Target FrameLimit{ "Frame rate setting",
        "89 0D ? ? ? ? 89 0D ? ? ? ? 88 15 ? ? ? ?" };
    static Target Sizes{ "Resolution list",
        "48 83 EC 28 48 63 81 D0 00 00 00 83 F8 11 77 27 48 8B C8 48 83 F8 12 73 23 48 8D 05 ? ? ? ? 48 8B 04 C8" };
    static Target LogoEnter{ "Startup logo",
        "40 53 57 48 83 EC 28 8B 99 78 01 00 00 48 8B F9 48 83 FB 06" };

    static void (*frameLimit)(int, char);
    static std::atomic<int> gameLimit{-1};
    static std::atomic<bool> special;
    static LONG* waitRate;

    static void ApplyLimit(int stock)
    {
        const int choice = limit;
        int rate = choice;
        if (choice == -2)
        {
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            rate = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1
                ? int(mode.dmDisplayFrequency) : stock;
        }
        if (choice == -1) { rate = stock; }
        // The first store controls VSync interval selection. Zero there disables VSync.
        // The second is the wait loop's independent rate. A non-positive value skips the wait.
        frameLimit(choice == 0 ? 1000 : rate, 0);
        if (!choice) { InterlockedExchange(waitRate, 0); }
        Log("Game requested %d FPS. Frame wait rate %ld (0 means unlimited).", stock, *waitRate);
    }

    static void SetLimit(int value, char fixedStep)
    {
        special = fixedStep != 0;
        if (special)
        {
            // Recording modes step the game one fixed frame at a time.
            Log("The game asked for %d frames per second with a fixed step. Left alone.", value);
            frameLimit(value, fixedStep);
            return;
        }
        gameLimit = value;
        ApplyLimit(value);
    }

    static void (*picture)(BYTE*);
    static void UpdatePicture(BYTE* manager)
    {
        float& widest = *reinterpret_cast<float*>(manager + 0x40);
        if (widest != 20)
        {
            Log("The game's widest picture shape raised from %.4f to 20.", widest);
            widest = 20;
            *reinterpret_cast<uint32_t*>(manager + 0x44) |= 3;
        }
        ReadSize();
        picture(manager);
        const int before = limit;
        if (!PollSettings()) { return; }
        Layout::Refresh();
        if (before != limit && gameLimit >= 0 && !special && frameLimit)
        {
            Log("Frame limit changed from %d to %d.", before, limit.load());
            ApplyLimit(gameLimit);
        }
    }

    // The game closes each logo after a wait. Jumping to the last one's closing step runs its own
    // fade and carries on to the next screen.
    static void (*logoEnter)(BYTE*);
    static void SkipLogo(BYTE* logos)
    {
        int& index = *reinterpret_cast<int*>(logos + 0x178);
        if (index < 0 || index > 5)
        {
            logoEnter(logos);
            return;
        }
        Log("Skipping the startup logos from number %d.", index + 1);
        index = 5;
        *reinterpret_cast<int*>(logos + 0x54) = 5;
    }

    // The list has 18 fixed sizes. If the monitor's own size is missing, it takes the place of the
    // last one too big for it, or the smallest one on a monitor that fits them all.
    static void AddMonitorSize()
    {
        struct Size { int width, height; };
        static constexpr int count = 18;
        const auto sizes = reinterpret_cast<Size*>(AddressIn(Sizes, 28, sizeof(Size) * count));
        if (!sizes || sizes[7].width != 1920 || sizes[7].height != 1080 || sizes[17].width != 3840)
        {
            Log("The resolution list isn't the expected one. Left alone.");
            return;
        }
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode))
        {
            Log("Cannot read the primary display mode (error %lu). Keeping the resolution list.", GetLastError());
            return;
        }
        int w = int(mode.dmPelsWidth), h = int(mode.dmPelsHeight);
#ifdef DIGIMON_TEST_MONITOR
        w = DIGIMON_TEST_MONITOR;
        h = 1440;
        Log("Test build: pretending the monitor is %dx%d.", w, h);
#endif
        int chosen = 0;
        for (int i = 0; i < count; ++i)
        {
            if (sizes[i].width == w && sizes[i].height == h)
            {
                Log("The monitor is %dx%d, already number %d in the resolution list.", w, h, i + 1);
                return;
            }
            if (sizes[i].width > w || sizes[i].height > h) { chosen = i; }
        }
        sprintf_s(Files::oldSize[0], "%dx%d", sizes[chosen].width, sizes[chosen].height);
        sprintf_s(Files::oldSize[1], "%d x %d", sizes[chosen].width, sizes[chosen].height);
        DWORD old;
        if (!VirtualProtect(&sizes[chosen], sizeof(Size), PAGE_READWRITE, &old))
        {
            Log("Could not change the resolution list: error %lu.", GetLastError());
            return;
        }
        Log("The monitor is %dx%d. It replaces %dx%d in the resolution list.", w, h, sizes[chosen].width,
            sizes[chosen].height);
        sizes[chosen] = { w, h };
        VirtualProtect(&sizes[chosen], sizeof(Size), old, &old);
        Files::newHeight = h;
        Files::newWidth = w;
    }

    static void Install()
    {
        renderer = reinterpret_cast<BYTE**>(AddressIn(ResolutionUpdate, 3, sizeof(BYTE*)));
        if (!renderer) { renderer = reinterpret_cast<BYTE**>(AddressIn(Layout::PanelOffset, 13, sizeof(BYTE*))); }
        InstallFeature("Full-width picture", { Detour(Picture, &UpdatePicture, &picture) });
        InstallFeature("Startup logo skip", { Detour(LogoEnter, &SkipLogo, &logoEnter) });
        waitRate = reinterpret_cast<LONG*>(AddressIn(FrameLimit, 8, sizeof(LONG)));
        const auto syncRate = AddressIn(FrameLimit, 2, sizeof(LONG));
        MEMORY_BASIC_INFORMATION region{};
        InstallFeature("Frame limit", {
            Require("Separate frame wait rate", waitRate && syncRate && reinterpret_cast<BYTE*>(waitRate) != syncRate
                && !(reinterpret_cast<uintptr_t>(waitRate) % alignof(LONG))
                && VirtualQuery(waitRate, &region, sizeof(region)) && region.Protect == PAGE_READWRITE),
            Detour(FrameLimit, &SetLimit, &frameLimit) });
    }
}
