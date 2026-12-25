local T=require("vise_test")
local function handle(n)
    return string.char(n)..string.rep("\0",15)
end
local bench=0x17B79495
local crossLegged=0x051AB0CF
local function mock(kind)
    local s={player=handle(1),role=0x072B3FF4,points={},calls={},starts={},clears=0,hp=100,flags={},x=0}
    function s.add(id,k,x,y,z,user)
        s.points[id]={kind=k,x=x,y=y,z=z,user=user}
    end
    s.add(1,kind or bench,0,1,0)
    local function read(address,n)
        if s.broken then return nil end
        local b=buffer.create(n)
        if address==65536 then
            buffer.writeu32(b,8,#s.points)
            buffer.writeu32(b,16,s.width or 16)
        else
            T.equal(address,65576)
            for i=1,#s.points do buffer.writestring(b,16*(i-1),handle(20+i)) end
        end
        return b
    end
    local function call(full,sig,a,b,c,d,e,f,g,h,i,j,k,l)
        local name=string.match(full,"::(.+)")
        table.insert(s.calls,name)
        if s.flags[name]~=nil then return s.flags[name] end
        local point=type(a)=="string" and s.points[string.byte(a)-20]
        if name=="TASK_USE_SCENARIO_POINT" then
            T.equal(sig,"h,h,i32,i32,b,b,u32,b,f32,b,b->")
            T.equal(a,s.player) T.equal(c,0) T.equal(d,-1) T.equal(e,true) T.equal(f,false)
            T.equal(g,0) T.equal(h,false) T.equal(i,-1) T.equal(j,false) T.equal(k,false)
            T.equal(s.points[string.byte(b)-20].kind,0xBB88C18B)
            s.used=b s.pose=0xBB88C18B s.y=1 table.insert(s.starts,s.pose)
        elseif name=="SET_PED_USING_ACTION_MODE" then T.equal(a,s.player) T.equal(b,false) T.equal(c,-1)
        elseif name=="PLAYER_PED_ID" then return s.player
        elseif name=="GET_PLAYER_INDEX" or name=="GET_PLAYER_WANTED_LEVEL" or name=="GET_ENTITY_HEADING" then return 0
        elseif name=="_GET_PLAYER_CHARACTER_HASH" then return s.role
        elseif name=="IS_PLAYER_PLAYING" or name=="IS_PED_ON_FOOT" then return true
        elseif name=="GET_ENTITY_COORDS" then return s.x,s.y or 0,s.z or 0
        elseif name=="GET_ENTITY_HEALTH" then return s.hp
        elseif name=="GET_SCENARIO_POINTS_IN_AREA" then
            buffer.writeu32(e,0,65536)
            return s.count or #s.points
        elseif name=="DOES_SCENARIO_POINT_EXIST" then return point~=nil
        elseif name=="_IS_SCENARIO_POINT_ACTIVE" then return not point.off
        elseif name=="_GET_SCENARIO_TYPE_OF_POINT" then return point.kind
        elseif name=="_GET_SCENARIO_POINT_DIRECTION" then return 1.25
        elseif name=="_SCENARIO_POINT_GET_COORDS" then return point.x,point.y,point.z
        elseif name=="_GET_PED_USING_SCENARIO_POINT" then return point.user or handle(0)
        elseif name=="_REQUEST_SCENARIO_TYPE_FOR_PED" then
            T.equal(a,s.player) T.equal(c,9) T.equal(d,0)
            s.request=b
            return 90+#s.starts
        elseif name=="_HAS_SCENARIO_TYPE_LOADED" then return not s.loading
        elseif name=="_REMOVE_SCENARIO_ASSET" then s.released=(s.released or 0)+1
        elseif name=="TASK_START_SCENARIO_AT_POSITION" then
            T.equal(sig,"h,u32,v3,f32,i32,b,b,u32,f32,b->")
            T.equal(a,s.player)
            T.equal(f,1.25)
            T.equal(g,-1)
            T.equal(h,true)
            T.equal(i,false)
            table.insert(s.starts,b)
            s.where=c
            if not s.refuse then s.pose=b if not s.stuck then s.x=c s.y=d end end
        elseif name=="IS_PED_USING_SCENARIO_HASH" then return s.pose==b
        elseif name=="IS_PED_ACTIVE_IN_SCENARIO" or name=="IS_PED_USING_ANY_SCENARIO" or name=="PED_HAS_USE_SCENARIO_TASK" then return s.pose~=nil
        elseif name=="CLEAR_PED_TASKS" then
            T.equal(a,s.player)
            s.clears+=1
            if not s.slow then s.pose=nil end
        else return false end
    end
    local World=require("lw_session")
    s.mod=World.new({call=call,read=read,log=function(t) s.log=t end,
        options=function(g) if s.preset then return World.options(g) end return g.actions end,
        show=function(p,choices)
            s.label=p.group.label s.target=p.x s.rows={}
            for i,row in choices do s.rows[i]=row[1] end
        end,
        hide=function() s.label=nil s.rows=nil end,
        choice=function() local row=s.pick s.pick=nil return row end,
        cycle=function() local step=s.step s.step=nil return step end,
        moving=function() return s.moving end,cancel=function() return s.back end})
    function s.tick(n)
        for i=1,n or 1 do
            if i%8==1 then T.wait(20) end
            s.mod.tick(.1)
        end
    end
    function s.open()
        s.tick(5)
        T.truthy(s.label,"no prompt")
        T.truthy(s.rows,"no direct actions")
    end
    function s.choose(label)
        for index,value in s.rows do
            if value==label then s.pick=index s.tick() return end
        end
        error("missing "..label)
    end
    function s.sit() s.open() s.choose("坐下") s.tick(6) end
    return s
end
T.test("only approved poses can reach the player",function()
    local ok,catalog=pcall(require,"lw_catalog")
    T.truthy(ok,"missing scenario whitelist")
    local blocked={
        0x9C97D974,0x974D2A56,0xA57A1677,0x77B8BC60,0xD12777CE,0x9BD450A8,0x48B57901,0x34F5D032,
        0xBE8F8536,0xB49A8780,0x6808DD13,0x3780F770,0xCECC546E,0x1D47D2B5,0xBC102F77,0x00F53088,
        0xBEA3A7FB,0x016476CC,0x92D987A4,0xE2E43BC4,0xAE384ECD,0x65287E0A,0x757E6B1D,0xA145FEF1,
        0x1BEEFE3C,0x70BFC1BB,0x924E8263,0x81D23972,0xCC094284,0x76E04655,0x4F17FABC,
        0xCA2CBE6E,0x42621340,0x5CA8AF8C,0x7EE32C55,0xAA9A1B77,0xD7D3912D,0xBA722BE2,0x66C55B51,
        0x293DB535,0xFB2EBD32,0x90012D10,0x1FE6514D,0x81495A48,0xAEAA827B,0x7ABC10C3,0x60CA0367,
        0x81769ACA,0xCAB26CE5,0x18E41A64,
    }
    local seen={}
    for _,group in catalog do
        if seen[group] then continue end
        seen[group]=true
        for _,row in group.actions do
            T.truthy(not table.find(blocked,row[2]),"excluded hash")
            for _,word in {"抽烟","手机","卷烟","饮","吃","喝","笔记本","扫","钓","鱼","酒","咖啡"} do
                T.truthy(not string.find(row[1],word),"excluded menu item")
            end
        end
    end
    for _,id in {0x9BD450A8,0xD12777CE,0x98765432} do
        local s=mock(id) s.tick(4) T.equal(s.label,nil)
    end
end)
T.test("both heroes can sit even on a drink marker, then move to leave",function()
    for _,role in {0x072B3FF4,0xD058819F} do
        local s=mock(0x9C97D974) s.role=role s.sit()
        T.equal(s.pose,bench)
        s.moving=true s.tick(5)
        T.equal(s.clears,1) T.equal(#s.starts,1)
    end
end)
T.test("same seat duplicates block, adjacent seat still usable",function()
    local s=mock()
    s.add(2,0x99887766,.08,1,0,handle(4))
    s.add(3,bench,.72,1,0)
    s.tick(4) T.equal(s.target,.72)
    s.open() s.points[3].user=handle(2) s.choose("坐下")
    T.equal(#s.starts,0)
end)
T.test("reject wrong floor, inactive, distant and behind",function()
    local s=mock()
    s.points[1].off=true
    s.add(2,bench,.2,1,3)
    s.add(3,bench,.2,-1.4,0)
    s.add(4,bench,0,4,0)
    s.tick(5) T.equal(s.label,nil)
end)
T.test("malformed or incomplete results never start an action",function()
    for _,field in {"broken","width","count"} do
        local s=mock() s[field]=999 s.tick(3) T.equal(s.label,nil)
    end
end)
T.test("no HUD or switching after confirmation, even when the other hotkey is pressed",function()
    local s=mock(0xC14878ED) s.preset=true s.open() s.loading=true s.choose("坐下")
    T.equal(s.rows,nil) s.pick=2 s.tick() s.loading=false s.tick(10)
    s.pick=2 s.tick(10) T.equal(#s.starts,1) T.equal(s.clears,0) T.equal(s.rows,nil)
    s.pick=1 s.tick() T.equal(s.clears,1)
end)
T.test("retired smoking markers allow only the corresponding approved action",function()
    for _,pair in {{0x4226A092,"靠墙",0xC5B2C76A},{0x2DBAD9FC,"扶栏",0xE947F606},{0xD7D5DC84,"坐下",0x780C425A}} do
        local s=mock(pair[1]) s.preset=true s.open()
        T.equal(#s.rows,1) s.choose(pair[2]) T.equal(s.pose,pair[3])
        s.tick(6) s.mod.stop() T.equal(s.clears,1)
    end
end)
T.test("never clear external task or another protagonist",function()
    local s=mock() s.sit() s.pose=0x5555 s.tick(5) s.mod.stop() T.equal(s.clears,0)
    s=mock() s.sit() s.player=handle(7) s.tick(4) s.mod.stop() T.equal(s.clears,0)
    s=mock() s.pose=bench s.tick(5) T.equal(s.label,nil) T.equal(s.clears,0)
end)
T.test("combat, death, cinematics, missions and unsafe states",function()
    for _,name in {"IS_PED_IN_COMBAT","IS_ENTITY_DEAD","IS_PED_RAGDOLL","IS_PLAYER_FREE_AIMING",
        "_IS_MISSION_ACTIVE","_IS_CUTSCENE_PLAYING","IS_PLAYER_SWITCH_IN_PROGRESS",
        "IS_PED_IN_ANY_VEHICLE","IS_SCREEN_FADED_OUT","_GET_PAUSE_STATE_FLAGS"} do
        local s=mock() s.flags[name]=true s.tick(5) T.equal(s.label,nil,name)
    end
    local s=mock() s.role=222 s.tick(4) T.equal(s.label,nil)
    s=mock() s.mod.job(true) s.tick(6) T.equal(s.label,nil)
    s.mod.job(false) s.sit() s.hp=90 s.tick(4) T.equal(s.clears,1)
end)
T.test("no retry or teleport after refusal, teleport and occupancy interrupt",function()
    local s=mock() s.refuse=true s.sit() s.tick(110)
    T.equal(#s.starts,1) T.equal(s.clears,0)
    s=mock() s.sit() s.x=80 s.tick(4) T.equal(s.clears,1)
    s=mock() s.sit() s.points[1].user=handle(9) s.tick(7) T.equal(s.clears,1)
end)
T.test("dense occupied space fails closed without exceeding frame budget",function()
    local s=mock()
    for i=1,128 do s.add(i,bench,i*.01,1,0,handle(4)) end
    s.tick(1) T.equal(s.label,nil)
end)
T.test("do not clear a new mission, cutscene or switch even if pose hash matches",function()
    for _,flag in {"_IS_MISSION_ACTIVE","_IS_CUTSCENE_PLAYING","IS_PLAYER_SWITCH_IN_PROGRESS","IS_ENTITY_DEAD"} do
        local s=mock() s.sit() s.flags[flag]=true s.tick()
        T.equal(s.clears,0,flag)
    end
end)
T.test("prompt cannot survive replacement of a point or player",function()
    local s=mock() s.open() s.points[1].kind=0x4226A092 s.choose("坐下") T.equal(#s.starts,0)
    s=mock() s.open() s.player=handle(3) s.choose("坐下") T.equal(#s.starts,0)
end)
T.test("one back press exits without a submenu",function()
    local s=mock() s.sit() s.back=true s.tick()
    T.equal(s.clears,1) T.equal(s.rows,nil)
end)
T.test("a reported pose too far from the target is not an arrival",function()
    local s=mock() s.stuck=true s.sit() s.tick(105)
    T.equal(s.clears,1) T.equal(#s.starts,1)
    s=mock() s.sit() s.z=1.3 s.tick(105)
    T.equal(s.clears,1) T.equal(#s.starts,1)
end)
T.test("pressing the same key leaves without disabling the action",function()
    local s=mock() s.sit() s.pick=1 s.tick() s.tick(6)
    T.equal(s.clears,1) T.equal(s.rows[1],"坐下")
end)
T.test("mission or hero takeover during unload and job events never clears a task",function()
    for _,job in {true,false} do
        for _,state in {"mission","role","dead","switch"} do
            local s=mock() s.sit()
            if state=="mission" then s.flags._IS_MISSION_ACTIVE=true
            elseif state=="role" then s.role=0xD058819F
            elseif state=="dead" then s.flags.IS_ENTITY_DEAD=true
            else s.flags.IS_PLAYER_SWITCH_IN_PROGRESS=true end
            if job then s.mod.job(true) s.tick() else s.mod.stop() end
            T.equal(s.clears,0,state)
        end
    end
end)
T.test("back cancels loading and releases the request",function()
    local s=mock() s.open() s.loading=true s.choose("坐下") s.back=true s.tick()
    T.equal(#s.starts,0) T.equal(s.released,1)
end)
T.test("alternate seats, work, rest and camera only use matching anchors",function()
    for _,pair in {{0x016476CC,"坐下",0xE82C6C29},{0x757E6B1D,"坐下",0xEB212A8A},
        {0x6826476F,"打盹",0x6826476F},{0x382DEFF5,"躺下休息",0x382DEFF5},
        {0xBAE80858,"擦吧台",0xBAE80858},{0x924F0761,"自拍",0x966B6182},
        {0xCCB80502,"休息",0xCCB80502},{0xED4A0E06,"扶围网",0xED4A0E06},
        {0x59BAD196,"坐下",0x59BAD196},{0x302E67D2,"靠墙坐下",0x928D0B65}} do
        local s=mock(pair[1]) s.open() s.choose(pair[2]) T.equal(s.pose,pair[3])
    end
end)
T.test("safety during damage, pause, movement and rejected transition",function()
    local s=mock() s.sit() s.flags._GET_PAUSE_STATE_FLAGS=true
    s.moving=true s.tick(5) T.equal(s.clears,0)
    s.flags._GET_PAUSE_STATE_FLAGS=false s.tick() T.equal(s.clears,1)
    s=mock() s.sit() s.flags.IS_PED_IN_COMBAT=true s.tick() T.equal(s.clears,1)
end)
T.test("a lost point cannot start after preload",function()
    local s=mock() s.open() s.loading=true s.choose("坐下")
    s.points={} s.loading=false s.tick(4) T.equal(#s.starts,0)
end)
T.test("all marker IDs resolve only to approved choices and never to raw input",function()
    local groups=require("lw_catalog")
    local index=0
    for kind,g in groups do
        if g.label=="扶手椅" and kind~=0xBB88C18B then
            local s=mock(kind) s.tick(6) T.equal(s.rows,nil)
            index+=1 continue
        end
        local s=mock(kind) s.open() s.choose(g.actions[1][1])
        T.equal(s.pose,g.actions[1][2])
        index+=1
    end
    T.equal(index,258)
end)
T.test("test every offered action and leave via back",function()
    local seen={}
    local count=0
    for kind,group in require("lw_catalog") do
        if seen[group] then continue end
        seen[group]=true
        for _,row in group.actions do
            local s=mock(if group.label=="扶手椅" then 0xBB88C18B else kind) s.open() s.choose(row[1])
            T.equal(s.pose,row[2])
            s.tick(6) T.equal(s.rows,nil)
            s.back=true s.tick() T.equal(s.clears,1)
            count+=1
        end
    end
    T.equal(count,98)
end)
T.test("bench sleepers and adjacent sitters block one another in both directions",function()
    for _,pair in {{0x382DEFF5,bench},{bench,0x382DEFF5}} do
        local s=mock(pair[1]) s.add(2,pair[2],.8,1,0,handle(6))
        s.tick(4) T.equal(s.label,nil)
    end
    local s=mock() s.sit()
    s.add(2,0x382DEFF5,.88,1,0,handle(6)) s.tick(7)
    T.equal(s.clears,1)
end)
T.test("duplicate occupied markers cannot hide the next free seat",function()
    local s=mock()
    for i=1,6 do s.add(i,bench,0,1,0,handle(6)) end
    s.add(7,bench,.72,1,0)
    s.tick(4) T.equal(s.target,.72)
end)
T.test("blind U never triggers an unseen action",function()
    local s=mock() s.pick=1 s.tick()
    T.equal(#s.starts,0) T.truthy(s.rows)
    s.points[1].user=handle(9) s.pick=1 s.tick()
    T.equal(#s.starts,0)
end)
T.test("request the actual chosen pose, wait for streaming and release exactly once",function()
    local s=mock() s.open() s.loading=true s.choose("翘腿")
    T.equal(s.request,crossLegged) T.equal(#s.starts,0)
    s.tick(5) s.loading=false s.tick(5)
    T.equal(s.pose,s.request) s.mod.stop() s.mod.stop() T.equal(s.released,1)
    s=mock() s.open() s.loading=true s.choose("翘腿") s.tick(55)
    T.equal(#s.starts,0) T.equal(s.released,1)
end)
T.test("do not issue an action if a seat or mission changes during streaming",function()
    for _,mission in {false,true} do
        local s=mock() s.open() s.loading=true s.choose("翘腿")
        if mission then s.flags._IS_MISSION_ACTIVE=true else s.points[1].user=handle(6) end
        s.loading=false s.tick(6) T.equal(#s.starts,0) T.equal(s.released,1)
    end
end)
T.test("seat cycling skips duplicate, blocked and inactive slots and rechecks at pick",function()
    local s=mock() s.add(2,bench,.04,1,0) s.add(3,bench,.6,1,0,handle(8))
    s.add(4,bench,1.22,1,0) s.add(5,bench,-.6,1,0) s.points[5].off=true
    s.open() s.step=1 s.tick() s.choose("翘腿") s.tick(3)
    T.equal(s.where,1.22) T.equal(s.pose,crossLegged)
    s=mock() s.add(2,bench,.68,1,0) s.open() s.step=-1 s.tick()
    s.points[2].user=handle(9) s.choose("坐下") T.equal(#s.starts,0)
end)
T.test("nearby side seat and additional chair markers remain usable",function()
    local s=mock(0xCA2CBE6E) s.points[1].y=-.82 s.open()
    s.choose("打盹") T.equal(s.pose,0x6826476F)
end)
T.test("refused asset never falls through to plain sitting or releases an invalid id",function()
    local s=mock() s.flags._REQUEST_SCENARIO_TYPE_FOR_PED=0 s.open() s.choose("翘腿")
    s.tick(10) T.equal(#s.starts,1) T.equal(s.pose,crossLegged) T.equal(s.released,nil)
end)
T.test("table benches do not silently discard a rejected optional preload",function()
    for _,kind in {0xA6268CB2,0x695765E2} do
        local s=mock(kind) s.flags._REQUEST_SCENARIO_TYPE_FOR_PED=-1
        s.sit() T.equal(s.pose,kind) T.equal(#s.starts,1) T.equal(s.released,nil)
        s=mock(kind) s.flags._REQUEST_SCENARIO_TYPE_FOR_PED=0 s.open()
        s.points[1].user=handle(5) s.choose("坐下") T.equal(#s.starts,0)
    end
end)
T.test("table reading with an offset or a late active flag is not cancelled at six seconds",function()
    local s=mock(0xC4FC24F9) s.open() s.choose("读书") s.z=.62 s.x=.55
    s.tick(80) T.equal(s.clears,0) T.equal(s.label,nil)
    s=mock(0xC4FC24F9) s.open() s.flags.IS_PED_ACTIVE_IN_SCENARIO=false
    s.choose("读书") s.tick(70) T.equal(s.clears,0) T.equal(s.label,nil)
end)
T.test("selected bindings skip disabled groups and keep U and O distinct",function()
    local s=mock(0xBAE80858) s.preset=true s.tick(5) T.equal(s.rows,nil)
    s.add(2,bench,.55,1,0) s.open() T.equal(#s.rows,1)
    s.pick=2 s.tick() T.equal(s.pose,nil)
end)
T.test("late table seat arrival survives the old timeout and exits only on a fresh command",function()
    local s=mock(0xD2D9032D) s.stuck=true s.open() s.choose("坐下")
    s.tick(68) T.equal(s.clears,0)
    s.y=1 s.tick(50) T.equal(s.label,nil) T.equal(s.clears,0)
    s.moving=true s.tick() T.equal(s.clears,1)
end)
T.test("preload refusal on a drink or laptop marker cannot execute the raw marker",function()
    for _,kind in {0x9C97D974,0x77B8BC60} do
        local s=mock(kind) s.flags._REQUEST_SCENARIO_TYPE_FOR_PED=0
        s.sit() T.equal(s.pose,bench) T.equal(#s.starts,1)
    end
end)
T.test("field cases: matched railing and lying poses survive the 10s check",function()
    for _,v in {{0xE947F606,"扶栏",1.03},{0x26BCB2F2,"侧卧",.98},
        {0xCCB80502,"休息",.96},{0x34F47057,"读书",.96}} do
        local s=mock(v[1]) s.open() s.choose(v[2]) s.z=v[3]
        if v[1]==0xCCB80502 then s.flags.IS_PED_ACTIVE_IN_SCENARIO=false end
        s.tick(115) T.equal(s.clears,0) T.equal(s.label,nil) T.equal(s.pose,v[1])
    end
end)
T.test("drop brief native exits, keep other poses and never ban deliberate exits",function()
    local s=mock() s.sit() s.pose=nil s.tick(7)
    T.truthy(s.rows) T.equal(s.rows[1],nil) T.equal(s.rows[2],"翘腿")
    s=mock() s.sit() s.moving=true s.tick() s.moving=false s.tick(6)
    T.equal(s.rows[1],"坐下")
end)
T.test("normal stance clears just the local player's action mode even in combat",function()
    local s=mock() s.flags.IS_PED_IN_COMBAT=true s.flags.IS_PED_USING_ACTION_MODE=true s.tick(6)
    T.truthy(table.find(s.calls,"SET_PED_USING_ACTION_MODE")) T.equal(s.clears,0)
    s=mock() s.flags.IS_PED_USING_ACTION_MODE=true s.flags._IS_MISSION_ACTIVE=true s.tick(6)
    T.equal(table.find(s.calls,"SET_PED_USING_ACTION_MODE"),nil)
end)
T.test("no vehicle scans on an empty street, wall lean still works",function()
    local s=mock() s.points={} s.tick(8)
    T.equal(s.rows,nil) T.equal(table.find(s.calls,"GET_CLOSEST_VEHICLE"),nil)
    s=mock(0x4226A092) s.preset=true s.open() s.choose("靠墙") s.tick(6)
    T.equal(s.pose,0xC5B2C76A) T.equal(table.find(s.calls,"GET_CLOSEST_VEHICLE"),nil)
end)
T.test("short exits are isolated by hero and external tasks are not failures",function()
    local s=mock() s.sit() s.pose=nil s.tick(6) s.role=0xD058819F s.tick(6)
    T.equal(s.rows[1],"坐下")
    s=mock() s.sit() s.pose=123 s.tick() s.pose=nil s.tick(6) T.equal(s.rows[1],"坐下")
end)
T.test("do not start while walking and immediately cancel on the next tick",function()
    local s=mock() s.open() s.moving=true s.choose("坐下") s.tick()
    T.equal(#s.starts,0)
    s.moving=false s.choose("坐下") s.tick(6) T.equal(s.pose,bench)
end)
T.test("early native exit flag with a long outro still skips the pose",function()
    local s=mock() s.sit() s.flags.IS_PED_EXITING_SCENARIO=true s.tick(35)
    s.pose=nil s.flags.IS_PED_EXITING_SCENARIO=false s.tick(6)
    T.equal(s.rows[1],nil) T.equal(s.rows[2],"翘腿")
end)
T.test("a delayed end, damage and loss of occupancy do not blacklist a pose",function()
    local s=mock() s.sit() s.tick(35) s.pose=nil s.tick(6) T.equal(s.rows[1],"坐下")
    s=mock() s.sit() s.hp=89 s.tick(6) T.equal(s.rows[1],"坐下")
    s=mock() s.sit() s.pose=nil s.points[1].user=handle(2) s.tick()
    s.points[1].user=nil s.tick(7) T.equal(s.rows[1],"坐下")
end)
T.test("no smoke or phone bindings, only normal chair keeps a second option",function()
    local n=0
    for label,r in require("lw_choices") do
        n+=#r-1
        T.truthy(not string.find(r[2],"抽烟") and not string.find(r[2],"手机"))
        if r[3] then T.equal(label,"椅子") T.equal(r[3],"打盹") end
    end
    T.equal(n,46)
end)
T.test("native sit wins before display, on keydown and during loading",function()
    for _,word in {"坐下","~INPUT_CONTEXT~ Sit Down","GEN_SIT","坐 下"} do
        local s=mock(0xBB88C18B) s.flags._UI_PROMPT_GET_ACTIVE_PROMPT_TEXT=word
        s.tick(6) T.equal(s.rows,nil)
        s.flags._UI_PROMPT_GET_ACTIVE_PROMPT_TEXT="打开" s.open()
        s.flags._UI_PROMPT_GET_ACTIVE_PROMPT_TEXT=word s.choose("坐下")
        T.equal(#s.starts,0) T.equal(s.rows,nil)
    end
    local s=mock() s.open() s.loading=true s.choose("坐下")
    s.flags._UI_PROMPT_GET_ACTIVE_PROMPT_TEXT="坐下" s.loading=false s.tick()
    T.equal(#s.starts,0) T.equal(s.released,1)
end)
T.test("use the native armchair point with a matching type only",function()
    local s=mock(0xF7E1DF3B) s.preset=true s.tick(6) T.equal(s.rows,nil)
    s.add(2,0xBB88C18B,0,1.1,0) s.open() s.choose("坐下") T.equal(s.used,handle(22))
    s=mock(0xBB88C18B) s.preset=true s.open() s.points[1].kind=0xF7E1DF3B
    s.choose("坐下") T.equal(#s.starts,0)
end)
T.test("overlapping beach chair markers always choose the real armchair anchor",function()
    local s=mock(0xC14878ED) s.preset=true s.add(2,0xBB88C18B,.01,1.11,0)
    s.open() T.equal(s.label,"扶手椅")
    s.choose("坐下") T.equal(s.used,handle(22))
end)
