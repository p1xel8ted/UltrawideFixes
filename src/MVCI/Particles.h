#pragma once

// Included inside Interpolation. Both dynamic particle builders call the
// same copy routine as UE replay capture. Accept only the two render callers.
namespace Particles
{
static Target Tick = { "battle particle tick", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 30 80 B9 AC 09 00 00 00 49 8B F9 41 8B F0 48 8B D9" };
static Target Copy = { "particle copy", "40 56 57 48 83 EC 48 48 83 79 10 00 48 8B FA 48 8B F1 75 ? 32 C0 48 83 C4 48 5F 5E C3 83 B9 18 01 00 00 00 7E ? F6 81 E0 00 00 00 01" };
static Target Layout = { "particle and index arrays", "44 8B 81 20 01 00 00 41 8B D8 0F AF 99 14 01 00 00 48 8D 4A 18 8B D3 E8 ? ? ? ? 48 8B 96 F0 00 00 00 48 8B 4F 28 4C 63 C3 E8 ? ? ? ? 4C 63 47 20 48 8B 96 F8 00 00 00 4D 03 C0 48 8B 4F 30 E8 ? ? ? ?" };
static Target Sprite = { "sprite particle data", "48 89 5C 24 ? 57 48 83 EC 20 83 B9 18 01 00 00 00 48 8B FA 48 8B D9 7F ? 32 C0 48 8B 5C 24 ? 48 83 C4 20 5F C3 E8 ? ? ? ? 84 C0 74 ? 48 8B CB C7 47 08 01 00 00 00" };
static Target Mesh = { "mesh particle data", "48 89 5C 24 ? 48 89 7C 24 ? 55 48 8B EC 48 83 EC 30 48 8B DA 48 8B F9 E8 ? ? ? ? 84 C0 75 10 48 8B 5C 24 ? 48 8B 7C 24 ? 48 83 C4 30 5D C3 4C 89 74 24 ? 4C 8B 77 28" };
static Target SpriteCall = { "sprite render upload", "B9 A0 01 00 00 E8 ? ? ? ? 48 85 C0 74 11 48 8B 53 30 48 8B C8 E8 ? ? ? ? 48 8B D8 EB 02 33 DB 48 8B 07 48 8D 53 38 48 8B CF FF 90 18 02 00 00 84 C0 75 24" };
static Target MeshCall = { "mesh particle render upload", "B9 70 01 00 00 E8 ? ? ? ? 48 85 C0 74 11 48 8B 53 30 48 8B C8 E8 ? ? ? ? 48 8B D8 EB 02 33 DB 48 8B 07 48 8D 53 38 48 8B CF FF 90 18 02 00 00 84 C0 75 29" };

struct System
{
    BYTE *component, *emitter, *proxy;
    int id;
    Kind kind;
    unsigned generation;
};
struct Systems
{
    System items[256];
    int step, count;
    float fraction;
    const System* Find(BYTE* p) const
    {
        for (int i=0;i<count;++i) if (items[i].component==p) return &items[i];
        return nullptr;
    }
};

static Systems current, next;
static SRWLOCK lock = SRWLOCK_INIT;
static std::atomic<bool> active{false}, ready{false};
static unsigned generation;
static std::atomic<unsigned> frameNumber{0};

static void Begin(int step, float fraction)
{
    next.step=step;
    next.fraction=fraction;
    next.count=0;
}

static void Register(BYTE* component, BYTE* emitter, int id, Kind kind, bool eligible)
{
    // Called on the game thread for a verified render component. MVCI
    // manually steps these particle systems. UE-clock effects stay native.
    if (!ready.load() || next.Find(component) ||
        Field<BYTE*>(Field<BYTE*>(component,0),0x2D8)!=Tick.at ||
        (Field<unsigned>(component,0xA8)&0x1023)!=3 || !Field<BYTE*>(component,0xE8)) return;
    BYTE* proxy=Field<BYTE*>(component,0x6A0);
    if (!proxy) return;
    const System* old=current.Find(component);
    if (eligible && component[0x9AC]==1 && next.count<_countof(next.items))
    {
        bool same=old && old->emitter==emitter && old->id==id && old->proxy==proxy && old->kind==kind;
        next.items[next.count++]={component,emitter,proxy,id,kind,same ? old->generation : ++generation};
    }
    else if (!old) return;
    // Include one unmodified upload on disable or pause.
    reinterpret_cast<void (*)(BYTE*)>(Pose::Dirty.at)(component);
}

static void Publish()
{
    if (!ready.load()) return;
    AcquireSRWLockExclusive(&lock);
    current=next;
    ++frameNumber;
    active.store(current.count>0);
    ReleaseSRWLockExclusive(&lock);
}

// A particle's slot is reused on death. Require a continuous lifetime in
// that slot. A cache collision just sacrifices a sample. Never read through
// a saved pointer, or interpolate a newly spawned particle from the origin.
struct Particle
{
    BYTE* slot;
    unsigned generation;
    int step;
    float age, rate;
    Position position, delta;

    bool Apply(BYTE* dst, BYTE* key, unsigned serial, int number, float fraction)
    {
        float time=Field<float>(dst,0xC), life=Field<float>(dst,0x1C);
        Position pos=Field<Position>(dst,0x10);
        if (!(time>=0 && time<=1 && life>0 && life<=120) || !pos.Within(50000.f)) return false;
        bool same=slot==key && generation==serial && rate==life;
        if (!same || number!=step || age!=time || (pos-position).Moving())
        {
            bool pair=same && step==number-1 && age<time;
            delta=pair ? position-pos : Position{};
            slot=key;
            generation=serial;
            step=number;
            age=time;
            rate=life;
            position=pos;
        }
        if (!delta.Moving() || !delta.Within(55.f) || !(fraction>=0 && fraction<1)) return false;
        (delta*(1.f-fraction)).Add((float*)(dst+0x10));
        return true;
    }
};
static Particle cache[16384];
static unsigned uploads, sprites, meshes, projectileParticles, effectParticles;

static bool Overlaps(BYTE* copy, size_t size, BYTE* live, size_t bytes)
{
    return !live || uintptr_t(live)-uintptr_t(copy)<size || uintptr_t(copy)-uintptr_t(live)<bytes;
}

static unsigned Blend(BYTE* instance, BYTE* out, int type, const System& system)
{
    int count=Field<int>(out,0xC), stride=Field<int>(out,0x10), capacity=Field<int>(out,0x20);
    if (Field<int>(out,8)!=type || count<=0 || count>capacity || capacity>8192 ||
        stride<128 || stride>4096 || stride%16 || Field<int>(out,0x1C)!=stride*capacity ||
        Field<int>(out,0x18)!=(stride+2)*capacity || count!=Field<int>(instance,0x118) ||
        capacity!=Field<int>(instance,0x120) || stride!=Field<int>(instance,0x114)) return 0;
    BYTE* data=Field<BYTE*>(out,0x28);
    BYTE* live=Field<BYTE*>(instance,0xF0);
    auto indices=Field<unsigned short*>(out,0x30);
    size_t bytes=stride*capacity;
    if (!data || (uintptr_t(data)&15) || (BYTE*)indices!=data+bytes ||
        Overlaps(data,bytes,live,bytes) ||
        Overlaps(data,bytes,Field<BYTE*>(instance,0xF8),capacity*2)) return 0;
    ++uploads;
    unsigned changed=0;
    for (int i=0;i<count;++i)
    {
        unsigned index=indices[i];
        if (index>=unsigned(capacity)) continue;
        BYTE* key=live+stride*index;
        unsigned hash=unsigned(uintptr_t(key)>>4)*2654435761u;
        auto& item=cache[hash>>18];
        if (item.Apply(data+stride*index,key,system.generation,current.step,current.fraction)) ++changed;
    }
    return changed;
}

static void Adjust(BYTE* instance, BYTE* out, int type, unsigned frame)
{
    if (!active.load() || !out) return;
    AcquireSRWLockExclusive(&lock);
    // An upload may have started before a reset or a change of owner.
    const System* system=current.Find(Field<BYTE*>(instance,0x18));
    if (system && frame==frameNumber.load() && Field<BYTE*>(system->component,0x6A0)==system->proxy)
    {
        unsigned changed=Blend(instance,out,type,*system);
        (type==1 ? sprites : meshes)+=changed;
        (system->kind==Kind::Projectile ? projectileParticles : effectParticles)+=changed;
    }
    ReleaseSRWLockExclusive(&lock);
}

static bool (*spriteData)(BYTE*,BYTE*);
static bool (*meshData)(BYTE*,BYTE*);
static bool SpriteHook(BYTE* instance, BYTE* out)
{
    unsigned frame=frameNumber.load();
    bool ok=spriteData(instance,out);
    if (ok && _ReturnAddress()==SpriteCall.at+50) Adjust(instance,out,1,frame);
    return ok;
}
static bool MeshHook(BYTE* instance, BYTE* out)
{
    unsigned frame=frameNumber.load();
    bool ok=meshData(instance,out);
    if (ok && _ReturnAddress()==MeshCall.at+50) Adjust(instance,out,2,frame);
    return ok;
}

static void Reset()
{
    AcquireSRWLockExclusive(&lock);
    active.store(false);
    ++frameNumber;
    current.count=next.count=0;
    Log("Particle interpolation: %u uploads, adjusted %u sprites and %u meshes (%u projectile, %u effect)",
        uploads,sprites,meshes,projectileParticles,effectParticles);
    uploads=sprites=meshes=projectileParticles=effectParticles=0;
    ReleaseSRWLockExclusive(&lock);
}

static void Install()
{
    ready=InstallFeature("Particle interpolation", {
        Require(Tick), Require(Pose::Dirty), Require(SpriteCall), Require(MeshCall),
        Require("particle copy layout",Found(Copy) && Found(Layout) && uintptr_t(Layout.at)-uintptr_t(Copy.at)<512),
        Require("sprite copy",CallsTarget(Sprite,39,Copy)),
        Require("mesh particle copy",CallsTarget(Mesh,25,Copy)),
        Detour(Sprite,&SpriteHook,&spriteData), Detour(Mesh,&MeshHook,&meshData)
    });
}
}
