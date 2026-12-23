// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Keep the activity's native MoodMeditation. Instead of retriggering the
// 1.67 s micro-expression, request the long native eyes-closed/no-reactions
// base. PLAY_FACIAL_ANIM has no rate argument. Never retime the body here.
enum { MEDITATION_MOOD=0x98119880u, FACE_DICT=0x5d28df5au,
       CLOSED_EYES=0x5de7c111u };
// The playable window is 1,400 intervals at 60 Hz, shorter than the source.
#define EYES_MS (1400.f * 1000.f / 60.f)
static struct {
    Entity ped;
    int owner;
    bool ownsDict,active,played,confirmed,borrowed,missing;
    uint32_t playedAt,checkedAt,missingAt,requests;
    bool sampling,accelerated;
    float phase;
    uint32_t sampleAt,realMs[2];
    double clipMs[2];
} face;
static struct {
    Entity ped;
    int owner;
    uint32_t since;
} faceRelease;
static void prepare_face(Entity p){
    face.ped=p;
    if(!VAL(HAS_ANIM_DICT_LOADED,FACE_DICT) && VAL(DOES_ANIM_DICT_EXIST,FACE_DICT)){
        CALL(REQUEST_ANIM_DICT,FACE_DICT);
        face.ownsDict=true;
    }
}
// The engine tags a mood with the calling script id. If the exit event
// reached another script, catch the original owner's next timer callback.
static void finish_face_release(void){
    if(!faceRelease.owner)return;
    if(GetTickCount()-faceRelease.since>2000){
        faceRelease.owner=0;
        event("Face owner not seen again during cleanup.");return;
    }
    if(VAL(GET_ID_OF_THIS_THREAD)!=faceRelease.owner)return;
    if(VAL(DOES_ENTITY_EXIST,REF(faceRelease.ped)))CALL(FACE_CLEAR,REF(faceRelease.ped));
    faceRelease.owner=0;
    event("Facial mood released on original script.");
}
// Only report a rate for the face when the game actually exposes a phase.
// Compare like-for-like samples, ignoring stalls, skips and changes of speed.
static void sample_expression(Entity p,uint32_t now){
    float phase=number((uint32_t)VAL(_GET_ENTITY_ANIM_CURRENT_TIME,REF(p),FACE_DICT,CLOSED_EYES));
    if(!isfinite(phase) || phase<0.f || phase>1.f){face.sampling=false;return;}
    bool accelerated=worldBoost && cfg.world>1;
    uint32_t dt=now-face.sampleAt;
    if(face.sampling && face.accelerated==accelerated && dt>0 && dt<=300){
        float d=phase-face.phase;
        if(d<-.5f)d+=1.f;
        float ms=d*EYES_MS;
        if(ms>0.f && ms<=dt*(cfg.world+1.f)+60.f){
            face.realMs[accelerated]+=dt;
            face.clipMs[accelerated]+=ms;
        }
    }
    face.sampling=true;face.accelerated=accelerated;
    face.phase=phase;face.sampleAt=now;
}
static void report_expression(void){
    char line[170],rate[2][24]={"unknown","unknown"};
    for(int i=0;i<2;i++)if(face.realMs[i]>=500)
        snprintf(rate[i],sizeof rate[i],"%.3f",face.clipMs[i]/face.realMs[i]);
    snprintf(line,sizeof line,"Expression timing. requests=%u normal=%s accelerated=%s samples_ms=%u/%u",
             face.requests,rate[0],rate[1],face.realMs[0],face.realMs[1]);
    event(line);
}
static void seated_face(uint32_t now){
    Entity p=face.ped;
    if(!exists(p) || faceRelease.owner)return;
    if(!face.active){
        face.owner=VAL(GET_ID_OF_THIS_THREAD);
        // Script priorities are indices 0..6, distinct from scene priorities.
        CALL(FACE_MOOD,REF(p),MEDITATION_MOOD,6);
        face.active=true;
        event("Seated MoodMeditation requested.");
    }
    if((face.borrowed || face.played) && now-face.checkedAt<80)return;
    if(!VAL(HAS_ANIM_DICT_LOADED,FACE_DICT))return;
    face.checkedAt=now;
    if(VAL(IS_ENTITY_PLAYING_ANIM,REF(p),FACE_DICT,CLOSED_EYES,1)){
        if(!face.played)face.borrowed=true;
        if(!face.confirmed)event("Closed-eye facial layer confirmed.");
        face.confirmed=true;face.missing=false;
        if(face.played)sample_expression(p,now);
        return;
    }
    face.sampling=false;
    if(face.played){
        // Some builds never expose facial clips via the body query. A false
        // result in that case must never cause a second playback request.
        if(!face.confirmed)return;
        if(!face.missing){face.missing=true;face.missingAt=now;return;}
        // A confirmed end may renew the layer, at most once per full real
        // duration. Mouse edges and simulation time cannot shorten the delay.
        if(now-face.missingAt<250 || (now-face.playedAt)<EYES_MS)return;
    }
    face.borrowed=false;
    CALL(PLAY_FACIAL_ANIM,REF(p),CLOSED_EYES,FACE_DICT);
    if(!face.played)event("Quiet closed-eye base requested.");
    face.played=true;face.playedAt=now;face.requests++;
    face.confirmed=face.missing=false;
}
static void release_face(void){
    Entity p=face.ped;
    if(face.active)report_expression();
    if(face.active && VAL(DOES_ENTITY_EXIST,REF(p))){
        if(face.played)CALL(STOP_ANIM_TASK,REF(p),FACE_DICT,CLOSED_EYES,bits(.10f));
        if(face.owner && VAL(GET_ID_OF_THIS_THREAD)!=face.owner){
            faceRelease.ped=p;faceRelease.since=GetTickCount();faceRelease.owner=face.owner;
        }else CALL(FACE_CLEAR,REF(p));
        event("Facial release requested before exit.");
    }
    if(face.ownsDict)CALL(REMOVE_ANIM_DICT,FACE_DICT);
    memset(&face,0,sizeof face);
}
