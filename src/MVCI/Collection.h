#pragma once

// The Collection pages use a 1920-unit canvas. Some pages contain another
// complete list, with its own background, scroll buttons and selection.
static bool PlaceCollection(BYTE* widget, float side, const char* page)
{
    static const char* const lists[] = { "WD_ChaList_C", "WD_Cha_VoiceList_C", "WD_OtherList_C",
        "WD_StoryList_C", "WD_DB_ChaList_C", "WD_DB_StoryList_C", "WD_DB_StItData_C" };
    const bool art = !strcmp(page, "WD_ArtTop_New_C");
    const bool needsBlur = strcmp(page, "WD_CollectionTop_C") != 0;
    const float scale = 1.f - 2.f * side;

    static MenuSetter restore{};
    bool complete = Found(SetSlotAnchors);
    BYTE* setter = SetSlotAnchors.at;
    if (!complete)
    {
        if (setter || SetSlotAnchors.matches || SetSlotAnchors.error) return false;
        setter = restore.ForRestore();
    }
    if (!setter || setter[31] != 0x48) return false;
    MenuCanvas root(widget);
    if (!root.count) return false;

    // Only the live tree supplies pointers. Match previous writes by slot and
    // child together, as removing a row changes the indices of later siblings.
    constexpr int limit = 64;
    using History = MenuInsetHistory<limit>;
    static History recent[32]{};
    static unsigned next;
    History* previous = nullptr;
    for (auto& entry : recent)
        if (entry.root == (uintptr_t)root.root) { previous = &entry; break; }
    if (!complete && !previous) return false;

    struct Change { BYTE* slot; float original, left, right; };
    Change changes[limit];
    int count = 0;
    bool blur = false, detail = false;
    BYTE* panels[1 + _countof(lists)] = { widget };
    int panelCount = 1;
    for (int p = 0; p < panelCount; ++p)
    {
        MenuCanvas canvas(panels[p]);
        bool background = false;
        for (int i = 0; i < canvas.count; ++i)
        {
            BYTE* slot = canvas.slots[i];
            BYTE* child = canvas.Child(slot);
            if (!child || count == limit) { complete = false; continue; }
            char type[128], name[128];
            ClassName(child, type, sizeof(type));
            ObjectName(child, name, sizeof(name));
            const float* size = (const float*)(slot + 0x38);
            const float* a = size + 4;
            bool isBlur = !strcmp(type, "BackgroundBlur");
            bool isDetail = art && !p && !strcmp(type, "WD_ArtDetail_C");
            bool nested = !p && NameIn(type, lists, _countof(lists));
            const bool tint = art && !p && !strcmp(name, "Image_BG");
            if (isBlur) { if (blur || p) complete = false; blur = true; }
            if (isDetail) { if (detail) complete = false; detail = true; }
            if (tint || (isBlur && !size[2]))
            {
                const float full[] = { 0, 0, 0, 0, 0, 0, 1, 1 };
                if (memcmp(size, full, sizeof(full))) complete = false;
                if (tint)
                {
                    if (background || strcmp(type, "Image")) complete = false;
                    background = true;
                }
                continue;
            }

            float original = isDetail ? .5f : 0, left = side, right = side;
            if (nested || isBlur || isDetail)
            {
                // Artwork is centred with a fractional offset just under one unit left.
                bool aligned = isDetail ? fabsf(size[0] + 960.f) <= 1.f : size[0] == 0;
                if (!aligned || size[1] || size[2] != 1920 || size[3] != 1080)
                    complete = false;
                if (nested)
                {
                    if (panelCount == _countof(panels)) complete = false;
                    else panels[panelCount++] = child;
                }
                // A stretched slot treats its original width as a right margin.
                left = isDetail ? scale * (-size[0] / 1920.f) : 0;
                right = 1.f + scale;
            }
            else if (!strcmp(name, "Image_ListBG"))
            {
                if (background || art || strcmp(type, "Image") || !(size[0] < 0 && size[0] > -150 &&
                    size[2] >= 800 && size[2] <= 900) || size[1] != -66 || size[3] != 1220) complete = false;
                background = true;
                // Extend the list shade to the left, keeping its right edge by the list.
                left = 0;
                right = side + (2 * size[2] + size[0]) * scale / 1920.f;
            }
            bool ours = false;
            if (previous) for (auto& old : previous->controls)
            {
                if (old.slot != (uintptr_t)slot) continue;
                ours = old.child == (uintptr_t)child && old.left == a[0] && old.right == a[2];
                old.slot = 0;
                break;
            }
            if (a[1] || a[3] || (!ours && (a[0] != original || a[2] != original)))
            {
                complete = false;
                continue;
            }
            changes[count++] = { slot, original, left, right };
        }
        if (!background) complete = false;
    }
    complete = complete && blur == needsBlur && detail == art;
    bool apply = complete && side > 0;
    if (!apply && !previous) return complete;
    if (apply && !restore.at) { restore.at = setter; memcpy(restore.entry, setter, sizeof(restore.entry)); }
    History current{};
    current.root = (uintptr_t)root.root;
    int used = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto& c = changes[i];
        float bounds[] = { apply ? c.left : c.original, 0, apply ? c.right : c.original, 0 };
        if (apply) current.controls[used++] = { (uintptr_t)c.slot, (uintptr_t)*(BYTE**)(c.slot + 0x30), c.left, c.right };
        if (memcmp(c.slot + 0x48, bounds, sizeof(bounds)))
            ((void (*)(BYTE*, const float*))setter)(c.slot, bounds);
    }
    // Keep detached controls for when the game adds them back after a resize.
    if (previous) for (const auto& old : previous->controls)
        if (old.slot && used < limit) current.controls[used++] = old;
    if (!previous) previous = &recent[next++ % _countof(recent)];
    *previous = current;
    return complete;
}
