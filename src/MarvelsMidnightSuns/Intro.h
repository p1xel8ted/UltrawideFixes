#pragma once

// The object list: how many there are, and the table of blocks that hold them.
static Target objects = { "object list", "8B 40 0C 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 48 98 C1 F9 10 48 63 C9 48 8D 14 40 48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1 EB ? 48 8B C7 8B 40 08 C1 E8 1D A8 01 0F 85 ? ? ? ? 49 8B 8A 30 01 00 00 48 8D 44 24 60 33 D2 48 89 44 24 20 45 33 C9" };

typedef void (*NativeFn)(BYTE* object, BYTE* script, bool* result);
static NativeFn skipAsked, legalAccepted;

// The start-up and title screens both ask the game whether to skip the logos.
// Anyone who still has documents to accept gets the normal start-up, because skipping leaves them out.
static void SkipAsked(BYTE* object, BYTE* script, bool* result)
{
    BYTE*& position = At<BYTE*>(script, 0x20);
    BYTE* const before = position;
    skipAsked(object, script, result);
    settings.Read();
    bool accepted = false;
    if (!*result && settings.skip)
    {
        BYTE* const after = position;
        position = before;
        legalAccepted(object, script, &accepted);
        position = after;
        *result = accepted;
    }
    Log("The game asked whether to skip its logos and notices: %s.", *result ? "yes" :
        !settings.skip ? "no, SkipIntro is off" : "no, there are legal documents to accept first");
}

static BYTE *askFunction, *legalFunction;

struct ObjectList
{
    int* count = nullptr;
    BYTE*** blocks = nullptr;

    bool Init()
    {
        if (!count) count = reinterpret_cast<int*>(AddressIn(objects, 5, 4));
        if (!blocks) blocks = reinterpret_cast<BYTE***>(AddressIn(objects, 39, 8));
        return names && count && blocks;
    }

    BYTE* Get(int index) const
    {
        BYTE* block = (*blocks)[index >> 16];
        return block ? At<BYTE*>(block, (index & 65535) * 24) : nullptr;
    }
};

// The game adds these a few seconds after its object list, so this is tried again until they are there.
static bool FindSkip()
{
    static ObjectList list;
    if (!list.Init() || !*list.blocks) return false;
    static int next;
    __try
    {
        for (const int end = *list.count; next < end && !(askFunction && legalFunction); ++next)
        {
            BYTE* object = list.Get(next);
            if (!object || !Named(ClassOf(object), "Function") || !Named(At<BYTE*>(object, 0x20), "CodaShellGameRuleset")) continue;
            if (Named(object, "IsSkippingBootFlow")) askFunction = object;
            else if (Named(object, "HasAcceptedLegalDocs")) legalFunction = object;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {}     // still being added, carry on from here next time
    return askFunction && legalFunction;
}

// Blueprint code reaches the game's own functions through a pointer kept with each one.
static bool InstallSkip(const char* name)
{
    skipAsked = At<NativeFn>(askFunction, 0xD8);
    legalAccepted = At<NativeFn>(legalFunction, 0xD8);
    for (const NativeFn at : { skipAsked, legalAccepted })
    {
        const ULONG_PTR offset = reinterpret_cast<ULONG_PTR>(at) - reinterpret_cast<ULONG_PTR>(g_base);
        if (offset < g_imageSize) continue;
        Log("%s: off, the game's check does not point into its own code.", name);
        return false;
    }
    InterlockedExchangePointer(&At<void*>(askFunction, 0xD8), reinterpret_cast<void*>(&SkipAsked));
    Log("%s: installed, the game's checks are at +0x%llX and +0x%llX.", name,
        (unsigned long long)(reinterpret_cast<BYTE*>(skipAsked) - g_base), (unsigned long long)(reinterpret_cast<BYTE*>(legalAccepted) - g_base));
    return true;
}
