-- 生化泄露, AssassinSystem. GPL-3.0-only with additional terms.
-- Arcade model IDs, combat attributes and blip attachment based on Leonida Undead
-- (c) 2026 ssyst3mfr, MIT. See licenses/Leonida-Undead.txt.
local Z={}
-- arcadegamesurvivor, selection table and func_051555. Preserve the
-- model/outfit relationship; the separate ag_pag_m_00 is not a BEUZ model.
local looks={
    {"0x45AB7E764CE674A0",0x8D59C119},
    {"0x45AB7E764CE674A0",0xCBD919BD},
    {"0xCF33E8150110E5C8",0x202579E6},
    {"0xCF33E8150110E5C8",0x22B1C9C3},
    {"0xCF33E8150110E5C8",0x5E7A768A},
    {"0xCF33E8150110E5C8",0xAD0393A0},
    {"0xCF33E8150110E5C8",0xC7A048D9},
    {"0xCF33E8150110E5C8",0xD946EC26},
    {"0xFBC06C02C6060292",0x0DA9B351},
    {"0xFBC06C02C6060292",0x202579E6},
    {"0xFBC06C02C6060292",0x22B1C9C3},
    {"0xFBC06C02C6060292",0x242D9FFF},
    {"0xFBC06C02C6060292",0x41FFBD95},
    {"0xFBC06C02C6060292",0x4C38D207},
    {"0xFBC06C02C6060292",0x5E7A768A},
    {"0xFBC06C02C6060292",0x6B3F5ADD},
    {"0xFBC06C02C6060292",0x7F38D614},
    {"0xFBC06C02C6060292",0x9303FDAA},
    {"0xFBC06C02C6060292",0xAD0393A0},
    {"0xFBC06C02C6060292",0xC420DF8A},
    {"0xFBC06C02C6060292",0xC4C20DE5},
    {"0xFBC06C02C6060292",0xC7A048D9},
    {"0xFBC06C02C6060292",0xD593AF88},
    {"0xFBC06C02C6060292",0xD946EC26},
    {"0xFBC06C02C6060292",0xE42E2409},
    {"0xFBC06C02C6060292",0xF0F96653},
}
-- Keep the Contractor route. The short-range mesh is advisory, as in
-- crew.ground: one bad query cannot veto a wave or change the destination.
local infectedModels={}
for _,look in ipairs(looks) do infectedModels[look[1]]=true end
local function point(job,crew,list,angle,index)
    for attempt=0,3 do
        local a=angle+2.399963*(index+attempt*17)
        local r=if attempt==3 then 4 else 7+((index*7+attempt*5)%23)
        local x,y=job.x+r*math.cos(a),job.y+r*math.sin(a)
        local u,v,w=crew.ground(x,y,job.z,6)
        if (u-job.x)^2+(v-job.y)^2<=30^2 and math.abs(w-job.z)<6
            and crew.spread(u,v,w,list,3) and not crew.water(u,v,w) then
            return u,v,w
        end
    end
    -- Only a seed. The queue checks dry ground and occupancy before creation.
    local a=angle+index*2.399963
    return job.x+1.5*math.cos(a),job.y+1.5*math.sin(a),job.z
end
function Z.start(job,crew,call)
    local sq=crew.squad(false)
    local site={x=job.x,y=job.y,z=job.z}
    local pool=table.clone(looks)
    local angle=math.random()*math.pi*2
    crew.collision(job.x,job.y,job.z)
    for i=1,job.count do
        local x,y,z=point(job,crew,sq.list,angle,i)
        local look=table.remove(pool,math.random(#pool))
        local e=sq:add("ped","infected"..i,look[1],x,y,z,math.random(0,359))
        e.site=site
        e.outfit,e.removeOnClear,e.land,e.trackSpawn=look[2],true,true,true
        -- Apply as soon as this async creation resolves, before outfit and AI.
        e.ready=function(h)
            e.protected=pcall(call,"ENTITY::SET_ENTITY_ONLY_DAMAGED_BY_PLAYER","h,b->",h,true)
            vise.log("[Wuming] player-only "..e.role.." applied="..tostring(e.protected))
        end
    end
    job.squad,job.kills=sq,0
    vise.log(string.format("[Wuming] outbreak queued=%d original site %.1f %.1f %.1f",job.count,job.x,job.y,job.z))
    return "ready"
end

local function engage(call,h,player)
    return pcall(call,"TASK::TASK_COMBAT_PED","h,h,u32,i32,i32,i32->",h,player,0,0,0,0)
end

local markers=require("contractor_crew")
local function activate(e,call,player,mark)
    local h=e.h
    local applied,rc=pcall(call,"PED::_SET_PRESET_OUTFIT_FOR_PED","h,u32->b",h,e.outfit)
    e.verify=true
    vise.log(string.format("[Wuming] outfit request %s %08X %s",e.role,e.outfit,tostring(applied and rc)))
    pcall(call,"PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS","h,b->",h,true)
    pcall(call,"PED::SET_PED_KEEP_TASK","h,b->",h,true)
    for _,attr in ipairs({7,23,43,8}) do
        pcall(call,"PED::SET_PED_COMBAT_ATTRIBUTES","h,i32,b->",h,attr,attr~=8)
    end
    pcall(call,"PED::SET_PED_FLEE_ATTRIBUTES","h,i32,b->",h,0,false)
    if not engage(call,h,player) then return false end
    markers.attach_marker(e,call,mark)
    vise.log("[Wuming] outbreak active "..e.role.." "..e.model)
    return true
end

local function unmark(e,off)
    if e.blip then off(e.blip);e.blip=nil end
end
-- Once only one target remains, distinguish a pending create from a living
-- ped. Repair its marker without spawning another ped or changing its AI.
function Z.locate(job,clock,crew,call,mark,off,px,py,pz,compass)
    if job.count-job.kills~=1 then return nil end
    local last
    for _,e in ipairs(job.squad.list) do
        if not e.down then last=e;break end
    end
    if not last or not last.focus or last.st~="have" then return "正在寻找最后一只丧尸" end
    if clock<(last.locateAt or 0) then return last.hint end
    last.locateAt=clock+1
    local x,y,z=crew.pos(last.h)
    if not x then last.hint="正在定位最后一只丧尸";return last.hint end
    local state=markers.repair_marker(last,clock,call,mark,off,x,y,z)
    local dx,dy,dz=x-px,y-py,z-pz
    local range=math.sqrt(dx*dx+dy*dy)
    local dir=if range<1 then "身旁" else compass(dx,dy)
    local level=if math.abs(dz)<3 then "" else string.format("，%s %d 米",dz>0 and "高" or "低",math.floor(math.abs(dz)+0.5))
    last.hint=string.format("最后一只在%s %d 米%s",dir,math.floor(range+0.5),level)
    if clock>=(last.reportAt or 0) or state~=last.markState then
        local ok,fighting=pcall(call,"PED::IS_PED_IN_COMBAT","h,h->b",last.h,last.focus)
        vise.log(string.format("[Wuming] survivor %s xyz=%.1f %.1f %.1f distance=%.1f dz=%.1f marker=%s combat=%s",
            last.role,x,y,z,range,dz,state,tostring(ok and crew.yes(fighting))))
        last.reportAt=clock+5
        last.markState=state
    end
    return last.hint
end

-- One fixed evacuation zone from acceptance, plus local reactions around
-- infected who chase the player beyond its boundary. Never move the zone
-- to the player's location or to an individual moving map marker.
local RANGE,ZONE=30,200
local NO_VEHICLE=string.rep("\0",16)
local function evacuate(call,h,site,retry)
    -- 0x0CC349BF.cs:890 (scenario exit), stalledwatercraft.cs:1215
    -- (unblock), clublaunchparty.cs:27133 (extended coordinate flee).
    if retry then pcall(call,"PED::_UNBLOCK_PED_FLEE_TASK","h->",h) end
    pcall(call,"PED::SET_PED_SHOULD_PLAY_FLEE_SCENARIO_EXIT","h,v3,b->",h,site.x,site.y,site.z,true)
    local ok=pcall(call,"TASK::_TASK_FLEE_COORD_ADVANCED","h,v3,i32,u64,f32,i32,h->",
        h,site.x,site.y,site.z,8,0,ZONE+15,-1,NO_VEHICLE)
    if ok then return true end
    return pcall(call,"TASK::TASK_FLEE_COORD","h,v3,i32,i32->",h,site.x,site.y,site.z,8,0)
end
local function nearby(call,crew,center,people)
    local made,set=pcall(call,"ITEMSETS::CREATE_ITEMSET","b->i32",true)
    if not made or type(set)~="number" or set<0 then return false end
    local success=pcall(function()
        call("ENTITY::_GET_ENTITIES_NEAR_POINT","v3,f32,i32,i32->i32",
            center.x,center.y,center.z,center.radius or RANGE+center.extent,set,1)
        local count=call("ITEMSETS::GET_ITEMSET_SIZE","i32->i32",set)
        for i=0,count-1 do
            local item=call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET","i32,i32->i32",i,set)
            if crew.yes(call("MISC::_DOES_ITEM_HAVE_VALID_BASE","i32->b",item)) then
                local h=call("MISC::_GET_ENTITY_FROM_ITEM","i32->h",item)
                if h then people[h]=true end
            end
        end
    end)
    pcall(call,"ITEMSETS::DESTROY_ITEMSET","i32->",set)
    return success
end
local function distance2(s,x,y,z)
    return (x-s.x)^2+(y-s.y)^2+(z-s.z)^2
end
function Z.begin_evacuation(job,clock,player,crew,call)
    if job.evac then return end
    job.evac={x=job.x,y=job.y,z=job.z,radius=ZONE}
    vise.log(string.format("[Wuming] evacuation start radius=%d center=%.1f %.1f %.1f",ZONE,job.x,job.y,job.z))
    Z.panic(job,clock,player,crew,call)
end

function Z.panic(job,clock,player,crew,call)
    if clock<(job.scanAt or 0) then return end
    local site,sq=job.evac,job.squad
    local sources,centers,people={},{},{}
    for _,e in ipairs(sq and sq.list or {}) do
        if not e.focus or e.down then continue end
        local x,y,z=crew.pos(e.h)
        if not x then continue end
        local source={x=x,y=y,z=z,h=e.h,extent=0}
        table.insert(sources,source)
        if site and distance2(site,x,y,z)<=(ZONE-RANGE)^2 then continue end
        local covered=false
        for _,c in ipairs(centers) do
            local d2=distance2(c,x,y,z)
            if d2<=35^2 then
                c.extent=math.max(c.extent,math.sqrt(d2))
                covered=true
                break
            end
        end
        if not covered then table.insert(centers,source) end
    end
    if site then table.insert(centers,site) end
    if #centers==0 then return end
    job.scanAt=clock+(site and 0.9 or 0.65)
    job.reactions=job.reactions or {}
    for h,r in pairs(job.reactions) do
        if clock-r.last>6 then job.reactions[h]=nil end
    end
    for _,c in ipairs(centers) do
        if not nearby(call,crew,c,people) and not job.scanError then
            vise.log("[Wuming] panic itemset unavailable")
            job.scanError=true
        end
    end
    local orders,cops,running,fighting,retries,stuck=0,0,0,0,0,0
    local partner
    if site then
        local ok,p=pcall(call,"PLAYER::_GET_PARTNER_PED","->h")
        if ok then partner=p end
    end
    for h in pairs(people) do
        if h==player or h==partner or (sq and sq.claimed[h]) then continue end
        local r=job.reactions[h]
        if r and clock<r.check then continue end
        if not crew.exists(h) or crew.dead(h) then continue end
        local x,y,z=crew.pos(h)
        if not x then continue end
        local source,best=nil,RANGE^2
        for _,s in ipairs(sources) do
            local d=distance2(s,x,y,z)
            if d<=best then source,best=s,d end
        end
        local inside=site and distance2(site,x,y,z)<=ZONE^2
        if not inside and not source then continue end
        local function flag(name)
            local ok,v=pcall(call,name,"h->b",h)
            return ok and crew.yes(v)
        end
        -- A newly made zombie can exist before the async loader claims its
        -- handle. Never send an unclaimed BEUZ actor fleeing from the wave.
        local got,model=pcall(call,"ENTITY::GET_ENTITY_MODEL","h->u64",h)
        if got and type(model)=="string" and infectedModels[model] then continue end
        if flag("PED::IS_PED_A_PLAYER") or not flag("PED::IS_PED_HUMAN") then continue end
        local cop=flag("PED::_IS_PED_A_COP")
        local fleeing=flag("PED::IS_PED_FLEEING")
        local active=false
        if cop and source and not fleeing then
            local target=source.h
            if r and r.target then
                for _,s in ipairs(sources) do if s.h==r.target then target=s.h;break end end
            end
            local ok,value=pcall(call,"PED::IS_PED_IN_COMBAT","h,h->b",h,target)
            active=ok and crew.yes(value)
        end
        if not r then
            r={attempts=0}
            job.reactions[h]=r
        end
        r.last=clock
        -- Some scenario peds report fleeing while remaining at the same
        -- seat. Give the native exit animation time, then retry if stationary.
        if inside and fleeing then
            if not r.anchor or distance2(r.anchor,x,y,z)>1 then
                r.anchor={x=x,y=y,z=z,at=clock}
            elseif clock-r.anchor.at>=4 then
                fleeing=false
                stuck+=1
                r.attempts=math.max(1,r.attempts)
            end
        end
        if not fleeing then r.anchor=nil end
        if fleeing or active then
            if not r.confirmed then
                if fleeing then running+=1 else fighting+=1 end
            end
            r.confirmed,r.check=true,clock+1.25
            r.attempts=0
            continue
        end
        r.confirmed=false
        local ok
        if cop and source and r.attempts>0 then
            -- If dispatch ignored the first flee order, let the cop fight
            -- a living zombie, never the player. Do not change wanted status.
            ok=engage(call,h,source.h)
            r.target=source.h
            cops+=1
        elseif inside then
            ok=evacuate(call,h,site,r.attempts>0)
            if r.attempts>0 then retries+=1 else orders+=1 end
        elseif r.attempts%2==1 then
            ok=pcall(call,"TASK::TASK_FLEE_COORD","h,v3,i32,i32->",h,source.x,source.y,source.z,8,0)
            retries+=1
        else
            ok=pcall(call,"TASK::TASK_FLEE_PED","h,h,i32,i32->",h,source.h,r.attempts==0 and 5 or 8,0)
            orders+=1
        end
        if not ok and not job.orderError then
            job.orderError=true
            vise.log("[Wuming] panic native request failed")
        end
        r.attempts+=1
        r.check=clock+(r.attempts==1 and 1.25 or 2.5)
    end
    if orders+cops+running+fighting+retries>0 then
        vise.log(string.format("[Wuming] panic flee=%d retry=%d policeAttack=%d fleeingConfirmed=%d combatConfirmed=%d stuck=%d",
            orders,retries,cops,running,fighting,stuck))
    end
end
function Z.clear(job,off)
    job.evac,job.reactions,job.scanAt=nil,nil,nil
    if job.squad then
        for _,e in ipairs(job.squad.list) do unmark(e,off) end
    end
end

-- The main loop advances the squad once every 200 ms. A missing ped is never
-- a kill. Pending spawns stay in the denominator even if all visible peds die.
function Z.poll(job,clock,player,crew,call,mark,off)
    for _,e in ipairs(job.squad.list) do
        if e.st=="failed" then
            if (e.retries or 0)>=2 then
                vise.log("[Wuming] exhausted "..e.role.." kills="..job.kills)
                return "failed"
            end
            e.retries=(e.retries or 0)+1
            if e.late then
                job.squad:retry_missing(e,clock)
                local ox,oy=e.x,e.y
                local phase=math.atan2(oy-job.y,ox-job.x)+math.pi
                for i=0,7 do
                    local a=phase+i*0.71
                    local x,y,z=crew.ground(job.x+18*math.cos(a),job.y+18*math.sin(a),job.z,5)
                    if (x-ox)^2+(y-oy)^2>14^2 and (x-job.x)^2+(y-job.y)^2<=30^2
                        and crew.spread(x,y,z,job.squad.list,4) and not crew.water(x,y,z) then
                        e.x,e.y,e.z=x,y,z
                        break
                    end
                end
                crew.collision(e.x,e.y,e.z)
            else
                e.st,e.t="load",nil
            end
            vise.log("[Wuming] retry "..e.role.." attempt="..e.retries.." kills="..job.kills)
        end
        if e.st=="have" and not e.down then
            if not crew.exists(e.h) then return "lost" end
            if not e.protected then return "failed" end
            if crew.dead(e.h) then
                e.down=true
                unmark(e,off)
                job.kills+=1
                vise.log("[Wuming] outbreak kills="..job.kills.."/"..job.count.." down="..e.role)
            elseif not e.focus then
                if not activate(e,call,player,mark) then return "failed" end
                e.focus,e.check=player,clock+2.5
            elseif clock>=e.check or player~=e.focus then
                if e.verify then
                    e.verify=nil
                    local ok,actual=pcall(call,"PED::_GET_EQUIPPED_OUTFIT_FOR_PED","h->u32",e.h)
                    vise.log("[Wuming] outfit readback "..e.role.." match="..tostring(ok and actual==e.outfit).." actual="..tostring(actual))
                end
                e.check=clock+2.5
                local ok,fighting=pcall(call,"PED::IS_PED_IN_COMBAT","h,h->b",e.h,player)
                if player~=e.focus or (ok and not crew.yes(fighting)) then
                    if not engage(call,e.h,player) then return "failed" end
                    e.focus=player
                end
            end
        end
    end
    return if job.kills==job.count then "complete" else "waiting"
end
return Z
