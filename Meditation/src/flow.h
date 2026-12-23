// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include "portrait.h"

// Only the value handle at +16 is consumed by these scene methods. Do not
// keep a movable script object pointer between callbacks.
typedef struct {uint64_t reserved[2],value;} Scene;
#define RECEIVER(x) ((uintptr_t)&(x))
static uint32_t wall_ms(void);
typedef struct {
    bool primed,verified;
    uint32_t simAt,wallAt,startedAt,lastWall,lastSim,windows;
    float phase,lastPhase,peak;
    double totalMs,windowStart;
} ActorPace;
static struct {
    Scene body,light;
    uint32_t cameraAt,missingAt,lightAt,lightCheckedAt;
    bool rejectedRate,lightRetry,lightRestart,promptAttempted;
    bool dropped,scenario,isolated,shortEntry;
    int heightBone;
    float standingZ;
    unsigned motion;
    uint32_t sentAt,playAt,requestAt;
    uint32_t riseAdvancedAt;
    float risePhase;
    bool riseSeen,phaseWarning;
    ActorPace pace;
    bool started,framed,lightConfirmed;
    int option[2];
    bool joined,lit,ui,text,scaled;
    float progress,begin,lightLevel,lightStart,lightTarget;
    unsigned cycle;
    bool complete,breathTransition;
} flow;
#include "clips.h"
#include "face.h"
static bool make_scene(Scene *s,unsigned name){
    uintptr_t obj=(uintptr_t)CALL(SCENE_NEW,name,0,0,0,1).a;
    if(!obj)return false;
    memcpy(&s->value,(void*)(obj+offsetof(Scene,value)),sizeof s->value);
    return (uint32_t)s->value!=0;
}
static void release_prompts(void){
    // EndGame and UpdateControl only use the global interaction controller.
    // The init-only managed UI object need not survive this frame.
    if(flow.ui)CALL(UI_END,0,0);
    flow.ui=false;
    for(int i=0;i<2;i++){
        if(flow.option[i]>0)CALL(OPTION_FREE,flow.option[i]);
        flow.option[i]=0;
    }
    if(flow.text)CALL(TEXT_RELEASE,0x0a6cd599u);
    flow.text=false;
}
static void show_prompts(Entity p){
    if(!cfg.prompts || flow.promptAttempted || (cfg.camera && !portrait.aligned))return;
    flow.promptAttempted=true;
    const unsigned keys[]={0x57f5a7c7u,0x0649069fu};
    for(int i=0;i<2;i++){
        int opt=VAL(OPTION,keys[i],0,0,REF(p),0,0,1,0,0,0);
        if(opt<=0){release_prompts();event("Interaction unavailable.");return;}
        flow.option[i]=opt;
        CALL(OPTION_FLAG,opt,0x0176e28bu);
        CALL(OPTION_FLAG,opt,0xd032eb79u);
        CALL(OPTION_FLAG,opt,0xf9b887a1u);
        CALL(OPTION_LABEL,opt,0x50bdeecEu);
        CALL(OPTION_HIDE,opt);
    }
    uintptr_t ui=(uintptr_t)CALL(UI_NEW).a;
    if(!ui){release_prompts();event("Breath UI unavailable.");return;}
    for(int i=0;i<2;i++){
        CALL(UI_SLOT,ui,i,i?3:7,1,!i,0,1);
        CALL(UI_BIND,ui,i,flow.option[i],0);
        CALL(UI_STYLE,ui,i,0x358637bdu,0x358637bdu);
        CALL(UI_SHOW,ui,1);
    }
    // Publish both slots together, after the actual rendered view has settled.
    CALL(UI_BEGIN,ui,1,1);
    flow.ui=true;
    char message[128];
    snprintf(message,sizeof message,"Native dual breath controls requested. Left=%d Right=%d",
             flow.option[0],flow.option[1]);
    event(message);
}
static uint32_t actor_role(void){return portrait.lucia?0x2fe5af54u:0x257e5bacu;}
static void abort_scene(Scene *s){
    if(s->value)CALL(SC_ABORT,RECEIVER(*s),0,0,0);
    s->value=0;
}
enum { SIT_IN_PLACE=0x49a7a885u };
// One entry attempt per session. Only select another path before starting
// an actor. A transient loss of the actor must never play a second sit-down.
static void start_entry(Entity p,uint32_t now,bool scenario){
    if(flow.framed)return;
    flow.framed=true;flow.cameraAt=now;
    flow.scenario=scenario;flow.joined=!scenario;
    if(scenario){
        CALL(TASK_START_SCENARIO_IN_PLACE_HASH,REF(p),SIT_IN_PLACE,UINT64_MAX,1,0,0xbf800000u,0);
    }else{
        CALL(SC_BOOL,RECEIVER(flow.body),0xc227eb02u,VAL(PED_MODE,REF(p))==1,0);
        CALL(SC_ORIGIN,RECEIVER(flow.body),xy(portrait.x,portrait.y),bits(portrait.z),0,bits(portrait.yaw),2);
        CALL(SC_START,RECEIVER(flow.body));
    }
    enter_camera();
    char line[160];
    snprintf(line,sizeof line,"Entry frame=%u actor=%s camera=%d delay_ms=%u",
             U32(0xabbef44),scenario?"in-place":"scene",portrait.camera!=0,now-session.since);
    event(line);
}
static void load_light(Entity p,uint32_t now){
    if(!cfg.fx)return;
    flow.lightAt=now;
    flow.lightConfirmed=false;flow.lit=false;
    if(!make_scene(&flow.light,0x6cd70fb7u)){event("Meditation light scene unavailable.");return;}
    CALL(SC_ORIGIN,RECEIVER(flow.light),xy(portrait.x,portrait.y),bits(portrait.z),0,bits(portrait.yaw),2);
    CALL(SC_ENTITY,RECEIVER(flow.light),0x34d90761u,REF(p),0);
    CALL(SC_LOAD,RECEIVER(flow.light));
}
static bool request_flow(Entity p,uint32_t now){
    memset(&flow,0,sizeof flow);
    if(!capture_pose(p)){event("No valid meditation origin or actor.");return false;}
    if(cfg.fallback==CLIP_MODE){
        flow.isolated=true;flow.requestAt=now;
        if(!submit_sit(now))return false;
    }else if(cfg.fallback!=2 && make_scene(&flow.body,portrait.lucia?0xa3ead292u:0xb6c86dedu)){
        CALL(SC_ENTITY,RECEIVER(flow.body),actor_role(),REF(p),0);
        CALL(SC_LOAD,RECEIVER(flow.body));
        if(VAL(SC_LOADED,RECEIVER(flow.body),0))start_entry(p,now,false);
        else if(cfg.fallback==1)abort_scene(&flow.body);
    }
    if(!flow.isolated && !flow.body.value){
        if(!cfg.fallback){event("Meditation actor scene unavailable.");return false;}
        start_entry(p,now,true);
    }
    // Light, UI and audio streaming are independent of the first movement.
    prepare_face(p);
    load_light(p,now);
    if(cfg.prompts && !VAL(TEXT_READY,0x0a6cd599u))
        flow.text=VAL(TEXT_GET,0x0a6cd599u)!=0;
    return true;
}
static void start_light(uint32_t now){
    if(!cfg.fx || flow.lit)return;
    if(!flow.light.value || !VAL(SC_LOADED,RECEIVER(flow.light),0)){
        if(now-flow.lightAt>=(flow.lightRetry?7000u:5500u)){
            flow.lightRetry=true;
            event("Light not ready. Reloading only the light.");
            abort_scene(&flow.light);
            load_light(portrait.ped,now);
        }
        return;
    }
    // The game's pink / cyan meditation preset (activity 2, 512 or 1024).
    static const uint32_t colors[][4]={
        {0x790efb95,0x3f800000,0x3e64e4e5,0x3f2cacad},
        {0xdc9ed0c2,0x3f800000,0x3e64e4e5,0x3f2cacad},
        {0x39dafd5a,0,0x3d20a0a1,0x3f800000},
        {0x0f6ea40f,0x3f800000,0,0x3c008081},
        {0xbb7f869b,0,0x3f76f6f7,0x3f800000}};
    for(unsigned i=0;i<ARRAYSIZE(colors);i++)
        CALL(SC_COLOR,RECEIVER(flow.light),colors[i][0],colors[i][1],colors[i][2],colors[i][3],bits(1.f),0);
    CALL(SC_START,RECEIVER(flow.light));flow.lit=true;flow.lightAt=now;flow.lightCheckedAt=now-250;
    if(flow.scaled && (!flow.isolated || flow.pace.verified))CALL(SC_RATE,RECEIVER(flow.light),bits(1.f/cfg.world));
    event("Native meditation light start requested.");
}
static void scene_speed(bool scale){
    // The scenario path has no independently addressable actor clip.
    // Only accelerate simulation if the bound player actually accepted 1/N.
    if(!flow.joined || cfg.world==1)return;
    if(!scale)flow.rejectedRate=false;
    if(flow.rejectedRate || (!scale && !flow.scaled))return;
    const float rate=scale?1.f/cfg.world:1.f;
    if(scale!=flow.scaled)CALL(SC_RATE,RECEIVER(flow.body),bits(rate));
    if(scale){
        float actual=number((uint32_t)VAL(SC_GET_RATE,RECEIVER(flow.body)));
        if(!isfinite(actual) || fabsf(actual-rate)>.001f){
            InterlockedExchange(&worldBoost,0);
            CALL(SC_RATE,RECEIVER(flow.body),bits(1.f));
            if(flow.lit)CALL(SC_RATE,RECEIVER(flow.light),bits(1.f));
            flow.scaled=false;flow.rejectedRate=true;
            event("Actor rate not confirmed. Calendar only for this breath.");
            return;
        }
        if(!flow.scaled)event("Actor inverse rate confirmed. World boost enabled.");
    }
    if(flow.lit && scale!=flow.scaled)CALL(SC_RATE,RECEIVER(flow.light),bits(rate));
    flow.scaled=scale;
}
// Each protagonist's seated loop is 5.30 s. Prove the inverse rate on the
// normal simulation clock before enabling the accelerated environment.
static void set_loop_rate(bool scale,float phase){
    float rate=scale?1.f/(float)cfg.world:1.f;
    submit_motion(clips()->rest,phase,rate,true);
    flow.scaled=scale;
    if(scale){
        flow.pace=(ActorPace){.simAt=U32(0xabbef40),.wallAt=wall_ms(),.lastPhase=phase};
    }else{
        flow.pace.verified=false;
        if(flow.lit)CALL(SC_RATE,RECEIVER(flow.light),bits(1.f));
    }
    char line[140];
    snprintf(line,sizeof line,"Seated rate requested. actor=%.3f phase=%.4f verifying=%d",rate,phase,scale);
    event(line);
}
static void report_actor(const char *reason){
    const ActorPace *p=&flow.pace;
    uint32_t ms=p->verified?p->lastWall-p->startedAt:0;
    char line[180];
    snprintf(line,sizeof line,"Actor timing. end=%s verified=%d real_ms=%u actor_ms=%.0f actor_ratio=%.3f peak_window=%.3f windows=%u",
             reason,p->verified,ms,p->totalMs,ms?p->totalMs/ms:0.,p->peak,p->windows);
    event(line);
}
static void suspend_world(const char *reason,float phase){
    InterlockedExchange(&worldBoost,0);
    report_actor(reason);
    set_loop_rate(false,phase);
    flow.rejectedRate=true;
    event("Shared boost suspended until release. Calendar remains active.");
}
static float advance_ms(float previous,float phase){
    float d=phase-previous;
    if(d<-.5f)d+=1.f;
    return 5300.f*d;
}
static void seated_speed(const Session *s){
    bool scale=s->breathing && !s->missing;
    if(!flow.isolated){scene_speed(scale);return;}
    if(cfg.world<=1 || flow.motion!=clips()->rest)return;
    ActorPace *p=&flow.pace;
    if(s->missing){
        // Do not resubmit a task to an actor whose animation disappeared.
        InterlockedExchange(&worldBoost,0);
        if(flow.scaled)flow.rejectedRate=true;
        return;
    }
    if(!scale)flow.rejectedRate=false;
    if(!flow.scaled && (!scale || flow.rejectedRate))return;
    float phase=number((uint32_t)VAL(_GET_ENTITY_ANIM_CURRENT_TIME,REF(s->ped),MEDITATION_DICT,flow.motion));
    bool valid=isfinite(phase) && phase>=0.f && phase<=1.f;
    if(!scale || flow.rejectedRate){
        InterlockedExchange(&worldBoost,0);
        report_actor(scale?"pose-gap":"release");
        set_loop_rate(false,valid?phase:p->lastPhase);
        return;
    }
    if(!valid){
        if(flow.scaled)suspend_world("invalid-phase",p->lastPhase);
        else if(!flow.phaseWarning){
            flow.phaseWarning=true;
            event("Waiting for seated phase before retiming.");
        }
        return;
    }
    flow.phaseWarning=false;
    if(!flow.scaled){set_loop_rate(true,phase);return;}
    uint32_t sim=U32(0xabbef40),wall=wall_ms();
    uint32_t simMs=sim-p->simAt,wallMs=wall-p->wallAt;
    if(!p->verified){
        p->lastPhase=phase;
        // Allow the 60 ms animation transition to finish before measuring.
        if(wallMs>450){suspend_world("unverified",phase);return;}
        if(!p->primed){
            if(simMs>=60){p->phase=phase;p->simAt=sim;p->primed=true;}
            return;
        }
        if(simMs<55)return;
        float ratio=advance_ms(p->phase,phase)*cfg.world/simMs;
        if(!isfinite(ratio) || ratio<.75f || ratio>1.15f){
            if(simMs>=120){p->simAt=sim;p->phase=phase;}
            return;
        }
        p->verified=true;
        p->lastWall=p->startedAt=p->wallAt=wall;
        p->lastSim=sim;
        if(flow.lit)CALL(SC_RATE,RECEIVER(flow.light),bits(1.f/cfg.world));
        char line[140];
        snprintf(line,sizeof line,"Actor compensation confirmed. predicted_ratio=%.3f wait_ms=%u world=%u",
                 ratio,wallMs,cfg.world);event(line);
        return;
    }
    // Unwrap every frame, even over long holds. Use both a fast trip for
    // lost compensation and a rolling check against real elapsed time.
    uint32_t dt=wall-p->lastWall,ds=sim-p->lastSim;
    float moved=advance_ms(p->lastPhase,phase);
    if(dt>500 || ds>2300 || moved< -5.f){
        suspend_world("discontinuity",phase);return;
    }
    p->lastPhase=phase;p->lastWall=wall;p->lastSim=sim;
    p->totalMs+=moved;
    if(moved>1.6f*dt+45.f && moved>1.6f*ds/cfg.world+25.f){
        suspend_world("speed-spike",phase);return;
    }
    if(wallMs<400)return;
    float ratio=(float)((p->totalMs-p->windowStart)/wallMs);
    p->windows++;p->peak=fmaxf(p->peak,ratio);
    if(ratio>1.15f || ratio<.35f){suspend_world("pace-drift",phase);return;}
    p->windowStart=p->totalMs;p->wallAt=wall;
}
static void update_flow(const Session *s,unsigned a,uint32_t now){
    if(!flow.lit)start_light(now);
    if(flow.lit && (!flow.lightConfirmed || now-flow.lightCheckedAt>=250)){
        flow.lightCheckedAt=now;
        if(VAL(SC_RUNNING,RECEIVER(flow.light),0)){
            if(!flow.lightConfirmed)event("Native meditation light running.");
            flow.lightConfirmed=true;flow.lightAt=now;
        }else if(now-flow.lightAt>=(flow.lightRestart?2500u:900u)){
            flow.lightRestart=true;
            event("Light stopped or unconfirmed. Reloading only the light.");
            abort_scene(&flow.light);
            load_light(s->ped,now);
        }
    }
    seated_speed(s);
    // Native breath markers. Keep the third level for unlimited practice.
    static const float levels[3][3]={{0,.05f,.1f},{.1f,.3f,.5f},{.5f,.75f,1.f}};
    if(a&(INHALE|EXHALE)){
        flow.breathTransition=true;
        flow.begin=flow.progress;flow.lightStart=flow.lightLevel;
        if(a&INHALE){flow.complete=false;flow.lightTarget=levels[flow.cycle][1];}
        else flow.lightTarget=levels[flow.cycle][flow.complete?2:0];
    }
    uint32_t elapsed=now-s->breathAt;
    float t=fminf(1.f,elapsed/2800.f);
    flow.progress=flow.begin+((s->breathing?1.f:0.f)-flow.begin)*t;
    flow.lightLevel=flow.lightStart+(flow.lightTarget-flow.lightStart)*t;
    if(t>=1.f){
        if(flow.breathTransition && !s->missing){
            flow.breathTransition=false;
            start_fx(s->breathing?1:4);
        }
        if(s->breathing)flow.complete=true;
        else if(flow.complete){
            flow.complete=false;
            if(flow.cycle<2)flow.cycle++;
        }
    }
    if(flow.lit)CALL(SC_FLOAT,RECEIVER(flow.light),0x861ec544u,bits(flow.lightLevel),0,0);
    if(flow.ui)for(int i=0;i<2;i++)
        CALL(UI_PROGRESS,0,i,bits(flow.progress),bits(s->held?1.f:.8f),0,0);
}
static bool body_running(void){
    if(flow.isolated)return playing(flow.motion);
    if(flow.scenario)return VAL(IS_PED_USING_SCENARIO_HASH,REF(portrait.ped),SIT_IN_PLACE)!=0;
    return flow.joined && flow.body.value && VAL(SC_RUNNING,RECEIVER(flow.body),0)
        && equal(CALL(SC_PED,RECEIVER(flow.body),actor_role(),0),portrait.ped);
}
static bool advance_entry(Input *x,uint32_t elapsed){
    const uint32_t now=x->now;
    if(elapsed>15000 || x->health<session.health)return false;
    if(flow.isolated)return advance_clip(x,elapsed);
    if(!flow.framed){
        // Only the explicitly selected scene-only mode waits for streaming.
        if(!x->stationary || !x->available || !flow.body.value)return false;
        if(VAL(SC_LOADED,RECEIVER(flow.body),0))start_entry(x->ped,now,false);
        return true;
    }
    uint32_t age=now-flow.cameraAt;
    if(!x->ownPose){
        if(!flow.started){
            if(age<=3500)return true;
            event("Entry not confirmed. No second sit-down.");return false;
        }
        if(!flow.dropped){flow.dropped=true;flow.missingAt=now;}
        if(now-flow.missingAt<350)return true;
        event("Entry interrupted. No second sit-down.");
        return false;
    }
    if(!flow.started){
        char line[110];
        snprintf(line,sizeof line,"Actor confirmed after %u ms. %s %s",age,
                 portrait.lucia?"Lucia":"Jason",flow.scenario?"in-place":"scene");
        event(line);
        flow.started=true;
    }
    flow.dropped=false;
    bool settled=!flow.scenario || VAL(IS_PED_ACTIVE_IN_SCENARIO,REF(x->ped),0)
                || (x->stationary && age>=4000);
    x->ready=settled && age>=blend_ms();
    return true;
}
static void stop_flow(bool normal,bool alreadyExiting,uint32_t now){
    release_face();
    scene_speed(false);
    if(flow.isolated && flow.scaled){
        report_actor("exit");
        flow.pace.verified=false;
        if(flow.lit)CALL(SC_RATE,RECEIVER(flow.light),bits(1.f));
        flow.scaled=false;
    }
    bool valid=equal(portrait.ped,CALL(PLAYER_PED_ID)) && VAL(DOES_ENTITY_EXIST,REF(portrait.ped));
    bool owned=valid && body_running();
    bool stand=normal && valid && flow.framed;
    bool sceneExit=stand && owned && flow.joined;
    if(valid)lock_idle(false);
    if(flow.isolated){
        if(stand && (owned || (flow.motion==clips()->rest && playing(clips()->sit)))){
            play_motion(clips()->rise,clips()->risePhase,now);
            flow.riseAdvancedAt=now;
        }else if(valid)close_motion();
    }else if(flow.scenario && owned && !alreadyExiting){
        CALL(SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT,REF(portrait.ped));
        CALL(CLEAR_PED_TASKS,REF(portrait.ped),0,0);
    }else if(sceneExit){
        CALL(SC_BOOL,RECEIVER(flow.body),0x11efb101u,1,0);
    }
    if(stand){
        portrait.exitAt=now;
        InterlockedExchange(&finishing,1);
        begin_return();
        char line[140];
        snprintf(line,sizeof line,"Exit frame=%u stand=%s camera_return=%d",U32(0xabbef44),
                 alreadyExiting?"underway":owned?"requested":"pose-ended",portrait.returning);
        event(line);
    }
    release_prompts();
    if(flow.lit)CALL(SC_BOOL,RECEIVER(flow.light),0x41507e4bu,1,0);
    else abort_scene(&flow.light);
    if(!sceneExit)abort_scene(&flow.body);
    if(!stand){
        if(flow.isolated)release_clips();
        leave_camera();
        if(flow.lit)abort_scene(&flow.light);
        restore_pose();
    }
}
static void finish_tick(uint32_t now){
    Entity p=portrait.ped;
    uint32_t elapsed=now-portrait.exitAt;
    bool valid=equal(p,CALL(PLAYER_PED_ID)) && VAL(DOES_ENTITY_EXIST,REF(p));
    bool cancel=!valid || !foreground() || paused() || BYTE_AT(0x9e40e38);
    if(!cancel)tick_return(elapsed);
    bool running=valid && body_running();
    bool rise=flow.isolated && flow.motion==clips()->rise;
    bool ended=!running && elapsed>=350;
    bool stalled=!rise && elapsed>=8000;
    if(rise && !cancel){
        // Standalone playback can outlast the camera handoff by several
        // seconds. Track actual playback even if the engine runs slowly.
        if(running){
            float phase=number((uint32_t)VAL(_GET_ENTITY_ANIM_CURRENT_TIME,REF(p),MEDITATION_DICT,flow.motion));
            bool advanced=isfinite(phase) && phase<=1.f && phase>flow.risePhase;
            if(!flow.riseSeen || advanced)flow.riseAdvancedAt=now;
            if(advanced)flow.risePhase=phase;
            flow.riseSeen=true;
            flow.dropped=false;
            stalled=elapsed>=12000 && now-flow.riseAdvancedAt>=3500;
        }else if(!flow.riseSeen){
            ended=elapsed>=2000;
        }else if(flow.risePhase<.97f){
            // An early missing task may be a transient readback gap.
            if(!flow.dropped){flow.dropped=true;flow.missingAt=now;}
            ended=ended && now-flow.missingAt>=180;
        }
    }
    if(cancel || stalled || (!portrait.camera && ended)){
        if(rise){
            char line[150];
            snprintf(line,sizeof line,"Rise end reason=%s elapsed_ms=%u last_phase=%.4f",
                     cancel?"cancelled":stalled?"stalled":flow.riseSeen?"task-ended":"not-observed",
                     elapsed,flow.risePhase);
            event(line);
        }
        if(flow.isolated){
            if(valid && (running || cancel || (rise && !flow.riseSeen) ||
                         playing(clips()->rest) || playing(clips()->sit)))close_motion();
            release_clips();
        }
        if(flow.joined && flow.body.value && (running || cancel))abort_scene(&flow.body);
        if(flow.light.value && VAL(SC_RUNNING,RECEIVER(flow.light),0))abort_scene(&flow.light);
        leave_camera();restore_pose();
        event("Exit cleanup complete.");return;
    }
    still_pose(p,true);
}
