// SPDX-License-Identifier: GPL-3.0-or-later
// Script ABI reference: worldsmith by worldsmithh and the ViceHook SDK.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#include <string.h>
#include "state.h"

static unsigned char *game;
static wchar_t logpath[1024];
static void event(const char *msg) {
    HANDLE h=CreateFileW(logpath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE) return;
    char line[320]; DWORD wrote;
    snprintf(line,sizeof line,"[%lu] %s\r\n",GetTickCount(),msg);
    WriteFile(h,line,(DWORD)strlen(line),&wrote,NULL);
    CloseHandle(h);
}
static struct Settings {
    unsigned key,daySeconds,world;
    bool vehicle,sound,fx,music,hud,camera,quiet,mouseGate,prompts;
    unsigned fallback;
} cfg={VK_F12,30,3,true,true,true,true,true,true,true,true,true,3};
static bool configure(void) {
    int argc=0;
    wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc),path[1024],*leaf=NULL;
    if(!argv)return false;
    DWORD n=(argc>=3 && !wcscmp(argv[1],L"run"))?GetFullPathNameW(argv[2],1024,path,&leaf):0;
    LocalFree(argv);
    if(!n || n>990 || !leaf || _wcsicmp(leaf,L"game_scarlett_master.exe")) return false;
    wchar_t test[1024];
    DWORD len=GetEnvironmentVariableW(L"MEDITATION_TEST_DIR",test,1024);
    if(len){
        if(len>990 || !GetFullPathNameW(test,1024,path,NULL) || wcslen(path)>990)return false;
        wcscat(path,L"\\");leaf=path+wcslen(path);
    }
    wcscpy(leaf,L"meditation.log");wcscpy(logpath,path);
    wcscpy(leaf,L"meditation.ini");
    #define READ(k,v) GetPrivateProfileIntW(L"Meditation",L##k,v,path)
    if(READ("Enabled",0)!=1) return false;
    cfg.key=READ("ToggleVK",VK_F12);
    cfg.daySeconds=READ("DaySeconds",30);
    cfg.world=READ("WorldRate",3);
    cfg.camera=READ("Camera",1)==1;
    cfg.quiet=READ("QuietPose",1)==1;
    cfg.mouseGate=READ("MouseGate",1)==1;
    cfg.fallback=READ("ScenarioFallback",3);
    if(cfg.fallback>3)cfg.fallback=3;
    cfg.prompts=READ("Prompts",1)==1;
    cfg.vehicle=READ("Vehicles",1)==1; cfg.hud=READ("ShowClock",1)==1;
    cfg.sound=READ("BreathAudio",1)==1; cfg.fx=READ("Effects",1)==1; cfg.music=READ("Music",1)==1;
    #undef READ
    if(cfg.key<8 || cfg.key>254 || cfg.world<1 || cfg.world>10 || cfg.daySeconds<20 || cfg.daySeconds>600) {
        event("Invalid key or rates. Plugin inactive."); return false;
    }
    return true;
}
#define U32(rva) (*(volatile uint32_t*)(game+(rva)))
#define BYTE_AT(rva) (*(volatile unsigned char*)(game+(rva)))
static bool paused(void){return BYTE_AT(0xabbe2e0)||BYTE_AT(0xabbe2e1);}
static volatile LONG mouseHeld;
#ifdef MED_TEST
static bool keys[256],focus=true;
static bool down(int vk){return keys[vk] || ((vk==1||vk==2) && (mouseHeld&vk));}
static HWND foreground(void){return (HWND)(uintptr_t)focus;}
#else
static bool down(int vk) {
    if((vk==VK_LBUTTON || vk==VK_RBUTTON) && (mouseHeld&vk))return true;
    return (GetAsyncKeyState(vk)&0x8000)!=0;
}
static HWND foreground(void) {
    HWND h=GetForegroundWindow();DWORD pid=0;
    if(h) GetWindowThreadProcessId(h,&pid);
    return pid==GetCurrentProcessId() && !IsIconic(h) ? h:NULL;
}
#endif

#define N(id,addr,hash,args,results,offset) id,
enum Id {
#include "natives.inc"
#include "sleep_natives.inc"
    COUNT_IDS
};
#undef N
#define N(id,addr,hash,args,results,offset) {addr,hash,args,results,offset},
static const struct Binding {unsigned addr;uint64_t hash;unsigned args,results,offset;} bindings[]={
#include "natives.inc"
#include "sleep_natives.inc"
};
#undef N
static bool expected(void){
    IMAGE_DOS_HEADER *dos=(void*)game;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<1 || dos->e_lfanew>4096)return false;
    IMAGE_NT_HEADERS64 *nt=(void*)(game+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp!=0x6af783d4 ||
       nt->OptionalHeader.SizeOfImage!=0x0b06d000 || nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64)return false;
    for(int i=0;i<CAR_MODEL;i++){
        const struct Binding *b=&bindings[i];
        if(memcmp(game+b->addr+b->offset,&b->hash,8)!=0)return false;
    }
    return !memcmp(game+0x5f2ef0,"\x8b\x05\x4a\xc0\x5c\x0a\xc3",7)
        && !memcmp(game+0x2226040,"\x45\x84\xc9\x74\x51",5);
}
typedef struct {uint64_t *args,*out; int argc,retc;} Context;
#ifdef MED_TEST
static Entity invoke(enum Id id,uint64_t *args,size_t count);
#else
static Entity invoke(enum Id id,uint64_t *args,size_t count){
    const struct Binding *b=&bindings[id];
    _Alignas(16) uint64_t out[16]={0},a[32]={0};
    if(count!=b->args || count>32)return (Entity){0};
    if(count)memcpy(a,args,count*8);
    Context ctx={a,out,(int)count,(int)b->results};
    ((void (*)(Context*))(game+b->addr))(&ctx);
    return (Entity){out[0],out[1]};
}
#endif
#define CALL(id,...) invoke(id,(uint64_t[]){0,__VA_ARGS__}+1,sizeof((uint64_t[]){0,__VA_ARGS__})/8-1)
#define VAL(id,...) ((int)CALL(id,__VA_ARGS__).a)
#define REF(p) (p).a,(p).b
static float speed(Entity p) {
    uint32_t u=(uint32_t)VAL(GET_ENTITY_SPEED,REF(p));float f;memcpy(&f,&u,4);return f;
}
enum { INTERRUPT_HARD=1, INTERRUPT_STALL=2 };
static volatile LONG carActive;
static volatile LONG active,worldBoost,boost,pending,pendingMove,keyPressedAt,cancelled,heartbeat,enabled,readyTick,releaseLatch,finishing;
// Ignore the game's mappings for these two buttons only while the game has
// foreground focus. No pointer coordinates or activity history are stored.
static bool mouse_edge(int button,bool pressed,bool focused){
    if(!focused || !cfg.mouseGate || (!active&&!finishing&&!releaseLatch&&!mouseHeld))return false;
    if(pressed)InterlockedOr(&mouseHeld,button);
    else {
        if(!(InterlockedAnd(&mouseHeld,~button)&button))return false;
        InterlockedExchange(&boost,0);
    }
    return true;
}
static bool movement_down(void){
    return down('W') || down('A') || down('S') || down('D');
}
// Latch a press between script ticks, but never let movement initiate a session.
static void queue_move_exit(void){
    LONG phase=active;
    if((phase==ENTERING || phase==SEATED) && movement_down()){
        InterlockedExchange(&pendingMove,1);
        InterlockedExchange(&boost,0);
    }
}
static bool fresh(void) {
    return (DWORD)(GetTickCount()-(DWORD)InterlockedCompareExchange(&heartbeat,0,0))<=160;
}
static bool fast(void){
    return boost && fresh() && !cancelled && !paused() && !BYTE_AT(0x9e40e38)
        && down(VK_LBUTTON) && down(VK_RBUTTON) && foreground();
}
