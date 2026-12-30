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
    assert(!m.save(m.fields[1], "16:0") && m.error);
    assert(!m.save(m.fields[2], "nan") && !m.save(m.fields[2], "2.1"));
    assert(!m.save(m.fields[3], "A|B"));
    assert(!strcmp(m.fields[4].value, "30") && !m.save(m.fields[4], "29") && !m.save(m.fields[4], "1001"));
    assert(m.save(m.fields[4], "1000") && m.save(m.fields[4], "30"));
    assert(m.save(m.fields[1], "21.5:9") && m.save(m.fields[2], "1.25") && !m.restart);
    assert(m.save(m.fields[0], "0") && m.restart);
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
    printf("Native settings passed (%zu-bit) - %zu controls, F5\n", sizeof(void*) * 8, shipped.fields.size());
}
