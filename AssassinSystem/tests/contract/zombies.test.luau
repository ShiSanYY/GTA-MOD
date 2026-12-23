local T=require("vise_test")
local Z=require("wuming_zombies")
local R=require("wuming_rules")
local crew=require("contractor_crew")
local files=require("contractor_files")

T.test("outbreak offer keeps its count and price with immediate refresh",function()
    for n=5,15 do
        local save={}
        local b=R.new(files,save,function(lo,hi)
            if lo==5 then T.equal(hi,15);return n end
            return hi
        end)
        local i,p,count=b.pick("zombie")
        T.equal(files[i].guards,0);T.equal(files[i].driver,0)
        T.equal(count,n);T.equal(count*p,500*n)
        b.pick("hit")
        local _,_,again=b.pick("zombie");T.equal(again,n)
        b.complete(i)
        T.truthy(b.pick("hit")~=nil);T.equal(b.pick("snipe"),nil);T.truthy(b.pick("zombie")~=nil)
    end
end)

local function simulate(n,run)
    local me=T.handle(144)
    local job={count=n,x=120,y=210,z=4}
    local world={attacks=0,attached=0,removed=0,deleted=0,made=0,peds={},fighting=true}
    local function game(name,sig,h,...)
        local args={...}
        if name=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then return h,args[1],args[2] end
        if name=="MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD" then
            buffer.writef32(args[3],0,args[2]-2.5);buffer.writef32(args[4],8,1);return true
        end
        if name=="WATER::GET_WATER_HEIGHT" then
            if world.flood then buffer.writef32(args[3],0,args[2]+1);return true end
            return false
        end
        if name=="ITEMSETS::CREATE_ITEMSET" then return 12 end
        if name=="ENTITY::_GET_ENTITIES_NEAR_POINT" then
            world.scans=(world.scans or 0)+1
            if world.noScan then return -1 end
            if world.crowd then world.peds[world.crowd]={x=h,y=args[1],z=args[2],model="0x00000000000000AB"} end
            world.set={}
            for k,p in pairs(world.peds) do
                if (p.x-h)^2+(p.y-args[1])^2<=args[3]^2 then table.insert(world.set,k) end
            end
            return #world.set
        end
        if name=="ITEMSETS::GET_ITEMSET_SIZE" then return #world.set end
        if name=="ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET" then return h+1 end
        if name=="MISC::_DOES_ITEM_HAVE_VALID_BASE" then return true end
        if name=="MISC::_GET_ENTITY_FROM_ITEM" then return world.set[h] end
        if name=="STREAMING::HAS_MODEL_LOADED" then return not world.loading end
        if name=="VISE::_CREATE_PED" then
            if world.block then return 0 end
            world.made+=1
            world.last=T.handle(world.made)
            local made={model=h,x=args[1],y=args[2],z=args[3]}
            if world.made==world.skip then
                world.missing={h=world.last,ped=made}
                return 1
            end
            if world.made==world.move then made.x+=5 end
            world.peds[world.last]=made
            return 1
        end
        local ped=world.peds[h]
        if name=="PED::GET_CLOSEST_PED" then buffer.writestring(args[6],0,world.nearest or world.last);return true end
        if name=="ENTITY::GET_ENTITY_COORDS" then return ped.x,ped.y,ped.z end
        if name=="ENTITY::DOES_ENTITY_EXIST" then return ped~=nil end
        if name=="ENTITY::GET_ENTITY_MODEL" then return ped.model end
        if name=="ENTITY::IS_ENTITY_DEAD" then return ped.dead==true end
        if name=="ENTITY::IS_ENTITY_A_PED" then return true end
        if name=="ENTITY::SET_ENTITY_ONLY_DAMAGED_BY_PLAYER" then
            assert(sig=="h,b->" and args[1]==true)
            ped.onlyPlayer=true
        end
        if name=="PED::_SET_PRESET_OUTFIT_FOR_PED" then ped.look=args[1];return true end
        if name=="PED::_GET_EQUIPPED_OUTFIT_FOR_PED" then return ped.look end
        if name=="ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED" then world.peds[buffer.tostring(h)]=nil end
        if name=="PED::DELETE_PED" then world.peds[buffer.tostring(h)]=nil;world.deleted+=1 end
        if name=="TASK::TASK_COMBAT_PED" then assert(ped.onlyPlayer);world.attacks+=1;world.target=args[1] end
        if name=="PED::IS_PED_IN_COMBAT" then return world.fighting end
        if name=="MAP::_BLIP_SET_ATTACHED_ENTITY" then
            world.attached+=1
            return 999 -- the attachment return must never replace the ID
        end
    end
    local function off() world.removed+=1 end
    local function step(t,who)
        job.squad:tick(t,who or me)
        return Z.poll(job,t,who or me,crew,game,function()return world.made end,off)
    end
    crew.use(game)
    crew.release_bodies(0,0,0,true)
    local ok,err=pcall(function()
        T.equal(Z.start(job,crew,game),"ready")
        assert(job.squad)
        for _,e in ipairs(job.squad.list) do T.truthy((e.x-job.x)^2+(e.y-job.y)^2<=30^2) end
        T.equal(#job.squad.list,n)
        run(world,job,step,me)
        Z.clear(job,off)
        job.squad:clear(job.x,job.y)
        T.equal(world.removed,world.attached)
        for _,ped in pairs(world.peds) do T.truthy(ped.dead) end
        crew.release_bodies(100,job.x,job.y,false)
        if job.kills==n then
            T.equal(world.deleted,0)
            T.truthy(next(world.peds)~=nil)
        end
        crew.release_bodies(104,job.x+300,job.y,false)
        T.equal(next(world.peds),nil)
    end)
    crew.use(vise.native.call)
    if not ok then error(err) end
end

T.test("ten async zombies, early death, simultaneous kills and cleanup",function()
    simulate(10,function(w,j,step,me)
        T.equal(step(0),"waiting");T.equal(step(1),"waiting")
        T.equal(w.target,me);w.peds[w.last].dead=true
        T.equal(step(2),"waiting");T.equal(j.kills,1)
        for t=3,19 do T.equal(step(t),"waiting") end
        T.equal(w.attacks,10);T.equal(w.attached,10)
        for _,ped in pairs(w.peds) do ped.dead=true end
        w.peds[w.last].dead=false
        T.equal(step(20),"waiting");T.equal(j.kills,9)
        w.peds[w.last].dead=true
        T.equal(step(21),"complete");T.equal(j.kills,10)
        T.equal(step(22),"complete");T.equal(j.kills,10);T.equal(w.removed,10)
    end)
end)
T.test("combat orders stay active and retarget after switching protagonist",function()
    simulate(3,function(w,j,step)
        for t=0,8 do T.equal(step(t),"waiting") end
        T.equal(w.attacks,3)
        local new=T.handle(222);step(9,new);T.equal(w.attacks,6);T.equal(w.target,new)
        w.fighting=false;step(10,new);T.equal(w.attacks,6)
        step(12,new);T.equal(w.attacks,9)
        w.peds[w.last]=nil
        T.equal(step(13,new),"lost");T.equal(j.kills,0)
    end)
end)
T.test("failed spawn cannot complete or acquire civilians",function()
    simulate(3,function(w,j,step)
        w.block=true;T.equal(step(0),"waiting");T.equal(step(1),"waiting");T.equal(step(2),"failed");T.equal(j.kills,0);T.equal(w.attacks,0)
    end)
end)

T.test("15 distinct arcade combinations, all orders and bodies tracked",function()
    simulate(15,function(w,j,step)
        for t=0,30 do T.equal(step(t),"waiting") end
        T.equal(w.attacks,15)
        local seen={}
        for _,ped in pairs(w.peds) do
            T.truthy(ped.look~=nil)
            local key=ped.model..tostring(ped.look)
            T.equal(seen[key],nil);seen[key]=true
            ped.dead=true
        end
        T.equal(step(31),"complete")
    end)
end)

T.test("original destination survives missing mesh and crowded streets, all 15 queued",function()
    local job={count=15,x=28.5,y=215.8,z=2.1}
    local counts={mesh=0,people=0,road=0}
    local function game(n)
        if n=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then counts.mesh+=1;return 0,0,0 end
        if n=="PATH::IS_POINT_ON_ROAD" then counts.road+=1;return true end
        if n=="ENTITY::_GET_ENTITIES_NEAR_POINT" then counts.people+=1;return 35 end
        if n=="WATER::GET_WATER_HEIGHT" then return false end
    end
    crew.use(game)
    local outcome=Z.start(job,crew,game)
    crew.use(vise.native.call)
    T.equal(outcome,"ready");T.equal(job.x,28.5);T.equal(job.y,215.8)
    T.equal(counts.people,0);T.equal(counts.road,0);T.truthy(counts.mesh>=15)
    T.equal(#job.squad.list,15)
    for _,e in ipairs(job.squad.list) do
        T.truthy((e.x-job.x)^2+(e.y-job.y)^2<=30^2)
    end
end)
T.test("pair avoids submerged and overlapping positions even after initial failure",function()
    local probes=0
    crew.use(function(n,s,x,y,z,out,normal)
        if n=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then return x,y,z end
        if n=="MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD" then
            buffer.writef32(out,0,3);buffer.writef32(normal,8,1);return true
        end
        if n=="WATER::GET_WATER_HEIGHT" then
            probes+=1
            if probes<=2 then buffer.writef32(out,0,3.5);return true end
            return false
        end
    end)
    local x,y,z=crew.land_near(-50,276,3,{{x=-50,y=276}},9)
    crew.use(vise.native.call)
    T.equal(probes,3);T.equal(z,3)
    T.truthy((x+50)^2+(y-276)^2>=3.5^2)
end)

T.test("VISE bridge returns pedestrian XYZ, surface normal and water height",function()
    -- 0.9.1 runner indexes the flattened arguments starting at zero.
    T.fake("PATH::GET_SAFE_COORD_FOR_PED","b",true)
    T.fake_out_buf("PATH::GET_SAFE_COORD_FOR_PED",4,"v3",-48,278,3)
    T.fake("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD","b",true)
    T.fake_out_buf("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD",3,"f32",3)
    T.fake_out_buf("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD",4,"v3",0,0,1)
    T.fake("WATER::GET_WATER_HEIGHT","b",false)
    local x,y,z=crew.land(-50,276,3,6)
    T.equal(x,-48,tostring(y));T.equal(y,278);T.equal(z,3)
    T.fake("WATER::GET_WATER_HEIGHT","b",true)
    T.fake_out_buf("WATER::GET_WATER_HEIGHT",3,"f32",3.5)
    local dry,reason=crew.land(-50,276,3,6)
    T.equal(dry,nil);T.equal(reason,"water")
end)

T.test("missing path accepts flat dry collision but rejects water and steep ground",function()
    local wet,slope,alt=false,1,0
    crew.use(function(n,s,x,y,z,out,normal)
        if n=="PATH::GET_SAFE_COORD_FOR_PED" and not out then alt+=1 end
        if n=="MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD" then
            buffer.writef32(out,0,3.5);buffer.writef32(normal,8,slope);return true
        end
        if n=="WATER::GET_WATER_HEIGHT" then
            buffer.writef32(out,0,4);return wet
        end
    end)
    local x,y,z,direct=crew.land(218.2,349.9,3.6,10)
    wet=true
    local bad,w=crew.land(218.2,349.9,3.6,10)
    wet=false;slope=0.5
    local hill,h=crew.land(218.2,349.9,3.6,10)
    crew.use(vise.native.call)
    T.equal(alt,3);T.truthy(direct);T.equal(x,218.2);T.equal(z,3.5)
    T.equal(bad,nil);T.equal(w,"water");T.equal(hill,nil);T.equal(h,"slope")
end)

T.test("a refused creation is retried without adding a second wave",function()
    simulate(5,function(w,j,step)
        w.block=true
        T.equal(step(0),"waiting")
        w.block=false
        for i=1,12 do T.equal(step(i),"waiting") end
        T.equal(w.made,5);T.equal(w.attacks,5)
        for _,ped in pairs(w.peds) do T.truthy(ped.onlyPlayer);ped.dead=true end
        T.equal(step(13),"complete")
    end)
end)

T.test("itemset finds the displaced sixth behind a closer pre-existing lookalike",function()
    simulate(8,function(w,j,step)
        for t=0,9 do T.equal(step(t),"waiting") end
        local sixth=j.squad.list[6]
        local old=T.handle(201)
        w.peds[old]={x=sixth.x,y=sixth.y,z=sixth.z,model=sixth.model}
        w.nearest=old;w.move=6
        step(10);step(11)
        T.equal(sixth.h,T.handle(6));T.equal(w.peds[old].onlyPlayer,nil)
        w.nearest=nil;w.peds[old]=nil
        for t=12,17 do step(t) end
        T.equal(w.made,8);T.equal(w.attacks,8)
    end)
end)

T.test("eight targets, four down, missing sixth retries once and pays only after all eight",function()
    simulate(8,function(w,j,step)
        w.skip=6
        for t=0,9 do T.equal(step(t),"waiting") end
        for i=1,4 do w.peds[T.handle(i)].dead=true end
        for t=10,28 do T.equal(step(t),"waiting");T.equal(j.kills,4) end
        T.equal(w.made,9);T.equal(w.attacks,8)
        T.equal(j.squad.list[6].h,T.handle(9))
        T.equal(j.squad.list[7].h,T.handle(7));T.equal(j.squad.list[8].h,T.handle(8))
        for _,ped in pairs(w.peds) do ped.dead=true end
        T.equal(step(29),"complete");T.equal(j.kills,8)
    end)
end)

T.test("late sixth recovered during grace period without duplicate creation",function()
    simulate(8,function(w,j,step)
        w.skip=6
        for t=0,23 do T.equal(step(t),"waiting") end
        w.peds[w.missing.h]=w.missing.ped
        for t=24,32 do T.equal(step(t),"waiting") end
        T.equal(w.made,8);T.equal(w.attacks,8)
        T.equal(j.squad.list[6].h,T.handle(6))
    end)
end)

T.test("ped enters during streaming, relocate only that slot within 30m",function()
    simulate(5,function(w,j,step)
        local e=j.squad.list[1]
        local u,v=e.x,e.y
        local other=j.squad.list[2]
        local ox,oy=other.x,other.y
        local h=T.handle(222)
        w.loading=true
        step(0)
        T.equal(w.made,0)
        w.peds[h]={x=u,y=v,z=e.z,model=e.model}
        w.loading=false
        for t=1,5 do step(t);if w.made>0 then break end end
        T.truthy(w.made>0)
        T.truthy((u-e.x)^2+(v-e.y)^2>4^2)
        T.truthy((e.x-j.x)^2+(e.y-j.y)^2<=30^2)
        T.equal(other.x,ox);T.equal(other.y,oy)
        T.equal(j.x,120);T.equal(j.y,210)
        T.equal(w.peds[h].onlyPlayer,nil);w.peds[h]=nil
        for t=6,19 do step(t) end
        T.equal(w.attacks,5);T.equal(w.made,5)
    end)
end)

T.test("crowded area waits then resumes with prior kills and no retries spent",function()
    simulate(5,function(w,j,step)
        step(0);step(1)
        w.peds[w.last].dead=true
        w.crowd=T.handle(211)
        for t=2,8 do
            local before=w.scans
            T.equal(step(t),"waiting")
            T.truthy(w.scans-before<=3)
            T.equal(j.kills,1);T.equal(w.made,1)
        end
        for _,e in ipairs(j.squad.list) do T.equal(e.retries,nil) end
        w.peds[w.crowd]=nil;w.crowd=nil
        for t=9,20 do T.equal(step(t),"waiting") end
        T.equal(w.made,5);T.equal(w.attacks,5)
        for _,p in pairs(w.peds) do p.dead=true end
        T.equal(step(21),"complete");T.equal(j.kills,5)
    end)
end)

T.test("no creation on water or an unavailable population scan, recover when valid",function()
    simulate(5,function(w,j,step)
        w.flood=true
        for t=0,4 do T.equal(step(t),"waiting") end
        T.equal(w.made,0)
        w.flood=false;w.noScan=true
        for t=5,9 do T.equal(step(t),"waiting") end
        T.equal(w.made,0);T.truthy(w.scans>0)
        w.noScan=false
        for t=10,24 do step(t) end
        T.equal(w.attacks,5);T.equal(w.made,5)
    end)
end)

T.test("last survivor retains marker ID, repairs drift, reports height and never duplicates",function()
    simulate(5,function(w,j,step)
        for t=0,9 do step(t) end
        local last=j.squad.list[2]
        T.equal(last.blip,2)
        for h,p in pairs(w.peds) do p.dead=h~=last.h end
        T.equal(step(10),"waiting");T.equal(j.kills,4)
        local p=w.peds[last.h]
        p.x,p.y,p.z=135,210,10
        local x,y,z=0,0,0
        local moved,removed,created=0,0,0
        local function game(n,s,id,a,b,c)
            if n=="MAP::DOES_BLIP_EXIST" then return true end
            if n=="MAP::GET_BLIP_COORDS" then return x,y,z end
            if n=="MAP::SET_BLIP_COORDS" then
                T.equal(id,2);moved+=1
                if moved==1 then x,y,z=a,b,c end
            end
            if n=="MAP::_BLIP_SET_ATTACHED_ENTITY" then return 999 end
        end
        local function mark(h) T.equal(h,last.h);created+=1;return 51 end
        local function off(id) T.equal(id,2);removed+=1 end
        local function locate(t)
            return Z.locate(j,t,crew,game,mark,off,120,210,4,function(dx) return dx>0 and "东" or "西" end)
        end
        T.equal(locate(10),"最后一只在东 15 米，高 6 米")
        T.equal(moved,1);T.equal(created,0)
        p.x,p.z=100,0
        T.equal(locate(10.5),"最后一只在东 15 米，高 6 米")
        T.equal(locate(11),"最后一只在西 20 米，低 4 米")
        T.equal(removed,1);T.equal(created,1);T.equal(last.blip,51)
        T.equal(w.made,5);T.equal(w.attacks,5)
        p.dead=true
        T.equal(step(12),"complete");T.equal(locate(12),nil)
    end)
end)

T.test("unresolved final slot gives no phantom location, missing blip is recreated",function()
    simulate(5,function(w,j,step)
        for t=0,7 do step(t) end
        for _,p in pairs(w.peds) do p.dead=true end
        step(8)
        local e=j.squad.list[5]
        local function locate(t)
            return Z.locate(j,t,crew,function(n)
                if n=="MAP::DOES_BLIP_EXIST" then return false end
            end,function(h) T.equal(h,e.h);return 77 end,function() error("removing absent blip") end,
                0,0,0,function() return "东" end)
        end
        T.equal(locate(8),"正在寻找最后一只丧尸")
        step(9);T.truthy(locate(9):find("东")~=nil)
        T.equal(e.blip,77);T.equal(w.made,5)
    end)
end)
