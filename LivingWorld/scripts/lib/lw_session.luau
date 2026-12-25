local groups=require("lw_catalog")
local World={}
local ZERO=string.rep("\0",16)
local function valid(h)
    return type(h)=="string" and #h==16 and h~=ZERO
end
local function finite(n)
    return type(n)=="number" and n==n and math.abs(n)<100000
end

-- GTA VI 1.0.2.1 returns a transient array, not a caller-owned flat buffer.
-- Consume the whole bounded result in this tick. A partial result could hide
-- a second marker belonging to an occupied seat.
local function nearby(api,x,y,z)
    local out=buffer.create(64)
    -- Include neighbours of the farthest selectable point, even at a height offset.
    local count=api.call("TASK::GET_SCENARIO_POINTS_IN_AREA","v3,f32,buf->i32",x,y,z,3.8,out)
    if count==0 then return {} end
    if not finite(count) or count<1 or count>128 then return nil end
    local ptr=buffer.readu32(out,0)+4294967296*buffer.readu32(out,4)
    if ptr<65536 or ptr>=2^47 or ptr%8~=0 then return nil end
    local header=api.read(ptr,40)
    if not header or buffer.len(header)~=40 or buffer.readu32(header,16)~=16
        or buffer.readu32(header,8)~=count then return nil end
    local data=api.read(ptr+40,count*16)
    if not data or buffer.len(data)~=16*count then return nil end
    local points={}
    for i=0,count-1 do
        local id=buffer.readstring(data,i*16,16)
        if valid(id) and api.call("TASK::DOES_SCENARIO_POINT_EXIST","h->b",id) then
            local px,py,pz=api.call("TASK::_SCENARIO_POINT_GET_COORDS","h,b->v3",id,true)
            if not finite(px) or not finite(py) or not finite(pz) then return nil end
            table.insert(points,{id=id,x=px,y=py,z=pz})
        end
    end
    return points
end

local function overlaps(p,q)
    local wide=p.group.wide or (q.group and q.group.wide)
    return math.abs(p.z-q.z)<.55 and (p.x-q.x)^2+(p.y-q.y)^2<(if wide then 1.2^2 else .43^2)
end

local function nativeSeat(N)
    local label=N("HUD::_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT","->str")
    if type(label)~="string" or label=="" then return false end
    local text=string.lower(label):gsub("~[^~]+~","")
    return string.find(text:gsub("%s",""),"坐下",1,true)~=nil
        or string.find(text,"%f[%a]sit%f[%A]")~=nil
        or string.find(text,"%f[%a]sitdown%f[%A]")~=nil
        or string.find(text,"%f[%a]take%s+a%s+seat%f[%A]")~=nil
end

local presets={}
local byName={}
for _,g in groups do byName[g.label]=g end
for label,binding in require("lw_choices") do
    local g=assert(byName[label],"unknown family "..label)
    assert(#binding==2 or #binding==3 and binding[2]~=binding[3],"expected one or two distinct actions")
    local rows={}
    for i=2,#binding do
        for _,row in g.actions do
            if row[1]==binding[i] then
                rows[i-1]={row[1],row[2],image="lib/lw_keys/"..binding[1].."_"..(i-1)..".png"}
                break
            end
        end
        assert(rows[i-1],"unavailable action "..label.." "..binding[i])
    end
    presets[g]=rows
end
function World.options(g) return presets[g] end

local function selectPoint(api,player,locked,relaxed,collect,available)
    local N=api.call
    local points=nearby(api,player.x,player.y,player.z)
    if not points then return nil,"bad array" end
    if #points==0 then return nil,"no points" end
    local heading=N("ENTITY::GET_ENTITY_HEADING","h->f32",player.ped)
    if not finite(heading) then return nil,"heading" end
    local fx,fy=-math.sin(heading),math.cos(heading)
    local list={}
    for _,p in points do
        -- A sleeping NPC can occupy the whole bench even outside our view.
        local kind=N("TASK::_GET_SCENARIO_TYPE_OF_POINT","h->u32",p.id)
        p.kind=kind
        p.group=groups[kind]
        if locked and locked.id~=p.id then continue end
        local dx,dy=p.x-player.x,p.y-player.y
        local dist=math.sqrt(dx*dx+dy*dy)
        local dz=math.abs(p.z-player.z)
        if dist>(if relaxed then 2.15 else 1.8) or dz>1.15 then continue end
        local facing=(dx*fx+dy*fy)/math.max(.01,dist)
        if not relaxed and not locked and dist>1.2 and facing<-.28 then continue end
        -- The stock armchair interaction uses the actual empty-handed marker.
        -- Never send a smoking or other secondary marker to TASK_USE_SCENARIO_POINT.
        if p.group==groups[0xBB88C18B] and kind~=0xBB88C18B then continue end
        if not p.group or not available(p.group,player.role) or not N("TASK::_IS_SCENARIO_POINT_ACTIVE","h->b",p.id) then continue end
        p.dir=N("TASK::_GET_SCENARIO_POINT_DIRECTION","h,b->f32",p.id,true)
        if not finite(p.dir) then continue end
        if locked and (locked.group~=p.group or math.abs(p.x-locked.x)>.12
            or math.abs(p.y-locked.y)>.12 or math.abs(p.z-locked.z)>.12
            or math.cos(p.dir-locked.dir)<.98) then continue end
        p.score=dist+dz*.4-facing*.08
        p.dist,p.side=dist,dx*fy-dy*fx
        table.insert(list,p)
    end
    table.sort(list,function(a,b)
        if a.score==b.score then return a.id<b.id end
        return a.score<b.score
    end)
    -- Budget distinct blockers, not duplicate markers for one seat.
    local occupied,free={},{}
    for _,p in list do
        local blocked=false
        for _,q in occupied do
            if overlaps(p,q) then blocked=true break end
        end
        if blocked then continue end
        for _,q in points do
            if not q.clear and overlaps(p,q) then
                local other=N("TASK::_GET_PED_USING_SCENARIO_POINT","h->h",q.id)
                if other~=player.ped and other~=ZERO then
                    table.insert(occupied,q)
                    blocked=true
                    break
                end
                q.clear=true
            end
        end
        if not blocked then
            if not collect then return p end
            local duplicate=false
            for index,slot in free do
                if (slot.x-p.x)^2+(slot.y-p.y)^2<.34^2 and math.abs(slot.z-p.z)<.45 then
                    -- Several seat types can describe one physical chair. Keep
                    -- its native sit anchor even when an offset marker is closer.
                    if p.kind==0xBB88C18B then free[index]=p end
                    duplicate=true break
                end
            end
            if not duplicate then table.insert(free,p) end
            if #free>=10 then break end
        end
        if #occupied>=8 then break end
    end
    if #free>0 then
        local best=free[1]
        table.sort(free,function(a,b)
            if a.side==b.side then return a.id<b.id end
            return a.side<b.side
        end)
        return best,nil,free
    end
    return nil,if #list==0 then "no eligible point" else "occupied"
end

local function controlledHero(N)
    local ped=N("PLAYER::PLAYER_PED_ID","->h")
    if not valid(ped) or N("ENTITY::IS_ENTITY_DEAD","h->b",ped)
        or N("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS","->b")
        or N("CAMERA::IS_SCREEN_FADING_OUT","->b")
        or N("CAMERA::IS_SCREEN_FADED_OUT","->b")
        or N("ANIMSCENE::_IS_CUTSCENE_PLAYING","->b")
        or N("VISE::_IS_MISSION_ACTIVE","->b")~=false then return nil end
    local index=N("PLAYER::GET_PLAYER_INDEX","->i32")
    local role=N("PLAYER::_GET_PLAYER_CHARACTER_HASH","i32->u32",index)
    if (role~=0x072B3FF4 and role~=0xD058819F)
        or not N("PLAYER::IS_PLAYER_PLAYING","i32->b",index) then return nil end
    return ped,role,index
end

local function playerState(N,active)
    local ped,role,index=controlledHero(N)
    if not ped then return nil end
    if N("PLAYER::IS_PLAYER_FREE_AIMING","i32->b",index)
        or N("PLAYER::IS_PLAYER_BEING_ARRESTED","h,b->b",ped,false)
        or N("PED::IS_PED_IN_ANY_VEHICLE","h,b,b,b->b",ped,false,false,false)
        or N("PED::IS_PED_SWIMMING","h->b",ped)
        or N("PED::IS_PED_RAGDOLL","h->b",ped)
        or N("PED::IS_PED_FALLING","h->b",ped)
        or N("PED::IS_PED_SHOOTING","h->b",ped) then return nil,"interrupt" end
    local onFoot=N("PED::IS_PED_ON_FOOT","h->b",ped)
    if onFoot and N("PED::IS_PED_USING_ACTION_MODE","h->b",ped) then
        N("PED::SET_PED_USING_ACTION_MODE","h,b,i32->",ped,false,-1)
    end
    if N("PLAYER::GET_PLAYER_WANTED_LEVEL","h->i32",ped)~=0
        or N("PED::IS_PED_IN_COMBAT","h,h->b",ped,ZERO) then return nil,"interrupt" end
    if not active and (not onFoot or N("PED::IS_PED_RUNNING_MOBILE_PHONE_TASK","h,b->b",ped,false)
        or N("TASK::PED_HAS_USE_SCENARIO_TASK","h->b",ped)
        or N("PED::IS_PED_USING_ANY_SCENARIO","h,b->b",ped,false)) then return nil end
    local x,y,z=N("ENTITY::GET_ENTITY_COORDS","h,b->v3",ped,true)
    local hp=N("ENTITY::GET_ENTITY_HEALTH","h->i32",ped)
    if not finite(x) or not finite(y) or not finite(z) or not finite(hp) or hp<=0 then return nil end
    return {ped=ped,role=role,x=x,y=y,z=z,hp=hp}
end

function World.new(api)
    local N,close=api.call,api.hide
    local point,owner,pose,pending,selected,trigger
    local slots,slot,asset,briefUntil,nearSince,started,briefExit
    local mode,busy="idle",false
    local time,nextScan,deadline,nextCheck=0,0,0,0
    local warned=false
    local skipped={}
    local function key(role,g,id)
        return string.format("%08X/%s/%08X",role,g.label,id)
    end
    local function available(g,role)
        local rows=(api.options or World.options)(g)
        if not rows or not next(skipped) then return rows end
        local out={}
        for i,row in rows do
            if not skipped[key(role,g,row[2])] then out[i]=row end
        end
        if next(out) then return out end
        return nil
    end
    local function owns()
        return owner~=nil and pose~=nil and N("PLAYER::PLAYER_PED_ID","->h")==owner.ped
            and N("PED::IS_PED_USING_SCENARIO_HASH","h,u32->b",owner.ped,pose)
    end
    local function leave()
        if not owner or not pose then return end
        -- Unload and wuming.job may run before the next playerState check.
        local ped,role=controlledHero(N)
        if owner.ped~=ped or owner.role~=role or not owns()
            or N("TASK::IS_PED_EXITING_SCENARIO","h,b->b",ped,false) then return end
        N("PED::SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT","h->",owner.ped)
        N("TASK::CLEAR_PED_TASKS","h,b,b->",owner.ped,false,false)
    end
    local function releaseAsset()
        if not asset then return end
        local id=asset
        asset=nil
        N("STREAMING::_REMOVE_SCENARIO_ASSET","i32->",id)
    end
    local function reset(reason,release)
        if mode~="idle" or pending then api.log("end "..reason.." from "..mode) end
        close()
        trigger=nil
        if release then leave() end
        releaseAsset()
        slots,slot,briefUntil,nearSince,started=nil,nil,nil,nil,nil
        point,owner,pose,pending,selected=nil,nil,nil,nil,nil
        mode="idle"
        nextScan=time+.35
    end
    local function probe(player,lock,relaxed,collect)
        local p,why,options=selectPoint(api,player,lock,relaxed,collect,available)
        if why=="bad array" and not warned then
            api.log("incomplete scenario point array, skipped")
            warned=true
        end
        return p,why,options
    end
    local function issue(player)
        local choice=pending
        local p=probe(player,point,true)
        if not p or N("TASK::PED_HAS_USE_SCENARIO_TASK","h->b",player.ped)
            or not N("PED::IS_PED_ON_FOOT","h->b",player.ped)
            or N("PED::IS_PED_RUNNING_MOBILE_PHONE_TASK","h,b->b",player.ped,false)
            or N("PED::IS_PED_USING_ANY_SCENARIO","h,b->b",player.ped,false) then
            reset("point or player busy",false) return
        end
        close()
        point,owner,pose,pending=p,player,choice[2],nil
        mode,deadline,nextCheck="entering",time+10,time+.25
        started,nearSince,briefExit=time,nil,false
        api.log(string.format("start %08X %s %s %08X xyz=%.2f %.2f %.2f",player.role,p.group.label,choice[1],pose,p.x,p.y,p.z))
        if pose==0xBB88C18B and p.kind==pose then
            -- Original 0xB31CD723 uses the marker itself for the player.
            N("TASK::TASK_USE_SCENARIO_POINT","h,h,i32,i32,b,b,u32,b,f32,b,b->",
                player.ped,p.id,0,-1,true,false,0,false,-1,false,false)
            return
        end
        -- Same position/heading as the marker, native approach and intro. No warp.
        N("TASK::TASK_START_SCENARIO_AT_POSITION","h,u32,v3,f32,i32,b,b,u32,f32,b->",
            player.ped,pose,p.x,p.y,p.z,p.dir,-1,true,false,0,0,false)
    end
    local function load(player)
        if N("STREAMING::_HAS_SCENARIO_TYPE_LOADED","i32,b->b",asset,false) then
            api.log(string.format("loaded %08X",pending[2]))
            issue(player)
        elseif time>=deadline then reset("load timeout",false) end
    end
    local function start(player,choice)
        releaseAsset()
        pose,briefUntil,pending,selected=nil,nil,choice,choice[2]
        -- These two specific table-bench poses are empty-handed. Never pass an
        -- arbitrary map marker (which could include food or drink) to a task.
        local request=N("STREAMING::_REQUEST_SCENARIO_TYPE_FOR_PED","h,u32,i32,i32->i32",player.ped,choice[2],9,0)
        if not request or request==0 or request==-1 then
            if choice[2]==0x729E8342 and (point.kind==0xA6268CB2 or point.kind==0x695765E2) then
                pending={choice[1],point.kind}
            end
            api.log(string.format("preload unavailable %s for %08X, direct %08X",tostring(request),choice[2],pending[2]))
            -- No task has been sent. Use the 0.1.0 path once, with all the
            -- same player/occupancy checks and no asset to release.
            issue(player)
            return
        end
        asset,mode,deadline=request,"loading",time+4
        load(player)
    end
    local function interact(player,pick)
        local rows=available(point.group,player.role)
        if not rows then reset("no choices",true) return end
        api.show(point,rows)
        local choice=rows[pick]
        if not choice then return end
        close()
        trigger=pick
        start(player,choice)
    end
    local function ended(player)
        if not N("PED::IS_PED_USING_ANY_SCENARIO","h,b->b",player.ped,false)
            and not N("TASK::PED_HAS_USE_SCENARIO_TASK","h->b",player.ped)
            and probe(player,point,true) then
            local id=key(player.role,point.group,selected)
            skipped[id]=true
            api.log("skip brief native exit "..id)
        end
        reset("native exit",false)
    end
    local function tick(dt)
        if dt<=0 or busy then
            if busy and point then reset("job",true) end
            return
        end
        time+=math.min(dt,.25)
        local pick=api.choice()
        if mode=="idle" and not point and time<nextScan and not pick then return end
        if N("MISC::_GET_PAUSE_STATE_FLAGS","->b") then time-=math.min(dt,.25) close() return end
        local player,reason=playerState(N,mode~="idle")
        if not player or (owner and (owner.ped~=player.ped or owner.role~=player.role)) then
            reset("player unavailable",reason=="interrupt") return
        end
        if owner and (player.hp<owner.hp or (player.x-owner.x)^2+(player.y-owner.y)^2+(player.z-owner.z)^2>25) then
            reset("damage or teleport",true) return
        end
        if owner then owner.hp=player.hp end
        if (mode=="idle" or mode=="loading") and nativeSeat(N) then
            reset("native sit",false)
            return
        end
        local cancel=api.cancel()
        if mode=="idle" then
            -- A key can only operate the point already shown. The final issue
            -- rechecks its coordinates and occupancy even after streaming.
            if point and pick and not cancel and not api.moving() then interact(player,pick) return end
            local step=api.cycle()
            if point and step and #slots>1 then
                slot=(slot-1+step)%#slots+1
                point=slots[slot]
                nextScan=time+1.5
            elseif time>=nextScan or not point then
                nextScan=time+.32
                local p,_,free=probe(player,nil,false,true)
                if not p then reset("no target",false) return end
                point,owner,slots,slot=p,player,free,table.find(free,p)
            end
            interact(player,nil)
            return
        end
        if api.moving() or cancel then
            reset(if cancel then "cancel" else "movement",true)
            return
        end
        if mode=="loading" then load(player) return end
        if mode=="active" and pick and pick==trigger then reset("exit",true) return end
        if time>=nextCheck then
            nextCheck=time+(if mode=="active" then .55 else .23)
            if not probe(player,point,true) then reset("lost or occupied",true) return end
        end
        if mode=="entering" then
            local dist=math.sqrt((player.x-point.x)^2+(player.y-point.y)^2)
            local height=math.abs(player.z-point.z)
            local matched=owns()
            local active=matched and N("TASK::IS_PED_ACTIVE_IN_SCENARIO","h,b->b",player.ped,false)
            local near=matched and dist<.78 and height<=1.15
            if nearSince and not matched then ended(player) return end
            if near then nearSince=nearSince or time else nearSince=nil end
            local stable=nearSince and time-nearSince>=1.25
                and N("TASK::PED_HAS_USE_SCENARIO_TASK","h->b",player.ped)
                and N("PED::IS_PED_USING_ANY_SCENARIO","h,b->b",player.ped,false)
            if near and (active or stable) then
                mode,briefUntil="active",time+3
                api.log(string.format("active %08X after %.1fs dist=%.2f dz=%.2f flag=%s",
                    pose,time-started,dist,height,tostring(active)))
            elseif time>=deadline then
                api.log(string.format("entry check %08X dist=%.2f dz=%.2f match=%s flag=%s",
                    pose,dist,height,tostring(matched),tostring(active)))
                reset("entry timeout",not near)
            end
        elseif not owns() then
            if briefExit or (briefUntil and time<briefUntil) then ended(player) else reset("native exit",false) end
        elseif N("TASK::IS_PED_EXITING_SCENARIO","h,b->b",player.ped,false) then
            if briefUntil and time<briefUntil then briefExit=true end
            close()
        else
            briefExit=false
            if briefUntil and time>=briefUntil then briefUntil=nil end
        end
    end
    return {tick=tick,job=function(on) busy=on==true end,stop=function() reset("unload",true) end}
end
return World
