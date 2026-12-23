local T=require("vise_test")
local app=require("wuming_app")
local function rig()
    local r={messages={},who=0x072B3FF4,visible=true,token=0,id=7,issued=0,selected=1,markers={},polls=0,gen=1}
    local function native(k,s,...)
        local a={...}
        if k=="DLC::GET_IS_LOADING_SCREEN_ACTIVE" or k=="ENTITY::IS_ENTITY_DEAD" then return false
        elseif k=="STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS" then return r.switch==true
        elseif k=="CAMERA::IS_SCREEN_FADED_IN" or k=="PLAYER::IS_PLAYER_PLAYING" or k=="ENTITY::DOES_ENTITY_EXIST" then return true
        elseif k=="PLAYER::GET_PLAYER_INDEX" then return 0
        elseif k=="PLAYER::_GET_PLAYER_CHARACTER_HASH" then return r.who
        elseif k=="PLAYER::PLAYER_PED_ID" then return "hero"
        elseif k=="PED::IS_PED_IN_ANY_VEHICLE" then return r.car==true
        elseif k=="PED::IS_PED_ON_FOOT" then return not r.car
        elseif k=="PED::IS_PED_RUNNING_MOBILE_PHONE_TASK" then return r.visible
        elseif k=="MOBILE::_GET_MOBILE_PHONE_STATE_FOR_PED" then return if r.visible then 9 else -1
        elseif k=="MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED" then return 55
        elseif k=="ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND" then return "wrong"
        elseif k=="ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND" then return "phone"
        elseif k=="ENTITY::GET_ENTITY_MODEL" then return if a[1]=="phone" and not r.missing then 55 else 2
        elseif k=="ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS" then assert(a[1]=="phone");return 1,2,3
        elseif k=="HUD::_GET_ENTITY_RENDER_TARGET_ID" then return r.id
        elseif k=="GRAPHICS::_ALLOCATE_RENDER_TARGET" then assert(a[1]==690 and a[2]==1206);return if r.refused then -1 else 15
        elseif k=="GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY" then assert(a[1]=="phone");r.id=a[3];return 1
        elseif k=="GRAPHICS::_DEALLOCATE_RENDER_TARGET" then assert(a[1]==15 and r.id~=15);r.freed=true
        elseif k=="MAP::BLIP_ADD_FOR_COORDS" then
            if r.noMarker then return 0 end
            r.issued+=1;r.markers[r.issued]=a[2];return r.issued
        elseif k=="MAP::DOES_BLIP_EXIST" then return r.markers[a[1]]~=nil
        elseif k=="MAP::_BLIP_OVERRIDE_COLOUR" then return true
        elseif k=="MAP::REMOVE_BLIP" then r.markers[buffer.readi32(a[1],0)]=nil
        elseif k=="PATH::GET_GPS_BLIP_ROUTE_FOUND" then return false
        else error("unexpected native "..k) end
    end
    local ph={
        app_add=function(k,l,i) assert(k=="wuming" and l=="无名" and i=="100");return 517 end,
        app_remove=function() r.removed=true end,
        app_poll=function() r.polls+=1;if r.open then r.open=false;return 517 end end,
        overlay_set=function(id,on) r.token=if on then id else 0;return true end,
        is_open=function() return r.visible end,
        screen_state=function() return {home_active=r.visible,overlay_token=r.token,native_overlay_busy=r.token~=0} end,
    }
    local menu={
        driving=function(on) r.driving=on end,
        open=function(rows,o)
            assert(rows[1]=="普通暗杀" and rows[2]=="远程狙击")
            r.options=o;r.selected=o.highlight;r.list=true;return true
        end,
        close=function() r.list=false end,
        is_open=function() return r.list end,
        highlighted=function() return r.selected end,
        update=function() local event=r.event;r.event=nil;return event,r.selected end,
    }
    app.mount({
        native={call=native,available=function() return true end,handle_valid=function(h) return h~=nil end},
        gameui={available=function() return true end,generation=function() return r.gen end,
            picture_load=function() return "100" end,phone=ph},
        joaat=function() return 123 end,
        on_tick=function(f) r.step=f end,on_unload=function(f) r.stop=f end,
        log=function(s)
            assert(#s<=255)
            table.insert(r.messages,s)
            if string.find(s,"disabled") then r.disabled=s end
            if string.find(s,"^drug_dealer: ROUT 3 ") then r.route=s;r.sent=(r.sent or 0)+1 end
        end,
    },menu)
    function r.advance(count)
        for _=1,count do
            local before=#r.messages
            r.step(.033)
            assert(not r.disabled,r.disabled)
            assert(#r.messages-before<=16)
        end
    end
    function r.show() r.open=true;r.advance(65) end
    function r.pick() r.event="picked";r.advance(1) end
    r.advance(2)
    return r
end
T.test("phone entity, anchored list, GFX batches and restore",function()
    local r=rig();r.show()
    T.equal(r.options.x,1);T.equal(r.options.z,3);T.equal(r.id,15)
    local count,active=0,false
    for _,s in ipairs(r.messages) do
        local cmd=string.match(s,"^drug_menu: GFX (.+)")
        if cmd then
            if string.sub(cmd,1,2)=="B " then assert(not active);active=true;count=0
            elseif string.sub(cmd,1,2)=="R " then assert(active and (#cmd-2)%20==0);count+=(#cmd-2)/20
            elseif cmd=="E" then assert(active and count>0 and count<=320);active=false end
        end
    end
    T.truthy(count>0 and not active)
    r.event="back";r.advance(1);T.equal(r.id,7);T.equal(r.token,0);T.truthy(r.freed);T.equal(r.sent,nil)
end)
T.test("explicit restart always requests helper path; unload clears only owned marker",function()
    local r=rig();r.show();r.pick();r.advance(70)
    T.equal(r.route,"drug_dealer: ROUT 3 2023.90 337.80 0.00");T.equal(r.markers[1],2023.9)
    r.show();r.pick();T.equal(r.sent,2);T.equal(r.issued,1)
    r.stop();T.equal(r.route,"drug_dealer: ROUT 3 off");T.equal(r.markers[1],nil);T.truthy(r.removed)
end)
T.test("Lucia in car, switch offer, replace marker",function()
    local r=rig();r.who=0xD058819F;r.car=true;r.show()
    T.truthy(r.driving);T.equal(r.options.x,nil)
    r.selected=2;r.advance(45);r.pick()
    T.equal(r.route,"drug_dealer: ROUT 3 -474.70 -167.70 0.00")
    r.show();T.equal(r.selected,2);r.selected=1;r.advance(45);r.pick()
    T.equal(r.markers[1],nil);T.equal(r.markers[2],2023.9)
end)
T.test("missing phone and rejected allocation never open a global menu",function()
    local r=rig();r.missing=true;r.show();r.advance(10);T.equal(r.token,0);T.equal(r.id,7)
    r.missing=false;r.refused=true;r.show();r.advance(10);T.equal(r.token,0);T.equal(r.options,nil)
end)
T.test("early accept and switch cannot dispatch a route",function()
    local r=rig();r.open=true;r.advance(7);r.pick();T.equal(r.sent,nil)
    r.show();r.switch=true;r.pick();T.equal(r.sent,nil);T.equal(r.id,7)
end)
T.test("foreign overlay, idle rate, phone close and generation reset",function()
    local r=rig();r.token=21;r.show();T.equal(r.token,21);T.equal(r.options,nil);T.truthy(r.polls<17)
    r.token=0;r.show();r.visible=false;r.advance(1);T.equal(r.id,7)
    r.visible=true;r.show();r.gen=2;r.advance(2);T.equal(r.token,0);T.equal(r.sent,nil)
end)
T.test("refused marker and in-car handoff leave no invisible input",function()
    local r=rig();r.noMarker=true;r.show();r.pick();T.equal(r.sent,nil);T.equal(r.token,0)
    r.show();r.car=true;r.advance(15);T.equal(r.id,7);T.equal(r.list,false)
end)
T.test("respect a replacement render target",function()
    local r=rig();r.show();r.id=45;r.stop();T.equal(r.id,45);T.equal(r.token,0)
end)
T.test("vehicle surface returns after four seconds and list still closes",function()
    local r=rig();r.car=true;r.show();r.advance(70)
    T.equal(r.id,7);T.equal(r.token,517)
    r.event="back";r.advance(1);T.equal(r.token,0);T.equal(r.sent,nil)
end)
