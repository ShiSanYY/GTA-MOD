-- Based on The Contractor by ZazaTsar, copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem. GPL-3.0-only, see app/licenses.
-- The original GFX protocol and render target lifecycle with prebuilt Chinese bands.
local art=require("wuming_art")
local Surface={}
function Surface.new(host)
    local call=host.native.call
    local id,entity,previous
    local desired,shown,queue,index,delay,live,age=nil,nil,{},1,0,false,0
    local self={}
    local function send(s) host.log("drug_menu: GFX "..s) end
    local function put(e,n)
        return pcall(call,"GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY","h,i32,i32->i32",e,0,n)
    end
    function self.stop()
        if not id then return end
        send("X")
        local restore=true
        if host.native.handle_valid(entity) then
            local ok,current=pcall(call,"HUD::_GET_ENTITY_RENDER_TARGET_ID","h,i32->i32",entity,0)
            restore=ok and (current~=id or put(entity,previous))
        end
        if restore then pcall(call,"GRAPHICS::_DEALLOCATE_RENDER_TARGET","i32->",id)
        else host.log("[Wuming] target release deferred: restore refused") end
        id,entity,previous,shown,desired=nil,nil,nil,nil,nil
        index,delay,live,age=1,0,false,0
        table.clear(queue)
    end
    function self.start(e)
        if id and e==entity then return true end
        self.stop()
        if not e or not host.native.handle_valid(e) then return false end
        local old=call("HUD::_GET_ENTITY_RENDER_TARGET_ID","h,i32->i32",e,0)
        if type(old)~="number" or old<0 then return false end
        local target=call("GRAPHICS::_ALLOCATE_RENDER_TARGET","i32,i32,i32,b->i32",690,1206,28,false)
        if type(target)~="number" or target<0 or target==old then return false end
        id,entity,previous=target,e,old
        if not put(e,target) then self.stop();return false end
        host.log("[Wuming] phone surface "..id.." prior="..old)
        return true
    end
    local function enqueue(view)
        local count=0
        local function append(band)
            for _,line in ipairs(band) do
                if count==30 then table.insert(queue,"E");count=0 end
                if count==0 then
                    table.insert(queue,"B "..id.." 0 -1 -1 1")
                    table.insert(queue,"P 0 FEE7DFDA875924C4 0000000082079169 0.5 0.5 0.5 0.5")
                end
                table.insert(queue,line);count+=1
            end
        end
        if not shown then append(art.top) end
        if not shown or shown.offer~=view.offer then append(art["offer"..view.offer]) end
        if not shown or shown.button~=view.button then append(art[view.button]) end
        if not shown or age>8 then append(art.bottom) end
        if count>0 then table.insert(queue,"E") end
        shown=view
    end
    function self.step(dt,offer,button)
        if not id then return false end
        age+=dt
        if delay>0 then delay-=1;return false end
        if live then send("X");live=false;return false end
        if index>#queue then
            if shown and shown.offer==offer and shown.button==button and age<=8 then return true end
            table.clear(queue);index=1
            desired={offer=offer,button=button}
            enqueue(desired)
        end
        for _=1,10 do
            local line=queue[index]
            if not line then break end
            send(line);index+=1
            if line=="E" then delay=2;live=true;age=0;break end
        end
        return false
    end
    return self
end
return Surface
