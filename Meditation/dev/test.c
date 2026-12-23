// SPDX-License-Identifier: GPL-3.0-or-later
#define MED_TEST
#include "../src/timing.h"
#define MED_DIB_TEST
#include "../src/display.h"
#include <stdlib.h>
static unsigned checks;
#define TEST(c) do { ++checks; if(!(c)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#c);exit(1);} }while(0)
static Entity me={12,34},vehicle;
static int health=180;
static bool stopped=true,pose,scene,loading,combat;
static unsigned hits[COUNT_IDS];
static bool headOff,baseOff,armOff,blocked,noFloor,noScene,delayed,male;
static unsigned standRequests,returns,entryFrame,entryCamFrame,standFrame,returnFrame;
static bool gameExiting,returnBlend,returnBlocked,lightPlaying;
static bool lerping,inPlace,badRate,wrongActor,behind,camLost,camMissing,otherShot;
static unsigned entryBlends,shotRecoveries;
static float offsetX,shiftX,axis,projection=.5f;
static unsigned bindingsMade,starts;
static uint64_t viewXY;
static float uiLevel,bodyRate,lightLevel;
static Scene mockScene;
static unsigned currentClip;
static float clipTime,heightDelta,requestedBlend,walkSpeed,loopRate=1.f;
static unsigned rateChanges;
static unsigned screenEffects[5];
static int pedMode;
static bool dictReady,noDict,noHeight;
static bool eyePlaying,faceLoaded=true,faceMood,missLight,hideFace;
static int vmOwner=8,retiredOwner,cameraOwner,lightOwner;
static unsigned faceOwner,faceFreeFrame;
static float faceTime;
static unsigned faceRequests,faceReleases;
static void mock_time_step(Timer *p,float dt,float scale,bool clipped) {
    p->previous=p->ms;
    p->delta=clipped?fminf(dt*scale,1.f/15.f):dt*scale;
    float ms=p->delta*1000+p->fraction;
    p->fraction=ms-floorf(ms);p->ms+=(uint32_t)ms;
    p->frames++;
}
// A live group and enabled options do not imply ownership of menu input.
// Use a nontrivial request ID so narrowing to the low byte fails the test.
enum { TEST_CONTROL_ID=0x12763 };
static bool controlsLive,failControls,emptyLabel,waking,dropFadeIn,spinnerOn,switching;
static int darkOwner;
static unsigned inputEdge,linkedMask=7,enabledMask=7;
static const uint32_t testVerbs[]={0x10e20ab0u,0x4c059837u,0x7576ae41u};
static bool groupLive,parkedGroup,menuUp,menuDown,failOption,failText,stale;
static unsigned choiceDone,created,flags,labelPeriod,labelHours;
// Carbonizzare from this build's names-text64.tsv. Low 32 bits alone
// matched the rejected 0.10.1 log, but are not a valid model key.
static const uint64_t carbonizzare=0xab50f48174204e80ULL;
static uint64_t mockModel=0xab50f48174204e80ULL;
static bool nativeCarResult=true,drivingAuto,carDark,carOn=true,noPrompt,skipClock,wantedNow,arrestedNow,savingNow;

static Entity invoke(enum Id id,uint64_t *args,size_t count){
    if(count!=bindings[id].args){fprintf(stderr,"bad ABI %u %zu\n",id,count);exit(2);}
    hits[id]++;
    if((id==HAS_ANIM_DICT_LOADED || id==DOES_ANIM_DICT_EXIST || id==REQUEST_ANIM_DICT ||
        id==REMOVE_ANIM_DICT) && args[0]==FACE_DICT){
        if(id==REQUEST_ANIM_DICT)faceRequests++;
        if(id==REMOVE_ANIM_DICT)faceReleases++;
        return (Entity){id==DOES_ANIM_DICT_EXIST || faceLoaded,0};
    }
    switch(id) {
    case CAR_MODEL:
        TEST(args[0]==vehicle.a && args[1]==vehicle.b);
        return (Entity){mockModel,0};
    case MODEL_IS_CAR:
        TEST(args[0]==mockModel);
        return (Entity){nativeCarResult,0};
    case AUTO_DRIVE:return (Entity){drivingAuto,0};
    case FADED_IN:return (Entity){!carDark && !waking,0};
    case PLAYER_SWITCH:return (Entity){switching,0};
    case BUSY_SPINNER:return (Entity){spinnerOn,0};
    case FADING_IN:return (Entity){waking,0};
    case FADED_OUT:return (Entity){carDark,0};
    case WANTED:return (Entity){wantedNow,0};
    case ARREST:return (Entity){arrestedNow,0};
    case SAVE_BUSY:return (Entity){savingNow,0};
    case SLEEP_CONTROLS:
        TEST(groupLive && parkedGroup && !controlsLive && carActive && !active);
        TEST(args[0]==0x38d81794u && args[1]==2 && !args[2]);
        controlsLive=!failControls;
        return (Entity){controlsLive?TEST_CONTROL_ID:0,0};
    case CONTROLS_EXIST:
        TEST(args[0]==TEST_CONTROL_ID);return (Entity){controlsLive,0};
    case RELEASE_CONTROLS:
        TEST(args[0]==TEST_CONTROL_ID && controlsLive);
        controlsLive=false;return (Entity){1,0};
    case MENU_EDGE:
        TEST(controlsLive && args[0]==2 && (args[1]==0x911cb09eu || args[1]==0x4403f97fu ||
             args[1]==0x43dbf61fu || args[1]==0x308588e6u));
        return (Entity){args[1]==inputEdge,0};
    case SLEEP_GROUP:
        TEST(!controlsLive && !groupLive && args[0]==0xaf7c55a7u && !args[1] && !args[2]);
        TEST(args[3]==me.a && args[4]==me.b && !args[5] && !args[6] && args[7]==1);
        TEST(!args[8] && !args[9] && !args[10] && !args[11]);
        groupLive=!noPrompt;parkedGroup=false;created=flags=0;
        return (Entity){groupLive?83:0,0};
    case GROUP_FLAG:
        TEST(groupLive && !created && !parkedGroup && !controlsLive);
        TEST(args[0]==83 && args[1]==0xe84184d0u);parkedGroup=true;break;
    case GROUP_VALID:return (Entity){groupLive && args[0]==83,0};
    case GROUP_FREE:TEST(groupLive && args[0]==83);groupLive=false;break;
    case ADD_CHOICE:
        TEST(groupLive && args[0]==83 && created<3 && args[1]==testVerbs[created]);
        if(failOption && created==1)return (Entity){0};
        return (Entity){700+created++,0};
    case OPTION_FLAG:
        if(groupLive){
            static const uint32_t expect[]={0xc1f3cfa4u,0x64bc5360u,0x0176e28bu};
            TEST(args[0]==699+created && flags<3 && args[1]==expect[flags]);flags++;
        }
        break;
    case GRANT_CHOICE:
        TEST(groupLive && args[0]==699+created && flags==3);flags=0;break;
    case SLEEP_LABEL:{
        SleepArgs *a=(SleepArgs*)(uintptr_t)args[2];
        TEST(!args[0] && a && a->stride==8);
        if(args[1]==0x6c32beeau){
            TEST(a->count==2 && a->items[0]->type->name==0xfb9ed3d410edb0d9ULL);
            TEST(a->items[1]->type->kind==0x8000000bu);
            labelPeriod=a->items[0]->value;labelHours=a->items[1]->value;
        }else TEST(!a->count && (args[1]==0xebaad40au || args[1]==0x847afb8au));
        return (Entity){failText?0:args[1]+0x100000000ULL,0};
    }
    case LABEL_EMPTY:
        TEST(args[0]>UINT32_MAX);return (Entity){emptyLabel,0};
    case CHOICE_TEXT:{
        static const uint32_t textIds[]={0xebaad40au,0x6c32beeau,0x847afb8au};
        TEST(groupLive && args[0]>=700 && args[0]<700+created);
        TEST(args[1]==textIds[args[0]-700]+0x100000000ULL);break;
    }
    case CHOICE_BY_NAME:
        TEST(groupLive && args[0]==83);
        for(unsigned i=0;i<created;i++)if(args[1]==testVerbs[i])return (Entity){stale?999:700+i,0};
        TEST(false);break;
    case CHOICE_READY:
        TEST(groupLive && created==3 && args[0]>=700 && args[0]<=702 && args[1]<=1);
        return (Entity){((args[1]?enabledMask:linkedMask)>>(args[0]-700))&1,0};
    case CHOICE_DISABLED:
        TEST(groupLive && created==3 && args[0]>=700 && args[0]<=702);
        return (Entity){0};
    case CHOICE_DONE:
        TEST(groupLive && created==3 && args[0]>=700 && args[0]<=702);
        return (Entity){controlsLive && args[0]==choiceDone,0};
    case MENU_PRESSED:
        TEST(args[0]==2 && (args[1]==0x4403f97fu || args[1]==0x911cb09eu));
        return (Entity){args[1]==0x4403f97fu?menuDown:menuUp,0};
    case CAR_RUNNING:return (Entity){carOn,0};
    case CAR_ENGINE:TEST(args[0]==vehicle.a && args[1]==vehicle.b);carOn=args[2]!=0;break;
    case SLEEP_OUT:
        TEST(!carDark && args[0]==0xc83c3961u && args[1]==1400 && args[7]==21);
        darkOwner=vmOwner;carDark=true;break;
    case SLEEP_IN:
        TEST(args[0]==0xc83c3961u && args[1]==1400 && args[2]==21);
        if(!dropFadeIn && vmOwner==darkOwner)carDark=false;
        break;
    case ADVANCE_TO_HMS:{
        TEST(carDark && !carOn && args[0]<24 && args[1]==0 && args[2]==0);
        if(skipClock)break;
        unsigned hour=(unsigned)args[0];
        if(hour<U32(0xab5cdd0) || (hour==U32(0xab5cdd0) && (U32(0xab5cdd4) || U32(0xab5cdd8))))U32(0xab5cdc4)++;
        U32(0xab5cdd0)=hour;U32(0xab5cdd4)=U32(0xab5cdd8)=0;break;
    }
    case FACE_MOOD:
        TEST(session.phase==SEATED && !faceMood && args[0]==me.a && args[1]==me.b);
        TEST(args[2]==0x98119880 && args[3]==6);
        faceOwner=vmOwner;faceMood=true;break;
    case FACE_CLEAR:
        TEST(faceMood && faceOwner==(unsigned)vmOwner);
        faceMood=false;faceFreeFrame=U32(0xabbef44);break;
    case PLAY_FACIAL_ANIM:
        TEST(faceLoaded && faceMood && session.phase==SEATED && args[2]==0x5de7c111 && args[3]==0x5d28df5a && args[0]==me.a && args[1]==me.b);
        eyePlaying=true;break;
    case PED_MODE:TEST(args[0]==me.a && args[1]==me.b);return (Entity){(uint32_t)pedMode,0};
    case DOES_ANIM_DICT_EXIST:TEST(args[0]==MEDITATION_DICT);return (Entity){!noDict,0};
    case HAS_ANIM_DICT_LOADED:TEST(args[0]==MEDITATION_DICT);return (Entity){dictReady,0};
    case REQUEST_ANIM_DICT:case REMOVE_ANIM_DICT:TEST(args[0]==MEDITATION_DICT);break;
    case PLAY_ENTITY_SCRIPTED_ANIM:{
        uint32_t *req=(void*)args[2];
        TEST(args[0]==me.a && args[1]==me.b && dictReady && !(args[2]&15));
        TEST(req[2]==0xb075d9acu);
        bool retime=req[3]==clips()->rest && req[8]==bits(.06f);
        if(retime){
            TEST(currentClip==req[3] && session.phase==SEATED && req[4]==bits(isfinite(clipTime)?clipTime:flow.pace.lastPhase));
            TEST(req[6]==bits(1.f));
            loopRate=number(req[5]);
            TEST(loopRate==1.f || loopRate==1.f/cfg.world);
            rateChanges++;
        }else TEST(req[5]==bits(1.f) && req[6]==bits(1.f));
        TEST(req[10]==UINT32_MAX);
        currentClip=req[3];clipTime=number(req[4]);
        requestedBlend=number(req[8]);
        TEST(req[9]==bits(currentClip==clips()->rise?.35f:.125f));
        if(currentClip==clips()->rest && !retime)TEST(requestedBlend==.20f);
        if(currentClip==clips()->rise)TEST(requestedBlend==.125f);
        TEST(req[14]==(currentClip==clips()->rest?1u:0u) && req[16]==0 && req[20]==bits(-1.f));
        if(currentClip==clips()->sit)entryFrame=U32(0xabbef44);
        else if(currentClip==clips()->rise)standFrame=U32(0xabbef44);
        else TEST(currentClip==clips()->rest);
        break;
    }
    case IS_ENTITY_PLAYING_ANIM:
        if(args[2]==FACE_DICT){TEST(args[3]==CLOSED_EYES && args[4]==1);return (Entity){eyePlaying && !hideFace,0};}
        TEST(args[2]==MEDITATION_DICT && args[4]==1);return (Entity){currentClip==args[3],0};
    case _GET_ENTITY_ANIM_CURRENT_TIME:
        if(args[2]==FACE_DICT){
            TEST(!hideFace && eyePlaying && args[3]==CLOSED_EYES);
            return (Entity){bits(faceTime),0};
        }
        TEST(args[2]==MEDITATION_DICT && currentClip==args[3]);return (Entity){bits(clipTime),0};
    case STOP_ANIM_TASK:
        if(args[2]==FACE_DICT){
            TEST(args[3]==CLOSED_EYES && args[4]==bits(.10f));
            eyePlaying=false;break;
        }
        TEST(args[2]==MEDITATION_DICT && args[4]==bits(.125f));
        if(currentClip==args[3])currentClip=0;
        break;
    case SET_PED_CAN_HEAD_IK:headOff=!args[2];break;
    case GET_ENTITY_FORWARD_VECTOR:return (Entity){xy(-sinf(axis),cosf(axis)),0};
    case SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS:baseOff=!args[2];break;
    case SET_PED_CAN_ARM_IK:armOff=!args[2];break;
    case _GET_BLOCKING_OF_NON_TEMPORARY_EVENTS:return (Entity){blocked,0};
    case SET_BLOCKING_OF_NON_TEMPORARY_EVENTS:blocked=args[2]!=0;break;
    case GET_ENTITY_BONE_INDEX_BY_NAME:
        if(noHeight && (args[2]==0x8133de19u || args[2]==0x2b3fa955u))return (Entity){UINT32_MAX,0};
        if(args[2]==0x8133de19u)return (Entity){19,0};
        if(args[2]==0x2b3fa955u)return (Entity){18,0};
        if(args[2]==0xa49bbd43u || args[2]==0xb35aba83u)return (Entity){12,0};
        TEST(false);break;
    case GET_WORLD_POSITION_OF_ENTITY_BONE:
        if(args[2]==19)return (Entity){xy(123.f,234.f),bits(7.1f-heightDelta)};
        if(args[2]==18)return (Entity){xy(123.f+offsetX+shiftX,234.f),bits(6.9f)};
        TEST(args[2]==12);return (Entity){xy(123.f,234.f),bits(6.6f+(boost?.2f:0.f))};
    case GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD:
        ((float*)args[3])[0]=0.f;
        ((float*)args[3])[2]=1.f;
        *((float*)args[2])=6.1f;return (Entity){!noFloor,0};
    case SCENE_NEW:
        if(args[0]==0x6cd70fb7u)lightOwner=vmOwner;
        TEST(args[0]==(male?0xb6c86dedu:0xa3ead292u)||args[0]==0x6cd70fb7u);
        mockScene.value=args[0];return (Entity){noScene?0:(uintptr_t)&mockScene,0};
    case SC_LOADED:return (Entity){!delayed,0};
    case IS_INTERPOLATING_FROM_SCRIPT_CAMS:return (Entity){returnBlend,0};
    case IS_PED_EXITING_SCENARIO:return (Entity){gameExiting,0};
    case IS_CAM_INTERPOLATING:return (Entity){lerping,0};
    case SC_ORIGIN:TEST(args[1]==xy(portrait.x,portrait.y)&&args[2]==bits(6.1f)&&args[5]==2);break;
    case SC_ENTITY:
        if(args[0]==RECEIVER(flow.body)){
            TEST(args[1]==(male?0x257e5bacu:0x2fe5af54u));
            TEST(args[2]==me.a && args[3]==me.b);
            bindingsMade++;
        }
        return (Entity){1,0};
    case SC_PED:
        TEST(args[0]==RECEIVER(flow.body) && args[1]==actor_role());
        return wrongActor?(Entity){42,222}:me;
    case SC_START:
        if(args[0]==RECEIVER(flow.body)){
            TEST(bindingsMade>starts);pose=true;starts++;entryFrame=U32(0xabbef44);
        }else lightPlaying=!missLight;
        break;
    case SC_GET_RATE:return (Entity){bits(badRate?1.f:bodyRate),0};
    case TASK_START_SCENARIO_IN_PLACE_HASH:
        TEST(args[2]==0x49a7a885 && args[3]==UINT64_MAX && args[4]==1 && !pose);
        inPlace=true;entryFrame=U32(0xabbef44);break;
    case IS_PED_USING_SCENARIO_HASH:TEST(args[2]==0x49a7a885);return (Entity){inPlace,0};
    case IS_PED_USING_ANY_SCENARIO:return (Entity){inPlace,0};
    case CLEAR_PED_TASKS:TEST(inPlace && !gameExiting);inPlace=false;standFrame=U32(0xabbef44);break;
    case SC_RUNNING:return (Entity){args[0]==RECEIVER(flow.body)?pose:lightPlaying,0};
    case SC_BOOL:
        if(args[1]==0x11efb101u){standRequests++;pose=false;standFrame=U32(0xabbef44);}
        else if(args[1]==0x7305d9a9u)TEST(!args[2]);
        else TEST(args[1]==0x41507e4bu||args[1]==0xc227eb02u);
        break;
    case SC_ABORT:if(args[0]==RECEIVER(flow.body))pose=false;else lightPlaying=false;break;
    case SC_FLOAT:TEST(args[1]==0x861ec544u);lightLevel=number((uint32_t)args[2]);break;
    case SC_RATE:if(args[0]==RECEIVER(flow.body))bodyRate=number((uint32_t)args[1]);break;
    case OPTION:return (Entity){args[0]==0x57f5a7c7u?23:24,0};
    case UI_NEW:TEST(fabsf(projection-.5f)<=.008f && portrait.aligned && portrait.alignedFrames==2 && !behind && !camLost);return (Entity){123,0};
    case UI_SLOT:TEST(args[0]==123 && args[2]==(args[1]?3:7) && args[4]==!args[1]);break;
    case UI_STYLE:TEST(args[2]==0x358637bdu && args[3]==args[2]);break;
    case UI_BIND:TEST(args[0]==123 && args[1]<2 && args[2]==args[1]+23);break;
    case UI_PROGRESS:TEST(args[1]==(hits[UI_PROGRESS]-1)%2 && number((uint32_t)args[2])>=0.f && number((uint32_t)args[2])<=1.f);uiLevel=number((uint32_t)args[2]);break;
    case _SET_CAM_DOF_PARAMS:{
        Focus *dof=(Focus*)args[1];
        TEST(dof->aperture==3.5f && dof->focal==50.f && dof->farClip==256.f);
        TEST(dof->flags[0]==1&&dof->flags[2]==1&&dof->flags[4]==1);break;
    }
    case RETURN_BLEND:
        TEST(!otherShot && !returnBlend && returnBlocked && !camLost && !camMissing);
        TEST(args[0]==0 && args[1]==bits(2.f) && args[2]==31 && args[3]==2 && args[4]==1);
        returns++;returnFrame=U32(0xabbef44);break;
    case RENDER_SCRIPT_CAMS:
        TEST(args[3]==1 && !otherShot);
        if(args[0]){
            if(args[1]){
                TEST(args[2]==(male?3000:4000) && active!=SEATED);
                entryBlends++;entryCamFrame=U32(0xabbef44);
            }else{
                TEST(args[2]==0);
                shotRecoveries++;
            }
            camLost=false;
        }else{
            TEST(args[1]==1 && args[2]==RETURN_MS);
            returns++;returnFrame=U32(0xabbef44);
        }
        break;
    case SET_CAM_COORD:viewXY=args[1];break;
    case SET_CAM_ROT:TEST(args[3]==2 && args[4]==0);break;
    case GET_FINAL_RENDERED_CAM_COORD:return (Entity){behind?xy(122,231):viewXY,bits(male?6.87f:6.79f)};
    case GET_FINAL_RENDERED_CAM_ROT:return (Entity){xy(-.06f,0),bits(portrait.yaw+3.14159265f)};
    case GET_SCREEN_COORD_FROM_WORLD_COORD:
        *(float*)args[2]=projection;*(float*)args[3]=.5f;return (Entity){1,0};
    case IS_CAM_RENDERING:return (Entity){!camLost,0};
    case GET_ENTITY_COORDS:return (Entity){xy(123.f+offsetX,234.f),bits(7.f)};
    case CREATE_CAMERA_WITH_PARAMS:
        cameraOwner=vmOwner;
        TEST(args[0]==0x019286a9 && args[5]==bits(65.f) && args[7]==2);
        if(camMissing){
            TEST(viewXY==args[1] && args[4]==bits(portrait.yaw+3.14159265f));
            camMissing=false;
        }else TEST(fabsf(number((uint32_t)(args[1]>>32))-(234.f+cosf(axis)*(male?3.13f:3.09f)))<.001f);
        viewXY=args[1];
        TEST(fabsf(number((uint32_t)args[2])-(male?6.87f:6.79f))<.001f);
        return (Entity){777,0};
    case IS_CAM_ACTIVE:case DOES_CAM_EXIST:return (Entity){args[0]==777 && !camMissing,0};
    case _GET_PERSCHAR_INDEX_FROM_PED_INDEX:return (Entity){1,1};
    case CHARACTER:case PLAYER_CHARACTER:return (Entity){male?0x072b3ff4u:0xd058819fu,0};
    case FX:
        for(int i=0;i<5;i++)if(args[0]==effect[i]){screenEffects[i]++;return (Entity){0};}
        TEST(false);break;
    case GET_ID_OF_THIS_THREAD: return (Entity){vmOwner,0};
    case IS_THREAD_ACTIVE: TEST(args[0] && args[1]==0);return (Entity){(int)args[0]!=retiredOwner,0};
    case PLAYER_PED_ID:return me;
    case GET_ENTITY_SPEED:return (Entity){bits(walkSpeed),0};
    case IS_PED_IN_COMBAT:return (Entity){combat,0};
    case GET_IS_LOADING_SCREEN_ACTIVE:return (Entity){loading,0};
    case IS_ENTITY_PLAYING_ANIM_SCENE:return (Entity){scene,0};
    case IS_GAMEPLAY_CAM_RENDERING:return (Entity){!otherShot && !returnBlocked,0};
    case DOES_ENTITY_EXIST:case READY:case MUSIC:return (Entity){1,0};
    case GET_ENTITY_HEALTH:return (Entity){health,0};
    case GET_VEHICLE_PED_IS_USING:return vehicle;
    case IS_PED_SITTING_IN_ANY_VEHICLE:return (Entity){exists(vehicle),0};
    case IS_VEHICLE_STOPPED:return (Entity){stopped,0};
    case ITEM: return (Entity){args[1]==0xd8cb019a?11:12,0};
    case PLAY: TEST(args[1]==me.a && args[2]==me.b); break;
    default:break;
    }
    return (Entity){0};
}
// Map only header and .text bytes into private non-executable memory. The
// game's DLL is never loaded and none of the game's functions are executed.
static void image_test(const wchar_t *path) {
    FILE *f=_wfopen(path,L"rb");TEST(f);
    game=VirtualAlloc(NULL,0x0b06d000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);TEST(game);
    TEST(fread(game,1,1024,f)==1024);
    TEST(fread(game+0x1000,1,0x5f3fa00,f)==0x5f3fa00);fclose(f);
    TEST(expected());
    for(size_t i=0;i<ARRAYSIZE(sites);i++)TEST(untouched(&sites[i]));
    BYTE_AT(0x3e8581e)^=1; TEST(!install()); BYTE_AT(0x3e8581e)^=1;
    BYTE_AT(bindings[PLAY].addr+bindings[PLAY].offset)^=1;TEST(!expected());
    BYTE_AT(bindings[PLAY].addr+bindings[PLAY].offset)^=1;
    U32(0xab45e80)=26;TEST(!install());U32(0xab45e80)=0;
    TEST(install());
    for(size_t i=0;i<ARRAYSIZE(sites);i++){
        unsigned char *pc=game+sites[i].rva;
        int32_t delta;memcpy(&delta,pc+1,4);
        uintptr_t target;memcpy(&target,pc+5+delta+6,8);TEST(target==sites[i].fn);
    }
    TEST(!install());
    TEST(car_bindings_ok() && sleep_probe_supported());
    TEST(bindings[ADVANCE_TO_HMS].hash==0x1772f4e2fe7b8af5ULL && bindings[ADVANCE_TO_HMS].args==3);
    for(int i=CAR_MODEL;i<COUNT_IDS;i++){
        TEST(bindings[i].addr!=0x3cd6940 && bindings[i].addr!=0x1abcf90);
    }
    BYTE_AT(0x507147f)^=1;TEST(!sleep_probe_supported() && car_bindings_ok());BYTE_AT(0x507147f)^=1;
    // Identity and the actual vehicle-type predicate, not just an ABI match.
    TEST(bindings[CAR_MODEL].hash==0x6def2c9a2589560cULL);
    TEST(!memcmp(game+0x3c0a497,"\x48\x89\x01",3)); // stores RAX
    TEST(!memcmp(game+0x4a89861,"\x48\x8b\x08",3)); // loads RCX
    TEST(bindings[MODEL_IS_CAR].hash==0x53852e42645e00e9ULL);
    TEST(!memcmp(game+0x4a89864,"\xe8\x47\x25\x6b\xfd",5));
    TEST(!memcmp(game+0x213bdd4,"\x83\xb8\xdc\x01\x00\x00\x00",7));
    BYTE_AT(bindings[SLEEP_GROUP].addr+bindings[SLEEP_GROUP].offset)^=1;
    TEST(expected() && !car_bindings_ok());
    BYTE_AT(bindings[SLEEP_GROUP].addr+bindings[SLEEP_GROUP].offset)^=1;
    printf("Game image: %d native signatures and %zu call sites verified. Conflicts rejected.\n",COUNT_IDS,ARRAYSIZE(sites));
}
static void frame(bool tap,bool l,bool r){
    keys[1]=l;keys[2]=r;pending=tap;if(tap)keyPressedAt=(LONG)GetTickCount();U32(0xabbef44)++;script_timer();
}
static void settle(void){
    if(finishing){
        if(flow.isolated && currentClip==clips()->rise){
            clipTime=.997f;frame(0,0,0);currentClip=0;
        }
        portrait.exitAt-=8200;frame(0,0,0);
        TEST(!finishing&&!headOff);
    }
    if(releaseLatch)frame(0,0,0);
}
static void seat(void){
    settle();
    frame(true,false,false);TEST(active==ENTERING&&!boost);
    TEST(portrait.camera==777 && pose && headOff && !baseOff && !armOff);
    TEST(entryFrame==U32(0xabbef44) && entryCamFrame==entryFrame);
    frame(0,0,0);TEST(flow.started && flow.framed);
    session.since-=4100;flow.cameraAt-=blend_ms()-100;
    lerping=true;frame(0,1,1);TEST(active==ENTERING&&!boost&&!flow.ui);
    flow.cameraAt-=200;
    lerping=false;frame(0,0,0);TEST(!flow.ui && active==SEATED);
    frame(false,false,false);TEST(active==SEATED&&!boost);
    TEST(headOff&&baseOff&&armOff&&blocked&&portrait.camera==777&&flow.ui&&(flow.lit==cfg.fx));
    scene=false;
}
static void flow_test(void) {
    TEST(cfg.fallback==CLIP_MODE);cfg.fallback=1;
    combat=true;frame(true,0,0);TEST(!active);combat=false;
    scene=true;frame(true,0,0);TEST(!active);scene=false;
    loading=true;frame(true,0,0);TEST(!active);loading=false;
    BYTE_AT(0x9e40e38)=1;frame(true,0,0);TEST(!active);BYTE_AT(0x9e40e38)=0;
    seat();TEST(starts==1&&hits[MUSIC]==2);
    portrait.seatedAt-=1000;portrait.sampleAt-=100;
    frame(0,1,0);TEST(!boost && portrait.samples==2);frame(0,1,1);TEST(boost&&fast()&&hits[PLAY]==1);
    TEST(bodyRate==1.f/cfg.world&&hits[SC_COLOR]==5&&hits[AMBIENT_PLAY]==1&&hits[UI_BEGIN]==1);
    TEST(screenEffects[0]==1 && !screenEffects[1] && !screenEffects[4]);
    portrait.sampleAt-=100;frame(0,1,1);TEST(fabsf(portrait.maxShift[1]-.2f)<.001f);
    session.breathAt-=1400;frame(0,1,1);TEST(flow.progress>=.49f&&flow.progress<.59f);
    session.breathAt-=3600000;
    for(int i=0;i<3000;i++)frame(0,1,1);
    TEST(boost&&hits[PLAY]==1&&session.held&&flow.progress==1.f);
    TEST(uiLevel==1.f && fabsf(lightLevel-.05f)<.001f);
    keys[1]=false;TEST(!fast());
    frame(0,0,1);TEST(!boost&&hits[PLAY]==2);
    session.breathAt-=2801;frame(0,0,0);TEST(flow.progress==0.f&&uiLevel==0.f&&bodyRate==1.f&&fabsf(lightLevel-.1f)<.001f);
    frame(0,1,1);TEST(boost&&hits[PLAY]==3);frame(0,1,0);TEST(!boost&&hits[PLAY]==4);
    frame(1,1,1);TEST(!active&&!boost&&releaseLatch&&standRequests==1);
    TEST(hits[ITEM_FREE]==2&&hits[ASSET_FREE]==1&&hits[BANK_FREE]==1&&hits[MUSIC]==3);
    TEST(screenEffects[1]==1 && screenEffects[2]==1 && screenEffects[3]==2 && screenEffects[4]==1);
    TEST(hits[UI_END]==1 && hits[OPTION_FREE]==2 && hits[AMBIENT_STOP]==1 && hits[AMBIENT_RELEASE]==1);
    TEST(headOff&&finishing&&hits[DESTROY_CAM]==0);
    TEST(!baseOff && !armOff && !blocked);
    TEST(starts==1 && hits[SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS]>3000);
    TEST(returnFrame==standFrame && standFrame==U32(0xabbef44) && portrait.returning);
    returnBlend=true;portrait.exitAt-=1100;frame(0,0,0);TEST(finishing&&headOff&&portrait.sawBlend);
    returnBlend=false;portrait.exitAt-=901;frame(0,0,0);
    TEST(hits[DESTROY_CAM]==1 && hits[STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP]==0 && !finishing);
    scene=false;settle();TEST(!releaseLatch);
    seat();frame(0,1,1);health--;frame(0,1,1);TEST(!boost&&!active);frame(0,0,0);
    seat();me.a++;frame(0,0,0);TEST(!active&&standRequests==1);pose=false;
    seat();frame(0,1,1);pose=false;frame(0,1,1);TEST(active&&session.missing&&!boost);
    pose=true;frame(0,1,1);TEST(active&&!session.missing&&boost);
    pose=false;frame(0,0,0);session.lostAt-=400;frame(0,0,0);TEST(!active&&standRequests==1);
    frame(1,0,0);session.since-=16000;frame(0,0,0);TEST(!active);
    settle();
    unsigned sit=starts,sounds=hits[PLAY],fx=hits[FX],music=hits[MUSIC];
    vehicle=(Entity){123,7};stopped=false;frame(1,0,0);TEST(!active);
    stopped=true;frame(1,0,0);TEST(carActive&&!active&&!headOff&&!portrait.camera);frame(0,1,1);TEST(!fast() && !worldBoost && !carActive);
    Timer parked={0};simulation(&parked,.033f,1.f,true);
    TEST(fabsf(parked.ms+parked.fraction-33.f)<.001f);
    stopped=false;frame(0,1,1);TEST(!boost&&!active&&!headOff);
    TEST(sit==starts&&sounds==hits[PLAY]&&fx==hits[FX]&&music==hits[MUSIC]);
    frame(0,0,0);stopped=true;frame(1,0,0);frame(0,0,0);TEST(!fast() && carActive);
    vehicle=(Entity){0};frame(0,1,1);TEST(!active);frame(0,0,0);
    seat();frame(0,1,1);focus=false;TEST(!fast());frame(0,0,0);TEST(!active);focus=true;
    seat();frame(0,1,1);heartbeat-=700;TEST(!fast());frame(0,1,1);
    BYTE_AT(0xabbe2e0)=1;TEST(!fast());frame(0,0,0);TEST(!active);BYTE_AT(0xabbe2e0)=0;
    settle();TEST(!mouse_edge(1,true,true));seat();
    TEST(!mouse_edge(1,true,false)&&mouseHeld==0);
    TEST(mouse_edge(1,true,true));frame(0,0,0);TEST(!boost);
    TEST(mouse_edge(2,true,true));frame(0,0,0);TEST(boost);
    uint64_t seatedView=viewXY;
    unsigned coords=hits[SET_CAM_COORD];
    session.breathAt-=3000;frame(0,0,0);TEST(viewXY==seatedView && hits[SET_CAM_COORD]==coords);
    TEST(mouse_edge(1,false,true));TEST(!boost);frame(0,0,0);TEST(!session.breathing);
    session.breathAt-=3000;frame(0,0,0);TEST(viewXY==seatedView && hits[SET_CAM_COORD]==coords);
    frame(1,0,0);TEST(mouse_edge(2,false,true));settle();TEST(!mouseHeld);
    blocked=true;seat();frame(1,0,0);settle();TEST(blocked);blocked=false;
    noFloor=true;frame(1,0,0);TEST(!active&&!headOff);noFloor=false;
    cfg.fallback=0;noScene=true;frame(1,0,0);TEST(!active&&!headOff);noScene=false;
    delayed=true;frame(1,0,0);frame(0,0,0);TEST(active==ENTERING&&!portrait.camera);
    frame(1,0,0);TEST(!active&&!pose&&!headOff);delayed=false;cfg.fallback=1;
    male=true;seat();
    seatedView=viewXY;coords=hits[SET_CAM_COORD];
    for(int i=0;i<8;i++){
        frame(0,1,1);session.breathAt-=2850;frame(0,1,1);
        frame(0,0,0);session.breathAt-=2850;frame(0,0,0);
        TEST(active==SEATED && viewXY==seatedView);
    }
    TEST(hits[SET_CAM_COORD]==coords);
    frame(1,0,0);settle();male=false;
    puts("Native calls (mock): actor entry/exit, seated camera, 3/4s easing, custom DOF, lighting, ambient loop, two prompts, 8 cycles OK.");
    puts("Input and mocked script events: ground, car, filtered mouse, camera, head restore, sound, effects, interruptions OK.");
}
static void entry_test(void){
    TEST(cfg.fallback==1 && !clock_visible(OFF) && !clock_visible(ENTERING));
    TEST(clock_visible(SEATED) && !clock_visible(OFF));
    male=true;settle();
    unsigned joins=starts,uiStarts=hits[UI_BEGIN],sitCount=hits[TASK_START_SCENARIO_IN_PLACE_HASH];
    frame(1,0,0);frame(0,0,0);
    TEST(flow.started && flow.framed && !clock_visible(active));
    // Replay the 0.8.0 regression. Confirm the first clip, lose the scene
    // around 1.9 s, then ensure a second task cannot replay the entrance.
    flow.cameraAt-=1900;session.since-=1900;
    pose=false;frame(0,1,1);TEST(flow.dropped && !boost);
    flow.missingAt-=360;frame(0,1,1);
    TEST(starts==joins+1 && !boost && !flow.ui && !active && !portrait.camera);
    TEST(hits[TASK_START_SCENARIO_IN_PLACE_HASH]==sitCount);
    settle();
    delayed=true;frame(1,0,0);
    TEST(inPlace && flow.scenario && !flow.joined && !flow.body.value);
    TEST(entryFrame==U32(0xabbef44) && entryCamFrame==entryFrame);
    offsetX=.34f;shiftX=.21f;
    frame(0,1,1);TEST(portrait.camera && !boost && !clock_visible(active));
    session.since-=6000;flow.cameraAt-=4100;flow.lightAt-=5600;
    behind=true;for(int i=0;i<20;i++)frame(0,0,0);
    TEST(flow.lightRetry && !flow.lit && inPlace && hits[TASK_START_SCENARIO_IN_PLACE_HASH]==sitCount+1);
    delayed=false;
    TEST(!flow.ui && !boost && active==SEATED && hits[UI_BEGIN]==uiStarts);
    behind=false;projection=.57f;frame(0,1,1);TEST(boost && !worldBoost && !flow.ui);frame(0,0,0);
    TEST(!flow.ui && !boost && hits[UI_BEGIN]==uiStarts);
    projection=.5f;frame(0,0,0);TEST(!flow.ui && !boost);frame(0,1,1);
    TEST(fabsf(number((uint32_t)viewXY)-123.55f)<.001f);
    TEST(active==SEATED && clock_visible(active) && boost && !worldBoost && flow.ui && flow.lit);
    TEST(hits[UI_BEGIN]==uiStarts+1 && starts==joins+1);
    Timer normal={0};simulation(&normal,.02f,1.f,true);TEST(normal.ms==20 && fast());
    uint64_t savedView=viewXY;
    unsigned moves=entryBlends,repairs=shotRecoveries,creates=hits[CREATE_CAMERA_WITH_PARAMS];
    TEST(portrait.lockedAxis && portrait.centerOffset>.2f);
    // A temporarily hidden camera must not override another scripted view.
    camMissing=otherShot=true;frame(0,1,1);
    TEST(camMissing && hits[CREATE_CAMERA_WITH_PARAMS]==creates && shotRecoveries==repairs);
    camMissing=otherShot=false;frame(0,1,1);frame(0,1,1);
    TEST(portrait.aligned && viewXY==savedView && shotRecoveries==repairs);
    // Replay the lost camera and the subsequent fallback in the live log.
    camMissing=behind=true;offsetX=.9f;axis=1.3f;frame(0,1,1);behind=false;
    TEST(!camMissing && hits[CREATE_CAMERA_WITH_PARAMS]==creates+1 && portrait.lockedAxis);
    TEST(shotRecoveries==repairs+1 && entryBlends==moves && viewXY==savedView);
    TEST(portrait.yaw==0.f && portrait.centerOffset>.2f && portrait.x<123.4f);
    camLost=true;frame(0,1,1);TEST(camLost && portrait.repairs==1);
    portrait.retryAt=GetTickCount()-600;frame(0,1,1);
    TEST(!camLost && portrait.repairs==2 && viewXY==savedView);
    frame(0,1,1);frame(0,1,1);TEST(portrait.aligned && hits[UI_BEGIN]==uiStarts+1);
    TEST(shotRecoveries==repairs+2 && entryBlends==moves && hits[CREATE_CAMERA_WITH_PARAMS]==creates+1);
    axis=0;
    frame(0,0,0);TEST(!boost);frame(1,0,0);TEST(!active && !inPlace && finishing);settle();
    offsetX=shiftX=0;
    TEST(hits[CLEAR_PED_TASKS]==1 && hits[SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT]==1);
    frame(1,0,0);wrongActor=true;frame(0,0,0);TEST(!flow.started && !flow.ui);
    flow.cameraAt-=3600;scene=true;frame(0,0,0);
    TEST(!active && !inPlace && !headOff && hits[CLEAR_PED_TASKS]==1);scene=false;wrongActor=false;
    frame(1,0,0);frame(0,0,0);frame(0,0,0);
    pose=false;frame(0,0,0);pose=true;frame(0,0,0);
    TEST(flow.joined && !flow.dropped);frame(1,0,0);settle();
    delayed=true;frame(1,0,0);session.since-=3200;frame(0,0,0);
    TEST(inPlace && flow.scenario && !clock_visible(active));delayed=false;
    cancelled=1;frame(0,0,0);TEST(!active && !inPlace && !headOff && !boost);
    cfg.fallback=2;
    unsigned before=starts;
    frame(1,0,0);frame(0,0,0);frame(0,0,0);
    TEST(inPlace && portrait.camera && !flow.body.value && starts==before);
    session.since-=4500;flow.cameraAt-=4100;frame(0,1,1);frame(0,1,1);
    TEST(active==SEATED && flow.ui && flow.lit && boost && !worldBoost);
    frame(1,0,0);settle();TEST(!inPlace && !boost);
    noScene=true;cfg.fallback=1;frame(1,0,0);frame(0,0,0);
    TEST(inPlace && flow.scenario);frame(1,0,0);settle();noScene=false;
    male=false;
    for(int i=0;i<8;i++){
        axis=i*.78539816f;seat();frame(0,1,1);TEST(boost && worldBoost);
        badRate=true;frame(0,1,1);TEST(boost && !worldBoost && bodyRate==1.f);
        badRate=false;frame(0,0,0);frame(0,1,1);TEST(worldBoost);
        frame(1,0,0);settle();TEST(!worldBoost && !boost);
    }
    axis=0;
    puts("Entry: bound actor, no approach task, interrupted entry, delayed paired UI, off-axis view, recovery, eight headings and rejected rates OK.");
}
static void sync_test(void){
    settle();cfg.fallback=2;
    static const int move[]={'W','A','S','D',0};
    for(unsigned i=0;i<ARRAYSIZE(move);i++){
        int k=move[i];male=(i&1)!=0;
        unsigned count=hits[TASK_START_SCENARIO_IN_PLACE_HASH],clears=hits[CLEAR_PED_TASKS],prior=returns;
        frame(1,0,0);
        TEST(entryFrame==U32(0xabbef44) && entryCamFrame==entryFrame && inPlace && flow.scenario);
        frame(0,0,0);
        flow.cameraAt-=4100;session.since-=4100;frame(0,0,0);frame(0,1,1);
        TEST(active==SEATED && flow.lightConfirmed && flow.ui && boost && !worldBoost);
        if(k){
            keys[k]=true;
            if(i%2){queue_move_exit();keys[k]=false;TEST(!boost && pendingMove);}
        }
        frame(!k,1,1);
        TEST(!active && !boost && !worldBoost && finishing && !inPlace && !flow.ui);
        TEST(returns==prior+1 && returnFrame==standFrame && standFrame==U32(0xabbef44));
        TEST(hits[CLEAR_PED_TASKS]==clears+1 && hits[TASK_START_SCENARIO_IN_PLACE_HASH]==count+1);
        returnBlend=true;frame(0,0,0);
        TEST(finishing && portrait.camera && portrait.sawBlend);
        returnBlend=false;portrait.exitAt-=2050;frame(0,0,0);
        TEST(!finishing && !portrait.camera && !headOff && !blocked);
        if(k)keys[k]=false;
        frame(0,0,0);TEST(!active && !releaseLatch && returns==prior+1);
    }
    // Input and engine exit observed on the same tick: avoid clearing twice.
    unsigned clears=hits[CLEAR_PED_TASKS];
    frame(1,0,0);frame(0,0,0);gameExiting=true;keys['A']=true;
    frame(1,0,0);TEST(finishing && returnFrame==U32(0xabbef44) && hits[CLEAR_PED_TASKS]==clears);
    gameExiting=false;keys['A']=false;inPlace=false;settle();
    // Input reaches the controller after the engine already released the pose.
    frame(1,0,0);frame(0,0,0);inPlace=false;keys['S']=true;frame(0,0,0);
    TEST(finishing && returnFrame==U32(0xabbef44) && hits[CLEAR_PED_TASKS]==clears);
    keys['S']=false;settle();
    keys['W']=true;queue_move_exit();frame(0,0,0);TEST(!active && !pendingMove);keys['W']=false;
    // Interrupt while sitting down. A short movement tap must be consumed
    // only once, including when the key is already up by the next frame.
    frame(1,0,0);keys['D']=true;queue_move_exit();keys['D']=false;frame(0,0,0);
    TEST(!active && finishing && returnFrame==U32(0xabbef44) && standFrame==returnFrame);
    returnBlend=true;portrait.exitAt-=RETURN_TIMEOUT+1;frame(0,0,0);
    TEST(!finishing && !portrait.camera && !pendingMove);
    returnBlend=false;
    // The user may disable the camera. Movement and F12 still exit normally.
    cfg.camera=false;unsigned prevBlends=returns;
    frame(1,0,0);TEST(active==ENTERING && inPlace && !portrait.camera);
    frame(1,0,0);TEST(!active && !inPlace && returns==prevBlends);settle();cfg.camera=true;
    cfg.fallback=1;male=false;
    puts("Sync: one entry, same-frame camera, F12/W/A/S/D, short taps, held breath, overlapping exits and handoff OK.");
}
static void actor_step(unsigned realMs,unsigned simMs,float actorMs){
    U32(0xa943768)+=realMs;U32(0xabbef40)+=simMs;
    clipTime=fmodf(clipTime+actorMs/5300.f,1.f);
    frame(0,1,1);
}
static void approve_actor_rate(void){
    TEST(boost && flow.scaled && !worldBoost && !flow.pace.verified);
    actor_step(67,67,67.f/cfg.world);TEST(!worldBoost && flow.pace.primed);
    actor_step(67,67,67.f/cfg.world);TEST(worldBoost && flow.pace.verified);
}
static void isolated_test(void){
    settle();cfg.fallback=CLIP_MODE;
    unsigned old=hits[TASK_START_SCENARIO_IN_PLACE_HASH],bodies=starts,clears=hits[CLEAR_PED_TASKS];
    unsigned before=hits[PLAY_ENTITY_SCRIPTED_ANIM],cameras=hits[CREATE_CAMERA_WITH_PARAMS];
    // The dictionary is requested once from a suitable idle tick. Never take
    // over the view or the keyboard while warming up.
    loading=true;warm_clips(GetTickCount());TEST(!stream.requested);loading=false;
    unsigned previousStops=hits[STOP_ANIM_TASK];
    dictReady=false;warm_clips(GetTickCount());warm_clips(GetTickCount());
    TEST(!active && !portrait.camera && stream.requested && hits[REQUEST_ANIM_DICT]==1);
    frame(1,0,0);TEST(active==ENTERING && !flow.motion);
    for(int i=0;i<20;i++)frame(0,1,1);
    TEST(!boost && !portrait.camera && !currentClip && !flow.ui);
    frame(1,0,0);TEST(!active && !finishing && !headOff && !stream.requested);
    TEST(hits[REMOVE_ANIM_DICT]==1 && hits[STOP_ANIM_TASK]==previousStops);
    noDict=true;frame(1,0,0);TEST(!active && !stream.requested);noDict=false;
    frame(1,0,0);session.since-=5100;frame(0,0,0);
    TEST(!active && !currentClip && !stream.requested);
    dictReady=true;
    currentClip=actors[0].rest;male=true;frame(1,0,0);TEST(!active && currentClip==actors[0].rest);
    currentClip=0;
    TEST(hits[PLAY_ENTITY_SCRIPTED_ANIM]==before && hits[CREATE_CAMERA_WITH_PARAMS]==cameras);
    const int exits[]={0,'W','S','D','A',0};
    for(unsigned i=0;i<ARRAYSIZE(exits);i++){
        int k=exits[i];male=(i%2)==0;
        unsigned modeQueries=hits[PED_MODE];
        // Each pair covers both actors. The game checks specifically for
        // mode 1, rather than mapping every nonzero mode to the short cut.
        int mode=(int)(i/2);
        float start=mode==1?(male?34.f/212.f:40.f/212.f):0.f;
        float blend=mode==1?(male?.566667f:.633333f):.400f;
        uint32_t duration=mode==1?(male?3400u:5733u):(male?4533u:7067u);
        pedMode=i==1?1:mode;
        heightDelta=0;
        if(i==1)dictReady=false;
        frame(1,0,0);
        if(i==1){
            TEST(!currentClip && !flow.framed && stream.requested && hits[PED_MODE]==modeQueries);
            pedMode=mode;
            dictReady=true;frame(0,0,0);
        }
        TEST(active==ENTERING && entryFrame==U32(0xabbef44) && !flow.scenario && !flow.joined);
        TEST(!face.active && !faceMood && !eyePlaying);
        TEST(currentClip==(male?0x3f95649bu:0xfdca237cu) && fabsf(clipTime-start)<.0001f);
        TEST(hits[PED_MODE]==modeQueries+1 && flow.shortEntry==(mode==1));
        TEST(fabsf(requestedBlend-blend)<.00001f && sit_entry()->durationMs==duration);
        pedMode=mode==1?0:1; // changes after dispatch must not restart the entry
        TEST(hits[PLAY_ENTITY_SCRIPTED_ANIM]==before+1 && !portrait.camera);
        // Simulate a misleading "playing" status and advancing animation
        // time for longer than the entire legacy camera transition.
        frame(0,0,0);flow.sentAt-=4200;session.since-=4200;
        clipTime+=.028f;heightDelta=.004f;
        for(int t=0;t<50;t++)frame(0,1,1);
        TEST(flow.started && !portrait.camera && !flow.framed && !boost && !flow.ui);
        heightDelta=.023f;frame(0,1,1);
        TEST(portrait.camera && flow.framed && entryCamFrame==U32(0xabbef44) && !boost);
        clipTime=male?.61f:.95f;flow.playAt-=2300;frame(0,0,0);
        TEST(active==ENTERING && currentClip==clips()->sit);
        flow.playAt-=3400;flow.cameraAt-=blend_ms()+10;
        clipTime=male?.62f:.98f;frame(0,0,0);
        TEST(active==ENTERING && !flow.ui && !boost);
        TEST(currentClip==(male?0x7bda9f7au:0x91442dc2u) && !clipTime);
        frame(0,0,0);frame(0,0,0);
        TEST(active==SEATED && flow.ui && flow.lit && baseOff && armOff && headOff);
        TEST(faceMood && eyePlaying && face.requests==1);
        portrait.seatedAt-=1000;portrait.sampleAt-=120;frame(0,0,0);
        TEST(!portrait.motionWarning);
        shiftX=.08f;portrait.sampleAt-=120;frame(0,0,0);shiftX=0;
        TEST(portrait.motionWarning && fabsf(portrait.torsoShift-.08f)<.001f);
        unsigned moves=entryBlends,coords=hits[SET_CAM_COORD],renders=hits[RENDER_SCRIPT_CAMS];
        uint64_t seatedView=viewXY;
        unsigned rateStart=rateChanges;
        for(int cycle=0;cycle<16;cycle++){
            frame(0,1,1);approve_actor_rate();session.breathAt-=7000;frame(0,1,1);
            TEST(session.held && boost && worldBoost && loopRate==1.f/cfg.world);
            TEST(faceMood && eyePlaying && face.requests==1 && currentClip==clips()->rest);
            frame(0,cycle&1,!(cycle&1));frame(0,0,0);
            TEST(!boost && !worldBoost && loopRate==1.f && currentClip==clips()->rest && active==SEATED);
            TEST(viewXY==seatedView && hits[SET_CAM_COORD]==coords && hits[RENDER_SCRIPT_CAMS]==renders);
        }
        // A single missing handle while the saved shot remains visible is
        // not a reason to create a second camera or start a new blend.
        camMissing=true;frame(0,1,1);
        TEST(camMissing && portrait.shotUncertain && portrait.lockedAxis);
        camMissing=false;frame(0,1,1);
        TEST(!portrait.shotUncertain && hits[RENDER_SCRIPT_CAMS]==renders);
        camLost=true;frame(0,1,1);TEST(portrait.shotUncertain);
        camLost=false;frame(0,1,1);
        TEST(!portrait.shotUncertain && hits[RENDER_SCRIPT_CAMS]==renders);
        camMissing=true;axis=.8f;frame(0,1,1);
        TEST(camMissing && portrait.shotUncertain && hits[RENDER_SCRIPT_CAMS]==renders);
        frame(0,1,1);axis=0;
        TEST(!camMissing && viewXY==seatedView && portrait.lockedAxis && entryBlends==moves);
        TEST(rateChanges==rateStart+33);
        TEST(hits[RENDER_SCRIPT_CAMS]==renders+1 && hits[PLAY_ENTITY_SCRIPTED_ANIM]==before+2+33);
        frame(0,0,0);
        frame(0,1,1);
        if(k){keys[k]=true;queue_move_exit();keys[k]=false;}
        frame(!k,1,1);
        TEST(finishing && !active && !boost && returnFrame==standFrame && standFrame==U32(0xabbef44));
        TEST(currentClip==(male?0x39a1b07fu:0xb37647e7u));
        TEST(!faceMood && !eyePlaying && faceFreeFrame==standFrame);
        TEST(fabsf(clipTime-(male?110.f/339.f:97.f/339.f))<.0001f);
        TEST(rateChanges==rateStart+35);
        TEST(hits[PLAY_ENTITY_SCRIPTED_ANIM]==before+3+35);before+=3+35;
        TEST(hits[PED_MODE]==modeQueries+1 && sit_entry()->durationMs==duration);
        pedMode=0;
        unsigned stops=hits[STOP_ANIM_TASK],handbacks=returns;
        clipTime=.50f;portrait.exitAt-=2100;frame(0,0,0);
        TEST(finishing && !portrait.camera && flow.riseSeen && flow.risePhase==clipTime);
        currentClip=0;frame(0,0,0);TEST(finishing && flow.dropped);
        currentClip=clips()->rise;clipTime=male?.92f:.89f;portrait.exitAt-=4750;frame(0,0,0);
        TEST(finishing && !flow.dropped && currentClip==clips()->rise);
        // A full Lucia exit exceeds 8 s, and slower playback can exceed 12 s.
        portrait.exitAt-=male?750u:1170u;
        clipTime=.993f;frame(0,0,0);
        TEST(finishing && currentClip==clips()->rise && flow.risePhase==clipTime);
        if(i>3){
            portrait.exitAt-=5000;flow.riseAdvancedAt-=5000;
            clipTime=.998f;frame(0,0,0);
            TEST(finishing && flow.risePhase==clipTime && hits[STOP_ANIM_TASK]==stops);
        }
        currentClip=0;frame(0,0,0);
        TEST(!finishing && hits[STOP_ANIM_TASK]==stops && returns==handbacks);
        settle();
        TEST(!finishing && !headOff && !stream.requested && !baseOff && !armOff && !blocked);
    }
    // Interruptions before first movement and after losing a task do not
    // replay a sit or force an unrelated actor out of their current task.
    frame(1,0,0);frame(1,0,0);
    TEST(!active && !currentClip && !finishing && hits[PLAY_ENTITY_SCRIPTED_ANIM]==before+1);
    frame(1,0,0);currentClip=0;frame(0,0,0);flow.missingAt-=2100;frame(0,0,0);
    TEST(!active && !currentClip && !portrait.camera && hits[PLAY_ENTITY_SCRIPTED_ANIM]==before+2);
    heightDelta=0;frame(1,0,0);frame(0,0,0);
    heightDelta=.04f;frame(0,0,0);TEST(portrait.camera);
    focus=false;frame(0,0,0);focus=true;
    TEST(!active && !currentClip && !headOff && !portrait.camera);
    // Without a resolvable bone, no camera before actual phase progress.
    noHeight=true;frame(1,0,0);frame(0,0,0);
    TEST(!portrait.camera && flow.heightBone<0);
    clipTime+=.008f;frame(0,0,0);TEST(portrait.camera);
    frame(1,0,0);noHeight=false;
    TEST(finishing && currentClip==clips()->rise);
    clipTime=0.f;frame(0,0,0);
    portrait.exitAt-=8100;flow.riseAdvancedAt-=8100;frame(0,0,0);
    TEST(finishing && currentClip==clips()->rise);
    portrait.exitAt-=4000;frame(0,0,0);
    TEST(!finishing && !currentClip && !portrait.camera && !headOff);
    // A missing phase alone must not stop a playing task. A sustained loss
    // of the task releases the pose without issuing STOP on an ended rise.
    for(unsigned mode=0;mode<3;mode++){
        heightDelta=0;frame(1,0,0);frame(0,0,0);
        heightDelta=.04f;frame(0,0,0);TEST(portrait.camera);
        frame(1,0,0);TEST(finishing && currentClip==clips()->rise);
        unsigned stops=hits[STOP_ANIM_TASK];
        if(mode==0){
            clipTime=NAN;portrait.exitAt-=8100;frame(0,0,0);
            TEST(finishing && flow.riseSeen && !flow.risePhase && !portrait.camera);
            currentClip=0;frame(0,0,0);TEST(finishing);
            flow.missingAt-=200;frame(0,0,0);
            TEST(!finishing && hits[STOP_ANIM_TASK]==stops);
        }else if(mode==1){
            currentClip=0;portrait.exitAt-=2100;frame(0,0,0);
            TEST(!finishing && !flow.riseSeen && hits[STOP_ANIM_TASK]==stops+1);
        }else{
            frame(0,0,0);TEST(flow.riseSeen);
            focus=false;frame(0,0,0);focus=true;
            TEST(!finishing && !currentClip && hits[STOP_ANIM_TASK]==stops+1);
        }
        TEST(!headOff && !portrait.camera && !stream.requested);
    }
    // If phase readback is unavailable, the time reference starts at
    // measured descent. A long standing preload cannot skip to the loop.
    heightDelta=0;frame(1,0,0);clipTime=0.f;frame(0,0,0);
    flow.playAt-=7000;session.since-=7000;heightDelta=.05f;frame(0,0,0);
    TEST(portrait.camera && currentClip==clips()->sit);
    flow.cameraAt-=5800;frame(0,0,0);TEST(currentClip==clips()->sit);
    flow.cameraAt-=1300;frame(0,0,0);TEST(currentClip==clips()->rest);
    frame(0,0,0);frame(0,0,0);TEST(active==SEATED);frame(0,1,1);
    currentClip=0;frame(0,1,1);TEST(active==SEATED && !boost);
    session.lostAt-=450;frame(0,0,0);TEST(!active && !currentClip && !portrait.camera);settle();
    TEST(hits[TASK_START_SCENARIO_IN_PLACE_HASH]==old && starts==bodies && hits[CLEAR_PED_TASKS]==clears);
    male=false;cfg.fallback=1;
    puts("Entry selection: both actors, modes 0/1/2, full phase zero, 400 ms blend, alternate offsets and blends, late loads and latched branch OK (mock).");
    puts("Camera: fixed seated framing, no breath movement, missing handle, gameplay fallback, no second blend or UI restart OK (mock).");
    puts("Rise: both actors, full non-looping tail, 350 ms blend-out, staggered camera return, missing sample, slow and stalled playback OK (mock).");
    puts("Clips: two actors, delayed load, delayed descent, 96 breaths, F12/WASD, interruptions, no secondary gestures or scenario dispatch OK (mock).");
}
static void seated_effects_test(void){
    settle();cfg.fallback=1;
    TEST(!face.active && !faceMood && !eyePlaying);
    unsigned moods=hits[FACE_MOOD],eyes=hits[PLAY_FACIAL_ANIM];
    vehicle=(Entity){68,9};frame(1,0,0);frame(0,0,0);
    TEST(carActive && !active && !face.active && !faceMood);
    vehicle=(Entity){0};frame(0,0,0);settle();
    frame(1,0,0);frame(1,0,0);settle();
    TEST(hits[FACE_MOOD]==moods && hits[PLAY_FACIAL_ANIM]==eyes);
    faceLoaded=false;missLight=true;seat();
    TEST(faceMood && !eyePlaying && !flow.lightConfirmed);
    unsigned body=starts,views=hits[CREATE_CAMERA_WITH_PARAMS];
    frame(0,1,1);session.breathAt-=1400;
    faceLoaded=true;flow.lightAt-=950;frame(0,1,1);
    TEST(faceMood && eyePlaying && flow.lightRestart);
    face.checkedAt-=150;missLight=false;frame(0,1,1);
    TEST(face.confirmed && flow.lightConfirmed);
    session.breathAt-=30000;frame(0,1,1);
    TEST(flow.progress==1 && faceMood && eyePlaying && boost && face.ownsDict);
    // Model the old unscaled 1.6 s retry, an early end at 3x, and a full
    // real-time clip. Neither simulation ticks nor mouse edges restart it.
    eyePlaying=false;face.checkedAt-=250;face.playedAt-=2000;frame(0,1,1);
    TEST(!eyePlaying && hits[PLAY_FACIAL_ANIM]==eyes+1 && faceMood);
    face.missingAt-=300;face.checkedAt-=250;face.playedAt-=6200;frame(0,1,1);
    TEST(!eyePlaying && face.requests==1);
    frame(0,0,0);session.breathAt-=3000;frame(0,0,0);
    TEST(faceMood && flow.progress==0 && face.requests==1);
    face.checkedAt-=250;face.playedAt-=16000;frame(0,0,0);
    TEST(eyePlaying && face.requests==2 && !face.confirmed);
    TEST(starts==body && hits[CREATE_CAMERA_WITH_PARAMS]==views);
    frame(1,0,0);
    TEST(!eyePlaying && !faceMood && faceFreeFrame==standFrame && faceRequests==faceReleases);
    settle();
    // A profile that never reports facial playback still receives one
    // request, even after minutes of simulated time and many breaths.
    hideFace=true;seat();eyes=hits[PLAY_FACIAL_ANIM];
    for(int i=0;i<45;i++){
        face.checkedAt-=2000;face.playedAt-=2000;
        U32(0xabbef40)+=6000;
        frame(0,i%2,i%2);
        TEST(face.requests==1 && !face.confirmed && hits[PLAY_FACIAL_ANIM]==eyes);
    }
    TEST(!face.realMs[0] && !face.realMs[1] && eyePlaying);
    frame(1,0,0);settle();hideFace=false;
    // An exposed phase may move independently of the body. Check separate
    // samples for normal and accelerated time and a normalized phase wrap.
    seat();uint32_t now=face.checkedAt;
    faceTime=.99f;
    for(int i=0;i<=8;i++){
        seated_face(now+=100);faceTime=fmodf(faceTime+3.f/700.f,1.f);
    }
    TEST(face.realMs[0]==800 && fabs(face.clipMs[0]-800.)<1.);
    frame(0,1,1);TEST(worldBoost);
    faceTime=.2f;now=face.checkedAt;
    for(int i=0;i<=8;i++){
        seated_face(now+=100);faceTime+=9.f/700.f;
    }
    TEST(face.realMs[1]==800 && fabs(face.clipMs[1]-2400.)<1. && face.requests==1);
    TEST(face.realMs[0]==800 && !face.missing);
    seated_face(now+=500);TEST(face.realMs[1]==800);
    faceTime=NAN;seated_face(now+=100);TEST(!face.sampling);faceTime=0;
    frame(1,0,0);settle();
    // A different script may receive the W exit.
    seat();
    vmOwner=9;keys['W']=true;frame(0,0,0);keys['W']=false;
    TEST(!eyePlaying && faceRelease.owner==8);
    vmOwner=8;script_timer();TEST(!faceMood && !faceRelease.owner);settle();
    cfg.fx=false;seat();
    TEST(faceMood && eyePlaying);
    focus=false;frame(0,0,0);focus=true;
    TEST(!faceMood && !eyePlaying && !active);cfg.fx=true;
    // Other scripts' existing facial animation must never be stopped.
    eyePlaying=true;seat();TEST(face.borrowed && !face.played);
    health--;frame(0,0,0);TEST(!active && !faceMood && eyePlaying);eyePlaying=false;
    eyePlaying=true;seat();TEST(face.borrowed && !face.played);
    eyePlaying=false;face.checkedAt-=200;frame(0,0,0);
    TEST(!face.borrowed && face.played && eyePlaying);
    frame(1,0,0);settle();
    TEST(hits[FACE_MOOD]==hits[FACE_CLEAR] && !headOff);
    puts("Expression: no short retrigger, unreadable phase, steady hold, real-time renewal, independent rate samples, delayed assets and owner cleanup OK (mock).");
}
static void camera_owner_test(void){
    settle();cfg.fallback=1;vmOwner=8;
    unsigned snaps=hits[STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP];
    for(int mode=0;mode<4;mode++){
        seat();TEST(portrait.cameraOwner==8);
        unsigned before=returns;
        returnBlocked=true;vmOwner=9;
        camMissing=mode==0;
        keys['W']=true;frame(0,0,0);keys['W']=false;
        camMissing=false;
        TEST(finishing && !active && awaiting_camera_owner() && returns==before);
        if(mode==0){
            // The owner's unscaled callback comes after a different timer
            // has already consumed the exit. No second animation dispatch.
            vmOwner=8;script_unscaled();script_timer();
            TEST(returnFrame==standFrame && portrait.returnCaller==8);
        }else{
            portrait.exitAt-=OWNER_WAIT_MS+10;frame(0,0,0);
            TEST(returns==before+1 && portrait.returnCaller==9);
            portrait.exitAt-=RETRY_MS+1;
            if(mode==1)returnBlend=true;
            vmOwner=8;script_timer();frame(0,0,0);
            if(mode==1)TEST(portrait.sawBlend && portrait.returnCaller==9);
            else TEST(portrait.returnCaller==8);
        }
        unsigned expected=before+(mode>=2?2:1);
        TEST(returns==expected);
        if(mode==3){
            portrait.exitAt-=400;frame(0,0,0);
            TEST(returns==expected && portrait.camera);
        }
        returnBlend=true;frame(0,0,0);TEST(portrait.sawBlend);
        returnBlocked=false;returnBlend=false;
        portrait.exitAt-=RETURN_MS+50;frame(0,0,0);settle();
        TEST(!portrait.camera && !faceRelease.owner && returns==expected);
        TEST(hits[STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP]==snaps);
    }
    unsigned alternative=hits[RETURN_BLEND];
    seat();returnBlocked=true;unsigned before=returns;frame(1,0,0);
    TEST(returns==before+1 && portrait.returnCaller==8);
    portrait.exitAt-=RETRY_MS+1;frame(0,0,0);
    TEST(returns==before+2 && portrait.returnAttempts==2 && hits[RETURN_BLEND]==alternative+1);
    portrait.exitAt-=450;frame(0,0,0);
    TEST(hits[RETURN_BLEND]==alternative+1);
    returnBlocked=false;returnBlend=true;frame(0,0,0);returnBlend=false;settle();
    TEST(returns==before+2 && hits[STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP]==snaps);
    seat();before=returns;vmOwner=9;frame(1,0,0);
    TEST(awaiting_camera_owner());
    camLost=otherShot=true;vmOwner=8;script_timer();portrait.exitAt-=400;frame(0,0,0);
    TEST(returns==before);
    settle();TEST(returns==before && hits[STOP_RENDERING_SCRIPT_CAMS_USING_CATCH_UP]==snaps);
    camLost=otherShot=false;
    seat();before=returns;cancelled=INTERRUPT_STALL;frame(0,0,0);
    TEST(!active && finishing && returns==before+1 && portrait.returning);
    settle();
    seat();before=returns;cancelled=INTERRUPT_STALL;camLost=otherShot=true;
    frame(0,0,0);TEST(!active && !finishing && returns==before);
    camLost=otherShot=false;
    seat();before=returns;cancelled=INTERRUPT_HARD;frame(0,0,0);
    TEST(!active && !finishing && returns==before);
    puts("Camera return: owner dispatch, dedicated native blend after rejection, no restart, safe stall exit and foreign shot/hard abort OK (mock).");
}
static void mixed_callers(bool tap){
    vmOwner=95;frame(tap,0,0);
    if(tap)TEST(pending);
    script_unscaled();script_timer();
    vmOwner=8;script_unscaled();
    TEST(host.matched && host.preferred==8 && !pending);
}
static void script_host_test(void){
    settle();cfg.fallback=CLIP_MODE;
    memset(&host,0,sizeof host);
    vmOwner=8;dictReady=true;male=true;heightDelta=0;pedMode=0;
    // A brief burst from one VM cannot qualify as 60 continuous frames.
    U32(0xabbef44)++;
    unsigned queries=hits[GET_ID_OF_THIS_THREAD];
    for(unsigned i=0;i<200;i++)script_timer();
    TEST(!host.preferred && hits[GET_ID_OF_THIS_THREAD]-queries==HOST_PROBES);
    for(unsigned i=0;i<HOST_STREAK+2;i++){
        vmOwner=100+i;frame(0,0,0);
        vmOwner=8;script_unscaled();
    }
    TEST(host.preferred==8 && !active);
    unsigned shots=hits[CREATE_CAMERA_WITH_PARAMS],renders=hits[RENDER_SCRIPT_CAMS];
    mixed_callers(true);TEST(active==ENTERING && currentClip==clips()->sit);
    mixed_callers(false);heightDelta=.04f;clipTime=.05f;mixed_callers(false);
    TEST(portrait.camera && cameraOwner==8 && portrait.cameraOwner==8);
    flow.playAt-=4400;flow.cameraAt-=4000;session.since-=4500;
    clipTime=.623f;mixed_callers(false);mixed_callers(false);mixed_callers(false);
    TEST(active==SEATED && portrait.lockedAxis && flow.ui && flow.lit);
    TEST(faceOwner==8 && lightOwner==8);
    // Losing the short-lived first caller around 0.56 s after seating must
    // not retire the camera or duplicate the visual effects.
    for(int i=0;i<16;i++)mixed_callers(false);
    retiredOwner=95;vmOwner=8;frame(0,0,0);
    TEST(hits[CREATE_CAMERA_WITH_PARAMS]==shots+1 && hits[RENDER_SCRIPT_CAMS]==renders+1);
    TEST(!portrait.repairs && flow.lit && faceMood && portrait.lockedAxis);
    // If the actual owner dies, restore immediately even if the camera
    // coordinates still show the previous frame.
    retiredOwner=8;camMissing=true;vmOwner=44;frame(0,0,0);
    TEST(!camMissing && cameraOwner==44 && portrait.repairs==1 && !host.preferred);
    TEST(hits[CREATE_CAMERA_WITH_PARAMS]==shots+2 && hits[RENDER_SCRIPT_CAMS]==renders+2);
    TEST(active==SEATED && portrait.lockedAxis);
    // The mock still owns the original facial layer. Clear that layer from
    // the corresponding callback just as in the existing owner handoff test.
    retiredOwner=0;vmOwner=8;host.preferred=8;host.matched=true;
    unsigned previousReturns=returns;
    frame(1,0,0);
    TEST(host.done && !faceRelease.owner && !faceMood && !active && awaiting_camera_owner());
    TEST(returns==previousReturns && currentClip==clips()->rise);
    vmOwner=44;script_unscaled();script_timer();
    TEST(returns==previousReturns+1 && portrait.returnCaller==44 && returnFrame==standFrame);
    vmOwner=8;returnBlend=true;frame(0,0,0);TEST(portrait.sawBlend);
    returnBlend=false;settle();TEST(!faceMood && !active && !portrait.camera);
    memset(&host,0,sizeof host);
    for(unsigned i=0;i<HOST_STREAK+1;i++)frame(0,0,0);
    TEST(host.preferred==8);
    vmOwner=90;frame(1,0,0);TEST(pending && !active);
    U32(0xabbef44)++;script_unscaled();
    TEST(active==ENTERING && !pending && !host.preferred);
    frame(1,0,0);settle();TEST(!active && !headOff);
    memset(&host,0,sizeof host);cfg.fallback=1;male=false;vmOwner=8;heightDelta=0;
    puts("Script host: interleaved timers, bounded reads, shared camera/light/face owner, temporary loss, retirement, sleeping caller and F12 fallback OK (mock).");
}
static void buffered_seat_test(void){
    settle();dictReady=true;cfg.fallback=CLIP_MODE;
    heightDelta=0;walkSpeed=1.5f;keys['W']=true;
    unsigned sits=hits[PLAY_ENTITY_SCRIPTED_ANIM];
    frame(1,0,0);
    TEST(entryWait.armed && !active && !boost && !portrait.camera);
    keys['W']=false;walkSpeed=.8f;frame(0,0,0);
    TEST(entryWait.armed && !active && hits[PLAY_ENTITY_SCRIPTED_ANIM]==sits);
    walkSpeed=.10f;frame(0,0,0);
    TEST(!entryWait.armed && active==ENTERING && hits[PLAY_ENTITY_SCRIPTED_ANIM]==sits+1);
    frame(1,0,0);settle();walkSpeed=0;
    inPlace=true;frame(1,0,0);TEST(entryWait.armed && !active);
    frame(1,0,0);TEST(!entryWait.armed && !active);
    frame(1,0,0);entryWait.since-=ENTRY_BUFFER_MS;inPlace=false;frame(0,0,0);
    TEST(!entryWait.armed && !active);
    inPlace=true;frame(1,0,0);inPlace=false;combat=true;frame(0,0,0);combat=false;
    TEST(!entryWait.armed && !active);
    walkSpeed=.5f;frame(1,0,0);vehicle=(Entity){42,1};walkSpeed=0;frame(0,0,0);vehicle=(Entity){0};
    TEST(!entryWait.armed && !active);
    inPlace=true;frame(1,0,0);inPlace=false;frame(0,0,0);
    TEST(active==ENTERING && !entryWait.armed && hits[PLAY_ENTITY_SCRIPTED_ANIM]==sits+2);
    puts("Input buffer: stop after movement, busy scenario clears, second F12, expiry, combat and car cancellation OK (mock).");
    delayed=true;frame(0,0,0);heightDelta=.04f;frame(0,0,0);
    flow.playAt-=7300;flow.cameraAt-=4400;session.since-=7500;clipTime=.99f;
    frame(0,0,0);frame(0,0,0);frame(0,0,0);
    TEST(active==SEATED && !flow.lit && faceMood && eyePlaying);
    for(int retry=0;retry<4;retry++){
        flow.lightAt-=7200;frame(0,0,0);
        TEST(flow.lightRetry && !flow.lit && faceMood && eyePlaying);
    }
    delayed=false;frame(0,0,0);TEST(flow.lightConfirmed);
    lightPlaying=false;flow.lightAt-=1200;flow.lightCheckedAt-=300;frame(0,0,0);
    TEST(!flow.lightConfirmed && !flow.lit && faceMood && eyePlaying);
    frame(0,0,0);TEST(flow.lightConfirmed && hits[PLAY_ENTITY_SCRIPTED_ANIM]==sits+3);
    puts("Native light: independent recovery beyond 3 failures, late scene and cleanup OK (mock).");
    unsigned views=hits[CREATE_CAMERA_WITH_PARAMS],changes=rateChanges;
    // Hold off shared acceleration until a successful speed readback.
    clipTime=.998f;frame(0,1,1);TEST(fast() && !worldBoost && loopRate==1.f/cfg.world);
    Timer normal={0};simulation(&normal,.033f,1.f,true);TEST(normal.ms==33);
    approve_actor_rate();
    Timer world={0};simulation(&world,.033f,1.f,true);TEST(fabsf(world.ms+world.fraction-99.f)<.001f);
    actor_step(50,150,50.f);TEST(clipTime<.02f && rateChanges==changes+1 && worldBoost);
    frame(0,1,0);TEST(!worldBoost && !boost && loopRate==1.f);
    Timer slow={0};simulation(&slow,.033f,1.f,true);TEST(fabsf(slow.ms+slow.fraction-33.f)<.001f);
    for(unsigned j=0;j<2;j++){
        frame(0,1,1);approve_actor_rate();
        for(int i=0;i<1000;i++){
            actor_step(33,99,33.f);
            TEST(worldBoost && loopRate==1.f/3.f && face.requests==1);
        }
        TEST(fabs(flow.pace.totalMs/33000.-1.)<.002 && flow.pace.windows>75);
        frame(0,0,0);TEST(!worldBoost && loopRate==1.f);
    }
    TEST(cfg.world==3);cfg.world=10;
    // Replay each 0.9.5 hold with synthetic frame samples consistent with
    // the actual logged durations and endpoint phases, including wrap.
    const unsigned realMs[]={14499,6993},simMs[]={144296,69619};
    const float from[]={.3768f,.7382f},to[]={.0994f,.0518f};
    for(unsigned h=0;h<2;h++){
        frame(0,1,1);approve_actor_rate();clipTime=from[h];flow.pace.lastPhase=clipTime;
        unsigned elapsed=0,simulated=0;
        while(elapsed<realMs[h]){
            unsigned dt=min(31+elapsed%9,realMs[h]-elapsed);
            elapsed+=dt;
            unsigned simNext=(unsigned)((uint64_t)elapsed*simMs[h]/realMs[h]);
            actor_step(dt,simNext-simulated,(simNext-simulated)/10.f);
            simulated=simNext;TEST(worldBoost && flow.pace.verified);
        }
        TEST(fabsf(clipTime-to[h])<.002f && flow.pace.windows>=16);
        TEST(fabs(flow.pace.totalMs/realMs[h]-1.)<.01 && flow.pace.peak<1.03f);
        frame(0,0,0);TEST(!worldBoost && loopRate==1.f);
    }
    cfg.world=3;
    // Failure to slow down must never let an unverified hold boost the world.
    frame(0,1,1);
    for(int i=0;i<8;i++){actor_step(65,65,65.f);TEST(!worldBoost);}
    TEST(boost && flow.rejectedRate && loopRate==1.f);
    frame(0,0,0);frame(0,1,1);approve_actor_rate();
    for(int i=0;i<110;i++)actor_step(33,99,33.f);
    TEST(worldBoost && flow.pace.windows>=8);
    actor_step(33,99,99.f);TEST(!worldBoost && flow.rejectedRate && loopRate==1.f);
    frame(0,0,0);frame(0,1,1);approve_actor_rate();
    for(int i=0;i<10;i++)actor_step(40,120,50.f);
    TEST(!worldBoost && flow.rejectedRate && loopRate==1.f);
    frame(0,0,0);frame(0,1,1);approve_actor_rate();
    clipTime=NAN;frame(0,1,1);TEST(!worldBoost && flow.rejectedRate && loopRate==1.f);
    frame(0,0,0);frame(0,1,1);approve_actor_rate();
    puts("Actor pace: preflight, two long holds, legacy 10x replay, late 3x spike, gradual 1.25x drift, invalid phase and recovery OK (mock).");
    TEST(hits[CREATE_CAMERA_WITH_PARAMS]==views && currentClip==clips()->rest);
    frame(1,1,1);TEST(!worldBoost && !boost && !flow.scaled && currentClip==clips()->rise);
    settle();TEST(!faceMood && !eyePlaying && !lightPlaying && !flow.light.value);
    heightDelta=0;cfg.fallback=1;
    puts("Seated world: shared 3x step, 1x release, phase wrap, rate mismatch handling, uninterrupted pose and normal exit OK (mock).");
}
static void timing_test(void) {
    TEST(fabsf(world_step(1.f/30,3)-.1f)<.00001f);
    TEST(fabsf(world_step(1.f/60,3)-.05f)<.00001f);
    TEST(world_step(1.f/15,10)==.4f);
    TEST(fabsf(world_step(1.f/30,10)-1.f/3)<.00001f);

    char t[9];TEST(clock_text(t,23,59,59)&&!strcmp(t,"23:59:59"));
    TEST(clock_text(t,0,0,0)&&!strcmp(t,"00:00:00"));TEST(!clock_text(t,24,0,0));

    seat();frame(0,1,1);TEST(fast());
    for(int hz=25;hz<=120;hz+=5){
        Timer world={0};
        for(int j=0;j<hz*10;j++) {
            heartbeat=GetTickCount();
            simulation(&world,1.f/hz,1.f,true);
            TEST(world.frames==(uint32_t)j+1 && world.delta<=.4f);
        }
        TEST(world.ms>=29998 && world.ms<=30002);
        keys[2]=false;
        simulation(&world,1.f/hz,1.f,true);
        TEST(fabsf(world.delta-1.f/hz)<.00001f);
        keys[2]=true;
        simulation(&world,1.f/hz,.5f,true);
        TEST(fabsf(world.delta-.5f/hz)<.00001f);
    }
    puts("Mock world timer: 3x requested at 25-120 Hz, 1x on release, existing slow motion unchanged.");
    TEST(stamp(2028,2,1,0,0,0)-stamp(2028,1,28,0,0,0)==172800);
    TEST(stamp(2027,0,1,0,0,0)-stamp(2026,11,31,23,59,59)==1);
    TEST(stamp(2027,2,1,0,0,0)-stamp(2027,1,28,0,0,0)==86400);
    U32(0x7f028e4)=5000;
    U32(0xab49e78)=bits(1.f);U32(0x7f028e0)=bits(.7f);
    TEST(minute_ms()==7142);
    for(unsigned hz=15;hz<=120;hz*=2){
        unsigned real=UINT32_MAX-10,sim=UINT32_MAX-17,anchor=sim-3571,minutes=0;
        U32(0xabbef44)+=2;U32(0xa943768)=real;U32(0xabbef40)=sim;
        U32(0x7f028ec)=anchor;U32(0x7f028f0)=3571;
        calendar();
        for(unsigned f=1;f<=hz*60;f++){
            uint32_t dt=f*1000/hz-(f-1)*1000/hz;
            real+=dt;sim+=f&1?(dt>40?400:dt*10):dt*2;
            U32(0xabbef44)++;U32(0xa943768)=real;U32(0xabbef40)=sim;
            U32(0x7f028e0)=bits((f/hz)%2?1.f:.7f);
            uint32_t period=minute_ms();
            heartbeat=GetTickCount();TEST(calendar()==sim);anchor=U32(0x7f028ec);
            calendar();TEST(anchor==U32(0x7f028ec));
            while(sim-anchor>=period){minutes++;anchor+=period;}
            U32(0x7f028ec)=anchor;U32(0x7f028f0)=sim-anchor;
            if(f%hz==0){
                TEST(minutes==48*f/hz && sim-anchor==period/2);
                if(f==30*hz)TEST(minutes==1440 && (23*60+50+minutes)%1440==1430);
                if(f==15*hz)TEST(minutes==720);
            }
        }
        TEST(MeditationClockRecent() && minutes==2880);
        for(int i=0;i<5;i++){
            keys[2]=i!=0;BYTE_AT(0xabbe2e0)=i==1;BYTE_AT(0x7f028ea)=i==2;
            heartbeat=GetTickCount();U32(0xabbef44)++;U32(0xa943768)+=i==3?600:16;U32(0xabbef40)+=16;
            if(i==4)anchor=U32(0x7f028ec)=U32(0xabbef40);
            calendar();TEST(U32(0x7f028ec)==anchor);
            U32(0x7f028f0)=U32(0xabbef40)-anchor;
        }
    }
    frame(1,0,0);
    puts("Calendar model: 15/30/60/120 Hz, 1s=48min, 15s=12h, 30s=24h, 60s=48h, variable minute rate, rollover, duplicate calls, release and stalls OK.");
}
static void display_test(void) {
    POINT q=clock_anchor(2560,1440);TEST(q.x==43 && q.y==38);
    q=clock_anchor(1920,1080);TEST(q.x==32 && q.y==29);
    q=clock_anchor(3840,2160);TEST(q.x==65 && q.y==57);
    q=clock_anchor(3440,1440);TEST(q.x==58 && q.y==38);
    HDC dc=CreateCompatibleDC(NULL);TEST(dc);
    for(int h=24;h<=72;h+=2){
        int width=h*5,height=h*3/2;
        BITMAPINFO b={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=width,.biHeight=-height,
            .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        void *px=NULL;
        HBITMAP bm=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&px,NULL,0);TEST(bm&&px);
        HGDIOBJ old=SelectObject(dc,bm);
        TEST(compose(dc,width,height,h,"23:59:59",px));
        unsigned white=0,shadow=0,transparent=0;
        for(int i=0;i<width*height;i++){
            uint32_t v=((uint32_t*)px)[i];
            white+=v==0xffffffffu;shadow+=v==0xe0000000u;transparent+=v==0;
        }
        TEST(white>50 && shadow>50 && transparent>50);
        POINT origin=clock_origin(px,width,height);
        TEST(origin.x>0 && origin.x<width && origin.y>0 && origin.y<height);
        bool left=false,top=false;
        for(int i=0;i<width*height;i++)if(((uint32_t*)px)[i]>>24){
            if(i%width==origin.x)left=true;
            if(i/width==origin.y)top=true;
            if(i%width<origin.x || i/width<origin.y)TEST(false);
        }
        TEST(left && top);
        SelectObject(dc,old);DeleteObject(bm);
    }
    DeleteDC(dc);puts("HUD: minimap margins, visible bounds, offscreen GDI alpha, outline and white text verified across 25 sizes.");
}
static void rest_test(void){
    RestClock c={0};
    int64_t start=stamp(2028,1,29,22,0,0);
    TEST(stamp(2028,2,1,2,0,0)-start==14400);
    for(int i=0;i<144;i++)TEST(!rest_elapsed(&c,true,start+i*100,i*40));
    TEST(!rest_elapsed(&c,true,start+14399,5760));
    TEST(rest_elapsed(&c,true,start+14400,5761));
    TEST(!rest_elapsed(&c,true,start+14500,5801));
    c=(RestClock){0};rest_elapsed(&c,true,start,0);
    TEST(!rest_elapsed(&c,true,start+14400,15) && c.seconds==0);
    TEST(!rest_elapsed(&c,true,start+14390,25) && c.seconds==0);
    TEST(!rest_elapsed(&c,false,-1,30) && !c.tracking);
    Session off={0};
    for(int mode=0;mode<2;mode++){
        male=mode==0;
        uint32_t role=male?0x072b3ff4u:0xd058819fu;
        Session seated={.phase=SEATED,.ped=me,.health=100};
        Input x={.allowed=true,.ped=me,.health=100,.now=100};
        rest_dispatch(&off,&seated,x,start);
        for(int i=1;i<72;i++){x.now+=40;rest_dispatch(&seated,&seated,x,start+100*i);}
        rest_dispatch(&seated,&off,x,start+7100);
        TEST(!restRole && !restClock.seconds);
        rest_dispatch(&off,&seated,x,start);
        for(int i=1;i<=144;i++){
            x.now+=40;rest_dispatch(&seated,i==144?&off:&seated,x,start+i*100);
            if(i<144)TEST(!restRole);
        }
        TEST((uint32_t)restRole==role);
        uint64_t frame[180]={0},*locals=frame+8,obj[20]={0},stats[16]={0},list[4]={0},rows[10]={0};
        int32_t now=1700000000,prior=now-190000;
        locals[0]=5;
        for(int i=0;i<7;i++)locals[41+i]=locals[48+i]=i==6?now:i+1;
        locals[123]=(uintptr_t)obj;locals[124]=(uintptr_t)&locals[54];
        obj[1]=(uint64_t)role<<32;obj[2]=(uint64_t)(male?0x25350e5cu:0xb3634b85u)<<32;
        obj[10]=(uintptr_t)stats;obj[12]=now-5;obj[15]=((uint64_t)(now-110000)<<32)|prior;
        obj[16]=0x101;
        stats[1]=role;stats[14]=(uintptr_t)list;list[1]=(uintptr_t)rows;list[2]=3;
        rows[2]=(3ull<<32)|99;rows[3]=(8ull<<32)|prior;rows[4]=(9ull<<32)|(now-110000);
        uint64_t saved[10];memcpy(saved,rows,sizeof saved);
        uintptr_t out=(uintptr_t)&locals[54];
        rest_condition(out,1,2,3,4,5,7,role);TEST(restRole);
        rest_condition(out,1,2,3,4,5,6,role^1);TEST(restRole);
        list[2]=80;rest_condition(out,1,2,3,4,5,6,role);TEST(restRole);
        list[2]=3;rows[4]++;rest_condition(out,1,2,3,4,5,6,role);TEST(restRole);
        rows[4]--;TEST(!memcmp(saved,rows,sizeof saved));
        // Old expression stack, formal parameter without an output alias,
        // and notification-enabled condition frame. No VM pointer is retained.
        for(int path=0;path<4;path++){
            restRole=(LONG)role;restApplied=0;restStage=0;restPaths=0;
            rows[3]=(8ull<<32)|prior;saved[3]=rows[3];
            obj[15]=((uint64_t)(now-110000)<<32)|prior;obj[16]=0x101;
            obj[12]=path<2?now-5:now;
            if(path==1){
                locals[123]=locals[124]=0;locals[-5]=(uintptr_t)obj;
            }
            if(path>=2){
                locals[-5]=0;
                uint64_t *args=locals+(path==2?123:127);
                uint64_t *sample=args+3+(path==2?4:0)+20;
                args[0]=(uintptr_t)obj;args[1]=1;args[2]=5;
                if(path==3){
                    args[0]=(uintptr_t)(obj+1);obj[10]=(uintptr_t)(stats+1);
                    stats[14]=(uintptr_t)(list+1);
                }
                memcpy(sample-6,locals+48,7*sizeof(uint64_t));
                out=(uintptr_t)sample;
                args[1]=0;rest_condition(out,1,2,3,4,5,6,role);args[1]=1;
                TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
                locals[47]--;rest_condition(out,1,2,3,4,5,6,role);locals[47]++;
                TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
                args[2]++;rest_condition(out,1,2,3,4,5,6,role);args[2]--;
                TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
            }
            obj[13]=1ull<<16;rest_condition(out,1,2,3,4,5,6,role);obj[13]=0;
            TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
            obj[2]^=1ull<<32;rest_condition(out,1,2,3,4,5,6,role);obj[2]^=1ull<<32;
            TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
            stats[1]^=1;rest_condition(out,1,2,3,4,5,6,role);stats[1]^=1;
            TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
            obj[12]++;rest_condition(out,1,2,3,4,5,6,role);obj[12]--;
            TEST(!restApplied && !memcmp(saved,rows,sizeof saved));
            rest_condition(out,1,2,3,4,5,6,role);
            saved[3]=(8ull<<32)|now;
            TEST(restRole && restApplied==now && restStage==7 && !memcmp(saved,rows,sizeof saved) && obj[16]==0x101);
            TEST(restPaths==(path<2?1:2));
            TEST(now-(int32_t)rows[3]<172800 && now-(int32_t)rows[4]>=100800);
            // Model the game's reload and comparison separately from the write.
            obj[15]=((uint64_t)(now-110000)<<32)|now;
            rest_condition(out,1,2,3,4,5,6,role);
            TEST(restRole && !memcmp(saved,rows,sizeof saved));
            obj[16]=0x100;
            rest_condition(out,1,2,3,4,5,6,role);
            TEST(!restRole && !memcmp(saved,rows,sizeof saved));
        }
        restApplied=0;
        restRole=(LONG)role;restTime=(LONG)x.now;restPed=me;
        rest_check(x.now+REST_TIMEOUT-1);TEST(restRole);
        rest_check(x.now+REST_TIMEOUT);TEST(!restRole);
        restRole=(LONG)role;loading=true;rest_check(x.now);loading=false;TEST(!restRole);
        restRole=(LONG)role;male=!male;rest_check(x.now);male=!male;TEST(!restRole);
        restRole=(LONG)role;restPed.a++;rest_check(x.now);restPed=me;TEST(!restRole);
        TEST(!memcmp(saved,rows,sizeof saved));
        restRole=(LONG)role;x.ped.a++;rest_dispatch(&off,&off,x,start);
        TEST(!restRole);
    }
    puts("Rest: seated, both characters, midnight, 3:59:59 vs 4:00:00, exit, discontinuity, timer 8 only, hunger preserved, invalid records, missing alias, notify gate, initialization, readback, timeout, loading and owner change OK (mock).");
}
#include "test_sleep.h"
int wmain(int argc,wchar_t **argv) {
    TEST(argc==4);TEST(configure());TEST(cfg.key==123&&cfg.world==3&&cfg.daySeconds==30);
    image_test(argv[3]);flow_test();entry_test();sync_test();isolated_test();seated_effects_test();camera_owner_test();script_host_test();buffered_seat_test();timing_test();display_test();rest_test();sleep_test();printf("PASS: %u checks\n",checks);return 0;
}

