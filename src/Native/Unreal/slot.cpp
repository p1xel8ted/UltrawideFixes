#include "UMG_classes.hpp"
#include "Layout.h"

extern "C" void* UnrealPanelSlot(void* widget) {
    auto* owner = static_cast<SDK::UWidget*>(widget);
    if (!owner || owner->IsDefaultObject()) return nullptr;
    auto* slot = owner->Slot;
    return slot && slot->Content == owner ? slot : nullptr;
}
