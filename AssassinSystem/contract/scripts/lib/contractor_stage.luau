-- lib\contractor_stage.luau (The Contractor): a long shot at a place chosen by hand. A file of
-- kind "snipe" with stage = "<a name below>" (lib\contractor_files.luau) is run from here by
-- lib\contractor_snipe.luau instead of its own "any rooftop, anyone below".
--
-- What happens: you go to the building (the objective says so), then up to its roof, the nest.
-- Meanwhile the walkway far below is filled: the mark, and a crowd walking it end to end. Nobody
-- else is marked; the mark has the contract's marker over him (the user's call, 20 Dec 2026: without
-- it you could not tell him from the crowd). He keeps stopping; his round takes him out of your sight and
-- back. Hit somebody else, or miss, and they all run: he is gone in under a minute.
--
-- The walkway is only known as one point (where it was saved). Its shape is read by map rays once
-- the mark stands on it: the game loads the map's collision only about 200 m round you, and round
-- people who ask for it (ENTITY::SET_ENTITY_LOAD_COLLISION_FLAG), so nothing can be read before.
-- If nothing can be read at all, everyone just walks about near the saved point ("loose").
--
-- Natives first used here, their layouts read from the game's code (2026-12-17):
--   ENTITY::SET_ENTITY_LOAD_COLLISION_FLAG "h,b->", ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY "h->b",
--   PATH::ADD_NAVMESH_REQUIRED_REGION "f32,f32,f32->" (x, y, radius; one of the game's six places
--   for these, kept until the game is closed), MISC::HAS_BULLET_IMPACTED_IN_AREA "v3,f32,b,b->b".
local S = {}
local CREW = require("contractor_crew")
local ROUTINE = require("contractor_routine")
local MAN = require("contractor_mansion")
local N = vise.native.call
local TAG = "contractor: stage: "

-- door: the street door (where the contract's marker is). nest: where you shoot from. walk: one
-- point of where the mark is, on the level he walks.
S.STAGES = {
	maven = {
		name = "梅文公寓",
		door = { -524.46, 520.01, 2.98 },
		nest = { -505.19, 571.40, 184.00 },
		walk = { -459.39, 747.02, 9.73 },
		way = "北",   -- from the nest
	},
}

S.C = {
	arrive = 45,       -- metres from the door that count as being at the building
	nest_r = 45,       -- metres from the nest's point, on the map, that count as in it,
	nest_low = 12,     -- and at most this far below it
	crowd = 9,         -- people walking the walkway besides the mark
	alike = 2,         -- of them, how many look like him
	reach = 36,        -- metres from the saved point the walkway is read
	step = 2.5,        -- metres between readings
	climb = 0.7,       -- metres up or down from one reading to the next that can still be walked
	per_tick = 40,     -- rays a tick while reading
	most = 260,        -- readings at most
	few = 10,          -- fewer readings than this: not read ("loose")
	settle = 12,       -- seconds waited for the ground under the mark to load
	skip = 45,         -- metres from the nest the line of sight is tested from (past the nest's own roof)
	apart = 4,         -- metres between two people where they are made
	stop_stay = 16,    -- seconds the mark stands in your sight (the crowd: 1 to 3),
	hide_stay = 13,    -- and out of it
	hide_far = 8,      -- metres at least from one of his stops to the next
	misses = true,     -- a bullet landing near the walkway starts the panic
	miss_r = 45,       -- metres round the saved point that count as near
	gone_after = 40,   -- seconds after the panic starts that he is gone for good
	wrong_cut = 0.25,  -- share of the pay a bystander costs
	loose_r = 12,      -- "loose": metres round the saved point they walk about in
	tries = 2,         -- times the mark is made before the contract is void
}
local C = S.C

-- Men in a suit, as the mark (lib\contractor_crew.luau's "suit"), and the rest of the walkway.
local MARK = "0x37E46824DE0001A9"
local CROWD = { "0x13BB5F7616899F6D", "0x69BE63292F881387", "0xF8BC61E07CA8A431", "0x05FE32FB3876D61D", "0xBE1A87B5EF38F084",
	"0x2A183FEB65E84A8C", "0xA2EFDCFD54060A34" }

local function log(t)
	vise.log(TAG .. t)
end
local function flat(x1, y1, x2, y2)
	return math.sqrt((x1 - x2) ^ 2 + (y1 - y2) ^ 2)
end
local function yes(v)
	return v == true or (type(v) == "number" and v ~= 0)
end
local function ask(name, sig, ...)
	local ok, v = pcall(N, name, sig, ...)
	return ok and yes(v)
end

-- What it asks of the world (the offline tests put their own here).
S.ray = function(...)
	return MAN.ray(...)
end
S.io = {
	dead = function(h)
		return CREW.dead(h)
	end,
	exists = function(h)
		return CREW.exists(h)
	end,
	pos = function(h)
		return CREW.pos(h)
	end,
	-- A far-away person is kept in the world: the game's own, and the ground under them loaded.
	keep = function(h)
		CREW.hold(h)
		pcall(N, "ENTITY::SET_ENTITY_LOAD_COLLISION_FLAG", "h,b->", h, true)
	end,
	ground = function(h)
		return ask("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", "h->b", h)
	end,
	region = function(x, y, r)
		pcall(N, "PATH::ADD_NAVMESH_REQUIRED_REGION", "f32,f32,f32->", x, y, r)
	end,
	stand = function(h)
		CREW.stand(h, 600000)
	end,
	stroll = function(h, x, y, z, r)
		CREW.stroll(h, x, y, z, r)
	end,
	flee = function(h, from)
		pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", h, false)
		CREW.flee(h, from)
	end,
	fleeing = function(h)
		return ask("PED::IS_PED_FLEEING", "h->b", h)
	end,
	bullets = function(x, y, z, r)
		return ask("MISC::HAS_BULLET_IMPACTED_IN_AREA", "v3,f32,b,b->b", x, y, z, r, true, true)
	end,
	driving = function(h)
		return ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", h, false)
	end,
	unmark = function(id)
		if type(id) == "number" and id ~= 0 then
			local b = buffer.create(4)
			buffer.writei32(b, 0, id)
			pcall(N, "MAP::REMOVE_BLIP", "buf->", b)
		end
	end,
	available = function()
		return CREW.available()
	end,
	squad = function()
		return CREW.squad(false)
	end,
}
local IO = S.io

local function stage_of(c)
	return c ~= nil and c.stage ~= nil and S.STAGES[c.stage] or nil
end

-- Where the contract's marker goes: the street door.
function S.at(c)
	local st = stage_of(c)
	if st == nil then
		return nil
	end
	return st.door[1], st.door[2], st.door[3]
end

-- ---- 1. Reading the walkway --------------------------------------------------------------------
-- From the saved point outwards, a reading every C.step metres wherever the floor goes on at
-- about the same height with nothing in the way: the walkway and what it leads to on its level,
-- not the street under it. Each reading: can it be seen from the nest?
local DIRS = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }
local function cell_key(i, j)
	return i * 1024 + j
end
local function seen_from(st, x, y, z)
	local nx, ny, nz = st.nest[1], st.nest[2], st.nest[3] + 1.6
	local d = math.sqrt((x - nx) ^ 2 + (y - ny) ^ 2 + (z + 1.3 - nz) ^ 2)
	local f = math.min(0.8, C.skip / math.max(d, 1))
	return S.ray(nx + (x - nx) * f, ny + (y - ny) * f, nz + (z + 1.3 - nz) * f, x, y, z + 1.3, 1) == false
end
local function new_read(s, st)
	local w = st.walk
	local z = S.ray(w[1], w[2], w[3] + 1.6, w[1], w[2], w[3] - 1.5, 1)
	if type(z) ~= "number" then
		return false
	end
	local c = { i = 0, j = 0, x = w[1], y = w[2], z = z, n = 0, seen = seen_from(st, w[1], w[2], z) }
	s.cells, s.grid, s.queue = { c }, { [cell_key(0, 0)] = c }, { c }
	return true
end
local function read(s, st)
	local budget = C.per_tick
	while budget > 0 do
		local a = s.queue[1]
		if a == nil or #s.cells >= C.most then
			return true
		end
		a.n += 1
		local d = DIRS[a.n]
		if d == nil then
			table.remove(s.queue, 1)
		else
			local i, j = a.i + d[1], a.j + d[2]
			local k = cell_key(i, j)
			if s.grid[k] == nil and math.abs(i) * C.step <= C.reach and math.abs(j) * C.step <= C.reach then
				local x, y = st.walk[1] + i * C.step, st.walk[2] + j * C.step
				local z = S.ray(x, y, a.z + 1.6, x, y, a.z - 1.5, 1)
				budget -= 1
				if type(z) ~= "number" then
					s.grid[k] = false   -- (no floor there)
				elseif math.abs(z - a.z) <= C.climb then
					budget -= 2
					if S.ray(a.x, a.y, a.z + 0.9, x, y, z + 0.9, 1) == false then
						local c = { i = i, j = j, x = x, y = y, z = z, n = 0, seen = seen_from(st, x, y, z) }
						s.grid[k] = c
						table.insert(s.cells, c)
						table.insert(s.queue, c)
					end
				end
			end
		end
	end
	return false
end

-- ---- 2. The plan: the mark's round, the crowd's ends, where each is made --------------------------
local function best(list, score)
	local b, bv = nil, nil
	for _, c in list do
		local v = score(c)
		if v ~= nil and (bv == nil or v < bv) then
			b, bv = c, v
		end
	end
	return b
end
local function plan(s)
	local cells = s.cells
	local a, b, far = cells[1], cells[1], -1
	for i = 1, #cells do
		for j = i + 1, #cells do
			local d = (cells[i].x - cells[j].x) ^ 2 + (cells[i].y - cells[j].y) ^ 2
			if d > far then
				a, b, far = cells[i], cells[j], d
			end
		end
	end
	s.ends = { a, b }
	local seen, hid = {}, {}
	for _, c in cells do
		table.insert(c.seen and seen or hid, c)
	end
	local all_seen = #seen
	if #seen == 0 then
		seen, hid = cells, {}   -- (nothing reads as in view: the test from the nest cannot be trusted)
	end
	local home = cells[1].seen and cells[1] or best(seen, function(c)
		return flat(c.x, c.y, cells[1].x, cells[1].y)
	end) or cells[1]
	local stops = { { home.x, home.y, home.z, stay = C.stop_stay, name = "the middle" } }
	local function add(c, stay, name, hidden)
		if c ~= nil then
			table.insert(stops, { c.x, c.y, c.z, stay = stay, name = name, hidden = hidden })
		end
		return c
	end
	local function clear_of(c)
		for _, p in stops do
			if flat(c.x, c.y, p[1], p[2]) < C.hide_far then
				return false
			end
		end
		return true
	end
	-- Out of your sight, the nearest such place; then in sight again, as far as the walkway goes;
	-- then out of sight somewhere else, if there is such a place.
	add(best(hid, function(c)
		return clear_of(c) and flat(c.x, c.y, home.x, home.y) or nil
	end), C.hide_stay, "out of sight", true)
	add(best(seen, function(c)
		return clear_of(c) and -flat(c.x, c.y, home.x, home.y) or nil
	end), C.stop_stay, "the far end")
	add(best(hid, function(c)
		return clear_of(c) and -flat(c.x, c.y, home.x, home.y) or nil
	end), C.hide_stay, "out of sight again", true)
	if #stops < 3 then
		add(best(seen, function(c)
			return clear_of(c) and -flat(c.x, c.y, stops[#stops][1], stops[#stops][2]) or nil
		end), C.stop_stay, "the other end")
	end
	s.stops = stops
	local names = {}
	for _, p in stops do
		table.insert(names, p.name)
	end
	log(string.format("the walkway: %d readings, %.0f m end to end, %d of them in your sight from the nest, %d out of it%s",
		#cells, math.sqrt(far), all_seen, #cells - all_seen, all_seen == 0 and " (none in sight: the sight test is not trusted)" or ""))
	log("the mark's round: " .. table.concat(names, ", ") .. ", and round again" .. (#hid == 0 and
		" (nowhere on it is out of your sight)" or ""))
end

-- A reading near `c` (within `r` metres), any of them.
local function near_cell(s, c, r)
	local list = {}
	for _, q in s.cells do
		if flat(q.x, q.y, c.x, c.y) <= r then
			table.insert(list, q)
		end
	end
	return list[math.random(#list)]
end

-- The crowd is asked for: each made on a reading of their own, each with a walk of their own
-- between the two ends (there and back), hardly stopping.
local function crowd(s)
	local taken = { s.stops[1] }
	local order = table.clone(s.cells)
	for i = #order, 2, -1 do
		local j = math.random(i)
		order[i], order[j] = order[j], order[i]
	end
	local n = 0
	for _, c in order do
		if n >= C.crowd then
			break
		end
		local free = true
		for _, p in taken do
			if flat(c.x, c.y, p[1], p[2]) < C.apart then
				free = false
			end
		end
		if free then
			n += 1
			table.insert(taken, { c.x, c.y })
			local model = n <= C.alike and MARK or CROWD[(n - 1) % #CROWD + 1]
			local first = math.random(2)
			local e1, e2 = near_cell(s, s.ends[first], 6), near_cell(s, s.ends[3 - first], 6)
			local e
			e = s.sq:add("ped", "walker" .. n, model, c.x, c.y, c.z + 0.2, math.random(0, 359), function(h)
				IO.keep(h)
				e.walk = ROUTINE.new(h, {
					{ c.x, c.y, c.z, stay = 1, name = "start" },
					{ e1.x, e1.y, e1.z, stay = 1 + math.random() * 2, name = "one end" },
					{ e2.x, e2.y, e2.z, stay = 1 + math.random() * 2, name = "the other end" },
				}, { loop = "back", first = math.random() })
			end)
			table.insert(s.crowd, e)
		end
	end
	log(string.format("%d people asked for on the walkway, %d of them dressed like the mark", n, math.min(n, C.alike)))
end

-- "Loose": nothing could be read. Everyone is made at the saved point, one after another, and
-- walks about near it; the mark stands still now and then.
local function crowd_loose(s, st)
	local w = st.walk
	for n = 1, C.crowd do
		local model = n <= C.alike and MARK or CROWD[(n - 1) % #CROWD + 1]
		local e = s.sq:add("ped", "walker" .. n, model, w[1] + math.random() * 2 - 1, w[2] + math.random() * 2 - 1, w[3] + 0.2,
			math.random(0, 359), function(h)
				IO.keep(h)
				IO.stroll(h, w[1], w[2], w[3], C.loose_r)
			end)
		table.insert(s.crowd, e)
	end
	log(string.format("loose: %d people asked for at the saved point; they walk about within %d m of it", C.crowd, C.loose_r))
end

-- ---- 3. The scene, a step a tick -----------------------------------------------------------------
local function make_mark(s, st, clock)
	local w = st.walk
	s.mark = s.sq:add("ped", "mark", MARK, w[1], w[2], w[3] + 0.2, 0, function(h)
		IO.keep(h)
		IO.stand(h)
	end)
	s.scene, s.at = "mark", clock
end
local function scene(s, job, st, clock, passed)
	if s.scene == nil then
		if not IO.available() then
			s.void = "无法生成任务人物，委托已取消，不计失败。"
			return
		end
		s.sq, s.crowd, s.made = IO.squad(), {}, 1
		job.squad = s.sq   -- (the main script moves it along, and clears it when the contract ends)
		IO.region(st.walk[1], st.walk[2], 60.0)
		make_mark(s, st, clock)
		log("the walkway is being filled: the mark first")
	elseif s.scene == "mark" then
		if s.mark.st == "have" then
			s.scene, s.at = "settle", clock
		elseif s.mark.st == "failed" then
			if s.made >= C.tries then
				s.void = "步道上未出现目标，委托已取消，不计失败。"
				return
			end
			s.made += 1
			log("the mark never came: asked for again")
			make_mark(s, st, clock)
		end
	elseif s.scene == "settle" then
		-- The ground under him has to be there before anything can be read of it.
		if new_read(s, st) then
			s.scene = "read"
			log(string.format("the ground at the walkway is loaded after %.1f s (the game says so: %s): reading it", clock - s.at,
				tostring(IO.ground(s.mark.h))))
		elseif clock - s.at > C.settle then
			s.scene, s.loose = "on", { on = false, left = 4 }
			log(string.format("no ground could be read at the walkway after %d s (the game says it is loaded: %s): loose",
				C.settle, tostring(IO.ground(s.mark.h))))
			crowd_loose(s, st)
		end
	elseif s.scene == "read" then
		if read(s, st) then
			s.grid, s.queue = nil, nil
			if #s.cells < C.few then
				s.scene, s.loose = "on", { on = false, left = 4 }
				log(string.format("the walkway read as %d readings: too few, loose", #s.cells))
				crowd_loose(s, st)
			else
				plan(s)
				s.rt = ROUTINE.new(s.mark.h, s.stops, { loop = "round", name = "目标", first = 0.4 })
				crowd(s)
				s.scene = "on"
			end
		end
	elseif s.scene == "on" and not s.over then
		-- Everyone goes about their way.
		if s.rt ~= nil then
			local ev, p = ROUTINE.step(s.rt, passed, true)
			if ev == "to" then
				log("the mark sets off for " .. p.name)
			elseif ev == "at" then
				log(string.format("the mark is at %s for %d s%s", p.name, p.stay, p.hidden and " (out of your sight)" or ""))
			elseif ev == "skip" then
				log("the mark could not get to " .. p.name .. ": on to the next place")
			end
		elseif s.loose ~= nil then
			local l = s.loose
			l.left -= passed
			if l.left <= 0 then
				l.on = not l.on
				if l.on then
					IO.stroll(s.mark.h, st.walk[1], st.walk[2], st.walk[3], C.loose_r)
					l.left = 22 + math.random() * 10
				else
					IO.stand(s.mark.h)
					l.left = C.stop_stay
				end
			end
		end
		for _, e in s.crowd do
			if e.walk ~= nil then
				local ev, p = ROUTINE.step(e.walk, passed, true)
				if ev == "skip" and not s.skip_said then
					s.skip_said = true
					log("someone on the walkway could not get to " .. p.name .. " (said once)")
				end
			end
		end
	end
end

-- ---- 4. Who went down, and the panic -------------------------------------------------------------
local function panic(s, job, me, from, why)
	s.over, s.panic = true, s.t
	local n = 0
	for _, e in s.crowd do
		if e.st == "have" and IO.exists(e.h) and not IO.dead(e.h) then
			IO.flee(e.h, from)
			n += 1
		end
	end
	local h = s.mark.h
	if h ~= nil and IO.exists(h) and not IO.dead(h) then
		IO.flee(h, from)
	end
	log(string.format("panic (%s): %d of the crowd run, and the mark with them", why, n))
end
local function watch(s, job, st, me, clock, sms)
	local h = s.mark.h
	if h == nil or s.scene ~= "on" then
		return
	end
	if IO.dead(h) then
		if not s.done then
			s.done, s.over = true, true
			for _, e in s.crowd do
				if e.st == "have" and IO.exists(e.h) and not IO.dead(e.h) then
					IO.flee(e.h, h)
				end
			end
			log("the mark is down: the walkway empties")
		end
		return
	end
	local wrong = nil
	for _, e in s.crowd do
		if e.st == "have" and not e.down and IO.dead(e.h) then
			e.down, wrong = true, e.h
			s.wrong = (s.wrong or 0) + 1
			-- AssassinSystem keeps the quoted fee. The crowd still reacts.
		end
	end
	if wrong ~= nil then
		log(string.format("a bystander went down (%d so far): the pay is now $%d", s.wrong, job.pay))
		sms("目标正在逃跑。", 9)
		if s.panic == nil then
			panic(s, job, me, wrong, "a bystander was hit")
		end
	end
	if s.panic == nil then
		-- A bullet near them, or the game's own fright.
		local w = st.walk
		local hit = C.misses and s.bullets ~= "off" and IO.bullets(w[1], w[2], w[3], C.miss_r)
		if hit and s.locked ~= nil and clock - s.locked < 2 then
			s.bullets = "off"   -- (it says yes before you could have fired: not to be trusted here)
			log("the game reports bullets at the walkway before any shot: misses are not watched for")
		elseif hit or IO.fleeing(h) then
			sms(string.format("响声惊动了人群。%s正在逃跑，抓紧时间！", job.who or "目标"), 9)
			panic(s, job, me, me, hit and "a shot landed near them" or "the mark took fright")
		end
	elseif clock - s.panic >= C.gone_after and s.void == nil then
		s.void = "委托失败。" .. (job.who or "目标") .. "趁乱逃脱了。"
		log("the mark got away")
	end
end

-- ---- 5. The contract, each fifth of a second -----------------------------------------------------
-- True while this file has the say (job.hud is the tracker's line and the objective); false once
-- the mark is the main script's to watch (it sees him die, and asks the nest's rules of the shot).
function S.tick(job, me, px, py, pz, clock, sms, lock_on)
	local st = stage_of(job.c)
	if st == nil then
		return false
	end
	local s = job.stage
	if s == nil then
		s = { t = clock }
		job.stage = s
	end
	local passed = clock - s.t
	s.t = clock
	local d_door, d_nest = flat(px, py, st.door[1], st.door[2]), flat(px, py, st.nest[1], st.nest[2])
	local in_nest = d_nest <= C.nest_r and pz >= st.nest[3] - C.nest_low and not IO.driving(me)
	local there = in_nest or d_door <= C.arrive or d_nest <= C.arrive
	if (there or s.scene ~= nil) and s.void == nil then
		scene(s, job, st, clock, passed)
	end
	if job.target ~= nil then
		-- He is the main script's: its own walk-about for a mark is kept off him.
		job.rt_at, job.moved_at = clock + 600, nil
		local _, _, z = IO.pos(job.target)
		job.tz = z or job.tz
		watch(s, job, st, me, clock, sms)
		return false
	end
	if not there then
		job.hud = string.format("前往%s（%d 米）", st.name, math.floor(d_door))
		return true
	end
	if not in_nest then
		if not s.told then
			s.told = true
			sms(string.format("进入%s，乘电梯前往屋顶的直升机停机坪。", st.name), 10)
			log(string.format("at the building (%d m from the door)", math.floor(d_door)))
		end
		job.hud = string.format("前往屋顶，还需上升 %d 米", math.max(0, math.floor(st.nest[3] - pz)))
		return true
	end
	if s.nest == nil then
		s.nest, job.set = clock, clock
		log(string.format("in the nest, %d m from its middle", math.floor(d_nest)))
		sms(string.format("位置合适。看向%s侧下方音乐厅旁的步道，等待标记。", st.way), 9)
	end
	job.hud = "已到达狙击点，等待" .. (job.who or "目标")
	local h = s.mark ~= nil and s.mark.st == "have" and s.mark.h or nil
	if h == nil or s.scene ~= "on" or clock - s.nest < 3 then
		return true
	end
	-- He is there: the main script takes him (it watches for his death) and puts its marker over him,
	-- which it keeps on him as he walks. (job.mute: its own "is marked" text is not sent; this one is.)
	job.mute = true
	lock_on(h)
	s.locked = clock
	job.rt_at, job.moved_at = clock + 600, nil
	if s.rt ~= nil then
		ROUTINE.again(s.rt)   -- (the main script has just sent him for a walk of its own)
	else
		IO.stand(h)
	end
	log("the mark is the main script's now, marked" .. (job.blip_mark and "" or " (the game made no marker)"))
	sms(string.format("已标记步道人群中的%s。留意穿西装、经常停下来的人。",
		job.who or "他"), 12)
	return false
end

-- Words to end the contract with, or nil (asked by lib\contractor_yacht.luau's tick, every kind's).
function S.void(job)
	return job.stage ~= nil and job.stage.void or nil
end

return S
