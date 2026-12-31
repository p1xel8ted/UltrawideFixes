#pragma once
#include <unordered_map>
#include "MeterLayout.h"
#include "ParticleBlend.h"

// Particles between two fight updates. The renderer gets a copy with blended
// places and shapes. The game's own particle data is only read.
namespace Particles
{
    using namespace LionUI;

    // FNiagaraDataSetCompiledData in Unreal 5.4.
    static const Layout& Describe(BYTE* compiled)
    {
        struct Known { Layout layout; std::vector<BYTE> names, places; };
        static std::unordered_map<BYTE*, Known> known;
        auto& entry = known[compiled];
        auto& out = entry.layout;
        const int floats = Read<int>(compiled, 0x2C);
        const int n = Read<int>(compiled, 8);
        auto names = Ref(compiled, 0), places = Ref(compiled, 0x10);
        // Another effect can load where an old one was.
        if (floats && out.floats == floats && names && places && n == Read<int>(compiled, 0x18) && entry.names.size() == size_t(n) * 12 &&
            !memcmp(entry.names.data(), names, entry.names.size()) && !memcmp(entry.places.data(), places, entry.places.size())) return out;
        out = {};
        if (!names || !places || n < 1 || n > 512 || n != Read<int>(compiled, 0x18) || floats < 1 || floats > 2048) return out;
        auto pool = g_base + 0xAFA0800;
        for (int i = 0; i < n; ++i)
        {
            const DWORD id = Read<DWORD>(names, 12 * i);
            const DWORD block = id >> 16;
            if (block >= 8192 || block > Read<DWORD>(pool, 8)) return out;
            auto data = Ref(pool, 0x10 + block * 8);
            if (!data) return out;
            auto text = data + 2 * (id & 0xFFFF);
            const WORD header = Read<WORD>(text, 0);
            const int at = Read<WORD>(places, 32 * i), count = Read<WORD>(places, 32 * i + 8);
            if ((header & 1) || at + count > floats) continue;
            Classify(out, reinterpret_cast<char*>(text + 2), header >> 6, at, count, Read<WORD>(places, 32 * i + 2));
        }
        out.floats = floats;
        entry.names.assign(names, names + size_t(n) * 12);
        entry.places.assign(places, places + size_t(n) * 32);
        return out;
    }

    struct Source
    {
        BYTE *buffer, *floats;
        int count;
        size_t stride;
    };
    static bool Open(BYTE* set, int columns, Source& s)
    {
        s.buffer = Ref(set, 0x78);
        if (!s.buffer) return false;
        s.floats = Ref(s.buffer, 0x18);
        s.count = Read<int>(s.buffer, 0x120);
        s.stride = Read<DWORD>(s.buffer, 0x128);
        return s.floats && s.count > 0 && s.count <= 20000 && s.stride >= size_t(s.count) * 4 &&
            s.stride * columns < size_t(1) << 26;
    }

    // Reads an emitter. Returns true when particles it knew have changed.
    static bool Sample(History& h, BYTE* emitter, bool step)
    {
        auto set = Ref(emitter, 0x10);
        auto compiled = Ref(set, 8);
        if (!compiled || Read<BYTE>(emitter, 0xD1)) return false;
        const auto& layout = Describe(compiled);
        Source s;
        if (layout.unique < 0 || layout.fields.empty() || !Open(set, layout.floats, s))
        {
            h = {};
            return false;
        }
        const size_t n = s.count;
        auto ids = Ref(s.buffer, 0x28);
        const size_t idStride = Read<DWORD>(s.buffer, 0x12C);
        if (!ids || idStride < n * 4) { h = {}; return false; }
        const auto* unique = reinterpret_cast<int*>(ids + idStride * layout.unique);
        const bool known = h.set == set && h.compiled == compiled;
        bool same = known && h.idsTo.size() == n && !memcmp(h.idsTo.data(), unique, n * 4);
        for (int c = 0; same && c < layout.floats; ++c)
        {
            same = !memcmp(h.to.data() + n * c, s.floats + s.stride * c, n * 4);
        }
        if (same)
        {
            if (step) h.Hold();
            return false;
        }
        h.from.swap(h.to);
        h.idsFrom.swap(h.idsTo);
        h.to.resize(n * layout.floats);
        for (int c = 0; c < layout.floats; ++c) memcpy(h.to.data() + n * c, s.floats + s.stride * c, n * 4);
        h.idsTo.assign(unique, unique + n);
        h.set = set;
        h.compiled = compiled;
        if (known && step) h.Pair(layout);
        else h.Hold();
        return known;
    }

    // A buffer for the renderer with the particles part of the way along.
    static BYTE* Blended(const History& h, double t)
    {
        if (!h.moves || Ref(h.set, 8) != h.compiled) return nullptr;
        const auto& layout = Describe(h.compiled);
        Source s;
        if (!Open(h.set, layout.floats, s) || s.count != h.Count()) return nullptr;
        auto copy = Spare();
        if (!copy || Read<int>(s.buffer, 0x20) < int(s.stride * layout.floats) || !Take(*copy, s.buffer)) return nullptr;
        h.Blend(layout, t, Ref(copy->raw, 0x18), s.stride);
        copy->lent = true;
        return copy->raw;
    }
}
