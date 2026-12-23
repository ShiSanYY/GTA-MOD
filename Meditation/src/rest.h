// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
// gamemodes (17CA1D94), 255C96 -> 1F9369. Record 8 is last rest,
// 9 is last food. Never synthesize a sleep event or call a time setter.
enum { REST_SECONDS=4*3600, REST_TIMEOUT=15000 };
typedef struct {
    int64_t last;
    uint32_t sampled,seconds;
    bool tracking,earned;
} RestClock;
static RestClock restClock;
static bool rest_elapsed(RestClock *r,bool valid,int64_t stampNow,uint32_t now){
    if(!valid || stampNow<0){r->tracking=false;return false;}
    if(r->tracking && !r->earned){
        int64_t delta=stampNow-r->last;
        uint32_t ms=now-r->sampled;
        // DaySeconds is at least 20. Discard rewinds, time warps and lost ticks.
        if(delta<0 || ms>1500 || delta>120+(int64_t)ms*5)r->seconds=0;
        else r->seconds+=(uint32_t)delta;
    }
    r->tracking=true;r->last=stampNow;r->sampled=now;
    if(r->earned || r->seconds<REST_SECONDS)return false;
    r->earned=true;return true;
}
static volatile LONG restRole,restTime,restStage,restApplied,restPaths;
static Entity restPed;
static volatile LONG restMiss,restOffset;
static void rest_cancel(void){
    if(!InterlockedExchange(&restRole,0))return;
    if(restApplied){
        event("Rest ended: timer written, native recovery not verified.");
        return;
    }
    static const char *const stages[]={"no periodic frame","frame","receiver","role/model",
        "tick/flags","stats","timer list","written"};
    char msg[144];
    LONG stage=restStage;
    snprintf(msg,sizeof msg,"Rest cancelled or expired after %s (stage %ld, paths %ld). No record changed.",
        (stage>=0 && stage<=7)?stages[stage]:"unknown",stage,restPaths);
    event(msg);
}
// Called by the script host even after the player leaves meditation.
static void rest_check(DWORD now){
    LONG role=InterlockedCompareExchange(&restRole,0,0);
    if(!role)return;
    if(now-(DWORD)restTime>=REST_TIMEOUT || VAL(GET_IS_LOADING_SCREEN_ACTIVE) ||
       !exists(restPed) || !equal(CALL(PLAYER_PED_ID),restPed) ||
       (LONG)VAL(PLAYER_CHARACTER,VAL(GET_PLAYER_INDEX))!=role ||
       !VAL(DOES_ENTITY_EXIST,REF(restPed)) || VAL(IS_PED_DEAD_OR_DYING,REF(restPed),0))
        rest_cancel();
}
static void request_rest(Entity ped,uint32_t role,uint32_t now,const char *reason){
    if(restRole)rest_cancel();
    restPed=ped;
    InterlockedExchange(&restMiss,0);
    InterlockedExchange(&restOffset,0);
    InterlockedExchange(&restStage,0);
    InterlockedExchange(&restPaths,0);
    InterlockedExchange(&restApplied,0);
    InterlockedExchange(&restTime,(LONG)now);
    InterlockedExchange(&restRole,(LONG)role);
    event(reason);
}
static void rest_dispatch(const Session *before,const Session *after,Input x,int64_t seconds){
    if(InterlockedCompareExchange(&restRole,0,0)){
        if(!equal(x.ped,restPed) || !exists(x.ped) || x.health<=0 ||
           x.now-(uint32_t)restTime>=REST_TIMEOUT){
            rest_cancel();
        }
    }
    bool was=clock_visible(before->phase),is=clock_visible(after->phase);
    if(!was)restClock=(RestClock){0};
    bool valid=(is || was) && !before->missing && !after->missing && x.allowed &&
        !x.interrupted && (!was || (equal(before->ped,x.ped) && equal(before->car,x.car) && x.health>=before->health));
    if(rest_elapsed(&restClock,valid,seconds,x.now)){
        uint32_t role=(uint32_t)VAL(PLAYER_CHARACTER,VAL(GET_PLAYER_INDEX));
        if(role==0xd058819fu || role==0x072b3ff4u){
            request_rest(x.ped,role,x.now,"Rest earned: 4 game hours. Waiting for character condition update.");
        }else event("Rest skipped: unrecognized character.");
    }
    if(!is)restClock=(RestClock){0};
}

// All VM references live only for the duration of this callback.
static bool rest_range(uintptr_t p,size_t n){
    MEMORY_BASIC_INFORMATION m;
    if(p<65536 || (p&7) || p>INTPTR_MAX-n || !VirtualQuery((void*)p,&m,sizeof m))return false;
    return m.State==MEM_COMMIT && (m.Protect==PAGE_READWRITE || m.Protect==PAGE_EXECUTE_READWRITE) &&
           p+n<=(uintptr_t)m.BaseAddress+m.RegionSize;
}
static uint32_t rest_u32(uintptr_t p){uint32_t n;memcpy(&n,(void*)p,4);return n;}
static uintptr_t rest_ptr(uintptr_t p){uintptr_t n;memcpy(&n,(void*)p,8);return n;}
static void rest_stage(LONG stage){
    LONG old=InterlockedCompareExchange(&restStage,0,0);
    while(old<stage){
        LONG seen=InterlockedCompareExchange(&restStage,stage,old);
        if(seen==old)break;
        old=seen;
    }
}
// gamemodes 0BC9C0 / 0BCA8D: each element contains seconds then the
// timer ID. The list count is the number of live rows, not capacity.
typedef struct {uint32_t time,tag;} RestRow;
typedef struct {uint64_t header[5];RestRow rows[];} RestArray;
_Static_assert(offsetof(RestArray,rows)==0x28 && sizeof(RestRow)==8 &&
               offsetof(RestRow,tag)==4,"Unexpected timer array layout");
static LONG *rest_record(uintptr_t obj,unsigned header,uint32_t role,uint32_t encoded){
    uintptr_t stats=rest_ptr(obj+0x48);
    if(!rest_range(stats,header+0x70) || rest_u32(stats+header)!=role)return NULL;
    rest_stage(5);
    uintptr_t list=rest_ptr(stats+header+0x68);
    if(!rest_range(list,header+0x10))return NULL;
    uint32_t count=rest_u32(list+header+8);
    uintptr_t array=rest_ptr(list+header);
    if(count<2 || count>32 || !rest_range(array,count*sizeof(RestRow)))return NULL;
    rest_stage(6);
    // Check the managed array and the previously supported payload
    // references. Every complete, matching view must identify the SAME row.
    uint32_t previous=rest_u32(obj+0x70),food=rest_u32(obj+0x74);
    uintptr_t found=0;
    unsigned match=0,flags=0;
    // For a managed array with a known length and element size, never
    // reinterpret header bytes as rows when a real row fails validation.
    unsigned first=0;
    if(rest_range(array,sizeof(RestArray)) && rest_u32(array+0x10)==sizeof(RestRow) &&
       rest_u32(array+8)>0 && rest_u32(array+8)<=4096){
        if(rest_u32(array+8)<count)return NULL;
        first=offsetof(RestArray,rows);
    }
    for(unsigned start=first;start<=offsetof(RestArray,rows);start+=sizeof(RestRow)){
        if(!rest_range(array,start+count*sizeof(RestRow)))break;
        uintptr_t candidate=0;uint32_t seen=0;
        for(unsigned i=0;i<count;i++){
            uintptr_t row=array+start+i*sizeof(RestRow);
            uint32_t tag=rest_u32(row+offsetof(RestRow,tag)),value=rest_u32(row);
            if(tag>=32 || (seen&(1u<<tag))){candidate=0;flags|=1;break;}
            seen|=1u<<tag;
            if(tag==8){
                flags|=2;
                if(value==previous && value && value<=encoded){candidate=row;flags|=4;}
            }
            if(tag==9){
                flags|=8;
                if(value!=food){candidate=0;break;}
                flags|=16;
            }
        }
        if(!candidate || !(seen&(1u<<9)))continue;
        if(found && found!=candidate){flags|=32;found=0;break;}
        found=candidate;match=start;
    }
    // Retain no VM addresses. Record even a rejected first sample so that
    // reloads and consecutive requests cannot erase the failure evidence.
    if(!found && !InterlockedExchange(&restMiss,1)){
        char msg[156];
        snprintf(msg,sizeof msg,"Rest: no unique timer 8. count=%u checks=%02x header=%u stale=%d future=%d.",
            count,flags,header,previous==0,previous>encoded);
        event(msg);
    }
    if(found)restOffset=match;
    return (LONG*)found;
}
static bool rest_receiver(uintptr_t ref,uint32_t role,uint32_t encoded,uint32_t tick,bool nested){
    if(!rest_range(ref,0x88))return false;
    rest_stage(2);
    uint32_t model=role==0xd058819fu?0xb3634b85u:0x25350e5cu;
    for(unsigned header=0;header<=8;header+=8){
        uintptr_t obj=ref+header;
        if(rest_u32(obj+4)!=role || rest_u32(obj+12)!=model)continue;
        rest_stage(3);
        // Skip disabled and initialization passes. The first-update flag
        // at payload+0x62 would suppress the game's change notification.
        if(rest_u32(obj+0x58)!=tick || (rest_u32(obj+0x50)&4) ||
           (rest_u32(obj+0x60)&0xff0000u) || (rest_u32(obj+0x78)&0xfefe))continue;
        rest_stage(4);
        LONG applied=InterlockedCompareExchange(&restApplied,0,0);
        LONG previous=(LONG)rest_u32(obj+0x70);
        bool tired=(rest_u32(obj+0x78)&1)!=0;
        if(applied){
            // Never write again. Wait until the game has consumed timer 8.
            if(previous==applied && !tired && InterlockedCompareExchange(&restRole,0,(LONG)role)==(LONG)role)
                event("Rest verified: native character state is no longer tired.");
            return true;
        }
        LONG *record=rest_record(obj,header,role,encoded);
        if(!record)continue;
        if(InterlockedCompareExchange(&restRole,0,0)!=(LONG)role ||
           InterlockedCompareExchange(&restApplied,(LONG)encoded,0))return true;
        if(InterlockedCompareExchange(record,(LONG)encoded,previous)!=previous){
            InterlockedCompareExchange(&restRole,0,(LONG)role);
            event("Rest skipped: record changed.");
            return true;
        }
        rest_stage(7);
        char msg[128];
        snprintf(msg,sizeof msg,"Rest applied: timer 8 updated (%s, tired=%d, row_start=%ld). Waiting for native state.",
            nested?"condition":"periodic",tired,restOffset);
        event(msg);
        return true;
    }
    return false;
}
static bool rest_pair(uintptr_t out,uint32_t encoded,const int *fields){
    if(out<59*8 || !rest_range(out-59*8,60*8) ||
       rest_u32(out)!=encoded || rest_u32(out-7*8)!=encoded)return false;
    for(int i=0;i<6;i++)
        if(rest_u32(out-(13-i)*8)!=(uint32_t)fields[i] ||
           rest_u32(out-(6-i)*8)!=(uint32_t)fields[i])return false;
    return true;
}
static void rest_condition(uintptr_t out,int sec,int min,int hour,int day,int month,int year,uint32_t role){
    if((role!=0xd058819fu && role!=0x072b3ff4u) || (uint32_t)restRole!=role ||
       out<27*8 || !rest_range(out-27*8,28*8))return;
    const int fields[]={sec,min,hour,day,month,year};
    uint32_t encoded=rest_u32(out);
    if(!encoded || encoded>INT32_MAX)return;
    for(int i=0;i<6;i++)if(rest_u32(out-(6-i)*8)!=(uint32_t)fields[i])return;
    // 1F93CD: local 20 is encoded just before Method_33 reads timer 8.
    // Only the periodic caller supplies (character, notify=1, elapsed).
    // The other callers (load, initialization) pass notify=0.
    for(unsigned gap=0;gap<=4;gap++){
        uintptr_t args=out-(20+3+gap)*8;
        if(rest_u32(args+8)!=1 || rest_u32(args+16)>encoded)continue;
        // Require the caller's paired date samples and elapsed time as well.
        if(args<132*8)continue;
        for(unsigned size=123;size<=127;size++){
            uintptr_t parent=args-size*8;
            if(!rest_pair(parent+54*8,encoded,fields) || rest_u32(parent)!=rest_u32(args+16))continue;
            rest_stage(1);
            InterlockedOr(&restPaths,2);
            if(rest_receiver(rest_ptr(args),role,encoded,encoded,true))return;
        }
    }
    // 255DBE and its second-character counterpart: two identical readings
    // in locals 41..54. The caller has not stored the new tick yet.
    if(!rest_pair(out,encoded,fields))return;
    rest_stage(1);
    InterlockedOr(&restPaths,1);
    uintptr_t local0=out-54*8;
    uint32_t elapsed=rest_u32(local0);
    if(elapsed>encoded)return;
    // Read the formal parameter instead of requiring the native output
    // argument to be present verbatim on the expression stack.
    for(unsigned gap=0;gap<=4;gap++)
        if(rest_receiver(rest_ptr(local0-(1+gap)*8),role,encoded,encoded-elapsed,false))return;
    if(!rest_range(local0+123*8,6*8))return;
    for(unsigned slot=123;slot<=127;slot++){
        uintptr_t receiver=local0+slot*8;
        if(rest_ptr(receiver+8)==out &&
           rest_receiver(rest_ptr(receiver),role,encoded,encoded-elapsed,false))return;
    }
}
// This native only encodes the seven supplied fields into a local timestamp.
// Always forward it unchanged. The following script update loads record 8
// back into the character and recomputes fatigue and the stamina multiplier.
static void encode_date(int32_t *out,int sec,int min,int hour,int day,int month,int year){
    typedef void (*Encode)(int32_t*,int,int,int,int,int,int);
    ((Encode)(game+0x208d9f0))(out,sec,min,hour,day,month,year);
    uint32_t role=(uint32_t)InterlockedCompareExchange(&restRole,0,0);
    if(enabled && role && GetTickCount()-(uint32_t)restTime<REST_TIMEOUT)
        rest_condition((uintptr_t)out,sec,min,hour,day,month,year,role);
}
