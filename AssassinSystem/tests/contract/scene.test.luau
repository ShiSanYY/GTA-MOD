local T=require("vise_test")
local Z=require("wuming_zombies")
local Profile=require("wuming_profile")
local yes=function(v) return v==true end
T.test("all nearby humans including police and drivers flee closest live zombie, no sight gate",function()
    local calls,orders,disposed=0,{},0
    local crew={yes=yes,exists=function()return true end,dead=function(h)return h==13 end,
        pos=function(h)
            if h==12 then return 60,0,0 end
            if h==5 or h==14 then return 20,0,0 end
            return 1,0,0
        end}
    local job={squad={list={{h=3,focus=1},{h=14,focus=1},{h=15,focus=1,down=true}},
        claimed={[3]=true,[14]=true,[15]=true}}}
    local function world(n,s,h,b)
        if n=="ITEMSETS::CREATE_ITEMSET" then calls+=1;return 90 end
        if n=="ITEMSETS::GET_ITEMSET_SIZE" then return 19 end
        if n=="ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET" then return h+1 end
        if n=="MISC::_DOES_ITEM_HAVE_VALID_BASE" then return true end
        if n=="MISC::_GET_ENTITY_FROM_ITEM" then return h end
        if n=="ITEMSETS::DESTROY_ITEMSET" then disposed+=1 end
        if n=="PED::IS_PED_A_PLAYER" then return h==2 end
        if n=="ENTITY::IS_ENTITY_A_MISSION_ENTITY" then return h==4 end
        if n=="PED::_IS_PED_A_COP" then return h==5 end
        if n=="PED::IS_PED_IN_ANY_VEHICLE" then return h==6 end
        if n=="PED::IS_PED_FLEEING" then return h==7 end
        if n=="PED::IS_PED_HUMAN" then return h~=8 end
        if n=="PED::IS_PED_IN_COMBAT" then return h==9 end
        if n=="TASK::TASK_FLEE_PED" then
            orders[h]=orders[h] or {}
            table.insert(orders[h],b)
        end
        return false
    end
    for _,t in ipairs({0,0.3,1}) do Z.panic(job,t,1,crew,world) end
    T.equal(calls,2);T.equal(disposed,2)
    for _,h in ipairs({4,5,6,9,10,11,16,17,18,19}) do
        T.equal(#orders[h],1);T.equal(orders[h][1],h==5 and 14 or 3)
    end
    for _,h in ipairs({1,2,3,7,8,12,13,14,15}) do T.equal(orders[h],nil) end
    Z.panic(job,2,1,crew,function(n,...)
        if n=="ITEMSETS::GET_ITEMSET_SIZE" then error("temporary failure") end
        return world(n,...)
    end)
    T.equal(disposed,3)
end)
T.test("profile only corrects player-attributed contract deaths, once, for the same lead",function()
    local id,value,condition,writes=0x257E5BAC,-10,0,0
    local killer={}
    local function world(n,s,h,b)
        if n=="PLAYER::_GET_CURRENT_PLAYER_ID" then return id end
        if n=="PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_VALUE" then return value end
        if n=="PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_CONDITION" then return condition end
        if n=="PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_VALUE" then value=b;writes+=1 end
        if n=="PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_CONDITION" then condition=b;writes+=1 end
        if n=="PED::GET_PED_SOURCE_OF_DEATH" then return killer[h] end
        if n=="PED::GET_VEHICLE_PED_IS_USING" then return 99 end
        if n=="VEHICLE::GET_PED_IN_VEHICLE_SEAT" then return 1 end
    end
    local crew={exists=function()return true end,valid=yes,dead=function(h)return killer[h]~=nil end}
    crew.valid=function(h)return h==99 end
    local job={target=10,squad={list={}}}
    for i,role in ipairs({"guard","guest","infected1","second","post","reinforce"}) do
        table.insert(job.squad.list,{kind="ped",st="have",role=role,h=i})
    end
    local function tick(t)Profile.tick(job,1,crew,world,t)end
    tick(0);value=-12;killer[2]=1;tick(0.2);T.equal(writes,0)
    killer[10]=1;value=-16;condition=1;tick(0.4)
    T.equal(value,-12);T.equal(condition,0);T.equal(writes,2)
    killer[1]=7;value=-18;tick(0.6);T.equal(writes,2)
    killer[3]=1;killer[4]=1;value=-20;tick(0.8);T.equal(value,-18);T.equal(writes,3)
    id=0x2FE5AF54;value=4;tick(1);T.equal(value,4)
    killer[5]=99;value=3;tick(1.2);T.equal(value,4);T.equal(writes,4)
    value=0;tick(1.4);T.equal(value,0)
    killer[6]=1;tick(10);T.equal(writes,4)
end)

T.test("verify reactions, retry idle civilians, let police fight without interrupting active AI",function()
    local attempts,rerun,combat=0,0,0
    local responses=false
    local crew={yes=yes,exists=function()return true end,dead=function()return false end,
        pos=function(h)return h,0,0 end}
    local job={squad={list={{h=3,focus=1}},claimed={[3]=true}}}
    local function world(n,s,h,b)
        if n=="ITEMSETS::CREATE_ITEMSET" then return 90 end
        if n=="ITEMSETS::GET_ITEMSET_SIZE" then return 3 end
        if n=="ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET" then return h+4 end
        if n=="MISC::_DOES_ITEM_HAVE_VALID_BASE" then return true end
        if n=="MISC::_GET_ENTITY_FROM_ITEM" then return h end
        if n=="PED::_IS_PED_A_COP" then return h==5 end
        if n=="PED::IS_PED_HUMAN" then return true end
        if n=="PED::IS_PED_FLEEING" then return (h==6 and attempts>=3) or (h==4 and responses) end
        if n=="PED::IS_PED_IN_COMBAT" then return h==5 and responses and b==3 end
        if n=="TASK::TASK_FLEE_PED" then attempts+=1 end
        if n=="TASK::TASK_FLEE_COORD" and h==4 and b==3 then rerun+=1 end
        if n=="TASK::TASK_COMBAT_PED" and h==5 and b==3 then combat+=1 end
        return false
    end
    -- All three receive the initial order. One civilian starts fleeing.
    Z.panic(job,0,1,crew,world)
    T.equal(attempts,3)
    Z.panic(job,0.8,1,crew,world)
    T.equal(combat,0);T.equal(rerun,0)
    Z.panic(job,1.6,1,crew,world)
    T.equal(combat,1);T.equal(rerun,1)
    responses=true
    for _,t in ipairs({4.3,6,9,11}) do Z.panic(job,t,1,crew,world) end
    T.equal(combat,1);T.equal(rerun,1);T.equal(attempts,3)
    T.truthy(job.reactions[4].confirmed and job.reactions[5].confirmed)
end)

local function zone_world()
    local w={peds={},calls={},exits={},unblocks={},scans=0,sets=0,refs={},fallback=0}
    local j={x=500,y=100,z=5}
    local crew={yes=yes,exists=function(h)return w.peds[h]~=nil end,
        dead=function(h)return w.peds[h].dead end,
        pos=function(h)return 500+w.peds[h].d,100,5 end}
    local function call(n,s,h,b,c,r,flags,dist,time,veh)
        if n=="PLAYER::_GET_PARTNER_PED" then return 2 end
        if n=="ITEMSETS::CREATE_ITEMSET" then w.sets+=1;return 10 end
        if n=="ITEMSETS::DESTROY_ITEMSET" then w.sets-=1 end
        if n=="ENTITY::_GET_ENTITIES_NEAR_POINT" then
            w.scans+=1
            w.refs={}
            for id,p in pairs(w.peds) do table.insert(w.refs,id) end
            w.center,w.radius=h,r
            return #w.refs
        end
        if n=="ITEMSETS::GET_ITEMSET_SIZE" then return #w.refs end
        if n=="ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET" then return h+1 end
        if n=="MISC::_DOES_ITEM_HAVE_VALID_BASE" then return true end
        if n=="MISC::_GET_ENTITY_FROM_ITEM" then return w.refs[h] end
        if n=="ENTITY::GET_ENTITY_MODEL" then return w.peds[h].model end
        if n=="PED::IS_PED_HUMAN" then return not w.peds[h].animal end
        if n=="PED::IS_PED_A_PLAYER" then return h==1 end
        if n=="PED::_IS_PED_A_COP" then return w.peds[h].cop end
        if n=="PED::IS_PED_FLEEING" then return w.peds[h].flee end
        if n=="PED::_UNBLOCK_PED_FLEE_TASK" then w.unblocks[h]=true end
        if n=="PED::SET_PED_SHOULD_PLAY_FLEE_SCENARIO_EXIT" then w.exits[h]=true end
        if n=="TASK::_TASK_FLEE_COORD_ADVANCED" then
            if w.fail then error("unavailable") end
            w.calls[h]=(w.calls[h] or 0)+1
            w.args={s,b,c,r,flags,dist,time,veh}
        end
        if n=="TASK::TASK_FLEE_COORD" then w.fallback+=1 end
        if n=="TASK::TASK_FLEE_PED" then w.chased=h end
        if n=="TASK::TASK_COMBAT_PED" then w.attack=b end
        return false
    end
    local function tick(t) Z.panic(j,t,1,crew,call) end
    return w,j,function() Z.begin_evacuation(j,0,1,crew,call) end,tick
end

T.test("on acceptance evacuate 200m before wave, include cops and exclude protagonists and infected",function()
    local w,j,begin,tick=zone_world()
    w.peds={{d=20},{d=30},{d=200,cop=true},{d=200.1},{d=110},{d=0},
        {d=10,dead=true},{d=20,animal=true},{d=20,model="0x45AB7E764CE674A0"}}
    begin();begin();tick(0.2)
    T.equal(j.squad,nil);T.equal(w.center,500);T.equal(w.radius,200)
    T.equal(w.scans,1);T.equal(w.sets,0)
    for _,h in ipairs({3,5,6}) do T.equal(w.calls[h],1);T.truthy(w.exits[h]) end
    for _,h in ipairs({1,2,4,7,8,9}) do T.equal(w.calls[h],nil) end
    T.equal(w.args[1],"h,v3,i32,u64,f32,i32,h->")
    T.equal(w.args[2],500);T.equal(w.args[3],100);T.equal(w.args[4],5)
    T.equal(w.args[5],8);T.equal(w.args[6],0);T.equal(w.args[7],215);T.equal(w.args[8],-1)
    T.equal(w.attack,nil)
    w.peds[4].d=199;tick(1)
    T.equal(w.calls[4],1)
end)

T.test("empty area streams in, retains accepted center during navigation, clears on abandon",function()
    local w,j,begin,tick=zone_world()
    begin();j.x=800
    w.peds[4]={d=120};tick(1)
    T.equal(w.calls[4],1);T.equal(w.center,500)
    w.peds[4].d=205;tick(3);T.equal(w.calls[4],1)
    w.fail=true;w.peds[5]={d=30};tick(4)
    T.equal(w.fallback,1);T.equal(w.sets,0)
    Z.clear(j,function()end);tick(6)
    T.equal(w.fallback,1);T.equal(j.evac,nil);T.equal(j.reactions,nil)
end)

T.test("stationary fleeing NPC gets unblocked, running NPC is not interrupted",function()
    local w,j,begin,tick=zone_world()
    w.peds[4]={d=40,flee=true};w.peds[5]={d=30,flee=true}
    begin()
    for t=1,4 do w.peds[5].d+=4;tick(t) end
    T.equal(w.calls[4],1);T.truthy(w.unblocks[4]);T.equal(w.calls[5],nil)
    T.equal(w.sets,0)
end)

T.test("site evacuation coexists with outlying chase and police fallback",function()
    local w,j,begin,tick=zone_world()
    w.peds[4]={d=120,cop=true};w.peds[5]={d=20}
    begin()
    w.peds[6]={d=122};w.peds[7]={d=240};w.peds[8]={d=244}
    j.squad={list={{h=6,focus=1},{h=7,focus=1}},claimed={[6]=true,[7]=true}}
    tick(2)
    T.equal(w.attack,6);T.equal(w.chased,8);T.equal(w.calls[5],2)
    T.equal(w.calls[6],nil);T.equal(w.calls[7],nil)
    T.equal(w.sets,0)
end)

T.test("VISE marshals the native scenario exit and extended flee commands",function()
    local h=T.handle(102)
    local call=vise.native.call
    call("PED::SET_PED_SHOULD_PLAY_FLEE_SCENARIO_EXIT","h,v3,b->",h,100,200,3,true)
    call("PED::_UNBLOCK_PED_FLEE_TASK","h->",h)
    call("TASK::_TASK_FLEE_COORD_ADVANCED","h,v3,i32,u64,f32,i32,h->",h,100,200,3,8,0,215,-1,string.rep("\0",16))
    T.truthy(#T.calls("TASK::_TASK_FLEE_COORD_ADVANCED","h,v3,i32,u64,f32,i32,h")>0)
end)
