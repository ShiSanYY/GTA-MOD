local T=require("vise_test")
local mount=require("helpme_test")
local function setup()
    local r={app=311,open=true,sounds={},labels={},texts={},rows={},pressed={},logs={}}
    local p={}
    local g={phone=p}
    local host={joaat=vise.joaat,
        log=function(s) table.insert(r.logs,s) end,
        on_tick=function(fn) r.tick=fn end,
        on_unload=function(fn) r.unload=fn end,
        input={just_pressed=function() return false end,pad_just_pressed=function() return false end},
        native={call=function() return nil end,handle_valid=function() return false end},
        gameui=g,audio={play=function(a) table.insert(r.sounds,a) end},
        exports={provide=function(k,f) if k=="helpme.test" then r.query=f end end}
    }
    function p.app_add(k,t,icon,target)
        assert(k=="helpme" and t=="911" and target==2768156407)
        return r.app
    end
    function p.app_poll(id) local n=r.hit;r.hit=nil;return n end
    function p.app_remove(id) r.removed=id end
    function p.is_open() return r.open end
    function p.screen_state() return {home_active=true,focused_app_id=r.focus} end
    function p.select_watch(h,on) r.rows[h]=on or nil;return true end
    function p.select_poll(h) local n=r.pressed[h];r.pressed[h]=nil;return n end
    function p.label_watch(h,on) return true end
    function p.label_show(h,w) r.labels[h]=w;return true end
    function p.label_rows() return true end
    function g.text_override(h,t) r.texts[h]=t;return true end
    function g.text_clear(h) r.texts[h]=nil end
    function g.text_set(h,t) r.status=t;return true end
    mount(host)
    r.tick(0.03)
    r.focus=517;r.tick(0.05)
    assert(next(r.rows)==nil and next(r.texts)==nil)
    r.focus=r.app;r.hit=r.app;r.tick(0.05)
    return r
end
T.test("911 Chinese rows, foreign tile and unload",function()
    local r=setup()
    T.equal(r.texts[0xBF03BCA5],"警察")
    T.equal(r.texts[0x26806143],"消防")
    T.equal(r.status,"需要哪种救援？")
    r.open=false;r.focus=517;r.tick(0.1)
    assert(next(r.rows)==nil and next(r.texts)==nil)
    r.open=true;r.focus=r.app;r.tick(0.1)
    assert(next(r.rows)~=nil)
    r.unload()
    assert(next(r.rows)==nil and next(r.texts)==nil)
    T.equal(r.removed,311)
end)
for key,h in {fire=0x9493EF99,ems=0x6323FD41,police=0xE4985CC2} do
    T.test("request "..key.." once and retry after 60 seconds",function()
        local r=setup()
        r.tick(0.3);r.pressed[h]=1;r.tick(0.1)
        T.equal(r.sounds[#r.sounds],"helpme/"..key..".opus")
        T.equal(r.query("units")[key].phase,"load")
        T.equal(r.query("call",key),false)
        for i=1,121 do r.tick(0.5) end
        T.equal(r.query("call",key),true)
        assert(r.query("units")[key.."#1"])
        r.unload()
    end)
end

