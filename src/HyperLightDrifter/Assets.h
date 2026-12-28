#pragma once

// YYC embeds asset indices in instructions. Match them to this install's
// data.win before changing a sprite draw or redirecting a startup room.
struct Assets
{
    int inventory = -1, save = -1, logo = -1, title = -1;
    int credits = -1, message = -1;
    int hallucination = -1, distortion = -1;
    int portraits[5] = { -1, -1, -1, -1, -1 };
    int workshops[4] = { -1, -1, -1, -1 };

    bool IsPortrait(int sprite) const
    {
        if (sprite >= 0)
            for (int portrait : portraits)
                if (sprite == portrait) return true;
        return false;
    }
};

static Assets ReadAssets(const wchar_t* exe)
{
    wchar_t path[MAX_PATH];
    auto leaf = wcsrchr(exe, L'\\');
    if (!leaf || _snwprintf_s(path, _countof(path), _TRUNCATE, L"%.*sdata.win", int(leaf - exe + 1), exe) < 0)
        return {};
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER length{};
    GetFileSizeEx(file, &length);
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    CloseHandle(file);
    if (!mapping) return {};
    auto data = (const BYTE*)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(mapping);
    if (!data) return {};
    auto parse = [&]() -> Assets
    {
        auto word = [&](size_t offset)
        {
            uint32_t n;
            memcpy(&n, data + offset, sizeof(n));
            return size_t(n);
        };
        size_t size = length.QuadPart;
        if (size < 8 || memcmp(data, "FORM", 4) || word(4) + 8 != size) return {};
        Assets ids;
        for (size_t pos = 8; pos < size; )
        {
            if (pos + 8 > size) return {};
            bool rooms = !memcmp(data + pos, "ROOM", 4);
            bool sprites = !memcmp(data + pos, "SPRT", 4);
            size_t start = pos + 8;
            pos = start + word(start - 4);
            if (pos > size) return {};
            if (!rooms && !sprites) continue;
            if (start + 4 > pos) return {};
            size_t count = word(start);
            size_t records = start + 4 + count * 4;
            if (records > pos || count > INT_MAX) return {};
            for (size_t i = 0; i < count; ++i)
            {
                size_t record = word(start + 4 + i * 4);
                if (record < records || record + (rooms ? 4 : 56) > pos) return {};
                size_t name = word(record);
                auto matches = [&](const char* text)
                {
                    size_t bytes = strlen(text) + 1;
                    return name + bytes <= size && !memcmp(data + name, text, bytes);
                };
                int* target = nullptr;
                if (rooms && matches("rm_HeartMachine")) target = &ids.logo;
                if (rooms && matches("rm_title")) target = &ids.title;
                if (rooms && matches("rm_Credits")) target = &ids.credits;
                if (rooms && matches("rm_C_Ven_Apoth")) target = &ids.workshops[0];
                if (rooms && matches("rm_C_Ven_Gun")) target = &ids.workshops[1];
                if (rooms && matches("rm_C_Ven_SDojo")) target = &ids.workshops[2];
                if (rooms && matches("rm_C_Ven_Spec")) target = &ids.workshops[3];
                if (sprites && matches("spr_MEN_QuitBG") && word(record + 4) == 480 && word(record + 8) == 72 &&
                    !word(record + 48) && !word(record + 52)) target = &ids.message;
                if (sprites && matches("spr_SaveIcon") && word(record + 4) == 31 && word(record + 8) == 31 &&
                    !word(record + 48) && !word(record + 52)) target = &ids.save;
                if (sprites && word(record + 4) == 256 && word(record + 8) == 270 &&
                    !word(record + 48) && !word(record + 52))
                {
                    static const char* const names[] = { "spr_InvVendorDash", "spr_InvVendorHealth",
                        "spr_InvVendorSpecial", "spr_InvVendorSword", "spr_InvVendorWeapon" };
                    static_assert(_countof(names) == _countof(ids.portraits));
                    for (int j = 0; j < _countof(names); ++j)
                        if (matches(names[j])) target = &ids.portraits[j];
                }
                if (sprites && word(record + 4) == 480 && word(record + 8) == 270 &&
                    !word(record + 48) && !word(record + 52))
                {
                    if (matches("spr_InvBG")) target = &ids.inventory;
                    if (matches("spr_HalBG")) target = &ids.hallucination;
                    if (matches("distortionbase")) target = &ids.distortion;
                }
                if (!target) continue;
                if (*target != -1) return {};
                *target = int(i);
            }
        }
        return ids;
    };
    auto result = parse();
    UnmapViewOfFile(data);
    return result;
}
