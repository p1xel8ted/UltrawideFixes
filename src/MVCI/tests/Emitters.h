#pragma once
#include <cassert>

static void CheckEmitters()
{
    namespace ip = Interpolation;
    namespace em = Interpolation::Emitters;
    namespace pt = Interpolation::Particles;
    BYTE* savedBase = g_base;
    DWORD savedSize = g_imageSize;
    Target savedShot = em::Projectile, savedEffect = em::Effect;
    Target savedRender = ip::Render, savedDirty = ip::Dirty;
    Target savedTick = pt::Tick, savedUpload = Pose::Dirty;
    bool savedReady = pt::ready.load();

    alignas(16) BYTE image[0x1000]{}, visual[0x400]{}, shots[0x450]{}, effects[0x580]{};
    alignas(16) BYTE shot[0x5B0]{}, effect[0x600]{}, core[0xB00]{}, spark[0xB00]{};
    alignas(16) BYTE discarded[0x600]{}, unused[0xB00]{};
    auto ptr = [](BYTE* object, int off, BYTE* value) { memcpy(object+off,&value,sizeof value); };
    g_base = image;
    g_imageSize = sizeof image;
    em::Projectile = {"shot tick","90",false,image+1,1};
    em::Effect = {"effect tick","90",false,image+2,1};
    ip::Render = {"render","90",false,image+3,1};
    static int queues, uploads;
    ip::Dirty.at = (BYTE*)+[](BYTE*) { ++queues; };
    Pose::Dirty.at = (BYTE*)+[](BYTE*) { ++uploads; };
    pt::Tick = {"particle tick","90",false,image+4,1};
    pt::ready.store(true);
    ptr(image+0x800,0x2D8,pt::Tick.at);
    ptr(image,0x3E8,em::Projectile.at);
    ptr(image+0x400,0x3E8,em::Effect.at);
    ptr(image+0x800,0x5F0,ip::Render.at);
    ptr(shots,0,image);
    ptr(effects,0,image+0x400);
    ptr(visual,0x3D0,shots);
    ptr(visual,0x3C8,effects);
    ptr(shots,0x408,visual);
    ptr(effects,0x568,visual);
    for (BYTE* component : {core,spark,unused})
    {
        ptr(component,0,image+0x800);
        component[0xA8] = 3;
        component[0xAA] = 4;
        component[0x160] = 0x20;
        component[0x9AC] = 1;
        ptr(component,0xE8,visual);
        ptr(component,0x6A0,visual);
    }
    BYTE* list[] = {shot};
    ip::Array group{list,1,1}, groups{(BYTE**)&group,1,1};
    memcpy(shots+0x3E8,&groups,sizeof groups);
    ptr(shot,0x5A0,visual);
    ptr(shot,0x3E8,core);
    shot[0x428] = 1;

    // Slot 0 still looks live, but only slot 1 has its allocation bit set.
    ptr(discarded,0x5F0,visual);
    ptr(discarded,0x3E8,unused);
    BYTE* entries[] = {nullptr,discarded,nullptr,nullptr,effect,nullptr};
    ip::Array slots{entries,2,2};
    BYTE* map = effects+0x4B0;
    memcpy(map,&slots,sizeof slots);
    map[0x10] = 2;
    map[0x28] = 2;
    map[0x2C] = 128;
    ptr(effect,0x5F0,visual);
    ptr(effect,0x3E8,spark);

    ip::Frame output{};
    int step=0;
    auto update = [&](bool advance, bool blend = true) {
        output.count = queues = uploads = 0;
        if (advance) ++step;
        pt::Begin(step,.25f);
        em::Update(output,visual,advance,blend,.25f);
        pt::Publish();
    };
    em::Reset();
    update(true);
    assert(!queues && !output.count);
    assert(uploads==2 && pt::current.count==2);
    assert(pt::current.Find(core)->kind==ip::Kind::Projectile && pt::current.Find(spark)->kind==ip::Kind::Effect);
    assert(em::history[em::current].count==2 && !em::history[em::current].Find(unused));
    float x = 8, z = -4;
    memcpy(core+0x1A0,&x,4);
    memcpy(spark+0x1A8,&z,4);
    update(true);
    assert(queues==2 && output.count==2);
    assert(output.entries[0].mesh==core && output.entries[0].delta.x==-6);
    assert(output.entries[1].mesh==spark && output.entries[1].delta.z==3);
    assert(output.entries[0].kind==ip::Kind::Projectile && output.entries[1].kind==ip::Kind::Effect);
    assert(ip::Field<float>(core,0x1A0)==x && ip::Field<float>(spark,0x1A8)==z);

    // Repeat between battle steps, this time using external allocation bits.
    alignas(8) BYTE mask[32] = {2};
    ptr(map,0x20,mask);
    map[0x10] = 0;
    update(false);
    assert(queues==2 && output.count==2 && em::projectileQueued==2 && em::effectQueued==2);
    shot[0x42C]++;
    effect[0x468]++;
    update(true);
    assert(!output.count && queues==2);
    memset(core+0x1A0,0,4);
    memset(spark+0x1A8,0,4);
    update(true);
    assert(output.count==2);
    update(false,false);
    assert(!output.count && queues==2);
    assert(uploads==2 && !pt::current.count);
    update(true);
    assert(!output.count && !queues);
    memcpy(core+0x1A0,&x,4);
    update(false);
    assert(!output.count && !queues);

    // Canceling effects can keep moving. When either actor stops updating,
    // send the real transform once and discard the previous sample.
    effect[0x540] = 1;
    memcpy(spark+0x1A8,&z,4);
    memset(core+0x1A0,0,4);
    update(true);
    assert(output.count==2 && queues==2);
    effect[0x467] = 4;
    shot[0x428] = 0;
    update(true);
    assert(!output.count && queues==2 && !em::history[em::current].count);
    assert(uploads==2 && !pt::current.count);
    effect[0x467] = 0;
    for (BYTE state=2; state<=4; ++state)
    {
        effect[0x540] = state;
        update(true);
        assert(!output.count && !queues && !em::history[em::current].count);
        assert(!uploads && !pt::current.count);
    }
    effect[0x540] = 0;
    effect[0x563] = 1;
    update(true);
    assert(!em::history[em::current].count);
    effect[0x563] = 0;
    spark[0x7E8] = 1;
    update(true);
    assert(!em::history[em::current].count);
    spark[0x7E8] = 0;
    spark[0xAA] = 0;
    update(true);
    assert(!em::history[em::current].count);

    // The mesh slot uses the primitive path even with particle flags off.
    shot[0x428] = 1;
    core[0xAA] = 0;
    ptr(shot,0x3E8,nullptr);
    ptr(shot,0x3F0,core);
    update(true);
    assert(em::history[em::current].count==1 && em::history[em::current].Find(core));
    assert(!uploads && !pt::current.count);
    memcpy(core+0x1A0,&x,4);
    update(true);
    assert(queues==1 && output.count==1 && output.entries[0].kind==ip::Kind::Projectile);
    spark[0xAA] = 4;
    em::Projectile.matches = 2;
    em::Effect.matches = 0;
    update(true);
    assert(!em::history[em::current].count);
    em::Projectile.matches = em::Effect.matches = 1;
    ptr(shot,0x5A0,nullptr);
    map[0x28] = 3;
    update(true);
    assert(!em::history[em::current].count);
    em::Reset();
    pt::Reset();
    pt::ready.store(savedReady);
    pt::Tick = savedTick;
    Pose::Dirty = savedUpload;
    em::Projectile = savedShot;
    em::Effect = savedEffect;
    ip::Render = savedRender;
    ip::Dirty = savedDirty;
    g_base = savedBase;
    g_imageSize = savedSize;
    puts("Interpolation: shots, sparse effects, pool reuse, reset and invalid ownership passed");
}
