#pragma once

#include "Hud.h"

namespace Menu
{
    // AddToViewport and AddToPlayerScreen both call UUserWidget::AddToScreen.
    static Target addScreen = { "UMG widget added to the viewport",
        "40 55 53 56 57 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? "
        "48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 83 B9 38 02 00 00 00 "
        "48 8B F1 44 89 44 24 ? 48 89 54 24 ? 0F 84 ? ? ? ? 48 8B 81 40 02 00 00" };

    static Target renderScale = { "UMG render scale",
        "48 89 91 98 00 00 00 E9 ? ? ? ? CC CC CC CC 48 89 91 A0 00 00 00 E9 ? ? ? ? CC CC CC CC" };
    static void (*addToScreen)(BYTE*, BYTE*, int);
    static int lobby = -1;
    static unsigned generation;
    static bool movieReady;

    // The movie widget matches the window height. At 16:10 its sides
    // extend outside the window. Fit the widget without resizing the video.
    struct Movie
    {
        struct Scale { float x, y; };
        int index = -1;
        Scale original{}, last{};
        bool changed = false;

        void Fit(BYTE* widget, float factor)
        {
            if (!Hud::Readable(widget, 0xB4) || !(factor > 0 && factor <= 1)) return;
            Scale value{}, pivot{};
            memcpy(&value, widget + 0x98, sizeof(value));
            memcpy(&pivot, widget + 0xAC, sizeof(pivot));
            if (pivot.x != .5f || pivot.y != .5f || !std::isfinite(value.x) || !std::isfinite(value.y)) return;
            if (!changed || value.x != last.x) original.x = value.x;
            if (!changed || value.y != last.y) original.y = value.y;
            last = {original.x * factor, original.y * factor};
            changed = factor != 1;
            if (last.x == value.x && last.y == value.y) return;
            reinterpret_cast<void(*)(BYTE*, Scale)>(renderScale.at)(widget, last);
            Log("Movie widget scale %.4f %.4f to %.4f %.4f.", value.x, value.y, last.x, last.y);
        }

        void Update(int width, int height)
        {
            if (index < 0 || width <= 0 || height <= 0) return;
            BYTE* widget = Hud::Resolve(index);
            bool live = Hud::Is(widget, "UMG_ManaMovie_C");
            if (!live || !Hud::InViewport(widget))
            {
                if (live && changed) Fit(widget, 1.f);
                *this = {};
                Log("The movie left the viewport.");
                return;
            }
            Fit(widget, min(1.f, width * 9.f / (height * 16.f)));
        }
    };
    static Movie movie;

    static void AddToScreen(BYTE* widget, BYTE* player, int order)
    {
        addToScreen(widget, player, order);
        if (movieReady && Hud::Is(widget, "UMG_ManaMovie_C") && Hud::InViewport(widget))
        {
            const int index = Hud::Index(widget);
            if (index != movie.index) movie = { index };
            Log("UMG_ManaMovie_C entered the viewport.");
        }
        if (Hud::Is(widget, "UMG_LoginStart_C") && Hud::InViewport(widget))
        {
            lobby = Hud::Index(widget);
            ++generation;
            Log("The title menu entered the viewport (instance %u).", generation);
        }
    }

    static void Install()
    {
        bool tracked = InstallFeature("Viewport widgets", {
            Require("widget access", Hud::Ready()),
            Detour(addScreen, &AddToScreen, &addToScreen)
        });
        BYTE* update = AddressIn(renderScale, 8);
        movieReady = InstallFeature("Movie layout", {
            Require("viewport widgets", tracked),
            Require("shared UMG transform update", update && update == AddressIn(Hud::translate, 8))
        });
    }

    static BYTE* Content(BYTE* widget, const char* type)
    {
        return widget && Hud::Is(widget, type) ? Hud::Child(widget, 0) : nullptr;
    }

    static void Missing(const char* group)
    {
        static unsigned reported;
        if (reported == generation) return;
        reported = generation;
        Log("The title menu has no matching %s. Keeping the original positions.", group);
    }

    static void Update(int width, int height, int targetWidth, NativeDisplay::Frame& frame)
    {
        movie.Update(width, height);
        if (lobby < 0 || width <= 0 || height <= 0 || targetWidth <= 0 || targetWidth > width) return;
        BYTE* widget = Hud::Resolve(lobby);
        if (!widget || !Hud::Is(widget, "UMG_LoginStart_C") || !Hud::InViewport(widget))
        {
            lobby = -1;
            Log("The title menu left the viewport.");
            return;
        }

        // Look up the current controls without moving the shared canvas.
        // The save slots and options have separate panels under the same root.
        BYTE* scale = Content(Hud::Root(widget), "Border");
        BYTE* box = Content(scale, "ScaleBox");
        BYTE* canvas = Content(box, "SizeBox");
        if (!canvas || !Hud::Is(canvas, "CanvasPanel") || !Hud::Named(canvas, "CanvasPanel_Base"))
            return Missing("base canvas");
        BYTE* prompt = Hud::Child(canvas, 0);
        BYTE* start = Hud::Child(canvas, 2);
        if (!prompt || !start || !Hud::Is(prompt, "TextBlock") || !Hud::Named(prompt, "TextBlock_anykey") ||
            !Hud::Is(start, "CanvasPanel") || !Hud::Named(start, "StartGamePanel"))
            return Missing("prompt or start panel");
        BYTE* logo = Hud::Child(start, 0);
        BYTE* buttons = Hud::Child(start, 1);
        if (!logo || !buttons || !Hud::Is(logo, "Image") || !Hud::Is(buttons, "VerticalBox") ||
            !Hud::Named(buttons, "StartGameVerticalBox"))
            return Missing("logo or button list");

        const NativeDisplay::Rect client{ 0, 0, double(width), double(height) };
        const auto fitted = client.fit(1920.0 / 1080.0);
        if (!fitted.valid()) return;
        frame.menu = {{0, 0, 1920, 1080}, fitted};
        const double extra = targetWidth - fitted.width;
        const float offset = extra > 0.5 ? float(960.0 * extra / fitted.width) : 0.f;
        static Hud::Shift promptShift, buttonShift, logoShift;
        promptShift.Apply(prompt, -offset);
        buttonShift.Apply(buttons, -offset);
        logoShift.Apply(logo, offset);
        static int lastWidth, lastHeight, lastTarget;
        static unsigned lastGeneration;
        if (generation != lastGeneration || width != lastWidth || height != lastHeight || targetWidth != lastTarget)
        {
            Log("Title menu at %dx%d: original width %.1f, selected width %d, left and right shifts %.1f and %.1f canvas units.",
                width, height, fitted.width, targetWidth, -offset, offset);
            lastGeneration = generation;
            lastWidth = width;
            lastHeight = height;
            lastTarget = targetWidth;
        }
    }
}
