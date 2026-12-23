// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "actions.h"
typedef struct Timer { uint32_t ms,frames,previous; float delta;uint32_t step;float reciprocal,fraction; } Timer;
typedef void (*TimerFn)(Timer*,float,float,bool);
#ifdef MED_TEST
static void mock_time_step(Timer*,float,float,bool);
#endif
static float world_step(float normal,unsigned rate) {
    return fminf(.4f,normal*(float)rate);
}
static void simulation(Timer *timer,float dt,float scale,bool clipped) {
#ifdef MED_TEST
    TimerFn advance=mock_time_step;
#else
    TimerFn advance=(TimerFn)(game+0x2226040);
#endif
    if(enabled && worldBoost && cfg.world>1 && scale==1.f && clipped && fast()){
        // Ask the game for the base step first, including any frame smoothing.
        // Apply the factor once, with a separate cap on the scaled result.
        Timer sample=*timer;
        advance(&sample,dt,1.f,true);
        if(sample.delta>0 && sample.delta<=.067f) {
            advance(timer,world_step(sample.delta,cfg.world),1.f,false);
            return;
        }
    }
    advance(timer,dt,scale,clipped);
}
static volatile LONG lastAdvance;
__declspec(dllexport) int MeditationClockRecent(void){
    DWORD last=(DWORD)InterlockedCompareExchange(&lastAdvance,0,0);
    return last && GetTickCount()-last<=160;
}
static uint32_t calendar(void) {
    static uint32_t lastFrame,realPrev,simPrev;
    static DayPace pace;
    static bool primed;
    uint32_t sim=U32(0xabbef40),frame=U32(0xabbef44);
    if(!enabled || (primed && frame==lastFrame))return sim;
    uint32_t real=wall_ms(),elapsed=real-realPrev,used=sim-simPrev;
    bool continuous=primed && frame-lastFrame==1;
    primed=true;lastFrame=frame;realPrev=real;simPrev=sim;
    if(continuous && elapsed<=160 && used>0 && used<=420 && fast() &&
       !BYTE_AT(0x7f028ea) && U32(0x7f028dc)!=1) {
        uint32_t minute=minute_ms(),prior=U32(0x7f028f0),anchor=U32(0x7f028ec);
        // Do not touch a clock that another system has just reset. Native
        // code consumes all elapsed whole minutes and owns date rollover.
        if(minute && sim-anchor==prior+used && (pace.valid || prior<minute)){
            uint32_t delta=day_step(&pace,elapsed,1000u*cfg.daySeconds,minute,prior);
            U32(0x7f028ec)=sim-delta;
            InterlockedExchange(&lastAdvance,(LONG)GetTickCount());
            return sim;
        }
    }
    pace.valid=false;
    return sim;
}
static uint32_t script_timer(void) {
    if(enabled) {
        if(!readyTick)InterlockedExchange(&readyTick,1);
        script_frame();
    }
    return U32(0xabbef40);
}
static uint32_t script_unscaled(void) {
    if(enabled) {
        if(!readyTick)InterlockedExchange(&readyTick,1);
        script_frame();
    }
    return U32(0xa943768);
}
typedef struct Site { uint32_t rva,target;uintptr_t fn; } Site;
static const Site sites[]={
    {0x2226759,0x2226040,(uintptr_t)simulation},
    {0x15120cb,0x5f2ef0,(uintptr_t)calendar},
    {0x3e8581e,0x5f2ef0,(uintptr_t)script_timer},
    {0x3e857de,0x708d0,(uintptr_t)script_unscaled},
    {0x3cd70f8,0x208d9f0,(uintptr_t)encode_date}
};
static bool untouched(const Site *s) {
    unsigned char *p=game+s->rva;
    int32_t offset;memcpy(&offset,p+1,4);
    return p[0]==0xe8 && s->rva+5+(uint32_t)offset==s->target;
}
static unsigned char *allocate_near(void) {
    SYSTEM_INFO info;GetSystemInfo(&info);
    uintptr_t gran=info.dwAllocationGranularity;
    uintptr_t first=(uintptr_t)game;
    uintptr_t end=first+0x70000000;
    uintptr_t pos=first>0x60000000 ? first-0x60000000:gran;
    for(;pos<end;){
        MEMORY_BASIC_INFORMATION m;
        if(!VirtualQuery((void*)pos,&m,sizeof m))break;
        uintptr_t next=(uintptr_t)m.BaseAddress+m.RegionSize;
        if(next<=pos)break;
        if(m.State==MEM_FREE && next-pos>=4096){
            void *page=VirtualAlloc((void*)pos,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
            if(page)return page;
        }
        pos=(next+gran-1)&~(gran-1);
    }
    return NULL;
}
// Only at game startup. Never replace an existing mod's branch. Use the
// original call ABI, with stable forwarding if a later installation fails.
static bool install(void) {
    if(!expected() || U32(0xab45e80)!=0)return false;
    for(size_t i=0;i<ARRAYSIZE(sites);i++)if(!untouched(&sites[i]))return false;
    unsigned char *page=allocate_near();
    if(!page)return false;
    DWORD old;
    for(size_t i=0;i<ARRAYSIZE(sites);i++){
        unsigned char *slot=page+i*16;
        memcpy(slot,"\xff\x25\0\0\0\0",6);
        memcpy(slot+6,&sites[i].fn,8);
    }
    if(!VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old)){
        VirtualFree(page,0,MEM_RELEASE);return false;
    }
    FlushInstructionCache(GetCurrentProcess(),page,4096);
    for(size_t i=0;i<ARRAYSIZE(sites);i++) {
        if(!untouched(&sites[i]))return false;
        unsigned char *p=game+sites[i].rva;
        intptr_t delta=(intptr_t)(page+16*i)-(intptr_t)(p+5);
        if(delta<INT32_MIN || delta>INT32_MAX)return false;
        int32_t rel=(int32_t)delta;
        if(!VirtualProtect(p,5,PAGE_EXECUTE_READWRITE,&old))return false;
        memcpy(p+1,&rel,4);
        DWORD unused;
        VirtualProtect(p,5,old,&unused);
        FlushInstructionCache(GetCurrentProcess(),p,5);
    }
    InterlockedExchange(&enabled,1);
    return true;
}
