local T=require("vise_test")
local Y=require("contractor_yacht")
local C=require("contractor_crew")
local files=require("contractor_files")

T.test("both offshore chases wait for nearby loaded water and spawn at the measured level",function()
    for _,i in ipairs({25,27}) do
        local c=files[i]
        T.truthy(c.chase and c.own)
        local x,y,z=Y.at(c)
        local j={c=c,x=x,y=y,z=z}
        local function tick(at,d)
            return Y.tick(j,T.handle(1),at,function()end,function()return 0 end,x-d,y)
        end
        T.fake("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD","b",false)
        T.fake("WATER::GET_WATER_HEIGHT_NO_WAVES","b",false)
        T.fake("WATER::GET_WATER_HEIGHT","b",false)
        T.equal(tick(0,339),nil);T.equal(j.squad,nil)
        T.equal(tick(1,160),nil);T.equal(j.squad,nil)
        T.fake("WATER::GET_WATER_HEIGHT","b",true)
        T.fake_out_buf("WATER::GET_WATER_HEIGHT",3,"f32",1.25)
        T.equal(tick(2,150),nil)
        T.equal(j.squad.list[1].role,"ride")
        T.equal(j.squad.list[1].z,1.75)
        T.equal(Y.chase_status(j,2,C),"waiting")
    end
end)

T.test("invalid water samples cannot submit a boat or leave an endless close wait",function()
    local s={x=2280,y=700}
    local function water(_,_,_,_,_,out) buffer.writef32(out,0,-299.32);return true end
    T.equal(Y.launch_height(s,60,0,C,water),nil)
    local z,reason=Y.launch_height(s,60,12,C,water)
    T.equal(z,nil);T.equal(reason,"water unavailable")
    T.equal(Y.surface_position(0,0,0),false)
    T.equal(Y.surface_position(2280,700,0/0),false)
end)

local function scene()
    local world={h=9,z=1,x=2440,deadNow=false}
    local crew={
        pos=function()return world.x,700,world.z end,
        dead=function()return world.deadNow end
    }
    local sq={get=function()return world.h end,came=function()return world.ready end}
    local j={x=2280,y=700,z=1,sea={state="out",sq=sq}}
    return j,world,crew
end

T.test("tracking begins outside 70m, follows movement and never routes to -299/-301",function()
    local j,w,crew=scene()
    local state,h=Y.chase_status(j,1,crew)
    T.equal(state,"tracking");T.equal(h,9);T.equal(j.x,2440)
    j.target=h
    w.x=2480
    T.equal(Y.chase_status(j,2,crew),"tracking");T.equal(j.x,2480)
    w.x=2623.13;w.z=-299.32
    T.equal(Y.chase_status(j,3,crew),"invalid");T.equal(j.z,1);T.equal(j.x,2480)
    w.z=-301.53
    T.equal(Y.chase_status(j,5,crew),"retry");T.equal(j.z,1)
    j.seaRetried=true
    T.equal(Y.chase_status(j,6,crew),"void")
end)

T.test("pending, temporarily missing, drowned and confirmed dead actors are distinct",function()
    local j,w,crew=scene()
    w.h=nil
    T.equal(Y.chase_status(j,0,crew),"waiting")
    w.ready=false
    T.equal(Y.chase_status(j,1,crew),"invalid")
    w.h=9;j.target=9
    T.equal(Y.chase_status(j,2,crew),"tracking")
    T.equal(j.sea.badAt,nil)
    w.z=-301;w.deadNow=true
    T.equal(Y.chase_status(j,3,crew),"invalid")
    j.sea.running=true
    T.equal(Y.chase_status(j,5,crew),"void")
    w.z=0
    T.equal(Y.chase_status(j,6,crew),"dead")
end)

T.test("two moving targets use independent entity pins and recover a dropped second pin",function()
    local a,b={h=7},{h=8}
    local nextID,links,gone,locations=10,{},{},{}
    local function call(n,_,id,h,x,y)
        if n=="MAP::_BLIP_SET_ATTACHED_ENTITY" then links[id]=h end
        if n=="MAP::DOES_BLIP_EXIST" then return not gone[id] end
        if n=="MAP::GET_BLIP_COORDS" then return unpack(locations[id] or {0,0,0}) end
        if n=="MAP::SET_BLIP_COORDS" then locations[id]={h,x,y} end
    end
    local function mark() nextID+=1;return nextID end
    C.attach_marker(a,call,mark);C.attach_marker(b,call,mark)
    T.equal(links[11],7);T.equal(links[12],8)
    T.equal(C.repair_marker(b,1,call,mark,error,10,21,2),"moved")
    T.equal(locations[12][1],10);T.equal(locations[11],nil)
    gone[12]=true
    T.equal(C.repair_marker(b,2,call,mark,error,50,10,1),"rebuilt")
    T.equal(links[13],8);T.equal(a.blip,11)
end)


T.test("native still water is preferred, and moving surface is a fallback",function()
    local function read(quiet)
        local count=0
        local function native(n,_,x,y,z,out)
            count+=1
            if count==1 then
                T.equal(n,"WATER::GET_WATER_HEIGHT_NO_WAVES")
                if not quiet then return false end
                buffer.writef32(out,0,0.25)
            else
                T.equal(n,"WATER::GET_WATER_HEIGHT")
                buffer.writef32(out,0,0.75)
            end
            return true
        end
        local level=Y.launch_height({x=2300,y=-100},160,1,C,native)
        T.equal(count,if quiet then 1 else 2)
        T.equal(level,if quiet then 0.25 else 0.75)
    end
    read(true);read(false)
end)

T.test("bad hull never seats the crew, recovery starts a single squad, not a second boat",function()
    local c=files[27]
    local x,y,z=Y.at(c)
    local j={c=c,x=x,y=y,z=z}
    local player=T.handle(11)
    local function step(at)
        return Y.tick(j,player,at,function()end,function()return 0 end,x-150,y)
    end
    T.fake("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD","b",false)
    T.fake("WATER::GET_WATER_HEIGHT_NO_WAVES","b",true)
    T.fake_out_buf("WATER::GET_WATER_HEIGHT_NO_WAVES",3,"f32",0)
    T.fake("ENTITY::DOES_ENTITY_EXIST","b",true)
    T.fake("ENTITY::IS_ENTITY_DEAD","b",false)
    T.fake("ENTITY::GET_ENTITY_COORDS","v3",x,y,-300)
    T.equal(step(0),nil)
    local sq=j.squad
    sq.list[1].st,sq.list[1].h="have",T.handle(31)
    step(1)
    T.equal(#sq.list,3)
    for i=2,3 do sq.list[i].st="failed" end
    step(2)
    T.equal(#sq.list,3)
    T.equal(Y.chase_status(j,2,C),"invalid")
    T.fake("ENTITY::GET_ENTITY_COORDS","v3",x,y,1)
    step(3)
    T.equal(j.squad,sq);T.equal(j.sea.state,"out")
    T.equal(Y.chase_status(j,3,C),"waiting")
    local mark=sq.list[#sq.list]
    T.equal(mark.role,"mark")
    mark.st,mark.h="have",T.handle(32)
    local state,h=Y.chase_status(j,4,C)
    T.equal(state,"tracking");T.equal(h,mark.h)
    T.equal(j.sea.badAt,nil)
    T.equal(j.x,x)
end)

T.test("stationary yacht cannot moor or create deck guests at an underwater coordinate",function()
    local c=files[26]
    local x,y,z=Y.at(c)
    local sq=C.squad(true)
    local boat={h=T.handle(71),t=0,e={st="have"}}
    local j={c=c,x=x,y=y,z=z,squad=sq,sea={c=c,x=x,y=y,started=0,said=true,
        state="boats",sq=sq,yacht=boat}}
    T.fake("ENTITY::GET_ENTITY_COORDS","v3",x,y,-300)
    T.fake("ENTITY::DOES_ENTITY_EXIST","b",true)
    local function step(at)
        return Y.tick(j,T.handle(11),at,function()end,function()return 0 end,x-60,y)
    end
    T.equal(step(3),nil);T.equal(boat.moored,nil)
    T.truthy(step(5)~=nil);T.equal(boat.moored,nil);T.equal(#sq.list,0)
end)
