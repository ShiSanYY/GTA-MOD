// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Xbox 1.0.2.1: 1DC53D0 / 1DC5300 add the same thread ID as
// GET_ID_OF_THIS_THREAD (4F61E80). 2AFCF77 compares BOTH keys.
// Use joaat("meditation_vehicle_sleep"), separate from switchscenes.
enum { FADE_OWNER=0xc83c3961u, FADE_MS=1400, WAKE_LIMIT=10000 };
enum WakeState { WAKE_IDLE, WAKE_PENDING, WAKE_SENT, WAKE_RETRY, WAKE_OBSERVE };
typedef struct {
    enum WakeState state;
    int owner;
    Entity ped,car;
    uint32_t since,sent,last;
    unsigned flags;
} WakeFade;
static WakeFade wakeFade;
static bool awaiting_fade_owner(void){
    return wakeFade.state==WAKE_PENDING || wakeFade.state==WAKE_RETRY;
}
static bool our_wake_fade(Input x){
    return wakeFade.state && x.now-wakeFade.since<WAKE_LIMIT &&
           equal(x.ped,wakeFade.ped) && equal(x.car,wakeFade.car);
}
static bool retry_allowed(void){
    return VAL(FADED_OUT) && !VAL(FADING_IN) && !VAL(GET_IS_LOADING_SCREEN_ACTIVE) &&
           !VAL(PLAYER_SWITCH) && !VAL(CAR_CUT) && !VAL(CAR_CINEMATIC) &&
           !VAL(SAVE_BUSY) && !BYTE_AT(0x9e40e38) && !paused() && foreground() &&
           equal(CALL(PLAYER_PED_ID),wakeFade.ped) && VAL(DOES_ENTITY_EXIST,REF(wakeFade.ped)) &&
           !VAL(IS_PED_DEAD_OR_DYING,REF(wakeFade.ped),0) &&
           equal(CALL(GET_VEHICLE_PED_IS_USING,REF(wakeFade.ped),0),wakeFade.car);
}
// Service even late callbacks after the normal host has consumed the frame.
// A foreign script cannot remove our fade. Never issue an unkeyed fade-in.
static void service_fade_owner(void){
    WakeFade *w=&wakeFade;
    if(!awaiting_fade_owner() || VAL(GET_ID_OF_THIS_THREAD)!=w->owner)return;
    bool retry=w->state==WAKE_RETRY;
    if(retry && (!retry_allowed() || GetTickCount()-w->sent>=WAKE_LIMIT)){
        w->state=WAKE_OBSERVE;return;
    }
    w->state=retry?WAKE_OBSERVE:WAKE_SENT;
    w->sent=GetTickCount();
    CALL(SLEEP_IN,FADE_OWNER,FADE_MS,21);
    char line[112];
    snprintf(line,sizeof line,"Car wake: fade-in %s owner=%d delay=%u ms.",
             retry?"retry":"sent",w->owner,w->sent-w->since);
    event(line);
}
static void release_sleep_fade(int owner,Entity ped,Entity car){
    uint32_t now=GetTickCount();
    wakeFade=(WakeFade){.state=WAKE_PENDING,.owner=owner,.ped=ped,.car=car,
                        .since=now,.last=now,.flags=~0u};
    char line[112];
    snprintf(line,sizeof line,"Car wake: release owner=%d caller=%d spinner=%d loading=%d.",
             owner,VAL(GET_ID_OF_THIS_THREAD),VAL(BUSY_SPINNER),VAL(GET_IS_LOADING_SCREEN_ACTIVE));
    event(line);
    service_fade_owner();
}
// No menu, engine, clock or rest ownership beyond finish_sleep().
static void trace_wake(uint32_t now){
    WakeFade *w=&wakeFade;
    if(!w->state)return;
    bool visible=VAL(FADED_IN);
    uint32_t elapsed=now-w->since,gap=now-w->last;
    if(!visible && gap<200 && w->flags!=~0u)return;
    bool dark=VAL(FADED_OUT),fading=VAL(FADING_IN),spinner=VAL(BUSY_SPINNER);
    bool loading=VAL(GET_IS_LOADING_SCREEN_ACTIVE),saving=VAL(SAVE_BUSY),swap=VAL(PLAYER_SWITCH);
    unsigned flags=visible | dark<<1 | fading<<2 | spinner<<3 | loading<<4 | saving<<5 | swap<<6;
    // Limit retries, never discard the first release solely because
    // the creator was suspended (e.g. while the game was paused).
    bool expired=w->state!=WAKE_PENDING && now-w->sent>=WAKE_LIMIT;
    if(flags!=w->flags || gap>=1500 || expired){
        char line[160];
        snprintf(line,sizeof line,"Car wake +%u ms: in=%d out=%d fadingIn=%d spinner=%d loading=%d saving=%d switch=%d gap=%u ms.",
                 elapsed,visible,dark,fading,spinner,loading,saving,swap,gap);
        event(line);
    }
    w->flags=flags;w->last=now;
    if(visible || expired || (awaiting_fade_owner() && !VAL(IS_THREAD_ACTIVE,w->owner,0))){
        if(!visible)event("Car wake: screen not verified, owner retired or observation expired.");
        *w=(WakeFade){0};return;
    }
    if(fading || loading || swap){
        if(w->state!=WAKE_PENDING)w->state=WAKE_OBSERVE;
    }else if(w->state==WAKE_SENT && now-w->sent>=FADE_MS+400 && retry_allowed()){
        w->state=WAKE_RETRY;
        service_fade_owner();
    }
}
