-- The Contractor's mansion levels (scripts\contractor.luau, files of kind "mansion" in
-- contractor_files.luau), driven from lib\contractor_yacht.luau's tick.
--
-- "A message to the cartel": a cartel boss at home in his mansion in the city. The boss in his
-- office (the roofed spot nearest the file's middle) with his bodyguards, armed cartel guards
-- posted round the grounds, a pool party of guests in swimwear, and his Bengal tiger out on the
-- grounds. The job is the boss AND the tiger: you are paid only once both are dead and you are
-- clear. In a guard's clothes the whole house takes you for one of theirs (contractor_cover.luau's
-- guard role and lib\contractor_roles.luau's colleagues); the tiger is not fooled up close.
--
-- How the house is read (vise.log, "contractor: mansion:" lines, says how each step went):
--  1. from close by, the ground round the file's middle is felt point by point with the game's
--     ray test: the floor level there, whether a roof is over it (inside the house), and the low
--     ground of a pool;
--  2. which of the readings under a roof you can walk to from the grounds: from each reading in the
--     open, step by step to its neighbours, with two rays (waist and knee) that a wall or a window
--     stops and a door does not (doors open; only the map is asked). The boss, his bodyguards and
--     the tiger are only ever put where there is a way in. That does not catch a house whose doors
--     the game has locked: the second house saved was locked after the game's own robbery there
--     (16 Dec), with the tiger shut in, which is why the file is at the first one;
--  3. each person's spot is checked for walls round it before they are put there;
--  4. the people are made: bodyguards and guards first, then the boss, the tiger, the party.
-- If the house cannot be read, the contract is void with no penalty.
-- After editing, save contractor.luau too so it reloads with this file.
local C = {
	read_at = 170,      -- metres from the house it is read and the people made (its shape must be loaded)
	reach = 34,         -- metres round the middle that are read,
	step = 2.0,         -- metres between readings,
	per_tick = 24,      -- readings at a time,
	every = 0.1,        -- this many seconds apart (each reading asks the game for two rays)
	chest = 0.6,        -- a reading starts this far above the middle's height (yours, saved there:
	                    -- a person's middle is about 1.2 m above their feet),
	below = 4.5,        -- and looks this far below it for the floor
	level = 0.7,        -- outside: the grounds' level is within this much of the middle's floor,
	level_in = 1.6,     -- inside (under a roof): within this much (a house's floor is often up a few steps)
	inside_min = 6,     -- the boss needs at least this many readings inside the house; fewer, and the
	                    -- house is read again (the last try puts him wherever there is room)
	roof = 14,          -- something within this height over a reading: a roof (inside)
	pool = 0.9,         -- outside, ground this far below the floor: a pool (or a sunken garden)
	stair = 1.2,        -- two readings side by side this far apart in height at most: a way between them
	walls = 1,          -- what stops that way: the game's map only (walls, windows), not doors or furniture
	room = 0.6,         -- metres clear of walls round each person's spot (four rays at waist height)
	spacing = 1.6,      -- metres at least between people
	min_points = 40,    -- fewer readings at the house's level than this: read again
	tries = 4,          -- at most this many times, every
	again = 3,          -- this many seconds
	drop = 1.0,         -- people are made this far above the floor
	stay = 600000,      -- milliseconds people stand about
	tiger_pool = 13,    -- metres from the pool's middle the tiger is put, out on the grounds,
	tiger_roam = 5,     -- how far it strolls from there, and
	tiger_leash = 16,   -- how far it may get before it is sent back;
	tiger_near = 9,     -- metres the tiger goes for you from, whatever you wear,
	tiger_loud = 30,    -- and once the house is loud, from this far
	brief_after = 6,    -- seconds after the contract is taken it is described
	-- A rooftop bar (bar = true): scared once he knows (hands up, he does not run), begging face to face.
	chute_price = 1000, -- dollars a parachute is taken to cost at Ammu-Nation: less in your pocket, the rest is fronted
	shop_near = 10,     -- metres from the shop's door you are in the shop,
	shop_left = 30,     -- and this far you have left it
	face = 3.5,         -- metres you are face to face with him from: he goes down and begs
	beg_again = 8,      -- what he does is asked again this often (a task can end),
	plea_every = 3.5,   -- a new plea this often, shown
	plea_near = 25,     -- while you are within this many metres
	aim_sight = 30,     -- he knows once you aim at him from this close
	chute_far = 300,    -- metres from the bar the parachute is asked for (from closer, the way up)
	roof_near = 45,     -- on the roof: this close across,
	roof_up = 6,        -- and this close in height
	-- The boss's day and the guards' beats (lib\contractor_routine.luau).
	routine = true,     -- the boss walks a round: his office, the pool, a spot by the house on his own, a back room
	office_stay = 50,   -- seconds he stays at each
	pool_stay = 45,
	alone_stay = 40,
	room_stay = 35,
	pool_ring = 6,      -- metres from the pool's middle he stands (his guests are at 4)
	alone_gap = 7,      -- metres his bodyguard keeps back at the two stops he wants to himself
	alone_far = 8,      -- metres at least from the pool the spot on his own is,
	by_house = 3.1,     -- and within this of a way into the house
	room_far = 6,       -- metres at least from the office the back room is
	patrol = true,      -- every second guard on the grounds walks a beat; the others keep their posts
	patrol_stops = 3,   -- stops on a beat (his post is the first),
	patrol_arc = 40,    -- degrees round the house between two of them,
	patrol_near = 5,    -- metres from that line a stop may be,
	patrol_stay = 9,    -- and seconds he looks about at each
	-- Cash lying about (once a cash model is known: cash_model nil = none).
	cash_model = nil,
	cash = { 2000, 6000 },   -- dollars a stack is worth, between these
	grab = 1.4,         -- metres from a stack it is picked up from
}

-- The boss's Bengal tiger (crm_tiger_bengal_m_00; the game has no lion).
local TIGER = "0xE7F7F58DC54686D9"
-- The pool party: the guests in swimwear (the yacht party's), most of them women.
local GUESTS = {
	f = { "0xB54CFC21ABEA6939", "0x8818463C6FCC6F56", "0xCC485E52964117DD", "0xF445696978A971D6", "0xBF0D36F6D7DFAC0E",
		"0x76E2FF92F25766E0" },
	-- Hip-Hop Beach Party, Sugardaddy Swim, Young Local Beachgoer Sexy, Yacht Club, Young Resort Tourist Swim, Boatyard
	m = { "0x005EECF9D1881384", "0x5DC67E7F9021223B", "0x885AFD55813398D7", "0xA2EFDCFD54060A34" },
}

-- The rooftop bar's crowd (bar = true): out for a drink, in evening and smart clothes.
local BAR = {
	f = { "0x4754418711B410C1", "0xF445696978A971D6", "0x05FE32FB3876D61D" },   -- club VIP, yacht club, corporate formal
	m = { "0xA2EFDCFD54060A34", "0x13BB5F7616899F6D" },                          -- yacht club, a young local
}
-- What a cornered mark says while he begs (the objective line at the bottom).
local PLEAS = {"求你了，我只是送货的！","全拿走吧！","我发誓没看清你的脸。","我还有个女儿，求求你。"}

local N = vise.native.call
local CREW = require("contractor_crew")
local ROUTINE = require("contractor_routine")
local TAG = "contractor: mansion: "
local M = { C = C }

local function log(text)
	vise.log(TAG .. text)
end
local function flat(x1, y1, x2, y2)
	return math.sqrt((x1 - x2) ^ 2 + (y1 - y2) ^ 2)
end
local function heading(dx, dy)
	return (math.deg(math.atan2(-dx, dy)) + 360) % 360
end

-- Where the work is: the file's own spot (saved standing in the house, with the admin panel).
function M.at(c)
	if c.kind ~= "mansion" or c.at == nil then
		return nil
	end
	return c.at[1], c.at[2], c.at[3]
end

-- ---- The game's ray test (layouts as lib\contractor_yacht.luau's, read from the game's code) ----
local ZERO = string.rep("\0", 16)
local rb_hit, rb_at, rb_n, rb_e = buffer.create(8), buffer.create(32), buffer.create(32), buffer.create(32)
-- From one point to another: the height hit, false for nothing hit, nil if the test failed.
local function ray(x1, y1, z1, x2, y2, z2, mask)
	local ok, id = pcall(N, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,u32,h,u32->i32",
		x1, y1, z1, x2, y2, z2, mask or 0xFFFFFFFF, ZERO, 0)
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
	return buffer.readf32(rb_at, 8)
end
M.ray = ray   -- (the offline tests put a house of their own here)
local function put(h, x, y, z)
	pcall(N, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", h, x, y, z, false, false, false, 0.0)
end
local function face(h, hd)
	pcall(N, "ENTITY::SET_ENTITY_HEADING", "h,f32->", h, hd)
end

-- ---- 1. Reading the house -------------------------------------------------------------------
local function new_read(s)
	s.cells, s.k, s.pts, s.at_tick = {}, 1, {}, 0
	local r = C.reach
	for dx = -r, r, C.step do
		for dy = -r, r, C.step do
			if dx * dx + dy * dy <= r * r then
				table.insert(s.cells, { s.x + dx, s.y + dy })
			end
		end
	end
	-- Nearest the middle first: the floor there is the house's level.
	table.sort(s.cells, function(a, b)
		return (a[1] - s.x) ^ 2 + (a[2] - s.y) ^ 2 < (b[1] - s.x) ^ 2 + (b[2] - s.y) ^ 2
	end)
	s.floor = nil
end
-- A slice of readings; true once the whole house is read.
local function read(s, clock)
	if clock < s.at_tick then
		return false
	end
	s.at_tick = clock + C.every
	local top = s.z + C.chest
	for _ = 1, C.per_tick do
		local cell = s.cells[s.k]
		if cell == nil then
			return true
		end
		s.k += 1
		local x, y = cell[1], cell[2]
		local f = M.ray(x, y, top, x, y, s.z - C.below)
		if type(f) == "number" then
			s.floor = s.floor or f
			local up = M.ray(x, y, f + 1.0, x, y, f + C.roof)
			local roofed = type(up) == "number"
			if math.abs(f - s.floor) <= (roofed and C.level_in or C.level) then
				table.insert(s.pts, { x = x, y = y, z = f, inside = roofed })
			elseif not roofed and f < s.floor - C.pool then
				table.insert(s.pts, { x = x, y = y, z = f, pool = true })
			end
		end
	end
	return s.k > #s.cells
end
-- Which readings can be walked to from the grounds. Every reading in the open can; from those,
-- outwards: a neighbour is reached when nothing is between the two at waist and at knee height.
local SIDES = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }
local function new_walk(s)
	s.grid, s.queue, s.qk = {}, {}, 1
	s.key = function(x, y)
		return math.floor((x - s.x) / C.step + 0.5) .. ":" .. math.floor((y - s.y) / C.step + 0.5)
	end
	for _, p in s.pts do
		if not p.pool then
			s.grid[s.key(p.x, p.y)] = p
			if not p.inside then
				p.walk = true
				table.insert(s.queue, p)
			end
		end
	end
end
-- A slice of it; true once done.
local function walk(s, clock)
	if clock < s.at_tick then
		return false
	end
	s.at_tick = clock + C.every
	local n = 0
	while n < C.per_tick do
		local a = s.queue[s.qk]
		if a == nil then
			return true
		end
		a.side = (a.side or 0) + 1
		local d = SIDES[a.side]
		if d == nil then
			s.qk += 1
		else
			local b = s.grid[s.key(a.x + d[1] * C.step, a.y + d[2] * C.step)]
			if b ~= nil and not b.walk and math.abs(b.z - a.z) <= C.stair then
				n += 1
				if M.ray(a.x, a.y, a.z + 1.0, b.x, b.y, b.z + 1.0, C.walls) == false
					and M.ray(a.x, a.y, a.z + 0.45, b.x, b.y, b.z + 0.45, C.walls) == false then
					b.walk = true
					table.insert(s.queue, b)
				end
			end
		end
	end
	return false
end
-- Room to stand: nothing within C.room of the spot at waist height, any way round.
local function room(p)
	local z = p.z + 1.0
	for _, d in { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } } do
		local hit = M.ray(p.x, p.y, z, p.x + d[1] * C.room, p.y + d[2] * C.room, z)
		if hit ~= false then
			return false
		end
	end
	return true
end
-- One person is placed a frame (placing everyone in one frame was far too much work for it): the
-- spot nearest the score's best with room round it, kept C.spacing from everyone placed.
local function pick(s, list, score)
	for _ = 1, 6 do
		local best, bs = nil, math.huge
		for _, p in list do
			if not s.used[p] and not p.pool then
				local v = score(p)
				if v < bs then
					local ok = true
					for _, q in s.placed do
						if (p.x - q.x) ^ 2 + (p.y - q.y) ^ 2 < C.spacing ^ 2 and math.abs(p.z - q.z) < 1.5 then
							ok = false
							break
						end
					end
					if ok then
						best, bs = p, v
					end
				end
			end
		end
		if best == nil then
			return nil
		end
		s.used[best] = true
		if room(best) then
			table.insert(s.placed, best)
			return best
		end
	end
	return nil
end

-- ---- 2./3. The people -------------------------------------------------------------------------
-- The plan's steps, each placing one person (s.steps, run one a frame by M.tick); false if the
-- house read as too little to use.
local function plan_party(s, job, player)
	local c = job.c
	-- inside: under a roof and walked to from the grounds; shut: under a roof behind walls or doors
	-- (nobody is put there); open: everywhere you can walk to.
	local inside, outside, pool, open, shut = {}, {}, {}, {}, 0
	for _, p in s.pts do
		if p.pool then
			table.insert(pool, p)
		elseif not p.inside then
			table.insert(outside, p)
			table.insert(open, p)
		elseif p.walk then
			table.insert(inside, p)
			table.insert(open, p)
		else
			shut += 1
		end
	end
	if #inside + shut + #outside < C.min_points then
		return false
	end
	if not c.bar and #inside + shut < C.inside_min and s.tries + 1 < C.tries then
		log(string.format("only %d readings inside the house: read again", #inside + shut))
		return false
	end
	log(string.format("under a roof: %d readings with a way in, %d walled in%s", #inside, shut,
		#inside < C.inside_min and ": the boss is out on the grounds" or ""))
	local okm, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
	local lucia = okm and not CREW.yes(male)
	local team = CREW.GUARDS[c.detail or "cartel"] or CREW.GUARDS.security
	local armour = math.min(100, c.armour or 0)
	s.used, s.placed, s.plan, s.steps = {}, {}, {}, {}
	s.counts = { inside = #inside, outside = #outside, pool = #pool }
	local function add(role, model, p, hd, ready)
		table.insert(s.plan, { role = role, model = model, p = p, hd = hd % 360, ready = ready, n = #s.plan })
	end
	local function armed(h)
		CREW.arm(h)
		if armour > 0 then
			CREW.armour(h, armour)
		end
	end
	local function step(f)
		table.insert(s.steps, f)
	end
	local where = (#inside >= C.inside_min and not c.bar) and inside or open
	-- The boss: inside, in the middle of the house (the file's office spot, if it has one).
	local ox, oy = s.x, s.y
	if c.office then
		ox, oy = c.office[1], c.office[2]
	elseif #inside >= C.inside_min and not c.bar then   -- (a bar: at the spot it was saved from)
		ox, oy = 0, 0
		for _, p in inside do
			ox += p.x / #inside
			oy += p.y / #inside
		end
	end
	step(function()
		local boss = pick(s, where, function(p)
			return flat(p.x, p.y, ox, oy)
		end)
		if boss == nil then
			return false
		end
		s.boss = boss
		job.x, job.y, job.z = boss.x, boss.y, boss.z
		add("mark", c.mark or (CREW.MARKS[c.look or "cartel"] or CREW.MARKS.cartel)[1], boss, math.random(0, 359))
	end)
	for n = 1, c.guards or 0 do
		step(function()
			local b = s.boss
			local p = pick(s, where, function(q)
				return math.abs(flat(q.x, q.y, b.x, b.y) - 2.2) + math.abs(q.z - b.z) * 4
			end)
			if p then
				add("guard", CREW.pick(team, n), p, heading(p.x - b.x, p.y - b.y), armed)
				s.plan[#s.plan].escort = C.routine and n == 1   -- (he goes where the boss goes)
			end
		end)
	end
	-- The pool party: round the pool if there is one, else on the grounds' open middle.
	local px, py = nil, nil
	if #pool >= 2 then
		px, py = 0, 0
		for _, p in pool do
			px += p.x / #pool
			py += p.y / #pool
		end
	elseif #outside > 0 then
		local q = outside[math.ceil(#outside / 2)]
		px, py = q.x, q.y
	else
		px, py = s.x, s.y   -- (no grounds read: round the middle; the party always happens)
	end
	-- The tiger: out on the grounds in sight of the party, C.tiger_pool metres from the pool's middle
	-- (in the house it was never seen: the house is shut, and left to wander it walked off, 17 Dec
	-- 2026). It is always there: with no grounds read, a few rooms from the boss; with no room
	-- anywhere, on a spot without the wall check.
	step(function()
		if c.bar then
			return   -- (a bar has no tiger)
		end
		local b = s.boss
		local function near(q)
			return math.abs(flat(q.x, q.y, b.x, b.y) - 8)
		end
		local cat = #outside > 0 and pick(s, outside, function(q)
			return math.abs(flat(q.x, q.y, px, py) - C.tiger_pool) + math.random()
		end) or nil
		s.cat_out = cat ~= nil
		cat = cat or pick(s, where, near) or pick(s, open, near)
		if cat == nil then
			local best = math.huge
			for _, q in open do
				if not q.pool and not s.used[q] and near(q) < best then
					cat, best = q, near(q)
				end
			end
		end
		if cat then
			s.has_cat = true
			log(string.format("the tiger: %s, %.0f m from the pool's middle", s.cat_out and "out on the grounds" or "in the house (no grounds read)",
				flat(cat.x, cat.y, px, py)))
			add("tiger", TIGER, cat, math.random(0, 359))
		end
	end)
	-- Guards posted round the grounds, far from the boss and from each other.
	local posts = c.posts or 0
	for n = 1, posts do
		step(function()
			local b = s.boss
			local list = (#outside >= 4 and n % 3 ~= 0) and outside or open
			local p = pick(s, list, function(q)
				local m = flat(q.x, q.y, b.x, b.y)
				for _, o in s.placed do
					m = math.min(m, flat(q.x, q.y, o.x, o.y) * 1.5)
				end
				return -m
			end)
			if p then
				local women = lucia and n == posts and CREW.WOMEN[c.detail or "cartel"]
				add("post", women and CREW.pick(women) or CREW.pick(team, n + 3), p, heading(p.x - s.x, p.y - s.y), armed)
				s.plan[#s.plan].beat = C.patrol and n % 2 == 0   -- (he walks a beat)
			end
		end)
	end
	s.guests = 0
	if px ~= nil then
		for n = 1, c.guests or 0 do
			step(function()
				local p = pick(s, #outside > 0 and outside or open, function(q)
					if c.bar then   -- (a bar: spread over the roof)
						return math.abs(flat(q.x, q.y, s.x, s.y) - 7) + math.random() * 8
					end
					return math.abs(flat(q.x, q.y, px, py) - 4) + math.random() * 2
				end)
				if p then
					-- Most of them women; some men, so Jason has swimwear to take too.
					local men = (n % 4 == 0) ~= lucia and n > 1
					local G = c.bar and BAR or GUESTS
					add("guest", CREW.pick(men and G.m or G.f, n), p, heading(px - p.x, py - p.y))
					s.guests += 1
				end
			end)
		end
	end
	return true
end

-- Everyone planned: they are made (bodyguards and guards first, so the detail is all there when the
-- main script finds the boss).
local function make_party(s, job)
	local c, sq = job.c, s.sq
	local ORDER = { guard = 1, post = 2, mark = 3, tiger = 4, guest = 5 }
	table.sort(s.plan, function(a, q)
		if ORDER[a.role] ~= ORDER[q.role] then
			return ORDER[a.role] < ORDER[q.role]
		end
		return a.n < q.n
	end)
	for _, q in s.plan do
		local e = sq:add("ped", q.role, q.model, q.p.x, q.p.y, q.p.z + C.drop, q.hd, function(h)
			CREW.hold(h)
			if q.role ~= "tiger" then
				CREW.stand(h, C.stay)
			else
				CREW.stroll(h, q.p.x, q.p.y, q.p.z, C.tiger_roam)   -- (it keeps to its patch of the grounds)
			end
			face(h, q.hd)
			if q.ready then
				q.ready(h)
			end
		end)
		e.home, e.p, e.face = true, q.p, q.hd
		e.escort, e.beat = q.escort, q.beat
	end
	local r = 0
	for _, p in s.pts do
		r = math.max(r, flat(p.x, p.y, s.x, s.y))
	end
	s.zone = { x = s.x, y = s.y, z = s.floor or s.z, r = r + 3, keep = c.bar or nil }   -- (keep: the detail never sends the mark running)
	local k, n = s.counts, { guard = 0, post = 0 }
	for _, q in s.plan do
		n[q.role] = (n[q.role] or 0) + 1
	end
	log(string.format("the house: %d readings inside, %d outside, %d of a pool; the boss (%s), %d bodyguards, %d guards, %s, %d guests",
		k.inside, k.outside, k.pool, (s.boss and s.boss.inside) and "inside" or "NOT inside", n.guard, n.post, s.has_cat and "the tiger" or (c.bar and "a bar, no tiger" or "NO tiger (no room)"), s.guests))
	s.plan, s.steps, s.used, s.placed = nil, nil, nil, nil
end

-- ---- While the house is on ----------------------------------------------------------------------
local function hexes(list)
	local out = {}
	for _, h in list do
		table.insert(out, CREW.hex(h))
	end
	return out
end

local function go_loud(s, job, player, why)
	job.loud, job.alarm = true, true
	log("loud: " .. why)
	for _, e in s.sq.list do
		if e.st == "have" and CREW.exists(e.h) and not CREW.dead(e.h) then
			if e.role == "post" or e.role == "guard" then
				CREW.attack(e.h, player)
			elseif e.role == "guest" then
				CREW.flee(e.h, player)
			end
		end
	end
end

-- The tiger: goes for you up close (and from further once the house is loud); its death is half
-- the job (job.hold keeps the main script from paying until it is dead).
local function tiger(s, job, player, clock)
	if job.c.bar then
		return
	end
	local e = s.cat
	if e == nil then
		for _, q in s.sq.list do
			if q.role == "tiger" then
				e = q
				s.cat = q
			end
		end
		if e == nil then
			return
		end
	end
	if e.st == "failed" then
		if not s.no_cat then
			s.no_cat = true
			job.hold = nil
			log("the tiger never came: the boss alone is the job")
		end
		return
	end
	if e.st ~= "have" or e.h == nil then
		job.hold = "击杀头目的老虎"
		return
	end
	if CREW.dead(e.h) or not CREW.exists(e.h) then
		if job.hold ~= nil then
			job.hold = nil
			log("the tiger is dead")
			if s.sms then
				s.sms("老虎已被击杀，警告已经送到。", 6)
			end
		end
		return
	end
	job.hold = "击杀头目的老虎"
	local x, y, z = CREW.pos(e.h)
	local mx, my = CREW.pos(player)
	if x and mx then
		local d = flat(x, y, mx, my)
		-- Where it is, said once; strayed off its patch (not after you), it is sent back.
		local far = e.p ~= nil and flat(x, y, e.p.x, e.p.y) or 0
		e.since = e.since or clock
		if not e.told and clock - e.since > 4 then
			e.told = true
			log(string.format("the tiger is %s: %.0f m from its spot, %.1f m %s it, %.0f m from you", s.cat_out and "out on the grounds" or "in the house",
				far, math.abs(z - e.p.z), z < e.p.z and "under" or "over", d))
		end
		if not e.hunting and far > C.tiger_leash and clock >= (e.back or 0) then
			e.back = clock + 12
			CREW.stroll(e.h, e.p.x, e.p.y, e.p.z, C.tiger_roam)
			log(string.format("the tiger strayed %.0f m: sent back", far))
		end
		if not e.hunting and (d <= C.tiger_near or (job.loud and d <= C.tiger_loud)) then
			e.hunting = true
			CREW.attack(e.h, player)
			log(string.format("the tiger goes for you (%.0f m)", d))
		end
	end
end

-- Cash lying about: stacks put out once (C.cash_model), picked up by walking over them.
local function cash(s, job, player)
	if C.cash_model == nil or s.cash_done or s.pts == nil then
		return
	end
	s.cash_done = true
	-- (placed and picked up here once a cash model is known)
end

-- ---- 5. The boss's day and the guards' beats ---------------------------------------------------
-- The best of `list` by `score` (the lowest; nil: not this one) with room round it and nobody's
-- spot within C.spacing.
local function best_spot(s, list, score)
	local order = {}
	for _, p in list do
		local v = score(p)
		if v ~= nil then
			table.insert(order, { p = p, v = v })
		end
	end
	table.sort(order, function(a, b)
		return a.v < b.v
	end)
	for i = 1, math.min(#order, 6) do
		local p, free = order[i].p, true
		for _, e in s.sq.list do
			if e.p ~= nil and (e.p.x - p.x) ^ 2 + (e.p.y - p.y) ^ 2 < C.spacing ^ 2 then
				free = false
			end
		end
		for _, q in s.rt.spots do
			if (q.x - p.x) ^ 2 + (q.y - p.y) ^ 2 < C.spacing ^ 2 then
				free = false
			end
		end
		if free and room(p) then
			table.insert(s.rt.spots, p)
			return p
		end
	end
	return nil
end

-- Worked out once everyone is there, a step a frame: where the boss goes, where his bodyguard
-- waits, and which way each walking guard's beat runs. All from the readings of the house.
local function plan_day(s)
	local rt = { steps = {}, walkers = {}, spots = {} }
	s.rt = rt
	local inside, outside, pool, all = {}, {}, {}, {}
	for _, p in s.pts do
		if p.pool then
			table.insert(pool, p)
		elseif not p.inside then
			table.insert(outside, p)
			table.insert(all, p)
		elseif p.walk then
			table.insert(inside, p)
			table.insert(all, p)
		end
	end
	local boss = nil
	for _, e in s.sq.list do
		if e.role == "mark" and e.st == "have" and e.p ~= nil then
			boss = e
		elseif e.role == "guard" and e.escort and e.st == "have" then
			rt.guard = e
		end
	end
	local function step(f)
		table.insert(rt.steps, f)
	end
	if C.routine and boss ~= nil then
		local b = boss.p
		local stops = { { b.x, b.y, b.z, stay = C.office_stay, name = "office" } }
		local px, py = nil, nil
		if #pool >= 2 then
			px, py = 0, 0
			for _, p in pool do
				px += p.x / #pool
				py += p.y / #pool
			end
		elseif #outside > 0 then
			local q = outside[math.ceil(#outside / 2)]
			px, py = q.x, q.y
		end
		step(function()   -- by the pool, with his guests
			if px == nil then
				return
			end
			local p = best_spot(s, outside, function(q)
				return math.abs(flat(q.x, q.y, px, py) - C.pool_ring)
			end)
			if p then
				table.insert(stops, { p.x, p.y, p.z, stay = C.pool_stay, name = "pool" })
			end
		end)
		step(function()   -- on his own: outside by the house, away from the party and the posts
			local by = {}
			for _, q in outside do
				for _, i in inside do
					if (q.x - i.x) ^ 2 + (q.y - i.y) ^ 2 <= C.by_house ^ 2 and math.abs(q.z - i.z) <= C.stair then
						table.insert(by, q)
						break
					end
				end
			end
			local p = best_spot(s, by, function(q)
				local far = px ~= nil and flat(q.x, q.y, px, py) or 20
				if far < C.alone_far then
					return nil
				end
				local post = 20
				for _, e in s.sq.list do
					if e.role == "post" and e.p ~= nil then
						post = math.min(post, flat(q.x, q.y, e.p.x, e.p.y))
					end
				end
				return -(far + post * 0.5)
			end)
			if p then
				table.insert(stops, { p.x, p.y, p.z, stay = C.alone_stay, name = "terrace", alone = true })
			end
		end)
		step(function()   -- a back room, the far end of the house from his office
			local p = best_spot(s, inside, function(q)
				local d = flat(q.x, q.y, b.x, b.y)
				return d >= C.room_far and -d or nil
			end)
			if p then
				table.insert(stops, { p.x, p.y, p.z, stay = C.room_stay, name = "back room", alone = true })
			end
		end)
		step(function()   -- where his bodyguard waits at the stops he wants to himself
			local names = {}
			for i, st in stops do
				table.insert(names, st.name)
				if st.alone then
					local prev = stops[i - 1]
					st.wait = best_spot(s, all, function(q)
						local d = flat(q.x, q.y, st[1], st[2])
						if d < C.alone_gap - 2 then
							return nil
						end
						return math.abs(d - C.alone_gap) + flat(q.x, q.y, prev[1], prev[2]) * 0.15
					end)
				end
			end
			if #stops < 2 then
				log("the boss keeps to his office: the house gave no other place for him")
				return
			end
			rt.boss, rt.boss_e = ROUTINE.new(boss.h, stops, { loop = "round", name = "头目", first = 0.5 }), boss
			log(string.format("the boss's day: %s, and round again; %s", table.concat(names, ", "),
				rt.guard ~= nil and "one bodyguard goes with him and keeps back where he wants to be alone" or "nobody goes with him"))
		end)
	end
	if C.patrol then
		local turn = 1
		for _, e in s.sq.list do
			if e.role == "post" and e.beat and e.st == "have" and e.p ~= nil then
				local dir = turn
				turn = -turn
				step(function()
					local p = e.p
					local a0, rad = math.atan2(p.y - s.y, p.x - s.x), flat(p.x, p.y, s.x, s.y)
					local stops, far = { { p.x, p.y, p.z, stay = C.patrol_stay, name = "post" } }, 0
					for j = 1, C.patrol_stops - 1 do
						local a = a0 + math.rad(C.patrol_arc) * j * dir
						local tx, ty = s.x + math.cos(a) * rad, s.y + math.sin(a) * rad
						local w = best_spot(s, outside, function(q)
							local d = flat(q.x, q.y, tx, ty)
							return d <= C.patrol_near and d or nil
						end)
						if w == nil then
							break
						end
						far += flat(w.x, w.y, stops[#stops][1], stops[#stops][2])
						table.insert(stops, { w.x, w.y, w.z, stay = C.patrol_stay, name = "beat " .. j })
					end
					if #stops < 2 then
						e.beat = false
						return
					end
					e.walk = ROUTINE.new(e.h, stops, { loop = "back", name = "a guard", first = math.random() })
					table.insert(rt.walkers, e)
					log(string.format("a guard's beat: %d stops, %.0f m one way, %s round the house", #stops, far,
						dir > 0 and "one way" or "the other way"))
				end)
			end
		end
	end
end

-- The boss's bodyguard: with him on the way, and back from him at a stop he wants to himself.
local function escort(s, job, st)
	local rt = s.rt
	local g = rt.guard
	if g == nil or not CREW.exists(g.h) or CREW.dead(g.h) or CREW.dead(rt.boss_e.h) then
		return
	end
	local d = job.detail
	if d ~= nil and d.away ~= nil and d.guards[d.away.i] == g.h then
		return   -- (called off to a whistle or a coin: he comes back by himself)
	end
	if st.alone and st.wait ~= nil then
		CREW.stroll(g.h, st.wait.x, st.wait.y, st.wait.z, 1.0)
	else
		CREW.escort(g.h, rt.boss_e.h, 1.4, -1.6)
	end
end

-- Every tick while the house is on and quiet. Loud, it is over: everyone has other things to do.
local function day(s, job, clock)
	local passed = clock - (s.day_at or clock)
	s.day_at = clock
	if not (C.routine or C.patrol) or (s.rt ~= nil and s.rt.over) or s.scared then   -- (s.scared: a bar's mark knows)
		return
	end
	local d = job.detail
	if job.loud or (d ~= nil and d.state == "hostile") then
		if s.rt ~= nil then
			s.rt.over = true
			log("the day's round is over: the house is loud")
		end
		return
	end
	if s.rt == nil then
		if C.routine then
			job.rt_at = clock + 600
		end
		if s.sq:busy() then
			return
		end
		plan_day(s)
	end
	local rt = s.rt
	local f = table.remove(rt.steps, 1)
	if rt.boss ~= nil or (C.routine and f ~= nil) then
		-- The main script's own walk-about for a mark (every half minute, 18 m round where he was
		-- put) is kept off him: his day is the one here.
		job.rt_at, job.moved_at = clock + 600, nil
	end
	if f ~= nil then
		f()
		return
	end
	local calm = d == nil or d.state ~= "alert"
	local away = (d ~= nil and d.away ~= nil) and d.guards[d.away.i] or nil
	if rt.boss ~= nil then
		local ev, st = ROUTINE.step(rt.boss, passed, calm)
		if ev == "to" then
			log(string.format("the boss sets off for the %s%s", st.name,
				(st.alone and st.wait ~= nil and rt.guard ~= nil) and string.format(": his bodyguard keeps %d m back", C.alone_gap) or ""))
			escort(s, job, st)
			if st.alone and not rt.told and s.sms then
				rt.told = true
				s.sms("他偶尔会独处，留意他的去向。", 7)
			end
		elseif ev == "at" then
			log(string.format("the boss is at the %s for %d s%s", st.name, st.stay, st.alone and ", on his own" or ""))
		elseif ev == "skip" then
			log("the boss could not get to the " .. st.name .. ": on to the next place")
			escort(s, job, (ROUTINE.at(rt.boss)))
		elseif ev == "over" then
			log("the boss's day is over")
		end
	end
	for _, e in rt.walkers do
		local ev, st = ROUTINE.step(e.walk, passed, calm and e.h ~= away)
		if ev == "skip" then
			log("a guard could not get to a stop of his beat (" .. st.name .. "): on to the next")
		elseif ev == "to" and not e.beat_said then
			e.beat_said = true
			-- A guard who walks comes back to his beat after a whistle, not to stand at his post.
			if d ~= nil and d.posts ~= nil and d.posts[e.h] ~= nil then
				d.posts[e.h].stay = false
			end
			log("a guard sets off on his beat")
		end
	end
end

-- ---- 6. A rooftop bar (bar = true) ----------------------------------------------------------------
-- First a parachute from Ammu-Nation (the file's shops: their doors, the nearest one is marked, the
-- pink route going there); short of cash there, the Cicada fronts it (off the fee: job.front). Then the
-- way up, and the Cicada's texts (the file's say: seconds after it was taken, words; chute = about
-- the parachute, not sent once it is moot).
local CASH_ITEM = 0x7c407083
local STYLE = vise.joaat("blip_style_objective")
local PINK = 0x0490DEB3   -- (the main script's area colour)
local shop_blip = nil
local function blip_off()
	if shop_blip ~= nil then
		local b = buffer.create(4)
		buffer.writei32(b, 0, shop_blip)
		pcall(N, "MAP::REMOVE_BLIP", "buf->", b)
		shop_blip = nil
	end
end
M.off = blip_off   -- (when the contract ends: lib\contractor_yacht.luau)
-- The cash you carry (as the main script reads it), or nil.
local function cash_of(ped)
	local ok, inv = pcall(N, "INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", ped)
	if not ok or type(inv) ~= "number" or inv == -1 or inv == 0 then
		return nil
	end
	local best = nil
	for _, flag in { false, true } do
		local ok2, n = pcall(N, "INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID", "i32,u32,b->i32", inv, CASH_ITEM, flag)
		if ok2 and type(n) == "number" and n >= 0 and (best == nil or n > best) then
			best = n
		end
	end
	return best
end
local function shop_step(s, job, player, clock, x, y, z)
	local c = job.c
	if s.shop == nil then
		local best = math.huge
		for _, p in c.shops or {} do
			local d = flat(x, y, p[1], p[2])
			if d < best then
				s.shop, best = p, d
			end
		end
		if s.shop == nil then
			s.shop_done = true   -- (no shop known: the objective only says where to get one)
			s.no_shop = true
			log("no Ammu-Nation known for the parachute: none is marked")
			return
		end
		local p = s.shop
		local ok, id = pcall(N, "MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", STYLE, p[1], p[2], p[3])
		if ok and type(id) == "number" and id ~= 0 then
			shop_blip = id
			pcall(N, "MAP::_BLIP_OVERRIDE_COLOUR", "i32,b,u32->b", id, true, PINK)
		end
		log(string.format("Ammu-Nation for the parachute: %.0f m from you, marked", best))
	end
	local p = s.shop
	job.route = shop_blip and { shop_blip, p[1], p[2] } or nil   -- (the pink route goes to the shop)
	local d = flat(x, y, p[1], p[2])
	if not s.inside and d <= C.shop_near and math.abs(z - p[3]) <= 5 then
		s.inside = clock
		local cash = cash_of(player)
		log(string.format("in Ammu-Nation: %s in cash", tostring(cash)))
		if cash ~= nil and cash < C.chute_price and not s.fronted then
			local need = C.chute_price - cash
			s.fronted, job.front = true, need
			vise.log(string.format("drug_dealer: INV A %08x %d %s 0", CASH_ITEM, need, CREW.hex(player)))
			s.sms(string.format("已为你垫付降落伞费用 $%d，将从报酬中扣除。", need), 8)
			log(string.format("fronted $%d for the parachute", need))
		end
	elseif s.inside and d > C.shop_left then
		s.shop_done, s.chute, job.route = true, true, nil
		blip_off()
		log("out of Ammu-Nation: on to the roof")
		s.sms("现在前往艾芙露维亚的天台酒吧。", 7)
	end
	job.tip = s.inside and "购买降落伞，然后前往艾芙露维亚的天台酒吧。" or "到武装国度购买降落伞。"
end
local function bar_way(s, job, player, clock)
	local c = job.c
	s.told = s.told or 0
	local nxt = c.say and c.say[s.told + 1]
	if nxt ~= nil and clock - s.started >= nxt[1] then
		s.told += 1
		if not (nxt.chute and (s.shop_done or s.inside or s.up)) then
			s.sms(nxt[2], 9)
		end
	end
	if s.down or s.scared then
		return
	end
	local x, y, z = CREW.pos(player)
	if x == nil then
		return
	end
	local d = flat(x, y, s.x, s.y)
	if not s.up and s.told >= 1 and d <= C.roof_near and math.abs(z - s.z) <= C.roof_up then
		s.up = true
		log(string.format("you are on the roof (%.0f m from its middle)", d))
		if not s.shop_done then   -- (up without leaving the shop first: the shop is let go)
			s.shop_done, s.chute, job.route = true, s.chute or s.inside ~= nil, nil
			blip_off()
		end
		if c.near then
			s.sms(c.near, 8)
		end
	end
	if s.up then
		job.tip = nil
	elseif c.chute and not s.shop_done then
		shop_step(s, job, player, clock, x, y, z)
	elseif s.no_shop and d > C.chute_far then
		job.tip = "先到武装国度购买降落伞，再前往艾芙露维亚的天台酒吧。"
	else
		job.tip = "前往艾芙露维亚的天台酒吧。"
	end
end
-- Scared: hands up, facing you (TASK::TASK_HANDS_UP as the main script's kidnappings use it). Face to
-- face: down, begging (TASK::TASK_COWER: ped, milliseconds (-1: on), from whom, 0; read from the
-- game's code).
local function hands_up(h, player)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, true)
	pcall(N, "TASK::TASK_HANDS_UP", "h,i32,h,i32,i32->", h, -1, player, -1, 0)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
local function beg(h, player)
	pcall(N, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, true)
	pcall(N, "TASK::TASK_COWER", "h,i32,h,i32->", h, -1, player, 0)
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, true)
end
-- The mark: once he knows (the bar went loud, his bodyguard drew, you aimed at him from close by, or
-- the game has him running) he does not run (there is nowhere to go on a roof): he is scared, hands
-- up where he stands. Face to face with you he goes down and begs. Killed begging: job.cold (the COLD
-- BLOODED bonus, lib\contractor_rank.luau).
local function cornered(s, job, player, clock)
	if s.down then
		if s.done_at ~= nil and clock >= s.done_at then
			s.done_at = nil
			if job.c.done then
				s.sms(job.c.done, 9)
			end
		end
		return
	end
	local h = s.mark_h
	if h == nil then
		if s.sq:came("mark") ~= true then
			return
		end
		h = s.sq:get("mark")
		s.mark_h = h
		if h == nil then
			return
		end
	end
	if CREW.dead(h) or not CREW.exists(h) then
		s.down, job.tip = true, nil
		if s.begging and CREW.dead(h) then
			job.cold = true
			log("cold blooded: he was begging for his life")
		end
		s.sms(s.chute and "跳下屋顶，打开降落伞。" or "立刻离开屋顶。", 6)
		s.done_at = clock + 10
		return
	end
	local x, y, z = CREW.pos(h)
	local mx, my, mz = CREW.pos(player)
	if x == nil or mx == nil then
		return
	end
	local d = math.sqrt((x - mx) ^ 2 + (y - my) ^ 2 + (z - mz) ^ 2)
	if not s.scared then
		local dt = job.detail
		local okf, run = pcall(N, "PED::IS_PED_FLEEING", "h->b", h)
		local why = (job.loud and "the bar went loud") or ((dt ~= nil and dt.state == "hostile") and "his bodyguard drew")
			or ((job.aimed and d <= C.aim_sight) and "you aimed at him") or ((okf and CREW.yes(run)) and "he saw it coming") or nil
		if why == nil then
			return
		end
		s.scared, s.again_at = clock, 0
		job.rt_at, job.moved_at = clock + 600, nil   -- (the main script's walk-about stays off him)
		log(string.format("the courier is scared: %s (%.0f m from you)", why, d))
		s.sms(string.format("%s吓坏了。天台上无路可逃。", job.who or "他"), 6)
	end
	if not s.begging and d <= C.face then
		s.begging, s.again_at = clock, 0
		log(string.format("the courier is face to face with you: down, begging (%.1f m)", d))
	end
	if clock >= s.again_at then
		s.again_at = clock + C.beg_again
		if s.begging then
			beg(h, player)
		else
			hands_up(h, player)
		end
	end
	job.tip = (s.begging and d <= C.plea_near) and PLEAS[math.floor((clock - s.begging) / C.plea_every) % #PLEAS + 1] or nil
end

function M.tick(job, player, clock, sms, wanted, here_x, here_y)
	local c = job.c
	if c.kind ~= "mansion" then
		return nil
	end
	local s = job.house
	if s == nil then
		s = { c = c, x = c.at[1], y = c.at[2], z = c.at[3], state = "wait", started = clock, tries = 0 }
		job.house = s
		job.hold = not c.bar and "击杀头目的老虎" or nil
	end
	s.sms = sms
	local d = flat(s.x, s.y, here_x, here_y)
	if s.sq == nil or s.sq:came("mark") ~= true then
		job.setup_at, job.look_stop = clock, clock + 75
	end
	if not s.said and clock - s.started >= C.brief_after then
		s.said = true
		if not c.bar then
			sms(string.format("目标是%s，注意老虎和附近的保镖。", job.who or "头目"), 8)
		end
	end
	if c.bar then
		bar_way(s, job, player, clock)
	end
	if not CREW.available() then
		if d <= C.read_at then
			return "无法生成任务人物，委托已取消，不计失败。"
		end
		return nil
	end
	if s.state == "wait" then
		if d > C.read_at then
			return nil
		end
		s.state, s.sq = "read", CREW.squad(false)
		job.squad = s.sq   -- the main script leaves the boss where we put him
		new_read(s)
		log(string.format("reading the house (%.0f m from you)", d))
	end
	if s.state == "read" then
		if read(s, clock) then
			s.state = "walk"
			new_walk(s)
		end
		return nil
	end
	if s.state == "walk" then
		if walk(s, clock) then
			s.grid, s.queue, s.key = nil, nil, nil
			s.state = plan_party(s, job, player) and "place" or "short"
		end
		return nil
	end
	if s.state == "place" then
		local f = table.remove(s.steps, 1)
		if f ~= nil then
			if f() == false then
				log("no spot for the boss in the house")
				s.state = "short"
			end
			return nil
		end
		make_party(s, job)
		s.state = "on"
		return nil
	end
	if s.state == "short" then
		s.tries += 1
		log(string.format("the house read as %d readings: too few (try %d of %d)", #s.pts, s.tries, C.tries))
		if s.tries >= C.tries then
			return "头目未出现，委托取消，不计失败。"
		end
		s.state, s.again = "rest", clock + C.again
		return nil
	end
	if s.state == "rest" then
		if clock >= s.again then
			s.state = "read"
			new_read(s)
		end
		return nil
	end
	-- The house is on: the detail knows its posts and the guests; the tiger; going loud.
	local sq, dt = s.sq, job.detail
	if dt ~= nil then
		dt.zone = s.zone
		dt.posts = dt.posts or {}
		dt.land = true   -- (a house: a whistle or a coin can draw a guard off his post)
		local grew = false
		for _, e in sq.list do
			if (e.role == "post" or e.role == "guard") and e.st == "have" and CREW.exists(e.h) and not e.known then
				e.known = true
				if not e.escort then   -- (the boss's own bodyguard has no post: he goes where the boss goes)
					dt.posts[e.h] = { e.p.x, e.p.y, e.p.z, stay = true, hd = e.face }
				end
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
		local bg = sq:all("guard")
		if dt.lead == nil and #bg >= 2 then
			dt.lead = bg[1]
		end
		if job.mine ~= nil and job.mine ~= s.stood and not job.loud then
			s.stood = job.mine   -- (the main script has just sent him for a walk: he has his own day here)
			if s.rt ~= nil and s.rt.boss ~= nil then
				ROUTINE.again(s.rt.boss)
			else
				CREW.stand(job.mine, C.stay)
			end
		end
	end
	local guests = sq:all("guest")
	if #guests ~= (s.guests_told or 0) then
		s.guests_told = #guests
		pcall(vise.events.emit, "contractor_guests", hexes(guests))
	end
	if not job.loud then
		if dt ~= nil and dt.state == "hostile" then
			go_loud(s, job, player, dt.why or "the guards drew")
		elseif wanted() > 0 and s.zone and CREW.aboard(s.zone, player) then
			go_loud(s, job, player, "the police were called while you were in the house")
		end
	end
	tiger(s, job, player, clock)
	cash(s, job, player)
	day(s, job, clock)
	if c.bar then
		cornered(s, job, player, clock)
	end
	return nil
end

return M
