#pragma once
#include <cstddef>
#include <cstdint>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

namespace Resolution
{
    static Target parser = { "Unreal resolution parser",
        "4C 89 4C 24 20 4C 89 44 24 18 48 89 54 24 10 55 53 56 57 41 54 41 56 41 57 48 8B EC 48 81 EC ? ? ? ? 66 83 39 00 4C 8B F1 0F 29 74 24 60" };
    static Target setSize = { "SetScreenResolution",
        "48 89 5C 24 10 48 89 7C 24 18 41 56 48 83 EC 40 41 0F B6 F8 48 63 DA 4C 8B F1 E8 ? ? ? ? 83 F8 01 0F 85 ? ? ? ? 41 8B 46 30 85 C0 0F 8E ? ? ? ? 85 DB 78 ? 3B D8 7D ? 49 8B 46 28" };
    static Target refresh = { "UpdateSupportedResolutions",
        "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B F9 33 DB 48 8D 4C 24 20 48 89 5C 24 20 48 89 5C 24 28 E8 ? ? ? ? 48 8D B7 D8 01 00 00 89 5E 08 39 5E 0C 74 ? 33 D2 48 8B CE E8 ? ? ? ? 48 8B 5F 28 48 63 47 30" };
    static Target grow = { "Append supported display mode",
        "48 63 7E 08 8D 47 01 89 46 08 3B 46 0C 7E ? 8B D7 48 8B CE E8 ? ? ? ? 48 8B 0E 48 8B 03 48 89 04 F9 4C 8B 4C 24 20" };
    static Target load = { "LoadGameSettingFirstTime",
        "40 55 53 57 41 54 41 56 48 8D 6C 24 ? 48 81 EC ? ? ? ? 8B 99 B8 00 00 00 45 33 E4 48 8B F9 4C 89 64 24 30 48 8D 4C 24 30" };
    static Target save = { "SaveGameSettings",
        "48 89 7C 24 20 55 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 81 D8 02 00 00 48 8B F9 48 85 C0 75 ? E8 ? ? ? ? 48 8B 87 D8 02 00 00 48 85 C0 0F 84 ? ? ? ? 80 BF 59 03 00 00 00" };
    static Target saved = { "OnSaveSettingComplete",
        "40 53 48 83 EC 20 83 B9 A0 02 00 00 00 48 8B D9 7E ? 88 54 24 30 48 81 C1 98 02 00 00 48 8D 54 24 30 E8 ? ? ? ? C6 83 59 03 00 00 00" };

    struct Size
    {
        int width, height;
        bool valid() const { return width > 0 && height > 0 && width <= 32768 && height <= 32768; }
    };
    struct Modes
    {
        Size* data;
        int count, capacity;
    };
    // SetSupportedScreenResolution converts the menu selection to an index
    // in the original list. FISTSystemData.sav stores that original index.
    struct Options
    {
        BYTE object[0x28];
        Modes all;
        BYTE other[0x1D8 - 0x38];
        Modes supported;
        int selected;
    };
    static_assert(sizeof(Size) == 8 && sizeof(Modes) == 16 && offsetof(Options, selected) == 0x1E8);

    static bool (*parse)(const wchar_t*, int*, int*, int*);
    static void (*set)(Options*, int, bool);
    static void (*update)(Options*);
    static void (*resize)(Modes*, int);
    static bool (*loadSettings)(BYTE*);
    static void (*onSave)(BYTE*, bool);
    static const wchar_t* ini;
    static constexpr auto section = L"99. Internal";
    static constexpr auto flag = L"Monitor Resolution Set";
    static Size requested, restored;
    static bool windowed, firstRun;
    static thread_local bool loading, changed;
    static BYTE* pending;

    static void ReadLaunchOptions()
    {
        int count = 0;
        auto args = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!args) return;
        for (int i = 1; i < count; ++i)
        {
            if (!_wcsicmp(args[i], L"-windowed")) windowed = true;
            if (!_wcsnicmp(args[i], L"-ResX=", 6)) requested.width = _wtoi(args[i] + 6);
            if (!_wcsnicmp(args[i], L"-ResY=", 6)) requested.height = _wtoi(args[i] + 6);
        }
        LocalFree(args);
        if (!windowed || !requested.valid()) requested = {};
        Log("Launch windowed %d, explicit window size %dx%d.", windowed, requested.width, requested.height);
    }

    // The game's r.SetRes command bypasses UGameUserSettings::SetFullscreenMode.
    static bool Parse(const wchar_t* text, int* width, int* height, int* mode)
    {
        if (!parse(text, width, height, mode)) return false;
        const int x = *width, y = *height, original = *mode;
        if (windowed) *mode = 2;
        else if (*mode == 0) *mode = 1;
        // Unreal parses the saved setting again just after Load returns.
        // Stop overriding it once the window reports its own dimensions.
        if (requested.valid())
        {
            if (loading) restored = { x, y };
            if (loading || (restored.width == x && restored.height == y))
            {
                *width = requested.width;
                *height = requested.height;
            }
            else if (restored.valid()) requested = restored = {};
        }
        const int current[] = { x, y, original, *width, *height, *mode };
        static thread_local int previous[6]{};
        if (memcmp(previous, current, sizeof(current)))
        {
            Log("Resolution %dx%d mode %d became %dx%d mode %d (1 borderless, 2 windowed).",
                x, y, original, *width, *height, *mode);
            memcpy(previous, current, sizeof(current));
        }
        return true;
    }

    static Size MonitorSize()
    {
#ifdef PROBE
        Size test{ int(GetPrivateProfileIntW(section, L"TestWidth", 0, ini)),
            int(GetPrivateProfileIntW(section, L"TestHeight", 0, ini)) };
        if (test.valid()) return test;
#endif
        HWND window = NativeDisplay::findGameWindow(L"UnrealWindow");
        MONITORINFOEXW info{};
        info.cbSize = sizeof(info);
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &info) ||
            !EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)) return {};
        return { int(mode.dmPelsWidth), int(mode.dmPelsHeight) };
    }

    static bool Writable(const void* address, size_t bytes)
    {
        MEMORY_BASIC_INFORMATION page{};
        return address && VirtualQuery(address, &page, sizeof(page)) && page.State == MEM_COMMIT &&
            !(page.Protect & PAGE_GUARD) && (page.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) &&
            bytes <= page.RegionSize - (uintptr_t(address) - uintptr_t(page.BaseAddress));
    }

    static bool Valid(const Modes& list)
    {
        return list.count >= 0 && list.count <= list.capacity && list.capacity < 4096 &&
            (list.capacity == 0 ? !list.data :
                uintptr_t(list.data) % alignof(Size) == 0 && Writable(list.data, sizeof(Size) * list.capacity));
    }

    static int Append(Modes& list, Size size)
    {
        for (int i = 0; i < list.count; ++i)
        {
            if (list.data[i].width == size.width && list.data[i].height == size.height) return i;
        }
        // Match the game's TArray<FIntPoint>::Add, including its own allocator.
        int index = list.count++;
        if (list.count > list.capacity) resize(&list, index);
        list.data[index] = size;
        return index;
    }

    static int IncludeMonitor(Options* options)
    {
        Size size = MonitorSize();
        if (!size.valid() || uintptr_t(options) % alignof(Options) || !Writable(options, sizeof(Options)) ||
            !Valid(options->all) || !Valid(options->supported) || !options->all.count ||
            options->all.data == options->supported.data)
        {
            Log("Monitor size or resolution lists unavailable. Leaving game options unchanged.");
            return -1;
        }
        int all = options->all.count, visible = options->supported.count;
        int index = Append(options->all, size);
        int menu = Append(options->supported, size);
        Log("Monitor %dx%d at saved index %d and menu index %d. Resolution counts %d to %d, supported %d to %d.",
            size.width, size.height, index, menu, all, options->all.count, visible, options->supported.count);
        return index;
    }

    static void Refresh(Options* options)
    {
        update(options);
        IncludeMonitor(options);
    }

    static void Set(Options* options, int index, bool fullscreen)
    {
        // The initial option manager setup builds the menu inline. Later menu
        // rebuilds go through UpdateSupportedResolutions.
        int native = IncludeMonitor(options);
        bool select = loading && firstRun && !requested.valid() && native >= 0;
        if (!loading)
        {
            requested = restored = {};
            windowed = false;
        }
        set(options, select ? native : index, fullscreen);
        if (native < 0) return;
        Log("Game resolution index %d to %d, fullscreen %d, loading %d.", index, options->selected, fullscreen, loading);
        if (select && options->selected == native) changed = true;
    }

    static bool Load(BYTE* player)
    {
        loading = true;
        changed = false;
        bool result = loadSettings(player);
        loading = false;
        // SaveGameSettings returns void and ignores a request while another
        // save is active. Only its success callback can confirm the write.
        if (changed && !pending && Writable(player, 0x35A) && !player[0x359])
        {
            pending = player;
            Log("Requesting the first monitor resolution save.");
            reinterpret_cast<void (*)(BYTE*)>(save.at)(player);
            if (pending && !player[0x359]) pending = nullptr;
        }
        return result;
    }

    static void Saved(BYTE* player, bool success)
    {
        if (player == pending)
        {
            pending = nullptr;
            if (success && WritePrivateProfileStringW(section, flag, L"1", ini)) firstRun = false;
            Log("Game settings save succeeded %d. Monitor resolution confirmed %d.", success, !firstRun);
        }
        onSave(player, success);
    }

    // There are two identical array growth functions. Follow the call in
    // the supported mode loop and check that it allocates eight-byte entries.
    static BYTE* FindGrowth()
    {
        auto destination = AddressIn(grow, 21, 0x70);
        const BYTE stride[] = { 0x48, 0x8D, 0x0C, 0xCD, 0, 0, 0, 0 };
        if (!destination || !Found(refresh) || grow.at != refresh.at + 0x8C ||
            memcmp(destination + 0x37, stride, sizeof(stride))) return nullptr;
        return destination;
    }

    static void Install(const wchar_t* iniPath)
    {
        ini = iniPath;
        ReadLaunchOptions();
        firstRun = !GetPrivateProfileIntW(section, flag, 0, ini);
        Log("Monitor resolution set %d.", !firstRun);
        InstallFeature("Borderless fullscreen", { Detour(parser, &Parse, &parse) });

        auto destination = FindGrowth();
        MEMORY_BASIC_INFORMATION code{};
        if (destination && VirtualQuery(destination, &code, sizeof(code)) && code.Type == MEM_IMAGE &&
            (code.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
        {
            resize = reinterpret_cast<void (*)(Modes*, int)>(destination);
        }
        bool menu = InstallFeature("Monitor resolution in the display menu", {
            Require("FIntPoint array growth", resize != nullptr),
            Detour(refresh, &Refresh, &update), Detour(setSize, &Set, &set) });
        InstallFeature("First-launch monitor resolution", {
            Require("display menu", menu), Require(save),
            Detour(saved, &Saved, &onSave), Detour(load, &Load, &loadSettings) });
    }
}
