#pragma once

#define DIGIMON_LAYOUT_TARGETS &Layout::FitMode, &Layout::UpdateBones, &Layout::BuildBones, \
    &Layout::BuildAnimated, &Layout::PanelOffset, &Layout::PanelOffsets

// The game has three sets of interface positions: 16:9, 16:10 and 21:9. The 21:9 set moves each
// corner group out by 0.32 from its 16:9 place. The fix always uses that set on wide screens and
// changes the 0.32 to whatever the chosen width needs.
namespace Layout
{
    static Target FitMode{ "Interface shape choice",
        "4C 8B DC 53 48 81 EC 80 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 44 24 50" };
    static Target UpdateBones{ "Model bone update",
        "40 53 48 81 EC 60 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 B0 00 00 00" };
    static Target BuildBones{ "Bone position builder",
        "48 8B C4 55 56 41 56 48 81 EC 70 03 00 00 41 0F 10 40 10" };
    static Target BuildAnimated{ "Animated bone position builder",
        "48 8B C4 48 89 68 18 56 48 81 EC A0 00 00 00" };
    static Target PanelOffset{ "Battle panel position",
        "48 89 5C 24 08 57 48 83 EC 50 48 8B 05 ? ? ? ? 41 0F B6 D8" };
    static Target PanelOffsets{ "Battle panel positions after a resize",
        "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B B1 E8 00 00 00" };

    static constexpr float stockShift = .32f;
    static constexpr int wideMode = 2;
    static const int* mode;

    struct Group
    {
        const char* model;
        enum { Menu, Hud, Waiting, Picture } kind;
        std::atomic<int> logged;
    };
    static Group groups[] = {
        { "ui_hud_pos", Group::Hud }, { "ui_fld_fldlog_pos", Group::Hud }, { "ui_fld_status_base", Group::Hud },
        { "ui_fld_analyze_base", Group::Hud }, { "ui_btl_change_list_pos", Group::Hud },
        { "ui_btl_evolution_list_pos", Group::Hud }, { "ui_btl_item_list_pos", Group::Hud },
        { "ui_btl_reserve_list_pos", Group::Hud }, { "ui_btl_skill_list_pos01", Group::Hud },
        { "ui_btl_skill_list_pos02", Group::Hud }, { "ui_btl_tcursor_info_kh", Group::Hud },
        { "ui_btl_tcursor_kh", Group::Hud },
        { "ui_cmn_front_pos", Group::Menu }, { "ui_msg_backlog", Group::Menu },
        { "ui_msg_backlog_kh", Group::Menu },
        { "ui_msg_homeostasis_pos", Group::Menu }, { "ui_msg_narration", Group::Menu },
        { "ui_msg_npc", Group::Menu },
        { "ui_msg_text_npc", Group::Menu }, { "ui_msg_subtitle", Group::Menu },
        // The ID cards wait outside a 21:9 picture until their character is picked.
        { "ui_title_charaselect_l", Group::Waiting }, { "ui_title_charaselect_r", Group::Waiting },
        // These show a copy of the whole scene on a panel made for 21:9.
        { "ui_digivice_help_tutorial", Group::Picture }, { "ui_digivice_option_lightset", Group::Picture },
        { "ui_event_screen", Group::Picture }
    };

    // Where each of those models currently sits in memory.
    struct Loaded
    {
        std::atomic<const void*> data;
        std::atomic<Group*> group;
    };
    static Loaded loaded[64];
    static SRWLOCK loadLock = SRWLOCK_INIT;

    static void Remember(const void* data, const char* model)
    {
        Group* group = nullptr;
        for (auto& known : groups)
        {
            if (!_stricmp(model, known.model)) { group = &known; }
        }
        AcquireSRWLockExclusive(&loadLock);
        Loaded* empty = nullptr;
        for (auto& entry : loaded)
        {
            if (entry.data == data)
            {
                entry.group = group;
                ReleaseSRWLockExclusive(&loadLock);
                return;
            }
            if (!empty && !entry.group) { empty = &entry; }
        }
        if (group && empty)
        {
            empty->data = data;
            empty->group = group;
        }
        ReleaseSRWLockExclusive(&loadLock);
        if (group && !empty)
        {
            Log("No room to track %s. It keeps the game's 21:9 position.", model);
            return;
        }
    }

    static Group* Find(const void* data)
    {
        if (!data) { return nullptr; }
        for (auto& entry : loaded)
        {
            if (entry.data == data) { return entry.group; }
        }
        return nullptr;
    }

    static uint64_t (*fitMode)(BYTE*);
    static uint64_t ChooseShape(BYTE* manager)
    {
        const uint64_t result = fitMode(manager);
        int& chosen = *reinterpret_cast<int*>(manager + 0xE8);
        const int stock = chosen;
        mode = &chosen;
        ReadSize();
        if (ScreenAspect() > 1.79f && result & 1) { chosen = wideMode; }
        static int last = -1;
        if (last != (stock << 4 | chosen))
        {
            last = stock << 4 | chosen;
            const char* names[] = { "16:9", "16:10", "21:9" };
            Log("The game chose its %s interface positions at %dx%d. Using %s.",
                stock >= 0 && stock < 3 ? names[stock] : "unknown", clientWidth.load(), clientHeight.load(),
                chosen >= 0 && chosen < 3 ? names[chosen] : "the same");
        }
        return result;
    }

    struct Current
    {
        Group* group;
        const BYTE* skeleton;
    };
    static thread_local Current current;

    static void (*updateBones)(BYTE*);
    static void Update(BYTE* model)
    {
        const Current outer = current;
        current = {};
        if (mode && *mode == wideMode)
        {
            current.group = Find(*reinterpret_cast<void**>(model + 0x120));
            current.skeleton = *reinterpret_cast<BYTE**>(model + 0xD0);
        }
        updateBones(model);
        current = outer;
    }

    struct Bone
    {
        float rotation[4], position[4], scale[4];
    };
    static_assert(sizeof(Bone) == 0x30, "Unexpected bone size");

    static constexpr int most = 256;

    // Returns the pose to draw: the game's own, or a copy with its corner groups moved. The pose can
    // be the file's own data, so it is never changed in place.
    static const Bone* Move(const Bone* pose, Bone* moved)
    {
        const BYTE* skeleton = current.skeleton;
        if (!current.group || !skeleton || !pose) { return pose; }
        const int count = *reinterpret_cast<const uint16_t*>(skeleton + 0x10);
        if (!count || count > most)
        {
            if (current.group->logged.exchange(-1) != -1)
                Log("%s: unexpected bone count %d. Keeping original positions.", current.group->model, count);
            return pose;
        }
        const auto bind = reinterpret_cast<const Bone*>(skeleton + 0x18 +
            *reinterpret_cast<const uint32_t*>(skeleton + 0x18));
        const auto kind = current.group->kind;
        const float extra = ExtraWidth(kind == Group::Hud);
        // Cards wait at 2. Past 1, stretch their path so they wait beyond the edge of this screen.
        const float stretch = std::max(1.f, ScreenAspect() * .54f - .5f);
        if (kind == Group::Picture)
        {
            static constexpr float half = 1.284f;
            const float scale = ScreenAspect() * .54f / half;
            const int bone = _stricmp(current.group->model, "ui_event_screen") ? 2 : 1;
            if (scale <= 1 || count <= bone) { return pose; }
            memcpy(moved, pose, sizeof(Bone) * count);
            for (int i = count; i % 4; ++i) { moved[i] = moved[0]; }
            moved[bone].scale[0] *= scale;
            const int key = int(scale * 1000);
            if (current.group->logged.exchange(key) != key)
            {
                Log("%s: picture of the scene widened by %.3f to match the window.", current.group->model, scale);
            }
            return moved;
        }
        memcpy(moved, pose, sizeof(Bone) * count);
        for (int i = count; i % 4; ++i) { moved[i] = moved[0]; }
        int changed = 0;
        float from = 0, to = 0;
        for (int i = 0; i < count; ++i)
        {
            if (kind == Group::Waiting)
            {
                const float x = pose[i].position[0], past = std::fabs(x) - 1;
                if (past <= 0) { continue; }
                moved[i].position[0] = std::copysign(1 + past * stretch, x);
                if (!changed++)
                {
                    from = x;
                    to = moved[i].position[0];
                }
                continue;
            }
            // The game's own slide-in animations move a group by less than 0.18.
            const float shift = pose[i].position[0] - bind[i].position[0];
            if (std::fabs(shift) < .22f || std::fabs(shift) > .6f) { continue; }
            moved[i].position[0] += shift > 0 ? extra - stockShift : stockShift - extra;
            if (!changed++)
            {
                from = pose[i].position[0];
                to = moved[i].position[0];
            }
        }
        if (!changed) { return pose; }
        const int key = int((kind == Group::Waiting ? stretch : extra) * 1000) + 1;
        if (current.group->logged.exchange(key) != key)
        {
            static constexpr const char* widths[] = { "menu", "HUD", "window" };
            Log("%s: %d of %d parts moved, the first from %.3f to %.3f, for the %s width.",
                current.group->model, changed, count, from, to, widths[kind]);
        }
        return moved;
    }

    static void (*buildBones)(void*, const Bone*, const void*, const void*, int);
    static void Build(void* out, const Bone* pose, const void* world, const void* parents, int count)
    {
        alignas(16) Bone moved[most + 3];
        buildBones(out, Move(pose, moved), world, parents, count);
    }

    static void (*buildAnimated)(void*, const Bone*, const void*, const void*, int, void*, int, void*, size_t);
    static void BuildMoving(void* spare, const Bone* pose, const void* world, const void* parents, int count,
        void* out, int bones, void* scratch, size_t size)
    {
        alignas(16) Bone moved[most + 3];
        buildAnimated(spare, Move(pose, moved), world, parents, count, out, bones, scratch, size);
    }

    // The 3D battle panels are placed in doubled pixels from the centre instead, for a window 900
    // high. These are the game's 16:10, 16:9 and 21:9 numbers for each panel.
    static constexpr float panels[][3] = {
        { 1216.18f, 1266.16f, 1799.28f }, { -954.62f, -1004.60f, -1537.32f }, { 1373.02f, 1423.f, 1956.12f },
        { 533.12f, 0, 533.12f } // the big ring, in the middle at 16:9
    };
    static constexpr float panelShift = 533.12f;
    static BYTE* panelManager;

    static void (*panelOffset)(BYTE*, BYTE*, char);
    static void PlacePanel(BYTE* manager, BYTE* panel, char scale)
    {
        BYTE* camera = *reinterpret_cast<BYTE**>(panel + 8);
        float& offset = *reinterpret_cast<float*>(camera + 0x5E8);
        const float before = offset;
        panelOffset(manager, panel, scale);
        panelManager = manager;
        ReadSize();
        if (!mode || *mode != wideMode) { return; }
        const float x = *reinterpret_cast<float*>(panel + 0x1C);
        for (const auto& known : panels)
        {
            if (std::fabs(x - known[0]) > .5f && std::fabs(x - known[2]) > .5f &&
                (!known[1] || std::fabs(x - known[1]) > .5f))
            {
                continue;
            }
            // The game's own 21:9 places follow the edge, so keep going at the same rate.
            const float shift = panelShift * ExtraWidth(true) / stockShift;
            const float stock = offset;
            offset = (known[1] + std::copysign(shift, known[1])) * clientHeight / 900.f;
            if (offset != before)
            {
                Log("Battle panel %.0f moved from %.0f to %.0f at %dx%d.", known[1], stock, offset,
                    clientWidth.load(), clientHeight.load());
            }
            return;
        }
        // The game spreads the rest apart after a resize, but not when it first shows them. Keep the first place.
        panelOffset(manager, panel, 0);
        if (offset != before)
        {
            Log("Battle panel %.0f left at %.0f at %dx%d.", x, offset, clientWidth.load(), clientHeight.load());
        }
    }

    static void (*panelOffsets)(BYTE*);
    static void Refresh()
    {
        if (panelManager && panelOffsets) { panelOffsets(panelManager); }
    }

    static bool Install()
    {
        const bool shape = InstallFeature("HUD and menu width", {
            Require("Game files", Files::Ready()), Detour(FitMode, &ChooseShape, &fitMode),
            Detour(UpdateBones, &Update, &updateBones), Detour(BuildBones, &Build, &buildBones),
            Detour(BuildAnimated, &BuildMoving, &buildAnimated) });
        if (shape && InstallFeature("Battle panel width", {
            Require(PanelOffsets), Detour(PanelOffset, &PlacePanel, &panelOffset) }))
        {
            panelOffsets = reinterpret_cast<void (*)(BYTE*)>(PanelOffsets.at);
        }
        return shape;
    }
}
