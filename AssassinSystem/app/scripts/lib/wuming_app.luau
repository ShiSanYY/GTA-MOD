-- Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem, GPL-3.0-only with app/licenses/ADDITIONAL-TERMS.txt.
local Surface=require("wuming_surface")
local App={}
local offers={
    {site=3352,x=2023.9,y=337.8,z=0},
    {site=524,x=-474.7,y=-167.7,z=0},
}
local rows={"普通暗杀","远程狙击"}
local function playable(call)
    if call("DLC::GET_IS_LOADING_SCREEN_ACTIVE","->b")
        or call("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS","->b")
        or not call("CAMERA::IS_SCREEN_FADED_IN","->b") then return end
    local p=call("PLAYER::GET_PLAYER_INDEX","->i32")
    if not call("PLAYER::IS_PLAYER_PLAYING","i32->b",p) then return end
    local who=call("PLAYER::_GET_PLAYER_CHARACTER_HASH","i32->u32",p)
    if who~=0x072B3FF4 and who~=0xD058819F then return end
    local ped=call("PLAYER::PLAYER_PED_ID","->h")
    if not call("ENTITY::DOES_ENTITY_EXIST","h->b",ped) or call("ENTITY::IS_ENTITY_DEAD","h->b",ped) then return end
    return who,ped
end
local function findPhone(host,ped)
    local call=host.native.call
    local model=call("MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED","h->u32",ped)
    if not model or model==0 then return end
    for _,name in ipairs({"ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND","ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND"}) do
        local e=call(name,"h->h",ped)
        if e and host.native.handle_valid(e) and call("ENTITY::GET_ENTITY_MODEL","h->u32",e)==model then return e end
    end
end
function App.mount(host,menu)
    local g=host.gameui
    local ph=g.phone
    local call=host.native.call
    local surface=Surface.new(host)
    local function log(s) host.log("[Wuming] "..s) end
    local tile,icon,session,marker,accepted,probe,generation
    local idle,disabled=0,false
    local function close(reason)
        if not session then return end
        session=nil
        pcall(menu.close)
        pcall(surface.stop)
        pcall(ph.overlay_set,tile,false)
        log("closed "..reason)
    end
    local function removeBlip(id)
        if not id or id==0 then return end
        local b=buffer.create(4)
        buffer.writei32(b,0,id)
        pcall(call,"MAP::REMOVE_BLIP","buf->",b)
    end
    local function stopRoute()
        if accepted then host.log("drug_dealer: ROUT 3 off") end
        removeBlip(marker)
        marker,accepted,probe=nil,nil,nil
    end
    local function navigate(row)
        local o=offers[row]
        local nextId
        if accepted==row and marker and call("MAP::DOES_BLIP_EXIST","i32->b",marker) then
            nextId=marker
        else
            for _,style in ipairs({host.joaat("blip_style_objective"),0x9A7FB0BF}) do
                local ok,id=pcall(call,"MAP::BLIP_ADD_FOR_COORDS","u32,v3->i32",style,o.x,o.y,o.z)
                if ok and type(id)=="number" and id~=0 then nextId=id;break end
            end
            if not nextId then log("marker refused site="..o.site);return end
            pcall(call,"MAP::_BLIP_OVERRIDE_COLOUR","i32,b,u32->b",nextId,true,0x0490DEB3)
            if nextId~=marker then removeBlip(marker) end
        end
        marker,accepted,probe=nextId,row,2
        -- The helper owns numbered satnav paths. It has no acknowledgement API.
        -- Every explicit pick issues a request, even if the marker already exists.
        host.log(string.format("drug_dealer: ROUT 3 %.2f %.2f %.2f",o.x,o.y,o.z))
        log("route requested site="..o.site.." blip="..marker)
    end
    local function checkRoute()
        probe=nil
        local exists=call("MAP::DOES_BLIP_EXIST","i32->b",marker)
        local ok,found=pcall(call,"PATH::GET_GPS_BLIP_ROUTE_FOUND","->b")
        local length=-1
        if ok and found then
            local got,n=pcall(call,"PATH::GET_GPS_BLIP_ROUTE_LENGTH","->i32")
            if got then length=n end
        end
        log("marker="..tostring(exists).." global GPS found="..tostring(ok and found).." length="..tostring(length).." helper unconfirmed")
    end
    local function register()
        if not host.native.available() or not g.available() then return end
        if not icon then
            local key,why=g.picture_load("wuming/wuming.png","wuming_mark")
            if not key and string.find(tostring(why),"already named",1,true) and host.mm3_64 then key=host.mm3_64("wuming_mark") end
            if not key or tostring(key)=="0" then log("icon unavailable "..tostring(why));return end
            icon=tostring(key)
        end
        local id,why=ph.app_add("wuming","无名",icon)
        if type(id)~="number" or id==0 then log("tile unavailable "..tostring(why));return end
        tile,generation=id,g.generation()
        idle=0
        log("tile registered "..tile)
    end
    local function open()
        local who,ped=playable(call)
        if not who or not ph.is_open() then return end
        local state=ph.screen_state()
        if not state or not state.home_active or (state.native_overlay_busy and state.overlay_token~=tile) then return end
        if not ph.overlay_set(tile,true,"无名") then return end
        session={who=who,ped=ped,elapsed=0,check=0,ready=false}
        log("open "..(if who==0x072B3FF4 then "Jason" else "Lucia"))
    end
    local function acquire(s)
        local who,ped=playable(call)
        if who~=s.who or ped~=s.ped then close("player");return end
        local car=call("PED::IS_PED_IN_ANY_VEHICLE","h,b->b",ped,false)
        local foot=call("PED::IS_PED_ON_FOOT","h->b",ped)
        if not car and not foot then close("not on foot");return end
        if s.started then
            if s.car~=car or not host.native.handle_valid(s.entity) then close("phone moved");return end
            return
        end
        local e=findPhone(host,ped)
        if not e or not surface.start(e) then
            if s.elapsed>2 then close("phone surface unavailable") end
            return
        end
        local options={highlight=accepted or 1}
        if foot and not car then
            local x,y,z=call("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS","h,v3->v3",e,0.10,0,0.0115)
            if type(z)~="number" or (x==0 and y==0 and z==0) then close("pin unavailable");return end
            options.x,options.y,options.z=x,y,z
        end
        menu.driving(car)
        local ok,why=menu.open(rows,options)
        if not ok then close("menu "..tostring(why));return end
        s.car,s.entity,s.started=car,e,true
        log(if car then "driving list" else "pinned list")
    end
    local function tick(dt)
        dt=math.clamp(dt or 0,0,0.25)
        if probe then
            probe-=dt
            if probe<=0 then checkRoute() end
        end
        idle-=dt
        if not session and idle>0 then return end
        if not tile then idle=2;register();return end
        if g.generation()~=generation then
            close("bridge reset");stopRoute();tile,icon=nil,nil;idle=0.5;return
        end
        if not session then
            idle=0.15
            if ph.app_poll(tile)==tile then open() end
            return
        end
        local s=session
        s.elapsed+=dt;s.check-=dt
        if not ph.is_open() then
            local task=call("PED::IS_PED_RUNNING_MOBILE_PHONE_TASK","h,b->b",s.ped,false)
            local state=call("MOBILE::_GET_MOBILE_PHONE_STATE_FOR_PED","h->i32",s.ped)
            if state<0 or not (task or (s.car and state==9)) then close("phone");return end
        end
        if s.check<=0 then
            s.check=if s.started then 0.35 else 0.1
            acquire(s)
            if not session then return end
        end
        if not s.started then return end
        local event,row=menu.update()
        if event=="back" then close("back");return end
        if event=="picked" then
            local who,ped=playable(call)
            local valid=s.ready and who==s.who and ped==s.ped and offers[row]~=nil and row==s.selection
            close(if valid then "accept" else "input before ready or interrupted")
            if valid then navigate(row) end
            return
        end
        if not menu.is_open() then close("list");return end
        local selected=menu.highlighted()
        if not offers[selected] then close("invalid row");return end
        if selected~=s.selection then s.selection=selected;s.ready=false end
        local button=if not accepted then "offer" elseif accepted==selected then "active" else "other"
        -- The original vehicle view is transient because it can span the windshield.
        if s.car and s.elapsed>=4 then
            surface.stop()
            return
        end
        local ready=surface.step(dt,selected,button)
        if not s.ready and ready then s.ready=true;log("phone packets sent site="..offers[selected].site) end
    end
    local function shutdown()
        close("unload");stopRoute()
        if tile then pcall(ph.app_remove,tile);tile=nil end
    end
    host.on_unload(shutdown)
    host.on_tick(function(dt)
        if disabled then return end
        local ok,why=pcall(tick,dt)
        if not ok then disabled=true;pcall(shutdown);log("disabled "..tostring(why)) end
    end)
    log("0.3.1 phone surface ready")
end
return App
