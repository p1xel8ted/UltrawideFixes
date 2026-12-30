#pragma once

static void CheckParticles()
{
    namespace p=Interpolation::Particles;
    alignas(16) BYTE instance[0x128]{}, out[0x60]{}, live[256]{}, copy[260]{};
    unsigned short original[2]={1,0};
    auto store=[](BYTE* ptr, int offset, auto value) { memcpy(ptr+offset,&value,sizeof value); };
    store(instance,0xF0,live);
    store(instance,0xF8,original);
    store(instance,0x114,128);
    store(instance,0x118,1);
    store(instance,0x120,2);
    store(out,8,1);
    store(out,12,1);
    store(out,16,128);
    store(out,24,260);
    store(out,28,256);
    store(out,32,2);
    store(out,40,copy);
    store(out,48,copy+256);
    p::System system{};
    system.generation=++p::generation;
    auto draw=[&](int step,float age,float x,float alpha=.25f) {
        p::current.step=step;
        p::current.fraction=alpha;
        store(live+128,12,age);
        store(live+128,16,x);
        store(live+128,28,2.f);
        memcpy(copy,live,sizeof live);
        memcpy(copy+256,original,sizeof original);
        unsigned changes=p::Blend(instance,out,1,system);
        assert(Interpolation::Field<float>(live+128,16)==x && !memcmp(live,copy,128));
        float result=Interpolation::Field<float>(copy+128,16);
        assert(changes==(result!=x ? 1u : 0u));
        return result;
    };
    assert(draw(1,.2f,8)==8 && draw(2,.25f,16)==10 && draw(2,.25f,16,.75f)==14);
    assert(draw(3,.25f,16)==16); // hitstop
    assert(draw(4,.05f,2)==2);   // recycled particle
    assert(draw(5,.1f,82)==82);  // teleport
    assert(draw(7,.2f,86)==86);  // missing frame
    assert(draw(7,.21f,88)==88); // already moving
    ++system.generation;
    assert(draw(8,.22f,91)==91);
    assert(draw(9,.24f,95)==92);
    original[0]=2;
    assert(draw(10,.26f,99)==99);
    original[0]=1;
    store(out,40,live);
    store(out,48,live+256);
    assert(draw(10,.26f,99)==99);
    store(out,40,copy);
    store(out,48,copy+256);
    store(out,24,256);
    assert(draw(10,.26f,99)==99);
    assert(p::Overlaps(copy,128,copy+16,64) && p::Overlaps(copy+32,128,copy,128));
    assert(!p::Overlaps(copy,128,copy+128,128));
    alignas(16) BYTE component[0x6B0]{};
    system.component=component;
    system.proxy=component;
    store(instance,0x18,component);
    store(out,24,260);
    store(out,8,2);
    p::current.items[0]=system;
    p::current.count=1;
    p::active.store(true);
    p::Adjust(instance,out,2,p::frameNumber.load()-1);
    assert(Interpolation::Field<float>(copy+128,16)==99);
    p::Adjust(instance,out,2,p::frameNumber.load());
    assert(Interpolation::Field<float>(copy+128,16)==99);
    store(component,0x6A0,component);
    p::Adjust(instance,out,2,p::frameNumber.load());
    assert(Interpolation::Field<float>(copy+128,16)==96);
    assert(Interpolation::Field<float>(live+128,16)==99);
    p::Reset();
    puts("Interpolation: independent particle copies, lifetime, skipped steps and pool reuse passed");
}
