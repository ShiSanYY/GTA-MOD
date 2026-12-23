// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sleep_ui.h"
#include "sleep_fade.h"
// No meditation Session, mouse filter, simulation boost, camera or pose is
// owned by this path. All changes are made from the selected script callback.
enum CarPhase { CAR_IDLE, CAR_WAIT, CAR_CHOOSE, CAR_DARK, CAR_VERIFY };
enum { SAVE_WAIT_MS=5000 };
typedef struct {
    enum CarPhase phase;
    Entity ped,car,origin;
    SleepMenu menu;
    uint32_t role,started,last;
    int health,fadeOwner;
    bool engine;
    int64_t target;
} CarSleep;
static CarSleep nap;
static void finish_sleep(const char *why,bool restoreEngine){
    close_sleep_menu(&nap.menu);
    if(nap.fadeOwner)release_sleep_fade(nap.fadeOwner,nap.ped,nap.car);
    if(restoreEngine && nap.engine && !VAL(GET_IS_LOADING_SCREEN_ACTIVE) &&
       !BYTE_AT(0x9e40e38) && equal(CALL(PLAYER_PED_ID),nap.ped) &&
       VAL(DOES_ENTITY_EXIST,REF(nap.ped)) && !VAL(IS_PED_DEAD_OR_DYING,REF(nap.ped),0) &&
       equal(CALL(GET_VEHICLE_PED_IS_USING,REF(nap.ped),0),nap.car) &&
       VAL(DOES_ENTITY_EXIST,REF(nap.car)) && !VAL(CAR_RUNNING,REF(nap.car)))
        CALL(CAR_ENGINE,REF(nap.car),1,1,0);
    nap=(CarSleep){0};
    InterlockedExchange(&carActive,0);
    event(why);
}
static bool car_safe(Input x){
    // Report the precise gate, including failures before the interaction group.
    #define CAR_BLOCK(c) do{if(c){event("Car sleep blocked: " #c);return false;}}while(0)
    CAR_BLOCK(x.interrupted);CAR_BLOCK(!x.allowed);CAR_BLOCK(!x.available);
    CAR_BLOCK(!x.stationary);CAR_BLOCK(!exists(x.car));CAR_BLOCK(!exists(x.ped));
    CAR_BLOCK(x.health<=0);CAR_BLOCK((x.left && x.right) || (!carActive && (x.left || x.right)));
    CAR_BLOCK(down(VK_ESCAPE) || down(VK_HOME));
    CAR_BLOCK(VAL(CAR_CUT));CAR_BLOCK(VAL(CAR_CINEMATIC));CAR_BLOCK(VAL(PLAYER_SWITCH));
    CAR_BLOCK(nap.phase>=CAR_CHOOSE && VAL(SAVE_BUSY));CAR_BLOCK(VAL(AUTO_DRIVE));CAR_BLOCK(VAL(IS_ENTITY_IN_AIR,REF(x.car)));
    CAR_BLOCK(VAL(WANTED,REF(x.ped)));CAR_BLOCK(VAL(ARREST,REF(x.ped),1));
    CAR_BLOCK(nap.phase<=CAR_CHOOSE && !VAL(FADED_IN) &&
              (nap.phase==CAR_CHOOSE || !our_wake_fade(x)));
    #undef CAR_BLOCK
    return true;
}
static bool same_parking_place(Entity now,Entity start){
    float dx=number(now.a)-number(start.a),dy=number(now.a>>32)-number(start.a>>32);
    float dz=number(now.b)-number(start.b);
    return dx*dx+dy*dy+dz*dz<4.f;
}
static void car_choice(Input x){
    SleepMenu *m=&nap.menu;
    if(!sleep_owned(m)){finish_sleep("Car sleep: group or options expired.",false);return;}
    if(!m->controls || !VAL(CONTROLS_EXIST,m->controls)){
        finish_sleep("Car sleep: sleep controls expired.",false);return;
    }
    if(x.toggle || down(VK_BACK)){
        finish_sleep("Car sleep: user cancelled selection.",false);return;
    }
    if(x.now-nap.started>15000){finish_sleep("Car sleep: selection timed out.",false);return;}
    enum SleepCommand cmd=sleep_command(m,x.now);
    if(cmd==CANCEL_SLEEP){finish_sleep("Car sleep: menu cancel.",false);return;}
    if(x.now-m->lastReady>=PROMPT_LIMIT_MS){
        for(unsigned i=0;i<SLEEP_ACTIONS;i++)trace_sleep_prompt(i,m->option[i]);
        finish_sleep("Car sleep: native prompts not ready, released selection.",false);return;
    }
    if(!m->observed)return;
    unsigned hour=U32(0xab5cdd0);
    if(hour>=24){finish_sleep("Car sleep: invalid hour.",false);return;}
    bool refresh=hour!=m->hour;
    if(cmd==SHORTER || cmd==LONGER){
        m->slot=change_period(m->slot,hour,cmd==SHORTER);
        nap.started=x.now;refresh=true;
    }
    if(refresh){
        m->hour=hour;
        if(!set_sleep_label(m,SNOOZE)){
            finish_sleep("Car sleep: label update failed.",false);return;
        }
    }
    if(cmd!=CONFIRM_SLEEP)return;
    int owner=VAL(GET_ID_OF_THIS_THREAD);
    if(!owner || owner==-1 || !VAL(IS_THREAD_ACTIVE,owner,0) || wakeFade.state){
        finish_sleep("Car sleep: no live fade owner or previous wake pending.",false);return;
    }
    close_sleep_menu(m);
    nap.engine=VAL(CAR_RUNNING,REF(x.car))!=0;
    if(nap.engine)CALL(CAR_ENGINE,REF(x.car),0,1,0);
    nap.fadeOwner=owner;
    nap.phase=CAR_DARK;nap.started=x.now;
    CALL(SLEEP_OUT,FADE_OWNER,FADE_MS,0,0,0,0,0,21);
    char line[112];
    snprintf(line,sizeof line,"Car sleep: native sleep confirmed, fading out owner=%d.",owner);
    event(line);
}
static void car_rest(Input x){
    if(nap.phase==CAR_DARK){
        if(x.now-nap.started>4500){finish_sleep("Car sleep: fade timed out.",true);return;}
        if(x.now-nap.started<FADE_MS || !VAL(FADED_OUT))return;
        int64_t now=game_stamp();
        if(now<0 || BYTE_AT(0x7f028ea) || U32(0x7f028dc)==1){
            finish_sleep("Car sleep: clock unavailable.",true);return;
        }
        // shared 4F59xx: selecting the current hour means the next whole
        // hour, even if several minutes have passed since the target.
        unsigned current=(unsigned)(now%86400)/3600;
        unsigned hour=(current+sleep_hours(nap.menu.slot,current))%24;
        nap.target=now-now%86400+hour*3600;
        if(nap.target<now)nap.target+=86400;
        // Game 30139E0 owns calendar rollover. Never advance twice, even
        // if the script is interrupted while waiting for the clock readback.
        nap.phase=CAR_VERIFY;nap.started=x.now;
        // The game's day fractions are piecewise mapped (337C4D0).
        // ADVANCE_CLOCK_TIME_TO uses civil h/m/s directly, including midnight.
        CALL(ADVANCE_TO_HMS,hour,0,0);
        char line[128];
        snprintf(line,sizeof line,"Car sleep: clock requested %02u:00:00 from %02u:%02u:%02u.",
                 hour,current,(unsigned)(now/60%60),(unsigned)(now%60));
        event(line);
        return;
    }
    int64_t actual=game_stamp(),delta=actual-nap.target;
    bool verified=delta>=0 && delta<=120;
    if(!verified && x.now-nap.started<1200)return;
    char line[144];
    snprintf(line,sizeof line,"Car sleep: clock readback %02u:%02u:%02u target=%02u:00 delta=%lld s.",
        U32(0xab5cdd0),U32(0xab5cdd4),U32(0xab5cdd8),(unsigned)(nap.target/3600%24),(long long)delta);
    event(line);
    if(!verified){finish_sleep("Car sleep: clock unverified, no rest credit.",false);return;}
    // Submit a single verified rest through the existing role and record
    // checks. Do not enter the four-hour meditation counter.
    request_rest(x.ped,nap.role,x.now,"Car sleep: clock verified, waiting for native fatigue update.");
    finish_sleep("Car sleep: wake, clock verified.",false);
}
// A model key here occupies one complete script cell. VAL narrows it to int.
// Keep stock decisions consistent with CVehicleTypeData even if a native
// alias is ambiguous. Leave new models to the game's runtime predicate.
enum StockKind { STOCK_UNKNOWN=-1, STOCK_OTHER=0, STOCK_CAR=1 };
static enum StockKind stock_kind(uint64_t model){
    switch(model){
        #define ROAD_MODEL(key) case key: return STOCK_CAR;
        #define OTHER_MODEL(key) case key: return STOCK_OTHER;
        #include "vehicle_models.inc"
        #undef OTHER_MODEL
        #undef ROAD_MODEL
        default:return STOCK_UNKNOWN;
    }
}
static void open_car_choice(Input x){
    nap.phase=CAR_CHOOSE;
    nap.started=x.now;
    if(!open_sleep_menu(&nap.menu,x.ped,x.now))finish_sleep("Car sleep: menu setup failed.",false);
}
static void vehicle_tick(Input x){
    if(!carActive){
        if(!x.toggle || !cfg.vehicle || session.releaseGuard)return;
        if(!car_bindings_ok()){event("Car sleep: unsupported sleep bindings.");return;}
        if(!car_safe(x))return;
        uint64_t model=CALL(CAR_MODEL,REF(x.car)).a;
        bool nativeCar=model && VAL(MODEL_IS_CAR,model)!=0;
        enum StockKind kind=stock_kind(model);
        char entry[120];
        snprintf(entry,sizeof entry,"Car sleep: model=%016llx native=%d stock=%d.",
            (unsigned long long)model,nativeCar,kind);
        event(entry);
        if(kind==STOCK_OTHER || (kind==STOCK_UNKNOWN && !nativeCar)){
            event("Car sleep: unsupported model.");return;
        }
        uint32_t role=VAL(PLAYER_CHARACTER,VAL(GET_PLAYER_INDEX));
        if(role!=0xd058819fu && role!=0x072b3ff4u){event("Car sleep: unknown player.");return;}
        nap=(CarSleep){.phase=CAR_WAIT,.ped=x.ped,.car=x.car,.health=x.health,.role=role,
            .origin=CALL(GET_ENTITY_COORDS,REF(x.car),0),.started=x.now,.last=x.now};
        InterlockedExchange(&carActive,1);
        InterlockedExchange(&heartbeat,(LONG)GetTickCount());
        // story000 054417 defers while saving. No HUD, PAD request,
        // engine or clock change until the save clears in the same car.
        if(!VAL(FADED_IN))event("Car sleep: waiting for wake fade, no controls requested.");
        else if(VAL(SAVE_BUSY))event("Car sleep: waiting for save, no controls requested.");
        else open_car_choice(x);
        return;
    }else if(!equal(x.ped,nap.ped) || !equal(x.car,nap.car) || x.health<nap.health ||
              x.now-nap.last>1500 || !car_safe(x) ||
              (uint32_t)VAL(PLAYER_CHARACTER,VAL(GET_PLAYER_INDEX))!=nap.role ||
              !same_parking_place(CALL(GET_ENTITY_COORDS,REF(x.car),0),nap.origin)){
        finish_sleep("Car sleep: interrupted.",nap.phase==CAR_DARK);return;
    }
    nap.last=x.now;nap.health=x.health;
    InterlockedExchange(&heartbeat,(LONG)GetTickCount());
    if(nap.phase==CAR_WAIT){
        if(x.toggle || down(VK_BACK) || down('W') || down('S') || down('F') || x.left || x.right ||
           x.now-nap.started>=SAVE_WAIT_MS){
            finish_sleep("Car sleep: entry wait cancelled or expired.",false);return;
        }
        if(VAL(FADED_IN) && !VAL(SAVE_BUSY)){
            event("Car sleep: screen and save ready, opening parked group.");
            open_car_choice(x);
        }
        return;
    }
    if(nap.phase==CAR_CHOOSE)car_choice(x);
    else car_rest(x);
}
