local T=require("vise_test")
local Sites=require("wuming_sites")
local files=require("contractor_files")
local yacht=require("contractor_yacht")
local ranges={hit={800,2500},zombie={1000,3000}}
local function absent() return nil end
local function nav(node)
    return function(n)
        if n=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then return node,0,4 end
        return false
    end
end

T.test("all 20 active random templates honor exact bounds, eight authored ones keep their original marker",function()
    local fixed,random=0,0
    for i,c in ipairs(files) do
        if not c.category then continue end
        if c.stage or c.own then
            fixed+=1
            local x,y,z,mode=Sites.pick(c,0,0,0,absent,yacht.at)
            local a,b,d=yacht.at(c,0,0)
            T.equal(mode,"fixed");T.equal(x,a);T.equal(y,b);T.equal(z,d)
            T.equal(Sites.pick(c,0,0,0,nav(1450),absent),nil)
        else
            random+=1
            local band=ranges[c.category]
            T.equal(c.far[1],band[1]);T.equal(c.far[2],band[2])
            for _,radius in ipairs(band) do
                local x,y,z,mode=Sites.pick(c,0,0,99,nav(radius),absent)
                T.equal(mode,"mesh");T.equal(x,radius);T.equal(z,4)
            end
        end
    end
    T.equal(random,20);T.equal(fixed,8)
end)

T.test("out of range results on either side never turn into a short contract",function()
    for _,i in ipairs({14,21,33}) do
        local c=files[i]
        for _,d in ipairs({c.far[1]-0.1,c.far[2]+0.1,150,260}) do
            local tries=0
            local function game(n,s,x,y,z)
                if n=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then
                    tries+=1
                    local r=math.sqrt((x-30000)^2+y^2)
                    if r<c.far[1]-0.01 or r>c.far[2]+0.01 then tries=100 end
                    return 30000+d,0,4
                end
                return false
            end
            T.equal(Sites.pick(c,30000,0,0,game,absent),nil)
            T.equal(tries,8)
        end
    end
end)

T.test("VISE node result uses XYZ and rejects near roads even if mesh is missing",function()
    T.fake("PATH::_FIND_CLOSEST_NAVMESH_POINT","v3",0,0,0)
    T.fake("PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING","b",true)
    T.fake_out_buf("PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING",3,"v3",31500,20,34)
    local x,y,z,mode=Sites.pick(files[33],30000,20,2,vise.native.call,absent)
    T.equal(mode,"road");T.equal(x,31500);T.equal(y,20);T.equal(z,34)
    T.equal(Sites.pick(files[33],31400,20,2,vise.native.call,absent),nil)
end)

T.test("unstreamed Vice City points reserve enough room for an 80m correction",function()
    for _,i in ipairs({14,21,33}) do
        for _,p in ipairs({{1756,219},{1086,-65},{200,50}}) do
            local c=files[i]
            local x,y,z,mode=Sites.pick(c,p[1],p[2],20,absent,absent)
            T.equal(mode,"landmark")
            local r=math.sqrt((x-p[1])^2+(y-p[2])^2)
            T.truthy(r>=c.far[1]+80 and r<=c.far[2]-80)
            local j={x=x,y=y,z=z}
            local crew={collision=function()end,water=function()return false end}
            T.equal(Sites.resolve(j,absent,crew),nil)
            local function at(offset)
                return function(n)
                    if n=="PATH::_FIND_CLOSEST_NAVMESH_POINT" then return x+offset,y,19 end
                    return false
                end
            end
            T.equal(Sites.resolve(j,at(81),crew),nil)
            local a,b,h=Sites.resolve(j,at(80),crew)
            T.equal(h,19);T.equal(b,y);T.equal(a,x+80)
            crew.water=function()return true end
            T.equal(Sites.resolve(j,at(5),crew),nil)
        end
    end
end)

T.test("a late dry ground fix never accepts the assumed zero elevation by itself",function()
    local j={x=123,y=456,z=0}
    local crew={collision=function()end,water=function()return false end,
        land=function(x,y,z) return x,y,z end}
    local function terrain(n,s,x,y,z,out)
        if n=="MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD" then
            buffer.writef32(out,0,23);return true
        end
        return false
    end
    local a,b,c=Sites.resolve(j,terrain,crew)
    T.equal(a,123);T.equal(b,456);T.equal(c,23)
end)
