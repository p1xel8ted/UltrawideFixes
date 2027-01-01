#pragma once

// The backgrounds of the round banners, the results, character select and a few other screens are made
// for a 3840x2160 screen. They are made larger so they reach the edges of other window shapes. Text
// and buttons keep their places in the middle 16:9.
namespace Panels
{
    Target Names = { "object names", "74 09 48 8D 05 ? ? ? ? EB 13 48 8D 0D ? ? ? ? E8 ? ? ? ? C6 05 ? ? ? ? 01 0F 10 03 4C 8D 44 24 20 48 8B C8 48 8D 54 24 30 0F" };
    static BYTE* NameBlocks;
    static const DWORD ObjectName = 0x18;

    // The loading screen has a widget of its own, which the engine draws without adding it to the screen.
    Target ShowLoading = { "loading screen", "48 8B C4 55 53 48 8D 68 98 48 81 EC ? ? ? ? 48 83 79 50 00 48 8B D9 0F 84 ? ? ? ? 48 83 79 58 00 0F 84" };
    static const DWORD LoadingWidget = 0x28;
    static void (*g_showLoading)(BYTE* screen);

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
    // For a part the game cuts at 16:9 that has something reaching past it.
    static const BYTE NotCut = 0xFF;
    // For a picture with black bars that are only wanted at 16:9. It is made so large that only its middle shows.
    static const BYTE BarsOutside = 0xFE;
    // For pictures that keep their own height when the part around them is made taller.
    static const BYTE Taller = 0xFD;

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

        // Names screen before a fight. The bands and portraits hang from the top and bottom of these two.
        { "VSimfo_PlayerInfo_Layout_C", "Player", { 0, 0, 3840, 2160 }, {}, { 0, 0, 0, 2 } },
        { "VSimfo_PlayerInfo_Layout_C", "CanvasPanel_3", { 0, 0, 3840, 2160 }, {}, { 0, 0, 0, 2 } },
        { "VSimfo_PlayerInfo_Layout_C", "Cinesco_Up", { 0, 0, 3840, 380 }, { 0, 0, 2, 0 }, {} },
        { "VSimfo_PlayerInfo_Layout_C", "Cinesco_Under", { 0, 0, 3840, 380 }, { 0, 0, 2, 0 }, {} },

        // POSITIVE, NEGATIVE and DANGER are drawn for the corner of the screen, so they go to the window's corner.
        { "00_Allset_Hud_Gauge_C", "Announce_1P", { 0, -30, 2270, 950 }, { -1, 0, 0, 0 }, {} },
        { "00_Allset_Hud_Gauge_C", "Announce_2P", { 0, -30, 2270, 950 }, { 1, 0, 0, 0 }, {} },

        // Player select
        { "BP_QuadrantWindow_C", "Black", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "BP_QuadrantWindow_C", "Image_0", { -1492, -1650, 4384, 3276 }, { -1, 0, 0, 0 }, {}, ClipToBoundsWithoutIntersecting },
        { "BP_QuadrantWindow_C", "Image_51", { 586.3f, 783.9f, 4384, 3276 }, { 1, 0, 0, 0 }, {}, ClipToBoundsWithoutIntersecting },
        { "BP_QuadrantWindow_C", "Image_73", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },

        // Character select. The red and blue sides grow outwards, and the lettering goes out with them.
        { "3D_CSelect_Layout_C", "bg_black", { 0, 0, 3840, 2160 }, { -1, 0, 2, 0 }, { 0, -1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BackgroundBlur_0", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BackgroundBlur_1", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "S5", { 0, 0, 3840, 2160 }, {}, {}, NotCut },
        { "3D_CSelect_Layout_C", "BG01_Noize", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG02_Pink", { 3157, 0, 6000, 2160 }, {}, { 0, -1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG02_Green", { -3157, 0, 6000, 2160 }, {}, { 0, 1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG03_Black", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG04_Light1", { 0, 0, 3000, 1000 }, {}, { 0, -1, 0, 0 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG05_Light2", { 0, 0, 1410, 2160 }, {}, { 0, -1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "BG06_1P", { -7, 0, 1243, 2160 }, { -1, 0, 1, 0 }, { 0, 1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "Bg06_2P", { 7, 0, 1243, 2160 }, { 1, 0, 1, 0 }, { 0, 1, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "Image_70", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "3D_CSelect_Layout_C", "Out_Shadow", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "CSelect_Player_C", "Catchphrase_1P", { -403, 0, 261, 2160 }, { -1, 0, 0, 0 }, {} },
        { "CSelect_Player_C", "Catchphrase_2P", { -403, 0, 261, 2160 }, { -1, 0, 0, 0 }, {} },
        { "CSelect_Layout_C", "Frame_Bottom", { 0, 0, 3840, 1024 }, { 0, 0, 2, 0 }, { 0, 1, 0, 1 }, ClipToBoundsWithoutIntersecting },

        // Pause menu. The torn columns run from the top of the window to the bottom.
        { "SMenu_Layout_C", "BackgroundBlur_0", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "SMenu_Item_Main_All_C", "HorizontalBox_1", { 398, 0, 2170, 2170 }, {}, {}, Taller },
        { "SMenu_Item_Main_All_C", "CanvasPanel_1", { 398, 0, 2170, 2170 }, {}, { 0, 0, 0, 2 } },
        { "SMenu_Item_Main_All_C", "Glad_01", { -486, 0, 1142, 2380 }, {}, { 0, 0, 0, 2 } },
        { "SMenu_Item_Main_All_C", "HorizontalBox_0", { 1430, 0, 2170, 2170 }, {}, {}, Taller },

        // Loading screen. It turns white before a fight, with black bars above and below.
        { "Xrd3_load_C", "CinemaScope", { 0, 0, 3840, 2160 }, {}, {}, BarsOutside },

        // The band behind a tutorial's instructions.
        { "Allset_Tutorial_InputWindow_C", "BG_AccentGuide", { 0, 0, 3860, 320 }, { 0, 0, 2, 0 }, {} },

        // Question windows and the command list. The blurs and the command list use margins.
        { "CommonDialogWindow_C", "BG", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
        { "CommonDialogWindow_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "CL_Layout_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "CL_Layout_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "CL_Layout_C", "BG_Top", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, 0 } },
        { "CL_Layout_C", "Top_Motif", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, 0 } },
        { "CL_Layout_C", "Nami_Mask", { -3840, 210, 162, 420 }, { -1, 0, 0, 0 }, {} },
        { "CL_Layout_C", "CL_Movie", { 1180, 0, 1090, 1400 }, {}, { 0, 1, 0, 0 } },
        { "CL_Movie_C", "Movie", { 0, 0, 1200, 1740 }, {}, { 0, 0, 0, 1 } },

        // The strip with the button hints. The other half of it is done in Walk.
        { "Xrd3_HelpGuide_C", "TextWrapper_BG", { 0, 0, 3840, 100 }, { 0, 0, 2, 0 }, {} },

        // Button settings, and the windows opened from the pause menu in Training. All margins.
        { "ButtonSettings_C", "Image_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "ButtonSettings_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_Load_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_Load_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_Save_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_RecordingSettings_Save_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_ReversalSettings_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_ReversalSettings_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "ReversalSettings_ActionSelectWindow_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "ReversalSettings_ActionSelectWindow_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Settings_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Settings_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Load_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Load_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Save_C", "bg_black", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "Allset_Training_ComboRecipe_Save_C", "BackgroundBlur_0", { 0, 0, 0, 0 }, { -1, 0, -1, 0 }, { 0, -1, 0, -1 }, ClipToBoundsWithoutIntersecting },
        { "CommonListWindow_Window_C", "BG", { 0, 0, 3840, 2160 }, { 0, 0, 2, 0 }, { 0, 0, 0, 2 }, ClipToBoundsWithoutIntersecting },
    };

    static MenuHandle g_open[48];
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

    // The command list slides its header in, and the game sets these parts back to 16:9 while it does.
    struct Sliding
    {
        BYTE* slot;
        float wrote[4], added[4];
    };
    static Sliding g_sliding[8];
    static int g_slidingCount;
    static MenuHandle g_slidingScreen;
    static void (*g_setSlotOffsets)(BYTE*, float*);

    static void SetSlotOffsetsHook(BYTE* slot, float* offsets)
    {
        for (int i = 0; i < g_slidingCount; i++)
        {
            Sliding& part = g_sliding[i];
            if (part.slot != slot) continue;
            if (!StillThere(g_slidingScreen))
            {
                g_slidingCount = 0;
                break;
            }
            for (int side = 0; side < 4; side++)
            {
                // A side the game is not moving comes back with the spare width already in it.
                if (fabsf(offsets[side] - part.wrote[side]) > 0.01f) part.wrote[side] = offsets[side] + part.added[side];
            }
            g_setSlotOffsets(slot, part.wrote);
            return;
        }
        g_setSlotOffsets(slot, offsets);
    }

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
            if (strcmp(screen, "CL_Layout_C") == 0 && g_slidingCount < _countof(g_sliding))
            {
                Sliding& sliding = g_sliding[g_slidingCount++];
                sliding.slot = slot;
                for (int i = 0; i < 4; i++)
                {
                    sliding.wrote[i] = wanted[i];
                    sliding.added[i] = wanted[i] - part.place[i];
                }
            }
            bool resized = fit.side > 0 || fit.top > 0;
            if (part.clip == BarsOutside || part.clip == Taller)
            {
                float scale[] = { 1, 1 };
                if (part.clip == Taller) scale[1] = (2160 + 2 * fit.top) / 2160;
                else if (resized) scale[0] = scale[1] = 4;
                ((void (*)(BYTE*, unsigned __int64))(SetWidgetScale.at))(widget, *(unsigned __int64*)scale);
                fit.changed++;
                return;
            }
            BYTE clip = part.clip == NotCut ? (resized ? 0 : CutAtEdges) : (resized ? part.clip : 0);
            if (part.clip) ((void (*)(BYTE*, BYTE))(SetClipping.at))(widget, clip);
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
            // So does the pause menu. Its closed windows wait just outside 16:9, so the sides stay cut.
            if (root && strcmp(inner, "SMenu_Layout_C") == 0)
            {
                ((void (*)(BYTE*, BYTE))(SetClipping.at))(root, fit.top > 0 ? 0 : 1);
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
            // Character select cuts its fighters and chains off at 16:9 here.
            if (!canvas && depth == 2 && strcmp(screen, "3D_CSelect_Layout_C") == 0)
            {
                ((void (*)(BYTE*, BYTE))(SetClipping.at))(*(BYTE**)(slots[i] + SlotContent), fit.side > 0 || fit.top > 0 ? 0 : 1);
            }
            if (!canvas && strcmp(screen, "Xrd3_HelpGuide_C") == 0)
            {
                char name[96];
                NameOf(*(BYTE**)(slots[i] + SlotContent), name);
                float scale[] = { (3840 + 2 * fit.side) / 3840, 1 };
                if (strcmp(name, "GuideBG") == 0)
                {
                    ((void (*)(BYTE*, unsigned __int64))(SetWidgetScale.at))(*(BYTE**)(slots[i] + SlotContent), *(unsigned __int64*)scale);
                    fit.changed++;
                }
            }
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
        if (strcmp(screen, "CL_Layout_C") == 0)
        {
            g_slidingScreen = { widget, *(int*)(widget + ObjectIndex) };
            g_slidingCount = 0;
        }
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
        // A screen that is gone gives up its place first.
        for (int i = 0; i < _countof(g_open); i++)
        {
            int place = (g_next + i) % _countof(g_open);
            if (g_open[place].widget && StillThere(g_open[place])) continue;
            g_next = place;
            break;
        }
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

    static void ShowLoadingHook(BYTE* screen)
    {
        g_showLoading(screen);
        BYTE* widget = *(BYTE**)(screen + LoadingWidget);
        if (widget) Opened(widget);
    }

    static void Install()
    {
        NameBlocks = Found(Names) ? AddressIn(Names, 5) : nullptr;
        if (NameBlocks && AddressIn(Names, 14) != NameBlocks) NameBlocks = nullptr;
        Log(NameBlocks ? "Screen backgrounds: on" : "Screen backgrounds: off, the list of object names was not found");
        bool loading = NameBlocks && Found(ShowLoading) && Hook(ShowLoading, &ShowLoadingHook, &g_showLoading);
        Log("Loading screen without bars: %s", loading ? "on" : "off");
        bool sliding = NameBlocks && Found(SetSlotOffsets) && Hook(SetSlotOffsets, &SetSlotOffsetsHook, &g_setSlotOffsets);
        Log("Full width command list header while it slides in: %s", sliding ? "on" : "off");
    }
}
