#pragma once

// The HUD and inventory prompts share a surface, but the game draws each
// from a separate anchor. Keep the original pixel scale for both.
struct AspectOption { const char* text; int across; };
static constexpr AspectOption options[] = { {"Auto", 0}, {"16:9", 16}, {"21:9", 21}, {"32:9", 32} };

struct Panel
{
    const char* key;
    unsigned choice = 0;
    double inset = 0;
    bool installed = false;

    double Margin(unsigned index, GameSize canvas, double clientAspect) const
    {
        int across = options[index].across;
        if (!across || clientAspect * 9 < across) return 0;
        double width = std::round(canvas.height * across / 9);
        return canvas.width > width ? std::floor((canvas.width - width) / 2) : 0;
    }

    unsigned Next(GameSize canvas, double clientAspect) const
    {
        unsigned current = Margin(choice, canvas, clientAspect) ? choice : 0;
        for (unsigned i = current + 1; i < _countof(options); ++i)
            if (Margin(i, canvas, clientAspect)) return i;
        return 0;
    }

    void Read()
    {
        char value[32];
        GetPrivateProfileStringA("01. Display", key, "16:9", value, sizeof(value), g_iniPath);
        choice = 0;
        for (unsigned i = 1; i < _countof(options); ++i)
            if (!_stricmp(value, options[i].text)) choice = i;
    }

    void Cycle(double clientAspect)
    {
        unsigned next = Next(g_expected, clientAspect);
        if (next == choice || (!next && !Margin(choice, g_expected, clientAspect))) return;
        if (!WritePrivateProfileStringA("01. Display", key, options[next].text, g_iniPath))
        {
            Log("Could not save %s (error %lu).", key, GetLastError());
            return;
        }
        choice = next;
    }
};

static Panel g_hud{ "HUD Aspect" }, g_ui{ "UI Aspect" };
static int* g_appWidth;
static int32_t g_anchorX;
static NativeMidHook g_hudHook;

static void AdjustHud(RValue& x, double width)
{
    if (x.kind != KindReal || !std::isfinite(x.real) || !(width > 0 && std::isfinite(width))) return;
    // Player two starts on the opposite side. The game derives the icons,
    // filled bars and partial ammo sprite from this same local coordinate.
    double shift = g_hud.inset * width / g_expected.width;
    x.real += x.real < width / 2 ? shift : -shift;
}

static void HudAnchor(safetyhook::Context& context)
{
    if (!g_hud.inset) return;
    auto x = reinterpret_cast<RValue*>(context.rbp + g_anchorX);
    double width = GlobalReal(g_appWidth);
    double before = x->real;
    AdjustHud(*x, width);
    static double last = -1;
    if (last != g_hud.inset)
    {
        last = g_hud.inset;
        Log("HUD anchor x %g to %g on %g wide surface (kind %u).", before, x->real, width, x->kind);
    }
}

static ScriptFn g_prompts;
static RValue* DrawPrompts(void* self, void* other, RValue* result, int argc, RValue** args)
{
    // DrawInvCancelSelect receives the right-hand prompt origin and animation
    // progress. The map, inventory art, cursor and shade have their own draws.
    if (g_ui.inset && argc == 3 && args && args[0] && args[0]->kind == KindReal)
    {
        double width = GlobalReal(g_appWidth);
        if (width > 0 && std::isfinite(width))
        {
            RValue x = *args[0];
            x.real -= g_ui.inset * width / g_expected.width;
            RValue* shifted[] = { &x, args[1], args[2] };
            static double last = -1;
            if (last != g_ui.inset)
            {
                last = g_ui.inset;
                Log("Inventory prompts x %g to %g on %g wide surface.", args[0]->real, x.real, width);
            }
            return g_prompts(self, other, result, argc, shifted);
        }
    }
    return g_prompts(self, other, result, argc, args);
}

static void UpdatePanels(double clientAspect)
{
    static ULONGLONG nextCheck;
    auto now = GetTickCount64();
    bool reload = now >= nextCheck;
    if (reload) nextCheck = now + 500;
    for (auto p : { &g_hud, &g_ui })
    {
        if (!p->installed) continue;
        unsigned previous = p->choice;
        if (reload) p->Read();
        double margin = p->Margin(p->choice, g_expected, clientAspect);
        if (margin == p->inset && previous == p->choice) continue;
        p->inset = margin;
        Log("%s=%s, inset %g on %gx%g canvas.", p->key, options[p->choice].text, margin,
            g_expected.width, g_expected.height);
    }
}
