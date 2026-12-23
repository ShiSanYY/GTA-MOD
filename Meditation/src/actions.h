// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "runtime.h"
#include "rest.h"
static Session session;
static int bank=-1,asset=-1,inSound=-1,outSound=-1;
static bool startedMusic;
#include "flow.h"
static int ambientSet=-1,ambientClip=-1;
static void audio_prepare(void) {
    if(cfg.music){
        ambientSet=VAL(AMBIENT_SET,0xe6dfb40du);
        if(ambientSet>=0)ambientClip=VAL(AMBIENT_CLIP,ambientSet,0xbfd1b4f1u);
        if(ambientClip>=0){CALL(AMBIENT_PLAY,ambientClip);event("Native ambient loop requested.");}
        else event("Ambient loop unavailable.");
    }
    if(!cfg.sound)return;
    bank=VAL(BANK,0x8bf89a5au,0);
    if(bank<0){event("Soundbank unavailable.");return;}
    CALL(LOAD_BANK,bank);
    asset=VAL(ASSET,0,0xe59ee7fau,0);
    if(asset<0){event("Breath asset unavailable.");return;}
    inSound=VAL(ITEM,asset,0xd8cb019au,1,0);
    outSound=VAL(ITEM,asset,0x90df813au,1,0);
    if(inSound<0 || outSound<0)event("Missing breath item.");
}
static void audio_close(void) {
    for(size_t i=0;i<ARRAYSIZE(effect);i++)stop_fx((int)i);
    if(startedMusic)CALL(MUSIC,0x0aff38c5u);
    if(ambientClip>=0){
        CALL(AMBIENT_STOP,ambientClip);
        CALL(AMBIENT_RELEASE,ambientClip);
    }
    if(ambientSet>=0)CALL(SET_RELEASE,ambientSet);
    ambientSet=ambientClip=-1;
    if(inSound>=0)CALL(ITEM_FREE,inSound);
    if(outSound>=0)CALL(ITEM_FREE,outSound);
    if(asset>=0)CALL(ASSET_FREE,asset);
    if(bank>=0)CALL(BANK_FREE,bank);
    bank=asset=inSound=outSound=-1;startedMusic=false;
}
static void block_controls(bool inCar) {
    static const unsigned keys[]={0x07ce1e61,0xf84fa74f,0xd7cafcef,0xf4330038,0x27ad4433,0xee2804d0,
                                  0x5b9fd4e2,0x6e1f639b};
    for(unsigned i=0;i<(inCar?8u:2u);i++)CALL(DISABLE_CONTROL_ACTION,0,keys[i],1);
    if(!inCar){
        // Move LR/UD, look LR/UD, look behind. Applied only to our ground session.
        static const unsigned axes[]={0x4d8fb4c1,0xfda83190,0xa987235f,0xd2047988,0x9959a6f0};
        for(unsigned i=0;i<ARRAYSIZE(axes);i++)CALL(DISABLE_CONTROL_ACTION,0,axes[i],1);
    }
}
#include "script_host.h"
static Input sample(bool toggle,bool cancel,DWORD now) {
    Input x={.now=now,.toggle=toggle,.interrupted=cancel,.left=down(VK_LBUTTON),.right=down(VK_RBUTTON)};
    #define REJECT_IF(cond) do {if(cond){event("Unavailable: " #cond);return x;}}while(0)
    REJECT_IF(VAL(GET_IS_LOADING_SCREEN_ACTIVE));
    Entity p=x.ped=CALL(PLAYER_PED_ID);
    REJECT_IF(!exists(p)||!VAL(DOES_ENTITY_EXIST,REF(p))||VAL(IS_PED_DEAD_OR_DYING,REF(p),0));
    x.health=VAL(GET_ENTITY_HEALTH,REF(p));
    x.car=CALL(GET_VEHICLE_PED_IS_USING,REF(p),0);
    bool car=exists(x.car);
    bool moving=InterlockedExchange(&pendingMove,0)!=0;
    if(!car && session.phase!=OFF && equal(p,session.ped)){
        x.ownPose=body_running();
        x.exiting=flow.scenario && flow.started && VAL(IS_PED_EXITING_SCENARIO,REF(p),0);
    }
    if(cancel)return x;
    REJECT_IF(paused());REJECT_IF(BYTE_AT(0x9e40e38));REJECT_IF(!foreground());
    if(session.phase==OFF){REJECT_IF(!VAL(IS_GAMEPLAY_CAM_RENDERING));}
    // Unrelated scenes block entry, but not updates to our own ground session.
    if(session.phase==OFF){REJECT_IF(VAL(IS_ENTITY_PLAYING_ANIM_SCENE,REF(p),31,0,0));}
    REJECT_IF(VAL(IS_PED_GETTING_INTO_A_VEHICLE,REF(p)));REJECT_IF(VAL(IS_PED_SHOOTING,REF(p)));
    REJECT_IF(VAL(IS_PED_IN_MELEE_COMBAT,REF(p)));REJECT_IF(VAL(IS_PED_IN_COMBAT,REF(p),0,0));
    if(car){
        if(!cfg.vehicle || !VAL(IS_PED_SITTING_IN_ANY_VEHICLE,REF(p)) ||
           !VAL(DOES_ENTITY_EXIST,REF(x.car)))return x;
        x.stationary=VAL(IS_VEHICLE_STOPPED,REF(x.car)) && fabsf(speed(x.car))<0.08f &&
                     (carActive || (!down('W') && !down('S') && !down('F')));
        x.available=true;
    } else {
        // A transient missing vehicle handle cannot turn the same hotkey
        // into an on-foot entry while the player is still seated.
        if(session.phase==OFF){REJECT_IF(VAL(IS_PED_SITTING_IN_ANY_VEHICLE,REF(p)));}
        REJECT_IF(VAL(IS_PED_SWIMMING,REF(p)));REJECT_IF(VAL(IS_PED_RAGDOLL,REF(p)));
        REJECT_IF(VAL(IS_PED_FALLING,REF(p)));REJECT_IF(VAL(IS_PED_CLIMBING,REF(p)));
        REJECT_IF(VAL(IS_PED_JUMPING,REF(p)));
        if(session.phase==OFF){REJECT_IF(VAL(IS_ENTITY_IN_AIR,REF(p)));}
        x.groundSpeed=fabsf(speed(p));
        x.stationary=x.groundSpeed<(session.phase==OFF?.16f:.35f);
        x.available=!VAL(IS_PED_USING_ANY_SCENARIO,REF(p),0);
        if(session.phase==OFF && movement_down())x.stationary=false;
        if(session.phase==ENTERING || session.phase==SEATED)
            x.move=moving || movement_down();
        if(session.phase==ENTERING && equal(p,session.ped) && !x.move && !toggle && !x.exiting){
            if(!advance_entry(&x,now-session.since))return x;
            if(x.ownPose && flow.framed && now-flow.cameraAt+650>=blend_ms()){
                check_view(now,true);
            }
        }
    }
    x.allowed=true;
    #undef REJECT_IF
    return x;
}
// A hotkey pressed during the last step should survive the short braking
// animation. Never carry it into a vehicle, an unsafe state or another ped.
enum { ENTRY_BUFFER_MS=2300 };
static struct {Entity ped;uint32_t since;bool armed;} entryWait;
static uint32_t wall_ms(void){
#ifdef MED_TEST
    return U32(0xa943768);
#else
    LARGE_INTEGER t,f;
    QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
    return (uint32_t)((t.QuadPart/f.QuadPart)*1000+(t.QuadPart%f.QuadPart)*1000/f.QuadPart);
#endif
}
static int64_t game_stamp(void){
    return stamp((int)U32(0xab5cdcc),U32(0xab5cdc8),U32(0xab5cdc4),
                 U32(0xab5cdd0),U32(0xab5cdd4),U32(0xab5cdd8));
}
static uint32_t minute_ms(void){
    float factor=BYTE_AT(0x7f028e8)?1.f:(*(volatile float*)(game+0xab49e78)) * (*(volatile float*)(game+0x7f028e0));
    float ms=factor>0.f?U32(0x7f028e4)/factor:0.f;
    return ms>=100.f && ms<=600000.f?(uint32_t)ms:0;
}
static void dispatch(Input x) {
    static uint32_t startReal,startSim;static int64_t clockStart;
    Session old=session;
    unsigned a=transition(&session,x);
    rest_dispatch(&old,&session,x,game_stamp());
    bool car=exists(x.car);
    if(!session.breathing || session.missing)InterlockedExchange(&boost,0);
    if(a&BLOCK)block_controls(car);
    if(a&FINISH) {
        InterlockedExchange(&active,0);
        InterlockedExchange(&worldBoost,0);
        bool normal=(x.toggle || x.move || x.exiting) && !x.interrupted && x.allowed &&
                    equal(old.ped,x.ped) && equal(old.car,x.car) && x.health>=old.health;
        if(normal && !(a&BLOCK))block_controls(false);
        report_pose();
        stop_flow(normal,x.exiting,x.now);
        audio_close();
        char why[230];
        snprintf(why,sizeof why,"Exit phase=%d elapsed=%u toggle=%d move=%d exiting=%d cancelled=%d allowed=%d samePed=%d sameCar=%d hp=%d->%d stopped=%d pose=%d",
                 old.phase,x.now-old.since,x.toggle,x.move,x.exiting,x.interrupted,x.allowed,equal(old.ped,x.ped),equal(old.car,x.car),old.health,x.health,x.stationary,x.ownPose);
        event(why);
        if(old.phase==ENTERING && x.now-old.since>15000)event("Native meditation did not enter.");
        event("Exit. Rates released.");
    }
    if(a&SIT) {
        event("Ground meditation requested.");
        if(request_flow(x.ped,x.now)){
            audio_prepare();
        }else{
            session=(Session){0};
            stop_flow(false,false,x.now);
        }
    } else if(x.toggle && old.phase==OFF && session.phase==OFF){
        char line[140];
        snprintf(line,sizeof line,"Entry skipped. allowed=%d available=%d stationary=%d car=%d release=%d",
                 x.allowed,x.available,x.stationary,car,old.releaseGuard);
        event(line);
    }
    if(a&AMBIENCE) {
        event("Seated.");
        if(portrait.camera){
            char hostInfo[105];
            snprintf(hostInfo,sizeof hostInfo,"Seated script=%d camera_owner=%d preferred=%d",
                     VAL(GET_ID_OF_THIS_THREAD),portrait.cameraOwner,host.preferred);
            event(hostInfo);
        }
        // Remain on the seated branch. Do not request the two random
        // gestures, a distraction, a failure or the timed activity outro.
        if(flow.joined)CALL(SC_BOOL,RECEIVER(flow.body),0x7305d9a9u,0,0);
        if(cfg.music)startedMusic=VAL(MUSIC,0x85af3c91u)!=0;
        start_fx(0);
        if(cfg.music)startedMusic=(VAL(MUSIC,0x5d2e3b18)!=0) || startedMusic;
        if(cfg.music && !startedMusic)event("Music event not accepted.");
    }
    if(a&(INHALE|EXHALE)) {
        bool in=(a&INHALE)!=0;
        int item=in?inSound:outSound;
        if(item>=0 && VAL(READY,item)){
            CALL(PLAY,item,REF(x.ped));
            event(in?"Inhale sound requested.":"Exhale sound requested.");
        }
        else if(cfg.sound)event("Sound not ready.");
        stop_fx(in?3:1);stop_fx(2);
        if(!in)start_fx(3);
    }
    if(session.phase!=OFF && !(a&SIT)){
        still_pose(x.ped,true);
        if(session.phase==SEATED && !session.missing){
            lock_idle(true);
            seated_face(x.now);
            check_hands(x.now,session.breathing,(a&AMBIENCE)!=0);
        }
        if(portrait.ground && session.phase==SEATED && !session.missing){
            if(!(a&AMBIENCE))check_view(x.now,!portrait.lockedAxis);
            if(portrait.aligned)portrait.lockedAxis=true;
            show_prompts(x.ped);
        }
    }
    if(session.phase==SEATED){
        update_flow(&session,a,x.now);
    }
    if(a&HOLD)start_fx(2);
    InterlockedExchange(&releaseLatch,session.releaseGuard);
    InterlockedExchange(&heartbeat,(LONG)GetTickCount());
    InterlockedExchange(&active,session.phase);
    InterlockedExchange(&worldBoost,session.breathing && !session.missing &&
                        session.phase==SEATED && flow.scaled &&
                        (!flow.isolated || flow.pace.verified));
    InterlockedExchange(&boost,session.breathing && !session.missing);
    if(session.breathing!=old.breathing) {
        uint32_t real=wall_ms(),sim=U32(0xabbef40);
        int64_t sec=game_stamp();
        if(session.breathing){
            startReal=real;startSim=sim;clockStart=sec;
            event("Inhale.");
        }else{
            char line[210];
            uint32_t elapsed=real-startReal,world=sim-startSim;
            snprintf(line,sizeof line,"Normal speed. real_ms=%u world_ms=%u clock_seconds=%lld effective_ms_per_minute=%u mode=seated world_ratio=%.2f",
                     elapsed,world,(long long)(clockStart>=0 && sec>=clockStart?sec-clockStart:-1),minute_ms(),
                     elapsed?world/(double)elapsed:0.);
            event(line);
        }
    }
}

#include "vehicle_sleep.h"
static void process_input(bool toggle,LONG interrupt,uint32_t now){
    bool stalled=interrupt==INTERRUPT_STALL && session.phase==SEATED && portrait.camera;
    bool cancel=interrupt!=0 && !stalled;
    bool waiting=entryWait.armed;
    if(waiting && (toggle || cancel || now-entryWait.since>=ENTRY_BUFFER_MS)){
        entryWait.armed=false;
        event(toggle?"Buffered entry cancelled by F12.":cancel?"Buffered entry interrupted.":"Buffered entry expired.");
        return;
    }
    Input x=sample(toggle || waiting,cancel,now);
    if(stalled){
        // An inactive timer used to tear the camera down with no blend.
        // Only resume the ordinary exit for our own intact stationary shot.
        if(x.allowed && x.stationary && x.ownPose && equal(x.ped,session.ped) &&
           !exists(x.car) && x.health>=session.health && VAL(DOES_CAM_EXIST,portrait.camera) &&
           VAL(IS_CAM_RENDERING,portrait.camera) && !VAL(IS_ENTITY_PLAYING_ANIM_SCENE,REF(x.ped),31,0,0)){
            x.toggle=true;
            event("Script resumed with seated shot intact. Smooth exit.");
        }else x.interrupted=true;
    }
    if(waiting && (!x.allowed || exists(x.car) || !equal(entryWait.ped,x.ped))){
        entryWait.armed=false;event("Buffered entry cancelled by state change.");return;
    }
    if(session.phase==OFF && (carActive || exists(x.car))){
        vehicle_tick(x);
        return;
    }
    if(x.toggle && session.phase==OFF && cfg.fallback==CLIP_MODE && x.allowed &&
       !session.releaseGuard && !exists(x.car) && (!x.stationary || !x.available)){
        if(!waiting){
            entryWait.armed=true;entryWait.ped=x.ped;entryWait.since=now;
            char line[128];
            snprintf(line,sizeof line,"F12 buffered. speed=%.3f movement=%d scenario=%d wait_ms=%d",
                     x.groundSpeed,movement_down(),!x.available,ENTRY_BUFFER_MS);
            event(line);
        }
        return;
    }
    if(waiting){
        char line[86];
        snprintf(line,sizeof line,"Buffered entry accepted after %u ms.",now-entryWait.since);event(line);
        entryWait.armed=false;
    }
    dispatch(x);
}
// Only use game APIs at a script VM callback. In clip mode, prefetch once
// the local player is available. Throttle idle checks even on high FPS.
static void script_frame(void) {
    static DWORD lastFrame=UINT32_MAX;
    static volatile LONG busy;
    static DWORD lastWarm;
    static volatile LONG completed=-1;
    if(!enabled)return;
    bool route=cfg.fallback==CLIP_MODE && cfg.camera;
    DWORD frame=U32(0xabbef44);
    if(route && (DWORD)completed==frame)return;
    if(InterlockedCompareExchange(&busy,1,0))return;
    finish_face_release();
    service_camera_owner();
    service_fade_owner();
    bool selected=!route || host_callback(frame);
    if(selected && frame!=lastFrame){
        DWORD now=GetTickCount();
        trace_wake(now);
        rest_check(now);
        bool idle=!active && !carActive && !pending && !releaseLatch && !finishing && !entryWait.armed;
        if(idle){
            if(cfg.fallback==CLIP_MODE && now-lastWarm>=1500){
                lastFrame=frame;lastWarm=now;
                warm_clips(now);
            }
        }else{
            lastFrame=frame;
            LONG cancel=InterlockedExchange(&cancelled,0);
            bool toggle=InterlockedExchange(&pending,0)!=0;
            if(toggle){
                char msg[96];
                snprintf(msg,sizeof msg,"Toggle frame=%lu phase=%ld dispatch_ms=%u",frame,active,
                         (uint32_t)(now-(DWORD)keyPressedAt));
                event(msg);
            }
            if(finishing){
                if(portrait.camera || now-portrait.exitAt<350)block_controls(false);
                finish_tick(now);
            }else if(active || carActive || toggle || entryWait.armed)process_input(toggle,cancel,now);
            else if(releaseLatch){
                if(down(VK_LBUTTON)||down(VK_RBUTTON))block_controls(true);
                else {session.releaseGuard=false;InterlockedExchange(&releaseLatch,0);}
            }
        }
    }
    // The deferred facial cleanup still needs a chance on other callers.
    if(route && host.done && !faceRelease.owner && !awaiting_camera_owner() && !awaiting_fade_owner())InterlockedExchange(&completed,(LONG)frame);
    InterlockedExchange(&busy,0);
}
