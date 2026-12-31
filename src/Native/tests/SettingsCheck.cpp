// Only write in the isolated build directory. Check the exact defaults compiled into this ASI.
#include "../Config/Settings.h"
#include <cassert>
#include <cstdio>

namespace NativeConfig
{
    #include <GameSettings.inc>
}

int main()
{
    using namespace NativeConfig;
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    const wchar_t* path = L".\\settings-test.ini";
    assert(WritePrivateProfileStringW(L"Internal", L"Test", L"99", path));
    Model shipped(path, Settings);
    for (auto& field : shipped.fields)
    {
        assert(*field.spec.hint && *field.spec.label);
        assert(valid(field.spec, field.spec.fallback));
        assert(!strcmp(field.value, !_stricmp(field.spec.key, "LobbyFPS") ? "30" : field.spec.fallback));
    }
    const Setting sample[] = {
        {"Panel", "Toggle", "Toggle", "1", Kind::Boolean, 0, 1, "", false, ""},
        {"Panel", "Width", "Width", "Auto", Kind::Aspect, 0, 1, "Auto|16:9", true, ""},
        {"Panel", "Scale", "Scale", "1.00", Kind::Decimal, .5f, 2, "", true, ""},
        {"Panel", "Mode", "Mode", "A", Kind::Choice, 0, 1, "A|B", true, ""},
        {"Panel", "LobbyFPS", "Lobby", "Unlimited", Kind::Text, 0, 1, "", true, ""},
        {}
    };
    Model m(path, sample);
    assert(m.fields[1].offers("16:9", {1280, 800}) && m.fields[3].offers("B", {}));
    const Setting widths[] = {
        {"Display", "HUDAspect", "HUD width", "16:9", Kind::Width, 0, 1, "Auto|16:9|21:9|32:9", true, ""},
        {}
    };
    Model layout(path, widths);
    auto& hud = layout.fields[0];
    auto available = [&](LONG w, LONG h) {
        std::string result;
        for (auto& option : hud.choices)
            if (hud.offers(option.c_str(), {w, h})) result += (result.empty() ? "" : "|") + option;
        return result;
    };
    assert(available(0, 0) == "Auto");
    assert(available(1280, 800) == "Auto");
    assert(available(1920, 1080) == "Auto|16:9");
    assert(available(2520, 1080) == "Auto|16:9|21:9");
    assert(available(3440, 1440) == "Auto|16:9|21:9");
    assert(available(3840, 1080) == "Auto|16:9|21:9|32:9");
    assert(layout.save(hud, "32:9") && !layout.save(hud, "48:9"));
    assert(!hud.offers(hud.value, {3839, 1080}));
    layout.refresh(true);
    assert(!strcmp(hud.value, "32:9") && hud.offers(hud.value, {3200, 600}));
    layout.reset();
    assert(!strcmp(hud.value, "16:9"));
    assert(!m.save(m.fields[1], "16:0") && m.error);
    assert(!m.save(m.fields[2], "nan") && !m.save(m.fields[2], "2.1"));
    assert(!m.save(m.fields[3], "A|B"));
    assert(!strcmp(m.fields[4].value, "30") && !m.save(m.fields[4], "29") && !m.save(m.fields[4], "1001"));
    assert(m.save(m.fields[4], "1000") && m.save(m.fields[4], "30"));
    assert(m.save(m.fields[1], "21.5:9") && m.save(m.fields[2], "1.25") && !m.restart());
    assert(m.save(m.fields[0], "0") && m.restart());
    assert(m.save(m.fields[0], "1") && !m.restart());
    assert(m.save(m.fields[0], "0") && m.restart());
    Model reopened(path, sample);
    assert(!strcmp(reopened.fields[1].value, "21.5:9") && !strcmp(reopened.fields[0].value, "0"));
    assert(WritePrivateProfileStringW(L"Panel", L"Width", L"16:9", path));
    reopened.refresh();
    assert(!strcmp(reopened.fields[1].value, "16:9"));
    assert(SetFileAttributesW(path, FILE_ATTRIBUTE_READONLY));
    assert(!reopened.save(reopened.fields[0], "1") && reopened.error && !strcmp(reopened.fields[0].value, "0"));
    assert(SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL));
    reopened.reset();
    assert(!strcmp(reopened.fields[4].value, "Unlimited"));
    assert(!reopened.error && !strcmp(reopened.fields[0].value, "1") && !strcmp(reopened.fields[1].value, "Auto"));
    assert(GetPrivateProfileIntW(L"Internal", L"Test", 0, path) == 99);
    assert(reopened.restart()); // Reset differs from the non-default startup value.
    m.refresh(true);
    assert(!m.restart());
    const Setting linked[] = {
        {"Test", "Motion", "Smooth motion", "0", Kind::Boolean, 0, 1, "", true, ""},
        {"Test", "BattleFPS", "Frame limit", "Unlimited", Kind::Text, 0, 1, "", true, "", "", 0},
        {"Test", "A", "First", "1", Kind::Boolean, 0, 1, "", false, ""},
        {"Test", "B", "Second", "1", Kind::Boolean, 0, 1, "", false, ""},
        {}
    };
    assert(WritePrivateProfileStringW(L"Test", L"TrainingFPS", L"120", path));
    Model startup(path, linked);
    auto panel = startup;
    auto& fields = panel.fields;
    assert(panel.blockedBy(fields[1]) == &linked[0] && !strcmp(fields[1].value, "120"));
    assert(panel.save(fields[0], "1") && !panel.blockedBy(fields[1]));
    assert(!panel.save(fields[1], "60") && !panel.save(fields[1], "501") && !panel.save(fields[1], "0120"));
    assert(panel.save(fields[1], "61") && panel.save(fields[1], "500") && !panel.restart());
    assert(panel.save(fields[2], "0") && panel.save(fields[3], "0"));
    auto again = startup;
    again.refresh(true);
    assert(again.restart() && again.save(again.fields[2], "1") && again.restart());
    again.reset();
    assert(!again.restart() && again.blockedBy(again.fields[1]));
    printf("Native settings passed (%zu-bit) - %zu controls, F5\n", sizeof(void*) * 8, shipped.fields.size());
}
