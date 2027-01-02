#include "../dllmain.cpp"
#include <cassert>

static LONG wait;
static int sync;
static void Rate(int value, char) { wait = sync = value; }

static void Lookup(Target target, int first, int second)
{
    BYTE image[512]{};
    g_base = image;
    g_imageSize = sizeof(image);
    Target callee = Effects::Parameter;
    NativePattern callerPattern, lookupPattern;
    assert(!ParsePattern(target, callerPattern) && !ParsePattern(callee, lookupPattern));
    memcpy(image + 256, lookupPattern.bytes, lookupPattern.length);
    CountMatches(callee, image, image + sizeof(image));
    for (int start : { 8, 128 })
    {
        memset(image, 0, 256);
        memcpy(image + start, callerPattern.bytes, callerPattern.length);
        for (int offset : { first, second })
        {
            int delta = 256 - (start + offset + 4);
            memcpy(image + start + offset, &delta, 4);
        }
        for (int redirect : { 0, first, second })
        {
            if (redirect) ++image[start + redirect];
            Target candidate = target;
            CountMatches(candidate, image, image + sizeof(image));
            assert(Found(candidate));
            assert(CallsTarget(candidate, first, callee) == (redirect != first));
            assert(CallsTarget(candidate, second, callee) == (redirect != second));
            if (redirect) --image[start + redirect];
        }
    }
}

int main()
{
    float ratio = 0;
    assert(ParseAspect(L"20:9", ratio) && ratio == 20.f / 9);
    assert(ParseAspect(L"2.39:1", ratio) && ratio == 2.39f);
    for (auto bad : { L"NaN:1", L"21:0", L"1:2:3", L"3", L"-1:1" })
        assert(!ParseAspect(bad, ratio) && ratio == 2.39f);
    clientWidth = 3200;
    clientHeight = 600;
    assert(ParseAspect(L"Auto", ratio) && EffectiveAspect(ratio) == ScreenAspect());
    assert(EffectiveAspect(8) == ScreenAspect());
    for (int percent : { 50, 200 })
    {
        Camera::FieldAngle saved;
        float angle = 45.f / Camera::degrees;
        fov = percent;
        for (int i = 0; i < 100; ++i)
        {
            saved.Restore(&angle, angle);
            float next = Camera::Scaled(angle);
            saved = { &angle, angle, next };
            angle = next;
            assert(std::fabs(angle * Camera::degrees - 45.f * percent / 100) < .001f);
        }
        angle = 1.1f;
        saved.Restore(&angle, angle);
        assert(angle == 1.1f);
    }
    Display::waitRate = &wait;
    Display::frameLimit = Rate;
    limit = 0;
    Display::SetLimit(60, 0);
    assert(wait == 0 && sync > 0);
    limit = -1;
    Display::ApplyLimit(Display::gameLimit);
    assert(wait == 60 && sync == 60);
    limit = 120;
    Display::SetLimit(30, 1);
    assert(wait == 30 && sync == 30);
    Display::SetLimit(60, 0);
    assert(wait == 120 && sync == 120);
    alignas(8) BYTE data[512]{};
    *reinterpret_cast<uint16_t*>(data + 4) = 1;
    *reinterpret_cast<uint64_t*>(data + 0x48) = 128;
    auto& mesh = *reinterpret_cast<Files::Mesh*>(data + 128);
    mesh.vertices = 256;
    mesh.stride = 12;
    mesh.vertexCount = 1;
    mesh.attributes = 320;
    data[320] = 1;
    mesh.centre[1] = 3;
    Files::EditModel(data, sizeof(data), "ui_msg_letterbox");
    assert(*reinterpret_cast<float*>(data + 260) == 0);
    mesh.attributeCount = 1;
    Files::EditModel(data, sizeof(data), "ui_msg_letterbox");
    assert(*reinterpret_cast<float*>(data + 260) == 3);
    Lookup(Effects::Fringe, 39, 90);
    Lookup(Effects::Corners, 31, 82);
    Lookup(Effects::SceneCorners, 31, 82);
    puts("Digimon camera, aspect, timing, mesh and effect checks passed.");
}
