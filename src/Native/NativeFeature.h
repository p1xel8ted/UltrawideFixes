// Included by NativeFix.h. Build one list per independent feature at startup.
// Require covers data and state producers. For another backend pass a persistent
// context to NativeChange{ name, ready, context, apply, undo }. Callbacks must
// not throw. A failed apply must leave no change of its own.
#pragma once
#include <initializer_list>

struct NativeChange
{
    const char* name;
    bool ready;
    void* context;
    bool (*apply)(void*);
    bool (*undo)(void*);
    void* detour;
    void** original;
};

static NativeChange Require(const char* name, bool ready)
{
    return { name, ready };
}

static inline NativeChange Require(const Target& target)
{
    return Require(target.name, Found(target));
}

template <typename Fn>
static NativeChange Detour(const Target& target, Fn hook, Fn* original)
{
    return { target.name, Found(target) && !target.inData && hook && original,
        target.at, nullptr, nullptr, (void*)hook, (void**)original };
}

// MH_RemoveHook disables an enabled hook before freeing the trampoline.
// Only call it for a successful creation owned by this transaction.
static bool RemoveNativeHook(const NativeChange& change)
{
    MH_STATUS status = MH_RemoveHook(change.context);
    Log("Remove \"%s\": %s", change.name, MH_StatusToString(status));
    if (status != MH_OK) return false;
    *change.original = nullptr;
    return true;
}

static bool InstallFeature(const char* feature, std::initializer_list<NativeChange> steps)
{
    bool ready = steps.size() != 0;
    for (const auto& step : steps)
    {
        if (!step.ready || (step.apply == nullptr) != (step.undo == nullptr) ||
            (step.detour && (!step.original || !step.context || step.apply)))
        {
            Log("%s skipped: \"%s\" unavailable or missing callback", feature, step.name);
            ready = false;
        }
    }
    if (!ready) return false;

    for (auto step = steps.begin(); step != steps.end(); ++step)
    {
        bool clean = true;
        if (step->detour)
        {
            MH_STATUS status = MH_CreateHook(step->context, step->detour, step->original);
            Log("%s: create \"%s\" at +0x%llX: %s", feature, step->name,
                (unsigned long long)((BYTE*)step->context - g_base), MH_StatusToString(status));
            if (status == MH_OK)
            {
                status = MH_EnableHook(step->context);
                Log("%s: enable \"%s\": %s", feature, step->name, MH_StatusToString(status));
                if (status == MH_OK) continue;
                clean = RemoveNativeHook(*step);
            }
        }
        else
        {
            if (!step->apply) continue;
            bool ok = step->apply(step->context);
            Log("%s: install \"%s\": %s", feature, step->name, ok ? "ok" : "failed");
            if (ok) continue;
        }

        while (step != steps.begin())
        {
            --step;
            if (!step->detour && !step->undo) continue;
            bool ok = step->detour ? RemoveNativeHook(*step) : step->undo(step->context);
            Log("%s: rollback \"%s\": %s", feature, step->name, ok ? "ok" : "failed");
            if (!ok) clean = false;
        }
        Log("%s: %s", feature, clean ? "installation failed, changes reverted" :
            "rollback incomplete, changes may still be active");
        return false;
    }
    Log("%s: installed", feature);
    return true;
}

template <typename Fn>
static bool Hook(const Target& target, Fn hook, Fn* original)
{
    return InstallFeature(target.name, { Detour(target, hook, original) });
}
