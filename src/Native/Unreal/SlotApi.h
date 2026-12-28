#pragma once

// Include the build output UnrealSlot.h. No SDK types cross this boundary.
namespace UnrealSlot {
#ifdef UNREAL_SLOT_READY
namespace detail {
    extern "C" void* UnrealPanelSlot(void* widget);
}
#endif

class Reader {
    bool enabled = false;
public:
    // Call after FindTargets and LogTargets, before installing the widget hook.
    template<class Target, class Verify, class Log>
    bool bind(const Target& hook, Verify verify, Log log) {
        enabled = false;
#ifdef UNREAL_SLOT_READY
        if (hook.matches != 1 || !hook.at || hook.inData)
            log("UMG slot disabled, widget code target missing or ambiguous");
        else if (!verify(hook.at, UNREAL_SLOT_MODULE, UNREAL_SLOT_SHA256))
            log("UMG slot disabled, loaded build or hook destination rejected");
        else {
            enabled = true;
            log("UMG slot enabled, build and widget hook verified");
        }
#else
        log("UMG slot disabled, " UNREAL_SLOT_REASON);
#endif
        return enabled;
    }

    // The hook supplies a live UWidget on the game thread. Never cache its slot.
    template<class IsLiveWidget>
    void* get(void* widget, IsLiveWidget valid) const {
#ifdef UNREAL_SLOT_READY
        if (enabled && widget && valid(widget))
            return detail::UnrealPanelSlot(widget);
#endif
        return nullptr;
    }
};
}
