#pragma once

static Target nameTable = { "name table", "4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? 01 48 8B 44 24 30 48 C1 E8 20 8D 14 00 49 03 54 F0 10 0F B7 02 48 8D 4A 02 8B F0 48 8B D7 48 C1 EE 06 4C 8B C6 A8 01 74 ? E8 ? ? ? ? EB ? E8 ? ? ? ? 85 C0 75 ? 0F B6 04 3E" };
static Target processEvent = { "object events", "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 30 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 8B 41 0C 45 33 F6 3B 05 ? ? ? ? 4D 8B F8 48 8B F2 4C 8B E1" };

typedef void (*ProcessEventFn)(BYTE* object, BYTE* function, void* values);

static BYTE* names;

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
    if (header & 1) return nullptr;     // not plain English letters
    length = header >> 6;
    return reinterpret_cast<const char*>(entry + 2);
}

static const char* NameOf(BYTE* object, int& length)
{
    length = 0;
    return object ? NameForId(At<unsigned>(object, 0x18), length) : nullptr;
}

static bool Named(BYTE* object, const char* text)
{
    int length;
    const char* name = NameOf(object, length);
    return name && length == (int)strlen(text) && !memcmp(name, text, length);
}

static BYTE* ClassOf(BYTE* object)
{
    return object ? At<BYTE*>(object, 0x10) : nullptr;
}

static BYTE* OuterOf(BYTE* object)
{
    return object ? At<BYTE*>(object, 0x20) : nullptr;
}

static bool Inherits(BYTE* type, const char* text)
{
    for (int i = 0; type && i < 32; ++i, type = At<BYTE*>(type, 0x40))
    {
        if (Named(type, text)) return true;
    }
    return false;
}

// One of the object's own values, looked up by name.
static BYTE* FieldOf(BYTE* object, const char* text)
{
    BYTE* field = object ? At<BYTE*>(ClassOf(object), 0x50) : nullptr;
    for (int i = 0; field && i < 256; ++i, field = At<BYTE*>(field, 0x20))
    {
        int length;
        const char* name = NameForId(At<unsigned>(field, 0x28), length);
        if (name && length == (int)strlen(text) && !memcmp(name, text, length)) return object + At<int>(field, 0x4C);
    }
    return nullptr;
}

static bool FindNames()
{
    if (!names) names = AddressIn(nameTable, 3, 24);
    return names != nullptr;
}

// Every object in the game, in blocks of 65536.
struct ObjectList
{
    BYTE* list = nullptr;

    bool Find()
    {
        // The game checks an object's number against the length, which sits 0x14 into the list.
        BYTE* length = AddressIn(processEvent, 56, 4);
        if (length && ReadableImageRange(length - 0x14 - g_base, 0x18)) list = length - 0x14;
        return list != nullptr;
    }

    int Count() const { return At<int>(list, 0x14); }

    BYTE* Get(int index) const
    {
        BYTE** blocks = At<BYTE**>(list, 0);
        BYTE* block = blocks ? blocks[index >> 16] : nullptr;
        return block ? At<BYTE*>(block, (index & 65535) * 24) : nullptr;
    }
};
static ObjectList objects;
