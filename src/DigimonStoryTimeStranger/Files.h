#pragma once

#define DIGIMON_FILE_TARGETS &Files::Read

// Small edits to the game's interface files as they load: backdrops reach the edges of any screen,
// the cutscene bars have no height, and the resolution list can name the monitor's own size.
namespace Files
{
    static Target Read{ "Game file reader",
        "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 A8 FB FF FF" };

    static bool ready;
    static bool Ready() { return ready; }

    static char oldSize[2][16];
    static int newWidth, newHeight;

    template<class T>
    static T* At(BYTE* data, size_t size, uint64_t offset, size_t count = 1)
    {
        return offset <= size && count <= (size - offset) / sizeof(T) ? reinterpret_cast<T*>(data + offset) : nullptr;
    }

    struct Mesh
    {
        uint64_t vertices, indices, palette, unknown, attributes;
        uint16_t bones, attributeCount, stride, flags, other, primitive, rest[2];
        uint64_t name;
        uint32_t material, vertexCount, indexCount, pad[3];
        float centre[3], extent[3];
        BYTE tail[0x80 - 0x70];
    };
    static_assert(offsetof(Mesh, name) == 0x38 && offsetof(Mesh, centre) == 0x58 && sizeof(Mesh) == 0x80,
        "Unexpected mesh record");

    // Flat fills use one plain white texture, or none. Anything else is artwork and keeps its shape.
    static bool Plain(BYTE* data, size_t size, uint32_t material)
    {
        const auto table = At<uint64_t>(data, size, 0x50);
        const auto strings = At<uint64_t>(data, size, 0x78);
        const auto count = At<uint16_t>(data, size, 6);
        if (!table || !strings || !count || material >= *count) { return false; }
        uint64_t at = *table;
        for (uint32_t i = 0; ; ++i)
        {
            const auto counts = At<BYTE>(data, size, at + 0x320, 2);
            if (!counts) { return false; }
            if (i < material)
            {
                at += 0x328 + 32 * (counts[0] + counts[1]);
                continue;
            }
            for (int n = 0; n < counts[0]; ++n)
            {
                const auto value = At<BYTE>(data, size, at + 0x328 + n * 32, 32);
                if (!value) { return false; }
                if (*reinterpret_cast<uint16_t*>(value + 18)) { continue; }
                static constexpr char flat[] = "eff_etc_03";
                const auto name = At<char>(data, size, *strings + *reinterpret_cast<uint64_t*>(value), sizeof(flat));
                if (!name || memcmp(name, flat, sizeof(flat))) { return false; }
            }
            return true;
        }
    }

    // These panels look plain in the file, but the game shows the title movie or the live scene on them.
    static bool ShowsPicture(const char* model, int mesh)
    {
        static constexpr struct { const char* model; int mesh; } pictures[] = {
            { "ui_digivice_screen", 0 }, { "ui_digivice_screen", 1 }, { "ui_title_logo", 3 },
            { "ui_digivice_help_tutorial", 0 }, { "ui_digivice_option_lightset", 0 }, { "ui_event_screen", 0 }
        };
        for (const auto& known : pictures)
        {
            if (mesh == known.mesh && !_stricmp(model, known.model)) { return true; }
        }
        return false;
    }

    static void EditModel(BYTE* data, size_t size, const char* model)
    {
        const auto count = At<uint16_t>(data, size, 4);
        const auto table = At<uint64_t>(data, size, 0x48);
        const auto flags = At<BYTE>(data, size, 0x30);
        // Flag 0x10 keeps the vertices in a separate file.
        if (!count || !table || !flags || *flags & 0x10) { return; }
        const auto meshes = At<Mesh>(data, size, *table, *count);
        if (!meshes) { return; }
        const bool bars = !_stricmp(model, "ui_msg_letterbox");
        // Ten times as wide as it is tall covers three 16:9 monitors side by side.
        static constexpr float reach = 5.4f;
        for (int i = 0; i < *count; ++i)
        {
            Mesh& mesh = meshes[i];
            const auto attributes = At<uint16_t>(data, size, mesh.attributes, mesh.attributeCount * 4u);
            if (!attributes || !mesh.attributeCount || !mesh.vertexCount || mesh.vertexCount > 20 || mesh.bones > 1 || mesh.stride < 12 ||
                mesh.stride % 4)
            {
                continue;
            }
            const BYTE* const vertices = At<BYTE>(data, size, mesh.vertices, size_t(mesh.stride) * mesh.vertexCount);
            // The position is always the first attribute, stored as floats.
            if (!vertices || attributes[0] != 1 || attributes[3]) { continue; }
            auto x = [&](uint32_t v) -> float* { return reinterpret_cast<float*>(data + mesh.vertices + v * mesh.stride); };
            if (bars)
            {
                for (uint32_t v = 0; v < mesh.vertexCount; ++v) { x(v)[1] = mesh.centre[1]; }
                // The same file is loaded again for every scene, so say it once.
                static uint32_t told;
                if (!(told & 1u << (i & 31))) { Log("%s: removed cutscene bar %d.", model, i); }
                told |= 1u << (i & 31);
                continue;
            }
            const float half = mesh.extent[0];
            if (std::fabs(mesh.centre[0]) > .02f || half < .955f || half >= reach || mesh.extent[1] < .2f ||
                ShowsPicture(model, i) || !Plain(data, size, mesh.material))
            {
                continue;
            }
            for (uint32_t v = 0; v < mesh.vertexCount; ++v)
            {
                float& edge = *x(v);
                if (std::fabs(edge) > half - .02f) { edge = std::copysign(reach, edge); }
            }
            mesh.extent[0] = reach;
            if (const auto bounds = At<float>(data, size, 0x20)) { *bounds = std::max(*bounds, reach); }
            Log("%s: backdrop %d widened from %.3f to %.3f each side.", model, i, half, reach);
        }
    }

    // Each piece of text has its room in bytes stored just before it.
    static void EditSizes(BYTE* data, size_t size)
    {
        if (!newWidth) { return; }
        static constexpr struct { const char* name; float ratio; } shapes[] = {
            { "16:10", 1.6f }, { "16:9", 16.f/9 }, { "21:9", 2.3888f }, { "24:10", 2.4f }, { "32:10", 3.2f },
            { "32:9", 32.f/9 }, { "48:9", 48.f/9 }
        };
        const float ratio = float(newWidth) / newHeight;
        const char* shape = nullptr;
        float best = .03f;
        for (const auto& known : shapes)
        {
            const float off = std::fabs(known.ratio / ratio - 1);
            if (off < best)
            {
                best = off;
                shape = known.name;
            }
        }
        for (int style = 0; style < 2; ++style)
        {
            const size_t length = strlen(oldSize[style]);
            for (size_t at = 4; at + 32 < size; at += 4)
            {
                if (memcmp(data + at, oldSize[style], length)) { continue; }
                char text[40];
                int used = sprintf_s(text, style ? "%d x %d" : "%dx%d", newWidth, newHeight);
                if (shape) { used += sprintf_s(text + used, sizeof(text) - used, " (%s)", shape); }
                const uint32_t room = *reinterpret_cast<uint32_t*>(data + at - 4);
                if (room > 64 || at + room > size || uint32_t(used) >= room)
                {
                    Log("No room for \"%s\" in place of %s in the resolution list text.", text, oldSize[style]);
                    return;
                }
                memset(data + at, 0, room);
                memcpy(data + at, text, used);
                Log("The resolution list shows \"%s\" in place of %s.", text, oldSize[style]);
                return;
            }
        }
    }

    static bool (*readFile)(void*, const char*, BYTE*, size_t, size_t, char, int);
    static bool Load(void* manager, const char* path, BYTE* data, size_t size, size_t offset, char direct, int mode)
    {
        const bool result = readFile(manager, path, data, size, offset, direct, mode);
        if (!result || !path || !data || offset || size < 0xA0) { return result; }
        const char* name = path;
        for (const char* c = path; *c; ++c)
        {
            if (*c == '/' || *c == '\\') { name = c + 1; }
        }
        const char* dot = strrchr(name, '.');
        if (!dot || dot - name > 60) { return result; }
        char model[64]{};
        memcpy(model, name, dot - name);
        if (!_stricmp(dot, ".geom") && *reinterpret_cast<uint32_t*>(data) == 0x13C)
        {
            Layout::Remember(data, model);
            if (!_strnicmp(model, "ui_", 3)) { EditModel(data, size, model); }
        }
        else if (!_stricmp(model, "common_message_dx11"))
        {
            EditSizes(data, size);
        }
        return result;
    }

    static void Install()
    {
        ready = InstallFeature("Backdrops and cutscene bars", { Detour(Read, &Load, &readFile) });
    }
}
