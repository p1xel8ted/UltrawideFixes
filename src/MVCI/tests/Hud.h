#pragma once

static void CheckHud()
{
    namespace hud = Interpolation::Hud;
    using Interpolation::Position;
    BYTE first{}, second{};
    auto check = [](BYTE* root, float x, float yaw, float expectedX, float expectedYaw)
    {
        Position angles{0,yaw,0}, at = hud::Forward(angles,10);
        at.x += x;
        hud::Align(root,at,angles,10);
        assert(fabsf(angles.y-expectedYaw)<.0001f);
        Position expected = hud::Forward({0,expectedYaw,0},10);
        expected.x += expectedX;
        assert((at-expected).Within(.0001f));
    };
    hud::Reset();
    hud::Begin(true,true,.25f);
    check(&first,0,90,0,90);
    hud::Begin(true,true,.25f);
    check(&first,8,94,2,91);
    check(&first,8,94,2,91);
    hud::Begin(false,true,.75f);
    check(&first,8,94,6,93);
    alignas(16) Position shifted[2]={{11,0,0},{0,96,0}};
    assert(hud::ApplyView((BYTE*)shifted,shifted[0],shifted[1]));
    assert(fabsf(shifted[0].x-9)<.0001f && fabsf(shifted[1].y-95)<.0001f);
    shifted[0].x=300;
    hud::ApplyView((BYTE*)shifted,shifted[0],shifted[1]);
    assert(shifted[0].x==300);
    hud::Begin(true,true,.25f);
    check(&first,90,98,90,98);
    hud::Begin(true,true,.25f);
    check(&first,92,-170,92,-170);
    hud::Begin(true,true,.25f);
    check(&second,94,-168,94,-168);

    // Missing or invalid frames must never pull a later HUD backwards.
    hud::Begin(true,true,.25f);
    hud::Begin(true,true,.25f);
    check(&second,98,-166,98,-166);
    hud::Begin(true,true,.25f);
    Position at{3,4,5}, angles{};
    hud::Align(&second,at,angles,0);
    assert(!hud::enabled && !hud::origin.owner && at.x==3 && at.y==4 && at.z==5);
    hud::Begin(true,true,.25f);
    check(&first,5,90,5,90);
    hud::Begin(false,false,.5f);
    assert(!hud::ApplyView((BYTE*)shifted,shifted[0],shifted[1]));
    assert(!hud::enabled && !hud::origin.owner && !hud::facing.owner);
    hud::Reset();
    puts("Interpolation: HUD placement, rotation, repeated views, cuts, missing frames and reset passed");
}
