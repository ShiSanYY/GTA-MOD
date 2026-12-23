#include "bridge.hpp"
namespace iv {
constexpr U Jason=0x072B3FF4, Lucia=0xD058819F;
// Native mission request. No animation, body part or blackboard gate selection.
constexpr float severe=1.f;
constexpr U leadMs=3000;
constexpr U requestKey=0x1EEB4836, resultKey=0xFAE7D49C, motionKey=0x739C90E9;
struct Actor {
    Ped ped;
    U name;
    L model;
    explicit operator bool() const {return bool(ped);}
    bool operator==(Actor x) const {
        return x.ped==ped && x.name==name && x.model==model;
    }
    const char* label() const {return name==Jason?"Jason":"Lucia";}
    bool present() const {return ped && api::exists(ped) && api::model.operator()<L>(ped)==model;}
};
Actor identity(bool ai,U index){
    if(ai && !api::hasPartner())return {};
    Ped p=(ai?api::partner:api::player).operator()<Ped>();
    if(!p || !api::exists(p)||api::dead(p))return {};
    U id=ai?api::partnerName():api::playerName(index);
    if(id!=Jason && id!=Lucia)return {};
    L model=api::model.operator()<L>(p);
    return model?Actor{p,id,model}:Actor{};
}
#include "health.hpp"
// Health follows the actor independently. No vehicle, seat or riding poses.
const char* excluded(Actor a){
    if(!a)return "identity";
    Ped p=a.ped;
    if(api::enter(p))return "entering";
    if(api::vehicle.operator()<Ped>(p,0u))return "vehicle";
    if(api::swim(p))return "swimming";
    if(api::climb(p))return "climbing";
    if(api::ragdoll(p))return "ragdoll";
    if(api::fall(p))return "falling";
    if(!api::foot(p))return "off-foot";
    return nullptr;
}
enum Motion {Other,Idle,Walk,Run,Sprint};
Motion motion(Ped p){
    if(api::sprint(p))return Sprint;
    if(api::run(p))return Run;
    if(api::walk(p))return Walk;
    return api::still(p)?Idle:Other;
}
#include "arms.hpp"
// Read both sections to avoid taking over mission-owned injury state.
struct ForeignInjury {
    U script,normal;
    bool empty() const {return !script && !normal;}
    static ForeignInjury read(Ped p){
        constexpr U key=0xAC181C79;
        return {api::readScript(p,key),api::readBool(p,key)};
    }
};
struct Probe {
    float request,result;
    U type;
    bool valid() const {return isfinite(request) && isfinite(result);}
};
Probe probe(Ped p){
    return {api::requestFloat.operator()<float>(p,requestKey),
            api::resultFloat.operator()<float>(p,resultKey),api::motionHash(p,motionKey)};
}
const char* typeLabel(U type){
    switch(type){
    case 0xE04AF11C:return "injured";
    case 0x4F485502:return "normal";
    case 0x8D74B6CA:return "crit_injured";
    case 0xA7BA797A:return "injured_prone";
    case 0x74A0BCB7:return "stealth";
    case 0x391DE9E0:return "cautious";
    case 0x57779727:return "combat";
    default:return "unknown";
    }
}
struct Clip { U hero; Motion gait; U dict,clip; const char *name,*part; };
constexpr Clip clips[]={
#include "clips.inc"
};
// The native tests a candidate pair. Negative results do not rule out
// locomotion blends. Do not scan every dictionary on each sample.
struct ClipScan {
    Motion last=Other;
    U cursor=0,misses=0;
    const Clip* hit=nullptr;
    bool unrecognized=false;
    void sample(Actor a,Motion m){
        if(m==Sprint)m=Run;
        if(last!=m){*this={};last=m;}
        if(m==Other)return;
        U budget=3;
        if(hit){
            if(api::playingClip(a.ped,hit->dict,hit->clip,1u))return;
            trace("%s prior clip no longer matched %08X/%08X",a.label(),hit->dict,hit->clip);
            --budget;hit=nullptr;cursor=0;misses=0;
        }
        constexpr U count=sizeof(clips)/sizeof(clips[0]);
        for(U visited=0;visited<count && budget;++visited){
            const Clip& c=clips[cursor];
            cursor=(cursor+1)%count;
            if(c.hero!=a.name || c.gait!=m)continue;
            --budget;
            if(api::playingClip(a.ped,c.dict,c.clip,1u)){
                hit=&c;unrecognized=false;
                trace("%s clip=MATCH %s / %s [%08X/%08X]",a.label(),c.name,c.part,c.dict,c.clip);
                return;
            }
            ++misses;
        }
        if(!unrecognized){
            U total=0;
            for(const Clip& c:clips)if(c.hero==a.name && c.gait==m)++total;
            if(misses>=total){
                trace("%s clip=UNIDENTIFIED candidates=%u",a.label(),total);
                unrecognized=true;
            }
        }
    }
};
struct Slot {
    Actor actor{};
    ClipScan scan{};
    enum class State { Ready, Requested, Yielded };
    State state=State::Ready;
    bool requested() const {return state==State::Requested;}
    U lastLog=0;
    Probe previous{};
    Motion lastMotion=Other;
    void release(const char* reason){
        if(!requested())return;
        state=State::Yielded;
        if(!actor.present()){trace("%s entity gone",actor.label());return;}
        Ped p=actor.ped;
        // Never clear a replacement request or change a naturally computed result.
        const float current=api::requestFloat.operator()<float>(p,requestKey);
        if(!callFault && current==severe)api::injure(p,0u,severe);
        trace("%s release=%s request_before=%.3f request_after=%.3f",actor.label(),reason,
              current,api::requestFloat.operator()<float>(p,requestKey));
    }
    void reset(const char* reason){
        release(reason);*this={};
    }
    void update(Actor a,bool ai,Motion m,U now){
        if(!(a==actor))reset("entity");
        // Only Jason opts into the pose, whether controlled or accompanying Lucia.
        // life::tick still protects both characters independently of this slot.
        if(!a || a.name!=Jason)return;
        U hp=api::health(a.ped),maximum=api::maxHealth(a.ped);
        if(!hp || !maximum || L(hp)*100>=L(maximum)*95 || callFault){
            if(actor)reset("recovered");
            return;
        }
        actor=a;
        if constexpr(diagnostic)scan.sample(a,m);
        if(state==State::Yielded || callFault)return;
        Ped p=a.ped;
        auto b=ForeignInjury::read(p);
        Probe f=probe(p);
        if(callFault || !f.valid()){release("invalid read");state=State::Yielded;return;}
        if(requested() && (!b.empty() || f.request!=severe)){
            trace("%s external change flag=%u/%u request=%.3f result=%.3f, yielding",
                  a.label(),b.script,b.normal,f.request,f.result);
            release("external");return;
        }
        // One persistent request across idle, walk, run and sprint. The
        // engine selects and blends poses and may temporarily suppress them.
        const bool first=!requested();
        if(first){
            trace("%s role=%s baseline flag=%u/%u request=%.3f result=%.3f type=%08X hp=%u max=%u",
                  a.label(),ai?"AI":"player",b.script,b.normal,f.request,f.result,f.type,hp,maximum);
            if(!b.empty() || f.request!=0.f){
                trace("%s occupied, skipped",a.label());state=State::Yielded;return;
            }
            api::injure(p,1u,severe);
            f=probe(p);
            if(callFault || f.request!=severe){
                trace("%s severe request not confirmed",a.label());
                state=State::Yielded;return;
            }
            state=State::Requested;
            b=ForeignInjury::read(p);
            if(!b.empty() || !f.valid() || callFault){
                release("external during request");return;
            }
            trace("%s severe request=%.3f result=%.3f native selection",a.label(),f.request,f.result);
        }
        if(first || (diagnostic && now-lastLog>=2000) || (now-lastLog>=250 &&
           ((diagnostic && m!=lastMotion) || f.type!=previous.type || fabsf(f.result-previous.result)>.05f))){
            static constexpr const char* names[]={"other","idle","walk","run","sprint"};
            trace("%s %s request=%.3f result=%.3f type=%08X(%s) speed=%.2f",a.label(),names[m],
                  f.request,f.result,f.type,typeLabel(f.type),api::speed.operator()<float>(p));
            previous=f;lastMotion=m;lastLog=now;
        }
    }
};
struct Trial {
    Slot main{},other{};
    ClipScan baseline{};
    SwingProbe arms{};
    Actor candidate{};
    Point previous{};
    U since=0,last=0;
    bool active=false,disabled=false;
    const char* gate=nullptr;
    void report(const char* why){
        if(gate && !strcmp(gate,why))return;
        gate=why;trace("gate=%s",why);
    }
    void stop(const char* reason){
        if(active)trace("end %s reason=%s",candidate.label(),reason);
        main.reset(reason);other.reset(reason);
        active=false;candidate={};arms={};
    }
    void tick(){
        int flag=mission.read();
        if(flag!=0 && flag!=1){disabled=true;trace("invalid mission flag, disabled");stop("flag");return;}
        const char* reason=flag?"mission":api::loading()?"loading":api::switching()?"switching":
            !gameInView()?"background":!api::visible()?"fade":api::paused()?"paused":!api::camera()?"camera":nullptr;
        if(reason){report(reason);stop(reason);return;}
        U id=api::index();
        if(!api::playing(id)){report("control");stop("control");return;}
        Actor a=identity(false,id);
        if(const char* why=excluded(a)){
            report(why);stop(why);return;
        }
        report("foot");
        Point at=api::coords.operator()<Point>(a.ped,0u);
        if(!isfinite(at.x)||!isfinite(at.y)||!isfinite(at.z)){stop("position");return;}
        U now=api::timer();
        if(candidate){
            float x=previous.x-at.x,y=previous.y-at.y,z=previous.z-at.z;
            if(!(candidate==a)||now-last>2000 || x*x+y*y+z*z>2500.f)stop("switch/time/teleport");
        }
        last=now;previous=at;
        Motion m=motion(a.ped);
        if(callFault){stop("read");return;}
        if(!active){
            if(m==Other){candidate={};return;}
            if(!candidate){since=now;candidate=a;baseline={};trace("%s foot, arming",a.label());}
            if(now-since<leadMs){if constexpr(diagnostic)baseline.sample(a,m);return;}
            active=true;trace("begin %s continuous",a.label());
        }
        Actor b=identity(true,id);
        if(b && (b.name==a.name || b.ped==a.ped))b={};
        const char* why=excluded(b);
        if(callFault){stop("read");return;}
        main.update(a,false,m,now);
        if constexpr(diagnostic)arms.sample(a,m,main.requested(),now);
        if(!callFault){
            if(why)other.reset(why);
            else other.update(b,true,motion(b.ped),now);
        }
    }
};
Trial trial{};
void cleanup(){life::clear();trial.stop("unload");}
void run(){
    bool enabled=ready();
    if(enabled){
        life::init();
        enabled=life::installed;
        if(enabled)trace("0.3.1 ready. VISE reserve active, floor=25, Jason only below 95% severe injury 1.0.");
        else trace("reserve unavailable, plugin disabled");
    }
    for(;;){
        if(enabled && host){
            life::tick();
            if(!callFault)trial.tick();
            if(callFault || trial.disabled){
                life::clear();trial.stop("disabled");enabled=false;
                trace(callFault?"native result unavailable, disabled":"injury state stopped");
            }
        }
        scriptWait(enabled?100:10000);
    }
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){
    if(!info)return VISE_ERR_INVALID_ARG;
    if(!vise_host_compatible(api))return VISE_ERR_ABI_MISMATCH;
    if(!api->query_capability || !api->register_hook)return VISE_ERR_NOT_SUPPORTED;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,{"InjuryVisualization",19},{"0.3.1",5},{"Local",5}};
    iv::host=api;
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){
    // Native state restoration runs on the registered ViceHook unload handler.
    iv::host=nullptr;
}
extern "C" BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        iv::unloadHandlerRegister(self,iv::cleanup);
        iv::scriptRegister(self,iv::run);
    }else if(reason==DLL_PROCESS_DETACH)iv::scriptUnregister(self);
    return TRUE;
}
