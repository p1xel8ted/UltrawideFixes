#pragma once

// Included inside Interpolation. UDuckHUDRootComponent puts the meters on
// a plane just in front of the view target, using its unblended location.
namespace Hud
{
static Target Place = { "set component location and rotation", "48 89 5C 24 ? 57 48 83 EC 50 48 83 B9 F0 00 00 00 00 41 0F B6 F9 48 8B D9 75 ? 41 8B 40 08" };
static Target Call = { "battle HUD placement", "89 44 24 ? F2 0F 11 45 ? 48 89 44 24 ? E8 ? ? ? ? 49 8B 06 49 8B CE FF 90 28 06 00 00" };
static void (*place)(BYTE*,const Position*,const Position*,bool,void*,int);
static Track origin, facing;
static Position eyeDelta, angleDelta;
static bool enabled, sample, observed;
static float phase;

static void Reset()
{
    origin = facing = {};
    eyeDelta = angleDelta = {};
    enabled = sample = observed = false;
}

static void Begin(bool advance, bool blend, float fraction)
{
    if (!blend || !observed) Reset();
    enabled = blend;
    observed = false;
    sample = advance;
    phase = fraction;
}

static Position Forward(Position angles, float distance)
{
    constexpr float rad = 0.01745329252f;
    float pitch = angles.x*rad, yaw = angles.y*rad;
    float horizontal = distance*cosf(pitch);
    return {horizontal*cosf(yaw),horizontal*sinf(yaw),distance*sinf(pitch)};
}

static void Align(BYTE* root, Position& at, Position& angles, float distance)
{
    if (!at.Within(10100.f) || !angles.Within(360.f) || !(distance>0 && distance<=100.f))
    {
        Reset();
        return;
    }
    // HUD tick can precede the first View query. Reconstruct its camera
    // origin so the same cut thresholds and clock phase apply to both.
    Position offset = Forward(angles,distance);
    Position eye = at-offset;
    if (!eye.Within(10000.f)) { Reset(); return; }
    if (!(eye-origin.current).Within(55.f) || !(angles-facing.current).Within(10.f))
        origin = facing = {};
    Position move = origin.Sample(root,eye,sample,phase);
    Position turn = facing.Sample(root,angles,sample,phase);
    eyeDelta=move;
    angleDelta=turn;
    observed = true;
    sample = false;
    angles = {angles.x+turn.x,angles.y+turn.y,angles.z+turn.z};
    at = {at.x+move.x,at.y+move.y,at.z+move.z};
    if (turn.Moving()) at = at - (offset-Forward(angles,distance));
}

static bool ApplyView(BYTE* view, Position at, Position angles)
{
    if (!enabled || !observed) return false;
    // During a switch the camera manager can add an offset after HUD
    // placement. Keep that offset and use the same movement for both.
    if ((at-origin.current).Within(55.f) && (angles-facing.current).Within(10.f))
    {
        eyeDelta.Add((float*)view);
        angleDelta.Add((float*)(view+12));
    }
    return true;
}

static void PlaceHook(BYTE* root, const Position* location, const Position* rotator,
    bool sweep, void* hit, int teleport)
{
    if (_ReturnAddress()!=Call.at+19 || !enabled || !root || !location || !rotator || sweep || hit || teleport)
    {
        place(root,location,rotator,sweep,hit,teleport);
        return;
    }
    Position at = *location, angles = *rotator;
    Align(root,at,angles,Field<float>(root,0x308));
    place(root,&at,&angles,sweep,hit,teleport);
}
}
