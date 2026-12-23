-- The Contractor's party barge (scripts\contractor.luau, files with barge = true in
-- contractor_files.luau), driven from lib\contractor_yacht.luau's tick.
--
-- "The showman": the mark shows off his cars on a party barge (the game's Hulls Pontoon, a flat
-- deck 11 m by 29 m with a wheelhouse at one end) that floats down the waterways with a captain
-- at the wheel. The deck is cleared of the game's cargo (shipping containers). On it: supercars
-- with their doors up, a sound system playing (lib\contractor_party.wav, heard from the barge:
-- louder the closer you are), his animal caged in a livestock trailer, the girls, his bodyguards,
-- and a gang's dealers standing guard. Product is hidden in the boots of the SUVs at the open end:
-- go to a boot, it opens, and the game's prompt takes what is in it. Come alongside on the jetski
-- and hold Triangle / Y (F on a keyboard): it is tied up to the barge and you are put on deck.
-- The music covers your steps (running behind a guard is not heard there). A jetski waits at the water's edge on your side (lib\contractor_kit.luau's boat,
-- put out once you are near the barge).
-- Go loud and the guards draw, the girls run, the captain opens the throttle and someone lets
-- the animal out.
--
-- How it is made (vise.log, "contractor: barge:" lines, says how each step went):
--  1. from close by the barge is put on the water at the file's spot (or the first clear water
--     along its line), its cargo is cleared, and it is held still once it floats; if cargo still
--     stands on the deck it is made again (the log draws the deck: # is something in the way);
--  2. the cars and the cage are put on its deck, each at its own place in the barge's own
--     coordinates, and fixed to the deck once they have settled;
--  3. the people are put on the deck; the captain takes the wheel;
--  4. the barge is let go and cruises.
-- If the barge never comes, the contract is void with no penalty.
-- After editing, save contractor.luau too so it reloads with this file.
local C = {
	make_at = 180,      -- metres from the spot the barge is made (the water round it must be loaded)
	area = 70,          -- taking the contract clears the water of barges and boats this far round the spot
	area_keep = 35,     -- (a boat this near you stays, like jetskis, the boat you use and the one put out for you)
	sink = 150,         -- a boat the game will not delete at once is put this far under the sea, out of sight
	sea = 0.0,          -- the water's height
	deck = 2.09,        -- the deck's height above the barge's own middle (measured in the game)
	half_w = 5.0,       -- the deck: this far either side of the middle,
	aft = -14.0,        -- from here (the open end)
	fore = 8.0,         -- to here (the wheelhouse stands beyond)
	settle = 3.0,       -- seconds the barge floats before it is held still for loading
	car_settle = 2.0,   -- seconds a car sits on the deck before it is fixed to it
	attach = true,      -- fix the cars and the cage to the deck (false: they stand on it loose)
	speed = 2.5,        -- metres a second the barge cruises at,
	run = 7.0,          -- and once it is loud
	drop = 1.3,         -- people are made this far above the deck
	stay = 600000,      -- milliseconds people stand about
	clear_r = 20,       -- the water must be clear this far round the barge's middle
	deep = -1.2,        -- and the bed at least this deep under it
	shift = 45,         -- metres along the barge's line each next try is,
	shifts = 4,         -- at most this many either way
	music = false,      -- AssassinSystem does not ship the optional party track.
	music_file = "lib/contractor_party.wav",   -- (in the scripts folder; a .wav or .opus of your own works too)
	music_volume = 3.0, -- how loud (4 at most),
	music_near = 14,    -- full volume within this many metres of the barge's middle,
	music_far = 150,    -- silent from this far
	music_off = 5,      -- seconds after it goes loud the music is cut
	cargo_tries = 3,    -- the barge is made at most this many times while cargo stands on its deck,
	cargo_ok = 1,       -- and this many places in the way are lived with (nothing is put there)
	car_up = 0.5,       -- a car's middle above its wheels when the game cannot say (the cage: cage_up)
	cage_up = 0.8,
	style = 0xC00AB,    -- how the captain steers (the game's driving style: round what is in the way)
	music_r = 26,       -- metres from the barge's middle the music covers running steps
	boot = 1.7,         -- metres from an SUV's boot it opens and is searched from,
	boot_time = 1.2,    -- standing there this many seconds when the game's prompt is not to be had
	prompt = true,      -- the game's own button prompt on an open boot (false: standing there is enough)
	dock = true,        -- the jetski is tied up to the barge: alongside it, hold Triangle / Y (or F)
	dock_reach = 5.0,   -- metres from the hull's side (or its open end) it can be tied up from,
	dock_hold = 0.5,    -- holding the button this many seconds,
	dock_out = 1.5,     -- and how far off the hull it then sits
	hull = 5.5,         -- the hull: this far either side of the barge's middle
	beast_near = 5,     -- metres the animal goes for you from once it is out
	back_for = 40,      -- seconds after someone is put on deck they are put back if they fall in
	brief_after = 6,    -- seconds after the contract is taken it is described
	far_note = 20,      -- seconds between "where the barge is" lines in vise.log
	model = nil,        -- another boat for the barge (a model key; nil: the Pontoon)
}

-- Model keys: the low 64 bits of MurmurHash3 x64_128 of the game's model name.
local PONTOON = "0x786497C08FD081F8"   -- pontoon (Hulls Pontoon); GET_ENTITY_MODEL's low half: 2412806648
-- The show: the game's supercars (emerus, furia, italirsx, thrax, tempesta, zorrusso, vitello, ragno).
local CARS = { "0x9132B1FA6B156C7C", "0x53A3F4AE497E0C3B", "0xFC18EF4CCE88602D", "0x98616824B640027A",
	"0xC5DFEB180225A12A", "0xE2DB600C92AC9F01", "0xB6D4DCD1E5ACCBE0", "0x5CC62112F58B4E42" }
-- The SUVs the product rides in (the crew's: Gallivanter Baller and its like).
local SUVS = { "0xAC66DA55BED1EB5F", "0x40992EE4E6B8203D", "0xE10EC77986103679", "0x2E0B7176D1978A5C", "0x4BAA0F622BBAB2AD" }
local CAGE = "0x590D9A862B150F3B"   -- trailerlivestock: a livestock trailer, for the cage
local BEAST = "0xE7F7F58DC54686D9"     -- crm_tiger_bengal_m_00
-- The girls: the party's women in swimwear (the yacht party's).
local GIRLS = { "0xB54CFC21ABEA6939", "0x8818463C6FCC6F56", "0xCC485E52964117DD", "0xF445696978A971D6", "0xBF0D36F6D7DFAC0E",
	"0x76E2FF92F25766E0" }
local MEN = { "0x005EECF9D1881384", "0x5DC67E7F9021223B" }
-- The dealers standing guard on deck: one of the game's gangs a job (their street models).
local GANGS = {
	{ name = "Kingfishers", models = { "0xC6781EFA67D2DAE7", "0x9BF5447492AEEFE2", "0x259B29E87849AFEE" } },
	{ name = "Guardia", models = { "0x3A978560BD62CDE3", "0x47A40FB31D871395", "0xAD1E45F84BBCB6C0" } },
	{ name = "PTT", models = { "0x304BA43AF11FFCD4", "0xCD6D751BA0862BF7", "0x7BF0A84891A9A1CD", "0x197266AB6312A9B4" } },
	{ name = "Final Chapter", models = { "0xF409F72CEE49EDE6", "0x760B47539CCB62EF", "0x82CE64EDB982F29B" } },
	{ name = "San 4 San", models = { "0x9F0F8592F1316C90", "0xB878414F80DF5B42", "0xAC15C475079DB8C2" } },
	{ name = "La Polilla Negra", models = { "0x052C28DD4E645BE0", "0xE3A74C7B8720055E", "0x7905F33CCFC2E4E3" } },
}
-- What a boot holds: the game's own items (as the Drug Dealer mod names them), asked of the helper
-- plugin as the pay is ("INV A").
local LOOT = {
	{ item = 0xe60d02f5, name = "可卡因", n = { 4, 8 } },
	{ item = 0xbefb879f, name = "大麻", n = { 6, 12 } },
}

-- Where things stand on the deck, in the barge's own coordinates: metres to its right, metres
-- towards the wheelhouse, and the way they face (degrees from the barge's own heading).
local PLACES = {
	-- The show stands three abreast; behind it, at the open end, the SUVs with their boots to the
	-- middle of the deck (an alley across it at -7.5, where the boots are searched).
	cars = { { -3.3, -3.9, 0 }, { 3.3, -3.9, 180 }, { 0, -4.1, 0 } },
	suvs = { { -3.3, -10.9, 180 }, { 3.3, -10.9, 180 } },
	cage = { 3.3, 3.4, 0 },
	mark = { -2.6, 3.6, 150 },
	guards = { { -0.9, 2.4, 200 }, { -3.9, 6.3, 170 }, { -1.2, 5.6, 120 }, { -4.2, 1.4, 60 } },
	posts = { { -1.3, -12.8, 180 }, { 1.3, -12.8, 180 }, { 0, -0.7, 180 }, { 4.4, 7.4, 270 }, { -4.4, 7.6, 90 }, { -4.6, -7.5, 90 } },
	girls = { { -1.6, 4.6, 250 }, { -3.6, 2.6, 20 }, { -2.2, 1.6, 0 }, { -3.9, 4.6, 90 }, { -0.4, 0.2, 180 }, { -1.4, -7.4, 90 },
		{ 1.4, -7.6, 270 }, { 0.4, -1.9, 0 }, { -4.3, -7.5, 90 }, { 4.3, -7.5, 270 } },
	beast = { 1.2, 6.6, 200 },   -- with no cage: held on the deck here
}

local N = vise.native.call
local CREW = require("contractor_crew")
local STEALTH = require("contractor_stealth")
local ok_prompt, Prompt = pcall(require, "prompt_helpers")   -- the game's own button prompt (VISE's library)
if not ok_prompt or type(Prompt) ~= "table" then
	Prompt = nil
end
local TAG = "contractor: barge: "
local M = { C = C, PLACES = PLACES }

local function log(text)
	vise.log(TAG .. text)
end
local function flat(x1, y1, x2, y2)
	return math.sqrt((x1 - x2) ^ 2 + (y1 - y2) ^ 2)
end
local function heading(dx, dy)
	return (math.deg(math.atan2(-dx, dy)) + 360) % 360
end
local function ahead(hd, d)
	local r = math.rad(hd)
	return -math.sin(r) * d, math.cos(r) * d
end

function M.at(c)
	return c.at[1], c.at[2], c.at[3]
end

-- ---- The game's calls (layouts read from the game's code) ---------------------------------------
-- A point lx metres to an entity's right, ly ahead, lz up, in the world.
local function offset0(h, lx, ly, lz)
	local ok, x, y, z = pcall(N, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", h, lx, ly, lz)
	if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
		return x, y, z
	end
	return nil
end
M.offset = offset0   -- (the offline tests put a barge of their own here, and water under it)
local function offset(h, lx, ly, lz)
	return M.offset(h, lx, ly, lz)
end
local zb = buffer.create(16)
-- The ground's height under a point (the bed under water), nil for none.
local function ground0(x, y)
	buffer.writef32(zb, 0, -1000)
	local ok, hit = pcall(N, "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "v3,buf,u64->b", x, y, 60, zb, "0x0000000000000000")
	if ok and CREW.yes(hit) then
		return buffer.readf32(zb, 0)
	end
	return nil
end
M.ground_z = ground0
local function ground_z(x, y)
	return M.ground_z(x, y)
end
local ZERO = string.rep("\0", 16)
local rb_hit, rb_at, rb_n, rb_e = buffer.create(8), buffer.create(32), buffer.create(32), buffer.create(32)
-- Whether a vehicle is over a point of the water already (a ray straight down, vehicles only).
local function boat0(x, y)
	local ok, id = pcall(N, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,u32,h,u32->i32",
		x, y, C.sea + 14, x, y, C.sea - 2, 2, ZERO, 0)
	if not ok or type(id) ~= "number" or id == 0 then
		return false
	end
	buffer.writei32(rb_hit, 0, 0)
	local ok2, st = pcall(N, "SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", id, rb_hit, rb_at, rb_n, rb_e, false)
	return ok2 and st == 2 and buffer.readi32(rb_hit, 0) ~= 0
end
M.boat_at = boat0
local function boat_at(x, y)
	return M.boat_at(x, y)
end
local function put(h, x, y, z)
	pcall(N, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", h, x, y, z, false, false, false, 0.0)
end
local function face(h, hd)
	pcall(N, "ENTITY::SET_ENTITY_HEADING", "h,f32->", h, hd)
end
local function freeze(h, on)
	pcall(N, "ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, on)
end
local function in_water(h)
	local ok, v = pcall(N, "ENTITY::IS_ENTITY_IN_WATER", "h->b", h)
	return ok and CREW.yes(v)
end
-- ENTITY::ATTACH_ENTITY_TO_ENTITY (0x03C05B90, by disassembly): the one fixed, the one it is fixed
-- to, a bone (0: the whole), where and how turned in the second's own coordinates, four flags
-- (the third: it stays solid) and the order of the turns.
local function attach(h, to, lx, ly, lz, yaw)
	pcall(N, "ENTITY::ATTACH_ENTITY_TO_ENTITY", "h,h,i32,v3,v3,b,b,b,b,i32->", h, to, 0, lx, ly, lz, 0.0, 0.0, yaw,
		false, false, true, false, 2)
	local ok, v = pcall(N, "ENTITY::IS_ENTITY_ATTACHED", "h->b", h)
	return ok and CREW.yes(v)
end
local function detach(h)
	pcall(N, "ENTITY::DETACH_ENTITY", "h,b,b->", h, true, true)
end
-- TASK::TASK_VEHICLE_DRIVE_WANDER (h ped, h vehicle, speed, driving style, a flag).
local function cruise(h, boat, speed)
	pcall(N, "VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", boat, true, true, false)
	pcall(N, "TASK::TASK_VEHICLE_DRIVE_WANDER", "h,h,f32,u32,b->", h, boat, speed, C.style, false)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
-- A car's doors (VEHICLE::SET_VEHICLE_DOOR_OPEN 0x04A92E20: h, which door, two flags; 5 is the boot).
-- (The cars' own stereos would not play for a parked car: _TURN_ENTITY_RADIO_ON was taken and
-- _GET_ENTITY_RADIO_IS_ON stayed false. The music is VISE's own player, see music() below.)
local function door(car, n)
	pcall(N, "VEHICLE::SET_VEHICLE_DOOR_OPEN", "h,i32,b,b->", car, n, false, false)
end

-- VEHICLE::_CLEAR_CARGO_FROM_VEHICLE (0x04A7F960, by disassembly: h, a flag): what the game loaded
-- the barge with (shipping containers, crates) is taken off.
local function clear_cargo(h)
	pcall(N, "VEHICLE::_CLEAR_CARGO_FROM_VEHICLE", "h,b->", h, true)
end
-- Whether something stands between two points (a ray; anything solid but people and leaves).
local function ray0(x1, y1, z1, x2, y2, z2)
	local ok, id = pcall(N, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,u32,h,u32->i32",
		x1, y1, z1, x2, y2, z2, 83, ZERO, 0)   -- (the map, vehicles, objects, glass)
	if not ok or type(id) ~= "number" or id == 0 then
		return false
	end
	buffer.writei32(rb_hit, 0, 0)
	local ok2, st = pcall(N, "SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", id, rb_hit, rb_at, rb_n, rb_e, false)
	return ok2 and st == 2 and buffer.readi32(rb_hit, 0) ~= 0
end
M.ray = ray0
-- A model's lowest point under its own middle, as a height, and how far its tail is behind its
-- middle (MISC::GET_MODEL_DIMENSIONS: two corners, three floats each: in the game 17 Dec the emerus
-- read -1.13 -2.75 -0.30 and 1.13 2.37 0.98), or nil for what the game does not say.
local da, db = buffer.create(32), buffer.create(32)
local function wheels(model)
	buffer.fill(da, 0, 0)
	if not pcall(N, "MISC::GET_MODEL_DIMENSIONS", "u64,buf,buf->", model, da, db) then
		return nil, nil
	end
	local y, z = buffer.readf32(da, 4), buffer.readf32(da, 8)
	return (z == z and z < -0.15 and z > -1.6) and -z or nil, (y == y and y < -1.2 and y > -4.5) and -y or nil
end

-- ---- The barge's own coordinates ------------------------------------------------------------------
-- Its middle and its three directions in the world, read from the game (nil if it is gone).
local function frame(h)
	local ox, oy, oz = offset(h, 0, 0, 0)
	local rx, ry, rz = offset(h, 1, 0, 0)
	local fx, fy, fz = offset(h, 0, 1, 0)
	local ux, uy, uz = offset(h, 0, 0, 1)
	if ox == nil or rx == nil or fx == nil or ux == nil then
		return nil
	end
	return { ox = ox, oy = oy, oz = oz, r = { rx - ox, ry - oy, rz - oz }, f = { fx - ox, fy - oy, fz - oz },
		u = { ux - ox, uy - oy, uz - oz }, hd = heading(fx - ox, fy - oy) }
end
-- A place on the deck (lx right, ly towards the wheelhouse, up above the deck) in the world.
local function on_deck(f, lx, ly, up)
	local lz = C.deck + (up or 0)
	return f.ox + f.r[1] * lx + f.f[1] * ly + f.u[1] * lz, f.oy + f.r[2] * lx + f.f[2] * ly + f.u[2] * lz,
		f.oz + f.r[3] * lx + f.f[3] * ly + f.u[3] * lz
end
-- A world point in the barge's own coordinates.
local function to_local(f, x, y, z)
	local dx, dy, dz = x - f.ox, y - f.oy, z - f.oz
	return dx * f.r[1] + dy * f.r[2] + dz * f.r[3], dx * f.f[1] + dy * f.f[2] + dz * f.f[3],
		dx * f.u[1] + dy * f.u[2] + dz * f.u[3]
end
M.frame, M.on_deck, M.to_local = frame, on_deck, to_local
-- Whether something stands on a place of the deck (looked at from 11 m above it down to half a
-- metre over the boards).
local function in_the_way(f, lx, ly)
	local x1, y1, z1 = on_deck(f, lx, ly, 11)
	local x2, y2, z2 = on_deck(f, lx, ly, 0.5)
	return M.ray(x1, y1, z1, x2, y2, z2)
end

-- ---- 1. Clear water -----------------------------------------------------------------------------
-- The file's spot, then spots along the barge's line either way: the first with deep water under
-- the whole barge and no boat on it already.
local function clear_water(x, y, hd, known)
	local fx, fy = ahead(hd, 1)
	local sx, sy = ahead(hd + 90, 1)
	for _, p in { { 0, 0 }, { 15, 0 }, { -15, 0 }, { 0, 5.5 }, { 0, -5.5 }, { 12, 5 }, { -12, -5 }, { 12, -5 }, { -12, 5 } } do
		local px, py = x + fx * p[1] + sx * p[2], y + fy * p[1] + sy * p[2]
		local g = ground_z(px, py)
		if g == nil and not known then
			return false, "the water there is not loaded yet"   -- (only the file's own spot is known water)
		end
		if g ~= nil and g > C.deep then
			return false, string.format("the bed is at %.1f", g)
		end
		if boat_at(px, py) then
			return false, "a boat is there"
		end
	end
	return true
end
local function find_water(c)
	local x, y, hd = c.at[1], c.at[2], c.hd or 0
	local why = "?"
	for k = 0, C.shifts * 2 do
		local d = math.ceil(k / 2) * C.shift * (k % 2 == 0 and -1 or 1)   -- (0, 45, -45, 90, -90 ...)
		local ax, ay = ahead(hd, d)
		local ok, w = clear_water(x + ax, y + ay, hd, d == 0)
		if ok then
			return x + ax, y + ay, d
		end
		why = w
	end
	return nil, why
end

-- ---- 2 and 3. What goes on the deck -----------------------------------------------------------------
-- The deck drawn in the log (a row each two metres from the open end to the wheelhouse, a place
-- each two metres across: # something stands there), and how many of the places things are put
-- on are taken. s.taken[p] marks those.
local function look_deck(s, c)
	local f = s.f
	for ly = C.aft + 1, C.fore, 2 do
		local row = {}
		for lx = -4, 4, 2 do
			table.insert(row, in_the_way(f, lx, ly) and "#" or ".")
		end
		log(string.format("deck %+3d  %s", ly, table.concat(row, " ")))
	end
	s.taken = {}
	local n = 0
	local function check(list, most)
		for i = 1, math.min(most or #list, #list) do
			local p = list[i]
			if in_the_way(f, p[1], p[2]) then
				s.taken[p] = true
				n += 1
			end
		end
	end
	check(PLACES.cars, c.cars or 3)
	check(PLACES.suvs, c.suvs or 0)
	check({ PLACES.cage, PLACES.mark })
	check(PLACES.guards, c.guards or 0)
	check(PLACES.posts, c.posts or 0)
	check(PLACES.girls, c.guests or 0)
	return n
end

local function load_deck(s, job, player)
	local c, sq, f = job.c, s.sq, s.f
	-- The cars, then the cage: each made over its place; then fixed to the deck on its wheels.
	s.fixed = {}
	local function car(role, list, i, p)
		if s.taken[p] then
			return nil
		end
		local x, y, z = on_deck(f, p[1], p[2], 0.9)
		local e = sq:add("car", role, list[(i + s.seed - 1) % #list + 1], x, y, z, (f.hd + p[3]) % 360)
		if e then
			e.place = p
			table.insert(s.fixed, e)
		end
		return e
	end
	for i = 1, math.min(c.cars or 3, #PLACES.cars) do
		car("show", CARS, i, PLACES.cars[i])
	end
	-- The SUVs: each with one kind of product in its boot.
	for i = 1, math.min(c.suvs or 0, #PLACES.suvs) do
		local e = car("suv", SUVS, i, PLACES.suvs[i])
		if e then
			e.loot = LOOT[(i + s.seed) % #LOOT + 1]
		end
	end
	if c.beast ~= false and CAGE ~= nil and not s.taken[PLACES.cage] then
		local p = PLACES.cage
		local x, y, z = on_deck(f, p[1], p[2], 1.2)
		s.cage = sq:add("car", "cage", CAGE, x, y, z, (f.hd + p[3]) % 360)
		if s.cage then
			s.cage.place = p
			table.insert(s.fixed, s.cage)
		end
	end
end

local function people(s, job, player)
	local c, sq, f = job.c, s.sq, s.f
	local okm, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
	local lucia = okm and not CREW.yes(male)
	local team = CREW.GUARDS[c.detail or "cartel"] or CREW.GUARDS.cartel
	local armour = math.min(100, c.armour or 0)
	local function armed(h)
		CREW.arm(h)
		if armour > 0 then
			CREW.armour(h, armour)
		end
	end
	local function add(role, model, p, ready)
		if s.taken[p] then
			return nil   -- (cargo stands there)
		end
		local x, y, z = on_deck(f, p[1], p[2], C.drop)
		local hd = (f.hd + p[3]) % 360
		local e = sq:add("ped", role, model, x, y, z, hd, function(h)
			CREW.hold(h)
			CREW.stand(h, C.stay)
			face(h, hd)
			if ready then
				ready(h)
			end
		end)
		e.aboard, e.place, e.face = true, p, p[3]
		return e
	end
	-- The captain: made on deck by the wheelhouse and put at the wheel.
	local cap = sq:add("ped", "captain", CREW.pick(team, 2), on_deck(f, 0, 7.6, C.drop))
	cap.aboard = true
	cap.ready = function(h)
		CREW.hold(h)
		pcall(N, "PED::SET_PED_INTO_VEHICLE", "h,h,i32->", h, s.barge, -1)
		local okv, v = pcall(N, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", h, false)
		s.wheel = okv and CREW.yes(v)
		log(s.wheel and "the captain is at the wheel" or "the captain could not be put at the wheel: the barge drifts")
	end
	for i = 1, math.min(c.guards or 0, #PLACES.guards) do
		add("guard", CREW.pick(team, i), PLACES.guards[i], armed)
	end
	-- The guards round the deck are a gang's dealers (one of them a woman when Lucia plays, so she
	-- has clothes to take).
	local gang = GANGS[s.seed % #GANGS + 1]
	s.gang = gang.name
	local posts = math.min(c.posts or 0, #PLACES.posts)
	for i = 1, posts do
		local women = lucia and i == posts and CREW.WOMEN[c.detail or "cartel"]
		add("post", women and CREW.pick(women) or CREW.pick(gang.models, i + s.seed), PLACES.posts[i], armed)
	end
	local mark_at = PLACES.mark   -- (never left out: with cargo on his place he takes a guest's)
	for _, p in PLACES.girls do
		if not s.taken[mark_at] then
			break
		end
		mark_at = p
	end
	add("mark", c.mark or CREW.pick(CREW.MARKS[c.look or "rich"] or CREW.MARKS.rich, s.seed), mark_at, function(h)
		if armour > 0 then
			CREW.armour(h, armour)
		end
	end)
	-- The animal: in the cage (fixed to its floor, so it rides with the barge); with no cage, held
	-- on the deck by the wheelhouse.
	if c.beast ~= false then
		local caged = s.cage ~= nil and s.cage.st == "have"
		local p = caged and PLACES.cage or PLACES.beast
		local x, y, z = on_deck(f, p[1], p[2], caged and 1.6 or C.drop)
		local e = sq:add("ped", "beast", BEAST, x, y, z, (f.hd + p[3]) % 360, function(h)
			CREW.hold(h)
			CREW.stand(h, C.stay)
			if caged and CREW.exists(s.cage.h) then
				s.caged = attach(h, s.cage.h, 0.0, 0.0, 0.55, 0.0)
				log(s.caged and "the animal is in the cage" or "the animal could not be fixed in the cage: it is held beside it")
			end
		end)
		e.aboard = true
		s.beast = e
	end
	for i = 1, math.min(c.guests or 0, #PLACES.girls) do
		local man = (i % 5 == 0) == lucia and i > 2   -- (mostly the girls; a man or two)
		add("guest", CREW.pick(man and MEN or GIRLS, i + s.seed), PLACES.girls[i])
	end
end

-- A car or the cage: fixed to the deck at its place, on its wheels (the game says how far a
-- model's wheels are under its middle), its doors up.
local function fix(s, e)
	local p = e.place
	local up, tail = wheels(e.model)
	e.tail = tail or 2.6
	local lz = C.deck + (up or (e.role == "cage" and C.cage_up or C.car_up)) + 0.03
	if C.attach then
		e.fixed = attach(e.h, s.barge, p[1], p[2], lz, p[3])
	end
	if e.role == "show" then
		door(e.h, 0)
		door(e.h, 1)
	end
	log(string.format("the %s at %.1f %.1f, its middle %.2f over the deck (%s), turned %.0f: %s", e.role, p[1], p[2], lz - C.deck,
		up and "the game's measure" or "a guess", p[3],
		C.attach and (e.fixed and "fixed to the deck" or "NOT fixed (it stands loose)") or "loose"))
end

local music
-- The sound system: VISE's own player (vise.audio.play_at: a sound at a place in the world, heard
-- from where the listener is put: your camera), kept on the barge as it moves and started again
-- when the track ends. With no such player in this VISE there is no music.
function music(s, f, clock, on)
	local a = vise.audio
	if type(a) ~= "table" or type(a.play_at) ~= "function" or type(a.move) ~= "function" then
		if not s.music_said then
			s.music_said = true
			log("music: this VISE has no sound player at a place: the party is silent")
		end
		return
	end
	if not on then
		if s.music_id ~= nil then
			pcall(a.stop, s.music_id)
			s.music_id = nil
			log("music: cut")
		end
		return
	end
	local okc, cx, cy, cz = pcall(N, "CAMERA::GET_GAMEPLAY_CAM_COORD", "->v3")
	local okr, _, _, rz = pcall(N, "CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2)
	if okc and okr and type(cx) == "number" and type(cy) == "number" and type(cz) == "number" and type(rz) == "number"
		and cx == cx and rz == rz and (cx ~= 0 or cy ~= 0) and type(a.listener) == "function" then
		if math.abs(rz) > 6.4 then
			rz = math.rad(rz)   -- (degrees after all)
		end
		pcall(a.listener, cx, cy, cz, rz)
	end
	local x, y, z = on_deck(f, 0, 6.5, 1.6)   -- (by the wheelhouse)
	if s.music_id ~= nil then
		local okp, playing = pcall(a.playing, s.music_id)
		if okp and playing then
			pcall(a.move, s.music_id, x, y, z)
			return
		end
		s.music_id = nil
	end
	if clock < (s.music_next or 0) then
		return
	end
	local okp, id = pcall(a.play_at, C.music_file, x, y, z, { volume = C.music_volume, near = C.music_near, far = C.music_far })
	s.music_id = okp and type(id) == "number" and id or nil
	if s.music_id == nil then
		s.music_next = clock + 10
	end
	if not s.music_said then
		s.music_said = true
		log("music: " .. (s.music_id and ("playing " .. C.music_file .. " from the barge") or
			("not played (" .. tostring(id) .. "): is " .. C.music_file .. " in the scripts folder?")))
	end
end

-- ---- While the barge is on --------------------------------------------------------------------------
local function hexes(list)
	local out = {}
	for _, h in list do
		table.insert(out, CREW.hex(h))
	end
	return out
end

local function go_loud(s, job, player, why)
	job.loud, job.alarm = true, true
	s.loud_at = s.last
	log("loud: " .. why)
	for _, e in s.sq.list do
		if e.st == "have" and CREW.exists(e.h) and not CREW.dead(e.h) then
			if e.role == "post" or e.role == "guard" then
				CREW.attack(e.h, player)
			elseif e.role == "guest" then
				CREW.flee(e.h, player)
			elseif e.role == "captain" and s.wheel then
				cruise(e.h, s.barge, C.run)
			end
		end
	end
	-- Someone lets the animal out.
	local b = s.beast
	if b ~= nil and b.st == "have" and CREW.exists(b.h) and not CREW.dead(b.h) then
		if s.caged then
			detach(b.h)
			s.caged = false
		end
		local f = frame(s.barge)
		if f then
			local x, y, z = on_deck(f, PLACES.beast[1], PLACES.beast[2], C.drop)
			put(b.h, x, y, z)
		end
		b.out = true
		CREW.attack(b.h, player)
		log("the animal is out")
		if s.sms then
			s.sms("老虎被放出来了，小心身后。", 6)
		end
	end
end

-- The boots: the SUVs'. Go to one and it opens; the game's own prompt on it (or, where that is not
-- to be had, standing there a moment) takes what is in it: the helper plugin puts the item in
-- your pockets, as it does the pay.
local function boot_prompt_off(s)
	if s.boot_id ~= nil and Prompt ~= nil then
		pcall(Prompt.remove, s.boot_id)
	end
	s.boot_id, s.boot_on = nil, nil
end
local function take(s, e, player)
	e.empty = true
	local l = e.loot
	local n = math.random(l.n[1], l.n[2])
	vise.log(string.format("drug_dealer: INV A %08x %d %s 0", l.item, n, CREW.hex(player)))
	s.searched = (s.searched or 0) + 1
	log(string.format("a boot searched: %d of %s (SUV %d of %d)", n, l.name, s.searched, s.suvs or 0))
	if s.sms then
		s.sms(string.format("从后备厢取走了 %d 份%s。", n, l.name), 5)
	end
end
local function boots(s, player, dt)
	local px, py, pz = CREW.pos(player)
	if px == nil then
		return
	end
	local at = nil
	for _, e in s.fixed do
		if e.role == "suv" and e.loot ~= nil and e.st == "have" and not e.empty and CREW.exists(e.h) then
			local bx, by, bz = offset(e.h, 0, -((e.tail or 2.6) + 0.6), 0)
			if bx and flat(px, py, bx, by) <= C.boot and math.abs(pz - bz) < 2 then
				at = e
			end
		end
	end
	if at ~= s.boot_on then
		boot_prompt_off(s)
	end
	if at == nil then
		s.boot_for = 0
		return
	end
	if not at.open then
		at.open = true
		door(at.h, 5)
		log("a boot is opened")
	end
	if Prompt ~= nil and C.prompt and not s.no_prompt then
		if s.boot_id ~= nil then
			local oke, there = pcall(Prompt.exists, s.boot_id)
			if not oke or not there then
				s.boot_id = nil
			end
		end
		if s.boot_id == nil then
			local ok, id, why = pcall(Prompt.on, at.h, "取走货物", 0, -(at.tail or 2.6), 0.4)
			if ok and type(id) == "number" then
				s.boot_id, s.boot_on = id, at
			else
				s.no_prompt = true
				log("the game's prompt could not be made (" .. tostring(ok and why or id) .. "): standing at a boot takes what is in it")
			end
		end
		if s.boot_id ~= nil then
			local okp, hit = pcall(Prompt.pressed, s.boot_id)
			if okp and hit then
				boot_prompt_off(s)
				take(s, at, player)
			end
			return
		end
	end
	s.boot_for = (s.boot_for or 0) + dt
	if s.boot_for >= C.boot_time then
		s.boot_for = 0
		take(s, at, player)
	end
end

-- Tying up: on a jetski (any boat you ride) alongside the barge or behind its open end, hold
-- Triangle / Y (F on a keyboard). It is fixed to the barge there and, once you are off it, you are
-- put on the deck beside it. Get back on and it is let go.
local function dock_key()
	local i = vise.input
	if type(i) ~= "table" then
		return false
	end
	local ok, v = pcall(i.pad_is_down, "Y")
	if ok and v == true then
		return true
	end
	ok, v = pcall(i.is_key_down, 0x46)
	return ok and v == true
end
M.dock_key = dock_key   -- (the offline tests hold the button here)
local function my_boat(player)
	local ok, v = pcall(N, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", player, false)
	if not ok or not CREW.yes(v) then
		return nil
	end
	local ok2, h = pcall(N, "PED::GET_VEHICLE_PED_IS_USING", "h,b->h", player, false)
	return (ok2 and type(h) == "string" and vise.native.handle_valid(h)) and h or nil
end
local function dock(s, job, player, f, dt)
	job.tip = nil
	local v = my_boat(player)
	local k = s.dock
	if k ~= nil then
		if not CREW.exists(k.h) then
			s.dock = nil
		elseif v == k.h then
			k.t += dt
			if k.left or k.t > 8 then   -- back on it (or never got off): let go
				detach(k.h)
				s.dock, s.dock_wait = nil, true
				log("the jetski is let go")
			end
		elseif v == nil and not k.left then
			k.left = true
			local px, py, pz = CREW.pos(player)
			local lx, ly, lz = 99, 0, 0
			if px then
				lx, ly, lz = to_local(f, px, py, pz)
			end
			if not (math.abs(lx) <= C.half_w and ly >= C.aft and ly <= C.fore and lz > C.deck - 0.3) then
				local x, y, z = on_deck(f, k.dx, k.dy, 1.0)
				put(player, x, y, z)
				log(string.format("you are put on deck at %.1f %.1f, by your jetski", k.dx, k.dy))
			end
		end
		return
	end
	if v == nil or v == s.barge then
		s.dock_for = 0
		return
	end
	local vx, vy, vz = CREW.pos(v)
	if vx == nil then
		return
	end
	local lx, ly, lz = to_local(f, vx, vy, vz)
	local side = math.abs(lx) - C.hull    -- metres off the hull's side,
	local astern = C.aft - 0.5 - ly       -- and behind its open end
	local along = ly >= C.aft - 0.5 and ly <= C.fore + 4 and side <= C.dock_reach
	local behind = astern > 0 and astern <= C.dock_reach and math.abs(lx) <= C.hull + 1
	if not along and not behind then
		s.dock_for = 0
		return
	end
	job.tip = "长按三角键，将船系在驳船旁。"
	if not M.dock_key() then
		s.dock_for, s.dock_wait = 0, nil
		return
	elseif s.dock_wait then
		return
	end
	s.dock_for = (s.dock_for or 0) + dt
	if s.dock_for < C.dock_hold then
		return
	end
	s.dock_for = 0
	-- Where it sits, and where on the deck you are put: the alley by the boots or the gap ahead of
	-- the show (nothing stands there); behind the open end, the middle of it.
	local ax, ay, yaw, dx, dy
	if behind and not along then
		ax, ay, yaw, dx, dy = 0, C.aft - 0.5 - C.dock_out, 90, 0, C.aft + 0.5
	else
		local sgn = lx < 0 and -1 or 1
		ay = math.abs(ly + 7.5) <= math.abs(ly + 0.6) and -7.5 or -0.6
		ax, yaw, dx, dy = sgn * (C.hull + C.dock_out), 0, sgn * 4.5, ay
	end
	if attach(v, s.barge, ax, ay, math.clamp(lz, 0.2, 1.4), yaw) then
		s.dock = { h = v, dx = dx, dy = dy, t = 0 }
		log(string.format("the jetski is tied up at %.1f %.1f (%s)", ax, ay, yaw == 0 and "alongside" or "behind the open end"))
	else
		s.dock_wait = true
		log("the jetski could not be tied up (the game would not fix it to the barge)")
	end
end

-- The contract is over (lib\contractor_yacht.luau's guide, with no job): the music stops, the
-- prompt goes, a jetski tied up is let go.
-- ---- The water is cleared -------------------------------------------------------------------------
-- Every time the contract is taken, the barges and boats round the spot go: an earlier party barge
-- above all (the game will not delete a barge we made, seen 17 Dec, so it is put out of sight:
-- unseen, held still, far under the sea and away from the spot), and whatever else floats there.
-- Jetskis stay, and so do the boat you are in or last used, any other boat near you and the boat
-- put out for you. VEHICLE::GET_CLOSEST_VEHICLE gives one vehicle a look (a model of 0 is any
-- model, by disassembly), so the water is looked over from 21 points, one set of the search's
-- flags a look (0x2000: boats; the low bits leave out some, so each set is tried).
local AREA_FLAGS = { 0x2000, 0x2002, 0x2040, 0x2042 }
local function mkey(v)
	if type(v) == "string" and string.match(v, "^0[xX]%x+$") then
		local hx = string.upper(string.sub(v, 3))
		return "0x" .. string.rep("0", 16 - #hx) .. hx
	elseif type(v) == "number" then
		return string.format("0x%016X", math.floor(v))
	end
	return nil
end
function M.boat_near(x, y, r, flags)
	local ok, v = pcall(N, "VEHICLE::GET_CLOSEST_VEHICLE", "v3,f32,u64,i32->h", x, y, C.sea, r, "0x0000000000000000", flags)
	return (ok and type(v) == "string" and vise.native.handle_valid(v) and CREW.exists(v)) and v or nil
end
-- A boat's model, whether it is a jetski (VEHICLE::_IS_THIS_MODEL_A_JETSKI: a model -> yes or no, by
-- disassembly; one the game cannot tell us about counts as a jetski and stays), and where it is.
function M.boat_info(h)
	local ok, m = pcall(N, "ENTITY::GET_ENTITY_MODEL", "h->u64", h)
	local model = ok and mkey(m) or nil
	local okj, j = false, nil
	if model ~= nil then
		okj, j = pcall(N, "VEHICLE::_IS_THIS_MODEL_A_JETSKI", "u64->b", model)
	end
	local x, y = CREW.pos(h)
	return model or "?", not okj or CREW.yes(j), x, y
end
M.sunk = 0
function M.boat_gone(h)
	freeze(h, false)
	if CREW.remove(h) then
		return "deleted"
	end
	local x, y = CREW.pos(h)
	M.sunk += 1
	pcall(N, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", h, false)
	put(h, (x or 0) + 300, (y or 0) + 25 * (M.sunk % 12), C.sea - C.sink)
	freeze(h, true)
	return "put out of sight"
end
local function clear_area(s, job, player, here_x, here_y, flags)
	local ok1, mine = pcall(N, "PED::GET_VEHICLE_PED_IS_USING", "h,b->h", player, false)
	local ok2, last = pcall(N, "PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
	local ride, barge = job.ride, mkey(C.model or PONTOON)
	local seen, n = {}, 0
	for i = 0, 20 do
		local ring = (i == 0 and 0 or (i <= 8 and 0.4 or 0.8)) * C.area
		local a = i <= 8 and i * math.pi / 4 or (i - 8) * math.pi / 6
		local v = M.boat_near(s.x + math.cos(a) * ring, s.y + math.sin(a) * ring, C.area * 0.32, flags)
		if v ~= nil and not seen[v] then
			seen[v] = true
			local model, jetski, x, y = M.boat_info(v)
			local keep = nil
			if (ok1 and v == mine) or (ok2 and v == last) then
				keep = "yours"
			elseif ride ~= nil and (v == ride.h or (ride.st ~= "have" and x ~= nil and flat(x, y, ride.x, ride.y) < 10)) then
				keep = "put out for you"
			elseif x == nil or flat(x, y, s.x, s.y) > C.area then
				keep = "outside the water that is cleared"
			elseif jetski then
				keep = "a jetski"
			elseif model ~= barge and flat(x, y, here_x, here_y) <= C.area_keep then
				keep = "near you"
			end
			if keep == nil then
				n += 1
				log(string.format("the water is cleared: a %s %.0f m from the spot is %s", model == barge and "party barge of before"
					or "boat (" .. model .. ")", flat(x, y, s.x, s.y), M.boat_gone(v)))
			elseif not s.kept[v] then
				s.kept[v] = true
				log(string.format("the water is cleared: a boat (%s) stays: %s", model, keep))
			end
		end
	end
	return n
end

function M.off()
	local s = M.live
	M.live = nil
	if s == nil then
		return
	end
	pcall(music, s, nil, 0, false)
	boot_prompt_off(s)
	if s.dock ~= nil and CREW.exists(s.dock.h) then
		detach(s.dock.h)
	end
	s.dock = nil
end

function M.tick(job, player, clock, sms, wanted, here_x, here_y)
	local c = job.c
	local s = job.barge
	if s == nil then
		s = { c = c, x = c.at[1], y = c.at[2], state = "wait", started = clock, seed = math.random(1, 97), last = clock, kept = {} }
		job.barge = s
	end
	M.live = s
	local dt = math.max(0, math.min(1, clock - s.last))
	s.last, s.sms = clock, sms
	if s.sq == nil or s.sq:came("mark") ~= true then
		job.setup_at, job.look_stop = clock, clock + 75
	end
	if not s.said and clock - s.started >= C.brief_after then
		s.said = true
		sms(string.format("%s在派对驳船上展示座驾。音乐可以掩盖你的动静。", job.who or "目标"), 9)
	end
	local d = flat(s.x, s.y, here_x, here_y)
	-- From the moment the contract is taken until the barge is put out, the water round the spot is
	-- cleared (twice a second, one set of flags a look; all four at once right before the barge).
	if s.state == "wait" and (clock >= (s.area_at or 0) or d <= C.make_at) then
		s.area_at = clock + 0.5
		for i = 1, d <= C.make_at and #AREA_FLAGS or 1 do
			s.area_n = (s.area_n or 0) % #AREA_FLAGS + 1
			local okc, why = pcall(clear_area, s, job, player, here_x, here_y, AREA_FLAGS[s.area_n])
			if not okc and not s.area_err then
				s.area_err = true
				log("the water could not be cleared: " .. tostring(why))
			end
		end
	end
	if not CREW.available() then
		if d <= C.make_at then
			return "无法生成任务人物，委托已取消，不计失败。"
		end
		return nil
	end
	if s.state == "wait" then
		if d > C.make_at then
			return nil
		end
		local x, y, moved = find_water(c)
		if x == nil then
			log("no clear water at the spot or along its line (" .. tostring(y) .. ")")
			return "驳船未离港，委托取消，不计失败。"
		end
		s.x, s.y = x, y
		job.x, job.y = x, y
		s.sq = CREW.squad(true)
		job.squad = s.sq   -- the main script leaves the mark where we put him
		s.e = s.sq:add("car", "barge", C.model or PONTOON, x, y, C.sea + 0.6, c.hd or 0)
		s.e.sweep = true
		s.state = "barge"
		log(string.format("the barge is put out at %.1f %.1f (%s), %.0f m from you", x, y,
			moved == 0 and "the file's spot" or string.format("%d m along its line", moved), d))
		return nil
	end
	local sq = s.sq
	if s.state == "barge" then
		if s.e == nil then
			if clock >= s.again_at then
				s.e = sq:add("car", "barge", C.model or PONTOON, s.x, s.y, C.sea + 0.6, c.hd or 0)
				s.e.sweep = true
			end
			return nil
		end
		if s.e.st == "failed" then
			return "驳船未到达，委托取消，不计失败。"
		elseif s.e.st ~= "have" then
			return nil
		end
		s.barge = s.e.h
		if s.since == nil then
			s.since = clock
			clear_cargo(s.barge)   -- what the game loaded it with comes off
		end
		if clock - s.since < C.settle then
			return nil
		end
		if s.held ~= s.barge then
			s.held = s.barge
			pcall(N, "VEHICLE::SET_BOAT_ANCHOR", "h,b->", s.barge, true)
			freeze(s.barge, true)
			clear_cargo(s.barge)
			s.look_at = clock + 1.0
			return nil
		elseif clock < s.look_at then
			return nil
		end
		s.f = frame(s.barge)
		if s.f == nil then
			return "驳船失联，委托取消，不计失败。"
		end
		s.tries = (s.tries or 0) + 1
		log(string.format("the barge floats at %.1f %.1f %.2f heading %.0f: held still for loading (barge %d)", s.f.ox, s.f.oy, s.f.oz,
			s.f.hd, s.tries))
		local n = look_deck(s, c)
		if n > C.cargo_ok and s.tries < C.cargo_tries then
			-- Cargo still stands on it: this barge goes and, a moment later, another is made.
			freeze(s.barge, false)
			if CREW.remove(s.barge) then
				log(string.format("%d places are taken by cargo: the barge is made again", n))
				s.e.st = "failed"
				s.e, s.again_at = nil, clock + 1.5
				s.barge, s.since, s.held = nil, nil, nil
				return nil
			end
			freeze(s.barge, true)
			log("the barge could not be taken away to make another")
		end
		log(n == 0 and "the deck is clear" or string.format("%d places are taken by cargo: nothing is put there", n))
		load_deck(s, job, player)
		s.state = "cars"
		return nil
	end
	if s.state == "cars" then
		local waiting = false
		for _, e in s.fixed do
			if e.st == "load" or e.st == "find" then
				waiting = true
			elseif e.st == "have" and not e.done then
				e.since = e.since or clock
				if clock - e.since >= C.car_settle then
					e.done = true
					fix(s, e)
				else
					waiting = true
				end
			elseif e.st == "failed" and not e.done then
				e.done = true
				log(string.format("the %s never came", e.role))
			end
		end
		if waiting then
			return nil
		end
		s.shows, s.suvs = #sq:all("show"), #sq:all("suv")
		people(s, job, player)
		s.state = "people"
		return nil
	end
	if s.state == "people" then
		if sq:busy() then
			return nil
		end
		-- Everyone is aboard: let go, and the captain cruises.
		freeze(s.barge, false)
		pcall(N, "VEHICLE::SET_BOAT_ANCHOR", "h,b->", s.barge, false)
		local cap = sq:get("captain")
		if cap and s.wheel then
			cruise(cap, s.barge, C.speed)
		end
		s.state, s.on_at = "on", clock
		log(string.format("the party: %d cars, " .. s.suvs .. " SUVs with product, %s, %d bodyguards, %d dealers (" .. tostring(s.gang) .. "), %d guests, the mark %s; the barge %s", s.shows,
			(s.beast and s.beast.st == "have") and (s.caged and "the animal caged" or "the animal on deck") or "no animal", #sq:all("guard"), #sq:all("post"),
			#sq:all("guest"), sq:get("mark") and "aboard" or "MISSING", (cap and s.wheel) and "cruises" or "drifts"))
		return nil
	end
	-- The party is on.
	local f = frame(s.barge)
	if f == nil then
		return nil
	end
	s.f = f
	s.x, s.y = f.ox, f.oy
	job.x, job.y, job.z = f.ox, f.oy, f.oz + C.deck
	s.zone = { x = f.ox, y = f.oy, z = f.oz + C.deck, r = 17 }
	if clock >= (s.note_at or 0) then
		s.note_at = clock + C.far_note
		local okv, v = pcall(N, "ENTITY::GET_ENTITY_SPEED", "h->f32", s.barge)
		log(string.format("the barge is at %.1f %.1f heading %.0f, %.1f m/s, %.0f m from you", f.ox, f.oy, f.hd, okv and v or -1,
			flat(f.ox, f.oy, here_x, here_y)))
	end
	-- Anyone who fell in early is put back on their place.
	if clock - s.on_at <= C.back_for and clock >= (s.back_at or 0) then
		s.back_at = clock + 2
		for _, e in sq.list do
			if e.kind == "ped" and e.place and e.st == "have" and (e.backs or 0) < 2 and CREW.exists(e.h) and not CREW.dead(e.h)
				and in_water(e.h) then
				e.backs = (e.backs or 0) + 1
				local x, y, z = on_deck(f, e.place[1], e.place[2], C.drop)
				put(e.h, x, y, z)
				CREW.stand(e.h, C.stay)
				log(string.format("a %s fell in: put back on deck", e.role))
			end
		end
	end
	-- The music: running steps are not heard on the barge while the party is calm.
	if C.music then
		local on = not job.loud or clock - (s.loud_at or clock) < C.music_off
		music(s, f, clock, on)
		if on and not job.loud then
			STEALTH.muffle = { x = f.ox, y = f.oy, r = C.music_r, t = (STEALTH.now or 0) + 2 }
		end
	end
	-- The detail knows its posts (which move with the barge) and the guests.
	local dt2 = job.detail
	if dt2 ~= nil then
		dt2.zone = s.zone
		dt2.posts = dt2.posts or {}   -- (afloat, as on a yacht: nobody is drawn off a moving deck)
		local grew = false
		for _, e in sq.list do
			if (e.role == "post" or e.role == "guard") and e.st == "have" and CREW.exists(e.h) then
				local x, y, z = on_deck(f, e.place[1], e.place[2], 1.0)
				local p = dt2.posts[e.h]
				if p == nil then
					dt2.posts[e.h] = { x, y, z, stay = true, hd = (f.hd + e.face) % 360 }
					local i = table.find(dt2.guards, e.h)
					if i == nil then
						table.insert(dt2.guards, e.h)
						i = #dt2.guards
					end
					dt2:follow(i)
					grew = true
				else
					p[1], p[2], p[3], p.hd = x, y, z, (f.hd + e.face) % 360
				end
			end
		end
		if grew then
			pcall(vise.events.emit, "contractor_crew", hexes(dt2.guards))
		end
		local bg = sq:all("guard")
		if dt2.lead == nil and #bg >= 2 then
			dt2.lead = bg[1]
		end
		if job.mine ~= nil and job.mine ~= s.stood and not job.loud then
			s.stood = job.mine
			CREW.stand(job.mine, C.stay)
		end
	end
	local guests = sq:all("guest")
	if #guests ~= (s.guests_told or 0) then
		s.guests_told = #guests
		pcall(vise.events.emit, "contractor_guests", hexes(guests))
	end
	if not job.loud then
		if dt2 ~= nil and dt2.state == "hostile" then
			go_loud(s, job, player, dt2.why or "the guards drew")
		elseif wanted() > 0 and CREW.aboard(s.zone, player) then
			go_loud(s, job, player, "the police were called while you were aboard")
		end
	end
	-- The animal, out: it goes for you again whenever you come close.
	local b = s.beast
	if b ~= nil and b.out and b.st == "have" and CREW.exists(b.h) and not CREW.dead(b.h) and clock >= (b.again or 0) then
		local x, y = CREW.pos(b.h)
		if x and flat(x, y, here_x, here_y) <= C.beast_near * 4 then
			b.again = clock + 4
			CREW.attack(b.h, player)
		end
	end
	boots(s, player, dt)
	if C.dock then
		dock(s, job, player, f, dt)
	end
	return nil
end

return M
