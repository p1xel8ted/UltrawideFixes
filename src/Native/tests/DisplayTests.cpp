// Synthetic native draw/input hook. Build in a temporary directory with either
// x86 or x64 MSVC: cl /EHsc /W4 /WX /std:c++14 DisplayTests.cpp && .\DisplayTests.exe
#include <windows.h>
#include "../NativeDisplay.h"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <string>

using namespace NativeDisplay;

static std::string output;
static void Log(const char* format, ...)
{
    char line[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    output += line;
    output += '\n';
}

static void check(Point result, double x, double y)
{
    assert(result.valid() && std::abs(result.x - x) < 1e-8 && std::abs(result.y - y) < 1e-8);
}

// Pass current observations from the game. Keep its own per-widget choice of
// fitted vs spanning menus, including fighting-game intros and backgrounds.
// Only write valid results. Unknown observations stay empty each frame.
static Frame layout(Rect client, Rect viewport, Point mouse, Point ndc, bool spanMenu)
{
    Frame f{};
    f.client = client;
    if (!client.valid()) return f;
    f.viewport = viewport;
    f.hud = fitted(client, { 0, 0, 1920, 1080 });
    const Rect menuCanvas{ 10, 20, 1440, 1080 };
    f.menu = spanMenu ? Mapping{ menuCanvas, client } : fitted(client, menuCanvas);
    f.input = mouse;
    f.inputReference = f.menu.toReference(mouse);
    f.projected = project(viewport, ndc);
    // Only for a marker drawn by the fitted HUD parent. Offset and scale
    // are removed here once. Drawing directly in client pixels uses projected.
    const Point local = f.hud.toReference(f.projected, Outside::Allow);
    f.drawn = f.hud.toPixels(local);
    if (f.drawn.valid()) { f.markerBounds = { f.drawn.x - 5, f.drawn.y - 5, 10, 10 }; }
    return f;
}

static void resizeGeometry()
{
    const Rect canvas{0,0,1920,1080};
    // Expected pixel bounds from the exact 16:9 fractions, before any rounding.
    const struct { Rect client, bounds; } cases[] = {
        {{0,0,1919,1080}, {0,0.28125,1919,1079.4375}},
        {{0,0,1920,1080}, {0,0,1920,1080}},
        {{0,0,1921,1080}, {0.5,0,1920,1080}},
        {{0,0,1337,0}, {}},
        {{0,0,1337,777}, {0,12.46875,1337,752.0625}},
        {{31,17,720,1281}, {31,455,720,405}}
    };
    for (const auto& test : cases)
    {
        const Rect c = test.client;
        const Mapping fit = fitted(c, canvas);
        const Mapping span{canvas, c};
        if (c.height == 0)
        {
            for (const Mapping& m : {fit, span})
            {
                assert(!m.valid() && !m.toPixels({480,810}).valid());
                assert(!m.toReference({0,0}, Outside::Allow).valid());
            }
            std::puts("Zero height rejected for fit and span");
            continue;
        }
        auto verify = [](const Mapping& m, Rect bounds)
        {
            check(m.toPixels({0,0}), bounds.x, bounds.y);
            check(m.toPixels({1920,1080}), bounds.x + bounds.width, bounds.y + bounds.height);
            const Point p = m.toPixels({480,810});
            check(p, bounds.x + bounds.width / 4, bounds.y + bounds.height * 0.75);
            check(m.toReference(p), 480, 810);
        };
        verify(fit, test.bounds);
        verify(span, c);
        std::printf("Fit %.0fx%.0f at %.5f,%.5f, span and inverse passed\n",
            c.width, c.height, fit.pixels.x, fit.pixels.y);
    }
}

static void resizeMenu()
{
    // Same item on a 1440x1080 menu with reference origin (10,20).
    // Supply independent click positions so matching draw/input errors cannot cancel.
    const Point item{370, 290};
    const struct { Rect client; Point fittedClick, spanningClick; } cases[] = {
        {{0,0,2560,1080}, {920,270}, {640,270}},
        {{0,0,1200,1200}, {300,375}, {300,300}}
    };
    for (bool span : {false, true})
    {
        for (const auto& test : cases)
        {
            const Point click = span ? test.spanningClick : test.fittedClick;
            const Frame frame = layout(test.client, test.client, click, {}, span);
            check(frame.menu.toPixels(item), click.x, click.y);
            check(frame.inputReference, item.x, item.y);
        }
    }
    std::printf("Native menu resize passed (%zu-bit)\n", sizeof(void*) * 8);
}

static void geometry()
{
    const Rect canvas{ 0, 0, 1920, 1080 };
    const Rect clients[] = {
        { 0, 0, 1920, 1200 }, { 0, 0, 1920, 1080 }, { 0, 0, 2520, 1080 },
        { 0, 0, 5120, 1440 }, { 0, 0, 5760, 1080 }, { 0, 0, 2560, 1080 },
        { 0, 0, 5120, 2160 }, canvas
    };
    const Point offsets[] = { {0,60}, {0,0}, {300,0}, {1280,0}, {1920,0}, {320,0}, {640,0}, {0,0} };
    for (int repeat = 0; repeat < 20; ++repeat)
    {
        for (size_t i = 0; i < _countof(clients); ++i)
        {
            const Rect c = clients[i];
            const Mapping m = fitted(c, canvas);
            check(m.toPixels({0,0}), offsets[i].x, offsets[i].y);
            check(m.toPixels({1920,1080}), c.width - offsets[i].x, c.height - offsets[i].y);
            check(m.toReference(m.toPixels({123.5,810})), 123.5, 810);
            const Mapping fade{ canvas, c };
            check(fade.toPixels({1920,1080}), c.width, c.height);
        }
    }
    const Rect c{ 25, 50, 2560, 1080 };
    const Rect v{ 125, 100, 2360, 980 };
    const Frame f = layout(c, v, {585,50}, {-1,1}, false);
    check(f.projected, 125, 100);
    check(f.drawn, 125, 100);
    check(f.inputReference, 10, 20);
    check(f.menu.toPixels({730,560}), 1305, 590);
    check(f.hud.toReference(f.projected, Outside::Allow), -220, 50);
    assert(!f.menu.toReference({584,50}).valid());
    check(f.menu.toReference({584,2000}, Outside::Clamp), 10, 1100);
    check(layout(c, v, {25,50}, {1,-1}, true).inputReference, 10, 20);
    check(project(v, {1,-1}), 2485, 1080);
    const auto tall = fitted({0,0,1920,1200}, canvas);
    assert(!tall.toReference({100,59}).valid());
    check(tall.toReference({100,59}, Outside::Allow), 100, -1);
    for (Rect bad : { Rect{}, Rect{0,0,0,100}, Rect{0,0,2,-1}, Rect{0,0,INFINITY,1}, Rect{0,0,1,NAN} })
    {
        assert(!fitted(bad, canvas).valid() && !fitted(c, bad).valid());
        assert(!project(bad, {0,0}).valid());
        assert(!layout(bad, v, {0,0}, {0,0}, true).drawn.valid());
    }
    assert(!c.fit(NAN).valid() && !c.fit(0).valid());
    assert(!f.menu.toReference({}, Outside::Clamp).valid());
    assert(!layout(c, {}, {585,50}, {0,0}, false).drawn.valid());
}

static void mapBounds()
{
    // The map scrolls to the visible edges of a centred 1920x1080 canvas.
    // Only the cursor keeps a 30-unit inset. Menus still use the fitted area.
    const Rect canvas{0,0,1920,1080};
    const double inset = 30;
    const struct { double width, height, left, right; } cases[] = {
        {1920,1080,0,1920}, {1920,1200,0,1920}, {3440,1440,-330,2250},
        {5120,1440,-960,2880}, {3200,600,-1920,3840}, {3200,0,0,0}, {1920,1080,0,1920}
    };
    for (const auto& test : cases)
    {
        const Rect client{37,11,test.width,test.height};
        const Mapping map = fitted(client, canvas);
        if (client.height == 0)
        {
            assert(!map.valid() && !map.toReference({37,11}, Outside::Allow).valid());
            assert(!map.toPixels({960,540}).valid());
            std::puts("Map scroll and cursor rejected at zero height");
            continue;
        }

        const double midY = client.y + client.height / 2;
        check(map.toPixels({960,540}), client.x + client.width / 2, midY);
        const Point left = map.toReference({client.x,midY}, Outside::Allow);
        const Point right = map.toReference({client.x + client.width,midY}, Outside::Allow);
        check(left, test.left, 540);
        check(right, test.right, 540);

        const Rect cursor{left.x + inset, inset, right.x - left.x - 2 * inset, canvas.height - 2 * inset};
        const Point first = cursor.clamp({left.x,0});
        const Point last = cursor.clamp({right.x,1080});
        check(first, test.left + inset, inset);
        check(last, test.right - inset, canvas.height - inset);
        const double scale = client.width / (test.right - test.left);
        const double halfHeight = (canvas.height / 2 - inset) * scale;
        check(map.toPixels(first), client.x + inset * scale, midY - halfHeight);
        check(map.toPixels(last), client.x + client.width - inset * scale, midY + halfHeight);
        for (const Point p : {first, last})
        {
            const Point pixel = map.toPixels(p);
            check(map.toReference(pixel, Outside::Allow), p.x, p.y);
            assert(map.toReference(pixel).valid() == (test.left == 0));
        }
        std::printf("Map %.0fx%.0f scroll %.0f..%.0f, cursor %.0f..%.0f, fitted menu %s\n",
            client.width, client.height, left.x, right.x, first.x, last.x,
            test.left == 0 ? "accepted" : "rejected");
    }
}

static void projectedEffects()
{
    // A light pans right at a fixed camera height. The test scene fades it
    // over the last 32 pixels. Real games supply their own fade and cull rules.
    const Rect normal{0,0,1920,1080}, tall{0,0,1920,1200}, wide{0,0,3200,600};
    const Rect cinema{0,60,3200,480};
    auto sample = [](Rect client, Rect viewport, double x, Point expected, bool visible, double fade)
    {
        const Frame f = layout(client, viewport, {}, {x, 0.5}, false);
        check(f.projected, expected.x, expected.y);
        check(f.drawn, expected.x, expected.y);
        assert(viewport.contains(f.drawn) == visible);
        const double distance = viewport.x + viewport.width - f.drawn.x;
        const double intensity = distance > 32 ? 1 : distance < 0 ? 0 : distance / 32;
        assert(std::abs(intensity - fade) < 1e-8);
    };

    for (const Rect c : {normal, tall, wide})
    {
        sample(c, c, 0, {c.width / 2, c.height / 4}, true, 1);
        sample(c, c, 1 - 32 / c.width, {c.width - 16, c.height / 4}, true, 0.5);
        sample(c, c, 1 + 2 / c.width, {c.width + 1, c.height / 4}, false, 0);
    }
    std::puts("Projected effect pan, fade and cull passed at 16:9, 16:10 and 48:9");

    // Cross the fitted HUD edge (x = 2133.33) without clipping the light.
    sample(wide, cinema, 0.325, {2120,180}, true, 1);
    sample(wide, cinema, 0.35, {2160,180}, true, 1);
    sample(wide, cinema, 0.99, {3184,180}, true, 0.5);
    sample(wide, cinema, 1.01, {3216,180}, false, 0);
    sample(wide, wide, 0.35, {2160,150}, true, 1);
    sample(normal, normal, 0.35, {1296,270}, true, 1);
    std::puts("Projected effect crossed the old HUD edge and restored after cinema and resize");
}

static void diagnostics()
{
    Diagnostics log;
    Frame f{};
    assert(log.report(f, Log) && !log.report(f, Log));
    assert(output.find("Capture target unknown") != std::string::npos);
    ++f.rebuild;
    assert(log.report(f, Log));
    f.client = {0,0,0,0};
    assert(log.report(f, Log) && output.find("Client invalid") != std::string::npos);
    const Rect client{0,0,2560,1080};
    f = layout(client, client, {1280,540}, {0,0}, false);
    f.rebuild = 1;
    assert(log.report(f, Log));
    ++f.rebuild;
    assert(log.report(f, Log));
    f.render = client;
    assert(log.report(f, Log));
    f.capture = {0,0,640,360};
    assert(log.report(f, Log));

    auto resizeTarget = [&](double& dimension, double value, const char* expected)
    {
        dimension = value;
        output.clear();
        assert(log.report(f, Log));
        assert(output.find("Display change,") == 0);
        assert(output.find("Display change,", 1) == std::string::npos);
        assert(output.find(expected) != std::string::npos);
        assert(output.find(expected) == output.rfind(expected));
        output.clear();
        assert(!log.report(f, Log) && output.empty());
    };
    resizeTarget(f.render.width, 1920, "Render target xywh=(0.000 0.000 1920.000 1080.000)\n");
    resizeTarget(f.render.width, 2560, "Render target xywh=(0.000 0.000 2560.000 1080.000)\n");
    resizeTarget(f.render.height, 900, "Render target xywh=(0.000 0.000 2560.000 900.000)\n");
    resizeTarget(f.render.height, 1080, "Render target xywh=(0.000 0.000 2560.000 1080.000)\n");
    resizeTarget(f.capture.width, 800, "Capture target xywh=(0.000 0.000 800.000 360.000)\n");
    resizeTarget(f.capture.width, 640, "Capture target xywh=(0.000 0.000 640.000 360.000)\n");
    resizeTarget(f.capture.height, 480, "Capture target xywh=(0.000 0.000 640.000 480.000)\n");
    resizeTarget(f.capture.height, 360, "Capture target xywh=(0.000 0.000 640.000 360.000)\n");

    f.clip = {200,0,2160,1080};
    assert(log.report(f, Log));
    f.scissor = {100,0,2360,1080};
    assert(log.report(f, Log));
    output.clear();
    auto move = [&](double x)
    {
        f.drawn.x = f.projected.x = x;
        f.markerBounds.x = x - 5;
        return log.report(f, Log);
    };
    for (int i = 1280; i > 325; --i) { assert(!move(i)); }
    assert(output.empty());
    assert(move(324) && !move(323)); // HUD cuts the icon before its centre crosses.
    assert(move(319) && !move(310));
    assert(move(204) && move(199)); // clip
    assert(move(104) && move(99));  // scissor
    assert(move(4) && move(-1));    // viewport
    assert(move(1280));
    assert(output.find("Projected pixels (324.000 540.000)") != std::string::npos);
    f.drawn.x += 0.5;
    assert(!log.report(f, Log));
    f.drawn.x += 2;
    assert(log.report(f, Log));
    f.drawn.x += 10;
    assert(!log.report(f, Log));
    f.drawn = f.projected;
    assert(log.report(f, Log));
    f.input.x = 1200;
    f.inputReference = f.menu.toReference(f.input);
    assert(!log.report(f, Log));
    f.input.x = 500;
    f.inputReference = f.menu.toReference(f.input);
    assert(log.report(f, Log) && !log.report(f, Log));
    f.client = {0,0,5120,2160};
    assert(log.report(f, Log));
    f.client = client;
    assert(log.report(f, Log));
}

static void monitorChanges()
{
    struct Source
    {
        HMONITOR current;
        unsigned hz = 60;
        bool iconic = false;
        mutable unsigned reads = 0;

        bool minimized(HWND) const { return iconic; }
        HMONITOR find(HWND) const { assert(!iconic); return current; }
        unsigned frequency(HMONITOR handle) const
        {
            assert(handle && handle == current);
            ++reads;
            return hz;
        }
    };
    const auto a = reinterpret_cast<HMONITOR>(101);
    const auto b = reinterpret_cast<HMONITOR>(102);
    HWND owner = reinterpret_cast<HWND>(201);
    Source source{a};
    WindowMonitor monitor;
    Diagnostics layout;
    Frame frame{};
    frame.client = frame.viewport = {0, 0, 1920, 1080};
    assert(layout.report(frame, Log));
    auto checkSample = [&](ULONGLONG now, const char* label, const char* expected)
    {
        output.clear();
        monitor.sample(owner, now, source, Log);
        assert(!layout.report(frame, Log));
        assert(output == expected);
        std::printf("1920x1080 %s: %s", label, output.empty() ? "silent\n" : output.c_str());
    };
    checkSample(0, "initial", "Window display 1, refresh 60 Hz\n");
    checkSample(1, "duplicate", "");
    assert(source.reads == 1);
    source.current = b;
    checkSample(2, "move", "Window display 2, refresh 60 Hz\n");
    source.hz = 144;
    checkSample(1001, "before next mode check", "");
    assert(source.reads == 2);
    checkSample(1002, "rate only", "Window display 2, refresh 144 Hz\n");
    checkSample(2002, "unchanged mode", "");
    source.iconic = true;
    checkSample(2003, "minimized", "Window display unknown, refresh unknown\n");
    checkSample(4003, "still minimized", "");
    assert(source.reads == 4);
    source.iconic = false;
    source.current = a;
    checkSample(4004, "restored elsewhere", "Window display 1, refresh 144 Hz\n");
    source.current = nullptr;
    checkSample(4005, "lookup failed", "Window display unknown, refresh unknown\n");
    checkSample(4006, "lookup failed again", "");
    source.current = b;
    source.hz = 0;
    checkSample(4007, "mode unavailable", "Window display 2, refresh unknown\n");
    source.hz = 1;
    checkSample(5007, "default rate", "");
    source.hz = 120;
    checkSample(6007, "rate recovered", "Window display 2, refresh 120 Hz\n");
    owner = reinterpret_cast<HWND>(202);
    source.hz = 75;
    checkSample(6008, "replacement window", "Window display 2, refresh 75 Hz\n");
    owner = nullptr;
    checkSample(6009, "missing window", "Window display unknown, refresh unknown\n");
    WindowMonitor second;
    output.clear();
    second.sample(reinterpret_cast<HWND>(203), 0, source, Log);
    assert(output == "Window display 2, refresh 75 Hz\n");
}

int main()
{
    geometry();
    resizeGeometry();
    resizeMenu();
    mapBounds();
    projectedEffects();
    diagnostics();
    monitorChanges();
    std::printf("NativeDisplay %zu-bit passed\n", sizeof(void*) * 8);
}
