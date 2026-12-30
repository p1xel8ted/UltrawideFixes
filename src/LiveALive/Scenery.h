#pragma once

// Each source names an actor, mesh and material, then its measured position and scale.
// The following rows place the new pieces in world space with the same rotation unless mirrored.
static const char* Plan(Set& set, BYTE* level)
{
    if (Named(level, "07Bakuma_000OdeCastle01_Env_Far_opt"))
    {
        // The sloping face ends just beyond the last lattice window.
        for (int i = 0; i < 8; ++i)
            set.AddTiles("SM_PlaneVt", "SM_Cmn_Plane_PivotEdge", "MI_Bakuma_OdeCastle01_StoneWallTileA2_Opt",
                { 1653, -233.762f, -600.001f, 11.625f, 3.625f, 1 },
                { { 1653, -1396.f - 1200*i, -600, 12, 3.625f, 1 } });

        // Groups of elms break up the long stretches of wall and follow the water's edge.
        auto elm = [&](float x, float y, float z, float s)
        {
            set.AddTiles("SM_TR_TreeTrunkTallB33", "SM_TR_TreeTrunkTallC", "MI_American_ElmBranches_editB_02_Opt",
                { 1669.851f, -918.898f, -692.603f, 1.52f, 1.615f, .56f },
                { { x, y, z, 1.52f*s, 1.615f*s, .8f*s } });
            set.AddTiles("SM_TR_TreeLeafGpA902", "SM_TR_TreeLeafGpA_Opt", "MI_Bakuma_OdeCastle01_TreeBkGum_Leaf01_resize17",
                { 2130.622f, 1362.755f, -461.266f, .4f, .425f, .35f },
                { { x, y, z+265*s, .85f*s, .91f*s, .64f*s },
                  { x+35*s, y-135*s, z+192*s, .65f*s, -.8f*s, .6f*s },
                  { x+40*s, y+120*s, z+170*s, .73f*s, .77f*s, .55f*s },
                  { x+95*s, y-34*s, z+157*s, .74f*s, -.92f*s, .46f*s } });
        };
        elm(1590, -1590, -566, 1.15f);
        elm(1610, -2070, -580, 1.72f);
        elm(1660, -2380, -570, 1.23f);
        elm(1630, -3630, -585, 1.89f);
        elm(1600, -4050, -620, 1.35f);
        elm(1630, -5290, -595, 1.38f);
        elm(1600, -5800, -600, 1.93f);
        elm(1620, -6340, -620, 1.54f);
        elm(1610, -8070, -630, 1.78f);
        elm(1620, -8520, -615, 1.6f);
        elm(2040, 2760, -550, 1.21f);
        elm(2010, 3080, -565, 1.55f);
        elm(1930, 3550, -635, 1.12f);
        elm(2010, 4950, -580, 1.71f);
        elm(2020, 5380, -575, 1.34f);
        elm(1900, 6940, -650, 1.78f);
        elm(1910, 7520, -630, 1.32f);
        elm(1870, 9200, -620, 1.86f);

        // Set the far trunks behind the parapets. The wall conceals the roots even
        // when the camera looks down over the gate at maximum FOV.
        elm(-820, -1760, 62, 1.45f);
        elm(-740, -2070, 48, 1.18f);
        elm(-790, -3700, 28, 1.44f);
        elm(-750, -5240, 75, 1.55f);
        elm(-1120, 3550, -166, 1.48f);
        elm(-1150, 4130, -166, 1.47f);
        elm(-1150, 5740, -135, 1.67f);
        elm(-1100, 7400, -185, 1.43f);

        // Keep the thin strands separate from the cloud bank around the moon.
        set.AddTiles("SM_cloudPlane28", "SM_cloudPlane12", "MI_Bakuma_RTOC_CloudPlane_Far",
            { -116991.477f, -18290.895f, 14694.434f, 50, 50, 50 },
            { { -128000, 43600, 13800, 69, -78, 45 }, { -126000, 89800, 15500, 74, 96, 48 },
              { -127000, -41000, 13450, 68, -81, 45 }, { -134000, -87200, 13600, 76, 89, 55 } });
        set.AddTiles("SM_cloudPlane19", "SM_cloudPlane12", "MI_Bakuma_RTOC_CloudPlaneA",
            { -121841.469f, 23839.203f, 17344.434f, 35.875f, 35.875f, 35.875f },
            { { -126000, 62800, 11900, 45, -49, 31 }, { -130000, -64000, 17800, 53, -60, 47 } });
        return "Ode Castle rampart and clouds";
    }
    if (Named(level, "07Bakuma_000OdeCastle01_Env_opt"))
    {
        // The moat lies between the approach and the far bank. The walkable path drops below
        // water level near the lantern, so keep the foreground water outside the path.
        set.AddTiles("Plane360", "Plane", "MI_Bakuma_OdeCastle01_LakeA",
            { 227, 2293, -700, 20, 40, 1 },
            { { 227, 6293, -700, 20, 40, 1 }, { 227, 10293, -700, 20, 40, 1 },
              { 227, 14293, -700, 20, 40, 1 }, { -1773, 6300, -700, 20, 80, 1 },
              { 1547, 7150, -700, 6.4f, 114, 1 }, { 6500, 0, -1020, 105, 260, 1 } });
        // The left end of the original bank turns away from the camera at the waterfall.
        set.AddTiles("SM_LucretiaForest_CliffA156", "SM_LucretiaForest_CliffA", "MI_Bakuma_OdeCastle01_CliffA2_Opt",
            { 2298.886f, 1367.667f, -1015, 7.125f, 1.625f, 4.625f },
            { { 2225, 2740, -1030, 8.7f, 1.95f, 4.9f }, { 2110, 3800, -1025, 8.7f, 1.8f, 4.3f },
              { 2230, 4860, -1030, 8.7f, 2, 5.2f }, { 2140, 5920, -1040, 8.7f, 1.85f, 4.4f },
              { 2170, 6950, -1100, 8.7f, 2, 5.3f }, { 2080, 7990, -1080, 8.7f, 2, 5 },
              { 2020, 9090, -1120, 8.7f, 2, 5.1f }, { 2100, 10190, -1000, 8.7f, 2, 4.2f },
              { 1670, -1850, -1030, 8.7f, 1.9f, 4.5f }, { 1800, -2850, -1100, 8.7f, 2, 5.1f },
              { 1750, -3880, -1090, 8.7f, 2, 4.7f }, { 1730, -4950, -1000, 8.7f, 2, 4 },
              { 1640, -6030, -1050, 8.7f, 2, 4.2f }, { 1760, -7090, -1050, 8.7f, 2, 4.7f },
              { 1740, -8140, -1000, 8.7f, 2, 4.1f }, { 1640, -9200, -1000, 8.7f, 2, 4.3f },
              { 1740, -10250, -1000, 8.7f, 2, 4.1f } });
        auto stone = [&](float x, float y, float z, int spans, float width = 1300)
        {
            for (int i = 0; i < spans; ++i)
                set.AddTiles("SM_PlaneVt152", "SM_Cmn_Plane_PivotEdge", "MI_Bakuma_OdeCastle01_StoneWallTileA_Opt",
                    { -485, 1350, -250, 2, 6.5f, 1 },
                    { { x, y + width*i, z, width/100, (z + 1210)/100, 1 } });
        };
        stone(-820, 3170, -99, 8);
        stone(-485, -13070, 155, 9);
        // The original stonework includes a bridge. Support the distant roofs with plain
        // retaining walls instead, stepping down towards the ends of the moat.
        stone(-2340, 3340, 295, 5);
        stone(-2340, 9840, 445, 4);
        stone(-1980, -15150, 285, 7, 1950);
        stone(-4520, 4100, 590, 8, 1950);
        stone(-4440, -18100, 560, 8, 1950);
        stone(-2000, 15600, 80, 3, 1750);
        stone(-1990, -19750, 100, 3, 1750);

        // The cap on each lower wall marks the terrace where the trees and galleries sit.
        set.AddTiles("SM_Bakuma_OdeCastle_StoneBoardA34", "SM_Bakuma_OdeCastle_StoneBoardA", "MI_Bakuma_OdeCastle01_StoneStairA_Opt",
            { -1997.049f, -349.479f, 90, 1, .7f, 1.3f },
            { { -845, 3170, -136, 6, 2.6f, 2.5f }, { -845, 4370, -136, 6, 2.6f, 2.5f },
              { -845, 5570, -136, 6, 2.6f, 2.5f }, { -845, 6770, -136, 7, 2.6f, 2.5f },
              { -510, -5670, 118, 7, 2.6f, 2.5f }, { -510, -4270, 118, 7, 2.6f, 2.5f },
              { -510, -2870, 118, 7.5f, 2.6f, 2.5f } });

        // Small outcrops in the moat at the foot of each bank.
        set.AddTiles("SM_Genshi_Cave_StoneGpA90", "SM_Genshi_Cave_StoneGpA", "MI_Bakuma_OdeCastle_Cave_StoneGpA_Opt",
            { -2774.574f, -439.172f, 85.939f, 1.625f, 1.5f, 1.25f },
            { { 2520, 2930, -1080, 4, 6, 4.5f }, { 2680, 3480, -1050, -4, 5, 2.6f },
              { 2440, 5580, -1120, 7, 7.5f, 6 }, { 2390, 7980, -1060, 3, -7, 4 },
              { 2080, -2050, -1060, -4, 5, 3.2f }, { 1970, -4030, -1080, 6, 7, 5.5f },
              { 2240, -4770, -1080, 5, -6, 3.4f }, { 2110, -6800, -1050, -4, 6, 4.2f } });

        // Timber galleries above the right bank. The roof overhang hides the joins.
        auto wing = [&](float y, float top, float width, float x = 1451, float foot = -303)
        {
            const float height = (top - foot + 2)/200;
            set.AddTiles("SM_Bakuma_OdeCastle_HallWallA124", "SM_Bakuma_OdeCastle_HallWallA", "MI_Bakuma_OdeCastle_HallWallA_Opt",
                { 0, 150, 0, 1, 1, 1 },
                { { x, y-width, foot, width/200, 1, height }, { x, y-width/2, foot, width/200, 1, height } });
            set.AddTiles("SM_Bakuma_OdeCastle_RoofGrpSmallA50", "SM_Bakuma_OdeCastle_RoofGrpSmallA", "MI_Bakuma_OdeCastle01_HallRoofA_Opt",
                { -6049.189f, 2429.75f, 910, 1, 1, 1 },
                { { x, y-width/2, top-12, (width+16)/700, 1, .94f } }, false, 2);
        };
        wing(-1415, -40, 600);
        wing(-2015, -100, 760);
        wing(-2775, 25, 550);
        wing(-3325, -70, 640);
        wing(-3965, -120, 820);
        wing(-4785, -50, 690);
        wing(-5475, 30, 570);
        wing(-6045, -95, 850);
        wing(-6895, -95, 760);
        wing(-7655, -30, 540);
        wing(-8195, -110, 800);
        wing(-8995, 0, 675);
        wing(-9670, -125, 780);
        wing(-10450, -50, 700);

        wing(4970, 85, 740, -820, -102);
        wing(5620, 145, 650, -820, -102);
        wing(8010, 60, 760, -820, -102);
        wing(-2490, 350, 760, -485, 152);
        wing(-3250, 310, 640, -485, 152);

        set.AddTiles("SM_MERGED_OdeCastle08", "SM_MERGED_OdeCastle08", "MI_Bakuma_OdeCastle01_KawaraTileA_Mip_Opt",
            { 0, 0, 0, 1, 1, 1 },
            { { -420, -6110, -40, 1, -1, 1 }, { 0, 9198, -4, 1, -1, 1 },
              { -1500, -11000, -200, 1, 1, 1 }, { -2800, 5250, -70, 1, -1, 1 } }, false, 10);
        set.AddTiles("SM_MERGED_OdeCastle03", "SM_MERGED_OdeCastle03", "MI_Bakuma_OdeCastle01_HallRoofA_Mip_Opt",
            { 0, 0, 0, 1, 1, 1 },
            { { 0, -7367, -4, 1, -1, 1 }, { 0, 9198, -4, 1, -1, 1 },
              { -1600, -12500, -300, 1, -1, 1 }, { -1800, 16600, -320, 1, 1, 1 } }, false, 11);
        return "Ode Castle approach";
    }
    if (Named(level, "00Chusei_000Lucretia00_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_Cmn_Plane_PivotEdge =
            { { 3000, -21200, -2500, 60, 60, 1 },
              { -3000, -21200, -2500, 60, 60, 1 },
              { -9000, -21200, -2500, 60, 60, 1 },
              { -15000, -21200, -2500, 60, 60, 1 },
              { 3000, -15200, -2500, 60, 60, 1 },
              { -3000, -15200, -2500, 60, 60, 1 },
              { -9000, -15200, -2500, 60, 60, 1 },
              { -15000, -15200, -2500, 60, 60, 1 },
              { -9000, -9200, -2500, 60, 60, 1 },
              { -15000, -9200, -2500, 60, 60, 1 },
              { -9000, -3200, -2500, 60, 60, 1 },
              { -15000, -3200, -2500, 60, 60, 1 },
              { -9000, 2800, -2500, 60, 60, 1 },
              { -15000, 2800, -2500, 60, 60, 1 },
              { 3000, 8800, -2500, 60, 60, 1 },
              { -3000, 8800, -2500, 60, 60, 1 },
              { -9000, 8800, -2500, 60, 60, 1 },
              { -15000, 8800, -2500, 60, 60, 1 },
              { 3000, 14800, -2500, 60, 60, 1 },
              { -3000, 14800, -2500, 60, 60, 1 },
              { -9000, 14800, -2500, 60, 60, 1 },
              { -15000, 14800, -2500, 60, 60, 1 } };
        set.AddTiles("SM_Cmn_Plane_PivotEdge", "SM_Cmn_Plane_PivotEdge", "MI_Chusei_Lucretia_FarGroundA_Opt",
            { -3000, -9200, -2500, 200, 60, 1 },
            extraSM_Cmn_Plane_PivotEdge);
        set.AddTiles("SM_Cmn_Plane_PivotEdge6", "SM_Cmn_Plane_PivotEdge", "MI_Chusei_Lucretia_FarGroundA_Opt",
            { 3000, 2800, -2500, 60, 60, 1 },
            { { -9000, 20800, -2500, 60, 60, 1 },
              { -15000, 20800, -2500, 60, 60, 1 },
              { -9000, -27200, -2500, 60, 60, 1 },
              { -15000, -27200, -2500, 60, 60, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_MtC16 =
            { { -8100, 11400, -2680, 19, 23, 24 },
              { -9500, 14300, -2700, 24, 24, 34 },
              { -10800, 17000, -2740, 20, 19, 28 },
              { -6100, -10200, -2630, 19, 18, 24 },
              { -8500, -13400, -2650, 22, 24, 30 },
              { -11400, -16000, -2700, 28, 24, 26 } };
        set.AddTiles("SM_MtC16", "SM_Cmn_MtB_Opt", "MI_Chusei_Lucretia_FarMtASnow_Opt",
            { -8169.934f, 2043, -2620, 14.75f, 14.75f, 16 },
            extraSM_MtC16);
        return "Lucrece castle roof";
    }
    if (Named(level, "00Chusei_000Lucretia01_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_Floor261 =
            { { -812.5f, -5265, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, -5265, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, -5265, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, -7345, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, -7345, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, -7345, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, -9425, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, -9425, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, -9425, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, -11505, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, -11505, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, -11505, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, 5265, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, 5265, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, 5265, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, 7345, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, 7345, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, 7345, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, 9425, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, 9425, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, 9425, 65, 54.6f, 20.8f, 1.3f },
              { -812.5f, 11505, 65, 54.6f, 20.8f, 1.3f },
              { -6272.5f, 11505, 65, 54.6f, 20.8f, 1.3f },
              { 4647.5f, 11505, 65, 54.6f, 20.8f, 1.3f } };
        set.AddTiles("SM_Floor261", "SM_PlaneHrCl", "MI_Glass",
            { -812.5f, 3185, 65, 54.6f, 20.8f, 1.3f },
            extraSM_Floor261);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA =
            { { -1520, 2580, 192, 5.5f, 3.8f, 2.5f },
              { -840, 2790, 180, 7.1f, 4.5f, 2.4f },
              { -140, 2660, 168, 7.2f, 4.4f, 2.1f },
              { 470, 2870, 175, 6.5f, 4.8f, 2.2f },
              { -1210, -2940, 150, 7.1f, 4.6f, 2 },
              { -430, -2780, 165, 6.7f, 4.5f, 2.1f },
              { 200, -3030, 172, 6.3f, 4.8f, 2.3f },
              { -2500, -3520, 220, 4.5f, 6, 3.5f },
              { -1930, -3736, 255, 5.5f, 7, 4.05f },
              { -1360, -3952, 290, 6.5f, 6, 4.6f },
              { -790, -3520, 325, 4.5f, 7, 5.15f },
              { -220, -3736, 220, 5.5f, 6, 3.5f },
              { 350, -3952, 255, 6.5f, 7, 4.05f },
              { 920, -3520, 290, 4.5f, 6, 4.6f },
              { 1490, -3736, 325, 5.5f, 7, 5.15f },
              { -2500, 3520, 220, 4.5f, 6, 3.5f },
              { -1930, 3736, 255, 5.5f, 7, 4.05f },
              { -1360, 3952, 290, 6.5f, 6, 4.6f },
              { -790, 3520, 325, 4.5f, 7, 5.15f },
              { -220, 3736, 220, 5.5f, 6, 3.5f },
              { 350, 3952, 255, 6.5f, 7, 4.05f },
              { 920, 3520, 290, 4.5f, 6, 4.6f },
              { 1490, 3736, 325, 5.5f, 7, 5.15f },
              { 1330, -2590, 245, 3.5f, 4, 2.7f },
              { 1560, -2850, 344, 3.6f, 4.56f, 3.4f },
              { 1930, -2820, 278, 4, 4.1f, 3.1f },
              { 880, -3170, 380, 5, 6, 3.52f },
              { 1330, 2590, 245, 3.5f, 4, 2.7f },
              { 1560, 2850, 344, 3.6f, 4.56f, 3.4f },
              { 1930, 2820, 278, 4, 4.1f, 3.1f },
              { 880, 3170, 380, 5, 6, 3.52f } };
        set.AddTiles("SM_TR_TreeLeafGpA", "SM_TR_TreeLeafGpA", "MI_TR_LucretiaTreeBkGum_Leaf01small_weak",
            { -1327.5f, -1755, 222.779f, 1.04f, 1.04f, 1.04f },
            extraSM_TR_TreeLeafGpA);
        return "Lucrece courtyard";
    }
    if (Named(level, "00Chusei_020LucretiaForest00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl155", "SM_PlaneHrCl", "MI_Chusei_Lucretia_FloorGrass_A_Opt",
            { -3250, -400, -2080, 95, 50, 50 },
            { { -2400, 0, -2090, 420, 250, 50 } });
        return "Silent Wood";
    }
    if (Named(level, "00Chusei_040HerosPeak00_Battle_Env"))
    {
        set.AddTiles("SM_Chusei_HerosPeak_Mountain_C3", "SM_Chusei_HerosPeak_MountainC_Opt", "MI_Chusei_HerosPeak_MountainC_Opt",
            { -1928.248f, 2551.589f, -2880, 1, 1, 0.987f },
            { { -3400, 8350, -3950, 1.25f, 1.15f, 1 },
              { -2950, 10250, -3920, 1.15f, 1.2f, 0.85f },
              { -7800, 11100, -4750, 1.2f, 1.2f, 1.2f },
              { -7850, 14250, -4880, 1.1f, 1.3f, 1 } });
        return "Hero's Peak";
    }
    if (Named(level, "01Genshi_000Cave00_Battle_Env"))
    {
        set.AddTiles("SM_DaemonPeak_CaveA_WallLgA115", "SM_Genshi_Cave_WallLgA_Opt", "MI_Genshi_Cave_GroundA_Opt",
            { 876.842f, 1198.208f, 38.936f, 0.975f, 0.975f, 5.2f },
            { { 893, 1495, -235, 1.17f, 1.24f, 4.16f },
              { 765, 1660, -355, 1.02f, 0.95f, 3.77f },
              { 979, 1610, -320, 1.02f, 1.12f, 3.1f },
              { 559, 1548, -275, 1.14f, 1.11f, 3.7f } });
        set.AddTiles("SM_Genshi_Cave_WallC158", "SM_Genshi_Cave_WallC_Opt", "MI_Genshi_Cave_Wall_Opt",
            { 1121.135f, 1223.674f, 40.072f, 1.3f, 1.3f, 1.3f },
            { { 1113, 1418, 54, 1.54f, 1.82f, 1.71f },
              { 1100, 1558, 18, 1.69f, 1.71f, 1.75f },
              { 1066, 1667, -12, 1.55f, 1.68f, 1.75f },
              { 1056, 1350, 207, 1.65f, 1.8f, 1.5f } });
        return "Prehistory cave";
    }
    if (Named(level, "01Genshi_000Cave00_night_Battle_Env"))
    {
        set.AddTiles("SM_DaemonPeak_CaveA_WallLgA115", "SM_Genshi_Cave_WallLgA_Opt", "MI_Genshi_Cave_GroundANight_Opt",
            { 876.842f, 1198.208f, 38.936f, 0.975f, 0.975f, 5.2f },
            { { 893, 1495, -235, 1.17f, 1.24f, 4.16f },
              { 765, 1660, -355, 1.02f, 0.95f, 3.77f },
              { 979, 1610, -320, 1.02f, 1.12f, 3.1f },
              { 559, 1548, -275, 1.14f, 1.11f, 3.7f } });
        set.AddTiles("SM_Genshi_Cave_WallC158", "SM_Genshi_Cave_WallC_Opt", "MI_Genshi_Cave_WallNight_Opt",
            { 1121.135f, 1223.674f, 40.072f, 1.3f, 1.3f, 1.3f },
            { { 1113, 1418, 54, 1.54f, 1.82f, 1.71f },
              { 1100, 1558, 18, 1.69f, 1.71f, 1.75f },
              { 1066, 1667, -12, 1.55f, 1.68f, 1.75f },
              { 1056, 1350, 207, 1.65f, 1.8f, 1.5f } });
        return "Prehistory cave at night";
    }
    if (Named(level, "01Genshi_010Wild00_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl9x9a16 =
            { { -4200, 0, -3030, 235, 340, 9 },
              { -4500, 9167, -0.45f, 119, 142.6f, 9 },
              { -2000, -8100, -270, 130, 87, 9 },
              { -7800, -1200, -350, 82, 100, 9 },
              { -2900, 0, -950, 184, 210, 9 },
              { -4300, 0, -506, 60, 100, 9 } };
        set.AddTiles("SM_PlaneHrCl9x9a16", "SM_PlaneHrCl", "MI_Genshi_Wild_GroundNE_Opt",
            { -3551, 746, 0, 13.25f, 26, 9 },
            extraSM_PlaneHrCl9x9a16);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA41 =
            { { 940, 1910, -405, 4, 4, 3.3f },
              { 875, 2500, -425, 5, 3.8f, 3.45f },
              { 745, 3110, -505, 5, 4, 4.2f },
              { 1020, 3650, -520, 5, 4.5f, 4.2f },
              { 1490, 4300, -542, 6, 4, 4.35f },
              { 1880, 4920, -550, 6, 4, 4.45f },
              { -2500, 4800, -10, 6, 5, 5 },
              { -2110, 4120, -10, 5, 5, 3.5f },
              { -2820, 5620, -10, 7, 6, 7 },
              { -4060, 2840, -10, 5, 6, 2.5f },
              { -4880, 3260, -10, 8, 7, 4.5f },
              { 740, 2510, -915, 6, 5, 7.5f },
              { 810, 3340, -985, 5, 5, 8 },
              { 990, 4170, -970, 7, 5, 7.7f },
              { 1080, 5230, -900, 6, 7, 7 },
              { -1090, 6130, -180, 7, 8, 5.4f },
              { 950, 920, -420, 3.3f, 3.8f, 3.38f },
              { 870, 450, -510, 3.7f, 3.2f, 3.8f },
              { 955, -70, -600, 4, 3.3f, 4.53f },
              { 885, -580, -590, 3.7f, 4, 4.72f },
              { 835, -1030, -560, 4.5f, 4, 4.47f },
              { 840, -1590, -590, 4, 4.1f, 4.8f },
              { 830, -2040, -565, 4.5f, 4.23f, 4.6f },
              { 1100, 1260, -1050, 4, 4.5f, 7.44f },
              { 1190, 660, -1090, 4.6f, 4, 7.32f },
              { 1200, -20, -1020, 4.6f, 4.5f, 6.86f },
              { 1050, -700, -1040, 4.3f, 4.9f, 6.93f },
              { -3150, 2250, -60, 6, 6.5f, 2.68f },
              { -2390, 2360, -50, 6, 4.8f, 2.38f },
              { -1670, 2270, -62, 4.8f, 4.35f, 1.89f },
              { -790, 2150, -55, 5.2f, 3.9f, 1.6f },
              { -345, 2165, -50, 3.9f, 3.65f, 1.5f },
              { 98, 2250, -60, 4.45f, 4.2f, 2.24f },
              { 490, 2075, -110, 3.7f, 3.8f, 2.15f },
              { 670, 2330, -145, 3.72f, 4.1f, 2.01f },
              { 80, 2920, -100, 5.5f, 5.1f, 2.03f },
              { -890, 3070, -60, 6.6f, 6.4f, 2.95f },
              { -1420, 3520, -70, 6.5f, 7.8f, 3.5f },
              { -2250, 3060, -65, 6, 6, 2.97f },
              { -3410, 3340, -100, 9, 8, 3.67f },
              { -2510, 5110, -80, 7, 7, 4.1f },
              { -880, 4410, -60, 7, 6, 2.5f },
              { 400, 4720, -110, 8, 6, 1.9f } };
        set.AddTiles("SM_Genshi_Wild_CliffA41", "SM_Genshi_Wild_CliffA_Opt", "MI_Genshi_Wild_CliffA_Opt",
            { 763.202f, 1467.562f, -50, 2.963f, 2.178f, 2.438f },
            extraSM_Genshi_Wild_CliffA41);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffAC33 =
            { { -2815, 2030, -42, 3, 2.9f, 1.12f },
              { -1850, 2025, -55, 2.65f, 3.41f, 1.27f },
              { -1230, 2160, -70, 3.15f, 3.63f, 1.38f },
              { -702, 1830, -72, 2.34f, 2.67f, 1.23f },
              { -124, 1900, -50, 1.76f, 2.16f, 0.97f },
              { 330, 2050, -75, 3.1f, 3.21f, 1.35f },
              { 800, 1910, -85, 2.3f, 3.68f, 1.21f },
              { 920, 2750, -60, 4.5f, 3.45f, 1.03f },
              { 900, 3400, -110, 4.8f, 4.6f, 1.34f } };
        set.AddTiles("SM_Genshi_Wild_CliffAC33", "SM_Genshi_Wild_CliffA_Opt", "MI_Genshi_Wild_CliffC_Opt",
            { 364.718f, -2397.182f, -805, 5, 3.75f, 5.228f },
            extraSM_Genshi_Wild_CliffAC33);
        return "Prehistory wilderness";
    }
    if (Named(level, "01Genshi_010Wild00_night_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl9x9a16 =
            { { -4200, 0, -3030, 235, 340, 9 },
              { -4500, 9167, -0.45f, 119, 142.6f, 9 },
              { -2000, -8100, -270, 130, 87, 9 },
              { -7800, -1200, -350, 82, 100, 9 },
              { -2900, 0, -950, 184, 210, 9 },
              { -4300, 0, -506, 60, 100, 9 } };
        set.AddTiles("SM_PlaneHrCl9x9a16", "SM_PlaneHrCl", "MI_Genshi_Wild_GroundNENight_Opt",
            { -3551, 796, 0, 13.25f, 26.25f, 9 },
            extraSM_PlaneHrCl9x9a16);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA41 =
            { { 940, 1910, -405, 4, 4, 3.3f },
              { 875, 2500, -425, 5, 3.8f, 3.45f },
              { 745, 3110, -505, 5, 4, 4.2f },
              { 1020, 3650, -520, 5, 4.5f, 4.2f },
              { 1490, 4300, -542, 6, 4, 4.35f },
              { 1880, 4920, -550, 6, 4, 4.45f },
              { -2500, 4800, -10, 6, 5, 5 },
              { -2110, 4120, -10, 5, 5, 3.5f },
              { -2820, 5620, -10, 7, 6, 7 },
              { -4060, 2840, -10, 5, 6, 2.5f },
              { -4880, 3260, -10, 8, 7, 4.5f },
              { 740, 2510, -915, 6, 5, 7.5f },
              { 810, 3340, -985, 5, 5, 8 },
              { 990, 4170, -970, 7, 5, 7.7f },
              { 1080, 5230, -900, 6, 7, 7 },
              { -1090, 6130, -180, 7, 8, 5.4f },
              { 950, 920, -420, 3.3f, 3.8f, 3.38f },
              { 870, 450, -510, 3.7f, 3.2f, 3.8f },
              { 955, -70, -600, 4, 3.3f, 4.53f },
              { 885, -580, -590, 3.7f, 4, 4.72f },
              { 835, -1030, -560, 4.5f, 4, 4.47f },
              { 840, -1590, -590, 4, 4.1f, 4.8f },
              { 830, -2040, -565, 4.5f, 4.23f, 4.6f },
              { 1100, 1260, -1050, 4, 4.5f, 7.44f },
              { 1190, 660, -1090, 4.6f, 4, 7.32f },
              { 1200, -20, -1020, 4.6f, 4.5f, 6.86f },
              { 1050, -700, -1040, 4.3f, 4.9f, 6.93f },
              { -3150, 2250, -60, 6, 6.5f, 2.68f },
              { -2390, 2360, -50, 6, 4.8f, 2.38f },
              { -1670, 2270, -62, 4.8f, 4.35f, 1.89f },
              { -790, 2150, -55, 5.2f, 3.9f, 1.6f },
              { -345, 2165, -50, 3.9f, 3.65f, 1.5f },
              { 98, 2250, -60, 4.45f, 4.2f, 2.24f },
              { 490, 2075, -110, 3.7f, 3.8f, 2.15f },
              { 670, 2330, -145, 3.72f, 4.1f, 2.01f },
              { 80, 2920, -100, 5.5f, 5.1f, 2.03f },
              { -890, 3070, -60, 6.6f, 6.4f, 2.95f },
              { -1420, 3520, -70, 6.5f, 7.8f, 3.5f },
              { -2250, 3060, -65, 6, 6, 2.97f },
              { -3410, 3340, -100, 9, 8, 3.67f },
              { -2510, 5110, -80, 7, 7, 4.1f },
              { -880, 4410, -60, 7, 6, 2.5f },
              { 400, 4720, -110, 8, 6, 1.9f } };
        set.AddTiles("SM_Genshi_Wild_CliffA41", "SM_Genshi_Wild_CliffA_Opt", "MI_Genshi_Wild_CliffANight",
            { 763.202f, 1467.562f, -50, 2.963f, 2.178f, 2.438f },
            extraSM_Genshi_Wild_CliffA41);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffAC33 =
            { { -2815, 2030, -42, 3, 2.9f, 1.12f },
              { -1850, 2025, -55, 2.65f, 3.41f, 1.27f },
              { -1230, 2160, -70, 3.15f, 3.63f, 1.38f },
              { -702, 1830, -72, 2.34f, 2.67f, 1.23f },
              { -124, 1900, -50, 1.76f, 2.16f, 0.97f },
              { 330, 2050, -75, 3.1f, 3.21f, 1.35f },
              { 800, 1910, -85, 2.3f, 3.68f, 1.21f },
              { 920, 2750, -60, 4.5f, 3.45f, 1.03f },
              { 900, 3400, -110, 4.8f, 4.6f, 1.34f } };
        set.AddTiles("SM_Genshi_Wild_CliffAC33", "SM_Genshi_Wild_CliffA_Opt", "MI_Genshi_Wild_CliffCNight",
            { 364.718f, -2397.182f, -805, 5, 3.75f, 5.228f },
            extraSM_Genshi_Wild_CliffAC33);
        return "Prehistory wilderness at night";
    }
    if (Named(level, "03Kunfu_000MountTaishi02_Battle_Env"))
    {
        set.AddTiles("SM_Genshi_KuTribeCave_CliffSolidER35", "SM_Kunfu_MT_CliffSolidE_Opt", "MI_Kunfu_MT_CliffA_Opt",
            { 61.6f, 2111.801f, 325.714f, 3, 3, 3 },
            { { 140, 2150, -830, 5, 5, 11 },
              { 245, 1780, -985, 4, 5, 11 },
              { 440, 800, -1280, 8, 7, 12 },
              { 515, -260, -1350, 9, 8, 13 } });
        set.AddTiles("SM_MCrock45", "SM_Cmn_MCrock01_Opt", "MI_Kunfu-MT_MtBnear_Opt",
            { -4628.225f, 3768.437f, -2575.495f, 5.5f, 5.5f, 8.25f },
            { { -4100, 5750, -4700, 9, 9, 15 },
              { -3900, 7650, -5300, 12, 12, 18 },
              { -2700, 8610, -4770, 12, 12, 15 },
              { -3800, -8700, -4500, 12, 12, 16 },
              { -4100, -11200, -4380, 12, 12, 16 } });
        return "Mount Taishi";
    }
    if (Named(level, "03Kunfu_020BambooGrove00_Battle_Env"))
    {
        set.AddTiles("SuperGridFade_Box_TopColored_Floor26", "SM_Cmn_Ground", "MI_Kunfu_BGBtl_GroundNE_SoilBlend_Opt",
            { 1235, 1300, 0, -16.25f, 8.45f, 0.65f },
            { { 2350, -16000, -219, -105, 320, 0.65f },
              { 2350, 2145, 0, -43, 7.05f, 0.65f },
              { 2350, 2850, 195, -105, 130, 0.65f } });
        static constexpr std::initializer_list<Shape> extraSM_LucretiaForest_CliffA330 =
            { { -1530, 2790, 45, 4, 2, 1.8f },
              { -950, 2750, 42, 3, 2, 1.9f },
              { -340, 2860, 45, 4, 2.3f, 1.8f },
              { 280, 2790, 45, 4, 2, 1.82f },
              { 900, 2700, 25, 4, 2.5f, 2 },
              { 1380, 2750, 15, 4, 2.4f, 2.2f },
              { 1520, 2000, -100, 2.3f, 6, 1.5f },
              { 1480, 1000, -80, 2, 6, 1.3f },
              { 1510, -200, -95, 2.4f, 7, 1.5f },
              { 1520, -1450, -90, 2, 7, 1.45f },
              { 1450, -2800, -95, 2.7f, 8, 1.55f },
              { 1490, -4070, -90, 2.5f, 7, 1.57f },
              { 660, -3320, -160, 7, 5, 1.6f },
              { -540, -3680, -170, 6, 6, 1.65f } };
        set.AddTiles("SM_LucretiaForest_CliffA330", "SM_Cmn_CliffA_Opt", "MI_Kunfu_BG_CliffA_Opt",
            { 27.448f, 1467.859f, 39.914f, 1.18f, 1.18f, 0.649f },
            extraSM_LucretiaForest_CliffA330);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA357 =
            { { 1480, 1140, 58, 1.5f, 2.4f, 1.5f },
              { 1500, 1580, 65, 1.6f, 2.1f, 1.6f },
              { 1520, 2050, 47, 1.6f, 2.7f, 1.8f },
              { 1460, 2410, 66, 1.9f, 2.4f, 1.7f },
              { 1530, 2780, 130, 2, 2.2f, 2.1f },
              { 1430, 3290, 270, 2.1f, 2.8f, 1.8f },
              { 1450, 3820, 265, 2, 2.7f, 1.7f },
              { 1770, 910, 25, 2, 2.5f, 2.25f },
              { 1690, 1380, 28, 2.3f, 2.75f, 2 },
              { 1640, 460, 18, 1.8f, 2, 1.76f },
              { 1620, 2080, 38, 2, 2.7f, 2.2f },
              { 1900, 2400, 36, 2, 2.75f, 2.35f },
              { 1220, 1870, 72, 2, 2.52f, 1.46f },
              { 1285, 2200, 85, 2.65f, 2.33f, 1.8f },
              { 1320, 2500, 80, 2.4f, 2.7f, 1.75f },
              { 1220, 1340, 60, 2.35f, 2.7f, 1.5f },
              { 1330, 780, 15, 2.4f, 2.45f, 1.75f },
              { 1620, 260, 32, 1.85f, 2.6f, 1.75f },
              { 1500, 630, 50, 1.75f, 2.2f, 2.15f },
              { 1350, 1620, 120, 2, 2.4f, 2 },
              { 1420, 2130, 145, 2.3f, 2.2f, 2.2f } };
        set.AddTiles("SM_TR_TreeLeafGpA357", "SM_TR_TreeLeafGpA", "MI_Kunfu_BG_TreeLeafLowA_Opt",
            { -460.267f, -3655.689f, 65, 0.975f, 0.975f, 0.975f },
            extraSM_TR_TreeLeafGpA357);
        static constexpr std::initializer_list<Shape> extraSuperGridFade_Box_Wall1395 =
            { { -1280, 3830, 230, 3.6f, 3.6f, 2.6f },
              { -630, 4430, 242, 3, 3, 2.2f },
              { 20, 3840, 215, 3.5f, 3.5f, 2.1f },
              { -2180, 5320, 230, 3.9f, 3.9f, 2.5f },
              { -200, -3900, -170, 3.7f, 3.7f, 2.3f },
              { -870, -4130, -178, 3.2f, 3.2f, 2.5f },
              { 420, -4730, -195, 3.6f, 3.6f, 2.7f } };
        set.AddTiles("SuperGridFade_Box_Wall1395", "SM_Kunfu_BG_BambooA", "MI_Kunfu_BG_BambooA_Opt",
            { -279.545f, 881.727f, 69.5f, 2.6f, 2.6f, 2.6f },
            extraSuperGridFade_Box_Wall1395);
        return "Bamboo grove";
    }
    if (Named(level, "03Kunfu_030WongTown00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl1979", "SM_PlaneHrCl", "MI_Kunfu_WongTown_GroundGrassA",
            { -2597.4f, 2860, 0.26f, 75.4f, 26, 13 },
            { { -4000, 0, -390, 210, 330, 13 },
              { -2597.4f, 10560, 0.26f, 75.4f, 128, 13 },
              { -2597.4f, -10495, 0.26f, 75.4f, 128, 13 },
              { 4942.6f, 8590, 0.26f, 75.4f, 143, 13 },
              { 4942.6f, -8590, 0.26f, 75.4f, 143, 13 } });
        set.AddTiles("SM_LucretiaForest_CliffA474", "SM_LucretiaForest_CliffA", "MI_Kunfu_WongTown_CliffA",
            { 1163.887f, -1907.387f, 65, 3.9f, 3.9f, 1.95f },
            { { 1580, 1450, -30, 3.3f, 3.5f, 1.52f },
              { 1570, -1780, -30, 3.6f, 3.5f, 1.16f },
              { 1900, 1810, -50, 3.5f, 3.5f, 1.32f } });
        set.MirrorCliff("SM_LucretiaForest_CliffA599", { -1565.03f, -2920.646f, -166.66f, 3.25f, 3.25f, 3.25f });
        set.MirrorCliff("SM_LucretiaForest_CliffA601", { 634.344f, -3508.933f, -166.579f, 5.5f, 5.5f, 3.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA602", { 1037.677f, -3875.6f, -133.06f, 5.5f, 5.5f, 4.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA603", { 47.677f, -2977.267f, -151.873f, 5.5f, 5.5f, 4.25f });
        set.MirrorCliff("SM_LucretiaForest_CliffA604", { -240.196f, -2831.856f, -62.114f, 5, 5, 3.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA605", { -1282.363f, -3152.407f, -134.66f, 3.5f, 3.25f, 3.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA606", { -962.674f, -2874.015f, 26.502f, 4, 3.75f, 3.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA607", { -917.127f, -2599.075f, -71.663f, 2, 1.75f, 3 });
        set.MirrorCliff("SM_LucretiaForest_CliffA609", { 393.228f, -4487.329f, 120.54f, 4, 4, 5 });
        set.MirrorCliff("SM_LucretiaForest_CliffA610", { -180.924f, -5085.692f, 294.177f, 6.75f, 6.75f, 7.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA611", { 591.73f, -4560.472f, 120.54f, 4.75f, 4.75f, 5 });
        set.MirrorCliff("SM_LucretiaForest_CliffA613", { -1112.325f, -2868.933f, -109.16f, 5, 5, 2.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA614", { 21.731f, -4256.472f, 4.467f, 4.75f, 4.75f, 4.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA615", { -698.828f, -2558.231f, -73.083f, 4, 3.75f, 3.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA616", { 212.677f, -3692.267f, -133.06f, 5.5f, 5.5f, 4.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA617", { -890.657f, -3688.6f, -216.393f, 6.75f, 6.75f, 5.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA618", { -1453.157f, -4251.102f, -24.727f, 6.75f, 6.75f, 5.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA619", { -665.656f, -4363.6f, 166.94f, 6.75f, 6.75f, 5.75f });
        set.MirrorCliff("SM_LucretiaForest_CliffA620", { -2581.529f, -4151.19f, -45.213f, 8.5f, 8.5f, 7.5f });
        set.MirrorCliff("SM_LucretiaForest_CliffA623", { 1149.344f, -5548.6f, -116.393f, 12.25f, 11.5f, 10.5f });
        return "Wong village battle";
    }
    if (Named(level, "03Kunfu_040YunfaStreet00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl2187", "SM_Cmn_Plane_PivotEdge", "MI_Kunfu_WongTown_GroundStoneA",
            { 3960, 1690, 0, 35, 104.5f, 1 },
            { { 4300, 17500, -3, 350, 200, 1 } });
        return "Yunfa market battle";
    }
    if (Named(level, "03Kunfu_050GihamonDojo00_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl20 =
            { { -950, 3342.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, 4447.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, 5552.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, 6657.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, 7762.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, -3342.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, -4447.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, -5552.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, -6657.5f, -134.5f, 78, 11.05f, 1.3f },
              { -950, -7762.5f, -134.5f, 78, 11.05f, 1.3f },
              { -6700, 0, -137, 48, 110, 1.3f } };
        set.AddTiles("SM_PlaneHrCl20", "SM_PlaneHrCl", "MI_Kunfu_BG_GroundGrassA_Opt",
            { -950, -2242.5f, -130.13f, 78, 11.05f, 1.3f },
            extraSM_PlaneHrCl20);
        set.AddTiles("SM_LucretiaForest_CliffA69", "SM_Cmn_CliffA_Opt", "MI_Kunfu_BG_CliffA_Opt",
            { -1005.621f, -4533.011f, -345.591f, 17, 17, 8.25f },
            { { -1590, 4670, -420, 15, 16, 8 },
              { -3890, 4750, -480, 15, 18, 10.2f },
              { 920, 5180, -440, 15, 16.5f, 7.85f },
              { -4870, -3800, -520, 13.5f, 14, 9.1f } });
        static constexpr std::initializer_list<Shape> extraSM_LucretiaForest_CliffA26 =
            { { -1020, 6170, -440, 16.4f, 17, 14.02f },
              { 937, 6810, -360, 17, 16, 12.3f },
              { -3650, 3700, -380, 11, 10, 6.1f },
              { -420, 3640, -338, 9.1f, 8.4f, 4.7f },
              { -2225, 3420, -351, 8.9f, 7.3f, 5.7f },
              { 1310, 3950, -445, 10.2f, 11, 7 },
              { -3490, -3360, -420, 11, 11.7f, 6.2f } };
        set.AddTiles("SM_LucretiaForest_CliffA26", "SM_Cmn_CliffA_Opt", "MI_Kunfu_BG_CliffA_Opt",
            { -3128.621f, -5576.011f, -345.591f, 17, 17, 10 },
            extraSM_LucretiaForest_CliffA26);
        static constexpr std::initializer_list<Shape> extraSM_Kunfu_BG_BambooA97 =
            { { -2710, 2740, -135, 2.45f, 2.45f, 2.45f },
              { -2460, 2440, -135, 2.15f, 2.15f, 2.15f },
              { -1920, 2590, -135, 2.86f, 2.86f, 2.86f },
              { -1140, 2700, -135, 2.03f, 2.03f, 2.03f },
              { -535, 2730, -135, 2.42f, 2.42f, 2.42f },
              { -330, 2870, -135, 2.62f, 2.62f, 2.62f },
              { 430, 2710, -135, 2.35f, 2.35f, 2.35f },
              { 1280, 2575, -135, 2.68f, 2.68f, 2.68f },
              { 1570, 2840, -135, 2.94f, 2.94f, 2.94f },
              { 1860, 2740, -135, 2.36f, 2.36f, 2.36f },
              { -2570, -2680, -135, 2.41f, 2.41f, 2.41f },
              { -2090, -2440, -135, 2.45f, 2.45f, 2.45f },
              { -970, -2540, -135, 2.66f, 2.66f, 2.66f },
              { -570, -2490, -135, 2.24f, 2.24f, 2.24f },
              { 55, -2620, -135, 2.38f, 2.38f, 2.38f },
              { 940, -2730, -135, 2.99f, 2.99f, 2.99f },
              { 1380, -2570, -135, 2.13f, 2.13f, 2.13f } };
        set.AddTiles("SM_Kunfu_BG_BambooA97", "SM_Kunfu_BG_BambooA_Opt", "MI_Kunfu_BG_BambooA_Opt",
            { 1065, -2145, -130, 2.6f, 2.6f, 2.6f },
            extraSM_Kunfu_BG_BambooA97);
        return "Gihamon Dojo courtyard";
    }
    if (Named(level, "04Seibu_000Wilderness00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl2", "SM_PlaneHrCl", "MI_Seibu_Wilderness_FloorSoilA_Opt",
            { 0, 0, -1, 100, 100, 100 },
            { { -4000, 0, -1.5f, 260, 340, 100 } });
        set.AddTiles("SM_Chusei_HerosPeak_Mountain_B11", "SM_Cmn_Mountain_A_Opt", "MI_Seibu_Wilderness_RockD_Opt",
            { -2742.128f, 1843.058f, -95, 0.375f, 1, 0.625f },
            { { -3710, 6600, -110, 0.47f, 1.17f, 0.64f },
              { -5300, 7020, -140, 0.56f, 1, 0.84f },
              { -5500, -5650, -150, 0.55f, 0.8f, 0.67f } });
        static constexpr std::initializer_list<Shape> extraSM_rockWallINF59 =
            { { -2260, 4870, -40, 3.5f, 3.2f, 2.9f },
              { -1035, 5045, -74, 2.6f, 3.1f, 2.25f },
              { -395, 4840, -80, 2.1f, 1.9f, 2.1f },
              { 530, 5260, -42, 2.85f, 2.95f, 2.16f },
              { -2680, 4210, -83, 2.35f, 2.1f, 2.4f },
              { -580, 5550, -35, 4, 4.75f, 3.8f },
              { -2980, 6110, -50, 5.23f, 5.2f, 4.5f } };
        set.AddTiles("SM_rockWallINF59", "SM_Cmn_rockWallINF01_Opt", "MI_Seibu_Wilderness_RockE_Opt",
            { -1074.137f, -2433.616f, -73.664f, 2, 2, 2 },
            extraSM_rockWallINF59);
        set.AddTiles("SM_Chusei_HerosPeak_GroundBump_B13", "SM_Cmn_GroundBump_B_Opt", "MI_Seibu_Wilderness_FloorSoilA_Opt",
            { -880.839f, -708.596f, 0, 2.125f, 3.375f, 0.625f },
            { { -1970, 4170, -1, 5.25f, 6.5f, 1.1f },
              { -320, 4370, -1, 5.14f, 6.14f, 0.94f } });
        return "Wild West canyon";
    }
    if (Named(level, "04Seibu_010SuccessTown00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl", "SM_PlaneHrCl", "MI_Seibu_SuccessTown_FloorSoilA_Opt",
            { 0, -2500, -0.05f, 132, 100, 1 },
            { { 0, 2300, -0.2f, 132, 98, 1 },
              { -2500, 0, -26, 290, 340, 1 } });
        set.AddTiles("SM_rockWallINF35", "SM_rockWallINF01", "MI_Seibu_Wilderness_GroundA_Opt",
            { -1519.658f, -13160.439f, -829.899f, 21.5f, 10, 21.5f },
            { { -1650, 10100, -260, 17, 8, 16 },
              { -7300, 2350, -285, 10, 9, 12 } });
        static constexpr std::initializer_list<Shape> extraSM_DaemonPeak_Entrance_WallUniLA26 =
            { { -650, 5970, -12, 2.3f, 2.4f, 2.18f },
              { 140, 5230, -23, 1.65f, 2.06f, 1.36f },
              { 1070, 6030, -25, 2.25f, 2.58f, 2.3f },
              { -1460, 6170, -46, 2.5f, 2.3f, 2.55f },
              { -2510, 5110, -36, 2, 2.6f, 2.2f },
              { -2170, 6600, -80, 3.34f, 4.1f, 4.1f },
              { -1610, 3210, -85, 1.6f, 2.1f, 3.4f },
              { -1680, 4380, -48, 2, 2.1f, 4.2f },
              { -1350, 2520, -40, 1.3f, 1.3f, 1.7f },
              { 1990, 3120, -34, 1.65f, 2.2f, 3.55f },
              { 1780, 4400, -34, 1.8f, 2.4f, 2.5f } };
        set.AddTiles("SM_DaemonPeak_Entrance_WallUniLA26", "SM_DaemonPeak_Entrance_WallUniLA", "MI_Seibu_Wilderness_GroundA_Opt",
            { -2215, -5280, 0, 1, 1, 1 },
            extraSM_DaemonPeak_Entrance_WallUniLA26);
        static constexpr std::initializer_list<Shape> extraSM_Seibu_Town_FenceB9 =
            { { -880, 2310, 0, 1.5f, 1.5f, 1.6f },
              { -880, 2910, 0, 1.5f, 1.5f, 1.6f },
              { -880, 3510, 0, 1.5f, 1.5f, 1.6f },
              { -880, 4110, 0, 1.5f, 1.5f, 1.6f },
              { -880, 4710, 0, 1.5f, 1.5f, 1.6f },
              { 1200, 2325, 0, 1.5f, 1.5f, 1.6f },
              { 1200, 2925, 0, 1.5f, 1.5f, 1.6f },
              { 1200, 3525, 0, 1.5f, 1.5f, 1.6f } };
        set.AddTiles("SM_Seibu_Town_FenceB9", "SM_Seibu_SuccessTown_FenceB", "MI_Seibu_SuccessTown_Fence_Opt",
            { -1950, -2050, 0, 1, 1, 1 },
            extraSM_Seibu_Town_FenceB9);
        return "Success Town";
    }
    if (Named(level, "05Gendai_010Riverside00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl323", "SM_PlaneHrCl", "MI_Gendai_Riverside_GroundRiver_Bc_Opt",
            { -1640, 440, -60, 59, 24, 8 },
            { { -3000, 0, -63, 360, 240, 8 } });
        set.AddTiles("SM_PlaneHrCl326", "SM_PlaneHrCl", "MI_Gendai_Riverside_GroundRiver_Aa",
            { 685, -200, -2, 35.5f, 24, 8 },
            { { 1514.17f, 4502.46f, -2, 60, 24, 8 } });
        set.AddTiles("SM_PlaneHrCl3x3a84", "SM_PlaneHrCl3x3a", "MI_Gendai_Riverside_AsphaltAa_Opt",
            { 1454.981f, 933.936f, 161, 1.5f, 7, 1 },
            { { 1577.25f, 4381.77f, 161, 1.5f, 16, 1 } });
        set.AddTiles("SM_PlaneHrCl3x3a85", "SM_PlaneHrCl3x3a", "MI_Gendai_Riverside_AsphaltAa_Opt",
            { 1392.805f, -1524.519f, 161, 1.5f, 7, 1 },
            { { 1465.88f, -4977, 161, 2.5f, 16, 1 } });
        if (!set.failed && !set.River()) set.failed = true;
        return "Riverside";
    }
    if (Named(level, "05Gendai_020TulaHan00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl3x3a93", "SM_PlaneHrCl3x3a", "MI_Gendai_TulaHan_BattleGround_Opt",
            { 1230, -1095, 0.1f, 1, 1, 1 },
            { { 855, 5355, 0.1f, 7.5f, 24, 1 },
              { 1080, -5445, 0.1f, 6, 24, 1 },
              { 1530, -45, -0.5f, 3, 12, 1 },
              { -4200, 0, -892, 52, 136, 1 } });
        set.AddTiles("SM_Chusei_HerosPeak_Mountain_D15", "SM_Gendai_TulaHan_MountainD_Opt", "MI_Gendai_TulaHan_Mountain_D_Opt",
            { -2741.93f, -9904.965f, -899.491f, 0.75f, 0.75f, 0.75f },
            { { -2700, 9000, -900, 0.75f, 0.75f, 0.75f } });
        set.AddTiles("curbs28", "SM_Gendai_TulaHan_Curbs", "MI_Gendai_TulaHan_Curb_Opt",
            { -223.5f, 1585.001f, 0, 2.5f, 2.75f, 2.75f },
            { { -223, 1897, 0, 2.5f, 2.8f, 2.8f },
              { -223, 2209, 0, 2.5f, 2.8f, 2.8f },
              { -223, 2521, 0, 2.5f, 2.8f, 2.8f },
              { -223, 2833, 0, 2.5f, 2.8f, 2.8f } });
        set.AddTiles("SM_Chusei_HerosPeak_Tree_A9", "SM_Gendai_TulaHan_TreeA_Opt", "MI_Gendai_TulaHan_TreeBark_A_Opt",
            { -1915, -3135, -1010, 1, 1, 1 },
            { { -1280, 2340, -883, 1.38f, 1.38f, 1.31f },
              { -1180, 3040, -887, 1.52f, 1.52f, 1.5f },
              { -1460, 3500, -880, 1.32f, 1.32f, 1.47f },
              { -1380, 4340, -880, 1.28f, 1.28f, 1.4f } }, true, 2);
        return "Tula Han";
    }
    if (Named(level, "05Gendai_030GreatAsia00_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_GroundPlane3 =
            { { -310, 8500, -150, 41.2f, 110, 20 },
              { -16500, 0, -4455, 370, 1000, 20 },
              { -5400, -10500, -578, 28, 124, 20 },
              { -3300, -8500, -1233, 61, 110, 20 },
              { -4780, 9050, -164, 73.2f, 105, 20 },
              { -9400, -12300, -600, 72, 119, 20 } };
        set.AddTiles("SM_GroundPlane3", "SM_PlaneHr", "MI_Gendai_GreatAsia_FloorTile",
            { -250, 2000, -150, 20, 20, 20 },
            extraSM_GroundPlane3);
        set.AddTiles("SM_GroundPlane50", "SM_PlaneHr", "MI_Gendai_GreatAsia_FloorTile",
            { 750, -2600, -350, 20, 20, 20 },
            { { -65, -9100, -350, 36.3f, 110, 20 } });
        set.AddTiles("SM_Chusei_WallTileA433", "SM_Chusei_WallTileA", "MI_Gendai_GreatAsia_Roof_YellowB",
            { -10661.987f, 1375.078f, -3159.999f, 7, 0.875f, 7 },
            { { 339.139f, -2215.396f, 700.5f, 4, 0.875f, 8 },
              { 897.458f, -2782.69f, 700.5f, 4, 0.875f, 8 } });
        static constexpr std::initializer_list<Shape> extraTownLight7 =
            { { 690, -3950, -350, 1.7f, 1.7f, 1.7f },
              { 690, -5130, -350, 1.7f, 1.7f, 1.7f },
              { 690, -6310, -350, 1.7f, 1.7f, 1.7f },
              { 690, -7490, -350, 1.7f, 1.7f, 1.7f },
              { 690, -8670, -350, 1.7f, 1.7f, 1.7f },
              { 690, 3430, -150, 1.7f, 1.7f, 1.7f },
              { -1330, 3950, -164, 1.9f, 1.9f, 1.9f },
              { 690, 4610, -150, 1.7f, 1.7f, 1.7f },
              { -1330, 5130, -164, 1.9f, 1.9f, 1.9f },
              { 690, 5790, -150, 1.7f, 1.7f, 1.7f },
              { -1330, 6310, -164, 1.9f, 1.9f, 1.9f },
              { 690, 6970, -150, 1.7f, 1.7f, 1.7f },
              { -1330, 7490, -164, 1.9f, 1.9f, 1.9f },
              { 690, 8150, -150, 1.7f, 1.7f, 1.7f },
              { -1330, 8670, -164, 1.9f, 1.9f, 1.9f },
              { -1550, -3830, -350, 1.8f, 1.8f, 1.8f },
              { -1550, -4890, -350, 1.8f, 1.8f, 1.8f },
              { -1550, -5950, -350, 1.8f, 1.8f, 1.8f },
              { -1550, -7010, -350, 1.8f, 1.8f, 1.8f },
              { -1550, -8070, -350, 1.8f, 1.8f, 1.8f },
              { -1550, -9130, -350, 1.8f, 1.8f, 1.8f },
              { -4180, 4950, -164, 2.1f, 2.1f, 2.1f },
              { -4180, 5960, -164, 2.1f, 2.1f, 2.1f },
              { -4180, 6970, -164, 2.1f, 2.1f, 2.1f },
              { -4180, 7980, -164, 2.1f, 2.1f, 2.1f },
              { -4180, 8990, -164, 2.1f, 2.1f, 2.1f },
              { -4180, -4950, -578, 2.1f, 2.1f, 2.1f },
              { -4180, -5960, -578, 2.1f, 2.1f, 2.1f },
              { -4180, -6970, -578, 2.1f, 2.1f, 2.1f },
              { -4180, -7980, -578, 2.1f, 2.1f, 2.1f },
              { -4180, -8990, -578, 2.1f, 2.1f, 2.1f } };
        set.AddTiles("TownLight7", "SM_Gendai_GreatAsia_TownLight", "MI_Gendai_GreatAsia_TownLight",
            { 255, 1050, -150, 2, 2, 2 },
            extraTownLight7);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA12 =
            { { 765, -4114, -296, 1.27f, 1.14f, 1.65f },
              { 836, -4392, -296, 1.38f, 1.14f, 1.5f },
              { 732, -4625, -296, 1.49f, 1.14f, 1.35f },
              { 765, -5294, -296, 1.27f, 1.22f, 1.65f },
              { 836, -5572, -296, 1.38f, 1.22f, 1.5f },
              { 732, -5805, -296, 1.49f, 1.22f, 1.35f },
              { 765, -6474, -296, 1.27f, 1.3f, 1.65f },
              { 836, -6752, -296, 1.38f, 1.3f, 1.5f },
              { 732, -6985, -296, 1.49f, 1.3f, 1.35f },
              { 765, -7654, -296, 1.27f, 1.14f, 1.65f },
              { 836, -7932, -296, 1.38f, 1.14f, 1.5f },
              { 732, -8165, -296, 1.49f, 1.14f, 1.35f },
              { 765, -8834, -296, 1.27f, 1.22f, 1.65f },
              { 836, -9112, -296, 1.38f, 1.22f, 1.5f },
              { 732, -9345, -296, 1.49f, 1.22f, 1.35f },
              { 765, 3594, -96, 1.27f, 1.14f, 1.65f },
              { 836, 3872, -96, 1.38f, 1.14f, 1.5f },
              { 732, 4105, -96, 1.49f, 1.14f, 1.35f },
              { -1450, 3330, -88, 2, 2, 2 },
              { 765, 4774, -96, 1.27f, 1.22f, 1.65f },
              { 836, 5052, -96, 1.38f, 1.22f, 1.5f },
              { 732, 5285, -96, 1.49f, 1.22f, 1.35f },
              { -1450, 4510, -88, 2, 2, 2 },
              { 765, 5954, -96, 1.27f, 1.3f, 1.65f },
              { 836, 6232, -96, 1.38f, 1.3f, 1.5f },
              { 732, 6465, -96, 1.49f, 1.3f, 1.35f },
              { -1450, 5690, -88, 2, 2, 2 },
              { 765, 7134, -96, 1.27f, 1.14f, 1.65f },
              { 836, 7412, -96, 1.38f, 1.14f, 1.5f },
              { 732, 7645, -96, 1.49f, 1.14f, 1.35f },
              { -1450, 6870, -88, 2, 2, 2 },
              { 765, 8314, -96, 1.27f, 1.22f, 1.65f },
              { 836, 8592, -96, 1.38f, 1.22f, 1.5f },
              { 732, 8825, -96, 1.49f, 1.22f, 1.35f },
              { -1450, 8050, -88, 2, 2, 2 },
              { -1695, -3975, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -4285, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -4595, -283, 1.5f, 1.64f, 1.89f },
              { -1695, -5035, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -5345, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -5655, -283, 1.5f, 1.64f, 1.89f },
              { -1695, -6095, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -6405, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -6715, -283, 1.5f, 1.64f, 1.89f },
              { -1695, -7155, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -7465, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -7775, -283, 1.5f, 1.64f, 1.89f },
              { -1695, -8215, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -8525, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -8835, -283, 1.5f, 1.64f, 1.89f },
              { -1695, -9275, -283, 1.5f, 1.64f, 1.89f },
              { -1645, -9585, -283, 1.65f, 1.64f, 1.89f },
              { -1695, -9895, -283, 1.5f, 1.64f, 1.89f },
              { -4425, 4930, 76, 2.6f, 2.8f, 3.6f },
              { -4580, 5340, -54, 3.25f, 3.6f, 3.7f },
              { -4425, 5940, 76, 2.6f, 2.8f, 3.6f },
              { -4580, 6350, -54, 3.25f, 3.6f, 3.7f },
              { -4425, 6950, 76, 2.6f, 2.8f, 3.6f },
              { -4580, 7360, -54, 3.25f, 3.6f, 3.7f },
              { -4425, 7960, 76, 2.6f, 2.8f, 3.6f },
              { -4580, 8370, -54, 3.25f, 3.6f, 3.7f },
              { -4425, 8970, 76, 2.6f, 2.8f, 3.6f },
              { -4580, 9380, -54, 3.25f, 3.6f, 3.7f },
              { -4425, -4930, -338, 2.6f, 2.8f, 3.6f },
              { -4580, -5340, -468, 3.25f, 3.6f, 3.7f },
              { -4425, -5940, -338, 2.6f, 2.8f, 3.6f },
              { -4580, -6350, -468, 3.25f, 3.6f, 3.7f },
              { -4425, -6950, -338, 2.6f, 2.8f, 3.6f },
              { -4580, -7360, -468, 3.25f, 3.6f, 3.7f },
              { -4425, -7960, -338, 2.6f, 2.8f, 3.6f },
              { -4580, -8370, -468, 3.25f, 3.6f, 3.7f },
              { -4425, -8970, -338, 2.6f, 2.8f, 3.6f },
              { -4580, -9380, -468, 3.25f, 3.6f, 3.7f } };
        set.AddTiles("SM_TR_TreeLeafGpA12", "SM_TR_TreeLeafGpA", "MI_Gendai_GreatAsia_TreeBkGum_Leaf01",
            { -1052.251f, -948.059f, 105.29f, 0.625f, 0.625f, 0.625f },
            extraSM_TR_TreeLeafGpA12);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpB58 =
            { { -1300, 3650, -75, 2.15f, 2.15f, 2.15f },
              { -1300, 4830, -75, 2.15f, 2.15f, 2.15f },
              { -1300, 6010, -75, 2.15f, 2.15f, 2.15f },
              { -1300, 7190, -75, 2.15f, 2.15f, 2.15f },
              { -1300, 8370, -75, 2.15f, 2.15f, 2.15f },
              { -4360, 5100, -24, 3, 3, 2.7f },
              { -4570, 4570, -44, 3.42f, 2.96f, 3.6f },
              { -4360, 6110, -24, 3, 3, 2.7f },
              { -4570, 5580, -44, 3.42f, 2.96f, 3.6f },
              { -4360, 7120, -24, 3, 3, 2.7f },
              { -4570, 6590, -44, 3.42f, 2.96f, 3.6f },
              { -4360, 8130, -24, 3, 3, 2.7f },
              { -4570, 7600, -44, 3.42f, 2.96f, 3.6f },
              { -4360, 9140, -24, 3, 3, 2.7f },
              { -4570, 8610, -44, 3.42f, 2.96f, 3.6f },
              { -4360, -5100, -438, 3, 3, 2.7f },
              { -4570, -4570, -458, 3.42f, 2.96f, 3.6f },
              { -4360, -6110, -438, 3, 3, 2.7f },
              { -4570, -5580, -458, 3.42f, 2.96f, 3.6f },
              { -4360, -7120, -438, 3, 3, 2.7f },
              { -4570, -6590, -458, 3.42f, 2.96f, 3.6f },
              { -4360, -8130, -438, 3, 3, 2.7f },
              { -4570, -7600, -458, 3.42f, 2.96f, 3.6f },
              { -4360, -9140, -438, 3, 3, 2.7f },
              { -4570, -8610, -458, 3.42f, 2.96f, 3.6f } };
        set.AddTiles("SM_TR_TreeLeafGpB58", "SM_TR_TreeLeafGpB", "MI_Gendai_GreatAsia_TreeBkGum_Leaf01",
            { -1042.876f, -919.934f, 45.915f, 0.625f, 0.625f, 0.625f },
            extraSM_TR_TreeLeafGpB58);
        return "The Great Aja";
    }
    if (Named(level, "05Gendai_050JackieIaukea00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl1323", "SM_PlaneHrCl", "MI_Gendai_JackieIaukea_Ocean",
            { -2999.999f, 1000, -3, 30, 30, 40 },
            { { -4500, 8500, -3, 120, 60, 40 },
              { -1236, 8000, -3, 120, 5.28f, 40 } });
        set.AddTiles("SM_PlaneHrCl333", "SM_PlaneHrCl", "MI_Gendai_JackieIaukea_Sand",
            { -200, 1500, 0, 5, 5, 5 },
            { { 490, 7750, -3.65f, 29.85f, 120, 5 },
              { 2150, 550, -6, 14, 51, 5 },
              { 2420, 7550, -7, 15, 119, 5 } });
        set.AddTiles("SM_PlaneHrCl2229", "SM_PlaneHrCl", "MI_Gendai_JackieIaukea_Sand",
            { -1281.38f, 1600, -54.882f, 5, 5, 1 },
            { { -2114, 7850, -101.6f, 120, 23.3f, 1 } });
        set.AddTiles("SM_PlaneHrCl2211", "SM_PlaneHrCl", "MI_Gendai_JackieIaukea_Sand",
            { -4266.958f, 1600, -209.515f, 5, 5, 1 },
            { { -5250, 7850, -210, 120, 45, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpB55 =
            { { 560, 1820, 39, 1.5f, 1.55f, 1.05f },
              { 640, 2110, 46, 2.2f, 1.84f, 1.19f },
              { 840, 2380, 54, 2.7f, 1.8f, 1.55f },
              { 1050, 2630, 52, 2.25f, 1.77f, 1.41f },
              { 1150, 2930, 69, 2.8f, 1.84f, 2.1f },
              { 1220, 3260, 55, 2.22f, 1.88f, 1.66f },
              { 1360, 1840, 65, 2.5f, 2, 2.1f },
              { 1550, 2180, 66, 2.9f, 2.4f, 2.17f },
              { 1880, 2450, 48, 2.8f, 2.31f, 1.45f },
              { 860, 1880, 65, 2.35f, 2.85f, 1.85f },
              { 1110, 1920, 33, 2, 2.5f, 1.8f },
              { 1350, 2350, 71, 2.5f, 2.7f, 1.8f },
              { 1570, 2850, 34, 2.8f, 2.73f, 2.12f },
              { 1770, 3160, 70, 3, 2.8f, 2.2f },
              { 1460, 3270, 49, 2.5f, 2.8f, 1.8f },
              { 1970, 2550, 42, 2, 2.8f, 1.9f },
              { 926, 2400, 47, 1.8f, 2.5f, 1.62f } };
        set.AddTiles("SM_TR_TreeLeafGpB55", "SM_TR_TreeLeafGpB", "MI_TR_LucretiaTreeBkGum_Leaf01small",
            { 70, -1045, 50, 0.85f, 0.85f, 0.85f },
            extraSM_TR_TreeLeafGpB55);
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl1941 =
            { { 1400, 700, 0, 1, 1, 1 },
              { 1400, 800, 0, 1, 1, 1 },
              { 1400, 900, 0, 1, 1, 1 },
              { 1400, 1000, 0, 1, 1, 1 },
              { 1400, 1100, 0, 1, 1, 1 },
              { 1400, 1200, 0, 1, 1, 1 },
              { 1400, 1300, 0, 1, 1, 1 },
              { 1400, 1400, 0, 1, 1, 1 },
              { 1400, 1500, 0, 1, 1, 1 },
              { 1400, 1600, 0, 1, 1, 1 },
              { 1400, 1700, 0, 1, 1, 1 },
              { 1500, 700, 0, 1, 1, 1 },
              { 1500, 800, 0, 1, 1, 1 },
              { 1500, 900, 0, 1, 1, 1 },
              { 1500, 1000, 0, 1, 1, 1 },
              { 1500, 1100, 0, 1, 1, 1 },
              { 1500, 1200, 0, 1, 1, 1 },
              { 1500, 1300, 0, 1, 1, 1 },
              { 1500, 1400, 0, 1, 1, 1 },
              { 1500, 1500, 0, 1, 1, 1 },
              { 1500, 1600, 0, 1, 1, 1 },
              { 1500, 1700, 0, 1, 1, 1 },
              { 1600, 700, 0, 1, 1, 1 },
              { 1600, 800, 0, 1, 1, 1 },
              { 1600, 900, 0, 1, 1, 1 },
              { 1600, 1000, 0, 1, 1, 1 },
              { 1600, 1100, 0, 1, 1, 1 },
              { 1600, 1200, 0, 1, 1, 1 },
              { 1600, 1300, 0, 1, 1, 1 },
              { 1600, 1400, 0, 1, 1, 1 },
              { 1600, 1500, 0, 1, 1, 1 },
              { 1600, 1600, 0, 1, 1, 1 },
              { 1600, 1700, 0, 1, 1, 1 },
              { 1700, 700, 0, 1, 1, 1 },
              { 1700, 800, 0, 1, 1, 1 },
              { 1700, 900, 0, 1, 1, 1 },
              { 1700, 1000, 0, 1, 1, 1 },
              { 1700, 1100, 0, 1, 1, 1 },
              { 1700, 1200, 0, 1, 1, 1 },
              { 1700, 1300, 0, 1, 1, 1 },
              { 1700, 1400, 0, 1, 1, 1 },
              { 1700, 1500, 0, 1, 1, 1 },
              { 1700, 1600, 0, 1, 1, 1 },
              { 1700, 1700, 0, 1, 1, 1 },
              { 1800, 700, 0, 1, 1, 1 },
              { 1800, 800, 0, 1, 1, 1 },
              { 1800, 900, 0, 1, 1, 1 },
              { 1800, 1000, 0, 1, 1, 1 },
              { 1800, 1100, 0, 1, 1, 1 },
              { 1800, 1200, 0, 1, 1, 1 },
              { 1800, 1300, 0, 1, 1, 1 },
              { 1800, 1400, 0, 1, 1, 1 },
              { 1800, 1500, 0, 1, 1, 1 },
              { 1800, 1600, 0, 1, 1, 1 },
              { 1800, 1700, 0, 1, 1, 1 },
              { 1400, 400, 0, 1, 1, 1 },
              { 1400, 500, 0, 1, 1, 1 },
              { 1400, 600, 0, 1, 1, 1 },
              { 1500, 400, 0, 1, 1, 1 },
              { 1500, 500, 0, 1, 1, 1 },
              { 1500, 600, 0, 1, 1, 1 },
              { 1600, 400, 0, 1, 1, 1 },
              { 1600, 500, 0, 1, 1, 1 },
              { 1600, 600, 0, 1, 1, 1 } };
        set.AddTiles("SM_PlaneHrCl1941", "SM_PlaneHrCl", "MI_Chusei_LucretiaForest_GroundGrassA",
            { 1300, 1700, 0, 1, 1, 1 },
            extraSM_PlaneHrCl1941);
        return "Jackie Iaukea";
    }
    if (Named(level, "05Gendai_060MoribeSeishi00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl33", "SM_PlaneHrCl", "MI_Gendai_MoribeSeishi_Ground_Opt",
            { -1738.749f, 850, -2, 23.875f, 10, 1 },
            { { -2000, 0, -18, 100, 260, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl43 =
            { { 0, -2370, 79, 3, 7, 1 },
              { -1050, -6220, 79, 74, 14, 1 },
              { 0, -6220, 79, 74, 7, 1 },
              { 1050, -6220, 79, 74, 14, 1 },
              { -2350, -5890, 78.5f, 85, 12, 1 },
              { 2350, -5900, 78.5f, 85, 12, 1 },
              { 2110, -2105, 78.2f, 9.5f, 21.2f, 1 },
              { -2110, -2105, 78.2f, 9.5f, 21.2f, 1 },
              { -4580, -5680, 78, 96, 33, 1 },
              { 4580, -5680, 78, 96, 33, 1 },
              { 0, 6780, -6.5f, 99, 115, 1 } };
        set.AddTiles("SM_PlaneHrCl43", "SM_PlaneHrCl", "MI_Gendai_MoribeSeishi_FloorTileA_Opt",
            { 0, -1720, 79, 10, 7, 1 },
            extraSM_PlaneHrCl43);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA64 =
            { { -1900, 1960, 25, 1.45f, 1.45f, 1.45f },
              { -1428, 2140, 25, 1.78f, 1.78f, 1.78f },
              { -1120, 1940, 25, 1.67f, 1.67f, 1.67f },
              { -648, 1810, 25, 1.56f, 1.56f, 1.56f },
              { -340, 2010, 25, 1.45f, 1.45f, 1.45f },
              { 132, 1960, 25, 1.78f, 1.78f, 1.78f },
              { 440, 2140, 25, 1.67f, 1.67f, 1.67f },
              { 912, 1940, 25, 1.56f, 1.56f, 1.56f },
              { 1220, 1810, 25, 1.45f, 1.45f, 1.45f },
              { 1692, 2010, 25, 1.78f, 1.78f, 1.78f },
              { 2000, 1960, 25, 1.67f, 1.67f, 1.67f },
              { -2600, -2740, 115, 1.45f, 1.45f, 1.45f },
              { -2128, -2920, 115, 1.78f, 1.78f, 1.78f },
              { -1820, -2720, 115, 1.67f, 1.67f, 1.67f },
              { -1348, -2590, 115, 1.56f, 1.56f, 1.56f },
              { -1040, -2790, 115, 1.45f, 1.45f, 1.45f },
              { -568, -2740, 115, 1.78f, 1.78f, 1.78f },
              { -260, -2920, 115, 1.67f, 1.67f, 1.67f },
              { 212, -2720, 115, 1.56f, 1.56f, 1.56f },
              { 520, -2590, 115, 1.45f, 1.45f, 1.45f },
              { 992, -2790, 115, 1.78f, 1.78f, 1.78f },
              { 1300, -2740, 115, 1.67f, 1.67f, 1.67f },
              { -3303, -3902, 412.5f, 3.105f, 1.667f, 1.667f },
              { -3095, -3788, 389.5f, 3.105f, 1.667f, 1.667f },
              { -3203, -3830, 547.05f, 3.105f, 1.667f, 1.667f },
              { -2841, -3704, 482.1f, 3.753f, 2.015f, 2.015f },
              { -2633, -3590, 454.3f, 3.753f, 2.015f, 2.015f },
              { -2741, -3632, 644.73f, 3.753f, 2.015f, 2.015f },
              { -2379, -3900, 418.3f, 3.159f, 1.696f, 1.696f },
              { -2171, -3786, 394.9f, 3.159f, 1.696f, 1.696f },
              { -2279, -3828, 555.19f, 3.159f, 1.696f, 1.696f },
              { -1917, -4097, 441.5f, 3.375f, 1.813f, 1.813f },
              { -1709, -3983, 416.5f, 3.375f, 1.813f, 1.813f },
              { -1817, -4025, 587.75f, 3.375f, 1.813f, 1.813f },
              { -1455, -3822, 505.3f, 3.969f, 2.131f, 2.131f },
              { -1247, -3708, 475.9f, 3.969f, 2.131f, 2.131f },
              { -1355, -3750, 677.29f, 3.969f, 2.131f, 2.131f },
              { -993, -3902, 412.5f, 3.105f, 1.667f, 1.667f },
              { -785, -3788, 389.5f, 3.105f, 1.667f, 1.667f },
              { -893, -3830, 547.05f, 3.105f, 1.667f, 1.667f },
              { -531, -3704, 482.1f, 3.753f, 2.015f, 2.015f },
              { -323, -3590, 454.3f, 3.753f, 2.015f, 2.015f },
              { -431, -3632, 644.73f, 3.753f, 2.015f, 2.015f },
              { -69, -3900, 418.3f, 3.159f, 1.696f, 1.696f },
              { 139, -3786, 394.9f, 3.159f, 1.696f, 1.696f },
              { 31, -3828, 555.19f, 3.159f, 1.696f, 1.696f },
              { 393, -4097, 441.5f, 3.375f, 1.813f, 1.813f },
              { 601, -3983, 416.5f, 3.375f, 1.813f, 1.813f },
              { 493, -4025, 587.75f, 3.375f, 1.813f, 1.813f },
              { 855, -3822, 505.3f, 3.969f, 2.131f, 2.131f },
              { 1063, -3708, 475.9f, 3.969f, 2.131f, 2.131f },
              { 955, -3750, 677.29f, 3.969f, 2.131f, 2.131f },
              { 1317, -3902, 412.5f, 3.105f, 1.667f, 1.667f },
              { 1525, -3788, 389.5f, 3.105f, 1.667f, 1.667f },
              { 1417, -3830, 547.05f, 3.105f, 1.667f, 1.667f },
              { -3303, 2798, 315.5f, 3.105f, 1.667f, 1.667f },
              { -3095, 2912, 292.5f, 3.105f, 1.667f, 1.667f },
              { -3203, 2870, 450.05f, 3.105f, 1.667f, 1.667f },
              { -2841, 2600, 385.1f, 3.753f, 2.015f, 2.015f },
              { -2633, 2714, 357.3f, 3.753f, 2.015f, 2.015f },
              { -2741, 2672, 547.73f, 3.753f, 2.015f, 2.015f },
              { -2379, 2796, 321.3f, 3.159f, 1.696f, 1.696f },
              { -2171, 2910, 297.9f, 3.159f, 1.696f, 1.696f },
              { -2279, 2868, 458.19f, 3.159f, 1.696f, 1.696f },
              { -1917, 2993, 344.5f, 3.375f, 1.813f, 1.813f },
              { -1709, 3107, 319.5f, 3.375f, 1.813f, 1.813f },
              { -1817, 3065, 490.75f, 3.375f, 1.813f, 1.813f },
              { -1455, 2718, 408.3f, 3.969f, 2.131f, 2.131f },
              { -1247, 2832, 378.9f, 3.969f, 2.131f, 2.131f },
              { -1355, 2790, 580.29f, 3.969f, 2.131f, 2.131f },
              { -993, 2798, 315.5f, 3.105f, 1.667f, 1.667f },
              { -785, 2912, 292.5f, 3.105f, 1.667f, 1.667f },
              { -893, 2870, 450.05f, 3.105f, 1.667f, 1.667f },
              { -531, 2600, 385.1f, 3.753f, 2.015f, 2.015f },
              { -323, 2714, 357.3f, 3.753f, 2.015f, 2.015f },
              { -431, 2672, 547.73f, 3.753f, 2.015f, 2.015f },
              { -69, 2796, 321.3f, 3.159f, 1.696f, 1.696f },
              { 139, 2910, 297.9f, 3.159f, 1.696f, 1.696f },
              { 31, 2868, 458.19f, 3.159f, 1.696f, 1.696f },
              { 393, 2993, 344.5f, 3.375f, 1.813f, 1.813f },
              { 601, 3107, 319.5f, 3.375f, 1.813f, 1.813f },
              { 493, 3065, 490.75f, 3.375f, 1.813f, 1.813f },
              { 855, 2718, 408.3f, 3.969f, 2.131f, 2.131f },
              { 1063, 2832, 378.9f, 3.969f, 2.131f, 2.131f },
              { 955, 2790, 580.29f, 3.969f, 2.131f, 2.131f },
              { 1317, 2798, 315.5f, 3.105f, 1.667f, 1.667f },
              { 1525, 2912, 292.5f, 3.105f, 1.667f, 1.667f },
              { 1417, 2870, 450.05f, 3.105f, 1.667f, 1.667f } };
        set.AddTiles("SM_TR_TreeLeafGpA64", "SM_TR_TreeLeafGpA", "MI_Gendai_MoribeSeishi_TreeBkGum_Leaf01_Opt",
            { 845, 1040, 30, 0.7f, 0.7f, 0.7f },
            extraSM_TR_TreeLeafGpA64);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeTrunkTallB =
            { { -3210, -3830, 74, 2.3f, 2.3f, 1.265f },
              { -2748, -3632, 74, 2.78f, 2.78f, 1.529f },
              { -2286, -3828, 74, 2.34f, 2.34f, 1.287f },
              { -1824, -4025, 74, 2.5f, 2.5f, 1.375f },
              { -1362, -3750, 74, 2.94f, 2.94f, 1.617f },
              { -900, -3830, 74, 2.3f, 2.3f, 1.265f },
              { -438, -3632, 74, 2.78f, 2.78f, 1.529f },
              { 24, -3828, 74, 2.34f, 2.34f, 1.287f },
              { 486, -4025, 74, 2.5f, 2.5f, 1.375f },
              { 948, -3750, 74, 2.94f, 2.94f, 1.617f },
              { 1410, -3830, 74, 2.3f, 2.3f, 1.265f },
              { -3210, 2870, -23, 2.3f, 2.3f, 1.265f },
              { -2748, 2672, -23, 2.78f, 2.78f, 1.529f },
              { -2286, 2868, -23, 2.34f, 2.34f, 1.287f },
              { -1824, 3065, -23, 2.5f, 2.5f, 1.375f },
              { -1362, 2790, -23, 2.94f, 2.94f, 1.617f },
              { -900, 2870, -23, 2.3f, 2.3f, 1.265f },
              { -438, 2672, -23, 2.78f, 2.78f, 1.529f },
              { 24, 2868, -23, 2.34f, 2.34f, 1.287f },
              { 486, 3065, -23, 2.5f, 2.5f, 1.375f },
              { 948, 2790, -23, 2.94f, 2.94f, 1.617f },
              { 1410, 2870, -23, 2.3f, 2.3f, 1.265f } };
        set.AddTiles("SM_TR_TreeTrunkTallB", "SM_TR_TreeTrunkTallC", "MI_Gendai_MoribeSeishi_American_ElmBranches_editB_Opt",
            { -893.567f, -922.547f, 20.498f, 1.9f, 1.9f, 0.8f },
            extraSM_TR_TreeTrunkTallB);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA69 =
            { { -2643, -3302, 133, 1.5f, 1.4f, 1.5f },
              { -2181, -3498, 133, 1.5f, 1.4f, 1.5f },
              { -1257, -3420, 133, 1.5f, 1.4f, 1.5f },
              { -795, -3500, 133, 1.5f, 1.4f, 1.5f },
              { 129, -3498, 133, 1.5f, 1.4f, 1.5f },
              { 591, -3695, 133, 1.5f, 1.4f, 1.5f },
              { 1515, -3500, 133, 1.5f, 1.4f, 1.5f },
              { -2643, 2342, 36, 1.5f, 1.4f, 1.5f },
              { -2181, 2538, 36, 1.5f, 1.4f, 1.5f },
              { -1257, 2460, 36, 1.5f, 1.4f, 1.5f },
              { -795, 2540, 36, 1.5f, 1.4f, 1.5f },
              { 129, 2538, 36, 1.5f, 1.4f, 1.5f },
              { 591, 2735, 36, 1.5f, 1.4f, 1.5f },
              { 1515, 2540, 36, 1.5f, 1.4f, 1.5f } };
        set.AddTiles("SM_TR_TreeLeafGpA69", "SM_TR_TreeLeafGpA", "MI_Gendai_MoribeSeishi_TreeBkGum_Leaf01_Opt",
            { -765, -870, 5, 0.594f, 0.594f, 0.594f },
            extraSM_TR_TreeLeafGpA69);
        return "Moribe";
    }
    if (Named(level, "06Mirai_000WorldMap00_Battle_Env"))
    {
        set.AddTiles("Plane", "Plane", "MI_Mirai_WorldMapBT_Asfalt",
            { 0, 0, 0, 50, 71, 50 },
            { { -4000, 0, -2, 240, 360, 50 } });
        static constexpr std::initializer_list<Shape> extraSM_Chusei_LucretiaForest_TreeB5 =
            { { -830, 2690, 0, 0.8f, 0.8f, 0.84f },
              { -856, 3290, 0, 1, 1, 0.93f },
              { -840, 4460, 0, 0.95f, 0.95f, 0.9f },
              { 685, 2990, 0, 0.8f, 0.8f, 0.86f },
              { 685, 4160, 0, 0.8f, 0.8f, 0.86f },
              { -685, 5330, 0, 0.8f, 0.8f, 0.86f },
              { 685, 5330, 0, 0.8f, 0.8f, 0.86f },
              { -685, 6500, 0, 0.8f, 0.8f, 0.86f },
              { 685, 6500, 0, 0.8f, 0.8f, 0.86f } };
        set.AddTiles("SM_Chusei_LucretiaForest_TreeB5", "SM_Chusei_LucretiaForest_TreeB", "MI_Mirai_WorldMapBT_TreeBranchA_Opt",
            { -790, 1810, 10, 1, 1, 1 },
            extraSM_Chusei_LucretiaForest_TreeB5, true, 2);
        static constexpr std::initializer_list<Shape> extraSM_Mirai_WorldMap_CmnBldB5 =
            { { -1540, 3015, -95, 10, 10, 13 },
              { -1580, 4180, -95, 12, 12, 11 },
              { -2750, 3070, -95, 12, 12, 18 },
              { -2830, 4460, -95, 12.5f, 12.5f, 17 },
              { -1800, 5700, -95, 13, 13, 20 },
              { 1170, 3050, -110, 10, 10, 10 },
              { 1240, 4300, -95, 11, 11, 14 },
              { 1310, 5580, -95, 11, 11, 16 },
              { -1310, 6900, -100, 11.5f, 11.5f, 15 },
              { 1310, 6900, -100, 11.5f, 11.5f, 11 },
              { -1440, 8140, -100, 11.5f, 11.5f, 19 },
              { 1440, 8140, -100, 11.5f, 11.5f, 15 },
              { -1310, 9380, -100, 11.5f, 11.5f, 11 },
              { 1310, 9380, -100, 11.5f, 11.5f, 19 },
              { -1440, 10620, -100, 11.5f, 11.5f, 15 },
              { 1440, 10620, -100, 11.5f, 11.5f, 11 },
              { -4190, 2700, -100, 12, 12, 13 },
              { -4190, 4050, -100, 12, 12, 17 },
              { -4190, 5400, -100, 12, 12, 21 },
              { -4190, 6750, -100, 12, 12, 13 },
              { -4190, 8100, -100, 12, 12, 17 },
              { -4190, 9450, -100, 12, 12, 21 },
              { -1950, -6100, -100, 14, 14, 17 },
              { -300, -6100, -100, 14, 14, 19 },
              { 1350, -6100, -100, 14, 14, 21 } };
        set.AddTiles("SM_Mirai_WorldMap_CmnBldB5", "SM_Mirai_WorldMap_CmnBldB", "MI_Mirai_WorldMap_CmnBldBa",
            { 540, -4195, -100, 13, 13, 13 },
            extraSM_Mirai_WorldMap_CmnBldB5);
        static constexpr std::initializer_list<Shape> extraSM_Mirai_WorldMap_RoadEdgeCv9 =
            { { 0, 2200, -4, 1.75f, 3, 1 },
              { 0, 2550, -4, 1.75f, 3, 1 },
              { 0, 2890, -4, 1.75f, 3, 1 },
              { 0, 3230, -4, 1.75f, 3, 1 },
              { 0, 3570, -4, 1.75f, 3, 1 },
              { 0, 3910, -4, 1.75f, 3, 1 },
              { 0, 4250, -4, 1.75f, 3, 1 },
              { 0, 4590, -4, 1.75f, 3, 1 },
              { 0, 4930, -4, 1.75f, 3, 1 },
              { 0, 5270, -4, 1.75f, 3, 1 },
              { 0, 5610, -4, 1.75f, 3, 1 },
              { 0, 5950, -4, 1.75f, 3, 1 },
              { 0, 6290, -4, 1.75f, 3, 1 },
              { 0, 6630, -4, 1.75f, 3, 1 },
              { 0, 6970, -4, 1.75f, 3, 1 } };
        set.AddTiles("SM_Mirai_WorldMap_RoadEdgeCv9", "SM_Mirai_WorldMap_RoadEdgeCv", "MI_Mirai_WorldMapBT_RoadWhite",
            { 0, -170, -4, 1.75f, 3, 1 },
            extraSM_Mirai_WorldMap_RoadEdgeCv9);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpB =
            { { -601, 2480, 51, 1.22f, 1.27f, 1.2f },
              { 601, 2480, 51, 1.22f, 1.27f, 1.2f },
              { -601, 2870, 51, 1.22f, 1.37f, 1.2f },
              { 601, 2870, 51, 1.22f, 1.37f, 1.2f },
              { -601, 3260, 51, 1.22f, 1.47f, 1.2f },
              { 601, 3260, 51, 1.22f, 1.47f, 1.2f },
              { -601, 3650, 51, 1.22f, 1.27f, 1.2f },
              { 601, 3650, 51, 1.22f, 1.27f, 1.2f },
              { -601, 4040, 51, 1.22f, 1.37f, 1.2f },
              { 601, 4040, 51, 1.22f, 1.37f, 1.2f },
              { -601, 4430, 51, 1.22f, 1.47f, 1.2f },
              { 601, 4430, 51, 1.22f, 1.47f, 1.2f },
              { -601, 4820, 51, 1.22f, 1.27f, 1.2f },
              { 601, 4820, 51, 1.22f, 1.27f, 1.2f },
              { -601, 5210, 51, 1.22f, 1.37f, 1.2f },
              { 601, 5210, 51, 1.22f, 1.37f, 1.2f },
              { -601, 5600, 51, 1.22f, 1.47f, 1.2f },
              { 601, 5600, 51, 1.22f, 1.47f, 1.2f },
              { -601, 5990, 51, 1.22f, 1.27f, 1.2f },
              { 601, 5990, 51, 1.22f, 1.27f, 1.2f },
              { -601, 6380, 51, 1.22f, 1.37f, 1.2f },
              { 601, 6380, 51, 1.22f, 1.37f, 1.2f } };
        set.AddTiles("SM_TR_TreeLeafGpB", "SM_TR_TreeLeafGpB", "MI_Mirai_WorldMapBT_TreeLeafA_Opt",
            { -1080, 700, 50, 1, 1, 1 },
            extraSM_TR_TreeLeafGpB);
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl3x3a85 =
            { { -500, 2450, 0.5f, 1, 1, 1 },
              { -200, 2450, 0.5f, 1, 1, 1 },
              { 100, 2450, 0.5f, 1, 1, 1 },
              { 400, 2450, 0.5f, 1, 1, 1 },
              { -500, 2750, 0.5f, 1, 1, 1 },
              { -200, 2750, 0.5f, 1, 1, 1 },
              { 100, 2750, 0.5f, 1, 1, 1 },
              { 400, 2750, 0.5f, 1, 1, 1 },
              { -500, 3050, 0.5f, 1, 1, 1 },
              { -200, 3050, 0.5f, 1, 1, 1 },
              { 100, 3050, 0.5f, 1, 1, 1 },
              { 400, 3050, 0.5f, 1, 1, 1 },
              { -500, 3350, 0.5f, 1, 1, 1 },
              { -200, 3350, 0.5f, 1, 1, 1 },
              { 100, 3350, 0.5f, 1, 1, 1 },
              { 400, 3350, 0.5f, 1, 1, 1 },
              { -500, 3650, 0.5f, 1, 1, 1 },
              { -200, 3650, 0.5f, 1, 1, 1 },
              { 100, 3650, 0.5f, 1, 1, 1 },
              { 400, 3650, 0.5f, 1, 1, 1 },
              { -500, 3950, 0.5f, 1, 1, 1 },
              { -200, 3950, 0.5f, 1, 1, 1 },
              { 100, 3950, 0.5f, 1, 1, 1 },
              { 400, 3950, 0.5f, 1, 1, 1 },
              { -500, 4250, 0.5f, 1, 1, 1 },
              { -200, 4250, 0.5f, 1, 1, 1 },
              { 100, 4250, 0.5f, 1, 1, 1 },
              { 400, 4250, 0.5f, 1, 1, 1 },
              { -500, 4550, 0.5f, 1, 1, 1 },
              { -200, 4550, 0.5f, 1, 1, 1 },
              { 100, 4550, 0.5f, 1, 1, 1 },
              { 400, 4550, 0.5f, 1, 1, 1 },
              { -500, 4850, 0.5f, 1, 1, 1 },
              { -200, 4850, 0.5f, 1, 1, 1 },
              { 100, 4850, 0.5f, 1, 1, 1 },
              { 400, 4850, 0.5f, 1, 1, 1 },
              { -500, 5150, 0.5f, 1, 1, 1 },
              { -200, 5150, 0.5f, 1, 1, 1 },
              { 100, 5150, 0.5f, 1, 1, 1 },
              { 400, 5150, 0.5f, 1, 1, 1 },
              { -500, 5450, 0.5f, 1, 1, 1 },
              { -200, 5450, 0.5f, 1, 1, 1 },
              { 100, 5450, 0.5f, 1, 1, 1 },
              { 400, 5450, 0.5f, 1, 1, 1 },
              { -500, 5750, 0.5f, 1, 1, 1 },
              { -200, 5750, 0.5f, 1, 1, 1 },
              { 100, 5750, 0.5f, 1, 1, 1 },
              { 400, 5750, 0.5f, 1, 1, 1 },
              { -500, 6050, 0.5f, 1, 1, 1 },
              { -200, 6050, 0.5f, 1, 1, 1 },
              { 100, 6050, 0.5f, 1, 1, 1 },
              { 400, 6050, 0.5f, 1, 1, 1 },
              { -500, 6350, 0.5f, 1, 1, 1 },
              { -200, 6350, 0.5f, 1, 1, 1 },
              { 100, 6350, 0.5f, 1, 1, 1 },
              { 400, 6350, 0.5f, 1, 1, 1 },
              { -500, 6650, 0.5f, 1, 1, 1 },
              { -200, 6650, 0.5f, 1, 1, 1 },
              { 100, 6650, 0.5f, 1, 1, 1 },
              { 400, 6650, 0.5f, 1, 1, 1 },
              { -500, 6950, 0.5f, 1, 1, 1 },
              { -200, 6950, 0.5f, 1, 1, 1 },
              { 100, 6950, 0.5f, 1, 1, 1 },
              { 400, 6950, 0.5f, 1, 1, 1 },
              { -500, 7250, 0.5f, 1, 1, 1 },
              { -200, 7250, 0.5f, 1, 1, 1 },
              { 100, 7250, 0.5f, 1, 1, 1 },
              { 400, 7250, 0.5f, 1, 1, 1 } };
        set.AddTiles("SM_PlaneHrCl3x3a85", "SM_PlaneHrCl3x3a", "MI_Mirai_WorldMapBT_Asfalt_NE",
            { -200, 2150, 0.5f, 1, 1, 1 },
            extraSM_PlaneHrCl3x3a85);
        return "Near Future city";
    }
    if (Named(level, "06Mirai_000WorldMap01_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraPlane =
            { { 0, 7295, 0, 50, 71, 50 },
              { 0, -6905, 0, 50, 71, 50 },
              { -3200, 7995, 0, 14, 71, 50 },
              { -3200, -8105, 0, 14, 71, 50 },
              { -7800, 0, -2, 78, 300, 50 },
              { 4300, 0, -1, 36, 232, 50 } };
        set.AddTiles("Plane", "Plane", "MI_Mirai_WorldMapBTFar_Asfalt_NE_Opt",
            { 0, 195, 0, 50, 71, 50 },
            extraPlane);
        static constexpr std::initializer_list<Shape> extraSM_Mirai_WorldMap_CmnBldA100 =
            { { -4450, 4913, -48, 6.8f, 6.7f, 7 },
              { -4397, 5716, -48, 6.2f, 6, 8.1f },
              { -4450, 7322, -48, 5.7f, 6.3f, 7.7f },
              { -4397, 8125, -48, 6.1f, 7.2f, 5.5f },
              { -3493, 4210, -48, 6.1f, 7.2f, 5.5f },
              { -3387, 5816, -48, 6, 6, 8.9f },
              { -3493, 6619, -48, 6.8f, 6.2f, 5.8f },
              { -2643, 3650, -48, 7.4f, 7.2f, 8.1f },
              { -2590, 4453, -48, 5.7f, 6.7f, 6.6f },
              { -2643, 6059, -48, 6.9f, 6.2f, 5.5f },
              { -2590, 6862, -48, 6, 6.3f, 6.8f },
              { -1780, 4553, -48, 6.2f, 6.7f, 5.8f },
              { -1727, 5356, -48, 7.4f, 6, 7 },
              { -903, 3650, -48, 6.9f, 7.2f, 7.7f },
              { -797, 5256, -48, 6.8f, 6, 6.8f },
              { 847, 3750, -48, 5.7f, 7.2f, 7 },
              { 900, 4553, -48, 6.1f, 6.7f, 8.1f },
              { -4503, -4110, -48, 6.2f, 6, 8.1f },
              { -4397, -5716, -48, 5.7f, 6.3f, 7.7f },
              { -4503, -6519, -48, 6.1f, 7.2f, 5.5f },
              { -4397, -8125, -48, 6, 6, 8.9f },
              { -3493, -4210, -48, 6, 6, 8.9f },
              { -3440, -5013, -48, 6.8f, 6.2f, 5.8f },
              { -3493, -6619, -48, 7.4f, 7.2f, 8.1f },
              { -3440, -7422, -48, 5.7f, 6.7f, 6.6f },
              { -2590, -4453, -48, 6.9f, 6.2f, 5.5f },
              { -2537, -5256, -48, 6, 6.3f, 6.8f },
              { -2590, -6862, -48, 6.2f, 6.7f, 5.8f },
              { -1833, -3750, -48, 7.4f, 6, 7 },
              { -1727, -5356, -48, 6.1f, 6.3f, 6.6f },
              { -1833, -6159, -48, 6.9f, 7.2f, 7.7f },
              { -903, -3650, -48, 6.8f, 6, 6.8f },
              { -850, -4453, -48, 6.2f, 6.2f, 8.9f },
              { 900, -4553, -48, 6, 6.2f, 7.7f },
              { 1687, -3650, -48, 5.7f, 6, 5.8f },
              { -4350, 2840, -70, 8, 7, 7 },
              { -4350, -2870, -70, 8, 7.4f, 8.2f },
              { -4740, 1640, -40, 8, 8.2f, 9 },
              { -4800, -1540, -40, 8, 8.2f, 9 },
              { -870, -6030, -55, 7.4f, 7.6f, 6.7f },
              { -1730, -6910, -60, 7.3f, 8, 10.4f },
              { -2620, -7750, -45, 7.8f, 8.6f, 8.8f },
              { 935, -5240, -50, 6.7f, 7.1f, 6.5f },
              { 1610, -2875, -65, 5.6f, 5.9f, 6.7f },
              { -870, 6030, -55, 7.4f, 7.6f, 8 },
              { -1730, 6910, -60, 7.3f, 8, 10.4f },
              { -2620, 7750, -45, 7.8f, 8.6f, 8.8f },
              { 935, 5240, -50, 6.7f, 7.1f, 6.5f },
              { 1610, 2875, -65, 5.6f, 5.9f, 6.7f } };
        set.AddTiles("SM_Mirai_WorldMap_CmnBldA100", "SM_Mirai_WorldMap_CmnBldA_Opt", "MI_Mirai_WorldMapBTFar_CmnBldA",
            { -1845, 2945, -50, 6.125f, 6.125f, 6.125f },
            extraSM_Mirai_WorldMap_CmnBldA100);
        set.AddTiles("SM_Mirai_WorldMapBT_RoadLineMgA_Opt", "SM_Mirai_WorldMapBT_RoadLine_MgA_Opt", "MI_Mirai_WorldMapBTFar_RoadWhite_Opt",
            { 0, 0, 0, 1, 1, 1 },
            { { 0, 7078, 0, 1, 1, 1 },
              { 0, -7078, 0, 1, 1, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_Mirai_WorldMap_CmnBldB19 =
            { { -4503, 4110, -48, 6, 7.2f, 8.7f },
              { -4503, 6519, -48, 7.4f, 6.2f, 9.9f },
              { -3440, 5013, -48, 6.9f, 6.7f, 10.2f },
              { -3440, 7422, -48, 6.2f, 6.3f, 10.5f },
              { -2537, 5256, -48, 6.1f, 6, 11.55f },
              { -1833, 3750, -48, 6.8f, 7.2f, 13.35f },
              { -1833, 6159, -48, 5.7f, 6.2f, 12.15f },
              { -850, 4453, -48, 6, 6.7f, 8.25f },
              { 1687, 3650, -48, 6.2f, 7.2f, 10.2f },
              { -4450, -4913, -48, 7.4f, 6.2f, 9.9f },
              { -4450, -7322, -48, 6.9f, 6.7f, 10.2f },
              { -3387, -5816, -48, 6.2f, 6.3f, 10.5f },
              { -2643, -3650, -48, 6.1f, 6, 11.55f },
              { -2643, -6059, -48, 6.8f, 7.2f, 13.35f },
              { -1780, -4553, -48, 5.7f, 6.2f, 12.15f },
              { -797, -5256, -48, 7.4f, 6.3f, 8.7f },
              { 847, -3750, -48, 6.9f, 6, 9.9f },
              { -150, 3650, -20, 3.4f, 4, 4 },
              { -280, 4120, -20, 3.4f, 3.9f, 5 },
              { -305, -3620, -20, 3.45f, 4, 5 },
              { -220, -4180, -20, 3.1f, 3.9f, 4.6f },
              { -990, -6900, -55, 7, 8, 11.5f },
              { -990, 6900, -55, 7, 8, 11.5f } };
        set.AddTiles("SM_Mirai_WorldMap_CmnBldB19", "SM_Mirai_WorldMap_CmnBldB", "MI_Mirai_WorldMap_CmnBldB",
            { -925, -2825, -20, 3, 3, 3 },
            extraSM_Mirai_WorldMap_CmnBldB19);
        return "Near Future city skyline";
    }
    if (Named(level, "06Mirai_010Park00_Battle_Env"))
    {
        set.AddTiles("Plane357", "Plane", "MI_Mirai_Park_Lake_B",
            { 0, 2755, -13, 65, 32.5f, 1.3f },
            { { -5000, 9600, -10.5f, 200, 168, 1.3f } });
        return "Public Park battle";
    }
    if (Named(level, "06Mirai_050Warehouse00_Battle_Env"))
    {
        set.AddTiles("Plane359", "Plane", "MI_Mirai_Warehouse_Sea_day_Battle",
            { 1560, 300, -143, 97.5f, 97.5f, 97.5f },
            { { 1560, 10050, -143, 97.5f, 97.5f, 97.5f },
              { 1560, -9450, -143, 97.5f, 97.5f, 97.5f },
              { -8189, 300, -143.6f, 97.5f, 330, 97.5f } });
        return "Warehouse";
    }
    if (Named(level, "07Bakuma_000OdeCastle01_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl909 =
            { { 2690, -7350, -154, 24.5f, 15, -1 },
              { 2690, -4900, -154, 24.5f, 15, -1 },
              { 2690, -2450, -154, 24.5f, 15, -1 },
              { 2690, 0, -154, 24.5f, 15, -1 },
              { 2690, 2450, -154, 24.5f, 15, -1 },
              { 2690, 4900, -154, 24.5f, 15, -1 },
              { 1190, -7350, -154, 24.5f, 15, -1 },
              { 1190, -4900, -154, 24.5f, 15, -1 },
              { 1190, -2450, -154, 24.5f, 15, -1 },
              { 1190, 0, -154, 24.5f, 15, -1 },
              { 1190, 2450, -154, 24.5f, 15, -1 },
              { 1190, 4900, -154, 24.5f, 15, -1 },
              { -310, -7350, -154, 24.5f, 15, -1 },
              { -310, -4900, -154, 24.5f, 15, -1 },
              { -310, -2450, -154, 24.5f, 15, -1 },
              { -310, 0, -154, 24.5f, 15, -1 },
              { -310, 2450, -154, 24.5f, 15, -1 },
              { -310, 4900, -154, 24.5f, 15, -1 },
              { -1810, -7350, -154, 24.5f, 15, -1 },
              { -1810, -4900, -154, 24.5f, 15, -1 },
              { -1810, -2450, -1300, 24.5f, 15, -1 },
              { -1810, 0, -1300, 24.5f, 15, -1 },
              { -1810, 2450, -154, 24.5f, 15, -1 },
              { -1810, 4900, -154, 24.5f, 15, -1 },
              { -3300, -12600, -1520, 42, 33, -1 },
              { -3300, -8400, -1520, 42, 33, -1 },
              { -3300, -4200, -1520, 42, 33, -1 },
              { -3300, 0, -1520, 42, 33, -1 },
              { -3300, 4200, -1520, 42, 33, -1 },
              { -3300, 8400, -1520, 42, 33, -1 },
              { -6600, -12600, -1520, 42, 33, -1 },
              { -6600, -8400, -1520, 42, 33, -1 },
              { -6600, -4200, -1520, 42, 33, -1 },
              { -6600, 0, -1520, 42, 33, -1 },
              { -6600, 4200, -1520, 42, 33, -1 },
              { -6600, 8400, -1520, 42, 33, -1 },
              { 880, 1695, 149, 24.5f, 22, -1 },
              { 880, 4145, 149, 24.5f, 22, -1 },
              { 880, 6595, 149, 24.5f, 22, -1 },
              { -1320, 1695, 149, 24.5f, 15, -1 },
              { -1320, 4145, 149, 24.5f, 15, -1 },
              { -1320, 6595, 149, 24.5f, 15, -1 } };
        set.AddTiles("SM_PlaneHrCl909", "SM_Cmn_Plane_PivotEdge", "MI_Bakuma_OdeCastle_Battle_GroundA_Opt",
            { 450.289f, -895, -0.1f, 24.5f, 15, -1 },
            extraSM_PlaneHrCl909);
        static constexpr std::initializer_list<Shape> extraSM_PlaneVt399 =
            { { 880, 2028, 149, 4, 3.15f, -1 },
              { 880, 2428, 149, 4, 3.15f, -1 },
              { 880, 2828, 149, 4, 3.15f, -1 },
              { 880, 3228, 149, 4, 3.15f, -1 },
              { 880, 3628, 149, 4, 3.15f, -1 },
              { 880, 4028, 149, 4, 3.15f, -1 },
              { 880, 4428, 149, 4, 3.15f, -1 },
              { 880, 4828, 149, 4, 3.15f, -1 },
              { 880, 5228, 149, 4, 3.15f, -1 },
              { 880, 5628, 149, 4, 3.15f, -1 },
              { 880, 6028, 149, 4, 3.15f, -1 },
              { 880, 6428, 149, 4, 3.15f, -1 },
              { 880, 6828, 149, 4, 3.15f, -1 } };
        set.AddTiles("SM_PlaneVt399", "SM_Cmn_Plane_PivotEdge", "MI_Bakuma_OdeCastle_StoneWallTileB_Opt",
            { 879.948f, 1630.852f, 150.011f, 2, 2, -1 },
            extraSM_PlaneVt399);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA250 =
            { { 195, 1900, 177, 0.68f, 0.68f, 0.68f },
              { 232, 2080, 180, 0.74f, 0.74f, 0.74f },
              { 170, 2240, 171, 0.68f, 0.68f, 0.68f },
              { 105, 2410, 179, 0.77f, 0.77f, 0.77f },
              { 222, 2630, 182, 0.85f, 0.85f, 0.85f },
              { -240, 2925, 172, 0.71f, 0.71f, 0.71f },
              { -205, 3080, 171, 0.67f, 0.67f, 0.67f },
              { -178, 3210, 184, 0.91f, 0.91f, 0.91f },
              { -250, 3760, 182, 0.8f, 0.8f, 0.8f },
              { -142, 3940, 179, 0.68f, 0.68f, 0.68f },
              { -637, -3700, -120, 0.88f, 0.88f, 0.88f },
              { -673, -3900, -120, 0.69f, 0.69f, 0.69f },
              { -655, -4070, -125, 0.72f, 0.72f, 0.72f },
              { -670, -4350, -123, 0.82f, 0.82f, 0.82f },
              { -690, -4560, -125, 0.71f, 0.71f, 0.71f } };
        set.AddTiles("SM_TR_TreeLeafGpA250", "SM_Bakuma_OdeCastle_TreeLeafGpA_Opt", "MI_Bakuma_OdeCastle_TreeBkGum_Leaf02_Opt",
            { -479.504f, 939.403f, 35, 0.5f, 0.5f, 0.5f },
            extraSM_TR_TreeLeafGpA250);
        return "Edo castle courtyard";
    }
    if (Named(level, "08Last_000LucretiaLast00_Battle_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_Cmn_Plane_PivotEdge =
            { { 3000, -21200, -2500, 60, 60, 1 },
              { -3000, -21200, -2500, 60, 60, 1 },
              { -9000, -21200, -2500, 60, 60, 1 },
              { -15000, -21200, -2500, 60, 60, 1 },
              { 3000, -15200, -2500, 60, 60, 1 },
              { -3000, -15200, -2500, 60, 60, 1 },
              { -9000, -15200, -2500, 60, 60, 1 },
              { -15000, -15200, -2500, 60, 60, 1 },
              { -9000, -9200, -2500, 60, 60, 1 },
              { -15000, -9200, -2500, 60, 60, 1 },
              { -9000, -3200, -2500, 60, 60, 1 },
              { -15000, -3200, -2500, 60, 60, 1 },
              { -9000, 2800, -2500, 60, 60, 1 },
              { -15000, 2800, -2500, 60, 60, 1 },
              { 3000, 8800, -2500, 60, 60, 1 },
              { -3000, 8800, -2500, 60, 60, 1 },
              { -9000, 8800, -2500, 60, 60, 1 },
              { -15000, 8800, -2500, 60, 60, 1 },
              { 3000, 14800, -2500, 60, 60, 1 },
              { -3000, 14800, -2500, 60, 60, 1 },
              { -9000, 14800, -2500, 60, 60, 1 },
              { -15000, 14800, -2500, 60, 60, 1 } };
        set.AddTiles("SM_Cmn_Plane_PivotEdge", "SM_Cmn_Plane_PivotEdge", "MI_Chusei_Lucretia_FarGroundA_Opt",
            { -3000, -9200, -2500, 60, 60, 1 },
            extraSM_Cmn_Plane_PivotEdge);
        set.AddTiles("SM_Cmn_Plane_PivotEdge6", "SM_Cmn_Plane_PivotEdge", "MI_Chusei_Lucretia_FarGroundA_Opt",
            { 3000, 2800, -2500, 60, 60, 1 },
            { { -9000, 20800, -2500, 60, 60, 1 },
              { -15000, 20800, -2500, 60, 60, 1 },
              { -9000, -27200, -2500, 60, 60, 1 },
              { -15000, -27200, -2500, 60, 60, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_MtC16 =
            { { -8100, 11400, -2680, 19, 23, 24 },
              { -9500, 14300, -2700, 24, 24, 34 },
              { -10800, 17000, -2740, 20, 19, 28 },
              { -6100, -10200, -2630, 19, 18, 24 },
              { -8500, -13400, -2650, 22, 24, 30 },
              { -11400, -16000, -2700, 28, 24, 26 } };
        set.AddTiles("SM_MtC16", "SM_Cmn_MtB_Opt", "MI_Chusei_Lucretia_FarMtASnow_Opt",
            { -8169.934f, 2043, -2620, 14.75f, 14.75f, 16 },
            extraSM_MtC16);
        return "Final chapter castle roof";
    }
    if (Named(level, "08Last_020LucretiaForestLast00_Battle_Env"))
    {
        set.AddTiles("SM_PlaneHrCl155", "SM_PlaneHrCl", "MI_Chusei_Lucretia_FloorGrass_A_Opt",
            { -3250.967f, -400, -2080, 95, 50, 50 },
            { { -2400, 0, -2090, 420, 250, 50 } });
        return "Final chapter forest";
    }
    if (Named(level, "08Last_810DungeonPrimal00_Battle_Env"))
    {
        set.AddTiles("SM_Cmn_Plane_PivotEdge268", "SM_Cmn_Plane_PivotEdge", "MI_Last_D01_Ground_NE",
            { -400, -2300, -600, 22, 20, 1 },
            { { 3200, -16200, -640, 165, 324, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA2719 =
            { { 750, -1800, -675, 10, 18, 10 },
              { -230, -1930, -675, 12, 14, 13 },
              { 1350, -2200, -675, 12, 16, 9 },
              { -2240, -2420, -675, 20, 15, 18 },
              { 0, 1740, -675, 11, 16, 12 },
              { 970, 1580, -675, 9, 15, 11 },
              { -1380, 1850, -675, 18, 25, 15 } };
        set.AddTiles("SM_Genshi_Wild_CliffA2719", "SM_DaemonPeak_CaveA_WallSmA", "MI_Last_D01_CliffA",
            { -1154.931f, -1783.27f, -605.765f, 5.5f, 11, 10.5f },
            extraSM_Genshi_Wild_CliffA2719);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA2718 =
            { { 750, -2290, -690, 12, 19, 13 },
              { -680, -2180, -690, 13, 20, 16 },
              { -2250, 2280, -690, 21, 22, 18 },
              { 1010, 2200, -690, 18, 21, 14 },
              { -250, 2370, -690, 13, 22, 17 },
              { 380, -1855, 880, 9.7f, 18, 4.3f },
              { 1020, -1750, 910, 10, 15, 3.6f },
              { -430, -1480, 875, 9, 12, 4.4f },
              { -110, 1750, 900, 10, 17, 3.7f },
              { 910, 1410, 907, 8, 15, 3.1f },
              { 1560, -1920, 930, 11, 16, 3.55f },
              { 780, -1200, 945, 7, 17, 4.8f },
              { 1280, -1420, 922, 7.5f, 16, 5 },
              { 1520, -2030, 936, 7.8f, 16.5f, 4.8f },
              { 110, 1180, 932, 7, 15, 4.5f },
              { 520, 1730, 931, 10, 18, 4.7f },
              { 980, 2270, 958, 9, 17, 4.92f },
              { 448, 593, 1084, 6.7f, 14.5f, 4.4f },
              { 670, 95, 1130, 7.2f, 15.5f, 4.5f },
              { 510, -389, 1105, 7.3f, 14.6f, 4.8f },
              { 725, -855, 1095, 6.5f, 13, 4.5f } };
        set.AddTiles("SM_Genshi_Wild_CliffA2718", "SM_DaemonPeak_CaveA_WallSmA", "MI_Last_D01_CliffA",
            { -1874.931f, -1783.27f, -645.765f, 3.25f, 11, 12 },
            extraSM_Genshi_Wild_CliffA2718);
        return "Final chapter primal cavern";
    }
    if (Named(level, "08Last_830DungeonSkill00_Battle_Env"))
    {
        set.AddTiles("SM_Cmn_Plane_PivotEdge268", "SM_Cmn_Plane_PivotEdge", "MI_Last_D03_Ground_NE",
            { -400, -2300, -600, 22, 20, 1 },
            { { 3200, -16200, -640, 165, 324, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA2719 =
            { { 750, -1800, -675, 10, 18, 10 },
              { -230, -1930, -675, 12, 14, 13 },
              { 1350, -2200, -675, 12, 16, 9 },
              { -2240, -2420, -675, 20, 15, 18 },
              { 0, 1740, -675, 11, 16, 12 },
              { 970, 1580, -675, 9, 15, 11 },
              { -1380, 1850, -675, 18, 25, 15 } };
        set.AddTiles("SM_Genshi_Wild_CliffA2719", "SM_DaemonPeak_CaveA_WallSmA", "MI_Last_D03_CliffA",
            { -1154.931f, -1783.27f, -605.765f, 5.5f, 11, 10.5f },
            extraSM_Genshi_Wild_CliffA2719);
        static constexpr std::initializer_list<Shape> extraSM_Genshi_Wild_CliffA2718 =
            { { 750, -2290, -690, 12, 19, 13 },
              { -680, -2180, -690, 13, 20, 16 },
              { -2250, 2280, -690, 21, 22, 18 },
              { 1010, 2200, -690, 18, 21, 14 },
              { -250, 2370, -690, 13, 22, 17 },
              { 380, -1855, 880, 9.7f, 18, 4.3f },
              { 1020, -1750, 910, 10, 15, 3.6f },
              { -430, -1480, 875, 9, 12, 4.4f },
              { -110, 1750, 900, 10, 17, 3.7f },
              { 910, 1410, 907, 8, 15, 3.1f },
              { 1560, -1920, 930, 11, 16, 3.55f },
              { 780, -1200, 945, 7, 17, 4.8f },
              { 1280, -1420, 922, 7.5f, 16, 5 },
              { 1520, -2030, 936, 7.8f, 16.5f, 4.8f },
              { 110, 1180, 932, 7, 15, 4.5f },
              { 520, 1730, 931, 10, 18, 4.7f },
              { 980, 2270, 958, 9, 17, 4.92f },
              { 448, 593, 1084, 6.7f, 14.5f, 4.4f },
              { 670, 95, 1130, 7.2f, 15.5f, 4.5f },
              { 510, -389, 1105, 7.3f, 14.6f, 4.8f },
              { 725, -855, 1095, 6.5f, 13, 4.5f } };
        set.AddTiles("SM_Genshi_Wild_CliffA2718", "SM_DaemonPeak_CaveA_WallSmA", "MI_Last_D03_CliffA",
            { -1874.931f, -1783.27f, -645.765f, 3.25f, 11, 12 },
            extraSM_Genshi_Wild_CliffA2718);
        return "Final chapter skill cavern";
    }
    if (Named(level, "03Kunfu_040YunfaStreet00_Event_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_LucretiaForest_CliffA571 =
            { { -2000, -3100, -120, 4.5f, 4.5f, 4 },
              { -1590, -2920, -130, 4, 3.8f, 3.1f },
              { -1200, -2700, -120, 3.7f, 3, 2.1f },
              { -800, -2500, -120, 4, 3.2f, 1.7f },
              { -400, -2320, -135, 4.2f, 3, 1.6f },
              { -45, -2110, -150, 3.5f, 2.6f, 1.6f },
              { 275, -2000, -190, 3.5f, 3, 1.7f },
              { -2210, -3680, -250, 6.8f, 6.1f, 6.67f },
              { -1650, -3390, -280, 5.4f, 5.3f, 5.05f },
              { -1210, -3270, -300, 4.35f, 4.8f, 4.16f },
              { -910, -3090, -430, 3.86f, 4.42f, 3.97f },
              { -380, -3070, -450, 4.8f, 5.83f, 3.71f },
              { 360, -2990, -550, 6.2f, 5.47f, 3.81f },
              { 530, -2400, -700, 5.3f, 4.66f, 4.7f },
              { 1020, -2010, -840, 5.3f, 5.2f, 5.3f },
              { -1430, -4330, -535, 7.2f, 7.8f, 7.87f },
              { -2220, -5040, -400, 8.8f, 9.6f, 8.23f },
              { -840, -4050, -780, 8, 6.9f, 7.26f },
              { -1540, -5610, -830, 8.2f, 7.1f, 10.64f },
              { 1240, 1540, -500, 4, 3.3f, 4.85f },
              { 830, 1840, -540, 4.45f, 4.85f, 5.01f },
              { 475, 2130, -720, 5.7f, 5.4f, 5.8f },
              { 140, 2580, -920, 6.25f, 5.8f, 6.7f },
              { -340, 3130, -1140, 8.1f, 8.32f, 8.3f },
              { 810, 2830, -960, 5.48f, 5.87f, 7.1f },
              { 1330, 2430, -860, 5.21f, 5.2f, 7.15f },
              { 1690, 1920, -805, 5.12f, 4.7f, 6.55f },
              { 1740, 2570, -1040, 6.5f, 6.6f, 7.7f },
              { 1060, 3440, -1380, 7.4f, 8.1f, 10.3f },
              { 200, 4200, -1700, 8.52f, 9.35f, 12.5f },
              { -840, 4920, -1800, 9.5f, 8.8f, 12.8f },
              { 562, 2105, -433, 4.39f, 4.15f, 5.12f },
              { 255, 2565, -486, 4.97f, 5.22f, 6.03f },
              { 42, 2940, -610, 5.35f, 4.36f, 7.29f },
              { -345, 3350, -753, 6.01f, 6.53f, 7.9f },
              { -725, 3840, -700, 6.31f, 7.19f, 7.78f },
              { -2270, -4330, -410, 6.9f, 7, 9.3f },
              { -2790, -5260, -506, 7.83f, 8.29f, 12.15f },
              { -2960, -6230, -630, 8.7f, 8.11f, 13.38f },
              { -2410, -6600, -770, 9.3f, 7.52f, 11.35f } };
        set.AddTiles("SM_LucretiaForest_CliffA571", "SM_LucretiaForest_CliffA", "MI_Kunfu_WongTown_CliffA",
            { 477.577f, -1547.851f, -100, 3, 3, 1.5f },
            extraSM_LucretiaForest_CliffA571);
        set.AddTiles("SM_PlaneHrCl2235", "SM_PlaneHrCl", "MI_Kunfu_WongTown_GroundGrassA_Opt",
            { -800, -2500, 0.2f, 1, 1, 1 },
            { { -2330, -3380, -5, 20, 20, 1 },
              { -830, -3060, -5, 24, 10, 1 },
              { 320, -2920, -5, 26.8f, 13, 1 } });
        set.AddTiles("SM_PlaneHrCl2201", "SM_Cmn_Plane_PivotEdge", "MI_Kunfu_WongTown_GroundStoneA02_Opt",
            { -4600, 1300, 100, 26, 14, 1 },
            { { -1700, 6950, 93, 57, 85, 1 },
              { -1480, -1300, 95, 57, 98, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_Kunfu_YunfaStreet_HouseCa4 =
            { { -1630, 1380, 93, -1.24f, 1.22f, 1.11f },
              { -2410, 1480, 93, -1.24f, 1.26f, 0.97f },
              { -3200, 1310, 93, -1.05f, 1.1f, 0.87f },
              { -3900, 1550, 93, -1.32f, 1.35f, 1.2f },
              { -4780, 1490, 93, -1.14f, 1.2f, 1.11f },
              { -5650, 1540, 93, -1.27f, 1.05f, 0.97f },
              { -6470, 1580, 93, -1.25f, 1.12f, 1.09f },
              { -2160, 2250, 93, -1.32f, 1.2f, 1 },
              { -3150, 2290, 93, -1.2f, 1.23f, 1.1f },
              { -4220, 2180, 93, -1.3f, 1.2f, 0.86f },
              { -5220, 2420, 93, -1.3f, 1.2f, 1.12f } };
        set.AddTiles("SM_Kunfu_YunfaStreet_HouseCa4", "SM_Kunfu_YunfaStreet_HouseCa", "MI_Kunfu_YunfaStreet_WoodBar_Opt",
            { -5395, 765, 50, -1, 1, 1 },
            extraSM_Kunfu_YunfaStreet_HouseCa4, true, 6);
        static constexpr std::initializer_list<Shape> extraSM_Kunfu_YunfaStreet_HouseCa3 =
            { { -2850, -1950, 95, -1.12f, 1.15f, 0.97f },
              { -3780, -1690, 95, -1.28f, 1.17f, 1.03f },
              { -4460, -1420, 95, -1.15f, 1.13f, 1.15f },
              { -5130, -1650, 95, -1.23f, 1.12f, 0.95f },
              { -5860, -1460, 95, -1.28f, 1.19f, 1.21f },
              { -6820, -1850, 95, -1.28f, 1.14f, 0.88f },
              { -3760, -2620, 95, -1.3f, 1.2f, 1.17f },
              { -4600, -2390, 95, -1.32f, 1.23f, 0.98f },
              { -2040, -1700, 95, -1.22f, 1.26f, 0.89f } };
        set.AddTiles("SM_Kunfu_YunfaStreet_HouseCa3", "SM_Kunfu_YunfaStreet_HouseCa", "MI_Kunfu_YunfaStreet_WoodBar_Opt",
            { -5250, -955, 100, -1, 1, 1 },
            extraSM_Kunfu_YunfaStreet_HouseCa3, true, 6);
        return "Imperial China opening";
    }
    if (Named(level, "06Mirai_010Park00_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_PlaneHrCl38 =
            { { -1800, -5610, -2, 106, 90, 16 },
              { 0, -2950, -1, 7, 37, 16 },
              { -5720, 7780, -1.4f, 72, 85, 16 },
              { -12350, 0, -6, 181, 442, 16 },
              { -1800, -14500, -4, 145, 123, 16 },
              { 2200, -4000, -6, 32, 100, 16 } };
        set.AddTiles("SM_PlaneHrCl38", "SM_PlaneHrCl", "MI_Mirai_Park_GroundGrassEdgeMaskAa_Grass_Opt",
            { 1100, -500, 0, 16, 16, 16 },
            extraSM_PlaneHrCl38);
        set.AddTiles("SM_PlaneHrCl3x3a26", "SM_PlaneHrCl3x3a", "MI_Mirai_Park_Ground_noiseB_Opt",
            { 150, -950, -0.1f, 1, 1, 1 },
            { { 0, -3650, -0.35f, 2, 17, 1 } });
        set.AddTiles("Plane357", "Plane", "MI_Mirai_Park_Lake_B",
            { 0, 3350, -10, 50, 25, 1 },
            { { 0, 5850, -10, 50, 25, 1 },
              { 0, 8350, -10, 50, 25, 1 },
              { 0, 10850, -10, 50, 25, 1 } });
        set.AddTiles("SM_PlaneHrCl439", "SM_PlaneHrCl3x3a", "MI_Mirai_Park_LakeBottom_Opt",
            { -1800, 4600, -100, 2, 2, 1 },
            { { 0, 8330, -100, 18, 22.86f, 1 } });
        static constexpr std::initializer_list<Shape> extraSM_LucretiaForest_CliffA342 =
            { { -2360, 4590, -15, 3.3f, 3.2f, 0.74f },
              { -2640, 5200, -10, 3.9f, 4.2f, 1.12f },
              { -2870, 5850, -18, 4.2f, 4.2f, 1.55f },
              { -3300, 4880, -7, 3.8f, 3.8f, 1.3f },
              { -2290, 5100, -30, 3.65f, 3.42f, 0.68f },
              { -2600, 6530, -30, 3.3f, 3.5f, 1.3f },
              { -2694, 7100, -30, 3.3f, 3.5f, 1.3f },
              { -2788, 7670, -30, 3.3f, 3.5f, 1.3f },
              { -2600, 8240, -30, 3.3f, 3.5f, 1.3f },
              { -2694, 8810, -30, 3.3f, 3.5f, 1.3f },
              { -2788, 9380, -30, 3.3f, 3.5f, 1.3f },
              { -2600, 9950, -30, 3.3f, 3.5f, 1.3f },
              { -2694, 10520, -30, 3.3f, 3.5f, 1.3f } };
        set.AddTiles("SM_LucretiaForest_CliffA342", "SM_Cmn_CliffA_Opt", "MI_Mirai_Park_CliffA_Opt",
            { -2512.74f, 3997.36f, 0, 2.5f, 2.5f, 0.75f },
            extraSM_LucretiaForest_CliffA342);
        static constexpr std::initializer_list<Shape> extraSM_Chusei_LucretiaForest_TreeB88 =
            { { -960, -1170, -2, 1.25f, 1.25f, 1.07f },
              { -705, -1400, -2, 1, 1, 0.95f },
              { -1140, -1610, -2, 1.2f, 1.2f, 1.25f },
              { -790, -1850, -2, 1.12f, 1.12f, 1.1f },
              { -1400, -2210, -2, 1.22f, 1.22f, 1.03f },
              { -850, -2510, -2, 1.2f, 1.2f, 1.25f },
              { -2820, 4470, 64, 1, 1, 1 },
              { -2920, 4840, 85, 1.32f, 1.32f, 1.35f },
              { -2870, 5370, 97, 1.15f, 1.15f, 1.05f },
              { -1200, -2870, -2, 1.25f, 1.25f, 1.1f },
              { -1120, -3250, -2, 1.35f, 1.35f, 1.26f },
              { -835, -3630, -2, 1.25f, 1.25f, 1.16f },
              { -1530, -3950, -2, 1.4f, 1.4f, 1.22f },
              { -1530, -4350, -2, 1.35f, 1.35f, 1.22f },
              { -1230, -4830, -2, 1.23f, 1.23f, 1.05f },
              { -3140, -2400, -2, 1.65f, 1.65f, 1.5f },
              { -3280, -2920, -2, 1.85f, 1.85f, 1.72f },
              { -3240, -3570, -2, 1.75f, 1.75f, 1.61f },
              { -3400, -4240, -2, 1.59f, 1.59f, 1.57f },
              { -2950, -4750, -2, 1.8f, 1.8f, 1.65f },
              { -2810, 5990, 111, 1.5f, 1.5f, 1.3f },
              { -3570, 6360, -1, 1.9f, 1.9f, 1.8f },
              { 1150, -3019, -2, 1.05f, 1.05f, 1.05f },
              { 993, -3422, -2, 1.18f, 1.18f, 1.18f },
              { 1380, -3825, -2, 1.31f, 1.31f, 1.31f },
              { 1150, -4228, -2, 1.05f, 1.05f, 1.05f },
              { 993, -4631, -2, 1.18f, 1.18f, 1.18f },
              { 1380, -5034, -2, 1.31f, 1.31f, 1.31f },
              { 1150, -5437, -2, 1.05f, 1.05f, 1.05f },
              { -1040, -5450, -2, 1.32f, 1.24f, 1.26f },
              { -2400, -5610, -5, 1.81f, 1.7f, 1.67f },
              { -900, -5935, -2, 1.32f, 1.24f, 1.26f },
              { -2620, -6095, -5, 1.81f, 1.7f, 1.67f },
              { -760, -6420, -2, 1.32f, 1.24f, 1.26f },
              { -2400, -6580, -5, 1.81f, 1.7f, 1.67f },
              { -1040, -6905, -2, 1.32f, 1.24f, 1.26f },
              { -2620, -7065, -5, 1.81f, 1.7f, 1.67f },
              { -900, -7390, -2, 1.32f, 1.24f, 1.26f },
              { -2400, -7550, -5, 1.81f, 1.7f, 1.67f },
              { -760, -7875, -2, 1.32f, 1.24f, 1.26f },
              { -2620, -8035, -5, 1.81f, 1.7f, 1.67f },
              { -1040, -8360, -2, 1.32f, 1.24f, 1.26f },
              { -2400, -8520, -5, 1.81f, 1.7f, 1.67f },
              { -900, -8845, -2, 1.32f, 1.24f, 1.26f },
              { -2620, -9005, -5, 1.81f, 1.7f, 1.67f },
              { -2830, 6530, 99, 1.3f, 1.3f, 1.3f },
              { -2905, 7100, 99, 1.45f, 1.45f, 1.45f },
              { -2980, 7670, 99, 1.6f, 1.6f, 1.6f },
              { -2830, 8240, 99, 1.3f, 1.3f, 1.3f },
              { -2905, 8810, 99, 1.45f, 1.45f, 1.45f },
              { -2980, 9380, 99, 1.6f, 1.6f, 1.6f },
              { -2830, 9950, 99, 1.3f, 1.3f, 1.3f },
              { -2905, 10520, 99, 1.45f, 1.45f, 1.45f } };
        set.AddTiles("SM_Chusei_LucretiaForest_TreeB88", "SM_Mirai_Park_TreeA_Opt2", "MI_Mirai_Park_LeafA_Opt_NoDither",
            { -898.206f, -678.076f, 0, 1, 1, 1 },
            extraSM_Chusei_LucretiaForest_TreeB88, true, 2);
        static constexpr std::initializer_list<Shape> extraSM_TR_TreeLeafGpA156 =
            { { -660, -1070, 43, 1.25f, 1.25f, 1.25f },
              { -535, -1480, 60, 1.45f, 1.45f, 1.45f },
              { -760, -1850, 35, 1.1f, 1.1f, 1.1f },
              { -440, -2080, 45, 1.35f, 1.35f, 1.35f },
              { 887, -3372, 43, 1.33f, 1.33f, 1.33f },
              { 954, -3775, 43, 1.33f, 1.33f, 1.33f },
              { 820, -4178, 43, 1.33f, 1.33f, 1.33f },
              { 887, -4581, 43, 1.33f, 1.33f, 1.33f },
              { 954, -4984, 43, 1.33f, 1.33f, 1.33f },
              { 820, -5387, 43, 1.33f, 1.33f, 1.33f },
              { -1580, -5450, 55, 1.6f, 1.6f, 1.6f },
              { -1450, -5935, 55, 1.6f, 1.6f, 1.6f },
              { -1580, -6420, 55, 1.6f, 1.6f, 1.6f },
              { -1450, -6905, 55, 1.6f, 1.6f, 1.6f },
              { -1580, -7390, 55, 1.6f, 1.6f, 1.6f },
              { -1450, -7875, 55, 1.6f, 1.6f, 1.6f },
              { -1580, -8360, 55, 1.6f, 1.6f, 1.6f },
              { -1450, -8845, 55, 1.6f, 1.6f, 1.6f } };
        set.AddTiles("SM_TR_TreeLeafGpA156", "SM_TR_TreeLeafGpA_Opt", "MI_Mirai_Park_TreeLeafLowA_Opt_NoDither",
            { -2611.91f, -812.014f, 60, 1.247f, 1.247f, 1.247f },
            extraSM_TR_TreeLeafGpA156);
        static constexpr std::initializer_list<Shape> extraSM_Mirai_ChibikkoHouse_OT_PlantA26 =
            { { -302, -935, -10, 0.78f, 0.78f, 0.78f },
              { -298, -1130, -10, 0.73f, 0.73f, 0.73f },
              { 340, -1010, -10, 0.8f, 0.8f, 0.8f },
              { 352, -1210, -10, 0.84f, 0.84f, 0.84f },
              { 358, -1410, -10, 0.77f, 0.77f, 0.77f },
              { 345, -827, -10, 0.78f, 0.78f, 0.78f },
              { 357, -1700, -11, 0.77f, 0.77f, 0.77f },
              { -365, -1740, -11, 0.81f, 0.81f, 0.81f },
              { 357, -2103, -11, 0.83f, 0.83f, 0.83f },
              { -365, -2143, -11, 0.86f, 0.86f, 0.86f },
              { 357, -2506, -11, 0.89f, 0.89f, 0.89f },
              { -365, -2546, -11, 0.91f, 0.91f, 0.91f },
              { 357, -2909, -11, 0.77f, 0.77f, 0.77f },
              { -365, -2949, -11, 0.81f, 0.81f, 0.81f },
              { 357, -3312, -11, 0.83f, 0.83f, 0.83f },
              { -365, -3352, -11, 0.86f, 0.86f, 0.86f },
              { 357, -3715, -11, 0.89f, 0.89f, 0.89f },
              { -365, -3755, -11, 0.91f, 0.91f, 0.91f },
              { 357, -4118, -11, 0.77f, 0.77f, 0.77f },
              { -365, -4158, -11, 0.81f, 0.81f, 0.81f },
              { 357, -4521, -11, 0.83f, 0.83f, 0.83f },
              { -365, -4561, -11, 0.86f, 0.86f, 0.86f },
              { 357, -4924, -11, 0.89f, 0.89f, 0.89f },
              { -365, -4964, -11, 0.91f, 0.91f, 0.91f },
              { 357, -5327, -11, 0.77f, 0.77f, 0.77f },
              { -365, -5367, -11, 0.81f, 0.81f, 0.81f } };
        set.AddTiles("SM_Mirai_ChibikkoHouse_OT_PlantA26", "SM_Mirai_ChibikkoHouse_OT_PlantA_Opt", "MI_Mirai_Park_PlantA_Opt_NoDither",
            { -300.615f, -750.319f, -10.616f, 0.85f, 0.85f, 0.85f },
            extraSM_Mirai_ChibikkoHouse_OT_PlantA26);
        static constexpr std::initializer_list<Shape> extraSM_Chusei_LucretiaForest_GrassCGpA99 =
            { { 435, -1700, -7, 1.14f, 1.14f, 1.14f },
              { 510, -1825, -7, 1.46f, 1.46f, 1.46f },
              { 510, -2103, -7, 1.14f, 1.14f, 1.14f },
              { 585, -2228, -7, 1.46f, 1.46f, 1.46f },
              { 585, -2506, -7, 1.14f, 1.14f, 1.14f },
              { 660, -2631, -7, 1.46f, 1.46f, 1.46f },
              { 435, -2909, -7, 1.14f, 1.14f, 1.14f },
              { 510, -3034, -7, 1.46f, 1.46f, 1.46f },
              { 510, -3312, -7, 1.14f, 1.14f, 1.14f },
              { 585, -3437, -7, 1.46f, 1.46f, 1.46f },
              { 585, -3715, -7, 1.14f, 1.14f, 1.14f },
              { 660, -3840, -7, 1.46f, 1.46f, 1.46f },
              { 435, -4118, -7, 1.14f, 1.14f, 1.14f },
              { 510, -4243, -7, 1.46f, 1.46f, 1.46f },
              { 510, -4521, -7, 1.14f, 1.14f, 1.14f },
              { 585, -4646, -7, 1.46f, 1.46f, 1.46f },
              { 585, -4924, -7, 1.14f, 1.14f, 1.14f },
              { 660, -5049, -7, 1.46f, 1.46f, 1.46f },
              { 435, -5327, -7, 1.14f, 1.14f, 1.14f },
              { 510, -5452, -7, 1.46f, 1.46f, 1.46f } };
        set.AddTiles("SM_Chusei_LucretiaForest_GrassCGpA99", "SM_Cmn_GrassCGpA_Opt", "MI_Mirai_Park_GrassA_Opt",
            { -1079, 483, -7, 1, 1, 1 },
            extraSM_Chusei_LucretiaForest_GrassCGpA99);
        return "Public Park";
    }
    if (Named(level, "03Kunfu_000MountTaishi01_Event_Env") || Named(level, "03Kunfu_000MountTaishi01_Env"))
    {
        static constexpr std::initializer_list<Shape> extraSM_DaemonPeak_CaveA_WallMdA594 =
            { { -2800, -3650, -660, 5, 5, 23 },
              { -2430, -3260, -590, 4.4f, 4.4f, 18.4f },
              { -2080, -2860, -650, 3.2f, 3.5f, 16.2f },
              { -1910, -2560, -630, 2.8f, 2.8f, 13.8f },
              { -1570, -2210, -690, 2.65f, 2.8f, 10.53f },
              { -1440, -2500, -890, 3.15f, 3.2f, 10.4f },
              { -1170, -2070, -840, 3.15f, 3.3f, 10.26f },
              { -925, -1940, -890, 3.25f, 3.1f, 9.72f },
              { -860, -2210, -980, 3.02f, 3.25f, 9 },
              { -640, -1720, -920, 2.8f, 2.8f, 9.35f },
              { -510, -1920, -1160, 2.9f, 2.8f, 9.6f },
              { -365, -1570, -1180, 3.1f, 3.1f, 10.85f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA594", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffA",
            { -2057.948f, -1373.757f, 960, 1.75f, 1.75f, 6.5f },
            extraSM_DaemonPeak_CaveA_WallMdA594);
        static constexpr std::initializer_list<Shape> extraSM_DaemonPeak_CaveA_WallMdA644 =
            { { -1440, -1380, -1280, 4.5f, 4.5f, 13.6f },
              { -1050, -1210, -1210, 4.3f, 4.3f, 12.48f },
              { -630, -1060, -1320, 4.4f, 4.4f, 13.26f },
              { -280, -1030, -1390, 3.8f, 3.8f, 13.8f },
              { 80, -960, -1420, 3.5f, 3.5f, 12.8f },
              { -1090, -1680, -1470, 3.9f, 3.7f, 14.2f },
              { -220, -1290, -1550, 3.6f, 3.4f, 14.8f },
              { 180, -1180, -1570, 3.5f, 3.5f, 14.1f },
              { -1970, -3630, -1750, 5.5f, 5.5f, 22 },
              { -1610, -3220, -1650, 4.7f, 4.8f, 19.8f },
              { -1220, -2960, -1580, 4.3f, 3.8f, 17.5f },
              { -940, -2650, -1690, 3.7f, 3.9f, 17.8f },
              { -710, -2390, -1620, 3.6f, 3.55f, 16.3f },
              { -455, -2020, -1520, 3.35f, 3.3f, 14.7f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA644", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffA",
            { -1778.802f, -1856.936f, -665, 1.75f, 1.75f, 5.25f },
            extraSM_DaemonPeak_CaveA_WallMdA644);
        // The field camera can pull back much farther than the opening shot.
        if (Named(level, "03Kunfu_000MountTaishi01_Event_Env")) return "Mount Taishi hut";
        static constexpr std::initializer_list<Shape> fieldSM_DaemonPeak_CaveA_WallMdA594 =
            { { -3510, -6140, -3110, 9.2f, 9.1f, 39 },
              { -3290, -5230, -3000, 7.7f, 7.8f, 43 },
              { -2880, -4450, -2720, 6, 6.2f, 39 },
              { -2290, -4080, -2640, 5.7f, 5.8f, 37.25f },
              { -1730, -4300, -2425, 5.2f, 5.6f, 31.2f },
              { -2100, -5440, -2870, 7, 6.9f, 31.92f },
              { -1360, -4900, -2715, 4.6f, 5.2f, 29.2f },
              { -1000, -4270, -2325, 4.75f, 4.85f, 27 },
              { -1350, -3870, -2385, 4.55f, 4.8f, 28.4f },
              { -820, -3650, -2225, 4.4f, 4.5f, 25.1f },
              { -450, -3220, -1905, 4.1f, 4.2f, 20 },
              { -700, -2980, -2265, 4.55f, 4.45f, 24.85f },
              { -190, -2690, -1905, 4.25f, 4.3f, 18.8f },
              { 120, -2420, -1975, 3.7f, 3.8f, 18.7f },
              { 500, -2230, -1965, 3.3f, 3.1f, 17.22f },
              { 570, -1870, -1985, 3.65f, 3.6f, 16.35f },
              { 950, -1620, -1925, 3.3f, 3.5f, 15.35f },
              { -555, -1620, -487, 1.401f, 1.401f, 8.126f },
              { -650, -2070, -330, 1.203f, 1.203f, 7.097f },
              { -595, -2510, -367, 1.408f, 1.258f, 8.115f },
              { -770, -3000, -287, 1.617f, 1.555f, 9.144f },
              { -1060, -4080, -173, 2.059f, 1.98f, 8.367f },
              { -660, -4690, -425, 2.048f, 2.017f, 9.221f },
              { 520, -2940, -653, 1.833f, 1.683f, 6.713f },
              { 965, -2680, -751, 1.91f, 1.734f, 7.063f },
              { 1060, -1980, -865, 1.309f, 1.309f, 7.042f },
              { -320, -1770, -399, 1.001f, 0.924f, 6.056f },
              { -220, -2100, -362, 1.532f, 1.466f, 5.005f },
              { -290, -3000, -367, 1.255f, 1.201f, 6.735f },
              { 65, -3490, -505, 1.598f, 1.448f, 6.658f },
              { 560, -2140, -611, 1.14f, 1.032f, 4.523f },
              { 720, -1650, -753, 1.156f, 1.109f, 5.869f },
              { 1040, -1230, -794, 1.619f, 1.487f, 5.596f },
              { -1230, 5350, -2750, 7.8f, 8.4f, 34.8f },
              { -760, 4720, -2820, 8.87f, 8.1f, 33 },
              { -1760, 6660, -3110, 11.1f, 9.7f, 39.6f },
              { -2330, 7810, -3180, 11.8f, 10.8f, 44 },
              { -2640, -6550, -3160, 10.6f, 10.4f, 46.2f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA594", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffA",
            { -2057.948f, -1373.757f, 960, 1.75f, 1.75f, 6.5f },
            fieldSM_DaemonPeak_CaveA_WallMdA594);
        static constexpr std::initializer_list<Shape> fieldSM_DaemonPeak_CaveA_WallMdA644 =
            { { 440, -1350, -1950, 4, 4, 17.45f },
              { 170, -1790, -2025, 4, 4, 18.4f },
              { 840, -840, -1660, 4.55f, 4.5f, 14.1f },
              { 1080, -420, -1450, 3.9f, 3.95f, 12 },
              { -1380, 1580, -1910, 5.7f, 5.5f, 17.9f },
              { -1210, 2360, -2160, 6.3f, 6.3f, 19.2f },
              { -1350, 3200, -2260, 5.95f, 5.85f, 21.85f },
              { -1550, 3980, -2360, 6.45f, 6.2f, 28.6f },
              { -1850, 4570, -2650, 6.2f, 6.1f, 33.4f },
              { -2200, 4980, -2780, 6.38f, 6.5f, 38.4f },
              { -2450, 5810, -2820, 7.3f, 7.15f, 41.45f },
              { -2910, 6780, -2990, 7.5f, 7.9f, 40.1f },
              { -3180, 7930, -3250, 8.85f, 8.45f, 38.65f },
              { -2050, 4090, -1890, 6.5f, 6.55f, 38.6f },
              { -2270, 3550, -1920, 5.85f, 5.9f, 40.5f },
              { -1260, 3680, -2260, 5.6f, 5.3f, 23.43f },
              { -940, 3480, -2150, 5.2f, 5.3f, 21.3f },
              { -520, 3140, -1960, 5.7f, 5.7f, 18.5f },
              { -610, 2560, -1870, 5.25f, 5.2f, 16.12f },
              { -280, 2130, -1630, 4.6f, 4.6f, 13.8f },
              { 230, 1760, -1650, 4.1f, 4.05f, 13.65f },
              { 410, 1450, -1460, 3.9f, 3.75f, 12.32f },
              { 180, -1680, -592, 1.87f, 1.72f, 5.64f },
              { 125, -2000, -479, 1.4f, 1.36f, 4.819f },
              { 161, -2330, -605, 1.51f, 1.35f, 5.147f },
              { 76, -2650, -448, 1.62f, 1.53f, 5.366f },
              { 220, -3050, -489, 1.89f, 1.69f, 5.585f },
              { 408, -3280, -471, 1.83f, 1.73f, 5.968f },
              { 950, -2440, -681, 1.46f, 1.44f, 5.585f },
              { 940, -1760, -726, 1.42f, 1.33f, 5.476f },
              { -460, -1440, -536, 1.372f, 1.372f, 6.79f },
              { -537, -1890, -351, 1.32f, 1.32f, 6.812f },
              { -782, -2650, -295, 1.73f, 1.636f, 7.611f },
              { -530, -3330, -366, 1.874f, 1.874f, 6.976f },
              { -870, -3870, -159, 1.578f, 1.578f, 10.36f },
              { -570, -4250, -373, 2.284f, 2.228f, 9.561f },
              { 725, -3120, -643, 1.401f, 1.286f, 6.56f },
              { 780, -1460, -908, 1.426f, 1.39f, 6.198f },
              { -378, -1970, -257, 0.968f, 0.862f, 4.852f },
              { -120, -2370, -489, 1.27f, 1.217f, 4.983f },
              { -478, -2780, -235, 1.748f, 1.56f, 5.475f },
              { -215, -3860, -360, 1.74f, 1.555f, 8.487f },
              { 430, -2470, -544, 1.401f, 1.325f, 5.782f },
              { 705, -1925, -667, 1.232f, 1.1f, 5.892f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA644", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffA",
            { -1778.802f, -1856.936f, -665, 1.75f, 1.75f, 5.25f },
            fieldSM_DaemonPeak_CaveA_WallMdA644);
        static constexpr std::initializer_list<Shape> fieldSM_DaemonPeak_CaveA_WallMdA645 =
            { { -518, -2350, -373, 0.927f, 0.917f, 5.673f },
              { -750, -3640, -274, 0.986f, 0.933f, 7.633f },
              { -915, -5090, -632, 1.219f, 1.139f, 9.856f },
              { 980, -2260, -760, 1.113f, 1.097f, 5.421f },
              { -450, -1541, -497, 0.701f, 0.652f, 7.775f },
              { -560, -2002, -340, 0.734f, 0.683f, 6.286f },
              { -653, -2553, -305, 0.94f, 0.874f, 7.075f },
              { -390, -3225, -376, 0.937f, 0.871f, 6.626f },
              { -906, -3964, -183, 0.94f, 0.874f, 7.556f },
              { -507, -4575, -435, 0.94f, 0.874f, 8.684f },
              { 830, -3041, -653, 0.701f, 0.652f, 6.209f },
              { 1158, -1906, -875, 0.798f, 0.742f, 6.231f },
              { -245, -1714, -409, 0.611f, 0.568f, 5.519f },
              { -106, -2014, -372, 0.766f, 0.712f, 4.654f },
              { -347, -2682, -245, 0.94f, 0.874f, 4.665f },
              { 184, -3400, -515, 0.94f, 0.874f, 6.122f },
              { 535, -2391, -554, 0.7f, 0.651f, 5.432f },
              { 797, -1856, -677, 0.752f, 0.699f, 5.081f },
              { 1161, -1139, -804, 0.94f, 0.874f, 5.06f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA645", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffAa",
            { -451.759f, -417.881f, 105, 2.75f, 2.75f, 2 },
            fieldSM_DaemonPeak_CaveA_WallMdA645);
        static constexpr std::initializer_list<Shape> fieldSM_DaemonPeak_CaveA_WallMdA97 =
            { { -354, -1580, -335, 0.62f, 0.578f, 4.819f },
              { -342, -2570, -417, 0.816f, 0.763f, 6.812f },
              { -173, -3280, -486, 0.965f, 0.912f, 5.355f },
              { -93, -4160, -440, 1.219f, 1.187f, 6.625f },
              { 893, -1510, -730, 0.779f, 0.705f, 5.388f },
              { 1220, -1190, -845, 0.822f, 0.8f, 4.501f },
              { -335, -1408, -546, 0.837f, 0.778f, 5.979f },
              { -417, -1859, -361, 0.805f, 0.749f, 6.275f },
              { -467, -2477, -377, 0.704f, 0.655f, 7.765f },
              { -623, -2962, -297, 0.94f, 0.874f, 8.334f },
              { -726, -3833, -169, 0.94f, 0.874f, 9.823f },
              { -362, -4197, -383, 0.94f, 0.874f, 9.21f },
              { 687, -2897, -663, 0.94f, 0.874f, 5.903f },
              { 1139, -2636, -761, 0.94f, 0.874f, 6.527f },
              { 910, -1427, -918, 0.713f, 0.663f, 5.848f },
              { -290, -1947, -267, 0.59f, 0.549f, 4.041f },
              { -4, -2340, -499, 0.775f, 0.721f, 4.446f },
              { -176, -2971, -377, 0.628f, 0.584f, 6.385f },
              { -56, -3819, -370, 0.94f, 0.874f, 7.677f },
              { 664, -2113, -621, 0.695f, 0.646f, 3.986f },
              { 825, -1623, -763, 0.578f, 0.538f, 5.519f } };
        set.AddTiles("SM_DaemonPeak_CaveA_WallMdA97", "SM_DaemonPeak_CaveA_WallMdA", "MI_Kunfu_MT_CliffAa",
            { -616.514f, 144.422f, 155, 1, 1, 1 },
            fieldSM_DaemonPeak_CaveA_WallMdA97);
        set.AddTiles("SM_DaemonPeak_CaveA_FloorMdA146", "SM_DaemonPeak_CaveA_FloorMdA", "MI_Kunfu_MT_CliffAa",
            { -396.904f, -21.09f, -10, 0.5f, 0.5f, 1.5f },
            { { -1170, -2940, -274, 0.461f, 0.424f, 4.162f },
              { -60, -2880, -680, 0.445f, 0.445f, 3.536f } });
        static constexpr std::initializer_list<Shape> fieldSM_DaemonPeak_CaveA_FloorMdA98 =
            { { -1030, -2050, -552, 0.696f, 0.63f, 4.375f },
              { -950, -2430, -407, 0.639f, 0.639f, 4.189f },
              { -960, -3500, -480, 0.902f, 0.808f, 5.111f },
              { -1620, -3900, -226, 0.755f, 0.724f, 5.276f },
              { -1330, -4550, -395, 1.065f, 0.994f, 6.098f },
              { -1370, -5260, -696, 1.175f, 1.109f, 6.363f },
              { -20, -2100, -750, 0.616f, 0.59f, 3.542f },
              { 540, -1710, -874, 0.611f, 0.611f, 3.68f },
              { 780, -2600, -855, 0.654f, 0.585f, 4.321f },
              { 360, -3600, -640, 0.968f, 0.968f, 3.738f } };
        set.AddTiles("SM_DaemonPeak_CaveA_FloorMdA98", "SM_DaemonPeak_CaveA_FloorMdA", "MI_Kunfu_MT_CliffA",
            { -1442.972f, -408.063f, -110, 0.5f, 0.5f, 3.5f },
            fieldSM_DaemonPeak_CaveA_FloorMdA98);
        return "Mount Taishi";
    }
    if (Named(level, "05Gendai_070NamCat00_Battle_Env"))
    {
        // Overlap the painted edge under the stairs. Keep the second plane just under the front paving.
        set.AddTiles("SM_PlaneHrCl3x3a57", "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Groundtile_Opt",
            { -650, 1050, -900, 10, 12, 1 },
            { { -950, 7350, -899.5f, 20, 36, 1 }, { 1300, -2700, -900.5f, 10, 32, 1 } });
        set.AddTiles("SM_PlaneHrCl3x3a60", "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Stage_Opt",
            { -2010, 2360, -800, 5, 3, 1 }, { { -2009.996f, 8210, -800, 5, 36, 1 } }, true);
        set.AddTiles("Plane125", "Plane", "MI_Gendai_NamCat_Brick_worldAlignAa_Opt",
            { -2760, 2370, -749, 1, 9, 1 }, { { -2760, 7760, -748.5f, 1, 108, 1 } }, true);
        set.AddTiles("SM_PlaneHrCl3x3a107", "SM_PlaneHrCl3x3a", "MI_Gendai_NamCat_Stairside_worldAlignAb_Opt",
            { -2711, 2370, -805.25f, .375f, 3, 1 }, { { -2710.996f, 8220, -805.25f, .375f, 36, 1 } });
        // Five steps across and six behind. Continue the original 40 degree slope.
        static constexpr std::initializer_list<Shape> fieldPlane131 =
            { { -4059.996f, 4946.297f, -449.783f, 20, 20, 1 }, { -4059.996f, 6946.297f, -449.783f, 20, 20, 1 },
              { -4059.996f, 8946.297f, -449.783f, 20, 20, 1 }, { -4059.996f, 10946.297f, -449.783f, 20, 20, 1 },
              { -4059.996f, 12946.297f, -449.783f, 20, 20, 1 },
              { -5592.085f, 4946.297f, 835.792f, 20, 20, 1 }, { -5592.085f, 2946.297f, 835.792f, 20, 20, 1 },
              { -5592.085f, 946.297f, 835.792f, 20, 20, 1 }, { -5592.085f, -1053.703f, 835.792f, 20, 20, 1 },
              { -5592.085f, -3053.703f, 835.792f, 20, 20, 1 }, { -5592.085f, -5053.703f, 835.792f, 20, 20, 1 } };
        set.AddTiles("Plane131", "Plane", "MI_Gendai_NamCat_StairRightAa_Opt",
            { -4060, 2946.3f, -449.8f, 20, 20, 1 },
            fieldPlane131);
        return "Namkiat arena";
    }
    return nullptr;
}
