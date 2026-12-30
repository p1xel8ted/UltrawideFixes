#pragma once

static void CheckPoseLayout()
{
    BYTE image[4096]={};
    BYTE* saved=g_base;
    DWORD length=g_imageSize;
    g_base=image;
    g_imageSize=sizeof image;
    auto place=[](const Target& t,BYTE* at) {
        NativePattern pattern;
        assert(!ParsePattern(t,pattern));
        memcpy(at,pattern.bytes,pattern.length);
    };
    for (bool move : {false,true})
    {
        memset(image,0,sizeof image);
        BYTE* from=image+(move ? 512 : 32);
        BYTE* to=image+(move ? 64 : 256);
        place(Pose::Upload,from);
        place(Pose::Skin,to);
        place(Pose::Bones,to+88);
        place(Pose::Bind,to+132);
        auto check=[&](BYTE* destination, bool expected) {
            LONG call=LONG(destination-(from+38));
            memcpy(from+34,&call,sizeof call);
            Target a=Pose::Upload,b=Pose::Skin,c=Pose::Bones,d=Pose::Bind;
            for (Target* t : {&a,&b,&c,&d}) CountMatches(*t,image,image+sizeof image);
            assert((CallsTarget(a,34,b) && Pose::ValidLayout(b,c,d))==expected);
        };
        check(to,true);
        check(to+1,false);
        place(Pose::Bind,image+3300);
        check(to,false);
        to[132]=0;
        check(to,false);
        image[3300]=0;
        check(to,false);
        place(Pose::Bind,to+132);
        place(Pose::Skin,image+1500);
        check(to,false);
    }
    g_base=saved;
    g_imageSize=length;
}

static void CheckPose()
{
    CheckPoseLayout();
    using namespace DirectX;
    using Pose::Matrix;
    auto matrix=[](const XMMATRIX& value) {
        Matrix result;
        XMStoreFloat4x4A(&result,value);
        return result;
    };
    auto close=[](const Matrix& actual, const XMMATRIX& expected) {
        XMMATRIX a=XMLoadFloat4x4A(&actual);
        for (int row=0;row<4;++row)
            assert(XMVector4NearEqual(a.r[row],expected.r[row],XMVectorReplicate(.0003f)));
    };

    // An off-centre bind pose distinguishes a rotation about the joint
    // from blending the final skin matrices around the model origin.
    XMMATRIX bind=XMMatrixTranslation(-23,11,4)*XMMatrixRotationY(.6f);
    XMMATRIX from=XMMatrixRotationZ(XMConvertToRadians(170))*XMMatrixTranslation(1,2,3);
    XMMATRIX to=XMMatrixScaling(3,2,1)*XMMatrixRotationZ(XMConvertToRadians(-170))*XMMatrixTranslation(9,8,7);
    XMMATRIX halfway=XMMatrixScaling(2,1.5f,1)*XMMatrixRotationZ(XM_PI)*XMMatrixTranslation(5,5,5);
    Matrix reference[3]={matrix(bind),matrix(bind),matrix(bind)};
    Matrix output[3]={matrix(bind*from),matrix(bind*from),matrix(bind*from)};
    Matrix original[3];
    memcpy(original,reference,sizeof original);
    unsigned short ids[]={0,0}, extras[]={0,2};
    BYTE model{}, other{};
    Pose::History h;
    Pose::Matrices source={reference,3,3}, destination={output,3,3};
    Pose::Indices active={ids,2,2}, extra={extras,2,2};
    auto apply=[&](int step, float fraction, int lod=0) {
        return h.Blend(destination,source,&model,lod,active,extra,step,fraction);
    };
    assert(!apply(10,.5f));
    output[0]=output[2]=matrix(bind*to);
    assert(apply(11,.5f)==2);
    close(output[0],bind*halfway);
    close(output[1],bind*from);
    close(output[2],bind*halfway);
    assert(!memcmp(original,reference,sizeof original));
    output[0]=output[2]=matrix(bind*to);
    assert(apply(11,0)==2);
    close(output[0],bind*from);
    output[0]=output[2]=matrix(bind*to);
    assert(!apply(11,1));
    close(output[0],bind*to);
    assert(!h.Blend(source,source,&model,0,active,extra,12,.5f));
    assert(!h.Blend(destination,source,&model,0,{(unsigned short*)output,2,2},extra,12,.5f));
    assert(!h.Blend({reference+1,2,2},{reference,2,2},&model,0,active,extra,12,.5f));
    assert(!memcmp(original,reference,sizeof original));
    output[0]=output[2]=matrix(bind*from);
    assert(!apply(12,.5f,1));
    output[0]=output[2]=matrix(bind*to);
    assert(!apply(14,.5f,1));
    output[0]=output[2]=matrix(bind*from);
    assert(!h.Blend(destination,source,&other,1,active,extra,15,.5f));
    assert(!h.Blend(destination,{reference,3,2},&model,0,active,extra,16,.5f));
    assert(!h.Blend(destination,source,&model,0,{nullptr,2,2},extra,16,.5f));
    assert(!apply(17,NAN));

    // Singular and mirrored bones, an abrupt jump and a missing step
    // must not pass a hidden or stale pose to the next upload.
    Pose::Joint joint;
    Matrix identity=matrix(XMMatrixIdentity()), value=identity;
    assert(!joint.Apply(value,identity,0,.5f));
    value=matrix(XMMatrixScaling(0,0,0));
    assert(!joint.Apply(value,identity,1,.5f));
    close(value,XMMatrixScaling(0,0,0));
    value=matrix(XMMatrixScaling(-1,1,1));
    assert(!joint.Apply(value,identity,2,.5f));
    value=matrix(XMMatrixScaling(-2,3,1));
    assert(joint.Apply(value,identity,3,.5f));
    close(value,XMMatrixScaling(-1.5f,2,1));
    value=identity;
    assert(!joint.Apply(value,identity,4,.5f));
    value=matrix(XMMatrixTranslation(900,0,0));
    assert(!joint.Apply(value,identity,5,.5f));
    value._41=NAN;
    assert(!joint.Apply(value,identity,6,.5f));
    assert(std::isnan(value._41));

    Pose::Joint animated;
    value=identity;
    assert(!animated.Apply(value,identity,20,.25f));
    value=matrix(XMMatrixTranslation(4,0,0));
    assert(animated.Apply(value,identity,21,.25f));
    close(value,XMMatrixTranslation(1,0,0));
    for (int i=0;i<3;++i)
    {
        Matrix actual=matrix(XMMatrixTranslation(float(5+i),0,0));
        value=actual;
        assert(!animated.Apply(value,identity,21+i/2,.75f));
        assert(!memcmp(&value,&actual,sizeof value));
    }

    // Exercise registration independently from root movement. A live mesh
    // needs a final stock refresh, while departed components cannot be read.
    static int queued;
    auto oldDirty=Pose::Dirty.at;
    Pose::Dirty.at=(BYTE*)+[](BYTE*) { ++queued; };
    Pose::ready=true;
    alignas(16) BYTE component[0x920]={};
    auto add=[&](int step, bool enabled, int fighter) {
        Pose::Frame frame(step,.5f);
        frame.Add(component,enabled,fighter);
        frame.Add(component,enabled,fighter);
        Pose::Publish(frame);
        return frame.count;
    };
    assert(!add(1,true,0) && !Pose::Active());
    component[0xA8]=3;
    BYTE* ptr=component;
    for (int offset : {0xE8,0x6A0,0x820,0x918}) memcpy(component+offset,&ptr,sizeof ptr);
    assert(!add(2,true,0) && !queued);
    memcpy(component+0xB0,&ptr,sizeof ptr);
    assert(!add(2,true,6) && !queued);
    assert(add(3,true,0)==1 && Pose::Active() && queued==1);
    Pose::history[0].joints.reset(new Pose::Joint[1]);
    assert(add(4,true,1)==1 && !Pose::history[0].joints && queued==2);
    assert(add(5,false,1)==1 && !Pose::Active() && queued==3);
    assert(add(6,false,1)==1 && queued==3);
    assert(add(7,true,1)==1 && queued==4);
    BYTE upload[64]={}, level[32]={};
    BYTE* levels[]={level};
    Pose::List<BYTE*> resource={levels,1,1};
    memcpy(level+0x10,&active,sizeof active);
    memcpy(component+0x260,&source,sizeof source);
    auto oldUpload=Pose::Upload.at;
    Pose::Upload.at=upload;
    auto adjust=[&](int offset,unsigned generation,int lod) {
        Pose::Adjust(upload+offset,generation,&destination,component,(BYTE*)&resource,lod,&extra);
    };
    output[0]=output[2]=matrix(bind*from);
    unsigned frame=Pose::generation.load();
    adjust(38,frame,0);
    assert(Pose::stats.uploads==1);
    assert(add(8,true,1)==1 && queued==5);
    output[0]=output[2]=matrix(bind*to);
    adjust(38,frame,0);
    frame=Pose::generation.load();
    adjust(37,frame,0);
    adjust(38,frame,-1);
    adjust(38,frame,1);
    component[0x6A0]^=8;
    adjust(38,frame,0);
    component[0x6A0]^=8;
    assert(Pose::stats.uploads==1);
    close(output[0],bind*to);
    adjust(38,frame,0);
    close(output[0],bind*halfway);
    assert(Pose::stats.uploads==2 && Pose::stats.changed==2);
    assert(!memcmp(original,reference,sizeof original));
    Pose::Upload.at=oldUpload;
    Pose::Publish(Pose::Frame(-1,0));
    assert(!Pose::Active() && queued==5);
    Pose::Reset();
    Pose::ready=false;
    Pose::Dirty.at=oldDirty;
    puts("Skeletal interpolation: bind pivot, quaternion, scale, hidden bones, LOD, slot changes and restore passed");
}
