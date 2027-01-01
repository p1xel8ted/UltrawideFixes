#pragma once

// The dark panels behind the round banners, the results screen and the rematch menu are made for a
// 3840x2160 screen. They are made larger so they reach the edges of other window shapes. Text and
// buttons keep their places in the middle 16:9.
namespace Panels
{
    Target Names = { "object names", "74 09 48 8D 05 ? ? ? ? EB 13 48 8D 0D ? ? ? ? E8 ? ? ? ? C6 05 ? ? ? ? 01 0F 10 03 4C 8D 44 24 20 48 8B C8 48 8D 54 24 30 0F" };
    static BYTE* NameBlocks;
    static const DWORD ObjectName = 0x18;

    // The game's own place and size for a part, then how much of the spare width at one side and
    // of the spare height at the top or bottom is added to each.
    struct Part
    {
        const char* screen;
        const char* name;
        float place[4];
        float side[4];
        float top[4];
        BYTE clip;
    };

    static const BYTE CutAtEdges = 1;

    static const Part Parts[] = {
        // PERFECT. Everything in the banner is drawn at 1.4 times its size and tilted.
        { "Battle_TXT_Perfect_C", "Blur_T_All", { -100, -1075, 3840, 2160 }, { 0, 0, 1.6f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "BackgroundBlur_1", { 0, 0, 3840, 2160 }, { 0, 0, 1.6f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "Dot_Pink", { 300, 1460, 2512, 2160 }, { -0.8f, 0, 0, 0 }, {} },
        { "Battle_TXT_Perfect_C", "TXT_PLYER", { 0, 0, 1600, 160 }, { 0, 0, 0.8f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "LineT_X", { 0, 0, 3840, 10 }, { 0, 0, 1.6f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "Blur_U_All", { 100, 1075, 3840, 2160 }, { 0, 0, 1.6f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "BackgroundBlur_0", { 0, 0, 3840, 2160 }, { 0, 0, 1.6f, 0 }, {} },
        { "Battle_TXT_Perfect_C", "Dot_Green", { -300, -1460, 2512, 2160 }, { 0.8f, 0, 0, 0 }, {} },
        { "Battle_TXT_Perfect_C", "TextList", { -1084, 30, 1200, 275 }, { -0.8f, 0, 0, 0 }, {} },
        { "Battle_TXT_Perfect_C", "LineU_X", { 0, 0, 3840, 10 }, { 0, 0, 1.6f, 0 }, {} },

        // WIN and LOSE. The panel is on the left, so it only grows that way.
        { "Battle_TXT_Round_Result_C", "Player", { -2399, -1080, 1210, 2160 }, { -1, 0, 1, 0 }, { 0, -1, 0, 2 } },
        { "Battle_TXT_Round_Result_C", "BackgroundBlur_0", { 0, 0, 1210, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Battle_TXT_Round_Result_C", "TXT_Player", { 740, 1172, 464, 424.7f }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 } },
        { "Battle_TXT_Round_Result_C", "Penki_Green", { 290, 0, 2048, 1024 }, { 1, 0, 0, 0 }, { 0, -1, 0, 0 } },

        // SLASH and the chip damage finish. The panel is on the right and already reaches far enough
        // that way. The tilt needs it taller.
        { "Battle_TXT_SLASH_C", "Blur_R_All", { 3030, 0, 3840, 2160 }, { 0, 0, 0, 0.5f }, {} },
        { "Battle_TXT_SLASH_C", "BackgroundBlur_0", { 0, 0, 4500, 2160 }, { 0, 0, 0, 0.5f }, {} },
        { "Battle_TXT_SLASH_C", "doto_Pink", { -1850, 205, 2512, 2160 }, { 0.5f, 0.25f, 0, 0 }, {} },
        { "Battle_TXT_SLASH_C", "TXT_01", { 0, 830, 850, 44 }, { 0, 0.25f, 0, 0 }, {} },
        { "Battle_TXT_ChipDamage_C", "Blur_R_All", { 3030, 0, 3840, 2160 }, { 0, 0, 0, 0.5f }, {} },
        { "Battle_TXT_ChipDamage_C", "BackgroundBlur_0", { 0, 0, 4500, 2160 }, { 0, 0, 0, 0.5f }, {} },
        { "Battle_TXT_ChipDamage_C", "doto_Pink1", { -1850, 205, 2512, 2160 }, { 0.5f, 0.25f, 0, 0 }, {} },

        // DOUBLE K.O. Both panels are held by the corner nearest the middle and grow outwards.
        { "Battle_TXT_DoubleKO_C", "BG_L", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "BackgroundBlur_L", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "BG_L_Border", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "LINE_L1", { 0, 0, 10, 2160 }, { 0, 0, 0, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "LINE_L2", { 0, 0, 3840, 10 }, { 0, 0, 1, 0 }, {} },
        { "Battle_TXT_DoubleKO_C", "BG_R", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "BackgroundBlur_R", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "BG_R_Border", { 0, 0, 3840, 2160 }, { 0, 0, 1, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "LINE_R1", { 0, 0, 10, 2160 }, { 0, 0, 0, 1 }, {} },
        { "Battle_TXT_DoubleKO_C", "LINE_R2", { 0, 0, 3840, 10 }, { 0, 0, 1, 0 }, {} },

        // TIME'S UP. Each half swings round from the middle of the screen like a clock hand, so it has to
        // reach the sides while it is upright too.
        { "Battle_TXT_Timeup_C", "BG_L", { -960, 0, 1920, 2160 }, { -0.5f, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Battle_TXT_Timeup_C", "BackgroundBlur_L", { 0, 0, 2200, 4500 }, { 0, 0, 1, 2 }, {} },
        { "Battle_TXT_Timeup_C", "dot_Green_R", { 0, 0, 2200, 4500 }, { 0, 0, 1, 2 }, {} },
        { "Battle_TXT_Timeup_C", "Dot_Green", { -2200, -1170, 2512, 2160 }, { 1, -1, 0, 0 }, { 0, -1, 0, 0 } },
        { "Battle_TXT_Timeup_C", "Line_L", { 0, 0, 10, 2200 }, { 0, 0, 0, 1 }, {} },
        { "Battle_TXT_Timeup_C", "BG_R", { 960, 0, 1920, 2160 }, { 0.5f, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Battle_TXT_Timeup_C", "BackgroundBlur_R", { 0, 0, 2200, 4500 }, { 0, 0, 1, 2 }, {} },
        { "Battle_TXT_Timeup_C", "dot_Pink_R", { 0, 0, 2200, 4500 }, { 0, 0, 1, 2 }, {} },
        { "Battle_TXT_Timeup_C", "Dot_Pink", { 2200, 1170, 2512, 2160 }, { -1, 1, 0, 0 }, { 0, 1, 0, 0 } },
        { "Battle_TXT_Timeup_C", "Line_R", { 0, 0, 10, 2200 }, { 0, 0, 0, 1 }, {} },
        // The ring is cut out of a pale picture that only just covers 16:9, so it grows with the window.
        { "Battle_TXT_Timeup_C", "TIMEUP_BG_00", { 0, 0, 2048, 1024 }, { 0, 0, 1.0667f, 0.5333f }, { 0, 0, 1.8963f, 0.9481f } },

        // DRAW
        { "Battle_TXT_Draw_C", "BackgroundBlur_0", { 0, 0, 3900, 4000 }, { 1, 0.5f, 2, 1 }, {} },
        { "Battle_TXT_Draw_C", "Dot_Pink", { 0, 0, 2512, 2160 }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 } },
        { "Battle_TXT_Draw_C", "Dot_Green", { 0, 0, 2512, 2160 }, { -1, 0, 0, 0 }, { 0, -1, 0, 0 } },
        { "Battle_TXT_Draw_C", "Line_00", { 0, 250, 6000, 10 }, { 0, 0, 2.2f, 0 }, {} },

        // Results after a fight, for one player and for two.
        { "Result_Layout_C", "BackgroundBlur_0", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "Border_Result_All", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "BG1", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "BG3_Pink", { 200, -180, 3522, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "BG3_Green", { -230, 300, 3522, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "BG2_L", { 0, 0, 2500, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "BG2_R", { 0, 0, 1200, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_1POnly_Layout_C", "Top_BG", { 0, 0, 3840, 232 }, { 0, 0, 2, 0 }, {} },
        { "Result_1POnly_Layout_C", "BG_Top_Pink", { 300, 0, 3670, 232 }, { 0, 0, 1, 0 }, {} },
        { "Result_1POnly_Layout_C", "BG_Bottom_Green", { 0, 0, 3370, 232 }, { 0, 0, 1, 0 }, {} },
        // Loose chains are left lying just outside 16:9, so these two still end there.
        { "Result_1POnly_Layout_C", "OKbutton_BG_All", { 0, 0, 3840, 2160 }, {}, {}, CutAtEdges },
        { "Result_1POnly_Layout_C", "OKbutton_All", { 0, 0, 3840, 2160 }, {}, {}, CutAtEdges },
        { "Result_VS_Layout_C", "Border_0", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "BG1", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "BG3_Pink", { 200, -180, 3522, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "BG3_Green", { -230, 300, 3522, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "BG2_L", { 0, 0, 2500, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "BG2_R", { 0, 0, 1200, 2160 }, { 0, 0, 1, 0 }, { 0, 0, 0, 2 } },
        { "Result_VS_Layout_C", "Top_BG", { 0, 0, 3840, 232 }, { 0, 0, 2, 0 }, {} },
        { "Result_VS_Layout_C", "BG_Top_Pink", { 300, 0, 3670, 232 }, { 0, 0, 1, 0 }, {} },
        { "Result_VS_Layout_C", "BG_Bottom_Green", { 0, 0, 3370, 232 }, { 0, 0, 1, 0 }, {} },
        { "Result_VS_Layout_C", "OKbutton_BG_All", { 0, 0, 3840, 2160 }, {}, {}, CutAtEdges },
        // This one is stretched over its parent, so the numbers are margins.
        { "Result_VS_Layout_C", "OKbutton_All", { 0, 0, 0, 0 }, { 1, 0, 1, 0 }, { 0, 1, 0, 1 }, CutAtEdges },

        // Rematch menu. The numbers for the blur are margins too.
        { "ReturnMenu_Layout_C", "Black", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 } },
        { "ReturnMenu_Layout_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
    };

    static MenuHandle g_open[16];
    static int g_next;

    static void NameOf(BYTE* object, char (&name)[96])
    {
        name[0] = '\0';
        if (!object) return;
        DWORD index = *(DWORD*)(object + ObjectName);
        int number = *(int*)(object + ObjectName + 4);
        BYTE* block = ((BYTE**)(NameBlocks + 0x10))[index >> 16];
        if (!block) return;
        BYTE* entry = block + (index & 0xFFFF) * 2;
        WORD header = *(WORD*)entry;
        int length = header >> 6;
        if ((header & 1) != 0 || length > 80) return;
        memcpy(name, entry + 2, length);
        name[length] = '\0';
        if (number > 0) sprintf_s(name + length, sizeof(name) - length, "_%d", number - 1);
    }

    static bool Is(BYTE* object, const char* kindName)
    {
        char name[96];
        for (BYTE* kind = *(BYTE**)(object + ObjectClass); kind; kind = *(BYTE**)(kind + ClassParent))
        {
            NameOf(kind, name);
            if (strcmp(name, kindName) == 0) return true;
        }
        return false;
    }

    struct Fit
    {
        float side, top;
        bool seen;
        int changed, left;
    };

    static void FitPart(BYTE* slot, const char* screen, Fit& fit)
    {
        char name[96];
        BYTE* widget = *(BYTE**)(slot + SlotContent);
        NameOf(widget, name);
        for (const Part& part : Parts)
        {
            if (strcmp(part.screen, screen) != 0 || strcmp(part.name, name) != 0) continue;
            float* now = (float*)(slot + SlotLayout);
            for (int i = 0; i < 4 && !fit.seen; i++)
            {
                if (fabsf(now[i] - part.place[i]) < 1) continue;
                Log("%s: %s left alone, it is at %.1f %.1f %.1f %.1f instead of %.1f %.1f %.1f %.1f", screen, name,
                    now[0], now[1], now[2], now[3], part.place[0], part.place[1], part.place[2], part.place[3]);
                fit.left++;
                return;
            }

            float wanted[4];
            for (int i = 0; i < 4; i++) wanted[i] = part.place[i] + part.side[i] * fit.side + part.top[i] * fit.top;
            ((void (*)(BYTE*, float*))(SetSlotOffsets.at))(slot, wanted);
            if (part.clip) ((void (*)(BYTE*, BYTE))(SetClipping.at))(widget, fit.side > 0 || fit.top > 0 ? part.clip : 0);
            fit.changed++;
            return;
        }
    }

    static void Walk(BYTE* widget, const char* screen, Fit& fit, int depth)
    {
        if (!widget || depth > 24) return;
        if (Is(widget, "UserWidget"))
        {
            char inner[96];
            NameOf(*(BYTE**)(widget + ObjectClass), inner);
            BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
            BYTE* root = tree ? *(BYTE**)(tree + TreeRoot) : nullptr;
            // The round banners cut themselves off at 16:9.
            if (root && strncmp(inner, "Battle_TXT_", 11) == 0)
            {
                ((void (*)(BYTE*, BYTE))(SetClipping.at))(root, fit.side > 0 || fit.top > 0 ? 0 : 1);
            }
            Walk(root, inner, fit, depth + 1);
            return;
        }
        if (!Is(widget, "PanelWidget")) return;

        bool canvas = IsA(widget, CanvasClass);
        BYTE** slots = *(BYTE***)(widget + PanelSlots);
        int count = *(int*)(widget + PanelSlots + 8);
        for (int i = 0; slots && i < count; i++)
        {
            if (!slots[i]) continue;
            if (canvas) FitPart(slots[i], screen, fit);
            Walk(*(BYTE**)(slots[i] + SlotContent), screen, fit, depth + 1);
        }
    }

    static void FitScreen(BYTE* widget, const char* screen, bool seen)
    {
        LONG width = g_windowWidth, height = g_windowHeight;
        if (width <= 0 || height <= 0) return;
        float aspect = (float)width / height;
        Fit fit = {};
        fit.seen = seen;
        // Slightly past the edge, since the 16:9 area is rounded to whole pixels.
        const float spare = 16;
        if (aspect > MenuAspect * 1.005f) fit.side = (2160 * aspect - 3840) / 2 + spare;
        if (aspect < MenuAspect * 0.995f) fit.top = (3840 / aspect - 2160) / 2 + spare;
        Walk(widget, screen, fit, 0);
        Log("%s: %d panels sized for %ldx%ld, %.0f more at each side and %.0f more above and below, %d left alone",
            screen, fit.changed, width, height, fit.side, fit.top, fit.left);
    }

    static void Opened(BYTE* widget)
    {
        if (!NameBlocks) return;
        char screen[96];
        NameOf(*(BYTE**)(widget + ObjectClass), screen);
        bool known = false;
        for (const Part& part : Parts) known = known || strcmp(part.screen, screen) == 0;
        if (!known) return;

        MenuHandle handle = { widget, *(int*)(widget + ObjectIndex) };
        for (MenuHandle& open : g_open)
        {
            if (open.widget != handle.widget || open.index != handle.index) continue;
            FitScreen(widget, screen, true);
            return;
        }
        FitScreen(widget, screen, false);
        g_open[g_next] = handle;
        g_next = (g_next + 1) % _countof(g_open);
    }

    static void Resized()
    {
        for (MenuHandle& open : g_open)
        {
            if (!open.widget) continue;
            if (!StillThere(open))
            {
                open = {};
                continue;
            }
            char screen[96];
            NameOf(*(BYTE**)(open.widget + ObjectClass), screen);
            FitScreen(open.widget, screen, true);
        }
    }

    static void Install()
    {
        NameBlocks = Found(Names) ? AddressIn(Names, 5) : nullptr;
        if (NameBlocks && AddressIn(Names, 14) != NameBlocks) NameBlocks = nullptr;
        Log(NameBlocks ? "Banner, results and rematch panels: on" : "Banner, results and rematch panels: off, the list of object names was not found");
    }
}
