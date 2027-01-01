#pragma once
#include <windows.h>
#include <cstring>
#include <memory>
#include <vector>
#include "Blend.h"

// Matches particles between two fight updates and works out where they are in
// between. Nothing here reads the game.
namespace Particles
{
    enum class Kind : BYTE { Plain, Degrees, Rotation };
    struct Field { int at, count; Kind kind; };

    // Which columns of an emitter's data hold places and shapes.
    struct Layout
    {
        int floats = 0, unique = -1, age = -1, place = -1;
        std::vector<Field> fields;
    };

    inline bool EndsWith(const char* name, size_t length, const char* end)
    {
        const size_t n = strlen(end);
        return length >= n && !_strnicmp(name + length - n, end, n);
    }

    inline void Classify(Layout& out, const char* name, size_t length, int at, int count, int number)
    {
        if (!count)
        {
            if (length == 8 && EndsWith(name, length, "UniqueID")) out.unique = number;
            return;
        }
        if (length > 8 && (!_strnicmp(name, "Initial.", 8) || !_strnicmp(name, "Previous", 8))) return;
        if (count == 1 && length == 3 && EndsWith(name, length, "Age")) out.age = at;
        if (count == 3 && length == 8 && EndsWith(name, length, "Position")) out.place = at;
        if (count == 4 && EndsWith(name, length, "MeshOrientation")) out.fields.push_back({ at, 4, Kind::Rotation });
        else if (count == 1 && EndsWith(name, length, "SpriteRotation")) out.fields.push_back({ at, 1, Kind::Degrees });
        else if ((count == 3 && EndsWith(name, length, "Position")) ||
            (count <= 3 && (EndsWith(name, length, "Scale") || EndsWith(name, length, "Size"))) ||
            (count == 3 && (EndsWith(name, length, "SpriteFacing") || EndsWith(name, length, "SpriteAlignment"))) ||
            (count == 1 && (EndsWith(name, length, "RibbonWidth") || EndsWith(name, length, "CameraOffset"))))
            out.fields.push_back({ at, count, Kind::Plain });
    }

    // One emitter's last two fight updates, columns packed without gaps.
    struct History
    {
        BYTE* set = nullptr;
        BYTE* compiled = nullptr;
        std::vector<float> from, to;
        std::vector<int> idsFrom, idsTo, match;
        bool moves = false;

        int Count() const { return int(idsTo.size()); }

        void Hold() { moves = false; }

        // Particles keep their order as others die, so the next match is
        // nearly always just ahead.
        void Pair(const Layout& layout)
        {
            const int n = Count(), old = int(idsFrom.size());
            match.assign(n, -1);
            moves = false;
            int newest = -1;
            for (int id : idsFrom) newest = id > newest ? id : newest;
            for (int i = 0, j = 0; i < n; ++i)
            {
                if (idsTo[i] > newest) continue;
                int k = j;
                for (int tries = 0; tries < old && idsFrom[k < old ? k : k - old] != idsTo[i]; ++tries) ++k;
                if (k >= old) k -= old;
                if (k < 0 || k >= old || idsFrom[k] != idsTo[i]) continue;
                j = k + 1 < old ? k + 1 : 0;
                // A restarted effect hands out the same numbers again.
                if (layout.age >= 0 && to[size_t(layout.age) * n + i] < from[size_t(layout.age) * old + k]) continue;
                if (layout.place >= 0)
                {
                    double gap = 0;
                    for (int c = 0; c < 3; ++c)
                    {
                        const double d = to[size_t(layout.place + c) * n + i] - from[size_t(layout.place + c) * old + k];
                        gap += d * d;
                    }
                    if (!(gap < 300.0 * 300.0)) continue;
                }
                match[i] = k;
                moves = true;
            }
        }

        // Writes the blended columns. The rest are the current ones already.
        void Blend(const Layout& layout, double t, BYTE* out, size_t stride) const
        {
            const int n = Count(), old = int(idsFrom.size());
            for (const auto& field : layout.fields)
            {
                for (int i = 0; i < n; ++i)
                {
                    const int k = match[i];
                    if (k < 0) continue;
                    auto a = [&](int c) { return double(from[size_t(field.at + c) * old + k]); };
                    auto b = [&](int c) { return double(to[size_t(field.at + c) * n + i]); };
                    auto put = [&](int c, double v) { reinterpret_cast<float*>(out + stride * (field.at + c))[i] = float(v); };
                    if (field.kind == Kind::Rotation)
                    {
                        const auto q = Lion::Mix(Lion::Quat{ a(0), a(1), a(2), a(3) }, Lion::Quat{ b(0), b(1), b(2), b(3) }, t);
                        put(0, q.x);
                        put(1, q.y);
                        put(2, q.z);
                        put(3, q.w);
                        continue;
                    }
                    for (int c = 0; c < field.count; ++c)
                    {
                        put(c, field.kind == Kind::Degrees ? Lion::AngleMix(a(c), b(c), t) : Lion::Mix(a(c), b(c), t));
                    }
                }
            }
        }
    };

    // FNiagaraDataBuffer. The renderer holds a count at +8 while it reads.
    constexpr size_t BufferSize = 0x150;
    // Its floats, whole numbers and half floats, each with a size in bytes.
    constexpr size_t Arrays[] = { 0x18, 0x28, 0x38 };
    struct Copy
    {
        alignas(16) BYTE raw[BufferSize];
        std::vector<BYTE> data;
        bool lent = false;
    };
    // The renderer may still be reading one, so these are kept for reuse.
    static std::vector<std::unique_ptr<Copy>> copies;

    static Copy* Spare()
    {
        static size_t next;
        for (size_t i = 0; i < copies.size(); ++i)
        {
            auto& copy = copies[(next + i) % copies.size()];
            if (copy->lent || *reinterpret_cast<volatile LONG*>(copy->raw + 8)) continue;
            next = (next + i + 1) % copies.size();
            return copy.get();
        }
        if (copies.size() >= 4096) return nullptr;
        copies.push_back(std::make_unique<Copy>());
        return copies.back().get();
    }

    // Fills a copy. The game may write over its own arrays while the renderer
    // still reads the copy, so nothing in it points back at them.
    static bool Take(Copy& copy, const BYTE* buffer)
    {
        size_t total = 64, sizes[3];
        const BYTE* from[3];
        for (int i = 0; i < 3; ++i)
        {
            int size;
            memcpy(&from[i], buffer + Arrays[i], 8);
            memcpy(&size, buffer + Arrays[i] + 8, 4);
            if (size < 0 || size > 1 << 26 || (size && !from[i])) return false;
            sizes[i] = size;
            total += (sizes[i] + 63) & ~size_t(63);
        }
        if (copy.data.size() < total) copy.data.resize(total);
        memcpy(copy.raw, buffer, BufferSize);
        *reinterpret_cast<LONG*>(copy.raw + 8) = 0;
        auto to = copy.data.data() + (64 - uintptr_t(copy.data.data()) % 64);
        for (int i = 0; i < 3; ++i)
        {
            if (sizes[i]) memcpy(to, from[i], sizes[i]);
            memcpy(copy.raw + Arrays[i], &to, 8);
            to += (sizes[i] + 63) & ~size_t(63);
        }
        return true;
    }

    // The renderer has counted the ones it wants by now.
    static void Settle()
    {
        for (auto& copy : copies) copy->lent = false;
    }
}
