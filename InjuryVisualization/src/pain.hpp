// Three post-hospital dictionaries, one measured variant per gait.
// Reuse on Lucia is an isolated compatibility trial.
constexpr const Clip* findPain(Motion gait,U part){
    for(const auto& c:clips)if(c.hero==Jason && c.gait==gait && c.clip==part)return &c;
    return nullptr;
}
constexpr auto idlePain=findPain(Idle,0xA4E80522);
constexpr auto walkPain=findPain(Walk,0xB58CADAE);
constexpr auto runPain=findPain(Run,0xB58CADAE);
static_assert(idlePain->dict==0x9C69E9F7 && walkPain->dict==0x09287281 && runPain->dict==0xED3AFB0C);
constexpr bool painDict(U d){
    return d==idlePain->dict || d==walkPain->dict || d==runPain->dict;
}
// One streaming reference per dictionary, shared by both slots.
struct Library {
    struct Resource { const Clip* clip; bool exists=false,requested=false; };
    Resource data[3]={{idlePain},{walkPain},{runPain}};
    U users=0;
    void acquire(){
        if(users++)return;
        for(auto& r:data){
            U d=r.clip->dict;
            r.exists=api::dictExists(d)!=0;
            if(!r.exists){trace("pain dictionary unavailable %08X",d);continue;}
            if(!api::loaded(d) && !callFault){api::requestDict(d);r.requested=true;}
        }
    }
    bool ready(const Clip* c){
        for(auto& r:data)if(r.clip->dict==c->dict && r.exists){
            if(api::loaded(c->dict))return true;
            if(!r.requested && !callFault){api::requestDict(c->dict);r.requested=true;}
        }
        return false;
    }
    void release(){
        if(--users)return;
        for(auto& r:data){
            if(r.requested)api::dropDict(r.clip->dict);
            r.requested=r.exists=false;
        }
    }
} library;

// headerdata.func_173F5B defaults: play from the beginning at native rate
// until the one-shot ends.
struct alignas(16) PoseRequest {
    L reserved{};
    U dict,part;
    float start=0.f,rate=1.f,weight=1.f;
    U extra=0;
    float blendIn=.125f,blendOut=.125f;
    U duration=0xffffffffu,padding[3]{};
    L flags=0,layer=1;
    U options=32768,unused=0;
    float end=-1.f;
    U tail[27]{};
};
static_assert(sizeof(PoseRequest)==192 && offsetof(PoseRequest,rate)==0x14 &&
              offsetof(PoseRequest,flags)==0x38 && offsetof(PoseRequest,layer)==0x40 &&
              offsetof(PoseRequest,options)==0x48 && offsetof(PoseRequest,end)==0x50);
// Let the whole native gesture play at its original speed. A change of
// gait selects the NEXT clip. Never seek, retime or overlap gestures.
constexpr const Clip* gestures[]={idlePain,walkPain,runPain};
struct Pain {
    const Clip *active=nullptr,*observed=nullptr;
    Motion desired=Other;
    U changed=0,sent=0,failures=0;
    bool attached=false,confirmed=false,timeout=false;
    float lastPhase=0;
    static bool playing(Ped p,const Clip* c){return api::playingClip(p,c->dict,c->clip,1u)!=0;}
    void release(Actor a,const char* reason){
        if(active){
            bool live=a.present() && playing(a.ped,active);
            if(live){
                lastPhase=api::phase.operator()<float>(a.ped,active->dict,active->clip);
                api::stopPose(a.ped,active->dict,active->clip,.125f);
            }
            trace("%s pain release %08X/%s reason=%s stop=%d last_phase=%.3f",
                  a.label(),active->dict,active->part,reason,int(live),lastPhase);
        }
        if(attached)library.release();
        *this={};
    }
    void update(Actor a,Motion m,U now){
        Ped p=a.ped;
        const char* reason=api::armed(p,7u)?"armed":api::phone(p)?"phone":
            api::scenario(p,0u)?"scenario":api::melee(p)?"melee":api::shooting(p)?"shooting":
            api::jump(p)?"jump":api::aim(p)?"aim":callFault?"read":nullptr;
        if(reason){release(a,reason);return;}
        if(!attached){library.acquire();attached=true;}
        if(m==Sprint)m=Run;
        if(desired!=m){desired=m;changed=now;timeout=false;}
        if(active){
            U age=now-sent;
            if(playing(p,active)){
                lastPhase=api::phase.operator()<float>(p,active->dict,active->clip);
                if(!confirmed)trace("%s pain MATCH %s phase=%.3f",a.label(),active->part,lastPhase);
                confirmed=true;return;
            }
            if(!confirmed && age<900)return;
            failures=(!confirmed || age<900)?failures+1:0;
            trace("%s pain ended %s age=%u last_phase=%.3f failures=%u",a.label(),active->part,age,lastPhase,failures);
            active=nullptr;
            // Reuse the normal 200 ms eligibility check so the native
            // 125 ms fade-out has time to settle before the next request.
            changed=now;return;
        }
        if(observed){
            if(playing(p,observed))return;
            observed=nullptr;changed=now;return;
        }
        if(m==Other || failures>=3 || now-changed<200 || callFault)return;
        const auto c=gestures[U(m)-U(Idle)];
        if(!library.ready(c)){
            if(now-changed>=2000 && !timeout){trace("%s pain load timeout %08X",a.label(),c->dict);timeout=true;}
            return;
        }
        for(const auto& x:clips)if(painDict(x.dict)&&playing(p,&x)){
            observed=&x;trace("%s native pain %s",a.label(),x.part);return;
        }
        if(callFault)return;
        PoseRequest request{0,c->dict,c->clip};
        api::playPose(p,&request);
        active=c;sent=now;confirmed=false;lastPhase=0;
        trace("%s pain submit gait=%u %s %08X/%08X full",a.label(),U(m),c->part,c->dict,c->clip);
    }
};
