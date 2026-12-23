// Test-only host. Drive the actual ASI on a Windows fiber, without game code.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vise.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define API extern "C" __declspec(dllexport)
using L=uint64_t;
using U=uint32_t;
#define CHECK(v) do {if(!(v)){fprintf(stderr,"FAIL line %d %s\n",__LINE__,#v);abort();}}while(0)
namespace ids {
#define N(name,id,i,o) constexpr L name=id;
#include "../src/natives.inc"
#undef N
}
struct Person {
    U board=0,code=0,sets=0,clears=0,input=0,output=0;
    bool alive=true,foot=true;
    U dict=0,part=0,ownMove=99;
    bool inside=false,entering=false,falling=false,air=false,damageable=true;
    bool climbing=false,ragdoll=false,swimming=false;
    float height=30,threshold=5,vz=-8;
    U writes=0;
};
constexpr U hurtCar=0xD3024744,stationary=0x48A35826;
constexpr U idle=0x9C69E9F7,walk=0x09287281,run=0xED3AFB0C,left=0xA4E80522,right=0xB58CADAE;
struct State {
    Person p[3]{};
    U now=0,player=1,move=1,wait=0,checks=0,hits=0,misses=0;
    bool match=false,rejectInjury=false,takeover=false;
    U idleSamples=0,arms=0,unavailable=0;
    U registrations=0,busy=0,ready=0;
    bool missingHost=false,noHooks=false,deny=false,oldBridge=false,badHandle=false;
    bool missingArm=false,badBone=false,noPosition=false;
    float x=0;
    bool visible=true,partner=true,switching=false,paused=false,loading=false,missing=false,
        wrongVersion=false;
} s;
static unsigned char* image;
static void *mainFiber,*script;
static void (*start)(),(*cleanup)();
static HMODULE owner;
struct SimPool {
    U cap=3,count=3;
    float* segments=nullptr;
    unsigned char pad[0x28]{};
    float limit=100,unused=0,current=90;
};
struct MockActor {
    alignas(16) unsigned char entity[176]{},component[48]{},health[144]{};
    SimPool pool{};
    float amount=90;
    float& rate(){return *reinterpret_cast<float*>(health+0x7c);}
    void init(U i){
        *this={};
        *reinterpret_cast<U*>(entity+0x9c)=i;
        *reinterpret_cast<void**>(component+0x20)=health;
        *reinterpret_cast<void**>(health+0x68)=&pool;
        rate()=1.f;pool.segments=&amount;
    }
    void hp(float v){pool.current=amount=v;}
} sim[4];
using Commit=void(*)(SimPool*,float,float,void*);
static Commit onCommit=nullptr;
static void original(SimPool* pool,float,float,void*){pool->current=*pool->segments;}
API unsigned char* simResolve(const L* ped){CHECK(ped[0]<3 && ped[1]==ped[0]+100);return sim[ped[0]].entity;}
API unsigned char* simComponent(U id){CHECK(id<3);return sim[id].component;}
API float simTotal(U count,float* segments){CHECK(count==3);return *segments;}
API void simAdd(SimPool* pool,float delta,U flag){CHECK(!flag && delta>0);*pool->segments+=delta;}
static vise_host_api_v1 host{};
static vise_plugin_shutdown_fn shutdownPlugin=nullptr;
static vise_status_t VISE_CALL capability(void* ctx,vise_str_view_t name,int32_t* out){
    CHECK(ctx==image && name.len==5 && !memcmp(name.data,"hooks",5));
    *out=!s.noHooks;
    return VISE_OK;
}
static vise_status_t VISE_CALL registerReserve(void* ctx,const vise_hook_desc_v1* d,vise_handle_t* handle){
    CHECK(ctx==image && d->size==sizeof(*d) && !d->flags && !d->reserved);
    CHECK(d->detour && d->original && d->target_rva==0x8dc4a0 && d->expected_len==21);
    CHECK(!memcmp(image+d->target_rva,d->expected,d->expected_len));
    if(s.registrations++<s.busy)return VISE_ERR_UNAVAILABLE;
    if(s.deny)return VISE_ERR_ALREADY_REGISTERED;
    if(s.badHandle)return VISE_OK;
    *handle={1,1};*d->original=reinterpret_cast<void*>(original);
    onCommit=reinterpret_cast<Commit>(d->detour);return VISE_OK;
}
static void hit(U i,float amount){
    auto& a=sim[i];a.amount=amount;
    CHECK(onCommit);onCommit(&a.pool,a.pool.current,a.pool.limit,nullptr);
}

static L current,arg[8],result[2];
static int argcells;
constexpr U key=0xAC181C79;
static U hero(U i){return i==1?0x072B3FF4:0xD058819F;}
API void scriptRegister(HMODULE h,void (*fn)()){CHECK(h==owner);start=fn;}
API void scriptUnregister(HMODULE h){CHECK(h==owner);owner=nullptr;}
API void unloadHandlerRegister(HMODULE h,void (*fn)()){owner=h;cleanup=fn;}
API void scriptWait(DWORD delay){s.wait=delay;SwitchToFiber(mainFiber);}
API void logLine(const char* msg){
    CHECK(!strncmp(msg,"[Injury] ",9));
    if(strstr(msg,"0.3.1 ready. VISE reserve active"))++s.ready;
    if(strstr(msg,"clip=MATCH"))++s.hits;
    if(strstr(msg,"clip=UNIDENTIFIED"))++s.misses;
    if(strstr(msg,"arms ")){
        CHECK(strstr(msg,"span_m(L/R)=0.000/0.500 mean_z_m(L/R)=-0.300/0.100"));
        CHECK(strstr(msg,"front_m=") && strstr(msg,"side_m="));
        if(strstr(msg,"arms idle "))++s.idleSamples;
        ++s.arms;
    }
    if(strstr(msg,"arm sample unavailable"))++s.unavailable;
}
API bool gameStoryKnown(){return true;}
API BOOL gameInView(){return TRUE;}
API U getGameVersion(){return s.wrongVersion?0:1794606036;}
API U getHookVersion(){return s.oldBridge?0xd00:0x1400;}
API void* getGameImage(size_t* n){*n=0xB06D000;return image;}
API BOOL nativeExists(L id){return !(s.missing && id==ids::injure) && !(s.missingArm && id==ids::bone);}
API void nativeInit(L id){current=id;argcells=0;}
API void nativePush64(L x){CHECK(argcells<8);arg[argcells++]=x;}
API L* nativeCall(){
    result[0]=result[1]=0;
    switch(current){
#define N(name,id,i,o) case id: CHECK(argcells==i);break;
#include "../src/natives.inc"
#undef N
        default: CHECK(false);
    }
    U a=s.player,b=3-a;
    auto ret=[](L x){result[0]=x;return result;};
    switch(current){
    case ids::index:return ret(0);
    case ids::player:case ids::partner:{
        U n=current==ids::player?a:b;result[1]=n+100;return ret(n);}
    case ids::playerName:return ret(hero(a));
    case ids::partnerName:return ret(hero(b));
    case ids::hasPartner:return ret(s.partner);
    case ids::loading:return ret(s.loading);
    case ids::visible:return ret(s.visible);
    case ids::paused:return ret(s.paused);
    case ids::switching:return ret(s.switching);
    case ids::camera:case ids::playing:return ret(1);
    case ids::timer:return ret(s.now);
    }
    CHECK((arg[0]==1 || arg[0]==2) && arg[1]==arg[0]+100);
    auto& p=s.p[arg[0]];
    U gait=p.ownMove==99?s.move:p.ownMove;
    switch(current){
    case ids::exists:return ret(1);
    case ids::model:return ret(0xEE00000000ull+arg[0]);
    case ids::dead:return ret(!p.alive);
    case ids::bone:
        CHECK(arg[0]==s.player && !s.missingArm);
        if(s.badBone)return ret(0xffffffffu);
        if(arg[2]==0xA49BBD43u)return ret(1);
        if(arg[2]==0xB35ABA83u)return ret(2);
        CHECK(arg[2]==0xE07293B0u);return ret(3);
    case ids::forward:return ret(0x3f800000);
    case ids::bonePos:{
        if(s.noPosition)return nullptr;
        // Both arms translate with the spine, only the right swings.
        float t=float(s.now%1000)/100.f;
        float v[4]={t,0,0,0};
        if(arg[2]==2){v[0]+=s.now%200<100?.25f:-.25f;v[2]=.1f;}
        if(arg[2]==1)v[2]=-.3f;
        memcpy(result,v,sizeof v);return result;
    }
    case ids::coords:memcpy(result,&s.x,4);return result;
    case ids::foot:return ret(p.foot);
    case ids::enter:return ret(p.entering);
    case ids::vehicle:CHECK(!arg[2]);if(p.inside){result[1]=142;return ret(42);}return result;
    case ids::climb:return ret(p.climbing);
    case ids::ragdoll:return ret(p.ragdoll);
    case ids::swim:return ret(p.swimming);
    case ids::fall:return ret(p.falling);
    case ids::inAir:return ret(p.air);
    case ids::height:CHECK(!arg[2]);memcpy(result,&p.height,4);return result;
    case ids::fallLimit:memcpy(result,&p.threshold,4);return result;
    case ids::velocity:CHECK(arg[2]==0xffffffffu);memcpy(result+1,&p.vz,4);return result;
    case ids::canDamage:return ret(p.damageable);
    case ids::setDamage:CHECK(p.damageable!=bool(arg[2]));p.damageable=arg[2];++p.writes;break;
    case ids::cause:CHECK(!p.alive);return ret(123);
    case ids::walk:return ret(gait==1);
    case ids::run:return ret(gait==2);
    case ids::sprint:return ret(gait==3);
    case ids::still:return ret(!gait);
    case ids::health:return ret(U(sim[arg[0]].pool.current));
    case ids::maxHealth:return ret(U(sim[arg[0]].pool.limit));
    case ids::regen:memcpy(&sim[arg[0]].rate(),arg+2,4);break;
    case ids::setHp:CHECK(arg[2]==25 && !arg[3] && !arg[4] && arg[5] && arg[6]);sim[arg[0]].hp(25);break;
    case ids::readScript:CHECK(arg[2]==key);return ret(p.board);
    case ids::requestFloat:CHECK(arg[2]==0x1EEB4836);return ret(p.input);
    case ids::resultFloat:CHECK(arg[2]==0xFAE7D49C);return ret(p.output);
    case ids::motionHash:CHECK(arg[2]==0x739C90E9);return ret(123);
    case ids::playingClip:
        CHECK(arg[4]==1 && ++s.checks<=48);
        if(p.dict && arg[2]==p.dict && arg[3]==p.part)return ret(1);
        return ret(s.match && p.input && arg[0]==1 && arg[2]==0xF3790C11 && arg[3]==0xE61DC582);
    case ids::speed:return ret(0x3f800000);
    case ids::readBool:CHECK(arg[2]==key);return ret(p.code);
    case ids::injure:
        CHECK(hero(U(arg[0]))==0x072B3FF4); // Never set or clear Lucia's native request.
        CHECK(argcells==4 && arg[3]==0x3f800000u);
        if(arg[2]){
            CHECK(arg[2]==1 && !p.inside && !p.entering && p.foot && !p.input);
            CHECK(!p.board && !p.code);
            if(!s.rejectInjury)p.input=U(arg[3]);
            if(s.takeover)p.board=1;
            ++p.sets;
        }else{
            CHECK(p.input==0x3f800000u);
            p.input=0;++p.clears;
        }
        break;
    }
    return result;
}
static void WINAPI runFiber(void*){start();abort();}
static void tick(int n=1,U step=100){
    while(n--){
        s.checks=0;SwitchToFiber(script);s.now+=step;
    }
}
static void openTest(const wchar_t* path){
    for(U i=0;i<4;i++)sim[i].init(i);
    onCommit=nullptr;
    auto dll=LoadLibraryW(path);
    CHECK(dll && dll==owner && cleanup && start);
    auto init=reinterpret_cast<vise_plugin_entry_fn>(reinterpret_cast<void*>(GetProcAddress(dll,"vise_plugin_init")));
    shutdownPlugin=reinterpret_cast<vise_plugin_shutdown_fn>(reinterpret_cast<void*>(GetProcAddress(dll,"vise_plugin_shutdown")));
    CHECK(init && shutdownPlugin);
    host={};host.size=sizeof(host);host.ctx=image;
    vise_plugin_info_v1 info{};
    CHECK(init(&host,&info)==VISE_ERR_ABI_MISMATCH);
    host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;
    CHECK(init(&host,&info)==VISE_ERR_NOT_SUPPORTED);
    host.query_capability=capability;host.register_hook=registerReserve;
    if(!s.missingHost){
        CHECK(init(&host,&info)==VISE_OK && info.name.len==19 && info.version.len==5);
        CHECK(!memcmp(info.name.data,"InjuryVisualization",19) && !memcmp(info.version.data,"0.3.1",5));
    }
    script=CreateFiber(0,runFiber,nullptr);CHECK(script);
}
static void closeTest(){
    cleanup();onCommit=nullptr;if(!s.missingHost)shutdownPlugin(&host);DeleteFiber(script);
    CHECK(FreeLibrary(owner) && !owner);
    s=State{};image[0x9E40E38]=0;
}
static bool clean(Person p){return !p.board && !p.input && !p.dict;}
API void exercise(const wchar_t* path,int simulate){
    mainFiber=ConvertThreadToFiber(nullptr);CHECK(mainFiber);
    image=(unsigned char*)VirtualAlloc(nullptr,0xB06D000,MEM_RESERVE,PAGE_NOACCESS);CHECK(image);
    unsigned char caller[]={0x83,0x38,0,0x0F,0x95,0xC1,0xE8,0xC4,0x4F,0,0};
    unsigned char writer[]={0x38,0x0D,0x52,0xB0,0xFA,5,0x74,6,0x88,0x0D,0x4A,0xB0,0xFA,5,0xC3};
    int rvas[]={0x3E90E11,0x3E95DE0,0x9E40E38};for(auto rva:rvas)CHECK(VirtualAlloc(image+rva,16,MEM_COMMIT,PAGE_READWRITE));
    memcpy(image+0x3E90E11,caller,sizeof caller);memcpy(image+0x3E95DE0,writer,sizeof writer);
#define SIG(name,addr,...) {unsigned char bytes[]={__VA_ARGS__}; CHECK(VirtualAlloc(image+addr,sizeof bytes,MEM_COMMIT,PAGE_READWRITE));memcpy(image+addr,bytes,sizeof bytes);}
#include "../src/reserve.inc"
#undef SIG
    auto& j=s.p[1];auto& l=s.p[2];auto& flag=image[0x9E40E38];
    for(int failure=0;failure<7;++failure){
        s.loading=true;
        s.missingHost=failure==0;s.oldBridge=failure==1;s.noHooks=failure==2;
        s.deny=failure==3;s.badHandle=failure==4;s.busy=failure==5?5:0;
        if(failure==6)image[0x8dc4a0]^=1;
        openTest(path);tick(5);
        CHECK(s.wait==10000 && !s.ready && !onCommit && !j.sets);
        CHECK(s.registrations==(failure==5?4u:failure==3||failure==4?1u:0u));
        closeTest();
        if(failure==6)image[0x8dc4a0]^=1;
    }
    // The unmodified release DLL may register, but must never call mock image code.
    s.loading=true;s.busy=2;openTest(path);tick(3);
    CHECK(s.wait==100 && onCommit && s.ready==1 && s.registrations==3);closeTest();
    puts("PASS VISE entry, rejection, disabled hooks, signature mismatch, busy retry and shutdown");
    if(!simulate){VirtualFree(image,0,MEM_RELEASE);CHECK(ConvertFiberToThread());return;}
    for(int i=0;i<3;i++){
        s.wrongVersion=i==0;s.missing=i==1;image[0x3E90E11]=i==2?0:caller[0];
        openTest(path);tick();CHECK(s.wait==10000 && !j.sets);closeTest();
    }
    image[0x3E90E11]=caller[0];
    // Character identity, not player/partner slot, decides animation eligibility.
    openTest(path);s.player=2;s.partner=false;sim[2].hp(95);tick(40);
    sim[2].hp(94);tick(40);CHECK(clean(l) && !l.sets && !l.clears);
    hit(2,0);tick(40);CHECK(sim[2].pool.current==25 && sim[2].rate()==0 && clean(l) && !l.sets);
    sim[2].hp(100);tick();sim[2].hp(94);tick();CHECK(clean(l) && !l.sets);
    l.input=0x3f800000u;tick(40);cleanup();
    CHECK(l.input==0x3f800000u && !l.clears && sim[2].rate()==1);closeTest();
    puts("PASS Lucia solo 95/94, 25 HP floor, recharge, foreign injury preserved");
    openTest(path);s.partner=false;tick(40);CHECK(j.input && !j.dict);
    j.entering=true;tick();CHECK(clean(j));j.entering=false;j.inside=true;j.foot=false;
    tick(100);CHECK(clean(j) && j.sets==1);
    j.inside=false;tick(15);CHECK(clean(j));j.foot=true;tick(35);CHECK(j.input);
    closeTest();
    openTest(path);j.inside=l.inside=true;tick(100);CHECK(clean(j)&&clean(l));
    j.inside=false;tick(40);CHECK(j.input && clean(l));
    l.inside=false;tick(4);CHECK(clean(l) && !l.sets);
    l.inside=true;tick(40);CHECK(clean(l) && j.input);closeTest();
    openTest(path);s.partner=false;j.inside=true;j.dict=hurtCar;j.part=stationary;tick(80);
    cleanup();CHECK(!j.sets && j.dict==hurtCar);closeTest();
    puts("PASS no vehicle poses or forced injury, companion exclusion, native poses untouched, foot recovery");
    openTest(path);s.move=0;l.ownMove=2;tick(34);
    CHECK(j.input==0x3f800000u && !l.input && !j.output && !l.output && !j.board && !l.board && !j.dict && !l.dict);
    j.dict=idle;j.part=left;l.dict=run;l.part=right;tick(10);CHECK(j.input==0x3f800000u && !l.input);
    s.move=4;tick(6);CHECK(j.sets==1);
    s.move=1;tick(15);CHECK(j.dict==idle && j.sets==1);
    s.move=2;tick(59);CHECK(j.sets==1 && !l.sets && j.input==0x3f800000u);
    j.dict=walk;j.part=right;tick(10);CHECK(j.input==0x3f800000u && j.sets==1);
    s.partner=false;tick();CHECK(!l.input && l.dict==run);
    flag=1;tick();CHECK(!j.input && j.dict==walk);closeTest();
    const U steps[]={50,100,233};
    for(U step:steps)for(U gait=0;gait<4;gait++){
        openTest(path);s.partner=false;s.move=gait;s.now=0xffffdf00u;
        tick(185000/step,step);
        CHECK(j.input && !j.dict && j.sets==1);
        closeTest();
    }
    puts("PASS native idle/walk/run/sprint, 180s no resubmission, 3 tick rates, clock wrap, observer never stops gestures");
    openTest(path);sim[1].pool.limit=120;sim[1].hp(114);sim[2].pool.limit=130;sim[2].hp(123);
    tick(42);CHECK(clean(j) && clean(l) && !l.sets);
    sim[1].hp(113);sim[2].hp(124);tick(5);CHECK(j.input && !j.dict && clean(l));
    sim[1].hp(120);tick();CHECK(clean(j));closeTest();
    openTest(path);sim[1].hp(100);j.inside=true;tick(45);CHECK(!j.dict && clean(j));
    sim[1].hp(94);tick(40);CHECK(clean(j) && !j.sets);sim[1].hp(95);tick();CHECK(clean(j));closeTest();
    puts("PASS strict 95% threshold, separate 120/130 max HP, manual recovery, driver gating");
    if(simulate){
        openTest(path);j.inside=true;tick(40);hit(1,0);
        CHECK(clean(j) && sim[1].pool.current==25 && sim[1].rate()==0);closeTest();
        // Reproduce both post-climb trace samples at several polling rates.
        for(U step:steps){
            openTest(path);sim[1].hp(25);sim[2].hp(45);
            j.climbing=l.climbing=true;j.vz=l.vz=0;j.threshold=l.threshold=15;
            tick(8,step);CHECK(j.damageable && l.damageable);
            j.climbing=l.climbing=false;j.air=l.air=true;
            j.height=14.86f;j.vz=-11.48f;l.height=4.49f;l.vz=-12.50f;
            tick(1,step);CHECK(!j.damageable && !l.damageable && j.writes==1 && l.writes==1);
            j.air=l.air=false;j.ragdoll=l.ragdoll=true;j.vz=l.vz=0;
            tick(950/step,step);CHECK(!j.damageable && !l.damageable);
            j.ragdoll=false;tick(1,step);CHECK(j.damageable && !l.damageable);
            tick(1+500/step,step);CHECK(l.damageable && j.writes==2 && l.writes==2);closeTest();
        }
        openTest(path);j.climbing=true;j.height=1;j.vz=-8.99f;tick();CHECK(!j.writes);
        j.vz=-9.f;tick();CHECK(!j.damageable);j.climbing=false;j.vz=0;tick(5);
        j.vz=-12;tick();j.vz=0;tick(5);CHECK(!j.damageable && j.writes==1);
        tick();CHECK(j.damageable && j.writes==2);closeTest();
        openTest(path);j.vz=l.vz=-20;j.inside=true;l.swimming=true;tick(20);
        CHECK(!j.writes && !l.writes);closeTest();
        puts("PASS replay 14.86m/-11.48 and 4.49m/-12.50, climb, no air flag, double impact, timed release");
        openTest(path);s.now=0xffffff00u;j.falling=true;j.height=2;tick(2);CHECK(!j.writes);
        j.height=60;tick();CHECK(!j.damageable && j.writes==1 && l.damageable);
        tick(30);CHECK(j.writes==1);j.falling=false;tick(5);CHECK(!j.damageable);
        tick();CHECK(j.damageable && j.writes==2);closeTest();
        openTest(path);j.inside=true;j.falling=true;l.air=true;l.vz=2;tick(7);
        CHECK(!j.writes && !l.writes);l.vz=-12;tick();CHECK(!l.damageable);
        s.switching=true;tick();CHECK(l.damageable && l.writes==2);closeTest();
        openTest(path);j.falling=true;j.damageable=false;tick(10);j.falling=false;tick(10);
        CHECK(!j.writes && !j.damageable);closeTest();
        openTest(path);j.falling=true;tick();j.damageable=true;tick(5);CHECK(j.writes==1);
        j.falling=false;tick(8);CHECK(j.writes==1);closeTest();
        openTest(path);j.falling=true;tick();cleanup();CHECK(j.damageable && j.writes==2);closeTest();
        openTest(path);j.falling=true;tick();j.alive=false;tick();CHECK(j.damageable);closeTest();
        puts("PASS fall guard height, airborne descent, landing, external ownership, death, cleanup, vehicle health");
        openTest(path);sim[1].rate()=.25f;sim[2].hp(6);tick();
        CHECK(sim[1].rate()==0 && sim[2].rate()==0 && sim[2].pool.current==25);
        hit(1,75);hit(2,0);hit(3,0);
        CHECK(sim[1].pool.current==75 && sim[2].pool.current==25 && sim[3].pool.current==0);
        hit(1,0);CHECK(sim[1].pool.current==25);hit(1,10);CHECK(sim[1].pool.current==25);
        hit(1,100);CHECK(sim[1].pool.current==100);
        j.foot=false;flag=1;tick();hit(1,1);CHECK(sim[1].pool.current==25);
        sim[2].rate()=.5f;s.partner=false;tick();hit(2,0);CHECK(sim[2].pool.current==0 && sim[2].rate()==.5f);
        cleanup();hit(1,0);CHECK(sim[1].pool.current==0 && sim[1].rate()==.25f);closeTest();
        openTest(path);tick();s.loading=true;tick();hit(1,0);CHECK(sim[1].pool.current==0 && sim[1].rate()==1);closeTest();
        puts("PASS simulated pre-commit floor, lethal hits, third-party isolation, recharge ownership and cleanup");
    }
    // Jason's pre-request baseline, then one loss of his matched clip.
    openTest(path);s.match=true;tick(80);CHECK(s.hits==1 && s.misses==1);
    s.match=false;tick(25);CHECK(s.hits==1 && s.misses==2);
    s.match=true;tick(30);CHECK(s.hits==2);closeTest();
    openTest(path);flag=1;tick(50);CHECK(!j.sets);flag=0;
    s.now=0xfffff900u;tick(30);CHECK(!j.sets);tick();CHECK(j.input && clean(l));
    s.move=0;tick(1000);s.move=2;tick(500);s.move=3;tick(500);
    CHECK(j.sets==1 && !l.sets && clean(l));
    j.output=0;tick(800);CHECK(j.sets==1 && !l.sets);
    s.player=2;s.move=2;tick();CHECK(clean(j)&&clean(l));
    tick(30);CHECK(clean(l) && j.input);tick(750);CHECK(j.sets==2 && !l.sets && !l.clears);
    closeTest();
    openTest(path);tick(31);j.output=0;tick(150);CHECK(j.sets==1);closeTest();
    openTest(path);tick(80);j.output=0x3f800000;tick(4);flag=1;tick(40);
    CHECK(j.sets==1 && clean(j)&&clean(l));closeTest();
    openTest(path);j.input=0x3f000000;tick(100);CHECK(!j.sets && clean(l));closeTest();
    openTest(path);tick(40);j.input=0x3f000000;tick(60);CHECK(j.sets==1 && j.input==0x3f000000 && !j.board && !j.clears);closeTest();
    for(int k=0;k<10;k++){
        openTest(path);tick(36);CHECK(j.input && clean(l) && !j.dict);
        switch(k){
        case 0:flag=1;break;case 1:s.switching=true;break;case 2:s.visible=false;break;
        case 3:s.paused=true;break;case 4:s.loading=true;break;case 5:j.alive=false;break;
        case 6:s.x=80;break;case 7:flag=9;break;case 8:j.foot=false;break;case 9:s.now=1;break;
        }
        tick();CHECK(clean(j) && clean(l));closeTest();
    }
    openTest(path);s.rejectInjury=true;tick(100);
    CHECK(clean(j) && clean(l) && j.sets==1 && !j.clears && !l.sets);closeTest();
    openTest(path);j.input=0x3f800000u;tick(40);CHECK(!j.sets && clean(l));
    cleanup();CHECK(j.input==0x3f800000u && !j.clears && clean(l));closeTest();
    openTest(path);tick(40);j.input=0;tick(20);CHECK(clean(j) && j.sets==1 && !j.clears);closeTest();
    puts("PASS foreign requests, engine rejection, release and no resubmission");
    openTest(path);l.board=1;tick(70);CHECK(!l.sets && j.input);
    j.board=1;tick(220);cleanup();
    CHECK(j.sets==1 && j.clears==1 && !j.input && j.board && l.board);closeTest();
    openTest(path);s.takeover=true;tick(80);
    CHECK(j.board && !l.board && !j.input && !l.input && j.sets==1 && j.clears==1 && !l.clears);closeTest();
    openTest(path);l.code=1;tick(40);j.code=1;tick(40);cleanup();
    CHECK(j.code && l.code && !j.input && j.clears==1 && !l.sets);closeTest();
    puts("PASS mission injury flags read-only before, during and after request");
    // 0.2.9 trace: 83/120, normal base result=0, then walk -> run -> vehicle.
    openTest(path);s.partner=false;sim[1].pool.limit=120;sim[1].hp(83);
    s.move=1;tick(41);CHECK(j.input==0x3f800000u && !j.output);
    s.move=2;tick(200);s.move=3;tick(20);s.move=0;tick(20);
    CHECK(j.sets==1 && !j.clears && j.input==0x3f800000u && s.idleSamples);
    j.entering=true;tick();CHECK(clean(j) && j.clears==1);closeTest();
    openTest(path);sim[1].hp(95);tick(40);CHECK(!j.sets);
    sim[1].hp(94);tick();CHECK(j.sets==1 && j.input==0x3f800000u);
    sim[1].hp(95);tick();CHECK(clean(j) && j.clears==1);
    sim[1].hp(94);tick();CHECK(j.sets==2 && j.input==0x3f800000u);closeTest();
    puts("PASS 83/120 trace, fixed severity 1.0, 95-94-95-94 crossings and native gait changes");
    openTest(path);tick(45);CHECK(!s.arms);s.move=2;tick(16);CHECK(s.arms==1 && j.sets==1);
    sim[1].hp(95);tick(16);CHECK(s.arms==2 && clean(j));closeTest();
    openTest(path);s.badBone=true;tick(60);CHECK(!s.arms && s.unavailable==1 && j.input);
    s.badBone=false;tick(16);CHECK(s.arms==1);closeTest();
    openTest(path);s.noPosition=true;tick(80);CHECK(s.unavailable==1 && !s.arms && j.input && s.wait==100);
    if(simulate){j.falling=true;tick();CHECK(!j.damageable);}closeTest();
    openTest(path);s.missingArm=true;tick(80);CHECK(!s.arms && j.input);closeTest();
    puts("PASS arm telemetry, motion windows, invalid bones, optional natives and fall guard isolation");
    openTest(path);tick(31);s.partner=false;tick();CHECK(j.input && clean(l));
    s.partner=true;tick();CHECK(j.input && clean(l));cleanup();CHECK(clean(j) && clean(l));closeTest();
    VirtualFree(image,0,MEM_RELEASE);CHECK(ConvertFiberToThread());
    puts("PASS Windows load, 200s injury state, engine suppression, no retries, foreign value, ABI, role swap, timer wrap, mission, transitions, conflicts, readback, cleanup and detach");
}
