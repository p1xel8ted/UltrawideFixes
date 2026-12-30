#pragma once
#include <vector>

// The game's wrapper keeps each page of code shut or scrambled until the game first runs it.
// Search only the pages that have opened or changed since the last look.
class OpenCode
{
    std::vector<ULONGLONG> searched;

    static ULONGLONG Sample(const BYTE* page)
    {
        ULONGLONG sum = 1;
        for (int at = 0; at < 4096; at += 128)
        {
            sum = (sum ^ *reinterpret_cast<const ULONGLONG*>(page + at)) * 0x100000001B3;
        }
        return sum;
    }

    static void Look(Target& target, BYTE* from, BYTE* to)
    {
        NativePattern pattern;
        if (ParsePattern(target, pattern)) return;
        Target found = { target.name, target.bytes };
        ScanPattern(found, pattern, from, to);
        // The edges are searched twice, so the same place can turn up again.
        if (!found.matches || (found.matches == 1 && found.at == target.at)) return;
        target.matches += found.matches;
        target.at = found.at;
        if (Found(target)) Log("Found \"%s\" at +0x%llX.", target.name, (unsigned long long)(target.at - g_base));
        else Log("\"%s\" now has %d matches and cannot be used.", target.name, target.matches);
    }

public:
    void Search(Target* const* targets, size_t count)
    {
        IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
        g_imageSize = headers->OptionalHeader.SizeOfImage;
        IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
        for (int i = 0; i < headers->FileHeader.NumberOfSections; ++i, ++section)
        {
            if (memcmp(section->Name, ".text\0\0\0", 8)) continue;
            BYTE* const start = g_base + section->VirtualAddress;
            const size_t pages = (section->Misc.VirtualSize + 4095) / 4096;
            if (searched.empty()) searched.resize(pages);

            std::vector<bool> open(pages);
            for (size_t page = 0; page < pages;)
            {
                MEMORY_BASIC_INFORMATION region;
                if (!VirtualQuery(start + page * 4096, &region, sizeof(region))) return;
                const size_t next = min(pages, size_t((BYTE*)region.BaseAddress + region.RegionSize - start) / 4096);
                if (next <= page) return;
                const bool readable = ReadableImageRange(start + page * 4096 - g_base, 1);
                for (; page < next; ++page) open[page] = readable;
            }

            std::vector<bool> fresh(pages);
            for (size_t page = 0; page < pages; ++page)
            {
                if (!open[page]) continue;
                const ULONGLONG sample = Sample(start + page * 4096);
                fresh[page] = sample != searched[page];
                searched[page] = sample;
            }

            for (size_t page = 0; page < pages; ++page)
            {
                if (!fresh[page]) continue;
                const size_t first = page;
                while (page < pages && fresh[page]) ++page;
                // A pattern can run across the edge into a page that was open before.
                BYTE* from = start + first * 4096 - (first && open[first - 1] ? 127 : 0);
                BYTE* to = start + page * 4096 + (page < pages && open[page] ? 127 : 0);
                for (size_t t = 0; t < count; ++t) Look(*targets[t], from, to);
            }
        }
    }
};
