#pragma once

static Target sizeChange = { "size and window mode change", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC 48 83 EC 50 33 FF" };
static Target monitorSizes = { "monitor sizes", "40 53 57 48 83 EC 38 48 8B 05 ? ? ? ? 48 8B F9 48 89 6C 24 50 4C 89" };
static Target listGrowth = { "list growth", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 63 DA 41 8B F0 48 8B F9 85 D2 74 ? 48 8B CB 33 D2 48 C1 E1 03" };

// Every size and window mode the game asks for goes through here, the first window included.
static void (*changeSize)(int, int, int);
static void ChangeSize(int width, int height, int mode)
{
    static const char* const modes[] = { "exclusive fullscreen", "borderless", "a window" };
    Log("The game asked for %dx%d in %s%s.", width, height, mode >= 0 && mode < 3 ? modes[mode] : "an unknown mode",
        mode ? "" : ", borderless used instead");
    changeSize(width, height, mode ? mode : 1);
}

struct Size { int width, height; };
struct SizeList { Size* data; int count, capacity; };

static bool (*getSizes)(SizeList*);
static bool GetSizes(SizeList* list)
{
    const bool ok = getSizes(list);
    DEVMODEW screen{};
    screen.dmSize = sizeof(screen);
    if (!ok || !list || !EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &screen)) return ok;
    const Size size = { (int)screen.dmPelsWidth, (int)screen.dmPelsHeight };
    bool there = false;
    for (int i = 0; i < list->count; ++i)
    {
        there |= list->data[i].width == size.width && list->data[i].height == size.height;
    }
    if (!there)
    {
        const int capacity = list->capacity;
        if (list->count == capacity)
        {
            list->capacity = capacity + 4;
            reinterpret_cast<void(*)(SizeList*, int, int)>(listGrowth.at)(list, list->capacity, capacity);
        }
        list->data[list->count++] = size;
    }
    static Size last;
    if (last.width != size.width || last.height != size.height)
    {
        last = size;
        Log("Main monitor %dx%d %s the game's list of %d sizes.", size.width, size.height,
            there ? "is already in" : "added to", list->count);
    }
    return ok;
}

static void InstallDisplay()
{
    InstallFeature("Borderless instead of exclusive fullscreen", { Detour(sizeChange, &ChangeSize, &changeSize) });
    InstallFeature("Monitor size in the resolution list", { Require(listGrowth), Detour(monitorSizes, &GetSizes, &getSizes) });
}
