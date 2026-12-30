#pragma once
#include <DirectXMath.h>
#include <atomic>
#include <intrin.h>
#include <memory>
#include <new>

namespace Pose
{
using namespace DirectX;

// The GPU upload allocates its own reference-to-local matrix array. The
// same builder is used elsewhere, so check both the call and its return.
static Target Skin = { "skin matrices", "4C 8B DC 53 41 54 41 56 48 81 EC 20 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 98 00 00 00 4C 8B A2 20 08 00 00 4C 8B F1" };
static Target Upload = { "GPU pose upload", "49 8B 85 A0 06 00 00 48 85 C0 48 8D 90 08 02 00 00 48 0F 44 D1 48 8D 4F 08 48 89 54 24 20 49 8B D5 E8 ? ? ? ? 44 8B 4F 28 48 8D 4F 18 4D 8B C7 49 8B D5" };
static Target Bones = { "skin bone indices", "48 8B 13 4C 8B E8 41 8B 8C 24 68 02 00 00 33 DB 48 8B 3C FA 41 39 4E 08" };
static Target Bind = { "inverse reference pose", "49 8B 84 24 60 02 00 00 FF C3 49 8B 0E 0F 28 14 02 0F 28 7C 11 10 44 0F 28 D2 0F 28 34 11" };
static Target Dirty = { "queue skeletal pose", "8B 91 A8 00 00 00 8B C2 83 E0 03 3C 03 75 0F 0F BA EA 07 89 91 A8 00 00 00 E9 ? ? ? ? C3" };

constexpr int MaxBones = 2048;
constexpr int MaxMeshes = 6 * 17;
using Matrix = XMFLOAT4X4A;
static std::atomic<bool> ready{false};

template<class T> struct List
{
    T* data;
    int count, capacity;
    bool Valid(int maximum) const
    {
        return data && !(uintptr_t(data) % alignof(T)) && count>0 &&
            count<=maximum && count<=capacity && capacity<=maximum*4;
    }
};
using Indices = List<unsigned short>;
using Matrices = List<Matrix>;

template<class T> static T Read(const BYTE* data, int offset)
{
    T value;
    memcpy(&value,data+offset,sizeof value);
    return value;
}

struct Transform
{
    XMFLOAT3 position, scale;
    XMFLOAT4 rotation;
};

static bool ValidMatrix(const XMMATRIX& m)
{
    if (XMMatrixIsNaN(m) || XMMatrixIsInfinite(m)) return false;
    return XMVectorGetW(m.r[0])==0 && XMVectorGetW(m.r[1])==0 &&
        XMVectorGetW(m.r[2])==0 && fabsf(XMVectorGetW(m.r[3])-1.f)<.00001f;
}

// Skin matrices include the inverse bind pose. Remove it before blending
// so rotations pivot about the bone, including on meshes with shared poses.
static bool Decode(const XMMATRIX& inverseBind, const XMMATRIX& skin, Transform& out)
{
    if (!ValidMatrix(skin) || !ValidMatrix(inverseBind)) return false;
    if (!(fabsf(XMVectorGetX(XMMatrixDeterminant(inverseBind))) > 1.e-8f)) return false;
    XMMATRIX pose = XMMatrixInverse(nullptr,inverseBind) * skin;
    if (XMMatrixIsNaN(pose) || XMMatrixIsInfinite(pose)) return false;
    // Use a stable axis for reflected transforms when the largest scale
    // changes. A hidden bone can have a zero scale, which must stay hidden.
    bool reflected = XMVectorGetX(XMMatrixDeterminant(pose))<0;
    if (reflected) pose.r[0] = XMVectorNegate(pose.r[0]);
    XMVECTOR s, q, t;
    if (!XMMatrixDecompose(&s,&q,&t,pose) ||
        !XMVector3Greater(s,XMVectorReplicate(.0001f)) ||
        !XMVector3Less(s,XMVectorReplicate(256.f)) ||
        !XMVector3Less(XMVectorAbs(t),XMVectorReplicate(10000.f)) ||
        !XMVector4NearEqual(XMVector4LengthSq(q),XMVectorReplicate(1.f),XMVectorReplicate(.001f))) return false;
    XMStoreFloat3(&out.position,t);
    XMStoreFloat3(&out.scale,s);
    if (reflected) out.scale.x = -out.scale.x;
    XMStoreFloat4(&out.rotation,XMQuaternionNormalize(q));
    return true;
}

struct Joint
{
    Transform before, current;
    int step = -1;
    bool paired = false, renderDriven = false;

    bool Apply(Matrix& output, const Matrix& reference, int number, float fraction)
    {
        XMMATRIX skin = XMLoadFloat4x4A(&output);
        XMMATRIX inverseBind = XMLoadFloat4x4A(&reference);
        Transform sample;
        if (!Decode(inverseBind,skin,sample))
        {
            step = -1;
            paired = renderDriven = false;
            return false;
        }
        if (step!=number)
        {
            paired = !renderDriven && step>=0 && step==number-1;
            renderDriven=false;
            if (paired) before=current;
            step=number;
        }
        else if (memcmp(&current,&sample,sizeof sample))
        {
            // Cloth and secondary animation can already move on every
            // render. Wait for a stable simulation step before blending.
            renderDriven=true;
            paired=false;
        }
        current=sample;
        if (!paired || !(fraction>=0 && fraction<1) || !memcmp(&before,&current,sizeof current)) return false;
        XMVECTOR a=XMLoadFloat3(&before.position), b=XMLoadFloat3(&current.position);
        XMVECTOR p=XMLoadFloat3(&before.scale), r=XMLoadFloat3(&current.scale);
        if (before.scale.x*current.scale.x<=0 || !XMVector3NearEqual(a,b,XMVectorReplicate(80.f)))
            return false;
        XMVECTOR q=XMQuaternionSlerp(XMLoadFloat4(&before.rotation),XMLoadFloat4(&current.rotation),fraction);
        XMMATRIX pose=XMMatrixScalingFromVector(XMVectorLerp(p,r,fraction))*XMMatrixRotationQuaternion(q);
        pose.r[3]=XMVectorSetW(XMVectorLerp(a,b,fraction),1);
        XMMATRIX result=inverseBind*pose;
        if (!ValidMatrix(result)) return false;
        for (int j=0;j<4;++j)
        {
            if (XMVector4NearEqual(skin.r[j],result.r[j],XMVectorReplicate(.0001f))) continue;
            XMStoreFloat4x4A(&output,result);
            return true;
        }
        return false;
    }
};

struct Mesh
{
    BYTE *component, *asset, *proxy, *owner, *object;
    int fighter;
    bool eligible;
};
struct Frame
{
    int step;
    float fraction;
    int count = 0;
    Mesh items[MaxMeshes] = {};
    Frame(int number, float alpha) : step(number), fraction(alpha) {}
    void Add(BYTE* component, bool eligible, int fighter)
    {
        if (!ready.load() || count>=MaxMeshes || !component || (uintptr_t(component)&7) || unsigned(fighter)>=6) return;
        for (int i=0;i<count;++i) if (items[i].component==component) return;
        if ((Read<unsigned>(component,0xA8)&0x1023)!=3 || !Read<BYTE*>(component,0xE8)) return;
        BYTE* owner=Read<BYTE*>(component,0xB0);
        BYTE* object=Read<BYTE*>(component,0x918);
        BYTE* asset=Read<BYTE*>(component,0x820);
        BYTE* proxy=Read<BYTE*>(component,0x6A0);
        if (!asset || !proxy || !owner || !object ||
            ((uintptr_t(asset)|uintptr_t(proxy)|uintptr_t(owner)|uintptr_t(object))&7)) return;
        items[count++]={component,asset,proxy,owner,object,fighter,eligible && step>=0 && fraction>=0 && fraction<=1};
    }
};

struct History
{
    std::unique_ptr<Joint[]> joints;
    const Matrix* bind = nullptr;
    const BYTE* model = nullptr;
    int lod = -1, count = 0;

    unsigned Blend(Matrices out, Matrices reference, const BYTE* level, int index,
                   Indices bones, Indices extra, int step, float fraction)
    {
        if (!out.Valid(MaxBones) || !reference.Valid(MaxBones) || reference.count!=out.count ||
            !bones.Valid(MaxBones) || (extra.count && !extra.Valid(MaxBones)) || !level || index<0 ||
            step<0 || !(fraction>=0 && fraction<=1)) return 0;
        size_t size=sizeof(Matrix)*out.count;
        uintptr_t source=uintptr_t(reference.data), dest=uintptr_t(out.data);
        if (dest-source<size || source-dest<size) return 0;
        for (Indices list : {bones,extra})
        {
            uintptr_t indices=uintptr_t(list.data);
            if (list.count && (indices-dest<size || dest-indices<sizeof(unsigned short)*list.count)) return 0;
        }
        if (!joints || count!=out.count || bind!=reference.data || model!=level || lod!=index)
        {
            joints.reset(new(std::nothrow) Joint[out.count]);
            if (!joints) return 0;
            count=out.count;
            bind=reference.data;
            model=level;
            lod=index;
        }
        // UE only initializes entries named by the LOD and optional extra
        // lists. Never inspect inactive entries or blend a shared index twice.
        bool used[MaxBones]={};
        unsigned changed=0;
        for (Indices list : {bones,extra})
            for (int n=0;n<list.count;++n)
            {
                int i=list.data[n];
                if (i>=count || used[i]) continue;
                used[i]=true;
                if (joints[i].Apply(out.data[i],reference.data[i],step,fraction)) ++changed;
            }
        return changed;
    }
};

static SRWLOCK lock = SRWLOCK_INIT;
static History history[MaxMeshes];
static Frame current(-1,0);
static std::atomic<bool> active{false};
static std::atomic<unsigned> generation{0};
static bool Active() { return active.load(); }

struct Sample { unsigned frame; int step; float fraction; unsigned changed; };
static struct
{
    unsigned frames, uploads, changed, count;
    Sample samples[6];
} stats;

static void (*original)(Matrices*,BYTE*,BYTE*,int,const Indices*);

static void Adjust(const void* caller, unsigned frame, Matrices* output, BYTE* component,
                   BYTE* resources, int lod, const Indices* extra)
{
    if (!Active() || !Upload.at || caller!=Upload.at+38 || !output || !resources || unsigned(lod)>=32) return;
    // Only inspect inputs the builder has just used, while UE still owns
    // this upload. Registration and history are shared with the game thread.
    AcquireSRWLockExclusive(&lock);
    if (frame!=generation.load())
    {
        ReleaseSRWLockExclusive(&lock);
        return;
    }
    for (int i=0;i<current.count;++i)
    {
        const Mesh& mesh=current.items[i];
        if (!mesh.eligible || mesh.component!=component) continue;
        if (mesh.asset!=Read<BYTE*>(component,0x820) || mesh.proxy!=Read<BYTE*>(component,0x6A0) ||
            mesh.object!=Read<BYTE*>(component,0x918) || mesh.owner!=Read<BYTE*>(component,0xB0)) break;
        List<BYTE*> levels=Read<List<BYTE*>>(resources,0);
        if (!levels.Valid(32) || lod>=levels.count || !levels.data[lod]) break;
        BYTE* level=levels.data[lod];
        unsigned changed=history[i].Blend(*output,Read<Matrices>(mesh.asset,0x260),level,lod,
            Read<Indices>(level,0x10),extra ? *extra : Indices{},current.step,current.fraction);
        ++stats.uploads;
        stats.changed+=changed;
        if (changed && (!stats.count || stats.samples[stats.count-1].frame!=stats.frames)
            && stats.count<_countof(stats.samples))
            stats.samples[stats.count++]={stats.frames,current.step,current.fraction,changed};
        break;
    }
    ReleaseSRWLockExclusive(&lock);
}

static void SkinHook(Matrices* output, BYTE* component, BYTE* resources, int lod, const Indices* extra)
{
    // Never apply a new registration to an upload that started in an old
    // frame. Do not hold the lock while UE allocates and fills the array.
    unsigned frame=generation.load();
    original(output,component,resources,lod,extra);
    Adjust(_ReturnAddress(),frame,output,component,resources,lod,extra);
}

static void Publish(const Frame& next)
{
    if (!ready.load()) return;
    bool queue[MaxMeshes]={};
    bool enabled=false;
    AcquireSRWLockExclusive(&lock);
    for (int i=0;i<next.count;++i)
    {
        const Mesh& mesh=next.items[i];
        if (i>=current.count || !mesh.eligible || !current.items[i].eligible ||
            current.items[i].component!=mesh.component || current.items[i].asset!=mesh.asset ||
            current.items[i].owner!=mesh.owner || current.items[i].object!=mesh.object ||
            current.items[i].proxy!=mesh.proxy || current.items[i].fighter!=mesh.fighter)
            history[i].joints.reset();
        enabled|=mesh.eligible;
        queue[i]=mesh.eligible;
        for (int j=0;j<current.count && !queue[i];++j)
            queue[i]=current.items[j].eligible && current.items[j].component==mesh.component;
    }
    current=next;
    ++stats.frames;
    ++generation;
    active.store(enabled);
    ReleaseSRWLockExclusive(&lock);
    // Dirty only components validated this frame, including one final
    // unmodified upload when a fighter leaves interpolation or hits pause.
    for (int i=0;i<next.count;++i)
        if (queue[i]) reinterpret_cast<void (*)(BYTE*)>(Dirty.at)(next.items[i].component);
}

static void Reset()
{
    AcquireSRWLockExclusive(&lock);
    active.store(false);
    ++generation;
    current=Frame(-1,0);
    for (auto& h : history) h.joints.reset();
    auto report=stats;
    stats={};
    ReleaseSRWLockExclusive(&lock);
    if (!report.frames) return;
    Log("Skeletal interpolation: %u GPU uploads, %u adjusted bones over %u renders",report.uploads,report.changed,report.frames);
    for (unsigned i=0;i<report.count;++i)
    {
        const auto& s=report.samples[i];
        Log("Skeletal interpolation: render %u, battle step %d, fraction %.3f, adjusted %u bones in one mesh",
            s.frame,s.step,s.fraction,s.changed);
    }
}

static bool ValidLayout(const Target& skin,const Target& bones,const Target& bind)
{
    return Found(skin) && Found(bones) && Found(bind) &&
        uintptr_t(bones.at)-uintptr_t(skin.at)<256 && uintptr_t(bind.at)-uintptr_t(bones.at)<2048;
}

static void Install()
{
    ready=InstallFeature("Skeletal interpolation", {
        Require("GPU matrix builder",CallsTarget(Upload,34,Skin)),
        Require("active bones and inverse bind matrices",ValidLayout(Skin,Bones,Bind)),
        Require(Dirty), Detour(Skin,&SkinHook,&original)
    });
}
}
