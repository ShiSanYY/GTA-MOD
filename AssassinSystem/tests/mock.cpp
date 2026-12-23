#define VH __declspec(dllexport)
#include "../src/actors.hpp"
#include "../src/phone.hpp"
#include "../src/storage.hpp"
#include <stdlib.h>
namespace assassin {
static void (*entry)(),(*unload)();
static void* mainFiber;
static L which,args[18],result[2];
static int argc;
static U bits,tick,npc,created,chases,combats,deleted,pistols,loaded,watchCount;
static Watcher watch[8];
static L watchId[8];
static bool routed,tailSeen,held,ready,overflowed;
static bool catalogReady,stockReady;
static U probeFault,queries;
static bool contracts;
static U killedPed,highlights,scenarios,down,ability;
static Entity source;
static Entity wheel,seat;
static bool badVersion,mission,visible,covered,notPlaying;
static bool switching,cinematic;
static U combatReports,shotReports,loadouts,equipChecks,readyAt,selections,registered,aiSamples;
static bool firing,missingDiagnostic,noRoad,missSeat,skipFallback;
static U stance[1024],lossPolicy[1024],readbacks;
static bool traits[1024][117],written[1024][117];
static U taskState[256],profile[1024],wideRegions,damageReports,roadChecks,footChecks;
static bool downed,staleCombat,damaging,lateRoad,loadedArea;
static bool holstered,noK17,selectedK17,collisionFlag[1024],marked[1024],kept[1024];
static U flowCalls;
static bool delayFlow,loggedSlow;
static unsigned char* testImage;
static bool walking,flagRejected,flipOnWait,trialStatus,misplaced;
static U collisionRequests,groundedLookups,vehicles;
static bool missingMesh,badSlope,occupied,denyFirst;
static Entity player{1,100};
static Point positions[1024];
static L model[1024];
static bool live[1024],lit[1024];
static U fail;
static void checkAt(bool ok,int line){if(!ok){++fail;fprintf(stderr,"mock failure at line %d, tick %u\n",line,tick);}}
#define check(ok) checkAt((ok),__LINE__)
template<class T> T value(int i=0){T t{};memcpy(&t,&args[i],sizeof t);return t;}
template<class T> void output(T t){memcpy(result,&t,sizeof t);}
extern "C" {
VH void scriptRegister(HMODULE,void(*f)()){entry=f;bits|=1;}
VH void unloadHandlerRegister(HMODULE,void(*f)()){unload=f;bits|=2;}
VH void scriptUnregister(HMODULE){bits|=4;entry=nullptr;}
VH U getGameVersion(){return badVersion?0:1794606036;}
VH void* getGameImage(size_t* size){if(size)*size=testImage?MissionFlag::imageSize:0;return testImage;}
VH U getHookVersion(){return 0xD00;}
VH int getHookFeature(const char*){return 1;}
VH bool gameStoryKnown(){return true;}
VH BOOL gameInView(){return !covered;}
VH BOOL getFlowState(Flow* f){
    ++flowCalls;
    if(delayFlow)Sleep(55);
    *f={1,!mission,0,1};return TRUE;
}
VH void scriptWait(DWORD ms){
    if(GetCurrentFiber()==mainFiber){check(ms==50);return;}
    if(ms==50 && flipOnWait){testImage[MissionFlag::flag]=1;mission=true;}
    SwitchToFiber(mainFiber);
}
VH BOOL nativeWatch(L id,Watcher w){if(watchCount>=8)return 0;watchId[watchCount]=id;watch[watchCount++]=w;return 1;}
VH BOOL nativeExists(L id){return !(missingDiagnostic && id==IS_ENTITY_FROZEN.id);}
VH void logLine(const char* s){
    if(strstr(s,"0.2.2"))++loaded;
    if(strstr(s,"trial damage actor=")){check(strstr(s,"actor=2 victim=player"));++damageReports;}
    if(strstr(s,"trial profile actor=")){
        check(strstr(s,"movement=2 fight=1 alwaysFlee=0 overwhelmed=0 noFlee=1 pursue=1"));
        check(strstr(s,"aware=1 sees=0"));++readbacks;
    }
    if(strstr(s,"trial ai actor="))++aiSamples;
    if(strstr(s,"mission flag invalid") || strstr(s,"incompatible encounter trial"))flagRejected=true;
    if(strstr(s,"trial poll="))trialStatus=true;
    if(strstr(s,"trial combat actor=1"))++combatReports;
    if(strstr(s,"trial shot actor=1 suppressed="))++shotReports;
    if(strstr(s,"getFlowState took"))loggedSlow=true;
    if(strstr(s,"phone catalog resolved thread=1 members=3 messages=14 coords=14 labels=14 strings=23."))catalogReady=true;
    if(strstr(s,"stock card thread=1 members=3 definition=1 coords=1 labels=1 text=1."))stockReady=true;
    if(strstr(s,"trace lost=90 "))overflowed=true;
    if(strstr(s,"M4B880E9B L4B880E9B[1]"))tailSeen=true;
    if(strstr(s,"roam gate=mission"))held=true;
    if(held && strstr(s,"roam gate=trial-clear"))ready=true;
    if(strstr(s,"down, credit for Jason"))++down;
    if(strstr(s,"waypoint request (490.500,-235.250,7.000) flags=0"))routed=true;
}
VH void nativeInit(L id){which=id;argc=0;}
VH void nativePush64(L x){if(argc<18)args[argc++]=x;else ++fail;}
VH L* nativeCall(){
    result[0]=result[1]=0;
    const U p=U(args[0]);
    switch(which){
#define N(name,id,in,out) case id: check(argc==in);break;
#include "../src/natives.inc"
#include "../src/hunt_debug.inc"
#undef N
        default:++fail;
    }
    switch(which){
        case GET_TEXT_MESSAGE_SLOT_COUNT.id:output(phone::slots);break;
        case IS_PLAYER_SWITCH_IN_PROGRESS.id:output(U(switching));break;
        case IS_CINEMATIC_CAM_RENDERING.id:output(U(cinematic));break;
        case IS_PED_ON_FOOT.id:output(1);break;
        case GET_PED_DESIRED_MOVE_BLEND_RATIO.id:output(.8f);break;
        case IS_PED_SHOOTING.id:output(U(firing && wheel.lo==p));break;
        case IS_PED_IN_COMBAT.id:output(U(staleCombat || (firing && wheel.lo==p)));break;
        case IS_PED_RAGDOLL.id:output(U(downed));break;
        case HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY.id:
            check(value<Entity>()==player && args[4]==1 && args[5]==1 && !missingDiagnostic);
            output(U(damaging && value<Entity>(2)!=wheel));break;
        case SET_PED_COMBAT_STYLE.id:
            check(kept[p] && !marked[p] && args[2]==0x24D06846 && args[3]==2 && value<float>(4)==-1.f);
            profile[p]=1;break;
        case SET_PED_COMBAT_RANGE.id:check(!args[2]);profile[p]|=2;break;
        case SET_PED_COMBAT_MOVEMENT.id:check(args[2]==2 && !marked[p]);stance[p]=U(args[2]);break;
        case SET_PED_TARGET_LOSS_RESPONSE.id:check(args[2]==1 && !marked[p]);lossPolicy[p]=U(args[2]);break;
        case GET_PED_COMBAT_MOVEMENT.id:output(stance[p]);break;
        case GET_PED_COMBAT_ATTRIBUTE.id:check(args[2]<=116);output(U(traits[p][args[2]]));break;
        case ARE_PED_AWARE_OF_ENTITY.id:case CAN_PED_IN_COMBAT_SEE_TARGET.id:
            check(value<Entity>(2)==player && marked[p] && !missingDiagnostic);
            output(U(which==ARE_PED_AWARE_OF_ENTITY.id));break;
        case SET_PED_COMBAT_ATTRIBUTES.id:{
            const U k=U(args[2]);
            if(k>116 || p>=1024){++fail;break;}
            check(!written[p][k] && !marked[p] && profile[p]);
            written[p][k]=true;traits[p][k]=args[3]!=0;
            if(k==16 || k==17 || k==28){
                check(args[3]==1);profile[p]|=k==16?4:k==17?8:16;
            }
            break;
        }
        case SET_COMBAT_FLOAT.id:{
            U key=U(args[2]);
            check(key==11 || key==40 || key==61 || key==62);
            check(value<float>(3)==(key==61?3.f:key==62?1.f:12.f));
            profile[p]|=key==11?32:key==40?64:key==61?128:256;break;
        }
        case SET_BLOCKING_OF_NON_TEMPORARY_EVENTS.id:check(args[2]==1);profile[p]|=512;break;
        case SET_PED_KEEP_TASK.id:check(p>1 && p<1024 && live[p]);kept[p]=args[2]!=0;break;
        case REGISTER_TARGET.id:
            check(p>1 && p<1024 && kept[p] && live[p] && !mission && value<Entity>(2)==player && args[4]==1);
            check(model[p]==models[2][0] || model[p]==models[2][1]);
            if(!marked[p]){
                check(stance[p]==2 && lossPolicy[p]==1);
                for(U k=0;k<=116;++k){
                    const bool car=wheel.lo==p && (k==115 || k==116 || k==61 || k==65);
                    const bool base=k==16 || k==17 || k==28 || k==7 || k==8 || k==15 || k==43;
                    check(written[p][k]==(base || car));
                    if(written[p][k])check(traits[p][k]==(k!=8 && k!=15 && k!=65));
                }
            }
            check(profile[p]==1023);marked[p]=true;++registered;break;
        case GIVE_WEAPON_COLLECTION_TO_PED.id:
            check(p>1 && p<1024 && live[p] && args[2]==0xC9EF4BC7 && args[3]==0x066532DD);
            ++loadouts;selectedK17=!holstered && !noK17;break;
        case GET_CURRENT_PED_WEAPON.id:
            check(args[3]==0 && args[4]==0);
            *value<U*>(2)=selectedK17?0x5875B5DCu:0xEBA4BBDEu;output(1);break;
        case HAS_PED_GOT_WEAPON.id:
            check(args[2]==0x5875B5DCu && U(args[3])==~0u && !args[4]);output(U(!noK17));break;
        case SET_CURRENT_PED_WEAPON.id:
            check(!noK17 && !selectedK17 && args[2]==0x5875B5DCu && args[3]==1 && !args[4] && !args[5] && !args[6] && args[7]==4);
            ++selections;selectedK17=true;break;
        case IS_PED_CURRENT_WEAPON_SILENCED.id:
            check(selectedK17);output(U(++equipChecks>=readyAt));break;
        case GET_GAME_TIMER.id:output(tick*250u);break;
        case GET_NAVMESH_ROUTE_RESULT.id:output(3u);break;
        case GET_SCRIPT_TASK_STATUS.id:
            check(!args[3] && (args[2]==21 || args[2]==203));
            output(taskState[args[2]]);break;
        case SET_ENTITY_LOAD_COLLISION_FLAG.id:
            check(p>1 && p<1024 && live[p]);collisionFlag[p]=args[2]!=0;break;
        case HAS_COLLISION_LOADED_AROUND_ENTITY.id:output(U(collisionFlag[p]));break;
        case IS_NAVMESH_LOADED_IN_AREA.id:output(U(loadedArea));break;
        case ADD_NAVMESH_REQUIRED_REGION.id:
            if(value<float>(2)==150.f){check(!loadedArea);++wideRegions;}
            else check(value<float>(2)==10.f);
            break;
        case GET_TEXT_MESSAGE_DATA_VERSION.id:output(phone::version);break;
        case THREAD_LOOKUP.id:
            ++queries;check(p==phone::group || p==0xD5DC2E21u);
            if(probeFault!=1){*value<L*>(1)=1;output(L(17));}break;
        case MEMBER_LOOKUP.id:
            check(p==phone::group || p==0xD5DC2E21u);output(phone::Span{1,probeFault==2?2u:3u,0});break;
        case GET_TEXT_MESSAGE_DATA.id:
            if(probeFault!=3 || p!=0xC708143Eu){*value<L*>(1)=1;output(L(12));}break;
        case MESSAGE_COORDS.id:output(phone::Span{probeFault==4?0u:1u,1,0});break;
        case MESSAGE_LABELS.id:output(phone::Span{1,probeFault==5?2u:1u,0});break;
        case DOES_TEXT_LABEL_EXIST.id:output(U(probeFault!=6 || p!=phone::displayName));break;
        case PLAYER_PED_ID.id:output(player);break;
        case IS_PED_WALKING.id:output(U(walking));break;
        case IS_SPECIAL_ABILITY_ACTIVE.id: output(U((ability&(1u<<args[2]))!=0));break;
        case IS_SWITCH_PARTNER_ACTIVE.id:output(1);break;
        case GET_PARTNER_PED.id:output(Entity{999,0});break;
        case GET_PARTNER_PLAYER_CHARACTER_HASH.id:output(lucia);break;
        case IS_ENTITY_DEAD.id:output(U(p==killedPed));break;
        case GET_PED_SOURCE_OF_DEATH.id:output(source);break;
        case IS_ENTITY_A_VEHICLE.id:output(U(p==998));break;
        case GET_DRIVER_OF_VEHICLE.id:output(p==998?player:wheel);break;
        case GET_VEHICLE_PED_IS_USING.id:if(wheel==value<Entity>())output(seat);break;
        case SET_PED_INTO_VEHICLE.id:if(!missSeat){wheel=value<Entity>();seat=value<Entity>(2);positions[p]=positions[seat.lo];}break;
        case SET_HIGHLIGHT_FOR_ENTITY.id:
            check(contracts && p>1 && p<1024 && lit[p]!=bool(args[2]));
            if(p<1024)lit[p]=bool(args[2]);
            ++highlights;break;
        case GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD.id:
            if(missingMesh){
                value<Point*>(2)->x=value<Point>().z-4;
                value<Point*>(3)->z=badSlope?.25f:1.f;
            }
            output(1);break;
        case TASK_USE_NEAREST_SCENARIO_TO_COORD.id:++scenarios;break;
        case GET_PLAYER_INDEX.id:output(7);break;
        case GET_PLAYER_CHARACTER_HASH.id:check(p==7);output(jason);break;
        case IS_PLAYER_PLAYING.id:check(p==7);output(U(!notPlaying));break;
        case GET_SECONDS_SINCE_BASE_YEAR.id:output(1000000u+tick*30);break;
        case GET_ENTITY_COORDS.id:check(p<1024);if(p<1024)output(positions[p]);break;
        case GET_ENTITY_MODEL.id:if(p<1024)output(model[p]);break;
        case DOES_ENTITY_EXIST.id:output(U(p<1024&&live[p]));break;
        case GET_SAFE_COORD_FOR_PED.id:
            if(args[2] && args[4])++groundedLookups;
            if(!missingMesh){*value<Point*>(3)=value<Point>();output(1);}break;
        case REQUEST_COLLISION_AT_COORD.id:++collisionRequests;break;
        case IS_POSITION_OCCUPIED.id:
            if(value<float>(2)==1.f)check(args[3]==0 && args[4]==1 && args[5]==1 && args[6]==0 && args[7]==0);
            if(lateRoad && (value<float>(2)==4.f?++roadChecks<=13:++footChecks<=12)){output(1);break;}
            output(U(occupied));break;
        case GET_CLOSEST_VEHICLE_NODE_WITH_HEADING.id:*value<Point*>(2)=value<Point>();output(U(!noRoad));break;
        case IS_MODEL_A_PED.id:output(U(!denyFirst || args[0]!=models[2][0]));break;
        case IS_SCREEN_FADED_IN.id:case IS_GAMEPLAY_CAM_RENDERING.id:
        case IS_MODEL_A_VEHICLE.id:case IS_VEHICLE_SEAT_FREE.id:
        case IS_VEHICLE_DRIVEABLE.id:output(1);break;
        case IS_SPHERE_VISIBLE.id:output(U(visible));break;
        case TASK_COMBAT_PED.id:
            check(p>1 && marked[p] && value<Entity>(2)==player && !mission && kept[p]);
            check(args[4]==128 && !args[5] && U(args[6])==~0u && args[7]==0xC470AF78u);
            ++combats;break;
        case TASK_VEHICLE_CHASE.id:
            check(wheel==value<Entity>() && value<Entity>(2)==player && args[4]==14459 && marked[p] && kept[p]);
            ++chases;break;
        case DELETE_ENTITY.id:case SET_ENTITY_AS_NO_LONGER_NEEDED.id:{
            Entity* e=value<Entity*>();check(e->lo>1&&e->lo<1024);
            if(e->lo<1024){check(!collisionFlag[e->lo]);live[e->lo]=false;}
            ++deleted;*e={};break;
        }
        default:break;
    }
    return result;
}
VH BOOL spawnPed(L key,Point pt,float,Entity* e){
    check(!visible && !mission && (contracts || offscreen(positions[1],pt,visible,false)));
    if(npc>=1023)return 0;
    ++created;live[++npc]=true;model[npc]=key;positions[npc]=misplaced?positions[1]:pt;*e={npc,1};return TRUE;
}
VH BOOL spawnVehicle(L key,Point pt,float h,Entity* e){++vehicles;return spawnPed(key,pt,h,e);}
VH BOOL giveWeapon(Entity e,U k){check(e.lo>1 && k==Hunter::k17);++pistols;if(skipFallback)return FALSE;noK17=false;return TRUE;}
}
static VOID WINAPI fiber(void*){entry();}
static void testContacts(){
    contracts=true;
    State s{{177},{},{}};
    Contract& c=s.job;
    Random places{555};
    Contact contact{};
    Frame f=sample();
    check(c.offer(f.now,s.rng));
    f.at=positions[1]=sites[c.site].pos;
    positions[1].x+=70;f.at=positions[1];
    contact.tick(s,0,f,1,places);
    check(!contact.body.e);
    check(c.confirmMessage(c.serial));
    contact.tick(s,0,f,1,places);
    check(contact.body.present() && scenarios==1);
    f.focus=2;contact.tick(s,0,f,1,places);check(!highlights);
    f.focus=1;contact.tick(s,0,f,1,places);contact.tick(s,0,f,1,places);
    check(highlights==1);
    f.focus=0;contact.tick(s,0,f,1,places);check(highlights==2);
    live[contact.body.e.lo]=false;
    contact.tick(s,0,f,1,places);
    check(scenarios==2 && c.target[0].result==Result::alive);
    source={999,0};check(responsible(contact.body.e,f)==lucia);
    source={997,0};check(responsible(contact.body.e,f)==none);
    source=player;check(responsible(contact.body.e,f)==jason);
    source={998,0};live[998]=true;
    killedPed=U(contact.body.e.lo);
    contact.tick(s,0,f,1,places);
    check(!contact.body.e && c.target[0].result==Result::owed && c.target[0].who==jason);
}
extern "C" VH int exercise(int mode){
    if(!entry||!unload||bits!=3)return -1;
    badVersion=mode==0;
    missingDiagnostic=mode==21;
    for(auto& state:taskState)state=7;
    npc=1;live[1]=true;
    positions[1]={-9000,6200,5,0};
    mainFiber=ConvertThreadToFiber(nullptr);
    if(!mainFiber)return -2;
    void* sc=CreateFiber(0,fiber,nullptr);
    if(!sc)return -3;
    if(mode>=8 || mode==2 || mode==5){
        if(mode>=13)positions[1]=sites[0].pos;
        testImage=static_cast<unsigned char*>(VirtualAlloc(nullptr,MissionFlag::imageSize,MEM_RESERVE,PAGE_READWRITE));
        if(!testImage)return -5;
        constexpr U offsets[]={MissionFlag::call,MissionFlag::writer,MissionFlag::flag};
        for(U offset:offsets){
            if(!VirtualAlloc(testImage+offset,32,MEM_COMMIT,PAGE_READWRITE))return -6;
        }
        memcpy(testImage+MissionFlag::call,MissionFlag::callerBytes,sizeof MissionFlag::callerBytes);
        memcpy(testImage+MissionFlag::writer,MissionFlag::writerBytes,sizeof MissionFlag::writerBytes);
        if(mode==9)testImage[MissionFlag::writer]^=1;
    }
    if(mode>=8){
        auto& flag=testImage[MissionFlag::flag];
        flag=1;mission=true;walking=true;readyAt=3;flipOnWait=mode==12;
        auto advance=[&](U n){while(n--){++tick;SwitchToFiber(sc);}};
        advance(20);check(!created);
        flag=0;mission=false;covered=true;advance(20);check(!created);
        covered=false;walking=false;advance(20);check(!created);
        missingMesh=mode==14 || mode==15;
        badSlope=mode==15;
        occupied=mode==16;
        denyFirst=mode==17;
        holstered=mode==18 || mode==12;
        noK17=mode==19 || mode==23;
        skipFallback=mode==23;
        noRoad=mode==20;
        missSeat=mode==22;
        misplaced=mode==24;
        lateRoad=mode==26;
        if(mode==13)readyAt=10000;
        taskState[21]=0;taskState[203]=1;
        walking=true;advance(mode==26?100:46);
        if(mode==9 || mode==11){
            check(!loaded && !created && flagRejected);
        }else if(mode==12){
            check(mission && created && created==deleted && !combats && !chases);
        }else if(mode==15 || mode==16 || mode==23 || mode==24){
            // A failed weapon retry can still be in a yielded equipment check.
            if(mode==23){mission=true;flag=1;advance(3);}
            check(!chases && !combats && !registered && created==deleted);
            if(mode==23)check(pistols>0);
        }else if(mode==17 || mode==20 || mode==22){
            check(!chases && combats==(mode==17?1u:2u));
            if(mode==20)check(!vehicles);
        }else{
            check(loaded && trialStatus && created==3 && vehicles==1 && loadouts==2 && registered==2);
            check(chases==1 && combats==1 && !deleted);
            if(mode==13)check(equipChecks==2 && !pistols);
            if(mode==14)check(collisionRequests==2 && groundedLookups>=8);
            if(mode==18)check(selections==2);
            if(mode==19)check(pistols==1);
            if(mode==21)check(!aiSamples && !readbacks);else check(aiSamples>0 && aiSamples==readbacks);
            if(mode==26)check(roadChecks==14 && footChecks>=14);
            U total=registered;
            advance(80);check(registered==total && chases==1 && combats==1);
            firing=true;advance(5);check(combatReports==1 && shotReports==1);firing=false;
            if(mode==25){
                check(wideRegions>0);
                loadedArea=true;
                staleCombat=downed=damaging=true;taskState[21]=2;
                advance(20);check(combats==1 && damageReports==1);
                downed=false;advance(6);check(combats==1);
                advance(40);check(combats==2 && damageReports==1 && chases==1);
                taskState[21]=1;advance(20);check(combats==2);
                damaging=false;
            }
            Entity former=wheel;wheel={};seat={};advance(2);
            check(combats==2+U(mode==25) && chases==1 && registered==3+U(mode==25));
            killedPed=U(former.lo);advance(2);check(deleted==2 && created==3);
            covered=true;advance(10);check(created==3 && deleted==2);
            covered=false;flag=mode==10?2:1;mission=true;advance(5);
            check(deleted==created && flagRejected==(mode==10));
            flag=0;mission=false;advance(30);check(created==3);
        }
        check(!flowCalls);
        unload();check(created==deleted);DeleteFiber(sc);ConvertFiberToThread();VirtualFree(testImage,0,MEM_RELEASE);
        return int(fail);
    }
    if(mode==6){
        delayFlow=true;
        for(tick=0;tick<40;++tick)SwitchToFiber(sc);
        check(!flowCalls && !created);
        positions[1]=sites[0].pos;
        for(;tick<120;++tick)SwitchToFiber(sc);
        check(flowCalls==1 && loggedSlow && !created && !combats);
        unload();DeleteFiber(sc);ConvertFiberToThread();return int(fail);
    }
    if(mode==5){
        // Direct sample() calls below use the mock DLL's own copy of missionFlag.
        check(missionFlag.bind());
        wchar_t path[MAX_PATH]{};
        DWORD n=GetModuleFileNameW(GetModuleHandleW(L"ViceHook.dll"),path,MAX_PATH);
        if(!n || n>=MAX_PATH)return -4;
        auto slash=wcsrchr(path,L'\\');
        if(!slash || slash-path+30>=MAX_PATH)return -5;
        wcscpy(slash+1,L"AssassinSystem.preview");
        State s{{32},{},{}};
        Hunt& h=s.hunt;
        h.victim=jason;h.last=1000000;h.count=2;h.alive=3;h.silenced=1;h.formal=2;
        h.nextRoll=h.last+hour;
        check(store(path,0x5052455649455701ULL,s));
        readyAt=3;visible=false;
        covered=true;
        for(tick=0;tick<12;++tick)SwitchToFiber(sc);
        Frame hidden=sample();
        check(hidden.free && !hidden.canSpawn() && !created);
        covered=false;notPlaying=true;
        ability=2;
        check(sample(true).focus==2 && !sample(false).focus);
        ability=0;
        for(;tick<24;++tick)SwitchToFiber(sc);
        check(sample().gate==Gate::playing && !created);
        notPlaying=false;
        for(;tick<42;++tick)SwitchToFiber(sc);
        check(loaded==1 && loadouts==2 && !pistols && equipChecks==2 && created==2 && combats>=2);
        covered=true;
        for(;tick<49;++tick)SwitchToFiber(sc);
        check(created==2 && !deleted);
        covered=false;
        State saved{};
        check(restore(path,0x5052455649455701ULL,saved));
        check(saved.hunt.spawned && saved.hunt.blockedUntil>=1000000+day);
        bool* gates[]={&switching,&cinematic,&mission};
        for(bool* gate:gates){
            *gate=true;testImage[MissionFlag::flag]=mission;
            ++tick;SwitchToFiber(sc);check(created==deleted);
            *gate=false;testImage[MissionFlag::flag]=0;
            for(U j=0;j<12;++j){++tick;SwitchToFiber(sc);}
            check(created==deleted+2);
            State resumed{};check(restore(path,0x5052455649455701ULL,resumed));
            check(resumed.hunt.blockedUntil==saved.hunt.blockedUntil && !flowCalls);
        }
        unload();check(created==deleted && live[1]);
        VirtualFree(testImage,0,MEM_RELEASE);
        DeleteFiber(sc);ConvertFiberToThread();return int(fail);
    }
    if(mode==3 || mode==4){
        positions[1]=sites[0].pos;positions[1].x+=75;
        contracts=true;
        covered=true;
        for(tick=0;tick<10;++tick)SwitchToFiber(sc);
        check(!created && !scenarios);
        covered=false;
        for(;tick<22;++tick)SwitchToFiber(sc);
        if(mode==3){
            check(scenarios==2 && created==2 && highlights==0);
            ability=1;SwitchToFiber(sc);check(!highlights);
            ability=2;SwitchToFiber(sc);check(highlights==2);
            ability=0;SwitchToFiber(sc);check(highlights==4);
            source=player;killedPed=2;SwitchToFiber(sc);SwitchToFiber(sc);check(down==1);
            source={};killedPed=3;SwitchToFiber(sc);check(down==1 && created==deleted);
        }else check(loaded==0 && created==0);
        unload();DeleteFiber(sc);ConvertFiberToThread();return int(fail);
    }
    visible=true;
    for(tick=0;tick< (mode?6000u:2u);++tick)SwitchToFiber(sc);
    check(created==0);
    if(mode==1 || mode==7)check(flowCalls==0);
    if(mode==7)check(catalogReady && watchCount==8);
    if(mode==2){
        L sampleArgs[4]={};
        for(U n=1;n<=600;++n){
            L key=n;
            watch[0](watchId[0],&key,1,nullptr);
        }
        L key=0x4B880E9B,span[2]={0,1};
        watch[0](watchId[0],&key,1,nullptr);
        watch[6](watchId[6],&key,1,span);
        for(int i=0;i<4;++i){++tick;SwitchToFiber(sc);}
        check(overflowed && tailSeen);
        float xyz[3]={490.5f,-235.25f,7.f};
        for(int i=0;i<3;++i)memcpy(sampleArgs+i,xyz+i,4);
        for(U i=0;i<watchCount;++i)watch[i](watchId[i],sampleArgs,4,nullptr);
        for(int i=0;i<4;++i){++tick;SwitchToFiber(sc);}
        check(routed);
        visible=false;
        for(;tick<60000 && !combats && !chases;++tick)SwitchToFiber(sc);
        check((combats || chases) && loadouts && watchCount==8);
        mission=true;testImage[MissionFlag::flag]=1;
        for(U i=0;i<5;++i){++tick;SwitchToFiber(sc);}
        check(deleted==created);
        mission=false;testImage[MissionFlag::flag]=0;
        for(U i=0;i<10;++i){++tick;SwitchToFiber(sc);}
        check(created>deleted && held && ready && !flowCalls);
    }
    check(loaded==U(!badVersion));
    unload();
    check(created==deleted && live[1]);
    if(mode==2){
        check(catalogReady && queries==1);
        phone::diagnose(5280,4150);
        check(stockReady);
        phone::diagnose(5280,phone::version);
        phone::diagnose(phone::slots,4150);
        check(queries==2 && phone::card(0,1)==0xC708143Eu && phone::card(6,2)==0x606D3C84u);
        check(!phone::card(0,3) && !phone::card(7,1) && !phone::card(0,0));
        for(probeFault=1;probeFault<=6;++probeFault)check(!phone::probe().complete());
        probeFault=0;
        testContacts();
        VirtualFree(testImage,0,MEM_RELEASE);
    }
    DeleteFiber(sc);
    ConvertFiberToThread();
    return int(fail);
}
extern "C" VH int registration(){return int(bits);}
}
