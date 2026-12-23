// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>

typedef struct { uint64_t a,b; } Entity;
static inline bool equal(Entity x, Entity y) {return x.a==y.a && x.b==y.b;}
static inline bool exists(Entity x) {return x.a!=0 || x.b!=0;}
enum Phase {OFF, ENTERING, SEATED};
static inline bool clock_visible(int phase){return phase==SEATED;}
enum Action { SIT=1, AMBIENCE=4, INHALE=8, EXHALE=16, FINISH=32, BLOCK=64, HOLD=128 };
typedef struct {
    enum Phase phase;
    Entity ped,car;
    int health;
    uint32_t since,breathAt,lostAt;
    bool breathing,held,releaseGuard,missing;
} Session;
typedef struct {
    Entity ped,car;
    uint32_t now;
    int health;
    float groundSpeed;
    bool toggle,interrupted,allowed,available,stationary,ownPose,ready,exiting;
    bool left,right,move;
} Input;
static inline unsigned transition(Session *s,Input in) {
    unsigned a=0;
    if(!in.left && !in.right) s->releaseGuard=false;
    if(s->phase==OFF) {
        if(s->releaseGuard) return BLOCK;
        if(exists(in.car) || !in.toggle || in.interrupted || !in.allowed || !in.available || !in.stationary || !exists(in.ped)) return 0;
        *s=(Session){.ped=in.ped,.car=in.car,.health=in.health,.since=in.now,
                     .phase=ENTERING};
        return BLOCK | SIT;
    }
    const bool requested=in.toggle || in.move;
    const bool same=equal(in.ped,s->ped) && equal(in.car,s->car);
    // A single missing scenario sample does not prove the player got up.
    // Suspend acceleration immediately, but allow a short stationary recovery.
    if(s->phase==SEATED && !in.exiting && !in.ownPose && in.stationary && same && in.allowed &&
       !in.interrupted && !requested && in.health>=s->health){
        if(!s->missing){s->missing=true;s->lostAt=in.now;}
        if(in.now-s->lostAt<350)return BLOCK;
    }
    s->missing=false;
    if(requested || in.exiting || in.interrupted || !in.allowed || !same || in.health<s->health ||
       (s->phase==ENTERING && in.now-s->since>15000) ||
       (s->phase==SEATED && !in.ownPose)) {
        *s=(Session){.releaseGuard=in.left||in.right};
        return a|FINISH|(s->releaseGuard?BLOCK:0);
    }
    s->health=in.health;
    if(s->phase==ENTERING) {
        if(!in.ownPose || !in.ready || in.now-s->since<900) return BLOCK;
        s->phase=SEATED;
        a|=AMBIENCE;
    }
    const bool both=in.left&&in.right;
    if(both!=s->breathing) {
        s->breathing=both;
        s->breathAt=in.now;
        s->held=false;
        if(s->phase==SEATED) a|=both?INHALE:EXHALE;
    } else if(both && !s->held && s->phase==SEATED && in.now-s->breathAt>=6300) {
        s->held=true; a|=HOLD;
    }
    return a|BLOCK;
}

// Advance in game minutes. The remainder is a fraction of a minute with
// denominator dayMs, independent of the changing native minute duration.
typedef struct {uint32_t residual;bool valid;} DayPace;
static inline uint32_t day_step(DayPace *p,uint32_t elapsed,uint32_t dayMs,
                                uint32_t minute,uint32_t previous) {
    if(!p->valid){
        p->residual=(uint32_t)((uint64_t)previous*dayMs/minute);
        p->valid=true;
    }
    uint64_t total=p->residual+1440ull*elapsed;
    p->residual=(uint32_t)(total%dayMs);
    uint32_t frac=(uint32_t)(((uint64_t)p->residual*minute+dayMs/2)/dayMs);
    return (uint32_t)(total/dayMs)*minute+(frac<minute?frac:minute-1);
}
static inline int64_t stamp(int y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec){
    static const int start[]={0,31,59,90,120,151,181,212,243,273,304,334};
    if(y<1970||y>9999||m>11||!d||d>31||h>23||min>59||sec>59)return -1;
    int a=y-1,leap=y%4==0 && (y%100!=0||y%400==0);
    int days=365*a+a/4-a/100+a/400+start[m]+(m>1 && leap)+d-1;
    return (int64_t)days*86400+h*3600+min*60+sec;
}
static inline bool clock_text(char out[9],int h,int m,int sec) {
    if((unsigned)h>23 || (unsigned)m>59 || (unsigned)sec>59) return false;
    return snprintf(out,9,"%02d:%02d:%02d",h,m,sec)==8;
}
