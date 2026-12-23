#include "actors.hpp"
#include "storage.hpp"
#include "wallet.hpp"
#include "phone.hpp"

namespace assassin {
static Actors actors{};
static State state{};
static bool running,hunters,beach,cash,huntTrial;
static StoryWallet wallet{};
static Payment pending{};
static U focusMask;
static wchar_t ini[MAX_PATH],sidecar[MAX_PATH],dir[MAX_PATH];
static L previewId=0x5052455649455701ULL;
static volatile LONG reads[5],keys[3];
static bool watchPhone;
static constexpr L observed[]={GET_TEXT_MESSAGE_DATA.id,THREAD_LOOKUP.id,MEMBER_LOOKUP.id,
    SET_NEW_WAYPOINT_AT_COORD.id,SET_HIGHLIGHT_FOR_ENTITY.id,MESSAGE_COORDS.id,MESSAGE_LABELS.id,0xFDF2CBC60573BE17ULL};
// Preserve the order of recent lookups without inspecting script memory.
static SRWLOCK traceLock=SRWLOCK_INIT;
struct Trace {U key;int kind;int length;};
static constexpr U capacity=512;
static Trace trace[capacity],local[capacity]; // local is used only by the script fiber
static U used,head;
static Point route;
static U flags;
static bool hasRoute;
static volatile LONG skipped;
static void flushTrace(){
    AcquireSRWLockExclusive(&traceLock);
    U count=used;
    Point destination=route;
    bool routed=hasRoute;
    U options=flags;
    hasRoute=false;
    const U first=count<capacity-head?count:capacity-head;
    memcpy(local,trace+head,first*sizeof(Trace));
    memcpy(local+first,trace,(count-first)*sizeof(Trace));
    used=head=0;
    LONG overflow=InterlockedExchange(&skipped,0);
    ReleaseSRWLockExclusive(&traceLock);
    for(U j=0;j<count;j+=12){
        char buf[352];
        int off=snprintf(buf,sizeof buf,"[Assassin] trace lost=%ld",overflow);
        for(U i=j;i<count && i<j+12;++i){
            off+=snprintf(buf+off,sizeof buf-off," %c%08X","MTGRHALC"[local[i].kind],local[i].key);
            if(local[i].length>=0)off+=snprintf(buf+off,sizeof buf-off,"[%d]",local[i].length);
        }
        logLine(buf);
    }
    if(routed){
        char buf[156];
        snprintf(buf,sizeof buf,"[Assassin] waypoint request (%.3f,%.3f,%.3f) flags=%u",
            destination.x,destination.y,destination.z,options);
        logLine(buf);
    }
}
static void phoneStatus(Frame f){
    static int previous=-1;
    static Point last{};
    if(!watchPhone || !f.loaded || f.dead)return;
    int phone=IS_PED_MOBILE_PHONE_ACTIVE(f.ped)!=0,active=IS_WAYPOINT_ACTIVE()!=0;
    Point point=active?GET_ACTIVE_WAYPOINT_COORDS.operator()<Point>():Point{};
    int status=phone*2+active;
    if(previous!=status || horizontal2(last,point)>4.f){
        char line[152];
        snprintf(line,sizeof line,"[Assassin] phone=%d gps=%d xy=(%.1f,%.1f) game=%lld",
                 phone,active,point.x,point.y,(long long)f.now);
        logLine(line);
        last=point;previous=status;
    }
}
static void observe(L id,const L* args,int argc,const L* ret){
    // ViceHook can invoke this concurrently. Never follow a game pointer or call a native here.
    int i=0;
    while(i<8 && id!=observed[i])++i;
    if(i==8)return;
    if(i<3 && args && argc>0) InterlockedExchange(&keys[i],LONG(args[0]));
    if(TryAcquireSRWLockExclusive(&traceLock)){
        U k=(i<3 || i==5 || i==6) && args && argc>0?U(args[0]):0u;
        if(i==3 && args && argc==4){
            memcpy(&route.x,args,4);memcpy(&route.y,args+1,4);memcpy(&route.z,args+2,4);
            flags=U(args[3]);hasRoute=true;
        }
        // Both list natives return two cells. Only the low 32 bits of the second cell are the count.
        int length=(i==5 || i==6) && ret && argc==1?int(ret[1]):-1;
        const Trace& prev=trace[(head+used+capacity-1)%capacity];
        if(!used || prev.kind!=i || prev.key!=k || prev.length!=length){
            if(used==capacity){
                head=(head+1)%capacity;--used;InterlockedIncrement(&skipped);
            }
            trace[(head+used)%capacity]={k,i,length};++used;
        }
        ReleaseSRWLockExclusive(&traceLock);
    }else InterlockedIncrement(&skipped);
    if(i<5)InterlockedIncrement(&reads[i]);
}
static void report(){
    flushTrace();
    LONG n[5];
    for(int i=0;i<5;++i)n[i]=InterlockedExchange(&reads[i],0);
    if(!(n[0]|n[1]|n[2]|n[3]|n[4]))return;
    char line[224];
    snprintf(line,sizeof line,"[Assassin] native reads: message %ld (%08X) thread %ld (%08X) members %ld (%08X) route %ld highlight %ld",
             n[0],U(InterlockedCompareExchange(&keys[0],0,0)),n[1],U(InterlockedCompareExchange(&keys[1],0,0)),
             n[2],U(InterlockedCompareExchange(&keys[2],0,0)),n[3],n[4]);
    logLine(line);
}
static bool paths(){
    HMODULE host=GetModuleHandleW(L"ViceHook.dll");
    if(!host)return false;
    DWORD n=GetModuleFileNameW(host,dir,MAX_PATH);
    if(!n || n>=MAX_PATH)return false;
    auto tail=wcsrchr(dir,L'\\');
    if(!tail)return false;
    tail[1]=0;
    return swprintf(ini,MAX_PATH,L"%lsAssassinSystem.ini",dir)>0;
}
static bool enabled(const wchar_t* key){
    return GetPrivateProfileIntW(L"Development",key,0,ini)==1;
}
static bool init(){
    if(!paths()){
        logLine("[Assassin] configuration path unavailable.");return false;
    }
    watchPhone=enabled(L"WatchMessages");
    if(watchPhone && getGameVersion()==1794606036 && getHookVersion()==0x000D00){
        for(L id:observed){
            char line[110];
            snprintf(line,sizeof line,"[Assassin] watcher %016llX %s",(unsigned long long)id,
                     nativeExists(id)&&nativeWatch(id,observe)?"ready":"unavailable");
            logLine(line);
        }
    }
    if(!compatible()){
        logLine("[Assassin] unsupported build, dependency or story layout. Disabled.");return false;
    }
    huntTrial=enabled(L"HuntTrial");
    const bool randomHunt=enabled(L"HuntPreview") || enabled(L"MixedHuntPreview");
    hunters=(huntTrial || randomHunt) && getHookFeature("spawnPed")==1 &&
            getHookFeature("spawnVehicle")==1 && getHookFeature("giveWeapon")==1;
    beach=enabled(L"BeachTrial") && getHookFeature("spawnPed")==1;
    cash=beach && enabled(L"AllowStoryCredit");
    if(huntTrial){
        if(!hunters || randomHunt ||
           enabled(L"BeachTrial") || enabled(L"AllowStoryCredit") || !missionFlag.bind()){
            logLine("[Assassin] incompatible encounter trial settings, dependencies or mission flag layout. Disabled.");
            return false;
        }
        logLine("[Assassin] isolated encounter trial. Mission flag only. No story scans, payments or progress files.");
        traceHunt=huntDiagnosticsAvailable();
    }else if(hunters && !beach){
        if(!missionFlag.bind()){
            logLine("[Assassin] mission flag layout unavailable. Random hunt disabled.");
            return false;
        }
        logLine("[Assassin] random hunt. Mission, switch and camera checks. No story heap scans.");
    }
    focusMask=GetPrivateProfileIntW(L"Development",L"AbilitySlot",1,ini)==1?2:1;
    if(cash && !wallet.bind()){
        logLine("[Assassin] wallet unavailable. Paid trial disabled.");return false;
    }
    if(beach)previewId+=cash?2:1;
    const wchar_t* suffix=beach?(cash?L"credit":L"beach"):L"preview";
    if(swprintf(sidecar,MAX_PATH,L"%lsAssassinSystem.%ls",dir,suffix)<=0)return false;
    state.rng.state=GetTickCount64()^GetCurrentProcessId();
    actors.places.state=state.rng.state^0xdabe1123u;
    if(!huntTrial && (hunters||beach) && GetFileAttributesW(sidecar)!=INVALID_FILE_ATTRIBUTES){
        if(!restore(sidecar,previewId,state) || (!beach && state.job.count)){
            logLine("[Assassin] incompatible preview data. No replacement written.");return false;
        }
    }
    logLine("[Assassin] 0.2.2 development. Native message delivery not connected.");
    if(hunters)logLine("[Assassin] native pursuit active. Formal outfits, K17, optional vehicles.");
    if(beach)logLine(cash?"[Assassin] single beach trial, actual cash enabled.":"[Assassin] single beach trial, no payment.");
    if(!beach && !hunters)logLine("[Assassin] observation only. No story heap scans.");
    return true;
}
static void stop(){
    if(running && (hunters||beach)) actors.clearAll();
    running=false;
}
static bool commit(){return huntTrial || store(sidecar,previewId,state);}
static void fail(){
    stop();
    logLine("[Assassin] preview save failed, session stopped.");
}
static void payment(Frame f){
    if(!cash || (!pending.job && !state.job.outstanding()))return;
    static Progress last=Progress::idle;
    Progress p=pending.poll(state.job,f,GetTickCount64(),wallet,commit);
    if(p==last)return;
    last=p;
    switch(p){
        case Progress::deferred:logLine("[Assassin] payment deferred until wallet ready with sufficient space.");break;
        case Progress::confirmed:logLine("[Assassin] matching credit confirmed.");break;
        case Progress::unknown:logLine("[Assassin] unconfirmed transaction. Automatic retry blocked.");break;
        case Progress::diskFailure:fail();break;
        default:break;
    }
}
static void trialStep(const Frame& f,bool stable){
    static bool started=false;
    static U walking=0,updates=0;
    Hunt& h=state.hunt;
    if(!started){
        if(!stable || !f.canSpawn() || (!IS_PED_WALKING(f.ped) && !IS_PED_RUNNING(f.ped))){
            walking=0;
            return;
        }
        if(++walking<5)return;
        started=true;
        h.victim=f.hero;
        h.count=2;h.alive=3;h.drive=1;h.formal=2;
        logLine("[Assassin] trial pair pending. Looking for offscreen driver and pedestrian positions beyond 300m.");
    }
    if(!h.count || f.dead || !stable || f.hero!=h.victim){
        logLine("[Assassin] encounter trial finished. No repeat.");
        stop();
        return;
    }
    actors.tick(state,f,focusMask);
    if(missionFlag.fault || missionFlag.last!=0){stop();return;}
    if(!f.inView || !h.count)return;
    char line[196];
    for(U i=0;i<2;++i){
        Hunter& actor=actors.enemy[i];
        if(!(h.engaged&(1u<<i)) || !actor.body.present())continue;
        if(!actor.seenCombat && IS_PED_IN_COMBAT(actor.body.e,f.ped)){
            actor.seenCombat=true;
            snprintf(line,sizeof line,"[Assassin] trial combat actor=%u",i+1);
            logLine(line);
        }
        if(traceHunt && !actor.seenDamage && HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(f.ped,actor.body.e,1,1)){
            actor.seenDamage=true;
            snprintf(line,sizeof line,"[Assassin] trial damage actor=%u victim=player",i+1);
            logLine(line);
        }
        if(!actor.seenShot && IS_PED_SHOOTING(actor.body.e)){
            actor.seenShot=true;
            snprintf(line,sizeof line,"[Assassin] trial shot actor=%u suppressed=%u",i+1,
                     U(IS_PED_CURRENT_WEAPON_SILENCED(actor.body.e)!=0));
            logLine(line);
        }
    }
    if((++updates%20)!=1)return;
    int distance[2]={-1,-1};
    U onFoot=0,runningMask=0,combat=0;
    for(U i=0;i<2;++i){
        auto& body=actors.enemy[i].body;
        if(!body.present())continue;
        Point here=pos(body.e);
        actors.enemy[i].report(i,here,f);
        float d=horizontal2(here,f.at);
        if(isfinite(d) && d>=0 && d<1.e10f)distance[i]=int(sqrtf(d));
        if(IS_PED_WALKING(body.e))onFoot|=1u<<i;
        if(IS_PED_RUNNING(body.e))runningMask|=1u<<i;
        if(IS_PED_IN_COMBAT(body.e,f.ped))combat|=1u<<i;
    }
    auto reason=[](U i){auto label=actors.enemy[i].lastAttempt;return label?label:"idle";};
    snprintf(line,sizeof line,"[Assassin] trial poll=%u alive=%u distances=%d,%d silencedMask=%u missed=%u stage=%s,%s",
        updates,h.alive,distance[0],distance[1],h.silenced,actors.misses,reason(0),reason(1));
    logLine(line);
    snprintf(line,sizeof line,"[Assassin] trial motion area=all walking=%u running=%u combat=%u engaged=%u",
        onFoot,runningMask,combat,h.engaged);
    logLine(line);
}
static void step(){
    static U reportTicks,stable,paused;
    static Hero lastHero;
    static U lastFocus=~0u;
    static bool previousFree;
    static Entity lastPed;
    Frame f=sample(watchPhone,false);
    const auto& hunt=state.hunt;
    const bool needHunt=hunters && (hunt.count || (f.inView && hunt.nextRoll &&
        f.now+120>=hunt.nextRoll && f.now+120>=hunt.blockedUntil));
    const bool needJob=beach && (state.job.open() || state.job.outstanding() ||
        (!state.job.serial && f.inView && horizontal2(f.at,sites[0].pos)<180*180));
    if(huntTrial || needHunt || needJob)verifyStory(f);
    if(flowTooSlow || missionFlag.fault){stop();return;}
    static U lastMotion=~0u;
    if(watchPhone && f.loaded && !f.dead){
        U motion=(IS_PED_WALKING(f.ped)?1u:0u)|(IS_PED_RUNNING(f.ped)?2u:0u);
        if(motion!=lastMotion){
            char line[105];
            snprintf(line,sizeof line,"[Assassin] walking=%u running=%u free=%u inView=%u",
                motion&1,motion>>1,U(f.free),U(f.inView));
            logLine(line);lastMotion=motion;
        }
    }else lastMotion=~0u;
    static Gate lastGate=Gate::loading;
    static U lastChecks=~0u;
    U checks=f.checks|(U(f.inView)<<4);
    if(watchPhone && (f.gate!=lastGate || checks!=lastChecks)){
        static constexpr const char* names[]={"loading","dead","fade","not-playing","clock","camera",
            "flow-unavailable","flow-stopped","flow-held","flow-busy","position","flow-not-requested","flow-slow",
            "mission","trial-clear","switching","cinematic","ready"};
        static_assert(sizeof(names)/sizeof(*names)==U(Gate::ready)+1);
        char line[152];
        snprintf(line,sizeof line,"[Assassin] roam gate=%s inView=%u screen=%u playing=%u clockRunning=%u gameplayCam=%u",
            names[U(f.gate)],U(f.inView),checks&1,(checks>>1)&1,(checks>>2)&1,(checks>>3)&1);
        logLine(line);lastGate=f.gate;lastChecks=checks;
    }
    phoneStatus(f);
    if(++reportTicks>=4){report();reportTicks=0;}
    if(!f.loaded){
        if(huntTrial && state.hunt.count){stop();return;}
        if((hunters||beach) && GET_IS_LOADING_SCREEN_ACTIVE()){
            actors={ {},{},actors.places,0 };
            if(cash && state.job.serial){
                logLine("[Assassin] load boundary. Paid trial stopped.");running=false;
            }
        }
        stable=0;lastHero=none;previousFree=false;return;
    }
    if(f.hero!=lastHero || lastPed!=f.ped){
        if(hunters||beach) actors.clearAll();
        stable=0;lastHero=f.hero;lastPed=f.ped;lastFocus=~0u;
        U slots=GET_TEXT_MESSAGE_SLOT_COUNT(),revision=GET_TEXT_MESSAGE_DATA_VERSION();
        char b[160];
        snprintf(b,sizeof b,"[Assassin] %s clock=%lld message slots=%u version=%u",f.hero==jason?"Jason":"Lucia",
            (long long)f.now,slots,revision);
        logLine(b);
        if(watchPhone)phone::diagnose(slots,revision);
    }
    if(f.free!=previousFree){logLine(f.free?"[Assassin] free roam":"[Assassin] suspended");previousFree=f.free;}
    if((f.free || (watchPhone && !f.dead)) && lastFocus!=f.focus){
        lastFocus=f.focus;char msg[64];snprintf(msg,sizeof msg,"[Assassin] ability mask=%u",f.focus);logLine(msg);
    }
    if(!hunters && !beach)return;
    Hunt& h=state.hunt;
    if(h.last && f.now+120<h.last){
        stop();
        logLine("[Assassin] time moved backwards. Preview paused to protect another save.");return;
    }
    if(f.free){if(stable<4)++stable;paused=0;}
    else {stable=0;if(paused<3)++paused;}
    if(huntTrial){trialStep(f,stable>=4);return;}
    Time roll=h.nextRoll;
    U alive=h.alive,spawned=h.spawned,silenced=h.silenced,engaged=h.engaged;
    if(hunters && h.poll(f.now,f.hero,stable>=4 && f.inView,state.rng,5))logLine("[Assassin] encounter pending safe positions.");
    if(!hunters)h.last=f.now;
    Contract& job=state.job;
    if(beach && !job.serial && stable>=4 && f.inView && horizontal2(f.at,sites[0].pos)<180*180){
        // A fixed integration fixture, separate from native phone delivery.
        job.serial=1;job.count=2;job.site=0;job.sent=1;
        for(U i=0;i<2;++i)job.target[i]={models[0][i],500+state.rng.pick(1501),none,Result::alive};
        if(!commit()){fail();return;}
        logLine("[Assassin] beach test fixture ready. Two targets, no phone message.");
    }
    Contract before=job;
    const bool suspendNow=missionFlag.value &&
        (f.gate==Gate::mission || f.gate==Gate::switching || f.gate==Gate::cinematic);
    if(f.dead || suspendNow || paused>=3 || stable>=4){
        if(hunters)actors.tick(state,f,focusMask);
        else for(U i=0;i<2;++i)actors.target[i].tick(state,i,f,focusMask,actors.places);
    }
    bool changed=false;
    for(U i=0;i<job.count;++i)if(before.target[i].result!=job.target[i].result){
        changed=true;
        char line[136];const auto& t=job.target[i];
        snprintf(line,sizeof line,"[Assassin] target %u down, credit for %s, amount=%u",i+1,
            t.who==jason?"Jason":t.who==lucia?"Lucia":"neither",valid(t.who)?t.dollars:0);
        logLine(line);
    }
    if(h.spawned && !spawned)logLine("[Assassin] encounter active. 24 game hours cooldown.");
    if((changed || roll!=h.nextRoll || alive!=h.alive || spawned!=h.spawned || silenced!=h.silenced || engaged!=h.engaged) && !commit()){fail();return;}
    if(stable>=4 || pending.job)payment(f);
}
static void run(){
    running=init();
    for(;;){
        if(running) step();
        else if(watchPhone)report();
        scriptWait(running?250:watchPhone?1000:5000);
    }
}
}
extern "C" BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){
    using namespace assassin;
    if(reason==DLL_PROCESS_ATTACH){unloadHandlerRegister(self,stop);scriptRegister(self,run);}
    if(reason==DLL_PROCESS_DETACH)scriptUnregister(self);
    return TRUE;
}
