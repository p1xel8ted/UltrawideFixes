#include "UnrealSlot.h"
#include <cassert>
#include <cstring>

#ifdef UNREAL_SLOT_READY
#include "SDK/UMG_classes.hpp"
#endif

int main() {
    UnrealSlot::Reader reader;
    int dest = 1;
    struct Target { int matches; void* at; bool inData; } target{1, &dest, false};
    int lines = 0;
    auto log = [&](const char* message) { assert(*message); ++lines; };
    auto verify = [&](void* at, const char* module, const char* hash) {
        return at == &dest && !strcmp(module, "Fixture.exe") && strlen(hash) == 64;
    };
    auto valid = [](void*) { return true; };
    assert(reader.get(&dest, valid) == nullptr);
#ifdef UNREAL_SLOT_READY
    SDK::UWidget widget{};
    SDK::UPanelSlot slot{};
    assert(reader.bind(target, verify, log));
    assert(!reader.get(&widget, valid));
    widget.Slot = &slot;
    assert(!reader.get(&widget, valid));
    slot.Content = &widget;
    assert(reader.get(&widget, valid) == &slot);
    widget.Flags = SDK::EObjectFlags::ClassDefaultObject;
    assert(!reader.get(&widget, valid));
    widget.Flags = {};
    assert(!reader.get(&widget, [](void*) { return false; }));
    target.matches = 2;
    assert(!reader.bind(target, verify, log));
    assert(!reader.get(&widget, valid));
    target.matches = 0;
    assert(!reader.bind(target, verify, log));
    target.matches = 1;
    target.inData = true;
    assert(!reader.bind(target, verify, log));
    target.inData = false;
    target.at = nullptr;
    assert(!reader.bind(target, verify, log));
    target.at = &widget;
    assert(!reader.bind(target, verify, log));
#else
    assert(!reader.bind(target, verify, log));
    assert(!reader.get(&dest, valid));
#endif
    assert(lines > 0);
}
