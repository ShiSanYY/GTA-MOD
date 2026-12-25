local T=require("vise_test")
local function setup()
    local keys,api,draws={},{},{}
    local function down(k) return keys[k]==true end
    local hud=require("lw_hud").new(api,{is_down=down,pad_is_down=down,pad_axis=function() return 0 end},
        {on_hud=function(cb) api.render=cb end,draw_image=function(...) table.insert(draws,{...}) end})
    return hud,keys,api,draws
end
T.test("U and O are edge-triggered, ignore simultaneous presses, WS and F do not pick",function()
    local hud,k,api=setup()
    k.F=true k.W=true hud.sample() T.equal(api.choice(),nil) T.truthy(api.moving())
    k.W=false k.U=true hud.sample() T.equal(api.choice(),1)
    for i=1,30 do hud.sample() T.equal(api.choice(),nil) end
    k.O=true hud.sample() T.equal(api.choice(),nil)
    k.U=false k.O=false hud.sample() k.O=true hud.sample() T.equal(api.choice(),2)
    k[37]=true hud.sample() T.equal(api.cycle(),-1) hud.sample() T.equal(api.cycle(),nil)
end)
T.test("two transparent upper left images, no third row or world anchor",function()
    local _,_,api,d=setup()
    local rows=require("lw_session").options(require("lw_catalog")[0xC14878ED])
    api.show({},rows) api.render()
    T.equal(#d,2) T.equal(d[1][1],"lib/lw_keys/chair_1.png")
    T.equal(d[2][1],"lib/lw_keys/chair_2.png")
    T.equal(d[1][2],48) T.equal(d[1][3],56) T.equal(d[2][3],108)
    api.hide() api.render() T.equal(#d,2)
    api.show({},{[2]=rows[2]}) api.render() T.equal(d[3][3],56) T.equal(d[3][1],d[2][1])
end)
