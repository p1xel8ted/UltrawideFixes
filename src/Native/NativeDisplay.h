#pragma once
#include <windows.h>
#include <cmath>
#include <limits>
#include <initializer_list>

namespace NativeDisplay
{
    // Sample separately from layout. Some views only rebuild on a resize.
    class WindowMonitor
    {
        HWND window = nullptr;
        HMONITOR monitor = nullptr;
        ULONGLONG checked = 0;
        unsigned number = 0, rate = 0;
        bool started = false;

        // Share anonymous numbers across views and threads in this ASI.
        static unsigned identify(HMONITOR current)
        {
            static SRWLOCK lock = SRWLOCK_INIT;
            static HMONITOR seen[64]{};
            unsigned id = 0;
            AcquireSRWLockExclusive(&lock);
            for (unsigned i = 0; i < _countof(seen); ++i)
            {
                if (!seen[i] || seen[i] == current)
                {
                    seen[i] = current;
                    id = i + 1;
                    break;
                }
            }
            ReleaseSRWLockExclusive(&lock);
            return id;
        }

        struct WindowsDisplay
        {
            bool minimized(HWND owner) const { return IsIconic(owner) != FALSE; }
            HMONITOR find(HWND owner) const { return MonitorFromWindow(owner, MONITOR_DEFAULTTONULL); }

            unsigned frequency(HMONITOR current) const
            {
                MONITORINFOEXW info{};
                info.cbSize = sizeof(info);
                DEVMODEW mode{};
                mode.dmSize = sizeof(mode);
                if (!GetMonitorInfoW(current, &info) || !info.szDevice[0]
                    || !EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)
                    || !(mode.dmFields & DM_DISPLAYFREQUENCY)) return 0;
                return mode.dmDisplayFrequency;
            }
        };

    public:
        template<class Logger>
        void report(HWND owner, Logger log)
        {
            const DWORD error = GetLastError();
            sample(owner, GetTickCount64(), WindowsDisplay{}, log);
            SetLastError(error);
        }

        template<class Display, class Logger>
        void sample(HWND owner, ULONGLONG now, const Display& source, Logger log)
        {
            const auto current = owner && !source.minimized(owner) ? source.find(owner) : nullptr;
            if (started && owner == window && current == monitor && (!current || now - checked < 1000)) return;
            window = owner;
            checked = now;
            const unsigned id = current == monitor ? number : current ? identify(current) : 0;
            monitor = current;
            const unsigned frequency = id ? source.frequency(current) : 0;
            // Windows uses both 0 and 1 for the hardware default.
            const unsigned hz = frequency > 1 ? frequency : 0;
            if (started && id == number && hz == rate) return;
            started = true;
            number = id;
            rate = hz;
            if (!number) { log("Window display unknown, refresh unknown"); }
            else if (!rate) { log("Window display %u, refresh unknown", number); }
            else { log("Window display %u, refresh %u Hz", number, rate); }
        }
    };

    // Continuous coordinates, top left origin. Default construction means unknown.
    struct Point
    {
        double x = std::numeric_limits<double>::quiet_NaN();
        double y = std::numeric_limits<double>::quiet_NaN();

        bool valid() const { return std::isfinite(x) && std::isfinite(y); }
    };

    struct Rect
    {
        double x = 0, y = 0, width = -1, height = -1;

        bool valid() const
        {
            return width > 0 && height > 0 && std::isfinite(x + width) && std::isfinite(y + height)
                && x + width > x && y + height > y;
        }

        double aspect() const { return valid() ? width / height : 0; }

        bool contains(Point p) const
        {
            return valid() && p.x >= x && p.x <= x + width && p.y >= y && p.y <= y + height;
        }

        Point clamp(Point p) const
        {
            if (!valid() || !p.valid()) return {};
            return { p.x < x ? x : p.x > x + width ? x + width : p.x,
                     p.y < y ? y : p.y > y + height ? y + height : p.y };
        }

        Rect fit(double ratio) const
        {
            if (!valid() || !std::isfinite(ratio) || ratio <= 0) return {};
            const double w = aspect() > ratio ? height * ratio : width;
            const double h = aspect() < ratio ? width / ratio : height;
            return { x + (width - w) / 2, y + (height - h) / 2, w, h };
        }
    };

    enum class Outside { Reject, Clamp, Allow };

    // Use the original canvas every time the game rebuilds a widget or changes size.
    // For a spanning layer use {canvas, client} directly. A different aspect may
    // stretch the canvas, so choose the layer's actual reference units.
    struct Mapping
    {
        Rect reference, pixels;

        bool valid() const { return reference.valid() && pixels.valid(); }

        Point toPixels(Point p) const
        {
            if (!valid() || !p.valid()) return {};
            return { pixels.x + (p.x - reference.x) / reference.width * pixels.width,
                     pixels.y + (p.y - reference.y) / reference.height * pixels.height };
        }

        Point toReference(Point p, Outside outside = Outside::Reject) const
        {
            if (!valid() || !p.valid()) return {};
            if (outside == Outside::Reject && !pixels.contains(p)) return {};
            if (outside == Outside::Clamp) { p = pixels.clamp(p); }
            return { reference.x + (p.x - pixels.x) / pixels.width * reference.width,
                     reference.y + (p.y - pixels.y) / pixels.height * reference.height };
        }
    };

    inline Mapping fitted(Rect client, Rect reference)
    {
        return { reference, client.fit(reference.aspect()) };
    }

    // Call after the camera's perspective divide and visibility checks. NDC is
    // [-1,1], Y up. For an existing client-pixel projection skip this step.
    inline Point project(Rect viewport, Point ndc)
    {
        if (!viewport.valid() || !ndc.valid()) return {};
        return { viewport.x + (1 + ndc.x) * 0.5 * viewport.width,
                 viewport.y + (1 - ndc.y) * 0.5 * viewport.height };
    }

    // All observed bounds and points are client pixels except reference canvases,
    // target sizes (their own pixels) and inputReference (active canvas units).
    struct Frame
    {
        Rect client, viewport;
        Mapping hud, menu;
        Rect render, capture, clip, scissor;
        Point projected, drawn;
        Rect markerBounds;
        Point input, inputReference;
        unsigned rebuild = 0; // Increment on recreation, never use a widget address.
    };

    // One instance per observed view/marker on the owning thread. Sample once
    // after layout. Pass NativeFix.h's Log or another printf-style sink.
    class Diagnostics
    {
        Frame previous{};
        bool started = false;

        static bool same(Rect a, Rect b)
        {
            if (!a.valid() || !b.valid()) return status(a) == status(b);
            return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
        }

        enum class Status { Unknown, Invalid, Known };
        static Status status(Rect r)
        {
            if (r.width == -1 && r.height == -1) return Status::Unknown;
            return r.valid() ? Status::Known : Status::Invalid;
        }

        // A crossing of either edge matters even when the centre is still inside.
        static unsigned edges(Rect area, Rect bounds)
        {
            if (!area.valid() || !bounds.valid()) return 0;
            return (bounds.x < area.x ? 1u : 0u) | (bounds.x + bounds.width > area.x + area.width ? 2u : 0u)
                 | (bounds.y < area.y ? 4u : 0u) | (bounds.y + bounds.height > area.y + area.height ? 8u : 0u);
        }

        // Compare like anchors only. Ignore normal rounding to a whole pixel.
        static bool displaced(const Frame& f)
        {
            return f.projected.valid() && f.drawn.valid()
                && (std::abs(f.projected.x - f.drawn.x) > 1 || std::abs(f.projected.y - f.drawn.y) > 1);
        }

        static bool changed(const Frame& a, const Frame& b)
        {
            if (displaced(a) != displaced(b) || a.rebuild != b.rebuild || !same(a.client, b.client) || !same(a.viewport, b.viewport)
                || !same(a.hud.reference, b.hud.reference) || !same(a.menu.reference, b.menu.reference)
                || !same(a.hud.pixels, b.hud.pixels) || !same(a.menu.pixels, b.menu.pixels)
                || !same(a.render, b.render) || !same(a.capture, b.capture)
                || !same(a.clip, b.clip) || !same(a.scissor, b.scissor)
                || status(a.markerBounds) != status(b.markerBounds)
                || a.projected.valid() != b.projected.valid() || a.drawn.valid() != b.drawn.valid()
                || a.input.valid() != b.input.valid() || a.inputReference.valid() != b.inputReference.valid()) return true;

            for (Rect area : { a.viewport, a.hud.pixels, a.clip, a.scissor })
            {
                if (area.contains(a.projected) != area.contains(b.projected)
                    || area.contains(a.drawn) != area.contains(b.drawn)
                    || edges(area, a.markerBounds) != edges(area, b.markerBounds)) return true;
            }
            return a.menu.pixels.contains(a.input) != b.menu.pixels.contains(b.input)
                || a.hud.pixels.contains(a.input) != b.hud.pixels.contains(b.input);
        }

        template<class Logger>
        static void rectangle(Logger log, const char* name, Rect r)
        {
            if (r.valid()) { log("%s xywh=(%.3f %.3f %.3f %.3f)", name, r.x, r.y, r.width, r.height); }
            else { log("%s %s", name, status(r) == Status::Unknown ? "unknown" : "invalid"); }
        }

        template<class Logger>
        static void point(Logger log, const char* name, Point p)
        {
            if (p.valid()) { log("%s (%.3f %.3f)", name, p.x, p.y); }
            else { log("%s unknown", name); }
        }

    public:
        template<class Logger>
        bool report(const Frame& f, Logger log)
        {
            if (started && !changed(f, previous)) return false;
            started = true;
            previous = f;
            log("Display change, widget generation %u", f.rebuild);
            rectangle(log, "Client", f.client);
            rectangle(log, "Camera viewport", f.viewport);
            rectangle(log, "HUD reference", f.hud.reference);
            rectangle(log, "HUD pixels", f.hud.pixels);
            rectangle(log, "Menu reference", f.menu.reference);
            rectangle(log, "Menu pixels", f.menu.pixels);
            rectangle(log, "Render target", f.render);
            rectangle(log, "Capture target", f.capture);
            rectangle(log, "Clip", f.clip);
            rectangle(log, "Scissor", f.scissor);
            point(log, "Projected pixels", f.projected);
            point(log, "Drawn pixels", f.drawn);
            rectangle(log, "Marker bounds", f.markerBounds);
            point(log, "Input pixels", f.input);
            point(log, "Mapped input reference", f.inputReference);
            return true;
        }
    };
}
