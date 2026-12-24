-- The Contractor's people and cars (scripts\contractor.luau): the marks, their bodyguards, the
-- crews at the meets and the cars, made for a contract with VISE 0.5.0's own spawning
-- (VISE::_CREATE_PED and VISE::_CREATE_VEHICLE: a model key, a place and a heading in radians;
-- the game answers 1 and the new one appears a moment later, then it is found by its model, as
-- VISE's npc_director library does), kept track of, and taken away when the contract ends.
-- Should spawning not work, nothing breaks: the main script picks its mark out of the crowd.
--
-- The bodyguards (a "detail"): they walk with the mark and watch you. Come too close without a
-- disguise and they warn you; keep coming, aim at the mark where they can see it, or start a
-- fight, and they turn on you while the mark runs. A bodyguard's clothes (contractor_cover.luau)
-- let you walk with them, a police uniform gets you close while they are calm; their lead sees
-- through any disguise in time. Bodies they find put them on alert and the mark is moved.
-- After editing, save contractor.luau too so it reloads with this file.
local C = {
	-- DEMO MODE, for filming: true gives every file but the rooftop ones two bodyguards or more
	-- (lib\contractor_files.luau reads it), and a bodyguard walks the perimeter alone about
	-- every 20 seconds instead of every minute. With Lucia, the woman in the detail is the one
	-- who walks. Save contractor.luau after changing it, so everything reloads.
	demo = false,
	load_wait = 6,      -- seconds a model may take to load
	find_wait = 12,     -- and the new one to appear (5 was too few: 4 to 5 s each at a full house, 16 Dec)
	look_every = 0.25,  -- seconds between looks for a new one (each look asks the game to search the
	                    -- area: every frame was too much for slower PCs, 2026-12-16)
	share_models = 2,   -- at most this many different models among one role's people (bodyguards,
	                    -- a crew): each new model is more for the game to load and draw the first time
	find_radius = 6,    -- metres from its spot it is looked for
	delete_far = 60,    -- at the end, what is farther than this from you is taken away; nearer
	                    -- people go about their day (and the game clears them later)
	close = 7,          -- metres from the mark the detail will not let you come without a disguise
	warn_after = 2.0,   -- seconds seen that close before they warn you
	turn_after = 3.0,   -- and seconds more, still that close, before they draw
	near_fade = 0.5,    -- how fast that fades while none of them sees you (seconds a second)
	native_near = 35,   -- the game's own detection (a detail with native = true): the guards are your
	                    -- enemies to the game from this many metres, so it is the game that notices you
	sight = 30,         -- metres within which they see you aim at the mark
	arm = false,        -- give bodyguards the police loadout (WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED):
	                    -- the game froze the first time it ran (2026-12-13), so it is off
	body_sight = 22,    -- metres within which the mark or a guard sees a body
	alert_for = 120,    -- seconds the detail stays on alert after a body is found
	patrol_every = 55,  -- seconds (about) between one guard's walks round the perimeter,
	patrol_far = 22,    -- how far from the mark he goes,
	patrol_for = 28,    -- and for how long
	demo_every = 20,    -- seconds between walks in demo mode
	notice = 15,        -- metres within which a guard notices what you do
	running = 0.35,     -- suspicion a second for running where they see it,
	raised = 0.9,       -- a gun raised,
	over = 0.6,         -- standing over a body
	lead_reach = 10,    -- metres within which their lead looks hard at a disguise,
	lead_rate = 0.3,    -- how fast he sees through it (a second, close up),
	calm_down = 0.1,    -- and how fast suspicion fades when they see nothing
	vip_close = 3.0,    -- at a party aboard: metres from the mark a guest may not linger in,
	vip_rate = 0.14,    -- how fast the bodyguards notice one who does (a second),
	lead_close = 3.5,   -- and metres from their lead a stranger in security's clothes is noticed in
	guest_close = 2.5,  -- at a party: metres from one of their security a guest (swimwear, party clothes) is looked at in,
	guest_rate = 0.22,  -- and how fast he sees you are no guest of theirs (a second)
	lure_for = 18,      -- seconds a guard looks into a whistle or a coin before he goes back
	witness = 6,        -- metres from someone going down within which a guard who sees YOU knows it was you
}

local N = vise.native.call
local TAG = "contractor: crew: "
local STEALTH = require("contractor_stealth")   -- who sees what: view cones, walls, bushes
local function use(f)   -- (the offline tests put a world of their own here)
	N = f
	STEALTH.use(f)
end

local M = { C = C, use = use }
if C.demo then
	vise.log(TAG .. "DEMO MODE: two bodyguards or more on every file, a perimeter walk every " .. C.demo_every .. " s")
end

-- Model keys (64-bit, as the game knows them; the names are Menyoo's).
M.MARKS = {
	plain = { "0x13BB5F7616899F6D", "0xF8BC61E07CA8A431", "0x2A183FEB65E84A8C" },   -- young locals
	suit = { "0x37E46824DE0001A9", "0x05FE32FB3876D61D" },                          -- corporate formal (M, F)
	rich = { "0x69BE63292F881387", "0xBE1A87B5EF38F084", "0xA2EFDCFD54060A34", "0xFD8BE3600D59CC8B" },
	night = { "0x4754418711B410C1", "0xF445696978A971D6" },                         -- club VIP, yacht club (F)
	cartel = { "0x981AF9CDFF8A08EC" },                                              -- cartel hotel (M)
	guard = { "0x0F020235CF8C75C3", "0x51048E72E85EB5C5" },                         -- a guard, as the mark
}
M.GUARDS = {
	security = { "0x0F020235CF8C75C3", "0x7A0560E1931C1ECE", "0x6D7137FE5BA42A8B" },
	escort = { "0x4A492270AE764890", "0x4A5FBDC56F8AAE85", "0x3B0B638338D40714" },
	cartel = { "0x108784DACF931E96", "0xC6B3819144CF441A", "0xB4CF8F8E15A66567" },
}
-- When Lucia plays, one woman in the detail (CONFIG.women_guards), so she has clothes to take.
M.WOMEN = {
	security = { "0x15F5FCD02A72293B" },  -- Security Guard (F), as the men's s_m_x_aa_securityguard_00
	escort = { "0x19C1DCF503E4D576" },    -- Bank Security Guard (F)
	cartel = { "0xD507B1E6ED90A635" },    -- Guardia Gang (F)
}

-- The women's models (a detail's one woman keeps hers).
local WOMAN = {}
for _, l in M.WOMEN do
	for _, m in l do
		WOMAN[m] = true
	end
end

-- A handle as text for the event bus (handles are 16 raw bytes).
function M.hex(h)
	return (string.gsub(h, ".", function(ch)
		return string.format("%02x", string.byte(ch))
	end))
end
M.CARS = {
	open = { "0xE35F4C932B2E9C3F", "0x30034415462A23E1" },                          -- Windsor Drop, Vigero ZX convertible
	fast = { "0x4892BE1F9E76DE37", "0x541613F9417C82BA", "0xEAAF21F38026627D", "0x503D4B6178ED53FF" },
	suv = { "0xAC66DA55BED1EB5F", "0x40992EE4E6B8203D", "0xE10EC77986103679", "0x2E0B7176D1978A5C", "0x4BAA0F622BBAB2AD" },
}
M.LOADOUT, M.REASON = 0xADBC0C67, 0x066532DD   -- lo_police_officer, LoadOut (as VISE's npc_director)

local function yes(v)
	return v == true or (type(v) == "number" and v ~= 0)
end
local function ask(name, sig, ...)
	local ok, v = pcall(N, name, sig, ...)
	return ok and yes(v)
end
local function valid(h)
	return type(h) == "string" and #h == 16 and vise.native.handle_valid(h)
end
local function exists(h)
	return valid(h) and ask("ENTITY::DOES_ENTITY_EXIST", "h->b", h)
end
local function dead(h)
	return ask("ENTITY::IS_ENTITY_DEAD", "h->b", h)
end
local function pos(h)
	local ok, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
	if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
		return x, y, z
	end
	return nil
end
-- A model key as "0x" and 16 upper-case hex digits.
local function key(v)
	if type(v) == "string" and string.match(v, "^0[xX]%x+$") then
		local hex = string.upper(string.sub(v, 3))
		return "0x" .. string.rep("0", 16 - #hex) .. hex
	elseif type(v) == "number" then
		return string.format("0x%016X", math.floor(v))
	end
	return nil
end

M.yes, M.valid, M.exists, M.dead, M.pos = yes, valid, exists, dead, pos

function M.pick(list, n)
	return list[((n or math.random(#list)) - 1) % #list + 1]
end

-- Spawning works here: VISE 0.5.0 or later, and its spawning not switched off.
function M.available()
	return vise.native.resolve("VISE::_CREATE_PED") ~= nil
end

-- A walkable point near x, y, z (or that point itself).
function M.walkable(x, y, z, reach)
	local ok, nx, ny, nz = pcall(N, "PATH::_FIND_CLOSEST_NAVMESH_POINT", "v3,f32,i32->v3", x, y, z, reach or 8.0, 3)
	if ok and type(nz) == "number" and not (nx == 0 and ny == 0) and (nx - x) ^ 2 + (ny - y) ^ 2 < (reach or 8) ^ 2 * 4 then
		return nx, ny, nz
	end
	return nil
end
function M.ground(x, y, z, reach)
	local nx,ny,nz=M.walkable(x,y,z,reach)
	if nx then return nx,ny,nz end
	return x,y,z
end

-- Story 4289E7 uses a grounded pedestrian lookup. Never use the unchecked
-- fallback in ground() for a land contract. Preserve deck placement elsewhere.
function M.water(x,y,z)
    local out=buffer.create(16)
    local ok,wet=pcall(N,"WATER::GET_WATER_HEIGHT","v3,buf->b",x,y,z,out)
    if not ok or wet==nil then return nil end
    return yes(wet) and buffer.readf32(out,0)>=z-0.35
end
function M.land(x,y,z,reach)
    local safe=buffer.create(16)
    local a,b,c
    -- Both native variants occur in the story scripts. Never trust their
    -- output unless it is local, dry and supported by collision geometry.
    for flag=1,0,-1 do
        local ok,hit=pcall(N,"PATH::GET_SAFE_COORD_FOR_PED","v3,b,buf,i32->b",x,y,z,flag==1,safe,flag)
        if ok and yes(hit) then
            a,b,c=buffer.readf32(safe,0),buffer.readf32(safe,4),buffer.readf32(safe,8)
            if (a-x)^2+(b-y)^2<=reach^2 and math.abs(c-z)<7 and (a~=0 or b~=0) then break end
            a=nil
        end
    end
    if not a then a,b,c=M.walkable(x,y,z,reach) end
    -- A failed short-range navmesh query does not imply there is no floor.
    -- Use the original dry-ground probe with tighter slope/elevation limits.
    local direct=not a or not ((a-x)^2+(b-y)^2<=reach^2 and math.abs(c-z)<7)
    if direct then a,b,c=x,y,z end
    local height=buffer.create(16)
    local normal=buffer.create(16)
    local got,floorHit=pcall(N,"MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD","v3,buf,buf->b",a,b,c+2.5,height,normal)
    if not got or not yes(floorHit) then return nil,direct and "noPathOrGround" or "ground" end
    local floor=buffer.readf32(height,0)
    local up=buffer.readf32(normal,8)
    if not (math.abs(floor-c)<(direct and 1.2 or 1.6) and up>=(direct and 0.9 or 0.78) and up<=1.01) then return nil,"slope" end
    local wet=M.water(a,b,floor)
    if wet==nil then return nil,"probe" end
    if wet then return nil,"water" end
    return a,b,floor,direct
end
function M.spread(x,y,z,points,minGap)
    for _,e in ipairs(points) do
        if (e.x-x)^2+(e.y-y)^2<minGap^2 then return false end
    end
    return true
end
function M.land_near(x,y,z,points,radius)
    local phase=math.random()*math.pi*2
    local why
    for i=0,7 do
        local r=if i==0 and #points==0 then 0 else radius*(0.45+0.07*i)
        local a=phase+i*2.399963
        local ax,ay,az=M.land(x+r*math.cos(a),y+r*math.sin(a),z,6)
        if ax and M.spread(ax,ay,az,points,3.5) then return ax,ay,az end
        why=ax and "spacing" or ay
    end
    return nil,why
end
function M.collision(x,y,z)
    pcall(N,"STREAMING::REQUEST_COLLISION_AT_COORD","v3->",x,y,z)
end
function M.in_water(h)
    return ask("ENTITY::IS_ENTITY_IN_WATER","h->b",h)
end
-- Only correct our own land actors during their first seconds in the world.
function M.check_land(sq,clock)
    for _,e in ipairs(sq.list) do
        if e.land and e.st=="have" and not e.down and M.exists(e.h) and not M.dead(e.h) then
            e.landUntil=e.landUntil or clock+2
            if M.in_water(e.h) then
                local x,y,z=M.land_near(e.x,e.y,e.z,sq.list,11)
                if x and pcall(N,"ENTITY::SET_ENTITY_COORDS_NO_OFFSET","h,v3,b,b,b,f32->",e.h,x,y,z+0.15,false,false,false,0.0) then
                    e.x,e.y,e.z=x,y,z
                    vise.log(TAG.."returned to land "..e.role)
                end
            end
            if clock>=e.landUntil then e.land=nil end
        end
    end
end

function M.on_road(x, y, z)
	return ask("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z)
end

-- ---- Orders ----------------------------------------------------------------------------------
function M.hold(h)
	pcall(N, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
function M.arm(h)
	if not C.arm then
		return
	end
	pcall(N, "WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED", "h,u32,u32->", h, M.LOADOUT, M.REASON)
end
function M.armour(h, amount)
	for zone = 0, 5 do
		pcall(N, "PED::_FORCE_SET_PED_ARMOUR_ON_BODY_PART", "h,f32,i32,b->", h, amount, zone, false)
	end
end
-- Walks about within `r` metres of a point, stopping now and then (VISE's npc_director call).
function M.stroll(h, x, y, z, r)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, false)
	return pcall(N, "TASK::TASK_WANDER_IN_AREA", "h,v3,f32,f32,f32,b->", h, x, y, z, r, 2.0, 6.0, false)
end
function M.wander(h)
	pcall(N, "TASK::TASK_WANDER_STANDARD", "h,f32,i32->", h, 10.0, 0)
end
function M.stand(h, ms)
	pcall(N, "TASK::TASK_STAND_STILL", "h,i32->", h, ms)
end
-- Keeps `ox` metres to the side of and `oy` metres behind or ahead of the leader.
function M.escort(h, leader, ox, oy)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, true)
	return pcall(N, "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "h,h,v3,f32,i32,f32,b,b,b,b,b->", h, leader, ox, oy, 0.0,
		1.0, -1, 1.5, true, false, false, false, false)
end
function M.face(h, other, ms)
	pcall(N, "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "h,h,i32,f32,f32,f32->", h, other, ms or 3000, 0, 0, 0)
end
-- Fights `target` (VISE's npc_director call, threat response 16).
function M.attack(h, target)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, false)
	pcall(N, "TASK::TASK_COMBAT_PED", "h,h,u32,i32,i32,i32->", h, target, 0, 16, 0, 0)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
function M.flee(h, from)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, false)
	pcall(N, "TASK::TASK_FLEE_PED", "h,h,i32,u64->", h, from, 0, "0x0000000000000000")
end
-- The route to a contract's pink circle, in the circle's own colour (the user's call, 20 Dec 2026:
-- pink, not the blue waypoint a player's own one replaces). MAP::_PLAYER_ADD_ROUTE_TO_BLIP (0, the
-- blip; read from the game's code, as VISE's game_ui destination.set_blip). It shares the player's
-- route with the map's waypoint: a waypoint of your own takes over, and once it is gone (cleared,
-- or reached) the route to the circle comes back. MAP::IS_WAYPOINT_ACTIVE and _GET_WAYPOINT_COORDS
-- tell the two apart. Called every tick with the circle (nil: none) and the clock.
M.rt = nil
local function route_add(r)
	pcall(N, "MAP::_PLAYER_ADD_ROUTE_TO_BLIP", "i32,i32->", 0, r.blip)
	r.added = (r.added or 0) + 1
	if r.added <= 3 then
		vise.log(TAG .. string.format("route to the pink circle at %.0f, %.0f (blip %d)", r.x, r.y, r.blip))
	end
end
function M.route(blip, x, y, clock)
	local r = M.rt
	if type(blip) ~= "number" or blip == 0 or type(x) ~= "number" or type(y) ~= "number" then
		if r ~= nil then
			if not r.theirs then
				pcall(N, "MAP::SET_WAYPOINT_OFF", "->")
			end
			M.rt = nil
		end
		return
	end
	if r == nil or r.blip ~= blip then
		r = { blip = blip, x = x, y = y, next = clock + 2 }
		M.rt = r
		route_add(r)
		return
	end
	if clock < r.next then
		return
	end
	r.next = clock + 2
	local on = ask("MAP::IS_WAYPOINT_ACTIVE", "->b")
	local ok, wx, wy = pcall(N, "MAP::_GET_WAYPOINT_COORDS", "->v3")
	local theirs = on and ok and type(wx) == "number" and type(wy) == "number"
		and (math.abs(wx - r.x) > 30 or math.abs(wy - r.y) > 30) or false
	if theirs ~= (r.theirs or false) then
		r.theirs = theirs
		vise.log(TAG .. (theirs and "a waypoint of your own: the route to the circle waits" or "the route to the circle is ours"))
	end
	if on then
		r.seen = true
	elseif r.seen then   -- (yours was cleared or reached, or ours was: the circle's route again)
		r.seen = false
		route_add(r)
	elseif not r.told then
		r.told = true
		vise.log(TAG .. "the route to the circle does not show as a waypoint")
	end
end
-- Into a car's front left seat, then off driving about; false when they are not in it.
function M.drive(h, car, speed)
	for _, seat in { -1, 0 } do
		pcall(N, "PED::SET_PED_INTO_VEHICLE", "h,h,i32->", h, car, seat)
		if ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", h, false) then
			pcall(N, "VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", car, true, true, false)
			pcall(N, "TASK::TASK_VEHICLE_DRIVE_WANDER", "h,h,f32,u32,b->", h, car, speed or 12.0, 0, false)
			pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
			return true
		end
	end
	return false
end

local function delete(h)
	pcall(N, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
	if ask("ENTITY::IS_ENTITY_A_PED", "h->b", h) then
		if pcall(N, "PED::DELETE_PED", "buf->", buffer.fromstring(h)) and not exists(h) then
			return
		end
	end
	pcall(N, "ENTITY::DELETE_ENTITY", "buf->", buffer.fromstring(h))
end
M.remove = function(h)   -- taken away now (made the script's first, so the game lets it go)
	delete(h)
	return not exists(h)
end
local function release(h)
	pcall(N, "ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED", "buf->", buffer.fromstring(h))
end

-- ---- A squad: what one contract made ----------------------------------------------------------
-- Each entry: { kind = "ped" | "car", role, model, x, y, z, hd (degrees), st = "load" | "find" |
-- "have" | "failed", h }. One is spawned at a time; tick it a few times a second.
local Squad = {}
Squad.__index = Squad

-- shared.cs 126830-126835 keeps the blip ID after attachment.
function M.attach_marker(e,call,mark)
    e.blip=mark(e.h)
    if e.blip then
        pcall(call,"MAP::_BLIP_SET_ATTACHED_ENTITY","i32,h,u32,i32,b->",e.blip,e.h,0x48C76438,0,true)
    end
end

local function aligned(call,id,x,y,z)
    local ok,a,b,c=pcall(call,"MAP::GET_BLIP_COORDS","i32->v3",id)
    return ok and type(c)=="number" and (x-a)^2+(y-b)^2+(z-c)^2<=3^2
end
-- A pin belongs to exactly one actor. Repair missing or stale pins independently.
function M.repair_marker(pin,clock,call,mark,off,x,y,z)
    local state="tracking"
    if pin.blip then
        local ok,exists=pcall(call,"MAP::DOES_BLIP_EXIST","i32->b",pin.blip)
        if ok and (exists==false or exists==0) then
            pin.blip=nil
        elseif not aligned(call,pin.blip,x,y,z) then
            state="moved"
            pcall(call,"MAP::SET_BLIP_COORDS","i32,v3->",pin.blip,x,y,z+1)
            if not aligned(call,pin.blip,x,y,z) and clock>=(pin.replaceAt or 0) then
                off(pin.blip);pin.blip=nil
            end
        end
    end
    if not pin.blip and clock>=(pin.replaceAt or 0) then
        pin.replaceAt=clock+2
        M.attach_marker(pin,call,mark)
        state=pin.blip and "rebuilt" or "missing"
    end
    return state
end

function M.squad(cars)
	return setmetatable({ list = {}, claimed = {}, cars = cars ~= false }, Squad)
end

function Squad:add(kind, role, model, x, y, z, hd, ready)
	if kind == "car" and not self.cars then
		return
	end
	model = key(model)
	if kind == "ped" and C.share_models > 0 and not WOMAN[model] then
		self.used = self.used or {}
		local used = self.used[role] or {}
		self.used[role] = used
		if not table.find(used, model) then
			if #used >= C.share_models then
				self.n = (self.n or 0) + 1
				model = used[(self.n - 1) % #used + 1]
			else
				table.insert(used, model)
			end
		end
	end
	local e = { kind = kind, role = role, model = model, x = x, y = y, z = z, hd = hd or 0, st = "load", ready = ready }
	table.insert(self.list, e)
	return e   -- e.aboard = true: on a boat's deck (not put down on the ground under it)
end

-- What was made is where it was asked for: a same-model ped or vehicle of the world's nearby is
-- not taken for it (peds within 2.5 m of the spot, cars 4 m, boats where they were looked for).
local function at_spot(e, h)
	local x, y = pos(h)
	local r = e.kind == "ped" and 2.5 or (e.boat and C.find_radius + 14 or 4)
	return x ~= nil and (x - e.x) ^ 2 + (y - e.y) ^ 2 <= r * r
end
local function model_of(h)
	local ok, m = pcall(N, "ENTITY::GET_ENTITY_MODEL", "h->u64", h)
	return ok and key(m) or nil
end
-- VISE accepts an asynchronous create request but does not give us its
-- handle. Only outbreak actors opt into the native type-1 set search.
-- Snapshot first so bystanders and pre-existing same-model peds stay out.
local function near_spawn(e)
    local created,set=pcall(N,"ITEMSETS::CREATE_ITEMSET","b->i32",true)
    if not created or type(set)~="number" or set<0 then return nil end
    local handles={}
    local ok=pcall(function()
        local found=N("ENTITY::_GET_ENTITIES_NEAR_POINT","v3,f32,i32,i32->i32",e.x,e.y,e.z,12,set,1)
        if type(found)~="number" or found<0 then error("ped query unavailable") end
        local count=N("ITEMSETS::GET_ITEMSET_SIZE","i32->i32",set)
        if count<found then error("incomplete ped query") end
        for i=0,count-1 do
            local item=N("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET","i32,i32->i32",i,set)
            if yes(N("MISC::_DOES_ITEM_HAVE_VALID_BASE","i32->b",item)) then
                local h=N("MISC::_GET_ENTITY_FROM_ITEM","i32->h",item)
                if valid(h) then handles[h]=true end
            end
        end
    end)
    pcall(N,"ITEMSETS::DESTROY_ITEMSET","i32->",set)
    if ok then return handles end
    return nil
end
-- Only outbreak slots opt in. Check the actual ground coordinate just
-- before submitting the asynchronous request. Reuse the local census for
-- identifying the new ped; a missing census is not an empty street.
local CLEARANCE=4
local function vacant(e,x,y,z,me)
    local site=e.site
    local a,b,c=M.land(x,y,z,4)
    if not a then return nil,b end
    if (a-site.x)^2+(b-site.y)^2>30^2 or math.abs(c-site.z)>=6 then return nil,"outside" end
    for _,other in ipairs(e.group) do
        if other~=e and other.st=="find" and (a-other.x)^2+(b-other.y)^2<CLEARANCE^2 then
            return nil,"pending"
        end
    end
    local spot={x=a,y=b,z=c}
    local before=near_spawn(spot)
    if not before then return nil,"query" end
    if valid(me) then
        local px,py,pz=pos(me)
        if px and (a-px)^2+(b-py)^2+(c-pz)^2<=CLEARANCE^2 then return nil,"player" end
    end
    for h in pairs(before) do
        local px,py,pz=pos(h)
        if not px then return nil,"coords" end
        if (a-px)^2+(b-py)^2+(c-pz)^2<=CLEARANCE^2 then return nil,"occupied" end
    end
    spot.before=before
    return spot
end

local function prepare_spawn(e,clock,me)
    local site=e.site
    local reason
    -- Try the queued point first, then two alternatives per update. Expand
    -- from the blocked point to the rest of the same site on later passes.
    for attempt=0,2 do
        local x,y=e.x,e.y
        if attempt>0 then
            local k=e.probes or 0
            e.probes=k+1
            local angle=e.hd*math.pi/180+k*2.399963
            local r=6+(k%3)*2
            if k>=4 then x,y=site.x,site.y;r=5+(7*k)%23 end
            x,y=x+r*math.cos(angle),y+r*math.sin(angle)
            if (x-site.x)^2+(y-site.y)^2>30^2 then x,y=2*e.x-x,2*e.y-y end
        end
        local spot,why=vacant(e,x,y,site.z,me)
        if spot then
            if reason or e.waitingSpot then
                vise.log(string.format("%ssafe spot %s after=%s moved=%.1fm",TAG,e.role,
                    reason or e.waitingSpot,math.sqrt((spot.x-e.x)^2+(spot.y-e.y)^2)))
            end
            e.x,e.y,e.z,e.before=spot.x,spot.y,spot.z,spot.before
            e.waitingSpot,e.probes,e.resumeAt=nil,nil,nil
            return true
        end
        reason=reason or why
        if why=="query" then break end
    end
    if clock>=(e.noteAt or 0) then
        vise.log(TAG.."waiting for safe spot "..e.role.." reason="..tostring(reason))
        e.noteAt=clock+10
    end
    e.waitingSpot,e.resumeAt=reason,clock+1
    return false
end

-- Do not let a delayed request steal a later one of the same model.
local function belongs(e,x,y,z)
    local d=(x-e.x)^2+(y-e.y)^2+(z-e.z)^2
    for _,other in ipairs(e.group or {}) do
        if other~=e and other.st=="find" and other.model==e.model
            and (x-other.x)^2+(y-other.y)^2+(z-other.z)^2<d then return false end
    end
    return true
end
local function new_near_spawn(e,claimed,me)
    if not e.before then return nil end
    local candidates=near_spawn(e)
    if not candidates then return nil end
    local best,dist=nil,12^2
    for h in pairs(candidates) do
        if h==me or claimed[h] or e.before[h] or not exists(h) or model_of(h)~=e.model then continue end
        local x,y,z=pos(h)
        if x then
            local d=(x-e.x)^2+(y-e.y)^2+(z-e.z)^2
            if d<=dist and belongs(e,x,y,z) then best,dist=h,d end
        end
    end
    if best then vise.log(string.format("%s%s matched itemset %.1f m",TAG,e.role,math.sqrt(dist))) end
    return best
end
local function find(e, claimed, me)
	local h = nil
	local mine = nil   -- your own vehicle is never taken for one that was made
	if e.kind ~= "ped" and me ~= nil then
		local ok, v = pcall(N, "PED::GET_VEHICLE_PED_IS_USING", "h,b->h", me, false)
		mine = ok and valid(v) and v or nil
	end
	if e.kind == "ped" then
		local out = buffer.create(16)
		local ok, found = pcall(N, "PED::GET_CLOSEST_PED", "v3,f32,b,b,buf,b,b,b,b->b", e.x, e.y, e.z, C.find_radius,
			true, true, out, false, false, false, false)
		if ok and yes(found) then
			h = buffer.readstring(out, 0, 16)
		end
	else
		-- Its layout checked against the game's own code (its arguments: a point, a radius, a model key and
		-- flags). The flags pick the kind (checked by disassembly): 0 = cars, 0x2000 = boats (the game's
		-- types 9 to 11, VEHICLE::IS_THIS_MODEL_A_BOAT's), 0x1000 = helicopters, 0x4000 = planes. The low
		-- bits leave out some vehicles (not yet known which), so each of these is tried.
		if e.boat == nil then
			e.boat = ask("VEHICLE::IS_THIS_MODEL_A_BOAT", "u64->b", e.model)
		end
		-- (A model that is not a boat to the game is looked for as each kind in turn: a yacht may be
		-- something else to it.)
		-- One search a look, each kind of search in turn (all eight at once, every frame, was too much).
		local tries = {}
		for _, kind in (e.boat and { 0x2000 } or { 0, 0x7000 }) do
			for _, low in { 0, 0x2, 0x40, 0x42 } do
				table.insert(tries, kind + low)
			end
		end
		e.try = (e.try or 0) % #tries + 1
		local flags = tries[e.try]
		local ok, v = pcall(N, "VEHICLE::GET_CLOSEST_VEHICLE", "v3,f32,u64,i32->h", e.x, e.y, e.z,
			C.find_radius + (e.boat and 14 or 4), e.model, flags)
		if ok and valid(v) and v ~= me and v ~= mine and not claimed[v] and exists(v) and model_of(v) == e.model
			and at_spot(e, v) then
			h = v
			e.flags = flags
		end
	end
    if e.trackSpawn then
        if valid(h) and h~=me and not claimed[h] and not (e.before and e.before[h])
            and exists(h) and at_spot(e,h) and model_of(h)==e.model then
            local x,y,z=pos(h)
            if x and belongs(e,x,y,z) then return h end
        end
        return new_near_spawn(e,claimed,me)
    end
	if not valid(h) or h == me or h == mine or claimed[h] or not exists(h) or not at_spot(e, h) then
		return nil
	end
	return model_of(h) == e.model and h or nil
end

-- What vehicle is nearest a spot (any model; for the log when a car or boat is not found).
function M.near_note(e)
	local kind = e.boat and 0x2000 or 0
	local ok, v = pcall(N, "VEHICLE::GET_CLOSEST_VEHICLE", "v3,f32,u64,i32->h", e.x, e.y, e.z, 40, "0x0000000000000000", kind + 1)
	if not ok or not valid(v) or not exists(v) then
		return string.format(" (a %s: nothing of its kind within 40 m)", e.boat and "boat" or "car")
	end
	local okm, m = pcall(N, "ENTITY::GET_ENTITY_MODEL", "h->u64", v)
	local x, y, z = M.pos(v)
	return string.format(" (a %s: nearest of its kind %s, %.0f m off, at height %.1f)", e.boat and "boat" or "car",
		okm and key(m) or "?", x and math.sqrt((x - e.x) ^ 2 + (y - e.y) ^ 2) or -1, z or 0)
end

function Squad:retry_missing(e,clock)
    self.watches=self.watches or {}
    table.insert(self.watches,{kind="ped",role=e.role,model=e.model,x=e.x,y=e.y,z=e.z,
        before=e.before,group=self.list,trackSpawn=true,untilAt=clock+30,check=clock+0.5,slot=e})
    e.st,e.t,e.look_at,e.late,e.resumeAt="load",nil,nil,nil,clock+3
end
local function watch_late(self,clock,me)
    if not self.watches then return end
    for i=#self.watches,1,-1 do
        local w=self.watches[i]
        if clock<w.check then continue end
        w.check=clock+1
        local h=find(w,self.claimed,me)
        if h then
            local e=w.slot
            if e.st=="load" then
                -- The original finally appeared. Resolve it through the usual
                -- claim and protection callbacks instead of creating another.
                e.st,e.before,e.x,e.y,e.z,e.t,e.resumeAt,e.look_at="find",w.before,w.x,w.y,w.z,clock,nil,nil
                vise.log(TAG..w.role.." recovered before retry")
            elseif w.before and at_spot(w,h) and not dead(h) then
                -- Only remove a verified new arrival at the old point.
                delete(h)
                vise.log(TAG..w.role.." late duplicate removed")
            end
            table.remove(self.watches,i)
        elseif clock>=w.untilAt then table.remove(self.watches,i) end
    end
end

-- A remote model can stream normally. Defer the final native request if the
-- player rushed the location before terrain or model streaming finished.
function M.can_spawn(d,visible)
    return d>=95 or (d>=15 and visible==false)
end
local function placement_clear(e,me)
    local x,y=pos(me)
    if not x then return false end
    local d=math.sqrt((e.x-x)^2+(e.y-y)^2)
    if d>=95 then return true end
    local ok,visible=pcall(N,"CAMERA::IS_SPHERE_VISIBLE","v3,f32->b",e.x,e.y,e.z+1,e.kind=="ped" and 2 or 7)
    return ok and M.can_spawn(d,visible)
end
function Squad:tick(clock, me, stamp)
    watch_late(self,clock,me)
	-- Every model this squad needs is asked for at once, so they load side by side while the
	-- first is made (not one after another as each one's turn comes), and again every 2 s.
	if clock >= (self.ask_at or 0) then
		self.ask_at = clock + 2
		for _, e in self.list do
			if e.st == "load" then
				pcall(N, "STREAMING::REQUEST_MODEL", "u64->", e.model)
			end
		end
	end
	-- Made, but not found in time: it may still come, untracked (a second yacht). Looked for every
	-- 2 s for a minute and taken away.
	for _, e in self.list do
		if e.st == "failed" and e.late ~= nil and clock >= (e.late_next or 0) then
			e.late_next = clock + 2
			local h = find(e, self.claimed, me)
			if h ~= nil then
				e.late = nil
				delete(h)
				vise.log(string.format("%s%s %s came late: taken away", TAG, e.kind, e.role))
			elseif clock > e.late then
				e.late = nil
			end
		end
	end
	for _, e in self.list do
		if e.st == "load" then
            if e.resumeAt and clock<e.resumeAt then continue end
			if e.t == nil then
				e.t = clock
				pcall(N, "STREAMING::REQUEST_MODEL", "u64->", e.model)
			end
			local loaded = ask("STREAMING::HAS_MODEL_LOADED", "u64->b", e.model)
			if loaded or clock - e.t > C.load_wait then
				if not loaded and not e.waitingSpot then
					vise.log(string.format("%s%s %s %s: its model had not loaded after %d s, made anyway", TAG, e.kind,
						e.role, e.model, C.load_wait))
				end
				local native = e.kind == "ped" and "VISE::_CREATE_PED" or "VISE::_CREATE_VEHICLE"
                local start,checked
                if e.trackSpawn then
                    e.group=self.list
                    start=stamp and stamp()
                    local ready=prepare_spawn(e,clock,me)
                    checked=stamp and stamp()
                    if not ready then
                        if start and checked-start>10 then
                            vise.log(string.format("%stiming blocked %s check=%.1f ms",TAG,e.role,checked-start))
                        end
                        return
                    end
                end
                if self.guardSpawn then
                    self.waitForView=not placement_clear(e,me)
                    if self.waitForView then
                        e.before=nil
                        return
                    end
                end
                local ok, r = pcall(N, native, "u64,v3,f32->i32", e.model, e.x, e.y, e.z, math.rad(e.hd))
                if e.trackSpawn then
                    local done=stamp and stamp()
                    local timing=done and string.format(" check=%.1f ms create=%.1f ms",checked-start,done-checked) or ""
                    vise.log(string.format("%srequest %s %.1f %.1f %.1f snapshot=%s%s",TAG,e.role,e.x,e.y,e.z,tostring(e.before~=nil),timing))
                end
				if ok and r == 1 then
					e.st, e.t = "find", clock
				else
					e.st = "failed"
					vise.log(string.format("%s%s %s %s: not taken (%s)", TAG, e.kind, e.role, e.model, tostring(ok and r or "error")))
					pcall(N, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", e.model)
				end
			end
			return
		elseif e.st == "find" then
            -- A slow response should not block the rest of an outbreak.
            local slow=e.trackSpawn and clock-e.t>2
            if clock < (e.look_at or 0) then
                if slow then continue end
                return
            end
            e.look_at=clock+(slow and 1 or C.look_every)
			local h = find(e, self.claimed, me)
			if h ~= nil then
				e.h, e.st = h, "have"
				self.claimed[h] = true
				pcall(N, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
				if e.kind == "ped" then
					-- (the game now counts them as a mission's people, as it does the story's: this tells
					-- contractor_moves.luau they are ours, so ASSASSINATE still shows on them)
					pcall(vise.events.emit, "contractor_ours", M.hex(h))
					pcall(N, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", h, true)
					pcall(N, "ENTITY::SET_ENTITY_ALPHA", "h,i32,b->", h, 255, false)
					if not e.aboard then
						pcall(N, "ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "h,b->b", h, false)
					end
				end
				pcall(N, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", e.model)
				vise.log(string.format("%s%s %s is there (%.1f s)%s", TAG, e.kind, e.role, clock - e.t,
					e.flags and string.format(", found with flags 0x%X", e.flags) or ""))
				if e.ready then
					pcall(e.ready, h)
				end
            elseif slow and clock-e.t<=C.find_wait then
                continue
			elseif clock - e.t > C.find_wait then
				e.st, e.late = "failed", clock + 60
				pcall(N, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", e.model)
				vise.log(string.format("%s%s %s %s: not found after %d s%s", TAG, e.kind, e.role, e.model, C.find_wait,
					e.kind == "car" and M.near_note(e) or ""))
			end
			return
		end
	end
end

-- Everyone of a role there (alive or not), in the order they were asked for.
function Squad:all(role)
	local out = {}
	for _, e in self.list do
		if e.role == role and e.st == "have" and exists(e.h) then
			table.insert(out, e.h)
		end
	end
	return out
end
function Squad:get(role)
	return self:all(role)[1]
end
-- Still being made: nil. Otherwise whether any of the role came.
function Squad:came(role)
	local any, busy = false, false
	for _, e in self.list do
		if e.role == role then
			busy = busy or e.st == "load" or e.st == "find"
			any = any or e.st == "have"
		end
	end
	if busy then
		return nil
	end
	return any
end
function Squad:busy()
	for _, e in self.list do
		if e.st == "load" or e.st == "find" then
			return true
		end
	end
	return false
end

-- The contract is over: far things go, near people walk off, the rest is the game's again.
-- `keep`: a handle left alone (the main script lets the mark go itself).
-- Keep the same physical bodies at the scene, independent of job lifetime.
-- Only hand control back once the scene has streamed away, or on script unload.
local bodies,nextSweep={},0
function M.keep_body(h)
    if bodies[h] then return true end
    if not dead(h) or not ask("ENTITY::IS_ENTITY_A_PED","h->b",h) then return false end
    pcall(N,"ENTITY::SET_ENTITY_AS_MISSION_ENTITY","h,b,b->",h,true,true)
    bodies[h]=true
    return true
end
function M.release_bodies(clock,x,y,unload)
    if not unload and clock<nextSweep then return end
    nextSweep=clock+2
    for h in pairs(bodies) do
        if not exists(h) then
            bodies[h]=nil
        else
            local bx,by=pos(h)
            if unload or (bx and (bx-x)^2+(by-y)^2>200^2 and not ask("ENTITY::IS_ENTITY_ON_SCREEN","h->b",h)) then
                release(h)
                bodies[h]=nil
            end
        end
    end
end
function Squad:clear(px, py, keep)
	for _, e in self.list do
		local h = e.h
		if e.st == "have" and h ~= keep and exists(h) then
			local x, y = pos(h)
			local far = x == nil or (x - px) ^ 2 + (y - py) ^ 2 > C.delete_far ^ 2
			if e.sweep and x ~= nil and (x - px) ^ 2 + (y - py) ^ 2 > 30 ^ 2 then
				far = true   -- a yacht goes unless you are on it (or right by it)
			end
			if e.kind == "car" then
				pcall(N, "ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, false)   -- a moored party boat floats again
			end
			if e.kind=="ped" and M.keep_body(h) then
				-- Already retained for the scene.
			elseif far or e.removeOnClear then
				delete(h)
			else
				if e.kind == "ped" and not dead(h) and not e.aboard and not ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", h, false) then
					pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, false)
					pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, false)
					M.wander(h)
				end
				release(h)
			end
		elseif e.st == "load" or e.st == "find" or (e.st == "failed" and e.late ~= nil) then
			if e.st ~= "load" then
				local late = find(e, self.claimed, nil)
				if late ~= nil then
					delete(late)
				end
			end
			pcall(N, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", e.model)
		end
		e.st = "gone"
	end
end

-- What the detail sees of you: your clothes (role), running, a gun up (raised), standing over a
-- body (yours, or a guard's).
function M.you(me, px, py, pz, bodies, detail, role, raised, run_speed)
	local function near(b)
		if not exists(b) or M.hidden[b] then
			return false
		end
		local x, y, z = pos(b)
		return x ~= nil and (x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2 < 9
	end
	local over = false
	for _, b in bodies or {} do
		over = over or near(b)
	end
	for g in detail and detail.is_down or {} do
		over = over or near(g)
	end
	local ok, speed = pcall(N, "ENTITY::GET_ENTITY_SPEED", "h->f32", me)
	return { role = role, raised = raised, over = over,
		running = ok and type(speed) == "number" and speed > run_speed and ask("PED::IS_PED_ON_FOOT", "h->b", me) }
end

-- ---- The detail: the mark's bodyguards ------------------------------------------------------
-- state: "calm", "wary" (they told you to back off), "alert" (a body was found: the mark is
-- moved, everyone is jumpy), "hostile" (they draw; the mark runs).
--
-- Who a disguise fools (role, from contractor_cover.luau): "guard" (a bodyguard's own clothes)
-- lets you walk with them; "police" lets you close while they are calm; "civilian" or "none"
-- is a stranger, warned off. With two or more bodyguards the first is their lead, the
-- enforcer: he knows his people and the police that work with them, so no disguise fools him
-- for long. Being seen doing something odd (running, a gun raised, standing over a body)
-- fills the suspicion meter; full, they see through you.
local Detail = {}
Detail.__index = Detail
M.hidden = {}      -- bodies you hid (contractor_moves.luau says): nobody finds them
local LIVE = nil   -- the contract's detail, for the whistle and the coin

-- Down: dead, or knocked out, or on the ground hurt (the checks the cover script uses). Asked
-- once per person per tick (Detail:tick clears what is kept).
local DOWN = {}
local function down(h)
	local v = DOWN[h]
	if v == nil then
		v = not exists(h) or dead(h) or ask("PED::WAS_PED_KNOCKED_OUT", "h->b", h) or ask("PED::IS_PED_INCAPACITATED", "h->b", h)
			or ask("PED::_IS_INCAPACITATED", "h,b,b->b", h, false, false) or ask("PED::_IN_DOWNED_MOTION_STATE", "h->b", h)
		-- (Never TASK::IS_PED_IN_WRITHE: the game reads a ped's data there unchecked, and on someone
		-- half made or being taken away it faults and the game crashes soon after: 13 Dec 2026.)
		DOWN[h] = v
	end
	return v
end
M.down = down

local function dist(a, b)
	local ax, ay, az = pos(a)
	local bx, by, bz = pos(b)
	if ax == nil or bx == nil then
		return 1e9
	end
	return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + ((az - bz) * 0.5) ^ 2)
end

-- On board: within a yacht's zone ({ x, y, z = its lowest deck, r }) and up on its deck.
function M.aboard(zone, h)
	local x, y, z = pos(h)
	-- (zone.drop: how far under the deck still counts; a barge's deck is low, so there you must be on it)
	return x ~= nil and (x - zone.x) ^ 2 + (y - zone.y) ^ 2 <= zone.r ^ 2 and z >= zone.z - (zone.drop or 1.5)
end

function M.detail(mark, guards)
	local d = setmetatable({ mark = mark, guards = guards, state = "calm", near = 0, warned_at = nil, sus = 0,
		lead = #guards >= 2 and guards[1] or nil, is_down = {}, found = {}, patrol_at = nil, away = nil,
		alert_left = 0, said = {} }, Detail)
	LIVE = d
	for i, g in guards do
		M.hold(g)
		M.arm(g)
		d:follow(i)
	end
	return d
end

-- What the contract's text says of them.
function Detail:brief()
	return "有 " .. #self.guards .. " 名保镖。"
end

function Detail:follow(i)
	local g = self.guards[i]
	-- A guard in a car or a boat stays in it (he goes with it).
	if ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", g, false) then
		return
	end
	-- A guard posted somewhere (a yacht's deck) keeps to his post.
	local p = self.posts and self.posts[g]
	if p ~= nil then
		if exists(g) and not down(g) then
			if p.stay then
				-- On a boat (no ground to walk on for the game's people): he stands his post.
				M.stand(g, 600000)
				if p.hd then
					pcall(N, "ENTITY::SET_ENTITY_HEADING", "h,f32->", g, p.hd)
				end
			else
				M.stroll(g, p[1], p[2], p[3], 2)
			end
		end
		return
	end
	if exists(g) and not down(g) and exists(self.mark) then
		M.escort(g, self.mark, (i % 2 == 1) and 1.4 or -1.4, -1.2 - math.floor((i - 1) / 2) * 1.3)
	end
end

function Detail:alive()
	table.clear(DOWN)
	local n = 0
	for _, g in self.guards do
		if exists(g) and not down(g) then
			n += 1
		end
	end
	return n
end
-- Bodyguards killed (knocked out ones are not counted against you).
function Detail:killed()
	local n = 0
	for _, g in self.guards do
		if (self.died and self.died[g]) or (exists(g) and dead(g)) then
			n += 1
		end
	end
	return n
end
function Detail:total()
	return #self.guards
end

-- By sight (lib\contractor_stealth.luau): ahead of them, nothing solid in between, no leaves.
local function sees(g, other)
	return (STEALTH.sees(g, other))
end

-- Someone of the detail sees you: by sight, or by being aware of you.
function Detail:seen_by(me)
	for _, g in self.guards do
		if exists(g) and not down(g) and sees(g, me) then
			return g
		end
	end
	return nil
end

-- Someone went down: a guard (or the mark) who sees it happen, or who sees you right beside it.
function Detail:witness(victim, me)
	local close = dist(victim, me) < C.witness
	for _, g in { self.mark, table.unpack(self.guards) } do
		if g ~= victim and exists(g) and not down(g) and not dead(g)
			and (STEALTH.sees_body(g, victim) or (close and g ~= self.mark and sees(g, me))) then
			return g
		end
	end
	return nil
end

-- A whistle or a coin at x, y, z: the nearest guard within `r` metres of it who is free comes over
-- to look, his back to his post. Returns how many come (0 or 1).
function Detail:lure(x, y, z, r)
	if self.state == "hostile" or self.afloat or (self.zone ~= nil and not self.land) or self.away ~= nil then
		return 0
	end
	local best, bd = nil, r
	for i, g in self.guards do
		if exists(g) and not down(g) and not ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", g, false) then
			local gx, gy, gz = pos(g)
			local d = gx and math.sqrt((gx - x) ^ 2 + (gy - y) ^ 2 + (gz - z) ^ 2) or 1e9
			if d < bd and d > 1.5 then
				best, bd = i, d
			end
		end
	end
	if best == nil then
		return 0
	end
	local gx, gy, gz = M.ground(x, y, z, 4)
	M.stroll(self.guards[best], gx, gy, gz, 1.5)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", self.guards[best], true)
	self.away = { i = best, left = C.lure_for, lure = true }
	vise.log(string.format("%sa guard comes to look (%.0f m)", TAG, bd))
	return 1
end

function Detail:turn(me, why)
	if self.state == "hostile" then
		return
	end
	self.state = "hostile"
	self.why = why
	vise.log(TAG .. "the detail draws: " .. why)
	pcall(vise.events.emit, "contractor_blown", "the detail saw through you and drew")
	for _, g in self.guards do
		if exists(g) and not down(g) then
			M.attack(g, me)
		end
	end
	if exists(self.mark) and not dead(self.mark) and not ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", self.mark, false) then
		if self.zone ~= nil and self.zone.keep then
			M.stand(self.mark, 600000)   -- (a barge: running is into the water and out of the contract)
		else
			M.flee(self.mark, me)
		end
	end
end

-- A body was found: the mark is taken away from it, the detail stays jumpy for a while.
function Detail:alarm(body)
	self.state, self.alert_left, self.sus = "alert", C.alert_for, math.max(self.sus, 0.25)
	self:recall()
	if exists(self.mark) and not dead(self.mark) and exists(body) then
		if self.zone ~= nil then
			M.stand(self.mark, 600000)   -- aboard there is nowhere to go: the mark stays put
		elseif ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", self.mark, false) then
			-- (in a car, a hostage in yours among them: they stay in it)
		else
			M.flee(self.mark, body)
		end
		self.moved_at = 0
	end
end

-- The guard sent round the area comes back.
function Detail:recall()
	local a = self.away
	if a ~= nil then
		self.away = nil
		local g = self.guards[a.i]
		local p = self.posts and self.posts[g]
		if a.lure and p ~= nil and p.stay and exists(g) and not down(g) then
			M.stroll(g, p[1], p[2], p[3], 1.2)   -- (back to his post on foot)
		else
			self:follow(a.i)
		end
	end
end

-- Now and then, while all is calm, one bodyguard (never the lead) walks the perimeter on his
-- own: the moment to take him and his clothes. Returns true when one sets off.
function Detail:patrol(dt)
	if self.away ~= nil then
		self.away.left -= dt
		local g = self.guards[self.away.i]
		if self.away.left <= 0 or not exists(g) or down(g) or self.state ~= "calm" then
			self:recall()
		end
		return false
	end
	if self.state ~= "calm" or #self.guards == 0 or self.zone ~= nil or self.afloat then
		self.patrol_at = nil
		return false
	end
	local every = C.demo and C.demo_every or C.patrol_every
	self.patrol_at = (self.patrol_at or every * (0.5 + math.random())) - dt
	if self.patrol_at > 0 then
		return false
	end
	self.patrol_at = every * (0.7 + math.random() * 0.6)
	local i = #self.guards
	local g = self.guards[i]
	if self.lead == g or not exists(g) or down(g) then
		return false
	end
	local mx, my, mz = pos(self.mark)
	if mx == nil then
		return false
	end
	local a = math.random() * math.pi * 2
	local r = C.patrol_far * (0.75 + math.random() * 0.5)
	local x, y, z = M.ground(mx + math.cos(a) * r, my + math.sin(a) * r, mz, 6)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", g, true)
	M.stroll(g, x, y, z, 4)
	self.away = { i = i, left = C.patrol_for }
	vise.log(string.format("%sa bodyguard walks the perimeter, %.0f m from the mark", TAG, r))
	return true
end

-- Five times a second. dist: metres from you to the mark; aiming: you aim at the mark;
-- you: { role = "guard" | "police" | "civilian" | "none", running, raised (a gun up), over
-- (standing over a body) }; bodies: other people you put down. Returns "warn" once when they
-- tell you to back off, "suspect" when the meter passes half, "found" when a body is found,
-- "patrol" when a guard walks off alone, and "turn" once when they draw.
function Detail:tick(dt, me, d_mark, aiming, you, bodies)
	table.clear(DOWN)
	STEALTH.tick(dt)
	self.stat_t = (self.stat_t or 0) + dt
	if self.stat_t >= 120 then
		self.stat_t = 0
		vise.log(TAG .. STEALTH.stats())
	end
	if self.state == "hostile" or #self.guards == 0 then
		return nil
	end
	you = you or {}
	-- The one who turned to warn you goes back to the mark's side.
	if self.facing ~= nil then
		self.facing.left -= dt
		if self.facing.left <= 0 then
			self:follow(self.facing.i)
			self.facing = nil
		end
	end
	for _, g in self.guards do
		if ask("PED::IS_PED_IN_COMBAT", "h,h->b", g, me) then
			self:turn(me, "a guard is in a fight with you")
			return "turn"
		end
	end
	-- A guard going down: seen, they draw; unseen, he is a body for them to find. One who
	-- gets up again raises the alarm himself.
	self.down_t, self.up_t, self.died = self.down_t or {}, self.up_t or {}, self.died or {}
	for i, g in self.guards do
		local raw = not exists(g) or down(g)
		if exists(g) and dead(g) then
			self.died[g] = true
		end
		self.down_t[g] = raw and (self.down_t[g] or 0) + dt or 0
		self.up_t[g] = raw and 0 or (self.up_t[g] or 0) + dt
		local now = raw and (self.down_t[g] >= 1 or not exists(g) or dead(g))
		if self.is_down[g] then
			now = self.up_t[g] < 2
		end
		if now and not self.is_down[g] then
			self.is_down[g] = true
			if self.away and self.away.i == i then
				self.away = nil
			end
			if self:witness(g, me) then
				self:turn(me, "they saw a guard go down")
				return "turn"
			end
			vise.log(TAG .. "a guard is down, unseen")
		elseif not now and self.is_down[g] and not M.hidden[g] then
			self.is_down[g] = nil
			self.found[g] = true
			vise.log(TAG .. "a guard came round and raised the alarm")
			self:alarm(g)
			return "found"
		end
	end
	if self:alive() == 0 then
		return nil
	end
	if dead(self.mark) then
		if self:witness(self.mark, me) then
			self:turn(me, "the mark went down in front of them")
			return "turn"
		end
		return nil
	end
	-- Bodies: a guard of theirs, or anyone you put down, seen by the mark or a guard.
	local list = {}
	for g in self.is_down do
		table.insert(list, g)
	end
	for _, b in bodies or {} do
		table.insert(list, b)
	end
	self.body_t = (self.body_t or 0) + dt
	if self.body_t < 1 then
		list = {}
	else
		self.body_t = 0
	end
	for _, b in list do
		if not self.found[b] and not M.hidden[b] and exists(b) then
			for _, w in { self.mark, table.unpack(self.guards) } do
				if exists(w) and not down(w) then
					local far = dist(w, b)
					if far < C.body_sight and STEALTH.sees_body(w, b) then
						self.found[b] = true
						vise.log(string.format("%sa body was found (%.0f m)", TAG, far))
						self:alarm(b)
						return "found"
					end
				end
			end
		end
	end
	if self.state == "alert" then
		self.alert_left -= dt
		if self.alert_left <= 0 then
			self.state = "calm"
		end
	end
	if aiming and d_mark < C.sight and self:seen_by(me) then
		self:turn(me, "you drew on the mark")
		return "turn"
	end
	if self.state ~= "alert" and self:patrol(dt) then
		return "patrol"
	end
	-- Suspicion: what they see you do, and the lead looking closely at a disguise.
	local role = you.role or "none"
	local alert = self.state == "alert"
	-- On a yacht (self.zone): a guest's clothes are trusted too, and a trusted disguise draws
	-- no closer look from the lead; only what you do gives you away.
	local zone = self.zone
	local trusted = role == "guard" or (zone ~= nil and role == "guest") or (role == "police" and not alert)
	local g = self:seen_by(me)
	local was = self.sus
	local rise = 0
	if g ~= nil and dist(g, me) < C.notice then
		if you.running then
			rise += C.running
		end
		if you.raised then
			rise += C.raised
		end
		if you.over then
			rise += C.over
		end
	end
	-- At a party aboard, a disguise still has its limits: a guest who hangs about right by the
	-- mark is noticed, and their lead knows his own people, so security's clothes do not stand
	-- right next to him for long.
	if zone ~= nil and g ~= nil and role == "guest" and d_mark < C.vip_close then
		rise += C.vip_rate
	end
	-- Nor does a guest stand right by their security: up close a guard knows who was let in.
	local by_guard = false
	if zone ~= nil and role == "guest" then
		for _, w in self.guards do
			if exists(w) and not down(w) and dist(w, me) < C.guest_close and sees(w, me) then
				by_guard = true
				break
			end
		end
		if by_guard then
			rise += C.guest_rate
		end
	end
	local lead = self.lead
	if zone ~= nil and role == "guard" and lead ~= nil and exists(lead) and not down(lead) and dist(lead, me) < C.lead_close
		and sees(lead, me) then
		rise += C.lead_rate * 0.35
	end
	if lead ~= nil and role ~= "none" and not (zone ~= nil and trusted) and exists(lead) and not down(lead) and sees(lead, me) then
		local dl = dist(lead, me)
		local reach = alert and C.lead_reach * 1.4 or C.lead_reach
		if dl < reach then
			rise += C.lead_rate * (1.25 - dl / reach) * (alert and 1.5 or 1)
		end
	end
	if rise > 0 then
		self.sus = math.min(1, self.sus + rise * dt)
	else
		self.sus = math.max(0, self.sus - C.calm_down * dt)
	end
	if self.sus >= 1 then
		self:turn(me, by_guard and "a guest got too close to security" or zone ~= nil and role == "guest" and d_mark < C.vip_close and "a guest got too close to the mark"
			or (role ~= "none" and role ~= "civilian" and "they saw through your disguise" or "they saw what you were doing"))
		return "turn"
	end
	if self.sus < 0.3 then
		self.said.suspect = nil
	end
	if was < 0.5 and self.sus >= 0.5 and not self.said.suspect then
		self.said.suspect = true
		if g ~= nil then
			M.face(g, me, 2000)
			self.facing = { i = table.find(self.guards, g) or 1, left = 2.3 }
		end
		return "suspect"
	end
	-- Strangers near the mark are warned off (no further for a trusted disguise); on a yacht,
	-- anyone aboard.
	if self.native_seen then
		return nil   -- (the game's own detection is at work on them: it warns and draws, not this)
	end
	local close = alert and C.close * 1.8 or C.close
	local near = d_mark
	if zone ~= nil then
		near = M.aboard(zone, me) and 0 or 1e9
	end
	if trusted or near > close then
		self.near = math.max(0, self.near - dt)
		if self.near == 0 then
			self.said.warn_now = nil
		end
		if self.state == "wary" and self.near == 0 and near > close * 2 then
			self.state = "calm"
		end
		return nil
	end
	if g == nil then
		self.near = math.max(0, self.near - dt * C.near_fade)   -- nobody sees you: it fades
		return nil
	end
	self.near += dt * (alert and 2 or 1)
	if self.state ~= "hostile" and self.near >= C.warn_after and not self.said.warn_now then
		if self.state == "calm" then
			self.state = "wary"
		end
		self.said.warn_now, self.warned_at = true, self.near
		M.face(g, me, 2500)
		self.facing = { i = table.find(self.guards, g) or 1, left = 2.8 }
		return "warn"
	elseif self.said.warn_now and self.near >= C.warn_after + C.turn_after then
		self:turn(me, "you kept coming")
		return "turn"
	end
	return nil
end

-- The game's own detection (17 Dec: "use the game's native detection system but apply it to those
-- NPCs"). A detail with native = true (the party barge's, for now) puts its guards in a group of
-- their own, CONTRACTOR_GUARDS, that hates the player's group while you are near and not in a
-- disguise they trust: to the game they are enemies who have not noticed you yet, so its own
-- perception, its own suspicion (PLAYER::_GET_SUSPICION_LEVEL_OF_PED, a number a person) and its
-- own going-for-you are what happens. Here it is only read: the level is logged as it changes, and
-- a guard the game sent after you turns the whole detail. Layouts by disassembly (17 Dec):
-- ADD_RELATIONSHIP_GROUP u32,buf->b; _IS_RELATIONSHIP_GROUP_ADDED u32->b; _GET_SUSPICION_LEVEL_OF_PED
-- h->f32; SET_PED_RELATIONSHIP_GROUP_HASH h,u32 and SET_RELATIONSHIP_BETWEEN_GROUPS i32,u32,u32 as
-- VISE's own helpers call them.
local GROUP, PLAYER_GROUP = vise.joaat("CONTRACTOR_GUARDS"), 0x6F0783F5
local grp = { made = nil, rel = nil }
local function group_rel(v)
	if grp.made and grp.rel ~= v then
		grp.rel = v
		pcall(N, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", v, GROUP, PLAYER_GROUP)
		vise.log(string.format("%sthe guards' group is %s to you", TAG, v == 5 and "an enemy" or "nothing"))
	end
end
local function group_make()
	if grp.made == nil then
		local was = ask("PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", GROUP)
		if not was then
			pcall(N, "PED::ADD_RELATIONSHIP_GROUP", "u32,buf->b", GROUP, buffer.create(16))
		end
		grp.made = was or ask("PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", GROUP)
		vise.log(string.format("%sthe guards' own group %08x: %s", TAG, GROUP, grp.made and (was and "there already" or "made")
			or "the game would not make it: the game's own detection is not used"))
	end
	return grp.made
end
function M.native_off()   -- the contract is over: they are nothing to you
	group_rel(3)
end
function Detail:watchers(me, you)
	if not group_make() then
		self.native = false
		return
	end
	self.enrolled = self.enrolled or {}
	local near, top, fight = false, 0, nil
	for _, g in self.guards do
		if exists(g) and not down(g) then
			if not self.enrolled[g] then
				self.enrolled[g] = true
				pcall(N, "PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", g, GROUP)
				pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", g, false)
			end
			if dist(g, me) < C.native_near then
				near = true
			end
			local ok, v = pcall(N, "PLAYER::_GET_SUSPICION_LEVEL_OF_PED", "h->f32", g)
			if ok and type(v) == "number" and v == v and v > top then
				top = v
			end
			if fight == nil and ask("PED::IS_PED_IN_COMBAT", "h,h->b", g, me) then
				fight = g
			end
		end
	end
	local role = you and you.role or "none"
	local trusted = role == "guard" or (self.zone ~= nil and role == "guest") or (role == "police" and self.state ~= "alert")
	group_rel((self.state == "hostile" or (near and not trusted)) and 5 or 3)
	local step = math.floor(top * 10 + 0.5)
	if step ~= self.native_step then
		self.native_step = step
		vise.log(string.format("%sthe game's own detection: suspicion %.2f (you: %s%s)", TAG, top, role, near and ", near" or ""))
	end
	if top > 0.02 then
		self.native_seen = true
	end
	self.native_level = top
	if fight ~= nil and self.state ~= "hostile" then
		vise.log(TAG .. "a guard went for you on the game's own say-so")
		self:turn(me, "they made you")
	end
end

-- The detection meter (drawn at the top of the screen by lib\contractor_buff.luau, which hears it
-- on the event bus): how near the detail is to drawing on you. It fills while a guard sees you
-- where you should not be (full: they draw; they warn you on the way) and empties when you are
-- out of their sight. Where the game's own detection is at work (above) nothing is drawn: the
-- game shows its own.
local tick0 = Detail.tick
function Detail:tick(dt, me, d_mark, aiming, you, bodies)
	local r = tick0(self, dt, me, d_mark, aiming, you, bodies)
	if self.native then
		self:watchers(me, you)
	end
	local v, label, hot = 0, "SEEN", self.state == "hostile"
	if self.native_seen then
		v, hot = 0, false
	elseif hot then
		v, label = 1, "THEY KNOW"
	elseif #self.guards > 0 then
		v = math.max(self.sus, math.min(1, self.near / (C.warn_after + C.turn_after)))
		label = self.said.warn_now and "WARNED" or "SEEN"
	end
	self.meter = v
	if v > 0 or (self.told or 0) > 0 then
		self.told = v
		pcall(vise.events.emit, "contractor_seen", { v = v, t = label, hot = hot })
	end
	return r
end

-- The whistle, the coin and the bodies you hide (contractor_moves.luau), on the event bus.
local function unhex(x)
	if type(x) ~= "string" or #x ~= 32 then
		return nil
	end
	return (string.gsub(x, "%x%x", function(b)
		return string.char(tonumber(b, 16))
	end))
end
pcall(vise.events.on, "contractor_lure", function(t)
	local n = 0
	if LIVE ~= nil and type(t) == "table" and tonumber(t.x) and tonumber(t.y) and tonumber(t.z) then
		n = LIVE:lure(tonumber(t.x), tonumber(t.y), tonumber(t.z), tonumber(t.r) or 12)
	end
	pcall(vise.events.emit, "contractor_lured", n)
end)
-- A body put down in bushes (its handle in hex), or picked up out of them again ("-" before it).
pcall(vise.events.on, "contractor_hidden", function(x)
	local off = type(x) == "string" and string.sub(x, 1, 1) == "-"
	local h = unhex(off and string.sub(x, 2) or x)
	if h ~= nil then
		M.hidden[h] = (not off) or nil
		vise.log(TAG .. (off and "a hidden body was picked up again" or "a body was hidden"))
	end
end)

return M
