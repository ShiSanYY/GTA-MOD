// Verified Xbox 1794606036 only. The game owns segment representation.
// Use its total and delta routines before the total-change callbacks.
namespace life {
constexpr U minimum=25;
struct Reserve {
    U capacity,count;
    void* segments;
    unsigned char opaque[0x28];
    float limit,unused,current;
};
static_assert(offsetof(Reserve,current)==0x40);
struct View {Reserve* pool;float rate;};
using Resolve=unsigned char*(*)(Ped*);
using Component=unsigned char*(*)(U);
using Total=float(*)(U,void*);
using Add=void(*)(Reserve*,float,U);
using Commit=void(*)(Reserve*,float,float,void*);
Resolve resolve=nullptr;
Component component=nullptr;
Total total=nullptr;
Add adjust=nullptr;
void* original=nullptr;
bool bound=false,installed=false;
struct Target { Reserve* pool;void* segments; };
SRWLOCK lock=SRWLOCK_INIT;
Target targets[2]{};
volatile LONG hits[2]{},misses[2]{};
void publish(U index,Reserve* pool,void* segments){
    AcquireSRWLockExclusive(&lock);
    targets[index]={pool,segments};
    ReleaseSRWLockExclusive(&lock);
}
void commit(Reserve* pool,float oldHP,float oldLimit,void* oldSegment){
    // Native callbacks may run off the script thread. No script natives,
    // logging, per-frame writes, or changes to unrelated energy reserves.
    int match=-1;
    AcquireSRWLockShared(&lock);
    for(int i=0;i<2;i++)if(pool && targets[i].pool==pool &&
        pool->segments==targets[i].segments){match=i;break;}
    if(match>=0 && pool->count>0 && pool->count<=5 && pool->limit>=minimum &&
       isfinite(oldHP) && oldHP>0 && oldLimit>=minimum){
        float value=total(pool->count,pool->segments);
        if(value>=0 && value<minimum && value<oldHP){
            adjust(pool,float(minimum)-value,0);
            float after=total(pool->count,pool->segments);
            if(after>=minimum)InterlockedIncrement(hits+match);
            else InterlockedIncrement(misses+match);
        }
    }
    ReleaseSRWLockShared(&lock);
    reinterpret_cast<Commit>(original)(pool,oldHP,oldLimit,oldSegment);
}
View inspect(Ped ped){
    if(!bound)return {};
    __try {
        auto entity=resolve(&ped);
        if(!entity)return {};
        auto c=component(*reinterpret_cast<U*>(entity+0x9c));
        if(!c)return {};
        auto h=*reinterpret_cast<unsigned char**>(c+0x20);
        if(!h)return {};
        auto pool=*reinterpret_cast<Reserve**>(h+0x68);
        if(!pool || !pool->segments || !pool->count || pool->count>5 ||
           !isfinite(pool->limit)||!isfinite(pool->current))return {};
        return {pool,*reinterpret_cast<float*>(h+0x7c)};
    } __except(EXCEPTION_EXECUTE_HANDLER){return {};}
}
void init(){
    size_t size=0;
    auto base=static_cast<unsigned char*>(getGameImage(&size));
    if(!base || size!=0xB06D000)return;
#define SIG(name,addr,...) constexpr U name##Rva=addr; constexpr unsigned char name##Bytes[]={__VA_ARGS__};
#include "reserve.inc"
#undef SIG
    __try {
#define SIG(name,addr,...) if(memcmp(base+name##Rva,name##Bytes,sizeof name##Bytes)){trace("reserve signature mismatch " #name);return;}
#include "reserve.inc"
#undef SIG
    } __except(EXCEPTION_EXECUTE_HANDLER){trace("reserve layout unavailable");return;}
#ifdef IV_SIM
    HMODULE simulator=GetModuleHandleW(L"ViceHook.dll");
    resolve=reinterpret_cast<Resolve>(reinterpret_cast<void*>(GetProcAddress(simulator,"simResolve")));
    component=reinterpret_cast<Component>(reinterpret_cast<void*>(GetProcAddress(simulator,"simComponent")));
    total=reinterpret_cast<Total>(reinterpret_cast<void*>(GetProcAddress(simulator,"simTotal")));
    adjust=reinterpret_cast<Add>(reinterpret_cast<void*>(GetProcAddress(simulator,"simAdd")));
    if(!resolve || !component || !total || !adjust)return;
#else
    resolve=reinterpret_cast<Resolve>(base+resolveRva);
    component=reinterpret_cast<Component>(base+componentRva);
    total=reinterpret_cast<Total>(base+totalRva);
    adjust=reinterpret_cast<Add>(base+addRva);
#endif
    // The compatibility DLL exports a non-functional hookInstall. VISE owns
    // this registration and removes it before the plugin shutdown callback.
    static_assert(sizeof commitBytes<=VISE_HOOK_MAX_EXPECTED_BYTES);
    const auto* api=host;
    int32_t available=0;
    if(!api || api->query_capability(api->ctx,{"hooks",5},&available)!=VISE_OK || !available){
        trace("VISE hooks unavailable");return;
    }
    vise_hook_desc_v1 desc{};
    desc.size=sizeof desc;
    desc.target_rva=commitRva;
    desc.detour=reinterpret_cast<void*>(commit);
    desc.original=&original;
    desc.expected=commitBytes;
    desc.expected_len=sizeof commitBytes;
    vise_handle_t handle{};
    auto status=api->register_hook(api->ctx,&desc,&handle);
    for(int attempt=0;status==VISE_ERR_UNAVAILABLE && attempt<3;++attempt){
        scriptWait(0);
        if(host!=api)return;
        status=api->register_hook(api->ctx,&desc,&handle);
    }
    installed=status==VISE_OK && vise_handle_valid(handle) && original;
    bound=installed;
    if(!installed)trace("VISE reserve registration failed (%s)",vise_status_name(status));
    trace("reserve callback=%d floor=%u",int(installed),minimum);
}
// The native reserve limit alone did not prevent fatal falls. Only take
// ownership of a damageable actor during a high descent, never while seated.
struct FallGuard {
    bool engaged=false,owned=false;
    // A climb can hide the beginning of a drop. Remaining height alone
    // missed both 0.2.3 traces (14.86 m and 4.49 m, already below -11 m/s).
    static constexpr float fastDescent=-9.f;
    static constexpr U landingMs=600,impactMs=1300;
    U lastAir=0;
    bool reported=false;
    void release(Actor a){
        if(owned){
            // A failed unrelated read must not leave our temporary immunity behind.
            bool priorFault=callFault;
            callFault=false;
            if(a.present() && !api::canDamage(a.ped) && !callFault){
                api::setDamage(a.ped,1u);
                trace("%s fall guard release damageable=%u",a.label(),api::canDamage(a.ped));
            }
            callFault=callFault || priorFault;
        }
        *this={};
    }
    void update(Actor a,U hp){
        Ped p=a.ped;
        if(api::vehicle.operator()<Ped>(p,0u) || api::enter(p) || api::swim(p)){
            release(a);return;
        }
        bool falling=api::fall(p)!=0;
        bool air=falling || api::inAir(p);
        float vz=api::velocity.operator()<Point>(p,0xffffffffu).z;
        bool fast=isfinite(vz) && vz<=fastDescent;
        if(callFault)return;
        if(!engaged && !air && !fast){reported=false;return;}
        U now=api::timer();
        if(engaged){
            if(owned && api::canDamage(p)){
                owned=false;
                trace("%s fall guard changed externally",a.label());
            }
            if(air || fast)lastAir=now;
            else if(now-lastAir>=landingMs && (now-lastAir>=impactMs || !api::ragdoll(p))){
                trace("%s landing hp=%u since_air_ms=%u owned=%d",a.label(),hp,now-lastAir,int(owned));
                release(a);
            }
            return;
        }
        float height=api::height.operator()<float>(p,0u);
        float limit=api::fallLimit.operator()<float>(p);
        if(!reported && (falling || vz<-4.f)){
            trace("%s descent hp=%u height=%.2f limit=%.2f vz=%.2f falling=%d",
                  a.label(),hp,height,limit,vz,int(falling));
            reported=true;
        }
        bool high=air && isfinite(height) && isfinite(limit) && limit>0 && height>=limit &&
                  (falling || (isfinite(vz) && vz<-4.f));
        if((!fast && !high) || callFault)return;
        bool allowed=api::canDamage(p)!=0;
        if(callFault)return;
        engaged=true;lastAir=now;
        if(allowed){
            api::setDamage(p,0u);
            owned=!api::canDamage(p);
            if(callFault){
                // The actor was damageable immediately before our write.
                api::setDamage(p,1u);
                owned=false;
            }
        }
        trace("%s fall guard hp=%u height=%.2f limit=%.2f vz=%.2f prior=%d owned=%d trigger=%s air=%d",
              a.label(),hp,height,limit,vz,int(allowed),int(owned),fast?"speed":"height",int(air));
    }
};
struct Life {
    FallGuard guard{};
    Actor actor{};
    Reserve* pool=nullptr;
    void* segments=nullptr;
    float prior=0;
    bool changed=false;
    U last=0;
    bool warned=false;
    void release(U slot){
        publish(slot,nullptr,nullptr);
        if(actor && actor.present() && api::dead(actor.ped))
            trace("%s dead cause=%08X last_hp=%u fall_guard=%d",actor.label(),
                  api::cause(actor.ped),last,int(guard.owned));
        guard.release(actor);
        if(changed && actor.present()){
            auto v=inspect(actor.ped);
            if(v.pool==pool && v.pool && v.pool->segments==segments && v.rate==0.f)
                api::regen(actor.ped,prior);
        }
        *this={};
    }
    void update(U slot,Actor a){
        if(!(actor==a))release(slot);
        if(!a || callFault || !bound)return;
        U hp=api::health(a.ped),max=api::maxHealth(a.ped);
        auto v=inspect(a.ped);
        if(!v.pool || !hp || max<=minimum || max>10000 || callFault ||
           fabsf(v.pool->current-float(hp))>1.01f || fabsf(v.pool->limit-float(max))>1.01f){
            if(actor || !warned)trace("%s reserve unverified hp=%u max=%u",a.label(),hp,max);
            warned=true;
            if(actor)release(slot);
            return;
        }
        if(pool && (v.pool!=pool || v.pool->segments!=segments))release(slot);
        if(!actor){
            actor=a;pool=v.pool;segments=pool->segments;
            if(installed)publish(slot,pool,segments);
            prior=v.rate;
            if(isfinite(prior) && prior>0 && prior<=10){
                api::regen(a.ped,0.f);
                View after=inspect(a.ped);
                changed=after.pool==pool && after.rate==0.f;
            }
            trace("%s HP=%u/%u reserve=%d regen=%.2f off=%d",a.label(),hp,max,
                  int(installed),prior,int(changed || prior==0.f));
        }else if(changed && v.rate!=0.f){
            changed=false;trace("%s regen changed externally",a.label());
        }
        guard.update(a,hp);
        LONG protectedCount=InterlockedExchange(hits+slot,0);
        LONG failed=InterlockedExchange(misses+slot,0);
        if(last!=hp || protectedCount || failed)
            trace("%s hp=%u/%u critical_clamps=%ld missed=%ld",a.label(),hp,max,protectedCount,failed);
        if(hp<minimum && hp!=last && !api::dead(a.ped) && !callFault){
            api::setHp(a.ped,minimum,Ped{},1u,1u);
            trace("%s live floor correction from=%u",a.label(),hp);
        }
        last=hp;
    }
};
Life actors[2]{};
void clear(){for(U i=0;i<2;i++)actors[i].release(i);}
void tick(){
    if(api::loading() || api::switching() || callFault){clear();return;}
    U id=api::index();
    Actor main=identity(false,id),other=identity(true,id);
    if(main && other && (main.name==other.name || main.ped==other.ped))other={};
    for(U i=0;i<2;i++){
        U name=i?Lucia:Jason;
        actors[i].update(i,main.name==name?main:other.name==name?other:Actor{});
    }
}
}
