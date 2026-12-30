#pragma once

static void CheckGpuParticles()
{
    namespace gpu=Interpolation::GpuParticles;
    namespace cpu=Interpolation::Particles;
    auto put=[](BYTE* p,int off,auto x){memcpy(p+off,&x,sizeof x);};
    auto* savedBase=g_base;
    auto savedSize=g_imageSize;
    alignas(16) BYTE image[8192]{};
    g_base=image;
    g_imageSize=sizeof image;
    auto pattern=[&](Target& t,int offset) {
        NativePattern p{};
        assert(!ParsePattern(t,p));
        memcpy(image+offset,p.bytes,p.length);
        CountMatches(t,image,image+sizeof image);
        assert(Found(t) && t.at==image+offset);
    };
    pattern(gpu::Build,0x100);
    pattern(gpu::Construct,0x500);
    pattern(gpu::Layout,0xA00);
    pattern(gpu::Raw,0xC00);
    pattern(gpu::Emitter,0xD00);
    pattern(gpu::Packet,0xE00);
    pattern(gpu::Submit,0xF00);
    pattern(gpu::Pass,0x1000);
    pattern(gpu::Draw,0x1200);
    auto reference=[&](Target& t,int n,BYTE* address){put(t.at,n,LONG(address-(t.at+n+4)));};
    reference(gpu::Emitter,3,image+0x1800);
    reference(gpu::Packet,7,image+0x1A00);
    put(image,0x1918,gpu::Build.at);
    put(image,0x1A10,gpu::Submit.at);
    put(image,0x1A20,image+0x1100);
    reference(gpu::Construct,14,gpu::Packet.at);
    assert(gpu::ValidLayout());
    reference(gpu::Construct,14,gpu::Packet.at+1);
    assert(!gpu::ValidLayout());
    reference(gpu::Construct,14,gpu::Packet.at);
    put(image,0x1A10,gpu::Submit.at+1);
    assert(!gpu::ValidLayout());
    put(image,0x1A10,gpu::Submit.at);
    gpu::Pass.matches=2;
    assert(!gpu::ValidLayout());
    gpu::Pass.matches=1;
    assert(gpu::ValidLayout());

    alignas(16) BYTE component[0x9B0]{}, source[0x280]{}, sim[0x250]{}, out[0x180]{};
    put(component,0x6A0,component);
    put(source,0,gpu::emitterTable);
    put(source,0x18,component);
    put(source,0x1E0,sim);
    put(out,0,gpu::packetTable);
    put(out,0x30,sim);
    put(out,0xFC,1);
    auto& registered=cpu::current.items[0];
    registered={};
    registered.component=component;
    registered.proxy=component;
    registered.generation=++cpu::generation;
    cpu::current.count=1;
    cpu::active.store(true);
    unsigned frame=cpu::frameNumber.load();
    constexpr float tick=1.f/60.f;
    auto check=[&](int step,float fraction,float dt,float expected,int extra=0) {
        cpu::current.step=step;
        cpu::current.fraction=fraction;
        put(out,0xF8,dt);
        put(out,0x100,2*tick);
        put(out,0x104,extra);
        put(out,0x108,dt);
        BYTE goal[sizeof out];
        memcpy(goal,out,sizeof out);
        if (expected>0)
        {
            put(goal,0x100,expected);
            put(goal,0x104,1);
        }
        gpu::Adjust(source,out,frame);
        assert(!memcmp(goal,out,sizeof out));
    };
    check(1,.25f,tick,0);
    check(2,.25f,tick,tick*.25f);
    check(2,.75f,0,tick*.75f);
    check(3,.25f,0,0);              // hitstop
    check(3,.75f,0,0);
    check(4,.25f,tick,tick*.25f);
    check(4,.75f,tick,0);           // already advancing on repeated steps
    check(5,1,tick,0);              // slow frame
    check(7,.25f,tick,0);           // gap
    ++registered.generation;
    check(8,.25f,tick,0);           // component reused for a new effect
    check(9,.25f,tick,0,1);         // native remainder
    check(10,.25f,tick*2,0);
    check(11,.25f,tick,0);
    check(12,.25f,tick,tick*.25f);
    cpu::current.count=0;
    check(12,.5f,0,0);              // unrelated stage effects
    cpu::current.count=1;
    --frame;
    check(12,.5f,0,0);              // upload started before a reset
    ++frame;
    put(out,0x30,source);
    check(12,.5f,0,0);              // stale simulation identity
    put(out,0x30,sim);
    assert(gpu::repeats==1 && gpu::advances==3);
    gpu::Reset();
    check(12,.75f,0,0);
    cpu::Reset();
    g_base=savedBase;
    g_imageSize=savedSize;
    gpu::emitterTable=gpu::packetTable=nullptr;
    for (Target* t : {&gpu::Build,&gpu::Construct,&gpu::Layout,&gpu::Raw,&gpu::Emitter,
        &gpu::Packet,&gpu::Submit,&gpu::Pass,&gpu::Draw})
    {
        t->matches=0;
        t->at=nullptr;
    }
    puts("GPU particle previews: packet ownership, display-only timing, reuse, hitstop and reset passed");
}
