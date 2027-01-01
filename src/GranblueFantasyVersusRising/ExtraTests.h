#pragma once

// A small stand-in for the engine's objects: a window, its engine, the console class and their names.
namespace ExtraTests
{
    static BYTE objects[10][0x800];
    static const wchar_t* names[10];
    static BYTE entries[10 * 24], *blocks[1], table[0x20];
    static BYTE property[0x80];
    static const wchar_t* field;
    static BYTE *made, *madeType, *madeOwner;
    static int makes;
    enum { Player, Viewport, Engine, ConsoleType, ViewportType, Made, Input, Keys, Other, NameSlot };

    static void __fastcall Name(BYTE* at, GameList* out)
    {
        const wchar_t* text = L"";
        if (at == property + 0x28) text = field;
        for (int i = 0; i < 10; i++)
        {
            if (at == objects[i] + ObjectName && names[i]) text = names[i];
            if (i == Keys && at == objects[i]) text = L"Tilde";
        }
        out->data = (BYTE*)_wcsdup(text);
    }
    static void Free(void* data) { free(data); }
    static BYTE* MakeOne(BYTE* type, BYTE* owner)
    {
        makes++;
        madeType = type;
        madeOwner = owner;
        return made;
    }

    static void Fresh()
    {
        memset(objects, 0, sizeof(objects));
        memset(entries, 0, sizeof(entries));
        for (int i = 0; i < 10; i++)
        {
            *(int*)(objects[i] + ObjectIndex) = i;
            *(BYTE**)(entries + i * 24) = objects[i];
            names[i] = nullptr;
        }
        blocks[0] = entries;
        *(BYTE***)table = blocks;
        *(int*)(table + ObjectCount) = 10;
        ObjectTable = table;
        AppendName.at = (BYTE*)Name;
        FreeMemory.at = (BYTE*)Free;
        MakeObject.at = (BYTE*)MakeOne;
        names[ConsoleType] = L"Console";
        names[ViewportType] = L"GameViewportClient";
        names[Input] = L"Default__InputSettings";
        *(BYTE**)(objects[Player] + 0x70) = objects[Viewport];
        *(BYTE**)(objects[Viewport] + ObjectClass) = objects[ViewportType];
        *(BYTE**)(objects[Viewport] + 0x20) = objects[Engine];
        *(BYTE**)(objects[Engine] + 0x780) = objects[Viewport];
        *(BYTE**)(objects[Engine] + 0xF0) = objects[ConsoleType];
        *(BYTE**)(objects[ViewportType] + 0x50) = property;
        *(int*)(property + 0x3C) = 8;
        *(int*)(property + 0x4C) = 0x40;
        *(BYTE**)(objects[Made] + ObjectClass) = objects[ConsoleType];
        *(BYTE**)(objects[Made] + 0x20) = objects[Viewport];
        *(BYTE**)(objects[Input] + 0x130) = objects[Keys];
        *(int*)(objects[Input] + 0x138) = 1;
        made = objects[Made];
        makes = 0;
        field = L"ViewportConsole";
        Console::viewport = Console::console = Console::failed = nullptr;
    }

    static void ConsoleSlot()
    {
        BYTE*& slot = *(BYTE**)(objects[Viewport] + 0x40);

        // Made once in an offline fight, taken away outside it and made again in the next.
        Fresh();
        Console::Update(objects[Player], false);
        assert(!slot && !makes);
        Console::Update(objects[Player], true);
        Console::Update(objects[Player], true);
        assert(slot == made && makes == 1 && madeType == objects[ConsoleType] && madeOwner == objects[Viewport]);
        Console::Update(objects[Player], false);
        assert(!slot && makes == 1);
        Console::Update(objects[Player], true);
        assert(slot == made && makes == 2);

        // One the game put there itself is left alone.
        Fresh();
        slot = objects[Other];
        Console::Update(objects[Player], true);
        Console::Update(objects[Player], false);
        assert(slot == objects[Other] && !makes);

        // Anything unexpected leaves the window as it was, and is tried only once.
        for (int wrong = 0; wrong < 7; wrong++)
        {
            Fresh();
            if (wrong == 0) names[ConsoleType] = L"Actor";
            if (wrong == 1) *(int*)(property + 0x4C) = 0x48;
            if (wrong == 2) *(BYTE**)(objects[Engine] + 0x780) = objects[Other];
            if (wrong == 3) *(DWORD*)(entries + Viewport * 24 + ObjectEntryFlags) = 0x20000000;
            if (wrong == 4) made = nullptr;
            if (wrong == 5) *(BYTE**)(objects[Made] + 0x20) = objects[Other];
            if (wrong == 6) names[ViewportType] = L"Object";
            Console::Update(objects[Player], true);
            Console::Update(objects[Player], true);
            assert(!slot && makes == (wrong == 4 || wrong == 5));
        }
        ObjectTable = nullptr;
    }

    static BYTE lens[0x1400];
    static void FinishOne(BYTE*, void*) {}
    static void Lens()
    {
        float& fringe = *(float*)(lens + 0x10C4);
        float& vignette = *(float*)(lens + 0x12B8);
        for (int on = 0; on < 4; on++)
        {
            PostProcessing::removeFringe = (on & 1) != 0;
            PostProcessing::removeVignette = (on & 2) != 0;
            fringe = 1.5f;
            vignette = 0.4f;
            PostProcessing::Apply(lens);
            assert(fringe == (on & 1 ? 0 : 1.5f) && vignette == (on & 2 ? 0 : 0.4f));
        }

        // A call from anywhere but the player's view changes nothing.
        PostProcessing::finishView = FinishOne;
        fringe = vignette = 1;
        PostProcessing::FinishViewHook(lens, nullptr);
        assert(fringe == 1 && vignette == 1);
        PostProcessing::finishView = nullptr;

        // The places are taken only from code that uses them.
        static BYTE image[0x400];
        g_base = image;
        g_imageSize = sizeof(image);
        Target target = PostProcessing::FinishView;
        target.at = image;
        target.matches = 1;
        auto put = [&](int at, const char* code, int size, int place)
        {
            memcpy(image + at, code, size);
            memcpy(image + at + size, &place, 4);
        };
        put(0x85, "\x89\xB3", 2, 0x10C4);
        put(0xCE, "\x89\xB3", 2, 0x12B8);
        put(0x1AA, "\x48\x8D\x93", 3, 0xEB0);
        assert(PostProcessing::Layout(target));
        for (int at : { 0x87, 0xD0, 0x1AD })
        {
            image[at] ^= 8;
            assert(!PostProcessing::Layout(target));
            image[at] ^= 8;
        }
        g_base = nullptr;
    }

    static bool CopyAll(BYTE*, BYTE*) { makes++; return true; }
    static void DarkCorners()
    {
        // Only effects named for a vignette are left out, and only while the setting is on.
        Fresh();
        enum { Part = Player, PartType = Engine, Effect = Made, Shot = Input };
        names[PartType] = L"ParticleSystemComponent";
        names[Effect] = L"cmn_Binet";
        names[Shot] = L"gra_shot";
        field = L"Template";
        *(BYTE**)(objects[Part] + ObjectClass) = objects[PartType];
        *(BYTE**)(objects[PartType] + 0x50) = property;
        *(int*)(property + 0x4C) = 0x460;
        *(unsigned long long*)(objects[Effect] + ObjectName) = 0x100000200;
        *(unsigned long long*)(objects[Shot] + ObjectName) = 0x100000400;
        assert(FirstFieldIs(objects[Part], "ParticleSystemComponent", "Template", 0x460));
        assert(!FirstFieldIs(objects[Part], "ParticleSystemComponent", "Template", 0x468));

        BYTE emitter[0x20] = {}, copy[0x100] = {};
        *(BYTE**)(emitter + 0x18) = objects[Part];
        BYTE*& effect = *(BYTE**)(objects[Part] + 0x460);
        auto copied = Battle::copyParticles;
        Battle::copyParticles = CopyAll;
        for (int pass = 0; pass < 2; pass++)
        {
            for (int on = 0; on < 2; on++)
            {
                PostProcessing::removeVignette = on != 0;
                makes = 0;
                effect = objects[Effect];
                assert(Battle::CopyParticlesHook(emitter, copy) == !on && makes == !on);
                effect = objects[Shot];
                assert(Battle::CopyParticlesHook(emitter, copy) && makes == 1 + !on);
                effect = nullptr;
                assert(Battle::CopyParticlesHook(emitter, copy));
            }
        }
        std::thread([&] { effect = objects[Effect]; assert(!Battle::CopyParticlesHook(emitter, copy)); }).join();
        Battle::copyParticles = copied;
        ObjectTable = nullptr;
        assert(!PostProcessing::DarkensCorners(objects[Part]));
    }

    static BYTE drawingList[0x20];
    static BYTE* ReuseOne(void*, void*) { return drawingList; }
    static void DrawOne(void* renderer, void*, void*, void* window, void*, const float*, float, bool)
    {
        if (renderer != nullptr)
        {
            // A panel inside this one is drawn first and has its own size.
            const float inner[4] = { 0, 0, 100, 100 };
            DrawingLists::DrawPanelHook(nullptr, nullptr, nullptr, window, nullptr, inner, 0, false);
        }
        assert(DrawingLists::ReuseHook(nullptr, window) == drawingList);
    }
    static void WidenedPanels()
    {
        using namespace DrawingLists;
        float* kept = (float*)(drawingList + 8);
        listSize = 8;
        reuse = ReuseOne;
        drawPanel = DrawOne;
        for (void* nested : { (void*)nullptr, (void*)drawingList })
        {
            auto check = [&](float wide, float tall, float keptWide, float keptTall, float expectWide, float expectTall)
            {
                const float area[4] = { 0, 0, wide, tall };
                kept[0] = keptWide;
                kept[1] = keptTall;
                DrawPanelHook(nested, nullptr, nullptr, nullptr, nullptr, area, 0, false);
                assert(kept[0] == expectWide && kept[1] == expectTall && drawn == nullptr);
            };
            check(7680, 1106, 3840, 1660, 7680, 1660);
            check(2560, 1600, 2560, 1106, 2560, 1600);
            check(2560, 1600, 7680, 1106, 7680, 1600);
            check(2560, 1106, 7680, 1660, 7680, 1660);
            check(7680, 1106, 7680, 1106, 7680, 1106);
            check(NAN, NAN, 7680, 1106, 7680, 1106);
        }

        // Lists for the game's real windows keep their size, on this thread and on others.
        const float area[4] = { 0, 0, 7680, 1106 };
        kept[0] = kept[1] = 600;
        ReuseHook(nullptr, nullptr);
        drawn = area;
        std::thread([] { ReuseHook(nullptr, nullptr); }).join();
        drawn = nullptr;
        assert(kept[0] == 600 && kept[1] == 600);

        // Everything has to lead to the same code before anything is changed.
        static BYTE image[0x400];
        g_base = image;
        g_imageSize = sizeof(image);
        Target* all[] = { &DrawPanel, &Reuse, &KeptSize };
        for (Target* target : all) target->matches = 1;
        DrawPanel.at = image;
        Reuse.at = image + 0x300;
        KeptSize.at = image + 0x200;
        int distance = 0x300 - 0x15D - 5, place = 0x7B0;
        image[0x15D] = 0xE8;
        memcpy(image + 0x15E, &distance, 4);
        memcpy(image + 0x200 + 26, &place, 4);
        assert(Resolve() && listSize == 0x7B0);
        for (int at : { 0x15D, 0x15E, 0x21C })
        {
            image[at] ^= 1;
            assert(!Resolve());
            image[at] ^= 1;
        }
        for (Target* target : all)
        {
            target->matches = 2;
            assert(!Resolve());
            target->matches = 1;
        }
        g_imageSize = 0x15F;
        assert(!Resolve());
        for (Target* target : all)
        {
            target->matches = 0;
            target->at = nullptr;
        }
        g_base = nullptr;
    }

    static void All()
    {
        WidenedPanels();
        DarkCorners();
        ConsoleSlot();
        Lens();
    }
}
