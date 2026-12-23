#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "system.hpp"

namespace assassin {
struct Entity {
    L lo,hi;
    explicit operator bool()const{return lo||hi;}
    bool operator==(Entity o)const{return lo==o.lo && hi==o.hi;}
    bool operator!=(Entity o)const{return !(*this==o);}
};
struct Flow {BOOL running,ticking,busy; int active;};
static_assert(sizeof(Entity)==16 && sizeof(Point)==16 && sizeof(Flow)==16);
using Watcher=void(*)(L,const L*,int,const L*);
#ifndef VH
#define VH __declspec(dllimport)
#endif
extern "C" {
    VH void scriptRegister(HMODULE,void(*)());
    VH void scriptUnregister(HMODULE);
    VH void unloadHandlerRegister(HMODULE,void(*)());
    VH void scriptWait(DWORD);
    VH void nativeInit(L);
    VH void nativePush64(L);
    VH L* nativeCall();
    VH BOOL nativeExists(L);
    VH BOOL nativeWatch(L,Watcher);
    VH U getGameVersion();
    VH void* getGameImage(size_t*);
    VH U getHookVersion();
    VH int getHookFeature(const char*);
    VH BOOL getFlowState(Flow*);
    VH BOOL gameInView();
    VH bool gameStoryKnown();
    VH void logLine(const char*);
    VH BOOL spawnPed(L,Point,float,Entity*);
    VH BOOL spawnVehicle(L,Point,float,Entity*);
    VH BOOL giveWeapon(Entity,U);
}
}
#include "mission.hpp"
namespace assassin {
template<class A> inline void push(A a){
    static_assert(sizeof a<=16);
    L c[2]={}; memcpy(c,&a,sizeof a);
    nativePush64(c[0]); if constexpr(sizeof a>8) nativePush64(c[1]);
}
template<int In,int Out> struct Binding {
    L id;
    template<class R=U,class... A> R operator()(A... a) const {
        static_assert(((int(sizeof(A)+7)/8)+...+0)==In,"wrong native arguments");
        static_assert(Out==0 || (sizeof(R)+7)/8==Out,"wrong result type");
        nativeInit(id);(push(a),...);
        L* cells=nativeCall();
        R out{};
        if constexpr(Out) {if(cells) memcpy(&out,cells,sizeof out);}
        return out;
    }
};
#define N(key,id,in,out) inline constexpr Binding<in,out> key{id};
#include "natives.inc"
#include "hunt_debug.inc"
#undef N
inline bool traceHunt=false;
inline bool huntDiagnosticsAvailable(){
#define N(key,id,in,out) if(!nativeExists(id)){logLine("[Assassin] unavailable hunt diagnostic: " #key);return false;}
#include "hunt_debug.inc"
#undef N
    return true;
}
inline bool compatible(){
    if(getGameVersion()!=1794606036 || getHookVersion()!=0x000D00 || !gameStoryKnown()) return false;
#define N(key,id,in,out) if(!nativeExists(id)){logLine("[Assassin] unavailable: " #key);return false;}
#include "natives.inc"
#undef N
    return true;
}
inline bool exists(Entity e){return e && DOES_ENTITY_EXIST(e);}
inline Point pos(Entity e){return GET_ENTITY_COORDS.operator()<Point>(e,0);}
inline Entity vehicle(Entity e){return GET_VEHICLE_PED_IS_USING.operator()<Entity>(e,0);}
inline Entity driver(Entity e){return GET_DRIVER_OF_VEHICLE.operator()<Entity>(e);}
enum class Gate {loading,dead,fade,playing,clock,camera,unknownFlow,stopped,held,jump,position,unchecked,slow,mission,trial,switching,cinematic,ready};
struct Frame {
    Hero hero; Entity ped; Point at; Time now; bool free,dead,loaded; U focus;
    Gate gate=Gate::loading;
    bool inView=false;
    U checks=0;
    bool canSpawn()const{return free && inView;}
};
// getFlowState walks the script heaps. Only gameplay can request it, never passive observation.
inline bool flowTooSlow=false;
inline void verifyStory(Frame& f){
    if(f.gate!=Gate::unchecked)return;
    if(missionFlag.value){
        int flag=missionFlag.read();
        f.free=false;
        if(flag!=0)f.gate=flag==1?Gate::mission:Gate::unknownFlow;
        else if(IS_PLAYER_SWITCH_IN_PROGRESS())f.gate=Gate::switching;
        else if(IS_CINEMATIC_CAM_RENDERING())f.gate=Gate::cinematic;
        else {f.free=true;f.gate=Gate::trial;}
        return;
    }
    if(flowTooSlow){f.gate=Gate::slow;return;}
    Flow flow{};
    LARGE_INTEGER freq,start,end;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    bool ok=getFlowState(&flow)!=0;
    QueryPerformanceCounter(&end);
    const double ms=1000.0*double(end.QuadPart-start.QuadPart)/double(freq.QuadPart);
    if(ms>32.0){
        flowTooSlow=true;
        char line[144];
        snprintf(line,sizeof line,"[Assassin] getFlowState took %.1f ms. Gameplay disabled for this session.",ms);
        logLine(line);
        f.gate=Gate::slow;
    }else if(!ok)f.gate=Gate::unknownFlow;
    else if(!flow.running)f.gate=Gate::stopped;
    else if(!flow.ticking)f.gate=Gate::held;
    else if(flow.busy)f.gate=Gate::jump;
    else {f.gate=Gate::ready;f.free=true;}
}
inline Frame sample(bool observeAbility=false,bool requireStory=true){
    Frame f{};
    if(GET_IS_LOADING_SCREEN_ACTIVE()) return f;
    f.ped=PLAYER_PED_ID.operator()<Entity>();
    if(!exists(f.ped)) return f;
    U id=GET_PLAYER_INDEX();
    f.hero=Hero(GET_PLAYER_CHARACTER_HASH(id));
    if(!valid(f.hero)) return f;
    f.now=GET_SECONDS_SINCE_BASE_YEAR();
    if(!f.now) return f;
    f.loaded=true;
    f.inView=gameInView()!=0;
    f.dead=IS_ENTITY_DEAD(f.ped)!=0;
    auto blocked=[&](Gate gate){f.gate=gate;return f;};
    if(f.dead)return blocked(Gate::dead);
    auto ability=[&](){return (IS_SPECIAL_ABILITY_ACTIVE(f.ped,0)?1u:0u)|(IS_SPECIAL_ABILITY_ACTIVE(f.ped,1)?2u:0u);};
    if(observeAbility)f.focus=ability();
    // clubdeal 017990 uses the local player index. BF3072E0CFFAE89E checks an interaction handle.
    bool screen=IS_SCREEN_FADED_IN()!=0,playing=IS_PLAYER_PLAYING(id)!=0;
    bool clock=!IS_CLOCK_PAUSED(),camera=IS_GAMEPLAY_CAM_RENDERING()!=0;
    f.checks=screen|(playing<<1)|(clock<<2)|(camera<<3);
    if(!screen)return blocked(Gate::fade);
    if(!playing)return blocked(Gate::playing);
    if(!clock)return blocked(Gate::clock);
    if(!camera)return blocked(Gate::camera);
    f.at=pos(f.ped);
    if(!isfinite(f.at.x)||!isfinite(f.at.y)||!isfinite(f.at.z))return blocked(Gate::position);
    f.gate=Gate::unchecked;
    if(requireStory)verifyStory(f);
    if(!observeAbility)f.focus=ability();
    return f;
}
struct Owned {
    Entity e;
    L model;
    bool present() const {return exists(e) && GET_ENTITY_MODEL.operator()<L>(e)==model;}
    void release(bool discard=false){
        if(present()){
            Entity copy=e;
            if(discard) DELETE_ENTITY(&copy);
            else SET_ENTITY_AS_NO_LONGER_NEEDED(&copy);
        }
        *this={};
    }
    bool create(L key,Point p,float heading,bool car,const char** reason=nullptr){
        auto reject=[&](const char* s){if(reason)*reason=s;return false;};
        if(e)return reject("owned");
        if(IS_SPHERE_VISIBLE(p,car?4.f:2.f))return reject("visible");
        // gamemodes.story000 2F95A6: 1m ped clearance, vehicles and peds.
        if(car?IS_POSITION_OCCUPIED(p,4.f,1,1,1,1,0,Entity{},0)
              :IS_POSITION_OCCUPIED(p,1.f,0,1,1,0,0,Entity{},0))return reject("occupied");
        if(car?!IS_MODEL_A_VEHICLE(key):!IS_MODEL_A_PED(key))return reject("model");
        Entity out{};
        if(!(car?spawnVehicle(key,p,heading,&out):spawnPed(key,p,heading,&out)))return reject("spawn");
        e=out;model=key;
        if(!exists(e)){*this={};return reject("handle");}
        if(!present()){*this={};return reject("model-check");}
        SET_ENTITY_AS_MISSION_ENTITY(e,1,1);
        SET_ENTITY_VISIBLE(e,1);
        return true;
    }
};
}
