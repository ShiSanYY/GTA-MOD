-- AssassinSystem, GPL-3.0-only with additional terms, see licenses/.
-- Approximate XY seeds only: selected and reformatted from Kerosene locations.txt,
-- "GTA VI Landmarks Data" by gtadb.org and contributors, https://map.gtadb.org
-- CC BY 4.0, https://creativecommons.org/licenses/by/4.0/ . No game assets.
local landmarks={
    {-3233.6,6844.6}, -- L3817
    {-3144.0,6979.9}, -- L4794
    {-3584.2,-2789.9}, -- L4596
    {577.8,2486.7}, -- L533
    {-309.2,-1865.8}, -- L127
    {-2735.3,4693.6}, -- L932
    {-2698.4,4179.4}, -- L406
    {-1107.1,2741.9}, -- L5576
    {-3315.2,7999.7}, -- L3801
    {-3830.2,722.3}, -- L3785
    {-3634.4,746.3}, -- L5113
    {-6912.5,224.2}, -- L1606
    {-6409.2,-210.7}, -- L1064
    {-6840.8,450.9}, -- L3616
    {-6234.5,-763.0}, -- L1612
    {-3728.2,2393.4}, -- L5220
    {-5755.9,6618.1}, -- L3811
    {-3274.6,-2936.5}, -- L2016
    {-3097.1,-3362.1}, -- L1570
    {-2247.7,-3241.4}, -- L2607
    {-2568.2,-3616.9}, -- L260
    {-3280.1,-2993.5}, -- L2015
    {-1992.7,-5344.9}, -- L341
    {-2151.5,-5219.0}, -- L1536
    {-3106.4,-6519.8}, -- L5237
    {-6213.7,4372.8}, -- L316
    {-6562.5,3976.6}, -- L3658
    {-6733.3,2325.4}, -- L281
    {-6799.5,3947.2}, -- L1062
    {-6425.9,-6308.5}, -- L4805
    {-6378.2,-6399.7}, -- L4811
    {-303.9,4201.5}, -- L161
    {171.2,4020.9}, -- L3093
    {-5213.0,-3124.9}, -- L4577
    {-4989.9,-3435.8}, -- L774
    {-4835.9,-3388.8}, -- L2406
    {2023.9,337.8}, -- L3352
    {1761.3,1216.8}, -- L2233
    {1628.0,130.2}, -- L3064
    {1771.0,1370.2}, -- L1139
    {1698.8,1672.9}, -- L87
    {1828.4,1477.0}, -- L428
    {-242.5,687.0}, -- L486
    {-424.0,1593.3}, -- L1646
    {-912.9,-247.6}, -- L2292
    {-474.7,-167.7}, -- L524
    {-1214.6,36.1}, -- L3129
    {-1575.5,-653.0}, -- L1092
    {-1737.0,-461.0}, -- L2445
    {-1190.2,989.5}, -- L2961
    {-1305.1,993.9}, -- L608
    {-1400.2,-1107.5}, -- L2276
    {-1558.4,-65.3}, -- L2559
    {-1828.7,-2443.2}, -- L1598
    {-1662.5,-2085.6}, -- L1590
    {-628.7,-929.9}, -- L526
    {-352.3,-1302.5}, -- L630
}
local Sites={}
local function valid(x,y,z)
    return type(x)=="number" and type(y)=="number" and type(z)=="number"
        and math.abs(x)<math.huge and math.abs(y)<math.huge and math.abs(z)<math.huge
        and (x~=0 or y~=0)
end

local function within(range,px,py,x,y)
    local d2=(x-px)^2+(y-py)^2
    return d2>=range[1]^2 and d2<=range[2]^2
end

local function mesh(call,x,y,z,r)
    local ok,a,b,c=pcall(call,"PATH::_FIND_CLOSEST_NAVMESH_POINT","v3,f32,i32->v3",x,y,z,r,3)
    if ok and valid(a,b,c) then return a,b,c end
end

-- Same road lookup as the chase plugin and robbergetvehicle.cs:6489.
local function road(call,x,y,z)
    local xyz,heading=buffer.create(16),buffer.create(8)
    local ok,found=pcall(call,"PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING","v3,buf,buf,i32,f32,i32->b",
        x,y,z,xyz,heading,1,3,0)
    if not ok or not (found==true or found==1) then return end
    local a,b,c=buffer.readf32(xyz,0),buffer.readf32(xyz,4),buffer.readf32(xyz,8)
    if valid(a,b,c) then return a,b,c end
end

function Sites.pick(c,px,py,pz,call,fixed)
    if c.own or c.stage then
        local x,y,z=fixed(c,px,py)
        if valid(x,y,z) then return x,y,z,"fixed" end
        return nil
    end
    local range=c.far
    local angle=math.random()*2*math.pi
    for i=0,7 do
        local a=angle+i*2.399963
        local r=range[1]+math.random()*(range[2]-range[1])
        local u,v=px+math.sin(a)*r,py+math.cos(a)*r
        local x,y,z=mesh(call,u,v,pz,100)
        if x and within(range,px,py,x,y) then return x,y,z,"mesh" end
        x,y,z=road(call,u,v,pz)
        if x and within(range,px,py,x,y) then return x,y,z,"road" end
    end
    -- Neither map is streamed. Pick a provisional area, never a spawn coordinate.
    -- Reserve 80 m for a late ground fix without violating either boundary.
    local pool={}
    local safe={range[1]+80,range[2]-80}
    for _,p in ipairs(landmarks) do
        if within(safe,px,py,p[1],p[2]) then table.insert(pool,p) end
    end
    if #pool==0 then return nil end
    local p=pool[math.random(#pool)]
    return p[1],p[2],0,"landmark"
end

-- Once streaming catches up, resolve the approximate point to a nearby
-- pedestrian or road node. A zero-height estimate never authorizes spawning.
function Sites.resolve(job,call,crew)
    local x,y=job.x,job.y
    crew.collision(x,y,job.z)
    local function close(a,b,c)
        return a and (a-x)^2+(b-y)^2<=80^2 and crew.water(a,b,c)==false
    end
    local a,b,c=mesh(call,x,y,job.z,80)
    if close(a,b,c) then return a,b,c end
    a,b,c=road(call,x,y,job.z)
    if close(a,b,c) then return a,b,c end
    local height,normal=buffer.create(16),buffer.create(16)
    local ok,hit=pcall(call,"MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD","v3,buf,buf->b",
        x,y,1000,height,normal)
    if ok and (hit==true or hit==1) then
        local floor=buffer.readf32(height,0)
        if valid(x,y,floor) then
            a,b,c=crew.land(x,y,floor,8)
            if close(a,b,c) then return a,b,c end
        end
    end
    return nil
end
return Sites
