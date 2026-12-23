// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "breath.h"

static struct {
    Entity ped;
    float x,y,z,yaw;
    int hands[2];
    uint32_t seatedAt,sampleAt,samples;
    float rest[3][3],maxShift[2],torsoShift;
    bool sampled[3],motionWarning;
    int seatSpine;
    bool locked,wasBlocked,ground;
    bool returning,sawBlend;
    uint32_t exitAt,returnDelay;
    unsigned returnAttempts;
    int returnCaller;
    int camera,spine,cameraOwner;
    float centerOffset,screenX;
    Entity torso;
    uint32_t retryAt,alignedFrames,repairs,attempts;
    bool aligned,checked,lockedAxis,shotUncertain;
    bool lucia,armed;
} portrait;
static float number(uint32_t raw){ float f;memcpy(&f,&raw,4);return f;}
static uint64_t xy(float a,float b){return ((uint64_t)bits(b)<<32)|bits(a);}
static void still_pose(Entity p,bool quiet) {
    CALL(SET_PED_CAN_HEAD_IK,REF(p),!quiet);
    CALL(SET_PED_CAN_USE_AUTO_CONVERSATION_LOOKAT,REF(p),!quiet);
    if(quiet) CALL(TASK_CLEAR_LOOK_AT,REF(p));
    if(cfg.quiet && portrait.ground){
        CALL(SET_PED_CAN_PLAY_AMBIENT_ANIMS,REF(p),!quiet);
        CALL(SET_PED_CAN_PLAY_GESTURE_ANIMS,REF(p),!quiet,0);
    }
}
// Restrict idle layers only after entry. Leave the actual scenario task
// running so its breathing and the normal exit remain available.
static void lock_idle(bool on) {
    if(!cfg.quiet || !portrait.ground || (!on && !portrait.locked))return;
    Entity p=portrait.ped;
    if(on && !portrait.locked){
        portrait.wasBlocked=VAL(_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS,REF(p))!=0;
        if(!portrait.wasBlocked)CALL(SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,REF(p),1);
    }
    CALL(SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS,REF(p),!on);
    CALL(SET_PED_CAN_ARM_IK,REF(p),!on);
    if(!on && !portrait.wasBlocked)CALL(SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,REF(p),0);
    portrait.locked=on;
}
// Record only peak displacement from the settled pose. This distinguishes
// motion during a hold from idle motion without logging character locations.
static void check_hands(uint32_t now,bool inhale,bool begin){
    if(!cfg.quiet || !portrait.ground)return;
    if(begin){
        portrait.seatedAt=now;
        portrait.seatSpine=VAL(GET_ENTITY_BONE_INDEX_BY_NAME,REF(portrait.ped),0x2b3fa955u);
        portrait.hands[0]=VAL(GET_ENTITY_BONE_INDEX_BY_NAME,REF(portrait.ped),0xa49bbd43u);
        portrait.hands[1]=VAL(GET_ENTITY_BONE_INDEX_BY_NAME,REF(portrait.ped),0xb35aba83u);
    }
    if(now-portrait.seatedAt<650 || now-portrait.sampleAt<90)return;
    portrait.sampleAt=now;
    for(int i=0;i<3;i++){
        int bone=i==2?portrait.seatSpine:portrait.hands[i];
        if(bone<0)continue;
        Entity pos=CALL(GET_WORLD_POSITION_OF_ENTITY_BONE,REF(portrait.ped),bone);
        if(!exists(pos))continue;
        float v[]={number((uint32_t)pos.a),number((uint32_t)(pos.a>>32)),number((uint32_t)pos.b)};
        if(!isfinite(v[0]+v[1]+v[2]))continue;
        if(!portrait.sampled[i]){
            memcpy(portrait.rest[i],v,sizeof v);
            portrait.sampled[i]=true;
        }
        float sq=0;
        for(int j=0;j<3;j++){float d=v[j]-portrait.rest[i][j];sq+=d*d;}
        if(sq>4.f)continue;
        float shift=sqrtf(sq);
        if(i==2)portrait.torsoShift=fmaxf(portrait.torsoShift,shift);
        else{
            portrait.maxShift[inhale]=fmaxf(portrait.maxShift[inhale],shift);
            portrait.samples++;
        }
        // Log the first large deviation even if the user quits without an
        // exit key. Never inject a correction task or record coordinates.
        if(!portrait.motionWarning && shift>(i==2?.065f:.10f)){
            char line[128];
            snprintf(line,sizeof line,"Seated displacement %s shift_m=%.3f inhale=%d elapsed_ms=%u",
                     i==2?"torso":i==0?"left":"right",shift,inhale,now-portrait.seatedAt);
            event(line);portrait.motionWarning=true;
        }
    }
}
static void report_pose(void){
    if(!portrait.ground)return;
    char line[164];
    snprintf(line,sizeof line,"Native pose hand_samples=%u max_shift_rest=%.3f max_shift_hold=%.3f max_torso_shift=%.3f",
             portrait.samples,portrait.maxShift[0],portrait.maxShift[1],portrait.torsoShift);
    event(line);
}
static bool capture_pose(Entity p) {
    portrait.ped=p;
    portrait.armed=portrait.ground=true;
    still_pose(p,true);
    Entity xyz=CALL(GET_ENTITY_COORDS,REF(p),0);
    portrait.x=number((uint32_t)xyz.a);
    portrait.y=number((uint32_t)(xyz.a>>32));
    portrait.z=number((uint32_t)xyz.b);
    Entity fwd=CALL(GET_ENTITY_FORWARD_VECTOR,REF(p));
    float fx=number((uint32_t)fwd.a),fy=number((uint32_t)(fwd.a>>32));
    portrait.yaw=fx*fx+fy*fy>.01f?atan2f(-fx,fy):number((uint32_t)VAL(GET_ENTITY_HEADING,REF(p)));
    _Alignas(16) float normal[4]={0},floorZ[4]={0};
    if(!VAL(GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,REF(xyz),(uintptr_t)floorZ,(uintptr_t)normal)
        || !isfinite(floorZ[0]+portrait.yaw+portrait.x+portrait.y+portrait.z)
        || fabsf(floorZ[0]-portrait.z)>1.6f)return false;
    portrait.z=floorZ[0];
    unsigned role=(unsigned)VAL(PLAYER_CHARACTER,VAL(GET_PLAYER_INDEX));
    if(role!=0xd058819fu && role!=0x072b3ff4u){
        Entity person=CALL(_GET_PERSCHAR_INDEX_FROM_PED_INDEX,REF(p));
        if(exists(person))role=(uint32_t)VAL(CHARACTER,REF(person));
    }
    if(role!=0xd058819fu && role!=0x072b3ff4u){event("No meditation role for this player.");return false;}
    portrait.lucia=role==0xd058819fu;
    return true;
}
// Normal free-position branch of meditationminigame. Scene origin is on
// the ground. The 32 degree camera belongs to location-specific shots.
static uint32_t blend_ms(void){return portrait.lucia?4000u:3000u;}
static uint64_t lens_xy(float distance){
    float reach=distance+(portrait.lucia?.09f:.13f);
    float s=sinf(portrait.yaw),c=cosf(portrait.yaw);
    return xy(portrait.x-reach*s+portrait.centerOffset*c,portrait.y+reach*c+portrait.centerOffset*s);
}
static uint32_t lens_z(void){return bits(portrait.z+.9f-(portrait.lucia?.21f:.13f));}
typedef struct {float aperture,nearClip,farClip,focal,low,high;uint8_t flags[8];} Focus;
_Static_assert(sizeof(Focus)==32,"camera focus block");
static void focus_at(float distance){
    static _Alignas(16) Focus dof={3.5f,.5f,256.f,50.f,35.f,80.f,{1,0,1,0,1,0,0,0}};
    CALL(_SET_CAM_FOCUS_DISTANCE,portrait.camera,bits(distance));
    CALL(_SET_CAM_DOF_PARAMS,portrait.camera,(uintptr_t)&dof);
}
static void align_actor(void){
    // Sample once from the physical actor, not from the previous task target.
    Entity e=CALL(GET_ENTITY_COORDS,REF(portrait.ped),0);
    float x=number((uint32_t)e.a),y=number((uint32_t)(e.a>>32));
    if(isfinite(x+y) && hypotf(x-portrait.x,y-portrait.y)<1.2f){
        portrait.x=x;portrait.y=y;
    }
    Entity f=CALL(GET_ENTITY_FORWARD_VECTOR,REF(portrait.ped));
    float fx=number((uint32_t)f.a),fy=number((uint32_t)(f.a>>32));
    if(isfinite(fx+fy) && fx*fx+fy*fy>.1f)portrait.yaw=atan2f(-fx,fy);
    portrait.spine=VAL(GET_ENTITY_BONE_INDEX_BY_NAME,REF(portrait.ped),0x2b3fa955u);
}
// This is the seated endpoint of the entry shot. Breathing never moves it.
// The game can retire a scripted camera while the clock advances. A recovery
// reuses the saved pose, including the lateral correction and focus distance.
static const float seatDistance=3.f;
static void activate_shot(bool entry){
    CALL(SET_CAM_ACTIVE,portrait.camera,1);
    CALL(RENDER_SCRIPT_CAMS,1,entry?1:0,entry?blend_ms():0,1,0,0);
}
static void create_shot(bool entry){
    int c=VAL(CREATE_CAMERA_WITH_PARAMS,0x019286a9,lens_xy(seatDistance),lens_z(),
              xy(-.06f,0),bits(portrait.yaw+3.14159265f),bits(65.f),0,2);
    if(c<=0||!VAL(DOES_CAM_EXIST,c)){event("Script camera unavailable.");return;}
    portrait.camera=c;
    portrait.cameraOwner=VAL(GET_ID_OF_THIS_THREAD);
    if(portrait.cameraOwner==-1)portrait.cameraOwner=0;
    portrait.shotUncertain=false;
    char info[96];
    snprintf(info,sizeof info,"Camera created. owner=%d entry=%d frame=%u",portrait.cameraOwner,entry,U32(0xabbef44));
    event(info);
    focus_at(seatDistance);
    activate_shot(entry);
    if(entry)event(portrait.lucia?"Native seated camera 4000ms + DOF.":"Native seated camera 3000ms + DOF.");
    else event("Seated camera replaced at saved pose. blend_ms=0");
}
static void enter_camera(void){
    if(!cfg.camera)return;
    align_actor();
    create_shot(true);
}
static void apply_lens(void){
    CALL(SET_CAM_COORD,portrait.camera,lens_xy(seatDistance),lens_z(),0);
    CALL(SET_CAM_ROT,portrait.camera,xy(-.06f,0),bits(portrait.yaw+3.14159265f),2,0);
    focus_at(seatDistance);
}
static void recover_shot(uint32_t now,bool replace){
    // Leave other scripted shots alone. Bound retries per outage, not per session.
    if(portrait.attempts>=2 || (portrait.attempts && now-portrait.retryAt<500) ||
       !VAL(IS_GAMEPLAY_CAM_RENDERING))return;
    portrait.attempts++;portrait.repairs++;portrait.retryAt=now;
    if(replace){
        char msg[140];
        snprintf(msg,sizeof msg,"Camera missing. owner=%d live=%d current=%d frame=%u",portrait.cameraOwner,
                 portrait.cameraOwner && VAL(IS_THREAD_ACTIVE,portrait.cameraOwner,0),
                 VAL(GET_ID_OF_THIS_THREAD),U32(0xabbef44));
        event(msg);
        portrait.camera=0;create_shot(false);
    }
    else{
        activate_shot(false);
        event("Seated camera reactivated at saved pose. blend_ms=0");
    }
}
// During entry, correct lateral displacement only. Freeze the seated axis so
// breathing, hand gestures and head turns cannot swing the camera around.
static void center_seat(void){
    float x=portrait.x,y=portrait.y;
    portrait.torso=(Entity){xy(x,y),bits(portrait.z+.75f)};
    if(portrait.spine>=0){
        Entity spine=CALL(GET_WORLD_POSITION_OF_ENTITY_BONE,REF(portrait.ped),portrait.spine);
        float sx=number((uint32_t)spine.a),sy=number((uint32_t)(spine.a>>32));
        if(exists(spine) && isfinite(sx+sy+number((uint32_t)spine.b)) && hypotf(sx-x,sy-y)<1.2f){
            x=sx;y=sy;portrait.torso=spine;
        }
    }
    float offset=(x-portrait.x)*cosf(portrait.yaw)+(y-portrait.y)*sinf(portrait.yaw);
    portrait.centerOffset+=fmaxf(-.035f,fminf(.035f,offset-portrait.centerOffset));
}
// The two native slots are fixed relative to the viewport. Require the
// projected torso to be on their midline before the first StartGame call.
static bool on_midline(void){
    _Alignas(16) float px[4]={0},py[4]={0};
    portrait.screenX=-1.f;
    if(!VAL(GET_SCREEN_COORD_FROM_WORLD_COORD,REF(portrait.torso),(uintptr_t)px,(uintptr_t)py))
        return false;
    portrait.screenX=px[0];
    return isfinite(px[0]) && fabsf(px[0]-.5f)<=.008f;
}
// Only tolerate one bad handle sample if the saved shot is still visible
// AND its creator is alive. A real loss needs immediate recovery.
static bool still_framed(void){
    if(!portrait.lockedAxis || !portrait.cameraOwner || portrait.shotUncertain ||
       !VAL(IS_THREAD_ACTIVE,portrait.cameraOwner,0))return false;
    Entity pos=CALL(GET_FINAL_RENDERED_CAM_COORD);
    Entity rot=CALL(GET_FINAL_RENDERED_CAM_ROT,2);
    uint64_t goal=lens_xy(seatDistance);
    float dx=number((uint32_t)pos.a)-number((uint32_t)goal);
    float dy=number((uint32_t)(pos.a>>32))-number((uint32_t)(goal>>32));
    float dz=number((uint32_t)pos.b)-number(lens_z());
    return dx*dx+dy*dy+dz*dz<.0009f && cosf(number((uint32_t)rot.b)-portrait.yaw)<-.9998f;
}
static bool check_view(uint32_t now,bool entering){
    if(!cfg.camera)return true;
    int c=portrait.camera;
    bool existsCam=c && VAL(DOES_CAM_EXIST,c);
    bool activeCam=existsCam && VAL(IS_CAM_ACTIVE,c) && VAL(IS_CAM_RENDERING,c);
    if(!activeCam && c && VAL(IS_GAMEPLAY_CAM_RENDERING) && still_framed()){
        portrait.shotUncertain=true;
        event("Camera readback gap. Saved shot visible, rechecking next frame.");
        return false;
    }
    if(!existsCam){
        portrait.aligned=false;portrait.alignedFrames=0;
        if(!portrait.checked){event("Script camera unavailable during view check.");portrait.checked=true;}
        // Keep a temporarily unqueryable handle while a non-gameplay view is on screen.
        recover_shot(now,true);
        return false;
    }
    float previous=portrait.centerOffset;
    if(entering)center_seat();
    bool correcting=fabsf(previous-portrait.centerOffset)>.020f;
    if(VAL(IS_CAM_INTERPOLATING,c)){
        portrait.aligned=false;portrait.alignedFrames=0;
        apply_lens();return false;
    }
    if(activeCam)portrait.shotUncertain=false;
    Entity real=CALL(GET_FINAL_RENDERED_CAM_COORD);
    Entity rot=CALL(GET_FINAL_RENDERED_CAM_ROT,2);
    float x=number((uint32_t)real.a),y=number((uint32_t)(real.a>>32));
    float dir=number((uint32_t)rot.b);
    float s=sinf(portrait.yaw),co=cosf(portrait.yaw);
    float dx=x-portrait.x,dy=y-portrait.y;
    float side=co*dx+s*dy-portrait.centerOffset;
    float front=-s*dx+co*dy;
    bool rotation=cosf(dir-portrait.yaw)<-.9998f;
    bool centered=!entering || on_midline();
    bool good=activeCam && front>1.5f && front<4.5f && fabsf(side)<.035f && rotation && centered;
    if(entering && good && previous!=portrait.centerOffset)apply_lens();
    if(correcting && good){portrait.aligned=false;portrait.alignedFrames=0;return false;}
    if(!good){
        portrait.alignedFrames=0;
        if(!portrait.checked || portrait.aligned){
            char line[138];
            snprintf(line,sizeof line,"View mismatch. rendering=%d front=%.3f side=%.3f yaw_ok=%d torso_x=%.4f",activeCam,front,side,rotation,portrait.screenX);
            event(line);portrait.checked=true;portrait.aligned=false;
        }
        apply_lens();
        if(!activeCam)recover_shot(now,false);
        return false;
    }
    if(portrait.alignedFrames<2)portrait.alignedFrames++;
    if(portrait.alignedFrames==2 && !portrait.aligned){
        portrait.aligned=true;portrait.attempts=0;
        char line[140];
        snprintf(line,sizeof line,"Front view confirmed. side=%.3f correction=%.3f repairs=%u entry_torso_x=%.4f",side,portrait.centerOffset,portrait.repairs,portrait.screenX);
        event(line);
    }
    return portrait.aligned;
}
// The timer callback that sees W/F12 can differ from the script that
// activated the camera. Give its creator the first chance to blend back.
enum { RETURN_MS=2000, RETURN_TIMEOUT=2600, OWNER_WAIT_MS=200, RETRY_MS=160 };
static bool return_shot_live(void){
    int c=portrait.camera;
    return c && VAL(DOES_CAM_EXIST,c) && (VAL(IS_CAM_RENDERING,c) ||
        (VAL(IS_CAM_ACTIVE,c) && VAL(IS_GAMEPLAY_CAM_RENDERING)));
}
static void request_return(uint32_t elapsed,int caller){
    // shared 4DF006 on-foot branch, also 0xB48AC667 (2s, 31, 2, 1).
    // The standard handoff can silently fail even in its original thread.
    // Use the dedicated native blend once instead of repeating that request.
    bool alternate=portrait.returnAttempts!=0;
    if(alternate)CALL(RETURN_BLEND,0,bits(RETURN_MS/1000.f),31,2,1);
    else CALL(RENDER_SCRIPT_CAMS,0,1,RETURN_MS,1,0,0);
    portrait.returnCaller=caller;
    portrait.returnDelay=elapsed;
    portrait.returnAttempts++;
    char msg[152];
    snprintf(msg,sizeof msg,"Gameplay camera blend requested (2000 ms). owner=%d caller=%d attempt=%u delay_ms=%u route=%s",
             portrait.cameraOwner,caller,portrait.returnAttempts,elapsed,alternate?"native-blend":"standard");
    event(msg);
}
static void begin_return(void){
    if(!portrait.camera)return;
    int caller=VAL(GET_ID_OF_THIS_THREAD),owner=portrait.cameraOwner;
    if(owner && caller!=owner && VAL(IS_THREAD_ACTIVE,owner,0)){
        // A foreign callback can also fail to query the camera handle.
        portrait.returning=true;
        char msg[104];
        snprintf(msg,sizeof msg,"Camera return waiting for original script. owner=%d caller=%d",owner,caller);
        event(msg);
    }else if(return_shot_live()){
        portrait.returning=true;
        request_return(0,caller);
    }
}
static bool awaiting_camera_owner(void){
    return finishing && portrait.camera && portrait.returning && portrait.cameraOwner &&
           !portrait.sawBlend && portrait.returnAttempts<2 &&
           (!portrait.returnAttempts || portrait.returnCaller!=portrait.cameraOwner);
}
// Run even when another callback consumed the input for this frame.
// Never repeat an accepted blend or take over a different scripted shot.
static void service_camera_owner(void){
    if(!awaiting_camera_owner() || VAL(GET_ID_OF_THIS_THREAD)!=portrait.cameraOwner)return;
    uint32_t elapsed=GetTickCount()-portrait.exitAt;
    if(elapsed>=RETURN_TIMEOUT || !foreground() || paused() || BYTE_AT(0x9e40e38) ||
       !equal(portrait.ped,CALL(PLAYER_PED_ID)) || !return_shot_live())return;
    if(portrait.returnAttempts && (elapsed<portrait.returnDelay+RETRY_MS ||
       VAL(IS_GAMEPLAY_CAM_RENDERING) || !VAL(IS_CAM_RENDERING,portrait.camera)))return;
    if(VAL(IS_INTERPOLATING_FROM_SCRIPT_CAMS)){
        portrait.sawBlend=true;
        event("Gameplay camera interpolation observed.");
    }else request_return(elapsed,portrait.cameraOwner);
}
static void leave_camera(void){
    int c=portrait.camera;portrait.camera=0;
    if(!c||!VAL(DOES_CAM_EXIST,c))return;
    if(VAL(IS_CAM_ACTIVE,c)){
        // A completed smooth handoff must not start a second catch-up blend.
        if((!portrait.returning || !VAL(IS_GAMEPLAY_CAM_RENDERING)) && VAL(IS_CAM_RENDERING,c))
            CALL(STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP,0,bits(0.f),31,0);
        CALL(SET_CAM_ACTIVE,c,0);
    }
    CALL(DESTROY_CAM,c,0);
}
static void tick_return(uint32_t elapsed){
    if(!portrait.camera)return;
    bool blending=VAL(IS_INTERPOLATING_FROM_SCRIPT_CAMS)!=0;
    if(blending && !portrait.sawBlend){
        portrait.sawBlend=true;event("Gameplay camera interpolation observed.");
    }
    bool gameplay=VAL(IS_GAMEPLAY_CAM_RENDERING)!=0;
    if(portrait.returning && !portrait.sawBlend && elapsed<RETURN_TIMEOUT && return_shot_live()){
        if(!portrait.returnAttempts && elapsed>=OWNER_WAIT_MS && VAL(IS_CAM_RENDERING,portrait.camera)){
            request_return(elapsed,VAL(GET_ID_OF_THIS_THREAD));
            return;
        }
        if(portrait.returnAttempts==1 && !gameplay && elapsed>=portrait.returnDelay+RETRY_MS &&
           VAL(IS_CAM_RENDERING,portrait.camera) && VAL(GET_ID_OF_THIS_THREAD)==portrait.cameraOwner){
            request_return(elapsed,portrait.cameraOwner);
            return;
        }
    }
    uint32_t age=elapsed>=portrait.returnDelay?elapsed-portrait.returnDelay:0;
    bool transferred=!blending && gameplay && (portrait.sawBlend || age>=RETURN_MS);
    if(!portrait.returning || transferred || age>=RETURN_TIMEOUT){
        char line[160];
        snprintf(line,sizeof line,"Camera handoff elapsed_ms=%u gameplay=%d blend_seen=%d owner=%d caller=%d attempts=%u",
                 elapsed,gameplay,portrait.sawBlend,portrait.cameraOwner,portrait.returnCaller,portrait.returnAttempts);
        event(line);
        leave_camera();
    }
}
static void restore_pose(void) {
    if(portrait.armed && VAL(DOES_ENTITY_EXIST,REF(portrait.ped))){lock_idle(false);still_pose(portrait.ped,false);}
    memset(&portrait,0,sizeof portrait);
    InterlockedExchange(&finishing,0);
}
