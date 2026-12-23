#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
namespace iv {
using U=uint32_t;
using L=uint64_t;
struct Ped {
    L lo,hi;
    explicit operator bool() const {return lo||hi;}
    bool operator==(Ped b) const {return lo==b.lo && hi==b.hi;}
};
struct Point {float x,y,z,w;};
static_assert(sizeof(Ped)==16 && sizeof(Point)==16);
inline const vise_host_api_v1* host=nullptr;
#ifdef IV_SIM
constexpr bool diagnostic=true;
#else
constexpr bool diagnostic=false;
#endif
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptUnregister(HMODULE);
__declspec(dllimport) void unloadHandlerRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) void nativeInit(L);
__declspec(dllimport) void nativePush64(L);
__declspec(dllimport) L* nativeCall();
__declspec(dllimport) BOOL nativeExists(L);
__declspec(dllimport) U getGameVersion();
__declspec(dllimport) U getHookVersion();
__declspec(dllimport) bool gameStoryKnown();
__declspec(dllimport) BOOL gameInView();
__declspec(dllimport) void* getGameImage(size_t*);
__declspec(dllimport) void logLine(const char*);
}
template<class... A> void trace(const char* fmt,A... args){
    char line[256]="[Injury] ";
    if constexpr(sizeof...(args))snprintf(line+9,sizeof(line)-9,fmt,args...);
    else snprintf(line+9,sizeof(line)-9,"%s",fmt);
    logLine(line);
}
template<class T> void push(T v){
    static_assert(sizeof(T)<=16);
    L a[2]={};
    memcpy(a,&v,sizeof v);
    nativePush64(a[0]);
    if constexpr(sizeof(T)>8)nativePush64(a[1]);
}
inline bool callFault=false;
template<int I,int O> struct Native {
    L id;
    template<class R=U,class... A> R operator()(A... args) const {
        static_assert((0+...+int((sizeof(A)+7)/8))==I);
        static_assert(!O || (sizeof(R)+7)/8==O);
        nativeInit(id);
        (push(args),...);
        L* cells=nativeCall();
        R result{};
        if constexpr(O){
            if(cells)memcpy(&result,cells,sizeof result);
            else callFault=true;
        }
        return result;
    }
};
namespace api {
#define N(name,id,i,o) inline constexpr Native<i,o> name{id};
#include "natives.inc"
#undef N
}
// The single byte read by the test is the destination of SET_MISSION_FLAG.
// Require the exact game image and both instruction sequences before reading.
struct Mission {
    const volatile unsigned char* byte=nullptr;
    bool bind(){
        size_t size=0;
        auto p=static_cast<const unsigned char*>(getGameImage(&size));
        if(!p || size!=0xB06D000)return false;
        constexpr unsigned char caller[]={0x83,0x38,0,0x0F,0x95,0xC1,0xE8,0xC4,0x4F,0,0};
        constexpr unsigned char writer[]={0x38,0x0D,0x52,0xB0,0xFA,5,0x74,6,0x88,0x0D,0x4A,0xB0,0xFA,5,0xC3};
        __try {
            if(memcmp(p+0x3E90E11,caller,sizeof caller)||memcmp(p+0x3E95DE0,writer,sizeof writer))return false;
            byte=p+0x9E40E38;
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    int read() const {
        __try {return byte?*byte:-1;} __except(EXCEPTION_EXECUTE_HANDLER){return -1;}
    }
};
inline Mission mission;
inline bool armTelemetry=true;
constexpr bool optionalRead(L id){
    return id==api::bone.id || id==api::bonePos.id || id==api::forward.id;
}
inline bool ready(){
    if(!host || getGameVersion()!=1794606036 || getHookVersion()!=0x1400 || !gameStoryKnown() || !mission.bind()){
        trace("incompatible game, hook, story or mission layout. Disabled");return false;
    }
#define N(name,id,i,o) if(!nativeExists(id)){if(optionalRead(id)){armTelemetry=false;trace("missing " #name ". Arm telemetry off");}else{trace("missing " #name ". Disabled");return false;}}
#include "natives.inc"
#undef N
    return true;
}
}
