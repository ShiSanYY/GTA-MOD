-- AssassinSystem. GPL-3.0-only. Story character temperament is distinct
-- from police heat. Never lock either character globally during a contract.
local M={}
local roles={mark=true,second=true,guard=true,post=true,reinforce=true}
local function read(call,id)
    local ok,value=pcall(call,"PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_VALUE","u32->f32",id)
    local got,condition=pcall(call,"PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_CONDITION","u32->i32",id)
    if ok and got and type(value)=="number" and value==value and math.abs(value)<math.huge
        and type(condition)=="number" and condition>=0 and condition<=3 then
        return {id=id,value=value,condition=condition}
    end
end
function M.tick(job,player,crew,call,clock)
    local ok,id=pcall(call,"PLAYER::_GET_CURRENT_PLAYER_ID","->u32")
    if not ok or (id~=0x257E5BAC and id~=0x2FE5AF54) then job.profile=nil;return end
    local now=read(call,id)
    local prev=job.profile
    job.profile=now
    if not now or not prev or prev.id~=id or prev.player~=player or clock-prev.time>0.6 then
        if now then now.time,now.player=clock,player end
        return
    end
    now.time,now.player=clock,player
    job.seenDead=job.seenDead or {}
    local credited=false
    local function check(h)
        if not h or job.seenDead[h] or not crew.exists(h) or not crew.dead(h) then return end
        job.seenDead[h]=true
        local valid,killer=pcall(call,"PED::GET_PED_SOURCE_OF_DEATH","h->h",h)
        if not valid or not killer then return end
        if killer==player then credited=true;return end
        local riding,vehicle=pcall(call,"PED::GET_VEHICLE_PED_IS_USING","h,b->h",player,false)
        if riding and killer==vehicle and crew.valid(vehicle) then
            local driving,driver=pcall(call,"VEHICLE::GET_PED_IN_VEHICLE_SEAT","h,i32->h",vehicle,-1)
            if driving and driver==player then credited=true end
        end
    end
    check(job.target)
    if job.squad then
        for _,e in ipairs(job.squad.list) do
            if e.st=="have" and e.kind=="ped" and (roles[e.role] or e.role:match("^infected%d+$")) then check(e.h) end
        end
    end
    if not credited then return end
    if prev.value~=now.value then
        pcall(call,"PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_VALUE","u32,f32->",id,prev.value)
    end
    if prev.condition~=now.condition then
        pcall(call,"PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_CONDITION","u32,i32->",id,prev.condition)
    end
    local result=read(call,id)
    if result then
        now.value,now.condition=result.value,result.condition
        vise.log(string.format("[Wuming] profile kill id=%08X before=%.3f/%d after=%.3f/%d",id,
            prev.value,prev.condition,result.value,result.condition))
    end
end
return M
