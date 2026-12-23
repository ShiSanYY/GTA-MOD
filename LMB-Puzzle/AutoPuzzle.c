// SPDX-License-Identifier: GPL-3.0-or-later
// Offline game add-on for Xbox 1.0.2.1 using the ViceHook script API.
// Controls layout and action IDs: skuza-oss/vodka v0.7.6 native_actions.rs
// HUD state layout: larp-more-better 0.6.3 mousehook.rs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "actions.h"

#define N(a) (sizeof(a)/sizeof((a)[0]))
typedef uintptr_t Addr;
typedef struct { uint32_t puzzle, other; bool camera, radio; } Context;
enum { IDLE, EXPLICIT, INFERRED };

// Only copy small data records within this game instance. Never write game data.
static bool sample(Addr a, void *dest, size_t size) {
    if (a < 65536 || a > 0x7fffffffffffULL-size) return false;
    SIZE_T n=0;
    return ReadProcessMemory(GetCurrentProcess(),(const void *)a,dest,size,&n) && n==size;
}
static uint32_t u32(const unsigned char *p){uint32_t n; memcpy(&n,p,4);return n;}
static uint16_t u16(const unsigned char *p){uint16_t n; memcpy(&n,p,2);return n;}
static Addr ptr(const unsigned char *p){Addr n; memcpy(&n,p,8);return n;}
static bool contains(const uint32_t *arr,size_t n,uint32_t x){
    for(size_t i=0;i<n;i++) if(arr[i]==x)return true;
    return false;
}
static void record(Context *c,uint32_t hash){
    if(contains(puzzles,N(puzzles),hash)) c->puzzle=hash;
    else if(contains(view,N(view),hash)) c->camera=true;
    else if(hash==0x69cf4b1fu)c->radio=true;
    else if(!c->other)c->other=hash;
}
static int decide(Context c,bool gameplay,bool inVehicle,bool aiming){
    if(!gameplay||inVehicle)return IDLE;
    if(c.puzzle)return EXPLICIT;
    // On foot the title also reuses the radio axis for single-stick tasks.
    // The actual radio wheel and its activators are excluded in detect().
    return (c.other||c.radio)&&!c.camera&&!aiming ? INFERRED:IDLE;
}
// The two right-stick axes have stable group slots. Recheck their keys
// before using a cached record and rediscover them if the table changes.
typedef struct { Addr table,axes[2]; unsigned groups; } Cache;
static bool locate(Cache *cache,Addr table,unsigned groups){
    if(!table || !groups || groups>=4096)return false;
    if(cache->table==table && cache->groups==groups && cache->axes[0] && cache->axes[1])return true;
    *cache=(Cache){.table=table,.groups=groups};
    for(unsigned g=0;g<groups;g++){
        unsigned char block[0x790];
        Addr start=table+g*sizeof block;
        if(!sample(start,block,sizeof block))return false;
        for(unsigned slot=0;slot<16;slot++)if(block[slot]<128){
            unsigned off=16+slot*0x78;
            uint32_t key=u32(block+off);
            if(key==0x3012||key==0x3013)cache->axes[key-0x3012]=start+off;
        }
        if(cache->axes[0]&&cache->axes[1])return true;
    }
    return false;
}
static bool observe(Cache *cache,Addr table,unsigned groups,Addr actions,unsigned count,Context *result){
    if(!count||count>=100000||!actions||!locate(cache,table,groups))return false;
    Context c={0};
    for(unsigned axis=0;axis<2;axis++){
        unsigned char rec[40];
        if(!sample(cache->axes[axis],rec,sizeof rec)||u32(rec)!=0x3012+axis){
            *cache=(Cache){0};return false;
        }
        for(unsigned offset=12;offset<=28;offset+=16){
            unsigned n=u32(rec+offset);
            Addr maps[256];
            if(!n)continue;
            if(n>N(maps)||!sample(ptr(rec+offset+4),maps,n*sizeof(Addr)))return false;
            for(unsigned i=0;i<n;i++){
                unsigned char binding[0x42],action[0x31];
                if(!maps[i]||!sample(maps[i],binding,sizeof binding)||binding[0x41]!=1)continue;
                unsigned idx=u16(binding+0x18);
                if(idx>=count)continue;
                if(!sample(actions+idx*0x160u+0x128u,action,sizeof action))return false;
                if(action[0x30]&2)record(&c,u32(action));
            }
        }
    }
    *result=c;return true;
}
// Reject single-frame transitions where the camera controls are being rebuilt.
static bool stable(int kind,unsigned *frames){
    if(!kind){*frames=0;return false;}
    if(*frames<3)++*frames;
    return kind==EXPLICIT||*frames>=3;
}
#ifdef OFFLINE
#include "test.h"
#else
#define API __declspec(dllimport)
API void scriptRegister(HMODULE,void(*)(void));
API void scriptUnregister(HMODULE);
API void scriptWait(DWORD);
API void unloadHandlerRegister(HMODULE,void(*)(void));
API void logLine(const char *);
API uint32_t getGameVersion(void);
API void *getGameBase(void);
API BOOL nativeExists(uint64_t);
API void nativeInit(uint64_t);
API void nativePush64(uint64_t);
API uint64_t *nativeCall(void);
static const uint64_t player=0x6471F11FF69D8A77ULL,vehicle=0xE2DA35F466854298ULL;
static bool inVehicle(void){
    nativeInit(player);uint64_t *r=nativeCall();
    if(!r||!(uint32_t)*r)return true;
    uint32_t ped=(uint32_t)*r;
    nativeInit(vehicle);nativePush64(ped);
    nativePush64(0);nativePush64(0);nativePush64(0);
    r=nativeCall();return !r||(uint32_t)*r!=0;
}
static bool foreground(void){
    HWND w=GetForegroundWindow(); DWORD owner=0;
    return w && GetWindowThreadProcessId(w,&owner) && owner==GetCurrentProcessId() && !IsIconic(w);
}
static bool held(int key){return GetAsyncKeyState(key)<0;}
static bool menu(Addr game){
    Addr hud=0;unsigned char tab[10];
    if(!sample(game+0x0999abd8,&hud,8)||!hud||!sample(hud+32,tab,sizeof tab))return true;
    Addr entries=ptr(tab);unsigned count=u16(tab+8);
    if(!entries||!count||count>4096)return true;
    const uint32_t masks[]={0x2c790e9cu,0x01c46ad2u,0x4ce02008u};
    for(size_t i=0;i<N(masks);i++){
        unsigned lo=0,hi=count;
        while(lo<hi){
            unsigned mid=(lo+hi)/2;
            unsigned char ent[16],comp[0x3b];
            if(!sample(entries+16*mid,ent,sizeof ent))return true;
            if(u32(ent)<masks[i])lo=mid+1;
            else if(u32(ent)>masks[i])hi=mid;
            else {
                Addr obj=ptr(ent+8),fn=0;
                if(obj && sample(obj,comp,sizeof comp) && sample(ptr(comp)+40,&fn,8)
                   && fn==game+0x04df8430 && comp[0x3a]==2 && !u16(comp+0x38)
                   && (u32(comp+0x34)&3)!=1)return true;
                break;
            }
        }
    }
    return false;
}
static int detect(Addr game,Cache *cache,Context *out){
    if(!foreground() || held(VK_TAB)||held('1')||held(VK_LEFT)||held(VK_MENU)||held(VK_F10)||held(VK_ESCAPE))return IDLE;
    unsigned char ctl[12],map[16];
    if(!sample(game+0x0ab77bd4,ctl,12)||!sample(game+0x0ab77e80,map,16))return IDLE;
    if(!observe(cache,ptr(map+8),u32(map)&0x0fffffff,ptr(ctl+4),u32(ctl),out))return IDLE;
    int candidate=decide(*out,true,false,held(VK_RBUTTON));
    if(!candidate)return IDLE;
    const unsigned flags[]={0x09848c01,0x0abbe2e0,0x0abbe2e1,0x07446278};
    for(size_t i=0;i<N(flags);i++){
        unsigned char b=1;
        if(!sample(game+flags[i],&b,1)||b)return IDLE;
    }
    Addr local=0;
    if(!sample(game+0x0ab56e38,&local,8)||!local||menu(game)||inVehicle())return IDLE;
    return candidate;
}
// F16 is an internal secondary binding. No global input hook, no change
// to the player's physical U key, and no mouse or camera writes.
static bool owned;
static void toggle(bool on){
    if(owned==on || (on && (!foreground()||held(VK_F16))))return;
    INPUT event={0};event.type=INPUT_KEYBOARD;event.ki.wVk=VK_F16;
    event.ki.dwFlags=on?0:KEYEVENTF_KEYUP;
    if(SendInput(1,&event,sizeof event)==1)owned=on;
}
static void release(void){toggle(false);}
static void tick(void){
    Addr base=(Addr)getGameBase();
    if(!base||getGameVersion()!=1794606036u||!nativeExists(player)||!nativeExists(vehicle)){
        logLine("[AutoPuzzle] Incompatible title or missing gameplay API; inactive.");
        for(;;)scriptWait(10000);
    }
    logLine("[AutoPuzzle] 1.0 ready; right stick automatic (Xbox 1.0.2.1).");
    Cache cache={0};unsigned frames=0;
    for(;;){
        Context c={0};
        int kind=detect(base,&cache,&c);
        bool was=owned;
        toggle(stable(kind,&frames));
        if(owned!=was){
            char buf[122];
            snprintf(buf,sizeof buf,"[AutoPuzzle] %s action=%08x",owned?(kind==EXPLICIT?"puzzle":"no-camera context"):"released",c.puzzle?c.puzzle:c.other);
            logLine(buf);
        }
        scriptWait(0);
    }
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD why,LPVOID reserved){
    (void)reserved;
    if(why==DLL_PROCESS_ATTACH){
        DisableThreadLibraryCalls(module);
        scriptRegister(module,tick);
        unloadHandlerRegister(module,release);
    }else if(why==DLL_PROCESS_DETACH){
        release();
        scriptUnregister(module);
    }
    return TRUE;
}
#endif
