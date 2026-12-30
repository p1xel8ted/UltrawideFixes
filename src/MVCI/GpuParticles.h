#pragma once

// Included inside Interpolation after Particles.h. UE runs a persistent GPU
// simulation and can draw a fractional step into the other texture. Only use
// the latter for a short preview. Never advance the persistent simulation.
namespace GpuParticles
{
static Target Build = { "GPU particle packet", "48 8B C4 55 56 57 41 54 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 71 28 44 0F B6 E2 48 8B F9 F6 46 2C 01" };
static Target Emitter = { "GPU sprite emitter", "48 8D 05 ? ? ? ? 33 DB 48 89 07 48 89 B7 D8 01 00 00 B9 50 02 00 00 48 89 9F E8 01 00 00" };
static Target Construct = { "GPU particle packet creation", "48 8B 97 D8 01 00 00 48 8B C8 48 8B 12 E8 ? ? ? ? 48 8B D8 EB ? 49 8B DD 48 8B 87 D0 01 00 00 48 89 43 20 48 8B 87 D8 01 00 00 48 8B 88 B0 02 00 00 48 89 4B 28 48 8B CF E8 ? ? ? ? 48 89 43 58 48 8B 87 E0 01 00 00 48 89 43 30" };
static Target Packet = { "GPU particle packet constructor", "83 61 0C FE 48 8D 05 ? ? ? ? 48 89 01 33 D2 48 89 51 18 48 8B C1 48 89 51 20 48 89 51 28 48 89 51 30" };
static Target Layout = { "GPU fixed and remainder intervals", "F3 0F 11 BB F8 00 00 00 44 89 AB FC 00 00 00 F3 0F 10 87 78 02 00 00 F3 0F 58 87 7C 02 00 00 F3 0F 11 83 00 01 00 00 C7 83 04 01 00 00 01 00 00 00" };
static Target Raw = { "GPU elapsed time", "8B 87 78 02 00 00 89 83 08 01 00 00 0F 10 87 28 02 00 00 0F 10 4B 70 0F 11 43 70" };
static Target Submit = { "GPU particle timing upload", "48 89 5C 24 ? 57 48 83 EC 20 48 8B 41 30 48 8B D9 0F 10 81 D0 00 00 00 0F 11 40 50 0F 10 89 E0 00 00 00 0F 11 48 60 0F 10 81 F0 00 00 00 0F 11 40 70 0F 10 89 00 01 00 00 0F 11 88 80 00 00 00" };
static Target Pass = { "GPU shader interval selection", "44 38 A4 24 ? ? ? ? 4D 8D 46 12 48 8B 16 B9 28 00 00 00 41 B9 30 00 00 00 44 89 64 24 20 44 0F 45 C9 48 8B CD 4C 03 CB E8 ? ? ? ? 44 38 A4 24 ? ? ? ? 4D 8D 46 18 48 8B 16 B9 2C 00 00 00 41 B9 34 00 00 00 44 89 64 24 20 44 0F 45 C9" };
static Target Draw = { "GPU particle display texture", "48 8B 05 ? ? ? ? 0F 2F 40 04 49 63 86 70 01 00 00 73 ? 48 83 F0 01 48 8B 55 ? 48 6B F0 58 48 8B 47 28 49 03 F6" };

static BYTE *emitterTable, *packetTable;
static BYTE* (*build)(BYTE*,bool);
static unsigned advances, repeats, previews, holds;

// One GPU instance can be recycled for another effect. Use the same owner
// generation as the CPU particles. Stored pointers are identities only.
struct Sample
{
    BYTE *instance, *simulation;
    unsigned generation;
    int step;
    float duration;

    float Preview(BYTE* source, BYTE* sim, unsigned serial, int number, float fraction, float elapsed)
    {
        bool same=source==instance && sim==simulation && generation==serial;
        bool repeat=same && number==step;
        if (!repeat)
        {
            bool continuous=same && number>0 && number-1==step;
            *this={source,sim,serial,number,continuous ? elapsed : 0.f};
        }
        else if (elapsed!=0) duration=0; // Already advancing between battle steps.
        if (duration<=0 || !(fraction>0 && fraction<1)) return 0;
        return duration*fraction;
    }
};
static Sample samples[4096];

// Particles::lock protects the registration snapshot, samples and counters.
static void Adjust(BYTE* source, BYTE* packet, unsigned frame)
{
    if (!Particles::active.load() || !packet || frame!=Particles::frameNumber.load() ||
        Field<BYTE*>(source,0)!=emitterTable || Field<BYTE*>(packet,0)!=packetTable) return;
    BYTE* component=Field<BYTE*>(source,0x18);
    const Particles::System* system=Particles::current.Find(component);
    if (!system || Field<BYTE*>(component,0x6A0)!=system->proxy) return;
    BYTE* sim=Field<BYTE*>(packet,0x30);
    if (!sim || (uintptr_t(sim)&7) || sim!=Field<BYTE*>(source,0x1E0) ||
        Particles::Overlaps(packet,0x10C,source,0x280) ||
        Particles::Overlaps(packet,0x10C,component,0x9AD) ||
        Particles::Overlaps(packet,0x10C,sim,0x250)) return;

    auto& sample=samples[(unsigned(uintptr_t(source)>>4)*2654435761u)>>20];
    float elapsed=Field<float>(packet,0x108);
    // For a single native step the packet's fixed interval equals raw time,
    // and the spare interval holds UE's positive fixed-rate setting with
    // zero iterations. Leave real remainders, freezes and catch-up alone.
    float spare=Field<float>(packet,0x100);
    if (!(elapsed>=0 && elapsed<=1.f/60.f) || Field<float>(packet,0xF8)!=elapsed ||
        Field<int>(packet,0xFC)!=1 || !(spare>0 && spare<=1.f) || Field<int>(packet,0x104)!=0)
    {
        sample={};
        return;
    }
    auto& current=Particles::current;
    float dt=sample.Preview(source,sim,system->generation,current.step,current.fraction,elapsed);
    if (!(dt>0)) { ++holds; return; }
    // UE sends +F8/+FC to the persistent pass and +100/+104 to the display
    // pass. The display copy always starts from the persistent texture.
    int count=1;
    memcpy(packet+0x100,&dt,sizeof dt);
    memcpy(packet+0x104,&count,sizeof count);
    if (elapsed==0) ++repeats;
    else ++advances;
    ++previews;
}

static BYTE* BuildHook(BYTE* source, bool selected)
{
    unsigned frame=Particles::frameNumber.load();
    BYTE* packet=build(source,selected);
    if (packet && Particles::active.load())
    {
        AcquireSRWLockExclusive(&Particles::lock);
        Adjust(source,packet,frame);
        ReleaseSRWLockExclusive(&Particles::lock);
    }
    return packet;
}

static void Reset()
{
    AcquireSRWLockExclusive(&Particles::lock);
    memset(samples,0,sizeof samples);
    Log("GPU particle previews: %u packets (%u advancing, %u repeated), %u held",previews,advances,repeats,holds);
    advances=repeats=previews=holds=0;
    ReleaseSRWLockExclusive(&Particles::lock);
}

static bool ValidLayout()
{
    emitterTable=AddressIn(Emitter,3,0x120);
    packetTable=AddressIn(Packet,7,0x28);
    return Found(Build) && Found(Submit) && Found(Draw) && Found(Pass) && Found(Layout) && Found(Raw) &&
        emitterTable && packetTable && Field<BYTE*>(emitterTable,0x118)==Build.at &&
        Field<BYTE*>(packetTable,0x10)==Submit.at &&
        uintptr_t(Draw.at)-uintptr_t(Field<BYTE*>(packetTable,0x20))<0x800 &&
        CallsTarget(Construct,14,Packet) && uintptr_t(Construct.at)-uintptr_t(Build.at)<0x800 &&
        uintptr_t(Layout.at)-uintptr_t(Construct.at)<0x900 && uintptr_t(Raw.at)-uintptr_t(Layout.at)<0x500;
}

static void Install()
{
    InstallFeature("GPU particle previews", {
        Require("battle particle registrations",Particles::ready.load()),
        Require("GPU particle display pass",ValidLayout()),
        Detour(Build,&BuildHook,&build)
    });
}
}
