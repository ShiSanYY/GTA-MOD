-- The Contractor's work at sea (scripts\contractor.luau, files of kind "yacht" in
-- contractor_files.luau): yacht parties and speedboat chases.
--
-- A yacht party: the mark throws a party on their superyacht out at sea (one yacht, a Calder
-- Dibnah or Yakuruna): guests in swimwear on its decks, the mark the one in a suit (or formal
-- wear) with their bodyguards, security posted round the decks. Get aboard in a guest's or
-- security's clothes and nobody looks twice; kill the mark unseen and nobody ever knows you were
-- there (no police at all). Limits: a guest who hangs about right by the mark is noticed, and
-- their lead knows his own security. Aboard in your own clothes, the first guard who sees you
-- warns you off, then draws. Go loud (the security draws on you, or the police get involved
-- while you are aboard) and it is five stars, held there for a while, and more security comes
-- up on deck.
--
-- A speedboat chase (a file with chase = true): the mark cruises on a speedboat (a Speeder 700
-- GT) with a bodyguard, a boat of armed security following. Get close (about 70 m) and they see
-- you: the mark runs flat out, the security turns on you. Let them get too far ahead and they
-- are gone.
--
-- How a party is made (vise.log, "contractor: yacht:" lines, says how each step went):
--  1. open water round the file's spot is looked for (the sea bed felt for: no land, no jetty);
--  2. the yacht is put out, anchored and held still once it floats;
--  3. its decks are read point by point (the height of the yacht's top at each point), and its
--     open decks kept: every level with room to stand (not masts, aerials, rails);
--  4. the people are put on those decks, standing about in the party; anyone who falls in the
--     water in the first seconds is put back.
-- A chase: 1. the same; 2. the boats are put out; 3. the people are put in their seats; the mark
-- cruises, the security boat follows.
-- If the boats never come, the contract is void with no penalty.
-- After editing, save contractor.luau too so it reloads with this file.
local C = {
	look_from = 900,    -- metres from the spot the open water is looked for from,
	clear_r = 45,       -- open water this far round it (no land, no jetty, no shallows),
	deep = -2.0,        -- the sea bed at least this deep,
	ring = 80,          -- the spot moves out this far a ring at a time to find it,
	rings = 3,          -- at most this many rings
	spawn_far = 650,    -- metres from the spot the boats are put out from
	settle = 3.0,       -- seconds a yacht floats before it is moored (anchored and held still)
	sea = 0.0,          -- the sea's height
	-- Reading a yacht's decks:
	scan_step = 1.0,    -- metres between readings,
	scan_w = 14,        -- this far either side of its middle,
	scan_l = 50,        -- and this far fore and aft
	per_tick = 90,      -- outline readings a fifth of a second
	level_gap = 0.35,   -- readings closer in height than this are one level (one deck),
	level_min = 4,      -- and a level is a deck with at least this many readings away from its edges;
	deck_rise = 3.0,    -- the party's decks: no more than this above the lowest (higher up: roofs)
	party_at = 250,     -- metres from the yacht its decks are read again, close up, and the party put on
	scan_tries = 6,     -- a yacht whose decks read as nothing is read again this many times
	hover = 2.2,        -- someone whose middle is this far above their deck (standing: about 1.2) is put
	                    -- back onto it, as is anyone who has sunk into it (middle under 0.4 above it)
	ray_cells = 30,     -- deck columns read with the game's ray test a fifth of a second
	ray_flags = 0xFFFFFFFF,   -- what the ray test hits (everything; only readings over the yacht are kept)
	seat_at = 130,      -- from this close the decks are read again with the ray test over a grid round
	                    -- the yacht (from far off the game has not loaded its whole shape, and the
	                    -- outline is a rough shell that need not sit over the hull):
	grid_r = 30,        -- metres either way from its middle,
	grid_step = 1.5,    -- metres between rays,
	grid_cells = 30,    -- columns read a fifth of a second,
	seat_min = 20,      -- a read with fewer deck points than this is tried again
	seat_every = 4,     -- this many seconds later,
	seat_tries = 8,     -- at most this many times; then everyone is moved down onto the decks read
	float_every = 2,    -- and from as close, every this many seconds, anyone standing still on thin
	float_gap = 1.9,    -- air (their middle this far above what is under them) is put down onto it,
	float_lifts = 4,    -- at most this many times each
	head = 2.0,         -- a surface is a deck to stand on with this much room over it
	flat = 0.85,        -- and its slope's normal at least this upright
	-- The party:
	spacing = 1.5,      -- metres at least between people on deck
	drop = 1.3,         -- people are put this far above the deck (a person's position is their middle,
	                    -- about 1.2 m above their feet)
	stay = 600000,      -- milliseconds people stand about
	rescue_for = 40,    -- seconds after someone is put on deck they are put back if they fall in,
	rescues = 2,        -- at most this many times each
	lock = 120,         -- seconds five stars are held once you go loud
	reinforce = 4,      -- security that comes up on deck when you do
	brief_after = 6,    -- seconds after the contract is taken it is described
	-- A chase:
	chase_range = 290,  -- stream the sea around the player before releasing a moving boat
	cruise = 9.0,       -- metres a second the mark cruises at,
	follow_speed = 14,  -- the security boat keeps up at up to this,
	follow_gap = 14,    -- this many metres behind
	behind = 16,        -- metres apart the boats are put out
	spot_you = 90,      -- once locked on, they see you coming within this many metres
	lose = 450,         -- metres ahead of you the mark gets away at (once running)
	reseat_for = 30,    -- seconds after the boats set out anyone out of their seat is put back
	-- Every contract (M.guide): the game's own objective line at the bottom of the screen, and the
	-- pink route to the contract's circle (a waypoint of your own takes over until it is gone).
	objective = true,
	-- The way there (M.route): the game's own mission route in gold. OFF, and leave it off: on this
	-- game (1.0.2.1 under VODKA) PATH::_STOP_ROUTE_IN_GPS_SLOT and VISE::_START_GPS_ROUTE fault
	-- inside the game (a null read with its native lock held) and the game crashes soon after
	-- (four crashes on 13 Dec 2026). false: the satnav plugin's path, as before.
	gold_route = false,
	gps_slot = 9,
}

-- Where the work is: open sea off the coast (the spot moves out to open water if needed).
local SPOTS = {
	{ name = "SOUTH BEACH", where = "南海滩外海", x = 2300, y = -100 },
	{ name = "OCEAN BEACH", where = "海洋海滩外海", x = 2280, y = 700 },
	{ name = "SOUTH VICE BAY", where = "南罪恶湾", x = 300, y = -2950 },
}
-- The yachts (Menyoo's names): a file's yacht = 1 or 2 picks which comes first; the other is
-- tried if it does not come.
local YACHTS = { "0x253F459366E7DC59", "0x13BE53D008CE965F" }   -- Calder Dibnah, Calder Yakuruna
local YACHT_NAME = { "Dibnah", "Yakuruna" }
-- A chase's boats: the mark's (the first that comes), and the security's.
local RIDES = { "0xEED924E131E0F119", "0x1894B0C683E7E218", "0xA01897A6CC17886A" }   -- Speeder 700 GT, Shitzu Squalo, Pegassi Toros
local ESCORTS = { "0x1894B0C683E7E218", "0xEED924E131E0F119", "0xA01897A6CC17886A" }
-- The party, by sex (Lucia takes a woman's clothes, Jason a man's). The first is the boat's crew.
local GUESTS = {
	m = { "0x4587DF88FA05E4BD", "0x005EECF9D1881384", "0x5DC67E7F9021223B", "0x885AFD55813398D7", "0xA2EFDCFD54060A34",
		"0x7B8A22FFC29A1CE8" },
	-- Boatyard, Hip-Hop Beach Party, Sugardaddy Swim, Young Local Beachgoer Sexy, Yacht Club, Young Resort Tourist Swim
	f = { "0x76E2FF92F25766E0", "0xB54CFC21ABEA6939", "0x8818463C6FCC6F56", "0xCC485E52964117DD", "0xF445696978A971D6",
		"0xBF0D36F6D7DFAC0E" },
}
-- The mark at a party: the one in a suit (M) or formal wear (F).
local MARK = { m = "0x37E46824DE0001A9", f = "0x05FE32FB3876D61D" }   -- Upscale Corporate Formal

local N = vise.native.call
local KIT = require("contractor_kit")
local TAG = "contractor: yacht: "
local CREW = require("contractor_crew")
local MANSION = require("contractor_mansion")   -- the mansion levels, run from here (kind "mansion")
local BARGE = require("contractor_barge")       -- the party barge, run from here (a sea file with barge = true)
local STAGE = require("contractor_stage")       -- long shots at places chosen by hand (a file with stage = ...)
local M = { C = C, SPOTS = SPOTS }

local function log(text)
	vise.log(string.sub(TAG .. text, 1, 250))
end
local function flat(x1, y1, x2, y2)
	return math.sqrt((x1 - x2) ^ 2 + (y1 - y2) ^ 2)
end
-- The game's heading (degrees) of a direction, and back.
local function heading(dx, dy)
	return math.deg(math.atan2(-dx, dy)) % 360
end
local function ahead(hd, d)
	local a = math.rad(hd)
	return -math.sin(a) * d, math.cos(a) * d
end

-- Where a sea file's work is (nil for any other file).
function M.at(c, _px, _py)
	if c.stage then
		return STAGE.at(c)   -- (a long shot at a place chosen by hand: its street door)
	elseif c.kind == "mansion" then
		return MANSION.at(c)
	elseif c.kind ~= "yacht" then
		return nil
	elseif c.barge then
		return BARGE.at(c)
	end
	local s = SPOTS[c.spot or 1] or SPOTS[1]
	return s.x, s.y, 1.0
end

-- ---- What the game is asked ------------------------------------------------------------------
-- The height of the ground under x, y, z (the sea bed, at sea), or nil.
-- MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD (0x03E85910): v3, float* height, the normal's
-- Vector3* (the game skips it when null); returns the hit flag (checked by disassembly).
local zb = buffer.create(4)
local function ground_z(x, y, z)
	buffer.writef32(zb, 0, -1000)
	local ok, hit = pcall(N, "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "v3,buf,u64->b", x, y, z, zb, "0x0000000000000000")
	if ok and CREW.yes(hit) then
		return buffer.readf32(zb, 0)
	end
	return nil
end
-- A point lx metres to a boat's right, ly ahead, lz up, in the world.
local function offset(h, lx, ly, lz)
	local ok, x, y, z = pcall(N, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", h, lx, ly, lz)
	if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
		return x, y, z
	end
	return nil
end
-- The height of an entity's top at x, y. ENTITY::GET_ENTITY_HEIGHT (0x03C0A020): handle, v3,
-- at top, in world coords; returns the float (no pointers; checked by disassembly: a line
-- straight down through the entity at x, y).
local function top_at(h, x, y, z)
	local ok, t = pcall(N, "ENTITY::GET_ENTITY_HEIGHT", "h,v3,b,b->f32", h, x, y, z, true, true)
	if ok and type(t) == "number" and t == t then
		return t
	end
	return nil
end
-- The game's ray test, straight down from z1 to z2: SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE
-- (from, to, flags, an entity left out, options -> its id) and GET_SHAPE_TEST_RESULT (id, hit as
-- 4 bytes, the point and its slope as 16-byte float vectors, the entity, false -> 2 when done;
-- reading it frees the test). Both layouts read from the game's code. The height hit and how
-- upright the surface is, false for nothing hit, nil if the test could not be made.
local ZERO = string.rep("\0", 16)
local rb_hit, rb_at, rb_n, rb_e = buffer.create(8), buffer.create(32), buffer.create(32), buffer.create(32)
local function ray(x, y, z1, z2, skip)
	local ok, id = pcall(N, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,u32,h,u32->i32",
		x, y, z1, x, y, z2, C.ray_flags, skip or ZERO, 0)
	if not ok or type(id) ~= "number" or id == 0 then
		return nil
	end
	buffer.writei32(rb_hit, 0, 0)
	local ok2, st = pcall(N, "SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", id, rb_hit, rb_at, rb_n, rb_e, false)
	if not ok2 or st ~= 2 then
		return nil
	end
	if buffer.readi32(rb_hit, 0) == 0 then
		return false
	end
	return buffer.readf32(rb_at, 8), buffer.readf32(rb_n, 8)
end
-- Every surface under one point of a yacht, top down (a ray from just under each one finds the
-- next): those with room to stand on them, as { z, room }.
local function layers(x, y, top, st)
	local out, from, above = {}, top + 1.5, math.huge
	for k = 1, 5 do
		local z, nz = ray(x, y, from, C.sea - 1)
		if z == nil then
			return nil
		elseif z == false or z <= C.sea + 0.5 then
			if st and k == 1 then
				st[z == false and "miss" or "sea"] += 1
			end
			break
		end
		if st then
			if #st.seen < 6 then
				table.insert(st.seen, string.format("%.1f/%.2f", z, nz))
			end
			st[nz < C.flat and "steep" or above - z < C.head and "cramped" or "deck"] += 1
		end
		if nz >= C.flat and above - z >= C.head then
			table.insert(out, { z = z, room = above - z })
		end
		if nz >= 0 then
			above = z
		end
		from = z - 0.4
	end
	return out
end

-- Anchored and held still (VEHICLE::SET_BOAT_ANCHOR h,b and ENTITY::FREEZE_ENTITY_POSITION h,b:
-- checked by disassembly; the squad lets it float again at the end).
local function moor(h)
	pcall(N, "VEHICLE::SET_BOAT_ANCHOR", "h,b->", h, true)
	pcall(N, "ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, true)
end
local function in_water(h)
	local ok, v = pcall(N, "ENTITY::IS_ENTITY_IN_WATER", "h->b", h)
	return ok and CREW.yes(v)
end
local function in_any(h)
	local ok, v = pcall(N, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", h, false)
	return ok and CREW.yes(v)
end
local function face(h, hd)
	pcall(N, "ENTITY::SET_ENTITY_HEADING", "h,f32->", h, hd)
end
-- Back onto the deck (ENTITY::SET_ENTITY_COORDS_NO_OFFSET: h, v3, three flags, a float).
local function put(h, x, y, z)
	pcall(N, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", h, x, y, z, false, false, false, 0.0)
end
-- Into a seat (-1 the wheel, 0 beside it, 1 and 2 behind).
local function seat(h, boat, n)
	pcall(N, "PED::SET_PED_INTO_VEHICLE", "h,h,i32->", h, boat, n)
	return in_any(h)
end
-- TASK::TASK_VEHICLE_DRIVE_WANDER (h ped, h vehicle, speed, driving style, a flag).
local function cruise(h, boat, speed)
	pcall(N, "VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", boat, true, true, false)
	pcall(N, "TASK::TASK_VEHICLE_DRIVE_WANDER", "h,h,f32,u32,b->", h, boat, speed, 0, false)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
-- TASK::TASK_VEHICLE_FOLLOW (0x044C95C0; checked by disassembly): h driver, h his vehicle, h the
-- one to follow, speed, driving style, the gap (whole metres), a flag.
local function follow(h, boat, target, speed, gap)
	pcall(N, "VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", boat, true, true, false)
	pcall(N, "TASK::TASK_VEHICLE_FOLLOW", "h,h,h,f32,u32,i32,b->", h, boat, target, speed, 0, gap, false)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end

-- ---- 1. Open water ----------------------------------------------------------------------------
-- Places tried, the spot first then rings round it; each needs the sea bed deep under it and
-- all round it. Returns a place, false when none (yet), nil while still looking.
local function open_water(s)
	local w = s.water
	if w == nil then
		w = { cands = { { s.x, s.y } }, at = 1, land = 0, hits = 0 }
		for r = 1, C.rings do
			for k = 0, 7 do
				local a = k * math.pi / 4 + r * 0.4
				table.insert(w.cands, { s.x + math.sin(a) * C.ring * r, s.y + math.cos(a) * C.ring * r })
			end
		end
		s.water = w
	end
	for _ = 1, 5 do
		local cand = w.cands[w.at]
		if cand == nil then
			return false
		end
		w.at += 1
		local land, sea = false, 0
		for k = 0, 8 do
			local x, y = cand[1], cand[2]
			if k > 0 then
				local a = k * math.pi / 4
				x, y = x + math.sin(a) * C.clear_r, y + math.cos(a) * C.clear_r
			end
			local g = ground_z(x, y, 40)
			if g ~= nil then
				w.hits += 1
				if g > C.deep then
					land = true
				else
					sea += 1
				end
			end
		end
		if land then
			w.land += 1
		elseif sea >= 7 then
			return cand
		end
	end
	return nil
end

-- Steps 1 for both: open water found (true), or still looking (false).
local function find_water(s, d)
	if d <= C.look_from then
		local w = open_water(s)
		if w then
			local moved = flat(w[1], w[2], s.x, s.y)
			s.x, s.y = w[1], w[2]
			log(string.format("open water %s, %.0f m from its spot (%d sea bed readings)", s.spot.where, moved, s.water.hits))
			return true
		elseif w == false then
			if s.water.hits == 0 or s.water.land == 0 then
				s.water = nil   -- nothing loaded there yet: look again, closer
			else
				log(string.format("no open water found %s (%d places with land or shallows): it stays at its spot",
					s.spot.where, s.water.land))
				return true
			end
		end
	end
	if d <= C.spawn_far then
		log("the sea bed was not loaded in time: it stays at its spot " .. s.spot.where)
		return true
	end
	return false
end

-- ---- 2./3. A yacht and its decks ----------------------------------------------------------------
local function new_scan(b)
	b.todo, b.at, b.pts, b.blind = { { 40, 0, far = true } }, 1, {}, false
	b.rays, b.ray_at, b.ray_pts, b.ray_none = nil, 1, {}, false
	b.st = { miss = 0, sea = 0, steep = 0, cramped = 0, deck = 0, seen = {} }
	b.by_ray, b.outline = false, nil
	local nw, nl = math.floor(C.scan_w / C.scan_step), math.floor(C.scan_l / C.scan_step)
	for i = -nw, nw do
		for j = -nl, nl do
			table.insert(b.todo, { i, j })
		end
	end
end

-- Reads a yacht's decks a few points a tick. True once read.
local function scan(b)
	local _, _, bz = CREW.pos(b.h)
	bz = bz or C.sea
	for _ = 1, C.per_tick do
		local t = b.todo[b.at]
		if t == nil then
			break
		end
		b.at += 1
		local lx, ly = t.far and t[1] or t[1] * C.scan_step, t.far and t[2] or t[2] * C.scan_step
		local x, y, z = offset(b.h, lx, ly, 0)
		local top = x and top_at(b.h, x, y, z) or nil
		if top ~= nil and top > C.sea + 0.5 and top < bz + 30 then
			if t.far then
				b.blind = true   -- a reading off the yacht: the readings do not tell deck from sea
			else
				table.insert(b.pts, { x = x, y = y, z = top, i = t[1], j = t[2], lx = lx, ly = ly })
			end
		end
	end
	if b.at <= #b.todo then
		return false
	end
	-- Then each point of the outline read with the ray test, down through every surface: the outline
	-- alone is a rough shell over the yacht (people put on it stood on thin air over its roof).
	if not b.ray_none then
		b.rays = b.rays or table.clone(b.pts)
		for _ = 1, b.cells or C.ray_cells do
			local p = b.rays[b.ray_at]
			if p == nil then
				break
			end
			b.ray_at += 1
			local found = layers(p.x, p.y, p.z, b.st)
			if found == nil then
				b.ray_none = true
				log("the game's ray test gave nothing: the outline is used")
				break
			end
			for _, l in found do
				table.insert(b.ray_pts, { x = p.x, y = p.y, z = l.z, i = p.i, j = p.j, lx = p.lx, ly = p.ly })
			end
		end
		if not b.ray_none and b.ray_at <= #b.rays then
			return false
		end
		if not b.ray_none then
			local st = b.st
			log(string.format("ray test: %d columns: %d hit nothing, %d only the sea; surfaces: %d decks, %d steep, %d cramped (first hits, height/upright: %s)",
				#b.rays, st.miss, st.sea, st.deck, st.steep, st.cramped, #st.seen > 0 and table.concat(st.seen, " ") or "none"))
			b.outline = b.outline or b.pts
			if #b.ray_pts > 0 then
				b.pts, b.by_ray = b.ray_pts, true
			else
				log("ray test: no surface with room to stand: the outline is used")
			end
		end
	end
	-- Its levels: readings sorted by height, a new level at each step up; a level with enough
	-- room away from its edges is a deck (masts, aerials, rails and edges are left out).
	local lo, hi, w, l = math.huge, -math.huge, 0, 0
	for _, p in b.pts do
		lo, hi = math.min(lo, p.z), math.max(hi, p.z)
		w, l = math.max(w, math.abs(p.lx)), math.max(l, math.abs(p.ly))
	end
	local sorted = table.clone(b.pts)
	table.sort(sorted, function(p, q)
		return p.z < q.z
	end)
	local levels, cur, last = {}, nil, -math.huge
	for _, p in sorted do
		if cur == nil or p.z - last > C.level_gap then
			cur = { pts = {}, cell = {} }
			table.insert(levels, cur)
		end
		last = p.z
		table.insert(cur.pts, p)
		cur.cell[p.i .. "," .. p.j] = true
	end
	b.deck, b.levels = {}, {}
	local all, floor = {}, math.huge
	for _, lv in levels do
		local z = lv.pts[1].z
		if #lv.pts >= 3 then
			table.insert(all, string.format("%d at %.1f", #lv.pts, z))
		end
		lv.inner = 0
		for _, p in lv.pts do
			local cl = lv.cell
			if cl[(p.i + 1) .. "," .. p.j] and cl[(p.i - 1) .. "," .. p.j] and cl[p.i .. "," .. (p.j + 1)] and cl[p.i .. "," .. (p.j - 1)] then
				lv.inner += 1
			end
		end
		if lv.inner >= C.level_min then
			floor = math.min(floor, z)
		end
	end
	log(string.format("the %s, every level read (readings at height m): %s", b.name, table.concat(all, ", ")))
	for _, lv in levels do
		local inner = {}
		for _, p in lv.pts do
			local cl = lv.cell
			if cl[(p.i + 1) .. "," .. p.j] and cl[(p.i - 1) .. "," .. p.j] and cl[p.i .. "," .. (p.j + 1)] and cl[p.i .. "," .. (p.j - 1)] then
				table.insert(inner, p)
			end
		end
		if #inner >= C.level_min and lv.pts[1].z <= floor + C.deck_rise then
			local n = #b.levels + 1
			for _, p in inner do
				p.level = n
				table.insert(b.deck, p)
			end
			local sz = 0
			for _, p in inner do
				sz += p.z / #inner
			end
			table.insert(b.levels, { n = #inner, z = sz, pts = inner })
		end
	end
	b.lo, b.hi, b.w, b.l = lo, hi, w, l
	local words = {}
	for _, lv in b.levels do
		table.insert(words, string.format("%d at %.1f m", lv.n, lv.z))
	end
	log(string.format("the %s: %d readings (%.1f to %.1f m up, %.0f x %.0f m), %d decks: %s%s", b.name, #b.pts,
		#b.pts > 0 and lo or 0, #b.pts > 0 and hi or 0, w * 2, l * 2, #b.levels, table.concat(words, ", "),
		b.blind and "; readings off the yacht too, so not used" or ""))
	if b.blind or #b.deck == 0 then
		b.deck = nil
	end
	return true
end

-- Decks nobody could read: a patch towards the stern, people dropped onto it from above.
local function blind_deck(b)
	local _, _, bz = CREW.pos(b.h)
	-- Within what the outline measured of it (half width w, half length l), towards the stern.
	local hw = math.clamp((b.w or 4) - 1, 1.5, 3)
	local hl = math.clamp((b.l or 12) - 2, 6, 16)
	b.deck, b.w, b.l, b.lo, b.by_ray = {}, 3, 10, (bz or C.sea) + 1, false
	for lx = -hw, hw, 1.5 do
		for ly = -hl, -hl + 10, 1.5 do
			local x, y = offset(b.h, lx, ly, 0)
			if x then
				table.insert(b.deck, { x = x, y = y, z = (bz or C.sea) + 3, lx = lx, ly = ly, level = 1 })
			end
		end
	end
	b.levels = { { n = #b.deck, z = (bz or C.sea) + 3, pts = b.deck } }
	log(string.format("the %s: its decks could not be read; people are dropped towards its stern", b.name))
end

-- The yacht, step by step (the other one if the first does not come). Returns "ready" once it
-- is there and read, "none" when neither came, nil meanwhile.
local function yacht(s, clock, d)
	local b = s.yacht
	local e = b.e
	if e.st == "failed" then
		s.try += 1
		local k = s.order[s.try]
		if k == nil then
			return "none"
		end
		log("the " .. b.name .. " did not come; trying the " .. YACHT_NAME[k])
		s.yacht = { name = YACHT_NAME[k], model = YACHTS[k], e = s.sq:add("car", "yacht", YACHTS[k], s.x, s.y, C.sea + 0.5, s.hd) }
		return nil
	elseif e.st == "have" and b.h == nil then
		b.h, b.t = e.h, clock
	elseif b.h ~= nil and not b.moored and clock - b.t >= C.settle then
        -- Do not freeze a sunken hull or let the blind deck fallback populate it.
        if not CREW.exists(b.h) or not M.surface_position(CREW.pos(b.h)) then
            if clock-b.t<C.settle+2 then return nil end
            log("invalid yacht hull before mooring")
            return "submerged"
        end
		moor(b.h)
		b.moored = true
		new_scan(b)
	elseif b.moored and b.deck == nil and clock >= (b.wait or 0) then
		if scan(b) and b.deck == nil then
			b.tries = (b.tries or 0) + 1
			if b.tries >= C.scan_tries then
				blind_deck(b)
			else
				b.wait = clock + 2   -- read again shortly (it may not be all there yet)
				new_scan(b)
			end
		end
	end
	-- Read again close up (from far off the game may hold a rougher shape of it), then the party.
	if b.deck ~= nil and not b.close then
		if d > C.party_at then
			return nil
		end
		b.close, b.deck, b.tries = true, nil, 0
		log(string.format("the %s is read again from %.0f m", b.name, d))
		new_scan(b)
		return nil
	end
	return b.deck ~= nil and "ready" or nil
end

-- ---- 4. The party ----------------------------------------------------------------------------
-- The free deck point (not within spacing of anyone placed) with the lowest score.
local function pick(s, list, score)
	local best, bs = nil, math.huge
	for _, p in list do
		if not s.used[p] then
			local ok = true
			for _, q in s.placed do
				if (p.x - q.x) ^ 2 + (p.y - q.y) ^ 2 < C.spacing ^ 2 and math.abs(p.z - q.z) < 1.5 then
					ok = false
					break
				end
			end
			if ok then
				local v = score(p)
				if v < bs then
					best, bs = p, v
				end
			end
		end
	end
	if best then
		s.used[best] = true
		table.insert(s.placed, best)
	end
	return best
end
local function centre(list)
	local x, y = 0, 0
	for _, p in list do
		x += p.x / #list
		y += p.y / #list
	end
	return x, y
end

local function party(s, job, player)
	local c, sq = job.c, s.sq
	local b = s.yacht
	local okm, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
	local lucia = okm and not CREW.yes(male)
	local team = CREW.GUARDS[c.detail or "security"] or CREW.GUARDS.security
	local armour = math.min(100, c.armour or 0)
	if b.deck == nil or #b.deck == 0 then
		return false
	end
	local cx, cy = centre(b.deck)
	-- The mark's deck: the roomiest.
	local main = b.levels[1]
	for _, lv in b.levels do
		if lv.n > main.n then
			main = lv
		end
	end
	local mx, my = centre(main.pts)
	s.used, s.placed = {}, {}
	-- Who goes where is worked out first; they are put aboard bodyguards and security first, so
	-- the detail is all there when the main script finds the mark.
	local plan = {}
	local ORDER = { guard = 1, post = 2, mark = 3, guest = 4 }
	local function add(role, model, p, hd, ready)
		table.insert(plan, { role = role, model = model, p = p, hd = hd % 360, ready = ready, n = #plan })
	end
	local function guard_ready(h)
		CREW.arm(h)
		if armour > 0 then
			CREW.armour(h, armour)
		end
	end
	-- The mark in the middle of the roomiest deck, their bodyguards round them facing out.
	local mark = pick(s, main.pts, function(p)
		return flat(p.x, p.y, mx, my)
	end)
	if mark == nil then
		return false
	end
	job.x, job.y, job.z = mark.x, mark.y, mark.z
	add("mark", c.mark or MARK[c.her and "f" or "m"], mark, heading(mx - mark.x, my - mark.y) + 180)
	for n = 1, c.guards or 0 do
		local p = pick(s, b.deck, function(q)
			return math.abs(flat(q.x, q.y, mark.x, mark.y) - 1.8) + math.abs(q.z - mark.z) * 4
		end)
		if p then
			add("guard", CREW.pick(team, n), p, heading(p.x - mark.x, p.y - mark.y), guard_ready)
		end
	end
	-- Security round the decks, one on each deck first, far from the mark.
	local posts = c.posts or 0
	for n = 1, posts do
		local want = b.levels[(n - 1) % #b.levels + 1]
		local p = pick(s, want.pts, function(q)
			return -flat(q.x, q.y, mark.x, mark.y)
		end) or pick(s, b.deck, function(q)
			return -flat(q.x, q.y, mark.x, mark.y)
		end)
		if p then
			local women = lucia and n == posts and CREW.WOMEN[c.detail or "security"]
			add("post", women and CREW.pick(women) or CREW.pick(team, n + 3), p, heading(p.x - cx, p.y - cy), guard_ready)
		end
	end
	-- The guests, spread over every deck (half of them on the mark's), standing about together.
	local spots = {}
	for n = 1, c.guests or 0 do
		local list = (n % 2 == 1) and main.pts or b.deck
		local p = pick(s, list, function(q)
			local m = math.huge
			for _, o in s.placed do
				m = math.min(m, (q.x - o.x) ^ 2 + (q.y - o.y) ^ 2 + ((q.z - o.z) * 3) ^ 2)
			end
			return -m
		end)
		if p then
			table.insert(spots, p)
		end
	end
	for n, p in spots do
		-- Each faces the nearest other person on their deck: little groups talking.
		local near, nd = nil, math.huge
		for _, o in s.placed do
			local d = (o.x - p.x) ^ 2 + (o.y - p.y) ^ 2
			if o ~= p and math.abs(o.z - p.z) < 1.5 and d < nd then
				near, nd = o, d
			end
		end
		local list = ((n % 2 == 1) == lucia) and GUESTS.f or GUESTS.m
		local model = n <= 2 and list[1] or CREW.pick(list, n)
		add("guest", model, p, near and heading(near.x - p.x, near.y - p.y) or 0)
	end
	table.sort(plan, function(a, q)
		if ORDER[a.role] ~= ORDER[q.role] then
			return ORDER[a.role] < ORDER[q.role]
		end
		return a.n < q.n
	end)
	for _, q in plan do
		local e = sq:add("ped", q.role, q.model, q.p.x, q.p.y, q.p.z + C.drop, q.hd, function(h)
			CREW.hold(h)
			CREW.stand(h, C.stay)
			face(h, q.hd)
			if q.ready then
				q.ready(h)
			end
		end)
		e.aboard, e.p, e.face = true, q.p, q.hd
	end
	-- The party's zone: the whole yacht.
	local r = 0
	for _, p in b.deck do
		r = math.max(r, flat(p.x, p.y, cx, cy))
	end
	s.zone = { x = cx, y = cy, z = b.lo or C.sea + 1, r = math.max(r, b.l or 0) + 3 }
	log(string.format("the party on the %s: the mark, %d bodyguards, %d security, %d guests over %d decks, %.0f m across",
		b.name, c.guards or 0, posts, #spots, #b.levels, s.zone.r * 2))
	return true
end

-- ---- While a party runs -----------------------------------------------------------------------
local function hexes(list)
	local out = {}
	for _, h in list do
		table.insert(out, CREW.hex(h))
	end
	return out
end

-- A disguise going on (contractor_cover.luau: its seconds of cover).
local COVER = { on = false }
pcall(vise.events.on, "contractor_cover", function(secs)
	if (tonumber(secs) or 0) > 0 then
		COVER.on = true
	end
end)

local function go_loud(job, player, clock, sms, why)
	local s = job.sea
	job.loud, job.lock_until, job.alarm = true, clock + C.lock, true
	COVER.on = false   -- (only a disguise put on from now ends the lock)
	pcall(N, "PLAYER::SET_PLAYER_WANTED_LEVEL", "h,i32->", player, 5)
	log("loud: " .. why .. "; five stars for " .. C.lock .. " s and " .. C.reinforce .. " more security")
	sms("动静太大了。五星通缉，增援正在赶来。", 8)
	local b = s.yacht
	if b == nil or not b.deck or #b.deck == 0 then
		return
	end
	local team = CREW.GUARDS[job.c.detail or "security"] or CREW.GUARDS.security
	for i = 1, C.reinforce do
		local p = b.deck[math.random(#b.deck)]
		local e = s.sq:add("ped", "reinforce", CREW.pick(team, i), p.x, p.y, p.z + C.drop, 0, function(g)
			CREW.hold(g)
			CREW.arm(g)
			CREW.armour(g, 100)
			CREW.attack(g, player)
		end)
		e.aboard, e.p = true, p
	end
end

-- The party was put on the rough outline: from close by, the decks read again with the ray test
-- alone (from the outline's points), and everyone moved down onto the nearest of them.
local function reseat(s, job, clock, d)
	local b = s.yacht
	if b == nil or b.seated or b.h == nil or d > C.seat_at then
		return
	end
	if b.by_ray and b.redo == nil and b.seat_n == nil then
		b.seated = true   -- the party went on decks the ray test read: they stay where they are
		return
	end
	local r = b.redo
	if r == nil then
		if clock < (b.seat_next or 0) then
			return
		end
		b.seat_n = (b.seat_n or 0) + 1
		if b.seat_n > C.seat_tries then
			b.seated = true
			log("the ray test never found the decks from close by: the party stays where it is")
			return
		end
		r = { h = b.h, name = b.name, cells = C.grid_cells }
		new_scan(r)
		r.todo, r.pts = {}, {}
		local cx, cy, cz = CREW.pos(b.h)
		local n = math.floor(C.grid_r / C.grid_step)
		for i = -n, n do
			for j = -n, n do
				local lx, ly = i * C.grid_step, j * C.grid_step
				table.insert(r.pts, { x = cx + lx, y = cy + ly, z = (cz or C.sea) + 12, i = i, j = j, lx = lx, ly = ly })
			end
		end
		b.redo = r
		log(string.format("the %s's decks are read with the ray test over a %d m grid from %.0f m (try %d)", b.name,
			C.grid_r * 2, d, b.seat_n))
	end
	if not scan(r) then
		return
	end
	b.redo, b.seat_next = nil, clock + C.seat_every
	-- Only decks the ray test read (never the grid itself, which is no deck); a thin read is
	-- tried again, and taken on the last try.
	if not r.by_ray or r.deck == nil or (#r.deck < C.seat_min and b.seat_n < C.seat_tries) then
		return
	end
	b.seated, b.by_ray = true, true
	b.deck, b.levels, b.lo, b.hi = r.deck, r.levels, r.lo, r.hi
	local used, n, drop = {}, 0, 0
	for _, e in s.sq.list do
		if e.aboard and e.p then
			local best, bd = nil, math.huge
			for _, p in r.deck do
				-- The nearest spot, on the deck nearest below where they were (not a cabin floor).
				local v = (p.x - e.p.x) ^ 2 + (p.y - e.p.y) ^ 2 + (used[p] and 100 or 0)
					+ (p.z > e.p.z + 0.5 and 400 or (e.p.z - p.z) ^ 2)
				if v < bd then
					best, bd = p, v
				end
			end
			if best then
				used[best] = true
				drop = math.max(drop, e.p.z - best.z)
				e.p = best
				if e.st ~= "find" then   -- (one being looked for is looked for where it was made)
					e.x, e.y, e.z = best.x, best.y, best.z + C.drop
				end
				if e.st == "have" and CREW.exists(e.h) and not CREW.dead(e.h) then
					put(e.h, best.x, best.y, best.z + C.drop)
					e.checked, e.came = false, clock
					if job.detail and job.detail.posts and job.detail.posts[e.h] then
						job.detail.posts[e.h] = { best.x, best.y, best.z, stay = true, hd = e.face }
					end
				end
				n += 1
			end
		end
	end
	if s.zone then
		s.zone.z = b.lo or s.zone.z
	end
	local words = {}
	for _, lv in b.levels do
		table.insert(words, string.format("%d at %.1f m", lv.n, lv.z))
	end
	log(string.format("the party moved down onto the decks the ray test read (%s): %d people, up to %.1f m down",
		table.concat(words, ", "), n, drop))
end

local function tick_party(s, job, player, clock, sms, wanted, d)
	-- 2./3. The yacht.
	if s.state == "boats" then
		if s.sq == nil and d > C.spawn_far + 200 then
			return nil   -- (the spot may have moved out to open water: it sets out all the same)
		end
		if s.sq == nil then
			s.sq = CREW.squad(true)
			job.squad, job.ride = s.sq, "boat"   -- the main script leaves the mark where we put them
			local k = s.order[1]
			-- A yacht of ours left there by an earlier run (the mod reloaded mid-contract) goes first;
			-- one the game will not let go is used for this party instead of a second one.
			local kept, kept_k = nil, nil
			for i, m in YACHTS do
				for _, fl in { 0x2002, 0x2000 } do
					local ok, v = pcall(N, "VEHICLE::GET_CLOSEST_VEHICLE", "v3,f32,u64,i32->h", s.x, s.y, C.sea, 120, m, fl)
					if ok and type(v) == "string" and #v == 16 and v ~= string.rep("\0", 16) and vise.native.handle_valid(v)
						and v ~= kept then
						if CREW.remove(v) then
							log("a yacht left there before was taken away")
						elseif kept == nil then
							kept, kept_k = v, i
						end
					end
				end
			end
			if kept ~= nil then
				k = kept_k
				local e = s.sq:add("car", "yacht", YACHTS[k], s.x, s.y, C.sea + 0.5, s.hd)
				e.st, e.h = "have", kept
				s.sq.claimed[kept] = true
				pcall(N, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", kept, true, true)
				s.yacht = { name = YACHT_NAME[k], model = YACHTS[k], e = e }
				log("a yacht left there before would not go: this party uses it")
			else
				s.yacht = { name = YACHT_NAME[k], model = YACHTS[k], e = s.sq:add("car", "yacht", YACHTS[k], s.x, s.y, C.sea + 0.5, s.hd) }
				log(string.format("the %s sets out %s (%.0f m from you)", s.yacht.name, s.spot.where, d))
			end
			s.yacht.e.sweep = true   -- taken away at the end unless you are on it
		end
		local r = yacht(s, clock, d)
        if r=="submerged" then return "游艇位置异常，委托取消，不计失败。" end
		if r == "none" then
			log("no yacht came (both tried): the contract is void")
			return "游艇未出现，委托取消，不计失败。"
		elseif r == "ready" then
			if party(s, job, player) then
				s.state = "party"
			else
				log("no room on the yacht's decks: the contract is void")
				return "派对未开始，委托取消，不计失败。"
			end
		end
		return nil
	end
	-- 4. The party is on: keep everyone aboard, let the detail know their posts and the guests.
	local sq, dt = s.sq, job.detail
	reseat(s, job, clock, d)
	if d <= C.seat_at and clock >= (s.float_at or 0) then
		s.float_at = clock + C.float_every
		local lifted = 0
		for _, e in sq.list do
			if e.aboard and e.st == "have" and (e.lifts or 0) < C.float_lifts and CREW.exists(e.h) and not CREW.dead(e.h)
				and not in_water(e.h) and not in_any(e.h) then
				local x, y, z = CREW.pos(e.h)
				local g = z and ray(x, y, z - 0.3, C.sea - 1, e.h)
				local under = type(g) == "number" and g > C.sea + 0.5 and g or nil
				if z and (under == nil or z - under > C.float_gap) and e.fz and math.abs(z - e.fz) < 0.05 then
					local p = under and { x = x, y = y, z = under } or (s.yacht.by_ray and e.p or nil)
					if p then
						put(e.h, p.x, p.y, p.z + C.drop)
						e.lifts, e.fz = (e.lifts or 0) + 1, nil
						lifted += 1
					end
				else
					e.fz = z
				end
			end
		end
		if lifted > 0 then
			log(string.format("%d %s stood still on thin air: put down onto what is under them", lifted,
				lifted == 1 and "person" or "people"))
		end
	end
	for _, e in sq.list do
		if e.aboard and e.st == "have" and CREW.exists(e.h) then
			e.came = e.came or clock
			if not e.checked and clock - e.came >= 3 and e.p and s.yacht and s.yacht.by_ray then
				e.checked = true
				local x, y, z = CREW.pos(e.h)
				if z and (z > e.p.z + C.hover or z < e.p.z + 0.4) and not CREW.dead(e.h) and not in_water(e.h) then
					log(string.format("%s stood %.1f m over the deck reading: put back onto it", e.role, z - e.p.z))
					put(e.h, e.p.x, e.p.y, e.p.z + C.drop)
				end
			end
			if clock - e.came < C.rescue_for and in_water(e.h) and not CREW.dead(e.h) then
				e.saves = (e.saves or 0) + 1
				if e.saves <= C.rescues then
					put(e.h, e.p.x, e.p.y, e.p.z + C.drop)
					CREW.stand(e.h, C.stay)
					log(string.format("%s fell in the water and was put back on deck", e.role))
				end
			end
		end
	end
	if dt ~= nil then
		dt.zone = s.zone
		dt.posts = dt.posts or {}
		local grew = false
		for _, e in sq.list do
			if (e.role == "post" or e.role == "guard") and e.st == "have" and CREW.exists(e.h) and not dt.posts[e.h] then
				dt.posts[e.h] = { e.p.x, e.p.y, e.p.z, stay = true, hd = e.face }
				local i = table.find(dt.guards, e.h)
				if i == nil then
					table.insert(dt.guards, e.h)
					i = #dt.guards
				end
				dt:follow(i)
				grew = true
			end
		end
		if grew then
			pcall(vise.events.emit, "contractor_crew", hexes(dt.guards))
		end
		-- Their lead: the first of two or more bodyguards (if the detail was made before they came).
		local bg = sq:all("guard")
		if dt.lead == nil and #bg >= 2 then
			dt.lead = bg[1]
		end
		-- The main script set the mark walking when it locked on: aboard, they stay put.
		if job.mine ~= nil and job.mine ~= s.stood and not job.loud then
			s.stood = job.mine
			CREW.stand(job.mine, C.stay)
			for _, e in sq.list do
				if e.role == "mark" and e.h == job.mine then
					face(e.h, e.face)
				end
			end
		end
	end
	local guests = sq:all("guest")
	if #guests ~= (s.guests_told or 0) then
		s.guests_told = #guests
		pcall(vise.events.emit, "contractor_guests", hexes(guests))
	end
	-- Loud: the security drew on you, or the police are on you while you are aboard.
	if not job.loud then
		if dt ~= nil and dt.state == "hostile" then
			go_loud(job, player, clock, sms, dt.why or "the security drew")
		elseif wanted() > 0 and s.zone and CREW.aboard(s.zone, player) then
			go_loud(job, player, clock, sms, "the police were called while you were aboard")
		end
	elseif COVER.on then
		COVER.on, job.lock_until = false, 0   -- a disguise: the police lost you, the lock ends
		log("a disguise went on: the five stars are no longer held")
	elseif clock < job.lock_until and wanted() < 5 then
		pcall(N, "PLAYER::SET_PLAYER_WANTED_LEVEL", "h,i32->", player, 5)
	end
	return nil
end

-- ---- A speedboat chase --------------------------------------------------------------------------
-- The boats: the mark's first (the next model if it does not come), then the security's behind it.
-- Native water height, as in gamemodes.story000.cs. The open-water search
-- can fall back to a chart coordinate. That alone is not a loaded surface.
function M.launch_height(s, d, clock, crew, call)
    if d>C.chase_range then s.waitWater=nil;return nil end
    if clock<(s.waterAt or 0) then return nil end
    s.waterAt=clock+0.5
    crew.collision(s.x,s.y,C.sea)
    local out=buffer.create(16)
    -- coastguardraid.cs uses the still-water reading for sea placements.
    for _,native in ipairs({"WATER::GET_WATER_HEIGHT_NO_WAVES","WATER::GET_WATER_HEIGHT"}) do
        buffer.writef32(out,0,-1000)
        local ok,found=pcall(call,native,"v3,buf->b",s.x,s.y,C.sea+1,out)
        local level=buffer.readf32(out,0)
        if ok and crew.yes(found) and math.abs(level-C.sea)<=6 then return level end
    end
    if d<=70 then
        s.waitWater=s.waitWater or clock
        if clock-s.waitWater>=12 then return nil,"water unavailable" end
    else s.waitWater=nil end
    return nil
end

-- The authored offshore sites are at sea level. Never publish a submerged
-- entity as a waypoint, even while waiting to confirm a bad sample.
function M.surface_position(x,y,z)
    return type(x)=="number" and type(y)=="number" and type(z)=="number"
        and math.abs(x)<100000 and math.abs(y)<100000 and z>=C.sea-6 and z<=C.sea+15
        and (x~=0 or y~=0)
end
function M.chase_status(job,clock,crew)
    local s=job.sea
    if not s then return "waiting" end
    local reason=s.fault
    local sq=s.sq
    local h
    if not reason and sq and s.state=="out" then
        h=sq:get("mark")
        if h then
            local x,y,z=crew.pos(h)
            if M.surface_position(x,y,z) then
                if crew.dead(h) then
                    if job.target==h then return "dead",h end
                else
                    s.badAt=nil
                    job.x,job.y,job.z=x,y,z
                    return "tracking",h
                end
            end
            reason="invalid mark z="..tostring(z)
        elseif sq:came("mark")~=nil then
            reason="mark missing"
        end
    end
    if not reason then return "waiting" end
    if not s.badAt then
        s.badAt=clock
        log("chase position rejected: "..reason)
    end
    if clock-s.badAt<2 then return "invalid" end
    if not job.seaRetried and not s.running then return "retry" end
    return "void"
end

local function chase_boats(s, clock)
	local sq, c = s.sq, s.c
	local ride = s.boats[1]
	if ride.e.st == "failed" then
		s.try += 1
		local model = RIDES[s.try]
		if model == nil then
			return "none"
		end
		log("the mark's boat " .. ride.model .. " did not come; trying " .. model)
		ride.e, ride.model = sq:add("car", "ride", model, s.x, s.y, s.level + 0.5, s.hd), model
		return nil
	end
	if ride.e.st ~= "have" then
		return nil
	end
	if not s.fleet then
		s.fleet = true
		for k = 1, math.min(c.escorts or 1, 2) do
			local bx, by = ahead(s.hd, -C.behind * k)
			local sx, sy = ahead(s.hd + 90, k == 2 and 7 or 0)
			local model = ESCORTS[(k + s.seed) % #ESCORTS + 1]
			table.insert(s.boats, { role = "escort", model = model,
				e = sq:add("car", "escort", model, s.x + bx + sx, s.y + by + sy, s.level + 0.5, s.hd) })
		end
	end
	for _, b in s.boats do
		if b.e.st == "load" or b.e.st == "find" then
			return nil
		end
		if b.e.st == "failed" and not b.said then
			b.said = true
			log("a security boat " .. b.model .. " did not come; the mark goes without it")
		end
	end
	return "ready"
end

-- Who sits where: the mark at the wheel of their boat, a bodyguard beside them, two of the
-- security in each boat behind (one at the wheel). Bodyguards are put in first.
local function crew_up(s, job, player)
	local c, sq = job.c, s.sq
	local okm, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
	local lucia = okm and not CREW.yes(male)
	local team = CREW.GUARDS[c.detail or "security"] or CREW.GUARDS.security
	local armour = math.min(100, c.armour or 0)
	local ride = s.boats[1].e.h
	local seats = {}
	if (c.guards or 0) >= 1 then
		table.insert(seats, { boat = ride, n = 0 })
	end
	for k = 2, #s.boats do
		local b = s.boats[k]
		if b.e.st == "have" and CREW.exists(b.e.h) and M.surface_position(CREW.pos(b.e.h)) then
			table.insert(seats, { boat = b.e.h, n = -1, drives = true })
			table.insert(seats, { boat = b.e.h, n = 0 })
		end
	end
	local total = math.min(#seats, c.guards or 0)
	for i = 1, total do
		local st = seats[i]
		local x, y, z = CREW.pos(st.boat)
		if x then
			local women = lucia and i == total and CREW.WOMEN[c.detail or "security"]
			local e = sq:add("ped", "guard", women and CREW.pick(women) or CREW.pick(team, i), x, y, (z or C.sea) + 2.5, s.hd, function(h)
				CREW.hold(h)
				CREW.arm(h)
				if armour > 0 then
					CREW.armour(h, armour)
				end
				if not seat(h, st.boat, st.n) then
					log("a bodyguard could not be put in his seat")
				end
				if st.drives then
					follow(h, st.boat, ride, C.follow_speed, C.follow_gap)
				end
			end)
			e.aboard, e.boat, e.seat, e.drives = true, st.boat, st.n, st.drives
		end
	end
	local x, y, z = CREW.pos(ride)
	local e = sq:add("ped", "mark", CREW.pick(CREW.MARKS[c.look or "rich"] or CREW.MARKS.plain), x or s.x, y or s.y, (z or C.sea) + 2.5,
		s.hd, function(h)
			CREW.hold(h)
			if armour > 0 then
				CREW.armour(h, armour)
			end
			if seat(h, ride, -1) then
				cruise(h, ride, C.cruise)
			else
				log("the mark could not be put at the wheel")
			end
		end)
	e.aboard, e.boat, e.seat = true, ride, -1
	log(string.format("the chase: the mark at the wheel of a %s, %d security in %d boats", s.boats[1].model, total, #s.boats - 1))
end

local function tick_chase(s, job, player, clock, sms, wanted, d)
	if s.state == "boats" then
        if s.sq == nil then
            local level,err=M.launch_height(s,d,clock,CREW,N)
            if err then
                log(err)
                return "无法确认海面位置，委托取消，不计失败。"
            end
            if not level then return nil end
            log(string.format("surface ready z=%.2f distance=%.1f",level,d))
            s.level=level
			s.sq = CREW.squad(true)
			job.squad, job.ride = s.sq, "boat"   -- the main script leaves the driving to us
			s.try = 1
			table.insert(s.boats, { role = "ride", model = RIDES[1], e = s.sq:add("car", "ride", RIDES[1], s.x, s.y, s.level + 0.5, s.hd) })
			log(string.format("the boats set out %s (%.0f m from you)", s.spot.where, d))
		end
		local r = chase_boats(s, clock)
		if r == "none" then
			log("no boat came for the mark (every model tried): the contract is void")
			return "快艇未出现，目标仍在码头。委托取消，不计失败。"
		elseif r == "ready" then
            local ride=s.boats[1].e.h
            if not CREW.exists(ride) or not M.surface_position(CREW.pos(ride)) then
                s.fault="boat off surface"
                return nil
            end
            s.fault,s.badAt=nil,nil
			crew_up(s, job, player)
			s.state, s.out_at = "out", clock
		end
		return nil
	end
	local sq, dt = s.sq, job.detail
	local mark = sq:get("mark")
    if mark and (CREW.dead(mark) or not M.surface_position(CREW.pos(mark))) then return nil end
	if dt ~= nil then
		dt.afloat = true   -- the detail keeps to its boats (no walking about, no patrols)
	end
	-- In the first seconds, anyone out of their seat is put back (and set going again).
	if clock - s.out_at < C.reseat_for and not s.running then
		for _, e in sq.list do
			if e.kind == "ped" and e.st == "have" and e.boat and CREW.exists(e.h) and not CREW.dead(e.h) and not in_any(e.h) then
				e.reseats = (e.reseats or 0) + 1
				if e.reseats <= C.rescues and seat(e.h, e.boat, e.seat) then
					if e.role == "mark" then
						cruise(e.h, e.boat, C.cruise)
					elseif e.drives then
						follow(e.h, e.boat, s.boats[1].e.h, C.follow_speed, C.follow_gap)
					end
					log(e.role .. " was out of the boat and was put back in")
				end
			end
		end
	end
	-- They see you coming: the mark runs, the security turns on you.
	if not s.running and job.mine ~= nil and mark ~= nil then
		local mx, my = CREW.pos(mark)
		local px, py = CREW.pos(player)
		local near = mx and px and flat(mx, my, px, py) <= C.spot_you
		if near or wanted() > 0 or (dt ~= nil and dt.state ~= "calm") then
			s.running = true
			job.lose = C.lose
			if dt ~= nil and dt.state ~= "hostile" then
				dt:turn(player, "they saw you coming")
			elseif dt == nil then
				CREW.flee(mark, player)
				for _, g in sq:all("guard") do
					CREW.attack(g, player)
				end
			end
			log("the chase is on")
			local him = "目标"
			sms(string.format("你已暴露。与%s保持在 %d 米以内。", him, C.lose), 8)
		end
	end
	return nil
end

-- Five times a second while a contract runs. Returns words to void the contract with (no
-- penalty), or nil.
function M.tick(job, player, clock, sms, wanted, here_x, here_y)
	pcall(KIT.tick, job, player, clock, sms)   -- what the agency hands you (lib\contractor_kit.luau)
	local c = job.c
	if c.kind == "mansion" then
		return MANSION.tick(job, player, clock, sms, wanted, here_x, here_y)
	elseif c.stage then
		return STAGE.void(job)
	elseif c.kind ~= "yacht" then
		return nil
	elseif c.barge then
		return BARGE.tick(job, player, clock, sms, wanted, here_x, here_y)
	end
	local s = job.sea
	if s == nil then
		local spot = SPOTS[c.spot or 1] or SPOTS[1]
		local first = c.yacht == 2 and 2 or 1
		s = { c = c, spot = spot, x = spot.x, y = spot.y, hd = math.random(0, 359), seed = math.random(0, 7), state = "water",
			started = clock, boats = {}, try = 1, order = { first, 3 - first } }
		job.sea = s
	end
	local d = flat(s.x, s.y, here_x, here_y)
	-- Until the mark is there, the main script's search for them waits (it would otherwise give up
	-- on boats still being put out).
	if s.sq == nil or s.sq:came("mark") ~= true then
		job.setup_at, job.look_stop = clock, clock + 75
	end
	if not s.said and clock - s.started >= C.brief_after then
		s.said = true
		if c.chase then
			sms(string.format("%s在%s的快艇上，找艘快船追上去。", job.who or "目标", s.spot.where), 8)
		else
			sms(string.format("%s有游艇派对，驾船前往目标区域。", s.spot.where), 8)
		end
	end
	if not CREW.available() then
		if d <= C.spawn_far then
			return "无法生成任务船只，委托取消，不计失败。"
		end
		return nil
	end
	-- 1. Open water.
	if s.state == "water" then
		if find_water(s, d) then
			s.state = "boats"
		else
			job.x, job.y = s.x, s.y
			return nil
		end
		job.x, job.y = s.x, s.y
	end
	if c.chase then
		return tick_chase(s, job, player, clock, sms, wanted, flat(s.x,s.y,here_x,here_y))
	end
	return tick_party(s, job, player, clock, sms, wanted, d)
end

-- ---- The objective line, for every contract ----------------------------------------------------
-- Called by the main script every tick with its two status lines (or no job). The objective is
-- the first line without its running distance ("Take out X: 40 m north" says "Take out X."), set
-- again only when it changes; VISE::_SHOW_OBJECTIVE (a text buffer, 0) and _CLEAR_OBJECTIVE (its
-- id), as VISE's own delivery example.
local G = { text = nil, id = 0 }
local function show(text)
	if G.id ~= 0 then
		pcall(N, "VISE::_CLEAR_OBJECTIVE", "u32->b", G.id)
		G.id = 0
	end
	if text ~= nil and vise.native.resolve("VISE::_SHOW_OBJECTIVE") ~= nil then
		local b = buffer.create(#text + 1)
		buffer.writestring(b, 0, text)
		local ok, id = pcall(N, "VISE::_SHOW_OBJECTIVE", "buf,i32->u32", b, 0)
		if ok and type(id) == "number" and id > 0 then
			G.id = id
		end
	end
end
local function goal(job,line,line2)
    if job.squad and job.squad.waitForView then return "请暂时移开视线或离目标位置稍远一些。" end
    if job.tip then return job.tip end
    if not line or line=="" then return nil end
    -- Keep the objective stable while moving. Do not rebuild it for every metre.
    if line:find("^前往标记区域") then
        return job.c.kind=="yacht" and "驾船前往标记海域" or "前往标记区域"
    end
    if line:find("^击杀") then return (line:gsub("（%d+ 米，.-）$","")) end
    return line..(line2=="摆脱通缉" and "，摆脱通缉" or "")
end
-- ---- The gold route ----------------------------------------------------------------------------
-- VISE::_START_GPS_ROUTE (slot, colour, flags, the point, an entity or none -> 1 when started), as
-- VISE's own delivery example; PATH::_HAS_ROUTE_IN_GPS_SLOT (slot -> b) and _STOP_ROUTE_IN_GPS_SLOT
-- (slot), both read from the game's code. A route the game drops is asked for again a few times,
-- then the plugin's path is used. The main script asks with "x y z" or "off"; true: done here.
local GOLD = 0x0490DEB3   -- COLOR_OBJECTIVE
local R = { on = false, at = nil, tries = 0, next = 0, slot = 3, ticks = 0 }
local function now()
	return R.ticks / 30   -- the main script calls M.guide every tick (about 30 a second)
end
local function gps(p)
	if not C.gold_route or vise.native.resolve("VISE::_START_GPS_ROUTE") == nil then
		return false
	end
	local ok, r = pcall(N, "VISE::_START_GPS_ROUTE", "i32,u32,u32,v3,h->i32", C.gps_slot, GOLD, 0, p[1], p[2], p[3], ZERO)
	return ok and r == 1
end
local function route_off()
	if R.on then   -- only a route this script started (stopping an empty slot crashes the game)
		pcall(N, "PATH::_STOP_ROUTE_IN_GPS_SLOT", "i32->", C.gps_slot)
		R.on = false
	end
end
function M.route(at, slot)
	R.slot = slot or R.slot
	route_off()
	local x, y, z = string.match(at or "", "^(%S+) (%S+) (%S+)$")
	if x == nil or not C.gold_route then
		R.at = nil
		return false
	end
	R.at, R.tries, R.next = { tonumber(x), tonumber(y), tonumber(z) }, 0, now() + 5
	R.on = gps(R.at)
	if R.on then
		vise.log("contractor: route: the gold route is on")
		vise.log("drug_dealer: ROUT " .. R.slot .. " off")
	end
	return R.on
end
local function route_watch()
	if not R.on or now() < R.next then
		return
	end
	R.next = now() + 3
	local ok, has = pcall(N, "PATH::_HAS_ROUTE_IN_GPS_SLOT", "i32->b", C.gps_slot)
	if ok and not CREW.yes(has) then
		R.tries += 1
		if R.tries <= 3 and gps(R.at) then
			vise.log("contractor: route: the game dropped the gold route; asked again")
		else
			R.on = false
			vise.log("contractor: route: the gold route will not stay: the satnav plugin's path instead")
			vise.log(string.format("drug_dealer: ROUT %d %.2f %.2f %.2f", R.slot, R.at[1], R.at[2], R.at[3]))
		end
	end
end

function M.guide(job, line, line2)
	-- The route to the pink circle (lib\contractor_crew.luau): job.route { blip, x, y } when a level
	-- marks a place of its own (a shop), else the area's circle.
	local r = job ~= nil and (job.route or (job.blip_area and { job.blip_area, job.x, job.y })) or nil
	pcall(CREW.route, r and r[1], r and r[2], r and r[3], now())
	local text = job ~= nil and C.objective and goal(job, line, line2) or nil
	if text ~= G.text then
		G.text = text
		show(text)
	end
	R.ticks += 1
	if job == nil then
		route_off()
		pcall(KIT.stop)
		pcall(MANSION.off)
		pcall(BARGE.off)
		pcall(BARGE.sweep)
	else
		route_watch()
	end
end

return M
