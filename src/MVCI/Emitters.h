#pragma once

// Included inside Interpolation. The two actors use different containers.
// Check their Tick implementations before reading either layout.
namespace Emitters
{
static Target Projectile = { "projectile manager tick", "40 53 48 83 EC 30 48 8B D9 E8 ? ? ? ? 48 83 BB 08 04 00 00 00 0F 84 ? ? ? ? 48 89 6C 24 ? 33 ED 48 89 7C 24 ? 4C 89 7C 24 ? 44 8B FD 39 AB F0 03 00 00" };
static Target Effect = { "effect manager tick", "48 89 4C 24 ? 55 57 48 8D 6C 24 ? 48 81 EC B8 00 00 00 48 8B F9 E8 ? ? ? ? 48 8B 87 68 05 00 00 48 85 C0 0F 84 ? ? ? ? F6 80 54 05 00 00 40" };

static bool Aligned(const void* p) { return p && !(uintptr_t(p) & 7); }

static bool HasMethod(BYTE* object, int slot, const Target& method)
{
    if (!Aligned(object) || !Found(method)) return false;
    BYTE* table = Field<BYTE*>(object,0);
    uintptr_t rva = uintptr_t(table) - uintptr_t(g_base);
    return Aligned(table) && rva < g_imageSize && slot + sizeof(BYTE*) <= g_imageSize - rva &&
        Field<BYTE*>(table,slot)==method.at;
}

static BYTE* Controller(BYTE* visual, int member, int backPointer, const Target& tick)
{
    BYTE* controller = Field<BYTE*>(visual,member);
    return HasMethod(controller,0x3E8,tick) && !(controller[0x148]&4) &&
        Field<BYTE*>(controller,backPointer)==visual ? controller : nullptr;
}

// MVCI pools both actors and their components. A reused address can belong
// to a new shot. Keep only the previous render's identities and never read
// through a pointer saved from that render.
struct Sample
{
    Track track;
    BYTE* emitter;
    int id;
    bool shifted;
};
struct Samples
{
    Sample items[256];
    int count;

    const Sample* Find(BYTE* component) const
    {
        for (int i=0; i<count; ++i)
            if (items[i].track.owner==component) return &items[i];
        return nullptr;
    }
};

static Samples history[2];
static int current;
static unsigned projectileQueued, effectQueued;

struct UpdateFrame
{
    Frame& output;
    const Samples& last;
    Samples& next;
    bool advance, blend;
    float fraction;

    void Component(BYTE* emitter, int id, BYTE* component, Kind kind, bool active, bool particle)
    {
        if (!HasMethod(component,0x5F0,Render) || next.Find(component)) return;
        const Sample* old = last.Find(component);
        Position pos = Field<Position>(component,0x1A0);
        // Particle systems only forward active, non-skipped transforms to
        // the scene. The projectile mesh has no particle flags.
        unsigned state = Field<unsigned>(component,0xA8);
        bool eligible = blend && active && next.count < _countof(next.items) && pos.Within(5000.f) &&
            (component[0x160]&0x60)==0x20 && (state&0x1023)==3 &&
            Field<BYTE*>(component,0x6A0) && Field<BYTE*>(component,0xE8) &&
            (!particle || ((state&0x40000) && !(component[0x7E8]&1)));
        if (particle) Particles::Register(component,emitter,id,kind,eligible);
        if (eligible)
        {
            Sample& s = next.items[next.count++];
            s = {{},emitter,id,false};
            // A component that moves between two battle steps is already
            // updating on the render clock. Let that update stand.
            if (old && old->emitter==emitter && old->id==id &&
                (advance || !(pos-old->track.current).Moving())) s.track = old->track;
            Position delta = s.track.Sample(component,pos,advance,fraction);
            if (delta.Moving() && Queue(component))
            {
                int before = output.count;
                output.Add(component,delta,kind);
                s.shifted = output.count>before;
                if (s.shifted) ++(kind==Kind::Projectile ? projectileQueued : effectQueued);
                return;
            }
        }
        // Submit a real transform once when motion ends or blending stops.
        if (old && old->shifted) Queue(component);
    }

    void Projectiles(BYTE* visual, BYTE* controller)
    {
        // ADuckCharaProjectile::Tick visits one TArray of emitters per player.
        Array groups = Field<Array>(controller,0x3E8);
        if (!groups.Valid(16)) return;
        for (int i=0; i<groups.count; ++i)
        {
            Array group = Field<Array>((BYTE*)groups.items,i*sizeof(Array));
            if (!group.Valid(256)) continue;
            for (int j=0; j<group.count; ++j)
            {
                BYTE* shot = group.items[j];
                if (!Aligned(shot) || (shot[0x148]&4) ||
                    Field<BYTE*>(shot,0x5A0)!=visual) continue;
                int id = Field<int>(shot,0x42C);
                // Core, mesh, beam, aura, counteract, death and ground.
                // The following restore component belongs to rollback.
                for (int off=0x3E8; off<=0x418; off+=8)
                    Component(shot,id,Field<BYTE*>(shot,off),Kind::Projectile,shot[0x428]==1,off!=0x3F0);
            }
        }
    }

    void Effects(BYTE* visual, BYTE* map)
    {
        // EmittersFromEngine and EmittersFromChara are sparse TMaps. Use
        // their allocation bits, never the free list or the inactive pool.
        Array slots = Field<Array>(map,0);
        int bits = Field<int>(map,0x28), capacity = Field<int>(map,0x2C);
        if (!slots.Valid(256) || bits!=slots.count || capacity<bits || capacity>1024) return;
        BYTE* mask = Field<BYTE*>(map,0x20);
        if (!mask && capacity<=128) mask = map+0x10;
        if (!Aligned(mask)) return;
        for (int i=0; i<bits; ++i)
        {
            if (!(mask[i/8] & (1u<<(i%8)))) continue;
            BYTE* effect = Field<BYTE*>((BYTE*)slots.items,24*i+8);
            if (!Aligned(effect) || (effect[0x148]&4) ||
                Field<BYTE*>(effect,0x5F0)!=visual) continue;
            // The game updates location while spawning and also while
            // canceling unless the parameter disables that last movement.
            bool active = !effect[0x563] && (effect[0x540]==0 ||
                (effect[0x540]==1 && !(Field<unsigned>(effect,0x464)&0x04000000)));
            // AEffectEmitter::Parameter.UniqueID and ParticleComponent.
            Component(effect,Field<int>(effect,0x468),Field<BYTE*>(effect,0x3E8),Kind::Effect,active,true);
        }
    }
};

static void Reset()
{
    history[0].count = history[1].count = 0;
    Log("Interpolation queued %u projectile and %u effect component transforms",projectileQueued,effectQueued);
    projectileQueued = effectQueued = 0;
}

static void Update(Frame& output, BYTE* visual, bool advance, bool blend, float fraction)
{
    Samples& next = history[1-current];
    next.count = 0;
    if (Aligned(visual) && !(visual[0x148]&4) && (blend || history[current].count))
    {
        UpdateFrame pass{output,history[current],next,advance,blend,fraction};
        if (BYTE* shots = Controller(visual,0x3D0,0x408,Projectile)) pass.Projectiles(visual,shots);
        if (BYTE* effects = Controller(visual,0x3C8,0x568,Effect))
        {
            pass.Effects(visual,effects+0x4B0);
            pass.Effects(visual,effects+0x500);
        }
    }
    current = 1-current;
}

static void Install()
{
    Log("Interpolation transform paths: projectiles %s, effects %s",
        Found(Projectile) ? "available" : "off", Found(Effect) ? "available" : "off");
}
}
