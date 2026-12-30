#pragma once
#include <atomic>
#include <intrin.h>

// MVCI advances the battle once per actor tick. Only confirmed local
// battles can request extra renders.
namespace Interpolation
{
static Target Limiter = { "engine timing query", "48 8B 07 41 B0 01 41 0F 28 C9 48 8B CF FF 90 48 02 00 00 8B 87 08 06 00 00" };
static Target Rate = { "engine frame limit", "48 83 EC 58 48 63 81 A0 0B 00 00 45 33 D2 0F 29 74 24 ? 48 89 74" };
static Target Tick = { "battle actor", "40 53 48 83 EC 30 0F 29 74 24 ? 48 8B D9 0F 28 F1 E8 ? ? ? ? 48 8B 8B B8 03 00 00" };
static Target Present = { "D3D11 viewport", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 30 33 FF 0F B6 F2 48 8B D9 40 38 79 5C 74 ? 48 8B 49 60" };
static Target Visual = { "fighter visual manager", "83 E0 20 89 03 0F B6 52 1B 48 8B 0D ? ? ? ? E8 ? ? ? ? 48 83 C3 04 49 83 EE 01" };
static Target Motion = { "fighter motion update", "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 41 56 48 83 EC 20 48 8B 81 B0 03 00 00 48 8B D9 4C 63 F2 41 8B E8" };
static Target Player = { "fighter snapshot", "48 63 91 84 06 00 00 48 8D 05 ? ? ? ? 48 8B F9 4D 89 63 ? 4D 89 6B ? 45 33 F6 4C 69 EA E8 00 00 00" };
static Target Mesh = { "fighter mesh location", "40 53 48 83 EC 40 48 8B D9 48 8B 89 80 05 00 00 48 85 C9 74 ? F2 0F 10 83 F4 06 00 00" };
static Target Render = { "component render matrix", "48 83 EC 18 0F 28 99 90 01 00 00 48 8B C2 0F 29 34 24 0F 28 CB 0F 58 CB" };
static Target Submit = { "scene transform submission", "48 8B 03 48 89 7D 90 0F 29 45 A0 F2 0F 11 4D B0 FF 90 F0 05 00 00 4C 8D 05 ? ? ? ? 48 8B CB" };

static float (*engineRate)(void*,float,bool);
static void (*battleTick)(BYTE*,float);
static bool (*present)(BYTE*,bool);
static float* (*renderMatrix)(BYTE*,float*);
static BYTE** manager;
static BYTE* players;
static std::atomic<int> request{-1}, sync{-1};
static int RateSetting(const char* text)
{
    if (!_stricmp(text,"Unlimited")) return 0;
    size_t size = strlen(text);
    if (!size || size > 3 || strspn(text,"0123456789") != size) return -1;
    int value = atoi(text);
    return value > 60 && value <= 500 ? value : -1;
}

static void ReadSettings()
{
    char enabled[16], fps[32], vsync[16];
    GetPrivateProfileStringA("Experimental","VisualInterpolation","0",enabled,sizeof enabled,walkIni);
    // Read existing Training-only INIs until the player saves the new controls.
    char oldFPS[32], oldSync[16];
    GetPrivateProfileStringA("Experimental","TrainingFPS","Unlimited",oldFPS,sizeof oldFPS,walkIni);
    GetPrivateProfileStringA("Experimental","TrainingVSync","0",oldSync,sizeof oldSync,walkIni);
    GetPrivateProfileStringA("Experimental","BattleFPS",oldFPS,fps,sizeof fps,walkIni);
    GetPrivateProfileStringA("Experimental","BattleVSync",oldSync,vsync,sizeof vsync,walkIni);
    int limit = !strcmp(enabled,"1") ? RateSetting(fps) : -1;
    if (strcmp(vsync,"0") && strcmp(vsync,"1")) limit = -1;
    request.store(limit < 0 ? -1 : limit + (*vsync == '1' ? 1024 : 0));
}

struct Clock
{
    double previous, due;
    bool Advance(double now)
    {
        // Carry delays over subsequent frames. Never poll input twice in a
        // single engine tick or run the battle through a loading pause.
        double elapsed = now - previous;
        previous = now;
        due = elapsed <= 0 || elapsed > .2 ? 1. : fmin(12.,due + elapsed * 60.);
        if (due < 1.) return false;
        due -= 1.;
        return true;
    }
    float Fraction() const { return float(fmin(1.,due)); }
};

struct Position
{
    float x, y, z;
    Position operator-(Position p) const { return {x-p.x,y-p.y,z-p.z}; }
    Position operator*(float t) const { return {x*t,y*t,z*t}; }
    bool Moving() const { return x != 0 || y != 0 || z != 0; }
    bool Within(float d) const { return fabsf(x)<=d && fabsf(y)<=d && fabsf(z)<=d; }
    void Add(float* p) const { p[0]+=x; p[1]+=y; p[2]+=z; }
};

struct Track
{
    BYTE* owner;
    Position before, current;
    Position Sample(BYTE* key, Position pos, bool step, float fraction)
    {
        if (owner != key || !(pos-current).Within(55.f))
        {
            owner = key;
            before = current = pos;
        }
        else if (step)
        {
            before = current;
            current = pos;
        }
        return (before-current)*(1.f-fraction);
    }
};

struct Array
{
    BYTE** items;
    int count, capacity;
    bool Valid(int maximum) const
    {
        return items && !(uintptr_t(items)&7) && count>0 && count<=maximum && count<=capacity && capacity<=256;
    }
};

enum class Kind { Fighter, Projectile, Effect };
struct Offset { BYTE* mesh; Position delta; Kind kind; };
struct Frame
{
    Offset entries[6*17+256];
    int count;
    void Add(BYTE* mesh,Position delta,Kind kind=Kind::Fighter)
    {
        if (!mesh || (uintptr_t(mesh)&7) || count>=_countof(entries)) return;
        for (int i=0; i<count; ++i) if (entries[i].mesh==mesh) return;
        entries[count++] = {mesh,delta,kind};
    }
};

static SRWLOCK frameLock = SRWLOCK_INIT;
static Frame frame;
static std::atomic<bool> drawing{false};
static std::atomic<unsigned> adjusted{0}, shots{0}, effects{0};

// Only the copy returned to FScene::UpdatePrimitiveTransform moves. Never
// alter a component, the simulation snapshot or a collision transform.
static float* RenderHook(BYTE* component, float* matrix)
{
    float* out = renderMatrix(component,matrix);
    if (!drawing.load() || _ReturnAddress()!=Submit.at+22 || out!=matrix) return out;
    AcquireSRWLockShared(&frameLock);
    for (int i=0; i<frame.count; ++i)
    {
        const Offset& item=frame.entries[i];
        if (item.mesh==component)
        {
            item.delta.Add(out+12);
            if (item.kind==Kind::Projectile) ++shots;
            else if (item.kind==Kind::Effect) ++effects;
            else ++adjusted;
            break;
        }
    }
    ReleaseSRWLockShared(&frameLock);
    return out;
}

static Target Dirty = { "queue render transform", "8B 91 A8 00 00 00 8B C2 83 E0 03 3C 03 75 ? 83 CA 40 89 91 A8 00 00 00 E9 ? ? ? ? C3" };

template<class T> static T Field(BYTE* p, int offset)
{
    T result;
    memcpy(&result,p+offset,sizeof result);
    return result;
}

static bool Queue(BYTE* mesh)
{
    // Let UE schedule the transform on its normal end-of-frame work list.
    unsigned state = Field<unsigned>(mesh,0xA8);
    if ((state & 0x1023)!=3 || !Field<BYTE*>(mesh,0x6A0) || !Field<BYTE*>(mesh,0xE8)) return false;
    reinterpret_cast<void (*)(BYTE*)>(Dirty.at)(mesh);
    return true;
}

#include "Particles.h"
#include "GpuParticles.h"
#include "Emitters.h"
static Track fighters[6], camera, rotation;
static Clock clock;
static BYTE* actor;
static BYTE* owner;
static int stepNumber = -1;
static bool sampleCamera, smooth, seen;
static int running = -1;
static int activeMode;
#include "Hud.h"

static void Publish(const Frame& next)
{
    AcquireSRWLockExclusive(&frameLock);
    frame = next;
    drawing.store(frame.count>0);
    ReleaseSRWLockExclusive(&frameLock);
}

static void Reset()
{
    if (running<0) return;
    sync.store(-1);
    Pose::Reset();
    Hud::Reset();
    GpuParticles::Reset();
    Particles::Reset();
    Emitters::Reset();
    Publish({});
    Log("Interpolation adjusted %u projectile and %u effect render transforms", shots.exchange(0),effects.exchange(0));
    Log("Battle interpolation off. Restored game timing. Adjusted %u mesh submissions", adjusted.exchange(0));
    activeMode = 0;
    actor = owner = nullptr;
    running = stepNumber = -1;
    clock = {};
    camera = rotation = {};
    smooth = seen = false;
    for (Track& f : fighters) f = {};
}

// All UObject reads happen here on the game thread. At submission the
// render worker only compares identities, even if a fighter has left.
static void UpdateMeshes(bool advance, bool blend)
{
    BYTE* visual = *manager;
    Array motions = visual && !(uintptr_t(visual)&7) && !(visual[0x148]&4) ? Field<Array>(visual,0x3B0) : Array{};
    Frame next{};
    Pose::Frame poses(stepNumber,clock.Fraction());
    for (int i=0; i<6; ++i)
    {
        Track& f = fighters[i];
        BYTE* motion = motions.Valid(16) && i<motions.count ? motions.items[i] : nullptr;
        if (!motion || (uintptr_t(motion)&7) || motion[0x775]!=1 ||
            Field<int>(motion,0x684)!=i || Field<BYTE*>(motion,0x778)!=visual || (motion[0x148]&4))
        {
            f = {};
            continue;
        }
        BYTE* mesh = Field<BYTE*>(motion,0x580);
        if (!mesh || (uintptr_t(mesh)&7)) { f = {}; continue; }
        BYTE* p = players+i*0xE8;
        Position pos = Field<Position>(mesh,0x1A0);
        bool wasMoving = f.owner==mesh && (f.before-f.current).Moving();
        bool snapped = f.owner==mesh && !(pos-f.current).Within(55.f);
        Position offset{};
        // The final byte after IsActive is zero even for both live fighters.
        // Follow visible meshes, including the incoming partner during a tag.
        bool eligible=blend && p[0x28] && !p[0x29] && !p[0x2A] && !p[0x2C] && !p[0x2E] && pos.Within(5000.f);
        if (eligible)
            offset = f.Sample(mesh,pos,advance,clock.Fraction());
        else f = {};
        // A stationary fighter can still be punching or breathing.
        // Queue the unmodified final position too, including when disabled
        // between two simulation steps.
        auto part = [&](BYTE* component) {
            if (!component || (uintptr_t(component)&7)) return;
            poses.Add(component,eligible && !snapped,i);
            if (offset.Moving())
            {
                if (Queue(component)) next.Add(component,offset);
            }
            else if (wasMoving) Queue(component);
        };
        part(mesh);
        Array extra = Field<Array>(motion,0x588);
        if (extra.Valid(16))
            for (int j=0; j<extra.count; ++j)
                if (extra.items[j]!=mesh) part(extra.items[j]);
    }
    Particles::Begin(stepNumber,clock.Fraction());
    Emitters::Update(next,visual,advance,blend,clock.Fraction());
    Particles::Publish();
    Pose::Publish(poses);
    Publish(next);
}

static void StopBattle()
{
    if (running<0) return;
    // A local fight can enter standby without changing scenes. Re-submit
    // the last moving meshes at their real positions while still in it.
    BYTE* flow = *gameFlow;
    if ((drawing.load() || Pose::Active() || Particles::active.load()) &&
        owner==*battleOwner && flow && !(uintptr_t(flow)&7) && flow[0xB9]==activeMode)
        UpdateMeshes(false,false);
    Reset();
}

static void View(BYTE* player, BYTE* view, int stereo, bool flat)
{
    if (!smooth || stereo!=0 || flat || view[0x30]!=0) return;
    Position at = Field<Position>(view,0);
    Position angles = Field<Position>(view,12);
    if (!at.Within(10000.f) || !angles.Within(360.f)) { camera=rotation={}; return; }
    if (Hud::ApplyView(view,at,angles))
    {
        camera=rotation={};
        return;
    }
    // A snap or angle wrap starts a new view. The projection and the camera
    // output query both get the same pitch, yaw and roll within the frame.
    if (!(angles-rotation.current).Within(10.f) || !(at-camera.current).Within(55.f))
        camera=rotation={};
    Position delta = camera.Sample(player,at,sampleCamera,clock.Fraction());
    rotation.Sample(player,angles,sampleCamera,clock.Fraction()).Add((float*)(view+12));
    sampleCamera = false;
    delta.Add((float*)view);
}

static double Now()
{
    static const double freq = []{ LARGE_INTEGER n; QueryPerformanceFrequency(&n); return double(n.QuadPart); }();
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return n.QuadPart/freq;
}

static bool PresentHook(BYTE* viewport, bool vsync)
{
    int value=sync.load();
    if (value>=0 && g_window && Field<HWND>(viewport,0x40)==g_window) vsync = value!=0;
    return present(viewport,vsync);
}

static bool fixedRate;
static float Limit(float stock)
{
    if (running<0) return stock;
    int mode = LocalFightMode();
    if (fixedRate || !seen || !mode || mode!=activeMode || owner!=*battleOwner)
    {
        StopBattle();
        return stock;
    }
    seen=false;
    return float(running&1023);
}

static float RateHook(void* engine, float dt, bool smoothing)
{
    float stock=engineRate(engine,dt,smoothing);
    // Ignore secondary rate queries. Only the frame limiter consumes 'seen'.
    if (_ReturnAddress()!=Limiter.at+19) return stock;
    fixedRate = (((BYTE*)engine)[0x608]&0x40)!=0;
    return Limit(stock);
}

static void Configure(BYTE* self, BYTE* battle, int mode, int setting)
{
    // Changing only the render limit or VSync must preserve the fractional
    // battle step and the previous samples.
    if (self!=actor || owner!=battle || activeMode!=mode) StopBattle();
    if (running==setting) return;
    running=setting;
    activeMode=mode;
    actor=self;
    owner=battle;
    sync.store(setting>>10);
    Log("Battle interpolation on. Mode %d, render limit %d (0 unlimited), VSync %d, battle 60 Hz",mode,setting&1023,setting>>10);
}

static void TickHook(BYTE* self, float dt)
{
    int setting=request.load();
    BYTE* battle=*battleOwner;
    int mode = setting>=0 || running>=0 ? LocalFightMode() : 0;
    if (setting<0 || fixedRate || !battle || (uintptr_t(battle)&7) || !mode ||
        dt<=0 || !std::isfinite(dt) || (self[0x148]&4) || !Field<BYTE*>(self,0x3C0))
    {
        StopBattle();
        battleTick(self,dt);
        return;
    }
    Configure(self,battle,mode,setting);
    seen=true;
    bool advance=clock.Advance(Now());
    if (advance) battleTick(self,1.f/60.f);
    if (running<0 || actor!=self || *battleOwner!=battle || mode!=LocalFightMode()) { StopBattle(); return; }
    int number = Field<int>(battle,0x1A0);
    bool continuous = number>=0 && (advance ? number>0 && number-1==stepNumber : number==stepNumber);
    stepNumber=number;
    smooth = continuous && battle[0x1C]==1 && !battle[0x1D] && !battle[0x1E] && !battle[0x1AE];
    if (!smooth) camera=rotation={};
    sampleCamera=advance;
    Hud::Begin(advance,smooth,clock.Fraction());
    UpdateMeshes(advance,smooth);
}

static void Install()
{
    manager=(BYTE**)AddressIn(Visual,12,sizeof(BYTE*));
    players=AddressIn(Player,10,6*0xE8);
    if (InstallFeature("Battle interpolation", {
        Require("battle and mode owners", gameFlow && battleOwner && (BYTE*)battleOwner==AddressIn(FightStep,28,sizeof(BYTE*))),
        Require("battle settings", gameSettings != nullptr),
        Require(LocalMode),Require(Spectator),Require(Replay),Require(OnlineReplay),
        Require("visual manager and snapshots", manager && players && (BYTE*)manager==players+0x6A8),
        Require("visual update call", CallsTarget(Visual,17,Motion)),
        Require("HUD placement call", CallsTarget(Hud::Call,15,Hud::Place)),
        Detour(Hud::Place,&Hud::PlaceHook,&Hud::place),
        Require(Mesh), Require(Submit), Require(Dirty), Require(Limiter),
        Detour(Render,&RenderHook,&renderMatrix), Detour(Present,&PresentHook,&present),
        Detour(Rate,&RateHook,&engineRate), Detour(Tick,&TickHook,&battleTick)
    }))
    {
        Pose::Install();
        Particles::Install();
        GpuParticles::Install();
        Emitters::Install();
    }
}
}
