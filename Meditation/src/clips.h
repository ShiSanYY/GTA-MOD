// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The same local animation dictionary is used by the two meditation actors.
// The meditation script selects the entry branch via C227EB02 just before
// playback. Use exactly one clip and keep that choice through the blend.
enum { MEDITATION_DICT=0xb075d9acu, CLIP_MODE=3 };
typedef struct {
    float phase,blendIn;
    uint32_t durationMs;
} SitEntry;
typedef struct {
    unsigned sit,rest,rise;
    float seatBlendPhase,risePhase;
    SitEntry fullEntry,shortEntry;
} MedClips;
// Both full enter clips are 212 samples, both exits 339. The full scene
// entry starts at zero. The alternative FC0D6F36 starts at sample 34/40.
// Both branches end at the same edit point. Start the base blend 5 samples
// before that point. F5319368 selects the rise start only. The two full
// exit_front clips still have 229 and 242 samples left at those offsets.
static const MedClips actors[]={
    {0x3f95649bu,0x7bda9f7au,0x39a1b07fu,131.f/212.f,110.f/339.f,
     {0.f,.400f,4533},{34.f/212.f,17.f/30.f,3400}},
    {0xfdca237cu,0x91442dc2u,0xb37647e7u,207.f/212.f,97.f/339.f,
     {0.f,.400f,7067},{40.f/212.f,19.f/30.f,5733}}
};
static const MedClips *clips(void){return &actors[portrait.lucia];}
static const SitEntry *sit_entry(void){
    const MedClips *c=clips();
    return flow.shortEntry?&c->shortEntry:&c->fullEntry;
}
static struct {
    bool requested;
    uint32_t attempt;
} stream;
static void release_clips(void){
    if(stream.requested)CALL(REMOVE_ANIM_DICT,MEDITATION_DICT);
    stream.requested=false;
}
static bool prime_clips(uint32_t now){
    if(stream.requested || VAL(HAS_ANIM_DICT_LOADED,MEDITATION_DICT))return true;
    if(!VAL(DOES_ANIM_DICT_EXIST,MEDITATION_DICT))return false;
    CALL(REQUEST_ANIM_DICT,MEDITATION_DICT);
    stream.requested=true;
    stream.attempt=now;
    event("Meditation dictionary requested.");
    return true;
}
static void warm_clips(uint32_t now){
    if(!foreground() || paused() || BYTE_AT(0x9e40e38) || VAL(GET_IS_LOADING_SCREEN_ACTIVE) ||
       !VAL(IS_GAMEPLAY_CAM_RENDERING))return;
    Entity p=CALL(PLAYER_PED_ID);
    if(!exists(p) || !VAL(DOES_ENTITY_EXIST,REF(p)) || VAL(IS_PED_DEAD_OR_DYING,REF(p),0)
       || exists(CALL(GET_VEHICLE_PED_IS_USING,REF(p),0)))return;
    if(stream.requested && now-stream.attempt>15000 && !VAL(HAS_ANIM_DICT_LOADED,MEDITATION_DICT))
        release_clips();
    prime_clips(now);
}
static bool playing(unsigned clip){
    return clip && VAL(IS_ENTITY_PLAYING_ANIM,REF(portrait.ped),MEDITATION_DICT,clip,1);
}
static void submit_motion(unsigned clip,float phase,float rate,bool retime){
    bool loop=clip==clips()->rest;
    // Local script object layout. +38 holds the animation flags (1 = loop).
    // +40 belongs to a separate flag group. The VM consumes this request here.
    _Alignas(16) uint32_t req[48]={0};
    req[0x08/4]=MEDITATION_DICT;
    req[0x0c/4]=clip;
    req[0x10/4]=bits(phase);
    // Jason's two measured 10x holds both read back 0.100 with +14.
    req[0x14/4]=bits(rate);
    req[0x18/4]=bits(1.f);
    req[0x20/4]=bits(retime?.06f:clip==clips()->sit?sit_entry()->blendIn:(loop?.20f:.125f));
    // The scene edit points cut the stretch early in standalone playback.
    // Play the non-looping rise through its tail and fade into locomotion.
    req[0x24/4]=bits(clip==clips()->rise?.35f:.125f);
    req[0x28/4]=UINT32_MAX;
    req[0x38/4]=loop?1u:0u;
    req[0x50/4]=bits(-1.f);
    CALL(PLAY_ENTITY_SCRIPTED_ANIM,REF(portrait.ped),(uintptr_t)req);
}
static void play_motion(unsigned clip,float phase,uint32_t now){
    submit_motion(clip,phase,1.f,false);
    flow.motion=clip;
    flow.sentAt=now;
    flow.dropped=false;
    char line[155];
    snprintf(line,sizeof line,"Clip %s %s hash=%08x phase=%.4f frame=%u elapsed_ms=%u",
             portrait.lucia?"Lucia":"Jason",clip==clips()->rest?"rest":clip==clips()->sit?"sit":"rise",
             clip,phase,U32(0xabbef44),now-flow.requestAt);
    event(line);
}
static bool bone_height(int bone,float *z){
    if(bone<0)return false;
    Entity pos=CALL(GET_WORLD_POSITION_OF_ENTITY_BONE,REF(portrait.ped),bone);
    float h=number((uint32_t)pos.b);
    if(!exists(pos) || !isfinite(h) || h<portrait.z-.25f || h>portrait.z+2.4f)return false;
    *z=h;return true;
}
static bool submit_sit(uint32_t now){
    if(!prime_clips(now)){event("Meditation dictionary unavailable. Entry cancelled.");return false;}
    if(!VAL(HAS_ANIM_DICT_LOADED,MEDITATION_DICT))return true;
    const MedClips *c=clips();
    if(playing(c->sit)||playing(c->rest)||playing(c->rise)){
        event("An existing meditation animation owns the actor.");return false;
    }
    unsigned bones[]={0x8133de19u,0x2b3fa955u}; // pelvis, spine3
    flow.heightBone=-1;
    for(unsigned i=0;i<ARRAYSIZE(bones);i++){
        int b=VAL(GET_ENTITY_BONE_INDEX_BY_NAME,REF(portrait.ped),bones[i]);
        if(bone_height(b,&flow.standingZ)){flow.heightBone=b;break;}
    }
    // Read mode only when the dictionary is ready. A standing player needs
    // the weight transfer at the start of the clip, even after a cold load.
    int mode=VAL(PED_MODE,REF(portrait.ped));
    flow.shortEntry=mode==1;
    const SitEntry *entry=sit_entry();
    play_motion(c->sit,entry->phase,now);
    char line[128];
    snprintf(line,sizeof line,"Sit entry mode=%d branch=%s blend_ms=%.0f duration_ms=%u",
             mode,flow.shortEntry?"short":"full",1000.f*entry->blendIn,entry->durationMs);
    event(line);
    return true;
}
static bool advance_clip(Input *x,uint32_t elapsed){
    const MedClips *c=clips();
    uint32_t now=x->now;
    if(!flow.motion){
        if(!x->available || !x->stationary || elapsed>5000){
            event("Clip load cancelled before entry.");return false;
        }
        return submit_sit(now);
    }
    uint32_t age=now-flow.sentAt;
    if(!x->ownPose){
        if(!flow.dropped){flow.dropped=true;flow.missingAt=now;}
        if(now-flow.missingAt<(flow.started?350u:2000u))return true;
        event("Clip missing. Ending without scenario fallback.");return false;
    }
    flow.dropped=false;
    if(flow.motion==c->rest){
        if(!flow.started){
            flow.started=true;
            event("Base meditation loop confirmed.");
        }
        x->ready=!cfg.camera || now-flow.cameraAt>=blend_ms();
        return true;
    }
    const SitEntry *entry=sit_entry();
    float phase=number((uint32_t)VAL(_GET_ENTITY_ANIM_CURRENT_TIME,REF(x->ped),MEDITATION_DICT,c->sit));
    if(!flow.started){
        flow.started=true;
        flow.playAt=now;
        char line[118];
        snprintf(line,sizeof line,"Sit playback detected. elapsed_ms=%u phase=%.4f bone_available=%d",
                 elapsed,phase,flow.heightBone>=0);
        event(line);
    }
    uint32_t played=now-flow.playAt;
    if(!flow.framed){
        // A task can be reported running while standing. Prefer the first
        // measured descent. Only use clip progress if no bone was available.
        float z=0;
        bool tracked=flow.heightBone>=0;
        if(tracked && (!bone_height(flow.heightBone,&z) || flow.standingZ-z<.015f))return true;
        if(!tracked && (!isfinite(phase) || phase<entry->phase+.006f || phase>1.f))return true;
        flow.framed=true;flow.cameraAt=now;
        enter_camera();
        char line[156];
        snprintf(line,sizeof line,"Motion frame=%u camera=%d elapsed_ms=%u phase=%.4f tracked=%d drop_m=%.3f",
                 U32(0xabbef44),portrait.camera!=0,elapsed,phase,tracked,tracked?flow.standingZ-z:0.f);
        event(line);
    }
    // Blend onto the single seated loop near the final authored samples.
    // Discard non-normalized readings. Never time this from the keypress.
    bool nearEnd=phase>=c->seatBlendPhase && phase<=1.f && played>=entry->durationMs/2;
    bool noPhase=!isfinite(phase) || phase<=entry->phase || phase>1.f;
    if(nearEnd || (noPhase && now-flow.cameraAt+165>=entry->durationMs)){
        char line[120];
        snprintf(line,sizeof line,"Sit blend phase=%.4f played_ms=%u measured_phase=%d",phase,played,nearEnd);
        event(line);
        play_motion(c->rest,0.f,now);
        flow.started=false;
        x->ownPose=false;
    }else if(age>entry->durationMs+3000){
        event("Sit progress stalled.");return false;
    }
    return true;
}
static void stop_motion(unsigned clip){
    if(clip)CALL(STOP_ANIM_TASK,REF(portrait.ped),MEDITATION_DICT,clip,bits(.125f));
}
// A request can still be queued when an exit arrives. Cancel only our own
// named task, including a previous phase still playing during the handoff.
static void close_motion(void){
    if(!flow.motion)return;
    const MedClips *c=clips();
    stop_motion(flow.motion);
    if(flow.motion!=c->sit && playing(c->sit))stop_motion(c->sit);
    if(flow.motion==c->rise && playing(c->rest))stop_motion(c->rest);
    flow.motion=0;
}
