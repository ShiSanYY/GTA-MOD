#pragma once
// 1.0.2.1 shared: 801304 -> 5A20E5 (reuse) -> 629E8B (new) -> 0E44A2.
namespace duffle {
constexpr L request=0x9DB903CF05D701C5ULL, coords=0x6C660BB25792A0F9ULL,
            scan=0xC5BC713F4A53174DULL, isPed=0xD225B15A307E896EULL,
            validKey=0x77CCC02E92A2AE4EULL, info=0x4023EC4D016F5443ULL,
            create=0x38DF8677F06E106CULL;
constexpr U black=0x8BCE06CA;
constexpr U kits[]={black,0x8946555A,0xF8B73437,0xDDDB48F9,0x8C3D09AD,
    0x5817D454,0xF5E3E4FC,0x49817119,0x294AE535,0x5F219A86,
    0x294BA8A9,0xA491D273,0x254666F5,0xFAA79A62,0x650002FE};
constexpr U items[]={0x8C703474,0x7B719277,0xAE2777E2,0x970D49AE,0x48AF2CEB,
    0x352A05E1,0x5E735873,0x0F8B3AA4,0xFAE51158,0x1D37D4E9,
    0xCAF9B06E,0xBD1414A3,0xEAC6F008,0xDFFCDA74,0x8F43B903};
static_assert(sizeof(items)==sizeof(kits));
static U kitFor(U item){
    for(unsigned i=0;i<15;i++) if(items[i]==item) return kits[i];
    return 0;
}
constexpr size_t createRva=0x03E838F0, infoRva=0x03E8CF10;
constexpr unsigned char expected[]={0x56,0x57,0x48,0x83,0xec,0x58,0x83,0x79,0x10,0x00,0x48,0x89,0xce,0x78,0x65,0x48};
constexpr unsigned char infoExpected[]={0x56,0x57,0x48,0x83,0xec,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xce,0x78,0x39,0x48};
struct Call { L* args; L* out; int argc,retc; };
static_assert(sizeof(Call)==24);
using Handler=void(*)(Call*);
static void *original, *readInfo;
static SRWLOCK rosterLock=SRWLOCK_INIT;
struct Roster { Entity ped; U character; L stamp; };
static Roster roster{};
static void publish(Actor a){
    Roster r{};
    if(a.ped && (a.character==Jason || a.character==Lucia))
        r={a.ped,a.character,GetTickCount64()};
    AcquireSRWLockExclusive(&rosterLock);
    roster=r;
    ReleaseSRWLockExclusive(&rosterLock);
}
static U owner(Entity ped,L now){
    if(!ped || !TryAcquireSRWLockShared(&rosterLock)) return 0;
    Roster r=roster;
    ReleaseSRWLockShared(&rosterLock);
    return now-r.stamp<=200 && ped==r.ped?r.character:0;
}
enum Phase { Idle, Scanned, Checked, Key, Category, Selected, Requested, Located };
struct Pending {
    Phase phase;
    Entity ped;
    L stamp;
    U character,item,kit;
    bool scanned;
    L buffer,xy;
    U z;
};
static thread_local Pending next{};
static volatile LONG searches, lookups, requests, creations, declined, early, fallback;
static volatile LONG lastSource, lastArgc, lastRetc;
static volatile LONG rawQueries, rawCreates, infoCells, createCells;
static bool fresh(){
    L now=GetTickCount64();
    return now-next.stamp<=32 && next.character && owner(next.ped,now)==next.character;
}
// ViceHook watchers only read calls from the game. Never call a native here.
static void watch(L id,const L* args,int n,const L* out){
    if(id==scan){
        next={};
        if(!args || n!=3) return;
        Entity ped{args[0],args[1]};
        L now=GetTickCount64();
        if(U who=owner(ped,now)){
            next.phase=Scanned; next.scanned=true; next.ped=ped; next.stamp=now; next.character=who;
            InterlockedIncrement(&searches);
        }
        return;
    }
    if(id==request && args && n==2 && args[0]==duffleA) InterlockedIncrement(&requests);
    if(id==isPed){
        const Pending prior=next;
        next={};
        if(!args || n!=2 || !out || !U(out[0])) return;
        Entity ped{args[0],args[1]};
        L now=GetTickCount64();
        if(U who=owner(ped,now)){
            next.phase=Checked; next.ped=ped; next.stamp=now; next.character=who;
            next.scanned=prior.phase==Scanned && prior.ped==ped &&
                prior.character==who && now-prior.stamp<=32;
        }
        return;
    }
    if(next.phase==Idle) return;
    if(id==validKey){
        if(next.phase==Scanned) return; // examining an existing attached object
        if(args && n==2 && !U(args[1]) && out && U(out[0])){
            if(next.phase==Checked && kitFor(U(args[0])) && fresh()){
                next.item=U(args[0]); next.kit=kitFor(next.item); next.phase=Key;
                return;
            }
            if(next.phase==Selected && U(args[0])==next.item) return;
        }
        next={};
    }else if(id==request){
        if(next.phase==Selected && args && n==2 && args[0]==duffleA && !U(args[1]) && fresh())
            next.phase=Requested;
        else next={};
    }else if(id==coords){
        if(next.phase==Requested && args && n==3 && !U(args[2]) && out &&
           Entity{args[0],args[1]}==next.ped && fresh()){
            next.phase=Located; next.xy=out[0]; next.z=U(out[1]);
        }else next={};
    }
}
// The original fills a Cells5 scratch result owned by the calling script.
// 0E44A2 reads category from the first result, kit from the second distinct
// result. Never change the catalog, an inventory key, or an attached object.
static void lookup(Call* c){
    auto fn=reinterpret_cast<Handler>(readInfo);
    if(c && c->args && c->argc>0 && kitFor(U(c->args[0]))){
        InterlockedIncrement(&rawQueries);
        InterlockedExchange(&infoCells,c->argc);
    }
    if(next.phase==Idle || next.phase==Scanned){ fn(c); return; }
    if(!c || !c->args || c->argc!=3 || !c->out || !c->args[1] || U(c->args[2])){
        next={}; fn(c); return;
    }
    const U item=U(c->args[0]);
    const L buffer=c->args[1]; // return cells can overlap the VM argument area
    fn(c);
    if(!next.item || item!=next.item || !U(c->out[0]) || !fresh()){ next={}; return; }
    auto data=reinterpret_cast<unsigned char*>(buffer);
    U category,kit;
    memcpy(&category,data+4,sizeof category);
    memcpy(&kit,data+24,sizeof kit);
    if(category!=0x5E6761A0 || kit!=next.kit){ next={}; return; }
    if(next.phase==Key){
        next.phase=Category; next.buffer=buffer;
    }else if(next.phase==Category && next.buffer!=buffer){
        next.phase=Selected;
        InterlockedIncrement(&lookups);
        InterlockedExchange(&lastSource,LONG(kit));
        if(next.scanned && kit!=black){
            memcpy(data+24,&black,sizeof black);
            InterlockedIncrement(&early);
        }
    }else if(next.phase!=Selected) next={};
}
// Some callers already have the inventory record. Accept the creation only
// after exact model + player coordinates AND the matching item lookups.
static void selectKit(Call* c){
    const Pending p=next;
    next={};
    auto make=reinterpret_cast<Handler>(original);
    if(c && c->argc>=0){
        InterlockedIncrement(&rawCreates);
        InterlockedExchange(&createCells,c->argc);
    }
    if(c && c->args && c->argc>0){
        const U current=U(c->args[0]);
        for(U k:kits) if(k==current){
            InterlockedIncrement(&creations);
            InterlockedExchange(&lastArgc,c->argc);
            InterlockedExchange(&lastRetc,c->retc);
            if(current==black) break;
            L now=GetTickCount64();
            if(p.phase==Located && c->out && c->argc==8 && p.kit==current &&
               now-p.stamp<=32 && owner(p.ped,now)==p.character &&
               (p.xy || p.z) && p.xy==c->args[1] && p.z==U(c->args[2]) &&
               !c->args[3] && !U(c->args[4]) && U(c->args[5])==1 && !c->args[6]){
                L args[8]; memcpy(args,c->args,sizeof args);
                args[0]=black;
                Call local=*c; local.args=args;
                make(&local);
                InterlockedIncrement(&fallback);
                return;
            }
            InterlockedIncrement(&declined);
            break;
        }
    }
    make(c);
}
static void observed(){
    char msg[152];
    snprintf(msg,sizeof msg,"[BlackGear] bag totals itemReads=%ld cells=%ld allKitCalls=%ld cells=%ld",
        InterlockedCompareExchange(&rawQueries,0,0),InterlockedCompareExchange(&infoCells,0,0),
        InterlockedCompareExchange(&rawCreates,0,0),InterlockedCompareExchange(&createCells,0,0));
    logLine(msg);
}
static void report(){
    static L last=0;
    L now=GetTickCount64();
    if(now-last<500) return;
    last=now;
    LONG a=InterlockedExchange(&searches,0), b=InterlockedExchange(&lookups,0);
    LONG d=InterlockedExchange(&requests,0), e=InterlockedExchange(&creations,0);
    LONG f=InterlockedExchange(&declined,0), g=InterlockedExchange(&early,0);
    LONG h=InterlockedExchange(&fallback,0);
    if(!a && !b && !d && !e && !f && !g && !h) return;
    char msg[228];
    snprintf(msg,sizeof msg,"[BlackGear] bag scan=%ld pair=%ld source=%08X early=%ld model=%ld create=%ld shape=%ld/%ld fallback=%ld pass=%ld",
        a,b,b?U(InterlockedCompareExchange(&lastSource,0,0)):0,g,d,e,
        e?InterlockedCompareExchange(&lastArgc,0,0):0,e?InterlockedCompareExchange(&lastRetc,0,0):0,h,f);
    logLine(msg);
}
static bool start(HMODULE module){
    size_t bytes=0;
    auto image=static_cast<unsigned char*>(getGameImage(&bytes));
    bool ok=getGameVersion()==1794606036u && image && bytes>=infoRva+85 &&
        memcmp(image+createRva+121,&create,sizeof create)==0 &&
        memcmp(image+infoRva+77,&info,sizeof info)==0 &&
        !memcmp(image+createRva,expected,sizeof expected) &&
        !memcmp(image+infoRva,infoExpected,sizeof infoExpected) &&
        nativeExists(info) && nativeExists(create);
    constexpr L watched[]={scan,isPed,validKey,request,coords};
    for(L id:watched) ok=ok && nativeExists(id) && nativeWatch(id,watch);
    if(!ok || hookInstall(module,image+createRva,reinterpret_cast<void*>(selectKit),&original,
                        expected,sizeof expected)<=0 ||
              hookInstall(module,image+infoRva,reinterpret_cast<void*>(lookup),&readInfo,
                        infoExpected,sizeof infoExpected)<=0){
        logLine("[BlackGear] Duffle selection unavailable; original kits retained.");
        return false;
    }
    logLine("[BlackGear] Player duffle selector active; inventory lookup + creation, target 8BCE06CA.");
    return true;
}
}
