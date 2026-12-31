#pragma once

static void NameOf(BYTE* object, char* text, int size);

static const DWORD FirstProperty = 0x50;
static const DWORD PropertyName = 0x28;
static const DWORD PropertySize = 0x3C;
static const DWORD PropertyPlace = 0x4C;

static bool Alive(BYTE* object)
{
    if (object == nullptr || ((ULONG_PTR)object & 7)) return false;

    int index = *(int*)(object + ObjectIndex);
    if (index < 0 || index >= *(int*)(ObjectTable + ObjectCount)) return false;

    BYTE* block = (*(BYTE***)ObjectTable)[index >> 16];
    BYTE* entry = block != nullptr ? block + (index & 0xFFFF) * ObjectEntrySize : nullptr;
    return entry != nullptr && *(BYTE**)entry == object && (*(DWORD*)(entry + ObjectEntryFlags) & BeingDestroyed) == 0;
}

// The engine's own description of a class has to agree on where its first field is.
static bool FirstFieldIs(BYTE* object, const char* owner, const char* field, DWORD place)
{
    for (BYTE* type = *(BYTE**)(object + ObjectClass); Alive(type); type = *(BYTE**)(type + ClassParent))
    {
        char name[64];
        NameOf(type, name, sizeof(name));
        if (strcmp(name, owner) != 0) continue;

        BYTE* property = *(BYTE**)(type + FirstProperty);
        if (property == nullptr) return false;

        NameOf(property + PropertyName - ObjectName, name, sizeof(name));
        return strcmp(name, field) == 0 && *(int*)(property + PropertySize) == sizeof(BYTE*) &&
            *(DWORD*)(property + PropertyPlace) == place;
    }
    return false;
}
