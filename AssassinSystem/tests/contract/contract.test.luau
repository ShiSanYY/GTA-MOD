local T=require("vise_test")
local Rules=require("wuming_rules")
local files=require("contractor_files")
local screen=require("contractor_screen")
T.test("pair deaths pay once in either order and on the same tick",function()
    for _,first in ipairs({1,2,3}) do
        local p,paid,gone={1,2},0,{}
        local function poll()
            return Rules.checkPair(p,function()return true end,function(h)return gone[h] end,function()paid+=1 end)
        end
        gone[first]=true
        if first~=3 then
            T.equal(poll(),"waiting");T.equal(poll(),"waiting");T.equal(paid,1)
        end
        gone[1],gone[2]=true,true
        T.equal(poll(),"complete");T.equal(poll(),"complete");T.equal(paid,2)
    end
    local p={1,2}
    T.equal(Rules.checkPair(p,function(h)return h==2 end,function()return false end,error),"lost")
end)
T.test("paired quotes only for ordinary unguarded pedestrian work",function()
    for _,c in ipairs(files) do
        if c.category~="hit" then continue end
        local b=Rules.new({c},{},function(lo,hi)return hi end)
        local _,unit,n=b.pick(c.category)
        T.equal(unit,2000)
        if c.own or c.driver~=0 or (c.guards or 0)>0 then T.equal(n,1) else T.equal(n,2) end
    end
end)
local function money(n) return "$"..n end
local function clean(s,n) return string.sub(s,1,n or #s) end
local yes=function() return true end
local no=function() return false end
local function init()
    return screen.init({CONFIG={app_name="无名"},CONTRACTS=files,MAIN=10,JOB={},STEP={},
        RANK=require("contractor_rank"),KEYS=require("contractor_keys"),MORE=require("contractor_more"),
        money=money,clean=clean,closed=no,is_open=yes,pay_of=function()return 1250 end,log=vise.log})
end
T.test("only hit and outbreak visible, retired slots retain their career IDs",function()
    T.truthy(init())
    T.equal(#screen.GROUPS,2)
    T.equal(#screen.files("snipe"),0);T.equal(#screen.files("hit"),27)
    T.equal(#files,33);T.equal(screen.files("zombie")[1],33)
    T.equal(screen.GROUPS[1].label,"普通暗杀");T.equal(screen.GROUPS[2].label,"生化泄露")
    T.equal(#screen.files("story"),0)
    local retired={[17]=true,[18]=true,[19]=true,[20]=true,[31]=true}
    local guards,sea,car=false,false,false
    for i,c in ipairs(files) do
        assert(c.kind~="quiet" and c.kind~="take" and c.kind~="driveby" and not c.story and not c.prev)
        if retired[i] then
            T.equal(c.kind,"snipe");T.equal(c.category,nil)
            T.equal(screen.where(i),nil)
            continue
        end
        T.equal(c.category,if i==33 then "zombie" else "hit")
        guards=guards or (c.guards or 0)>0
        sea=sea or c.kind=="yacht"
        car=car or c.driver==100
        local cat=screen.where(i);T.equal(cat,c.category)
    end
    T.truthy(guards and sea and car)
end)
T.test("both menu orders, stable until completion, then a fresh draw",function()
    assert(init())
    for a=1,2 do
        local board=Rules.new(files,{},function(lo,hi)return if hi==2 then a else lo end)
        local menu=board.choices(screen.GROUPS,true)
        T.equal(#menu,2);T.equal(menu[1].key,screen.GROUPS[a].key)
        T.truthy(menu[1]~=menu[2])
        T.equal(board.choices(screen.GROUPS,true),menu)
        for _,g in ipairs(menu) do
            local i=board.pick(g.key)
            T.equal(files[i].category,g.key)
        end
        board.complete(board.pick(menu[1].key))
        local nextMenu=board.choices(screen.GROUPS,true)
        T.truthy(nextMenu~=menu);T.equal(#nextMenu,2)
    end
end)
T.test("stale groups and direct picks cannot reintroduce long shots",function()
    local save={file17=1,file31=1,earned=4500}
    local board=Rules.new(files,save,function(lo,hi)return lo end)
    local stale={{key="snipe"},{key="hit"},{key="zombie"}}
    for i=1,3 do
        T.equal(board.pick("snipe"),nil);T.equal(board.pick(nil),nil)
        local menu=board.choices(stale,true)
        T.equal(#menu,2);T.equal(menu[1].key,"hit");T.equal(menu[2].key,"zombie")
        T.equal(board.pick("snipe"),nil);T.equal(board.pick("zombie"),33)
        board.complete(board.pick("hit"))
    end
    T.equal(save.file17,1);T.equal(save.file31,1);T.equal(save.earned,4500)
end)
T.test("only ordinary jobs when spawning is disabled",function()
    assert(init())
    local board=Rules.new(files,{},math.random)
    local menu=board.choices(screen.GROUPS,false)
    T.equal(#menu,1);T.equal(menu[1].key,"hit");T.equal(board.pick("zombie"),nil)
    T.truthy(board.pick("hit")~=nil);T.equal(board.pick("snipe"),nil)
end)
T.test("original screen renders work and confirmation for every preset",function()
    assert(init())
    local state={phone={},save={done=0,hits=0,streak=0,earned=0,owed=0},phase="idle",tick=1,clock=0,spawn=true}
    local groups=screen.GROUPS
    for i=1,3 do
        state.app={page="work",sel=i,groups=groups};screen.compose(state)
        T.equal(string.find(screen.words(),"远程狙击",1,true),nil)
        T.truthy(string.find(screen.words(),"普通暗杀",1,true)~=nil)
    end
    for i,c in ipairs(files) do
        if not c.category then continue end
        state.app={page="confirm",sel=1,offer={index=i,c=c,who="马可·贝克",where="200 米 东北",pay=1250}}
        screen.compose(state)
        T.truthy(string.find(screen.words(),"$1250",1,true)~=nil,c.code)
        if c.kind=="zombie" then
            T.truthy(string.find(screen.words(),"击杀全部丧尸",1,true)~=nil)
            state.job={c=c,index=i,who="10 只丧尸",where="200 米 北",kills=7,count=10,deadline=900,pay=5000}
            state.app={page="job",sel=1};state.phase="hunt"
            screen.compose(state)
            T.truthy(string.find(screen.words(),"已消灭 7/10",1,true)~=nil)
        end
    end
end)
T.test("immediate refresh on completion and legacy save import",function()
    local save={available=999999}
    
    for _,high in ipairs({false,true}) do
        local function roll(lo,hi) return if high then hi else lo end
        local b=Rules.new(files,save,roll)
        local i,p=b.pick("hit")
        T.equal(files[i].category,"hit");T.equal(p,if high then 2000 else 500)
        T.equal(b.pick("hit"),i)
        T.equal(b.pick("snipe"),nil)
        b.complete(i)
        T.equal(save.available,0)
        T.truthy(b.pick("zombie")~=nil)
        local loaded=Rules.new(files,save,roll)
        T.truthy(loaded.pick("hit")~=nil)
    end
end)
T.test("ordinary contracts accept both close and long shots without a height gate",function()
    local ops=require("contractor_snipe")(no,no,no)
    for _,c in ipairs(files) do
        if c.category=="hit" then
            local job={pay=2000,tx=0,ty=0,tz=0,z=0,c=c}
            T.equal(ops.shot(job,0,0,0),nil);T.equal(ops.shot(job,150,0,0),nil)
            T.equal(job.pay,2000)
        end
    end
end)
T.test("original phone, crew, car and event libraries load",function()
    for _,name in ipairs({"contractor_crew","contractor_carlist","contractor_tile","contractor_yacht","contractor_stage","contractor_mansion","contractor_barge","list_menu_helpers","prompt_helpers"}) do
        T.equal(type(require(name)),"table",name)
    end
end)

T.test("Chinese briefing pages fit the tick budget and submit one whole picture",function()
    T.truthy(init())
    local state={phone={},save={done=0,hits=0,earned=0,owed=0},phase="idle",tick=1,clock=0,spawn=true}
    for _,i in {1,27,33} do
        state.app={page="confirm",sel=1,offer={index=i,c=files[i],who="马可·贝克",where="200 米 东北",pay=1250}}
        screen.compose(state)
        local uploads=0
        local function upload(name,w,h,buf)
            uploads+=1
            return "0x1234"
        end
        for step=1,24 do
            T.wait(30)
            local result=screen.picture(25,upload)
            T.truthy(result,"unexpected fallback")
            if result~=true then
                T.equal(#result,4)
                break
            end
        end
        T.equal(uploads,1)
    end
end)
