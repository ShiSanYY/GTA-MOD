#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "gear.hpp"
using namespace gear;

// ViceHook public plugin ABI. NativeDB names/IDs: see NOTICE.md.
#ifdef OFFLINE
#define IMPORT
#else
#define IMPORT __declspec(dllimport)
#endif
extern "C" {
IMPORT void scriptRegister(HMODULE,void(*)());
IMPORT void scriptUnregister(HMODULE);
IMPORT void unloadHandlerRegister(HMODULE,void(*)());
IMPORT void scriptWait(DWORD);
IMPORT void nativeInit(L);
IMPORT void nativePush64(L);
IMPORT L* nativeCall();
IMPORT BOOL nativeExists(L);
IMPORT void logLine(const char*);
IMPORT U getGameVersion();
}


namespace {
constexpr L playerIndex=0x26A8372BB81C7A4FULL, playerPed=0x6471F11FF69D8A77ULL,
    playerHash=0x6BB683FC651CCE47ULL, partnerActive=0x11826210DD9800F0ULL,
    partnerPed=0xDA47D31E9BE29968ULL, partnerHash=0xD619914E19AA62DDULL,
    exists=0xD1F0E9882BD42914ULL, dead=0x7736AFC7CCE82124ULL, isMale=0x8B7745B99260A055ULL,
    entering=0x27C85A0306D96E51ULL, usingVehicle=0xE5D157829F6B52FEULL,
    isVehicle=0xA03313B33C26950BULL, getModel=0x6DEF2C9A2589560CULL,
    registeredInt=0x3F960D8D8DCAAD87ULL, hasInt=0xCB9B2320262E3240ULL,
    readInt=0x889D0264BB249D8DULL, writeInt=0xAD59F6F01770B280ULL, removeInt=0x85F775E2D4580A78ULL,
    attachment=0x198C46E39DEC3567ULL, isObject=0x5C8A0210F5D85AB9ULL,
    itemHash=0x5EBD4F93250CD485ULL, getTint=0x04745BDC452B1AF1ULL,
    kitHash=0x24F3F576C9731D15ULL;
constexpr L required[]={playerIndex,playerPed,playerHash,partnerActive,partnerPed,partnerHash,exists,
    dead,isMale,entering,usingVehicle,isVehicle,getModel,registeredInt,hasInt,readInt,writeInt,removeInt};
constexpr L bagApi[]={attachment,isObject,itemHash,getTint,kitHash};

void push(Entity e){nativePush64(e.a);nativePush64(e.b);}
void push(U v){nativePush64(v);}
void push(Entity* e){nativePush64(reinterpret_cast<L>(e));}
template<class R=U,class... Args> R invoke(L id, Args... args){
    nativeInit(id);
    (push(args),...);
    R value{};
    if(const L* data=nativeCall()) memcpy(&value,data,sizeof(value));
    return value;
}
bool alive(Entity e){ return e && invoke(exists,e); }

struct Game {
    bool observe;
    Entity seen[2][3];
    bool validVehicle(Entity e){return alive(e) && invoke(isVehicle,e);}
    bool registered(U k){return invoke(registeredInt,k,3u)!=0;}
    bool has(Entity e,U k){return invoke(hasInt,e,k)!=0;}
    U read(Entity e,U k){return invoke(readInt,e,k);}
    bool write(Entity e,U k,U v){return invoke(writeInt,e,k,v)!=0;}
    void erase(Entity e,U k){invoke(removeInt,e,k);}
    void selected(Actor a,U v){
        char line[156];
        snprintf(line,sizeof line,"[BlackGear] %s vehicle=%016llX helmet=%08X (selection only)",
            a.character==Jason?"Jason":"Lucia",(unsigned long long)a.model,v);
        logLine(line);
    }
    Actor actor(bool partner){
        Actor a{};
        if(partner && !invoke(partnerActive)) return a;
        a.ped=invoke<Entity>(partner?partnerPed:playerPed);
        if(!alive(a.ped) || invoke(dead,a.ped,0u)) return {};
        a.character=partner?invoke(partnerHash):invoke(playerHash,invoke(playerIndex));
        if(a.character!=Jason && a.character!=Lucia) return {};
        a.male=invoke(isMale,a.ped)!=0;
        Entity e=invoke<Entity>(entering,a.ped,1u);
        if(!validVehicle(e)) e=invoke<Entity>(usingVehicle,a.ped,1u);
        if(validVehicle(e)){
            a.vehicle=e;
            a.model=invoke<L>(getModel,e);
        }
        return a;
    }
    void bags(Actor a){
        if(!observe) return;
        auto &last=seen[a.character==Lucia];
        for(int i=0;i<3;i++){
            Entity e=invoke<Entity>(attachment,a.ped,slots[i]);
            if(e==last[i]) continue;
            last[i]={};
            if(!alive(e)||!invoke(isObject,e)) continue;
            const L model=invoke<L>(getModel,e);
            last[i]=e;
            if(model!=duffleA && model!=duffleB) continue;
            char line[162];
            U kit=invoke(kitHash,&e);
            snprintf(line,sizeof line,"[BlackGear] %s duffle=%c slot=%d kit=%08X item=%08X tint=%u (observed)",
                a.character==Jason?"Jason":"Lucia",model==duffleA?'A':'B',i,
                kit,invoke(itemHash,e),invoke(getTint,e));
            logLine(line);
        }
    }
};
bool ready(Game& g){
    if(getGameVersion()!=1794606036u){
        logLine("[BlackGear] Unsupported game build. Disabled.");
        return false;
    }
    for(L id:required) if(!nativeExists(id)){
        logLine("[BlackGear] Missing required native. Disabled.");
        return false;
    }
    g.observe=true;
    for(L id:bagApi) if(!nativeExists(id)) g.observe=false;
    logLine(g.observe?"[BlackGear] 0.4.0 helmet selection and read-only bag observation enabled.":
                      "[BlackGear] Helmet alpha enabled. Duffle observation unavailable.");
    return true;
}
void frame(Game& game,Engine& engine){
    Actor a=game.actor(false);
    Actor b=a.ped?game.actor(true):Actor{};
    engine.step(game,a,b);
}
Game runtime{};
Engine controller{};
void cleanup(){
    for(auto& s:controller.sessions) s.release(runtime);
}
#ifndef OFFLINE
void run(){
    bool enabled=ready(runtime);
    for(;;){
        if(enabled) frame(runtime,controller);
        scriptWait(enabled?0:10000);
    }
}
#endif
}
#ifndef OFFLINE
extern "C" BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        unloadHandlerRegister(self,cleanup);
        scriptRegister(self,run);
    }
    if(reason==DLL_PROCESS_DETACH) scriptUnregister(self);
    return TRUE;
}
#endif
