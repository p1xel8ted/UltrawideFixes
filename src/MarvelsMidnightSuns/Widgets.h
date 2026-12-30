#pragma once
#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

static BYTE* names;             // the game's table of names
static void** screenVtable;     // marks the widget that carries a whole screen or control
static const int ArrangeSlot = 72;

template <typename T>
static T& At(void* object, int offset)
{
    return *reinterpret_cast<T*>(static_cast<BYTE*>(object) + offset);
}

static const char* NameForId(unsigned id, int& length)
{
    length = 0;
    if ((id >> 16) >= 8192) return nullptr;
    BYTE* block = At<BYTE*>(names, 16 + (id >> 16) * 8);
    if (!block) return nullptr;
    const BYTE* entry = block + 2 * (id & 65535);
    const unsigned header = *reinterpret_cast<const unsigned short*>(entry);
    if (header & 1) return nullptr;
    length = header >> 6;
    return reinterpret_cast<const char*>(entry + 2);
}

static const char* NameOf(BYTE* object, int& length)
{
    return NameForId(At<unsigned>(object, 0x18), length);
}

static bool Named(BYTE* object, const char* text)
{
    int length;
    const char* name = object ? NameOf(object, length) : nullptr;
    return name && length == (int)strlen(text) && !memcmp(name, text, length);
}

static BYTE* ClassOf(BYTE* object)
{
    return object ? At<BYTE*>(object, 0x10) : nullptr;
}

static bool Inherits(BYTE* type, const char* text)
{
    for (int i = 0; type && i < 32; ++i, type = At<BYTE*>(type, 0x40))
    {
        if (Named(type, text)) return true;
    }
    return false;
}

// Position and size of one widget on screen, as the game's layout code keeps it.
struct Geometry
{
    float width, height, scale;
    float left, top;            // on screen
    float x, y;                 // inside its parent
    float matrix[4], moveX, moveY;
    BYTE flags;
    BYTE pad[3];
};
static_assert(sizeof(Geometry) == 0x38);

struct Arranged
{
    Geometry at;
    BYTE* widget;
    void* owner;
};
static_assert(sizeof(Arranged) == 72);

struct ArrangedList
{
    BYTE visibility;
    BYTE pad[7];
    BYTE inside[4 * sizeof(Arranged)];
    Arranged* data;
    int count, capacity;

    Arranged* Items() { return data ? data : reinterpret_cast<Arranged*>(inside); }
};
static_assert(offsetof(ArrangedList, data) == 0x128 && offsetof(ArrangedList, count) == 0x130);

static BYTE* Parent(BYTE* widget)
{
    BYTE* references = At<BYTE*>(widget, 0x40);
    return references && At<int>(references, 8) > 0 ? At<BYTE*>(widget, 0x38) : nullptr;
}

// The next screen or control that holds this widget, and the widget to carry on from.
static BYTE* HeldBy(BYTE*& widget)
{
    for (int i = 0; widget && i < 64; ++i)
    {
        BYTE* here = widget;
        widget = Parent(widget);
        if (At<void**>(here, 0) != screenVtable) continue;
        if (BYTE* user = At<BYTE*>(here, 0x3B8)) return user;
    }
    widget = nullptr;
    return nullptr;
}

enum Kind { Other, Hud, Menu, Fixed };

static Kind KindOf(BYTE* type)
{
    struct Seen { BYTE* type; unsigned name; Kind kind; };
    static thread_local Seen seen[1024];
    static thread_local std::vector<unsigned> logged;
    const unsigned name = At<unsigned>(type, 0x18);
    const size_t first = (reinterpret_cast<ULONG_PTR>(type) >> 5) & 1023;
    Seen* entry = &seen[first];
    for (int i = 0; i < 8; ++i)
    {
        Seen& here = seen[(first + i) & 1023];
        if (here.type == type && here.name == name) return here.kind;
        if (here.type) continue;
        entry = &here;
        break;
    }

    Kind kind = Other;
    // These follow points in the 3D picture or the chosen card, or are the full-width backdrop the menus share.
    if (Inherits(type, "OffscreenIndicator") || Inherits(type, "WorldInputWidget") || Named(type, "WBP_Background_C") ||
        Named(type, "WBP_AbilityConfirmationScreen_C")) kind = Fixed;
    else if (Inherits(type, "CodaScreen")) kind = Inherits(type, "CodaHUD") && !Named(type, "WBP_PersistentHUD_C") ? Hud : Menu;
    *entry = { type, name, kind };
    if (kind != Other && std::find(logged.begin(), logged.end(), name) == logged.end())
    {
        logged.push_back(name);
        int length;
        const char* text = NameOf(type, length);
        Log("Screen \"%.*s\" is %s.", text ? length : 0, text ? text : "", kind == Hud ? "part of the HUD" :
            kind == Menu ? "a menu" : "a backdrop or follows something on screen, left alone");
    }
    return kind;
}

static Kind ScreenOf(BYTE* widget)
{
    while (BYTE* user = HeldBy(widget))
    {
        const Kind kind = KindOf(ClassOf(user));
        if (kind != Other) return kind;
    }
    return Other;
}
