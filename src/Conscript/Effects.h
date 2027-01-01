#pragma once

static bool g_noFringe = true, g_noVignette = true;
static Builtin b_layerId{ "layer_get_id" }, b_getFx{ "layer_get_fx" }, b_layerExists{ "layer_exists" },
    b_fxName{ "fx_get_name" }, b_getParam{ "fx_get_parameter" }, b_setParam{ "fx_set_parameter" };

// Resolve the named layer again on every edit. Room changes invalidate effect handles.
static double g_spread;
static bool g_heatAvailable, g_heatChanged;

static void UpdateHeat(void* self, void* other, RValue fx, bool created)
{
    if ((fx.kind & 0xffffff) != 6) return;
    RValue name{};
    b_fxName.Fn()(&name, self, other, 1, &fx);
    const char* text = (name.kind & 0xffffff) == 1 && name.pointer ? *(const char**)name.pointer : nullptr;
    bool heat = text && !strcmp(text, "_filter_heathaze");
    ReleaseValue(name);
    if (!heat) return;

    const char* key = "g_ChromaSpreadAmount";
    RValue value{}, args[]{ fx, {}, {} };
    args[1].kind = 1;
    args[1].pointer = &key;
    b_getParam.Fn()(&value, self, other, 2, args);
    double current = Number(&value);
    ReleaseValue(value);
    if (!std::isfinite(current)) return;
    if (created)
    {
        g_spread = current;
        g_heatChanged = false;
    }
    if (g_noFringe && !g_heatChanged) g_spread = current;
    double wanted = g_noFringe ? 0 : g_spread;
    if (current != wanted && (g_noFringe || (g_heatChanged && current == 0)))
    {
        RValue out{};
        args[2].real = wanted;
        b_setParam.Fn()(&out, self, other, 3, args);
        ReleaseValue(out);
    }
    RValue check{};
    b_getParam.Fn()(&check, self, other, 2, args);
    Log("Heat haze: colour spread %.3f -> %.3f.", current, Number(&check));
    g_heatChanged = g_noFringe && Number(&check) == 0;
    ReleaseValue(check);
}

static void RefreshHeat(void* self, void* other, bool created = false)
{
    const char* layerName = "HeatEffect";
    RValue name{}, layer{}, fx{}, exists{};
    name.kind = 1;
    name.pointer = &layerName;
    b_layerExists.Fn()(&exists, self, other, 1, &name);
    if (!(Number(&exists) > 0)) return;
    b_layerId.Fn()(&layer, self, other, 1, &name);
    if (layer.kind == 15 || Number(&layer) >= 0)
    {
        b_getFx.Fn()(&fx, self, other, 1, &layer);
        UpdateHeat(self, other, fx, created);
        ReleaseValue(fx);
    }
}

static ScriptFn o_heatInit;
static RValue* HeatInit(void* self, void* other, RValue* result, int argc, RValue** args)
{
    auto out = o_heatInit(self, other, result, argc, args);
    RefreshHeat(self, other, true);
    return out;
}

// The same drawing function also handles fire, gas and damage. Only the two
// named shading sprites can be dropped, even when another overlay is active.
static bool g_checkShading;
static bool HideShading(void* self, void* other, const RValue& sprite)
{
    if (!g_checkShading) return false;
    struct Shade { const char* name; RValue id{}; bool found = false; int last = -1; };
    static Shade shades[]{ { "spr_gui_staminaOverlay" }, { "spr_stress_overlay" } };
    static bool checked;
    if (!checked)
    {
        checked = true;
        for (auto& shade : shades) shade.found = FindSprite(self, other, shade.name, 480, 270, shade.id);
    }
    auto index = [](const RValue& v) -> double { return v.kind == 15 ? *(const int*)&v : Number(&v); };
    for (auto& shade : shades)
    {
        if (!shade.found || index(sprite) != index(shade.id)) continue;
        if (shade.last != g_noVignette)
        {
            Log("%s: %s.", shade.name, g_noVignette ? "hidden" : "visible");
            shade.last = g_noVignette;
        }
        return g_noVignette;
    }
    return false;
}
