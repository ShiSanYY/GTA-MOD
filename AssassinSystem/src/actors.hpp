#pragma once
#include "bridge.hpp"

namespace assassin {
inline Hero responsible(Entity body,Frame f){
    Entity killer=GET_PED_SOURCE_OF_DEATH.operator()<Entity>(body);
    if(exists(killer) && IS_ENTITY_A_VEHICLE(killer)) killer=driver(killer);
    if(!killer)return none;
    if(killer==f.ped)return f.hero;
    if(IS_SWITCH_PARTNER_ACTIVE() && killer==GET_PARTNER_PED.operator()<Entity>()){
        Hero partner=Hero(GET_PARTNER_PLAYER_CHARACTER_HASH());
        if(valid(partner) && partner!=f.hero) return partner;
    }
    return none;
}
inline bool safePedPoint(Point guess,Point& p,int grounded=0){
    alignas(16) Point safe{};
    if(!GET_SAFE_COORD_FOR_PED(guess,grounded,&safe,grounded) || !isfinite(safe.z) ||
       !(horizontal2(guess,safe)<35*35)) return false;
    p=safe;return true;
}
struct Contact {
    Owned body;
    bool lit;
    void highlight(bool on){
        if(on==lit) return;
        if(body.present()) SET_HIGHLIGHT_FOR_ENTITY(body.e,int(on),Point{1.f,.16f,.06f,0});
        lit=on;
    }
    void reset(){
        highlight(false);
        body.release(true);
    }
    void tick(State& s,U i,Frame f,U focusMask,Random& locations){
        Contract& c=s.job;
        if(!c.sent || i>=c.count || c.target[i].result!=Result::alive || !f.free){
            reset();return;
        }
        if(body.present()){
            if(IS_ENTITY_DEAD(body.e)){
                c.died(c.serial,i,responsible(body.e,f),f.now,s.rng);
                highlight(false);body.release();return;
            }
            if(horizontal2(pos(body.e),f.at)>260*260) reset();
            else highlight((f.focus&focusMask)!=0);
            return;
        }
        // Missing handles are unloaded, never evidence of death.
        *this={};
        if(!f.canSpawn())return;
        Point anchor=sites[c.site].pos;
        if(horizontal2(anchor,f.at)>140*140) return;
        anchor.x+=int(locations.pick(25))-12;
        anchor.y+=int(locations.pick(25))-12;
        alignas(16) Point z{},normal{};
        anchor.z=1000;
        if(!GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(anchor,&z,&normal)) return;
        anchor.z=z.x;
        Point spot{};
        if(!safePedPoint(anchor,spot) || horizontal2(f.at,spot)<12*12) return;
        if(!body.create(c.target[i].model,spot,float(locations.pick(360)),false)) return;
        Frame after=sample();
        if(!after.canSpawn() || after.ped!=f.ped || after.hero!=f.hero || IS_SPHERE_VISIBLE(spot,2.f)){reset();return;}
        TASK_USE_NEAREST_SCENARIO_TO_COORD(body.e,spot,20.f,-1,0,1,0,0);
    }
};
// Keep the same candidate across script ticks while the engine streams collision.
// No camera/LOD focus changes and no blocking waits.
struct ApproachPoint {
    Point seed,road;
    float heading;
    bool nearRoad,shoulder;
    U retry;
    bool select(const Frame& f,Random& places,bool drive,Point& spot,const char*& stage){
        if(!retry){
            float angle=.017453293f*places.pick(360);
            float radius=318.f+places.pick(42);
            seed=f.at;
            seed.x+=radius*cosf(angle);seed.y+=radius*sinf(angle);
            alignas(16) Point node{},bearing{};
            nearRoad=GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(seed,&node,&bearing,1,3.f,0)
                && isfinite(bearing.x) && offscreen(f.at,node,IS_SPHERE_VISIBLE(node,6.f),false);
            if(nearRoad){
                road=node;heading=bearing.x;
                float side=places.pick(2)?6.f:-6.f;
                seed=road;
                seed.x+=side*cosf(heading*.017453293f);
                seed.y+=side*sinf(heading*.017453293f);
            }else if(drive){stage="road";return false;}
        }
        if(!offscreen(f.at,seed,IS_SPHERE_VISIBLE(seed,3.f),false) ||
           (drive && (!nearRoad || !offscreen(f.at,road,IS_SPHERE_VISIBLE(road,6.f),false)))){
            stage="view-or-range";retry=0;return false;
        }
        // Story script 4289E7 uses the grounded (1,1) variant. Retain (0,0) for
        // sites where the unconstrained pedestrian lookup succeeds instead.
        bool found=safePedPoint(seed,spot,1) || safePedPoint(seed,spot);
        if(!found && retry<3){
            if(!retry)REQUEST_COLLISION_AT_COORD(seed);
            ++retry;stage="streaming";return false;
        }
        retry=0;
        if(!found){
            // Only use a road shoulder with a ground hit near the node's elevation.
            // Never use an unverified random XYZ, a lane centre or a steep slope.
            if(!nearRoad){stage="ped-point";return false;}
            alignas(16) Point z{},normal{};
            Point top=seed;top.z+=4.f;
            if(!GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(top,&z,&normal) ||
               !(normal.z>=.88f && normal.z<=1.01f) || !(fabsf(z.x-road.z)<1.5f)){
                stage="no-ground";return false;
            }
            spot=seed;spot.z=z.x;
        }
        if(!offscreen(f.at,spot,IS_SPHERE_VISIBLE(spot,3.f),false)){stage="view-or-range";return false;}
        shoulder=!found;
        stage=shoulder?"shoulder":"ped-point";
        return true;
    }
};
struct Hunter {
    Owned body,car;
    ApproachPoint candidate;
    const char* lastAttempt;
    Point reportPoint;
    Point lastMotion;
    U taskAt,streamAt,motionAt,inactiveAt,driverMisses;
    bool inactive,recovered,seenDamage,extended;
    bool tasked,driving,seenCombat,seenShot,accepted;
    static constexpr U k17=0x5875B5DCu;
    enum Task:U {combatTask=21,chaseTask=203};
    bool active(Task task)const{
        U status=GET_SCRIPT_TASK_STATUS(body.e,U(task),0);
        return status==0 || status==1;
    }
    void stream(Point here,U now){
        streamAt=now;
        REQUEST_ADDITIONAL_COLLISION_AT_COORD(here);
        ADD_NAVMESH_REQUIRED_REGION(here.x,here.y,10.f);
    }
    // vehiclehitsquad.func_0064FC, ordinary attackers (not the two scripted exceptions).
    void configureCombat(bool driverSpawn){
        Entity e=body.e;
        SET_PED_KEEP_TASK(body.e,1);
        SET_PED_COMBAT_STYLE(e,0x24D06846u,2,-1.f);
        SET_PED_COMBAT_RANGE(e,0);
        SET_PED_COMBAT_ATTRIBUTES(e,17,1);
        SET_PED_COMBAT_ATTRIBUTES(e,16,1);
        SET_COMBAT_FLOAT(e,11,12.f);
        SET_COMBAT_FLOAT(e,40,12.f);
        SET_COMBAT_FLOAT(e,61,3.f);
        SET_COMBAT_FLOAT(e,62,1.f);
        SET_PED_COMBAT_ATTRIBUTES(e,28,1);
        SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e,1);
        // Build 1794606036. Override civilian reactions once, after the squad style.
        // Movement and target choice stay with the game's combat task.
        SET_PED_COMBAT_MOVEMENT(e,2);       // CM_WillAdvance
        SET_PED_TARGET_LOSS_RESPONSE(e,1); // TLR_NeverLoseTarget
        SET_PED_COMBAT_ATTRIBUTES(e,7,1);  // AlwaysFight
        SET_PED_COMBAT_ATTRIBUTES(e,8,0);  // AlwaysFlee
        SET_PED_COMBAT_ATTRIBUTES(e,15,0); // CanBeOverwhelmed
        SET_PED_COMBAT_ATTRIBUTES(e,43,1); // DisableFleeFromCombat
        if(driverSpawn){
            SET_PED_COMBAT_ATTRIBUTES(e,115,1); // UseVehicle
            SET_PED_COMBAT_ATTRIBUTES(e,116,1); // UseVehicleAttack
            SET_PED_COMBAT_ATTRIBUTES(e,61,1);  // DoDrivebys
            SET_PED_COMBAT_ATTRIBUTES(e,65,0);  // FleeWhilstInVehicle
        }
    }
    void report(U i,Point here,const Frame& f){
        char line[384];
        float moved=sqrtf(horizontal2(here,reportPoint));
        reportPoint=here;
        snprintf(line,sizeof line,"[Assassin] trial progress actor=%u mode=%s moved=%.2f collision=%u route=%d",
            i+1,driving?"chase":"combat",double(moved),U(HAS_COLLISION_LOADED_AROUND_ENTITY(body.e)!=0),
            int(GET_NAVMESH_ROUTE_RESULT(body.e)));
        logLine(line);
        if(!traceHunt)return;
        snprintf(line,sizeof line,"[Assassin] trial mesh actor=%u extended=%u loaded=%u",
            i+1,U(extended),U(IS_NAVMESH_LOADED_IN_AREA(here,f.at)!=0));
        logLine(line);
        Entity e=body.e;
        auto flag=[&](U key){return U(GET_PED_COMBAT_ATTRIBUTE(e,key)!=0);};
        snprintf(line,sizeof line,"[Assassin] trial profile actor=%u movement=%u fight=%u alwaysFlee=%u "
            "overwhelmed=%u noFlee=%u pursue=%u vehicleAttack=%u driveby=%u aware=%u sees=%u",
            i+1,GET_PED_COMBAT_MOVEMENT(e),flag(7),flag(8),flag(15),flag(43),flag(17),flag(116),flag(61),
            U(ARE_PED_AWARE_OF_ENTITY(e,f.ped)!=0),U(CAN_PED_IN_COMBAT_SEE_TARGET(e,f.ped)!=0));
        logLine(line);
        Entity target=GET_PED_TARGET_FROM_COMBAT_PED.operator()<Entity>(e,0);
        snprintf(line,sizeof line,"[Assassin] trial ai actor=%u mode=%s target=%s combat21=%u chase203=%u "
            "speed=%.2f desired=%.2f xyz=%.1f,%.1f,%.1f frozen=%u waiting=%u fleeing=%u ragdoll=%u "
            "scenario=%u onFoot=%u water=%u fighting=%u",
            i+1,driving?"chase":"combat",!target?"none":target==f.ped?"player":"other",
            GET_SCRIPT_TASK_STATUS(e,combatTask,0),GET_SCRIPT_TASK_STATUS(e,chaseTask,0),
            double(GET_ENTITY_SPEED.operator()<float>(e)),double(GET_PED_DESIRED_MOVE_BLEND_RATIO.operator()<float>(e)),
            double(here.x),double(here.y),double(here.z),
            IS_ENTITY_FROZEN(e),IS_ENTITY_WAITING_FOR_WORLD_COLLISION(e),IS_PED_FLEEING(e),IS_PED_RAGDOLL(e),
            IS_PED_USING_ANY_SCENARIO(e,0),IS_PED_ON_FOOT(e),IS_ENTITY_IN_WATER(e),IS_PED_IN_COMBAT(e,f.ped));
        logLine(line);
    }
    bool equip(Frame f){
        // Prefer the original K17 loadout. A working pistol is sufficient.
        GIVE_WEAPON_COLLECTION_TO_PED(body.e,0xC9EF4BC7u,0x066532DDu);
        bool selected=false;
        for(U attempt=0;attempt<20;++attempt){
            if(!body.present() || IS_ENTITY_DEAD(body.e))return false;
            L current=0;
            if(GET_CURRENT_PED_WEAPON(body.e,&current,0,0) && U(current)==k17)return true;
            bool has=HAS_PED_GOT_WEAPON(body.e,k17,-1,0)!=0;
            if(!has && attempt==9)has=giveWeapon(body.e,k17);
            if(has && !selected){
                SET_CURRENT_PED_WEAPON(body.e,k17,1,0,0,0,4);
                selected=true;
            }
            if(attempt==19)break;
            scriptWait(50);
            Frame currentFrame=sample();
            if(!currentFrame.canSpawn() || currentFrame.ped!=f.ped || currentFrame.hero!=f.hero)return false;
        }
        return false;
    }
    void reset(bool dead=false){
        if(body.present()){
            SET_ENTITY_LOAD_COLLISION_FLAG(body.e,0);
            if(!dead){
                SET_PED_KEEP_TASK(body.e,0);
                CLEAR_PED_TASKS(body.e,0,0);
            }
        }
        body.release(!dead);
        // A player or another NPC can take a car after it has entered gameplay.
        car.release(!accepted && car.present() && IS_VEHICLE_SEAT_FREE(car.e,-1));
        *this={};
    }
    bool deploy(State& s,U i,Frame f,Random& places){
        if(!f.canSpawn())return false;
        Hunt& h=s.hunt;
        bool drive=h.drive && i%2==0 && driverMisses<24;
        Point spot{};
        if(!candidate.select(f,places,drive,spot,lastAttempt))return false;
        const char* source=lastAttempt;
        auto reject=[&](const char* why){reset();lastAttempt=why;return false;};
        if(drive){
            constexpr L sedans[]={0x503d4b6178ed53ffULL,0x006fb8715d528caeULL,0x72373068d9e0599eULL};
            if(!car.create(sedans[places.pick(3)],candidate.road,candidate.heading,true,&lastAttempt))return false;
            Frame after=sample();
            if(!after.canSpawn() || after.ped!=f.ped || after.hero!=f.hero ||
               !offscreen(after.at,spot,IS_SPHERE_VISIBLE(spot,3.f),false))return reject("vehicle-state");
        }
        const char* reason=nullptr;
        if(!body.create(models[2][(h.formal>>i)&1u],spot,0,false,&reason))return reject(reason);
        SET_ENTITY_LOAD_COLLISION_FLAG(body.e,1);
        stream(spot,GET_GAME_TIMER());
        if(!equip(f))return reject("pistol");
        Frame after=sample();
        if(!after.canSpawn() || after.ped!=f.ped || after.hero!=f.hero || !body.present())return reject("state");
        Point actual=pos(body.e);
        if(!offscreen(after.at,actual,IS_SPHERE_VISIBLE(actual,3.f),false))return reject("post-spawn-range");
        bool quiet=IS_PED_CURRENT_WEAPON_SILENCED(body.e)!=0;
        if(drive){
            if(!car.present() || !IS_VEHICLE_SEAT_FREE(car.e,-1) ||
               !IS_VEHICLE_DRIVEABLE(car.e,0,0))return reject("vehicle-unavailable");
            Point road=pos(car.e);
            if(!offscreen(after.at,road,IS_SPHERE_VISIBLE(road,6.f),false))return reject("vehicle-range");
            SET_PED_INTO_VEHICLE(body.e,car.e,-1);
            if(driver(car.e)!=body.e)return reject("driver");
            actual=road;
        }
        accepted=true;
        if(quiet)h.silenced|=1u<<i;
        else h.silenced&=~(1u<<i);
        h.start(after.now);
        reportPoint=actual;lastAttempt="active";
        if(missionFlag.value){
            char line[160];
            snprintf(line,sizeof line,"[Assassin] trial actor=%u offscreen=1 distance=%.1f weapon=%s position=%s",
                i+1,double(sqrtf(horizontal2(after.at,actual))),quiet?"suppressed":"pistol",drive?"driver":source);
            logLine(line);
        }
        configureCombat(drive);
        lastMotion=actual;motionAt=GET_GAME_TIMER();
        chase(after,h,i);
        return true;
    }
    void chase(const Frame& f,Hunt& h,U i){
        const U now=GET_GAME_TIMER();
        Entity e=body.e;
        if(now-streamAt>=1000){
            streamAt=now;
            Point here=pos(e);
            const float gap=horizontal2(here,f.at);
            if(gap>70.f*70.f)stream(here,now);
            if(horizontal2(here,lastMotion)>=1.f || driving || gap<=100.f*100.f){
                motionAt=now;lastMotion=here;
            }
            // Request map data only. Leave the active combat task and its route untouched.
            extended=gap<=500.f*500.f && now-motionAt>=6000 && !IS_NAVMESH_LOADED_IN_AREA(here,f.at);
            if(extended)ADD_NAVMESH_REQUIRED_REGION(here.x,here.y,150.f);
        }
        Entity v=vehicle(e);
        bool atWheel=exists(v) && driver(v)==e && IS_VEHICLE_DRIVEABLE(v,0,0);
        if(tasked && atWheel==driving){
            // In 0.2.0 combat21=2 persisted alongside fighting=1 after a fall.
            // Check the task itself as in 0x0417C7F5, not the broader combat flag.
            if(active(atWheel?chaseTask:combatTask)){
                inactive=false;recovered=false;return;
            }
            if(recovered || IS_PED_RAGDOLL(e) || IS_PED_SHOOTING(e)){
                inactive=false;return;
            }
            if(!inactive){inactive=true;inactiveAt=now;return;}
            if(now-taskAt<2000 || now-inactiveAt<2000)return;
            recovered=true;
        }else recovered=false;
        inactive=false;
        // vehiclehitsquad targets the player directly. No intermediate movement
        // tasks, forced dismounts, vehicle searches or distance-based aggression.
        REGISTER_TARGET(e,f.ped,1);
        if(atWheel)TASK_VEHICLE_CHASE(e,f.ped,14459);
        else TASK_COMBAT_PED(e,f.ped,128,0,-1,0xC470AF78u);
        if(missionFlag.value){
            char b[124];
            snprintf(b,sizeof b,"[Assassin] trial pursuit actor=%u task=%s target=player repeat=%u",
                i+1,atWheel?"chase":"combat",U(tasked && driving==atWheel));
            logLine(b);
        }
        taskAt=now;tasked=true;driving=atWheel;h.engaged|=1u<<i;
    }
};
struct Actors {
    Hunter enemy[5];
    Contact target[2];
    Random places;
    U misses;
    U cursor=0;
    void clearAll(){
        for(auto& a:enemy) a.reset();
        for(auto& a:target) a.reset();
    }
    void tick(State& s,Frame f,U focusMask){
        Hunt& h=s.hunt;
        if(f.dead && f.hero==h.victim) h.end();
        if(!f.free){clearAll();return;}
        for(U i=0;i<2;++i) target[i].tick(s,i,f,focusMask,places);
        if(f.hero!=h.victim){
            for(auto& e:enemy) e.reset();
            return;
        }
        // At most one asynchronous create sequence per poll. Death precedes any new spawn.
        int missing=-1;
        const U count=h.count;
        for(U n=0;n<count && h.count;++n){
            U i=(cursor+n)%count;
            if(!(h.alive&(1u<<i))) continue;
            Hunter& e=enemy[i];
            if(!e.body.present()){
                if(e.body.e) e.reset();
                if(missing<0) missing=int(i);
            }else if(IS_ENTITY_DEAD(e.body.e)){
                e.reset(true);h.killed(i);
            }else e.chase(f,h,i);
        }
        if(missing>=0 && h.count && f.canSpawn()){
            cursor=(U(missing)+1)%h.count;
            Hunter& e=enemy[missing];
            const U attempts=e.driverMisses;
            const bool driverPending=h.drive && missing%2==0 && attempts<24;
            if(e.deploy(s,U(missing),f,places)){
                misses=0;
            }else if(!e.candidate.retry){
                ++misses;
                if(missionFlag.value && (misses<=12 || misses%20==0)){
                    char b[144];
                    snprintf(b,sizeof b,"[Assassin] trial rejected actor=%u stage=%s road=%u",
                        U(missing)+1,e.lastAttempt?e.lastAttempt:"unknown",U(e.candidate.nearRoad));
                    logLine(b);
                }
                // A failed deployment can reset the Hunter. Keep this slot's budget
                // independent of failures and successes of the other hunters.
                e.driverMisses=attempts+U(driverPending);
                if(driverPending && e.driverMisses==24 && missionFlag.value){
                    char b[96];
                    snprintf(b,sizeof b,"[Assassin] trial fallback actor=%u attempts=24 mode=foot",U(missing)+1);
                    logLine(b);
                }
            }
        }
    }
};
}
