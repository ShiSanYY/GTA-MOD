-- Contractor: what the agency puts in your hands when you take a contract (VISE Luau library for
-- contractor.luau; called from lib\contractor_yacht.luau, five times a second while a contract runs).
--
--   * AT SEA: a boat at the nearest water's edge to you, marked on the map: a Seashark for a
--     yacht party (quiet, quick), a Speeder 700 GT for a chase (it has to keep up).
--   * QUIET (unseen) files with a bodyguard detail: an inside man on the detail waits away from
--     the mark with a spare uniform (marked on the map). Walk up to him: the disguise prompt shows (as
--     over a body; contractor_cover.luau does the change, women's for Lucia, men's for Jason: he is
--     of your sex). In it, the detail takes you for one of them, all but their lead. He then gives
--     you the intel: where each bodyguard is (marked on the map until the job is over).
--
-- Needs spawning (contractor.luau's CONFIG.spawn). Edit C and save contractor.luau to reload.
local C = {
	boat = true,          -- a boat for AT SEA work
	boat_step = 25,       -- the water is looked for in rings this far apart round you,
	boat_far = 350,       -- out to this far (farther: looked for again as you move)
	deep = -2.0,          -- water at least this deep there (the sea bed's height),
	open = 8,             -- and this far all round it too (not a jetty, a beach, a slipway)
	party_ride = { "0x5C11A6E01395A464", "0x56A1339AB42CC155", "0x1894B0C683E7E218" },   -- Seashark Sedna, Azure; Squalo
	chase_ride = { "0xEED924E131E0F119", "0x1894B0C683E7E218", "0xA01897A6CC17886A" },   -- Speeder 700 GT, Squalo, Toros
	insider = true,       -- the inside man with a uniform on quiet files
	insider_out = 150,    -- metres from the area he waits (on your side of it)
	spawn_at = 250,       -- he is put there once you are this close to his spot
	intel = true,         -- his intel: the bodyguards on the map
	barge_near = 260,     -- a party barge: the jetski is put out once you are this close to the barge
	sea = 0.0,
}

local N = vise.native.call
local CREW = require("contractor_crew")
local M = { C = C }

local BLUE = vise.joaat("COLOR_BLUE")
local ORANGE = vise.joaat("COLOR_ORANGE")
local STYLE = vise.joaat("blip_style_objective")
local K = { job = nil }

local function log(text)
	vise.log("contractor: kit: " .. text)
end
local function blip(x, y, z, colour)
	local ok, id = pcall(N, "MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", STYLE, x, y, z)
	if ok and type(id) == "number" and id ~= 0 then
		pcall(N, "MAP::_BLIP_OVERRIDE_COLOUR", "i32,b,u32->b", id, true, colour)
		return id
	end
	return nil
end
local function blip_off(id)
	if type(id) == "number" and id ~= 0 then
		local b = buffer.create(4)
		buffer.writei32(b, 0, id)
		pcall(N, "MAP::REMOVE_BLIP", "buf->", b)
	end
end
local zb = buffer.create(4)
local function seabed(x, y)
	buffer.writef32(zb, 0, -1000)
	local ok, hit = pcall(N, "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "v3,buf,u64->b", x, y, 60, zb, "0x0000000000000000")
	if ok and CREW.yes(hit) then
		return buffer.readf32(zb, 0)
	end
	return nil
end
local function way(dx, dy)
	local names = { "北", "东北", "东", "东南", "南", "西南", "西", "西北" }
	local a = math.deg(math.atan2(dx, dy)) % 360
	return names[math.floor((a + 22.5) / 45) % 8 + 1]
end

-- ---- The boat ----------------------------------------------------------------------------------
-- The nearest open water to you: one ring round you a tick (b.ring), the bearing towards the job
-- first. Returns x, y, heading when found; nil, true once every ring is done without water.
local function water(b, px, py, tx, ty)
	local toward = math.atan2(tx - px, ty - py)
	if b.k == nil then
		b.ring, b.k = (b.ring or 0) + 1, 0
	end
	local r = b.ring * C.boat_step
	if r > C.boat_far then
		b.ring, b.k = 0, nil
		return nil, true
	end
	-- At most 16 points of a ring a tick (each takes up to five readings of the sea bed).
	local n = math.max(8, math.floor(2 * math.pi * r / 30))
	local last = math.min(n - 1, b.k + 15)
	for k = b.k, last do
		local turn = (k % 2 == 0 and 1 or -1) * math.ceil(k / 2) * 2 * math.pi / n
		local a = toward + turn
		local x, y = px + math.sin(a) * r, py + math.cos(a) * r
		local z = seabed(x, y)
		if z ~= nil and z <= C.deep then
			local fine = true
			for q = 0, 3 do
				local qa = q * math.pi / 2
				local z2 = seabed(x + math.sin(qa) * C.open, y + math.cos(qa) * C.open)
				if z2 == nil or z2 > C.deep / 2 then
					fine = false
					break
				end
			end
			if fine then
				b.ring, b.k = 0, nil
				-- Its bow towards the area (the game's heading turns the other way from a bearing).
				return x, y, math.deg(math.atan2(-(tx - x), ty - y)) % 360
			end
		end
	end
	b.k = last < n - 1 and last + 1 or nil
	return nil
end

local function boat_tick(job, player, clock, sms, px, py)
	local b = K.boat
	if b.e == nil then
		if clock < (b.look_at or 0) then
			return
		end
		-- A party barge (a file with barge = true): the jetski waits at the water near the barge, so it is
		-- only looked for once you are close to where the barge is.
		if job.c.barge and (job.x == nil or (job.x - px) ^ 2 + (job.y - py) ^ 2 > C.barge_near ^ 2) then
			return
		end
		local x, y, hd = water(b, px, py, job.x, job.y)
		if x == nil then
			if hd ~= true then
				return   -- the next ring next tick
			end
			b.look_at = clock + 5
			if not b.told then
				b.told = true
				log("no open water within " .. C.boat_far .. " m of you yet: looked for again as you move")
			end
			return
		end
		b.list = job.c.chase and C.chase_ride or C.party_ride
		b.try, b.x, b.y, b.hd = 1, x, y, hd
		b.e = K.sq:add("car", "ride", b.list[1], x, y, C.sea + 0.5, hd)
		job.ride = b.e   -- (the party barge clears its water of boats: not this one)
		log(string.format("a boat for you %.0f m %s", math.sqrt((x - px) ^ 2 + (y - py) ^ 2), way(x - px, y - py)))
		return
	end
	if b.e.st == "failed" then
		b.try += 1
		local m = b.list[b.try]
		if m == nil then
			b.done = true
			log("no boat came")
			return
		end
		b.e = K.sq:add("car", "ride", m, b.x, b.y, C.sea + 0.5, b.hd)
		job.ride = b.e
	elseif b.e.st == "have" and not b.said and not b.boarded then
		b.said = true   -- (once, even if the game made no marker)
		local x, y, z = CREW.pos(b.e.h)
		b.blip = blip(x or b.x, y or b.y, z or 1, BLUE)
		local d = math.sqrt((b.x - px) ^ 2 + (b.y - py) ^ 2)
		sms(string.format("船已在地图上标记，距离 %d 米，方向%s。%s", math.floor(d), way(b.x - px, b.y - py),
			job.c.chase and "这是最快的船了，别跟丢。" or "接近派对时放慢速度。"), 9)
	elseif b.blip ~= nil and b.e.h then
		local x, y = CREW.pos(b.e.h)
		local ok, inside = pcall(N, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", player, false)
		if x and ok and CREW.yes(inside) and (x - px) ^ 2 + (y - py) ^ 2 < 25 then
			blip_off(b.blip)
			b.blip, b.boarded = nil, true
		end
	end
end

-- ---- The inside man ---------------------------------------------------------------------------
local function insider_tick(job, player, clock, sms, px, py, pz)
	local s = K.ins
	if s.x == nil then
		-- On your side of the area, insider_out from it, on a walkable point. The marker and the
		-- text come at once; he is put there once you are within spawn_at of the spot.
		local ok, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
		s.list = ((ok and not CREW.yes(male)) and CREW.WOMEN or CREW.GUARDS)[job.c.detail]
		if s.list == nil then
			s.done = true
			return
		end
		local dx, dy = px - job.x, py - job.y
		local d = math.max(1, math.sqrt(dx * dx + dy * dy))
		local out = math.min(C.insider_out, math.max(40, d - 20))
		local a = math.atan2(dx, dy)
		s.x, s.y, s.z = CREW.ground(job.x + math.sin(a) * out, job.y + math.cos(a) * out, job.z or pz, 25)
		s.blip = blip(s.x, s.y, s.z + 1, BLUE)
		log(string.format("the inside man waits %.0f m from the area", out))
		sms(string.format("内应准备了一套制服，距离 %d 米，方向%s。位置已标记，小心保镖队长。",
			math.floor(math.sqrt((s.x - px) ^ 2 + (s.y - py) ^ 2)), way(s.x - px, s.y - py)), 10)
		return
	end
	if s.e == nil then
		if (s.x - px) ^ 2 + (s.y - py) ^ 2 < C.spawn_at ^ 2 then
			s.e = K.sq:add("ped", "insider", CREW.pick(s.list), s.x, s.y, s.z + 0.5, 0, function(h)
				CREW.hold(h)
				CREW.stand(h, 1800000)
				pcall(vise.events.emit, "contractor_stash", { CREW.hex(h) })
			end)
		end
	elseif s.e.st == "failed" then
		s.done = true
		blip_off(s.blip)
		s.blip = nil
		sms("内应没有赶到，接下来看你的了。", 7)
	end
end

-- The uniform is on (the disguise script says so): the inside man leaves, the intel comes.
pcall(vise.events.on, "contractor_disguise", function(role)
	local s = K.ins
	if role ~= "guard" or s == nil or s.e == nil or s.e.h == nil or s.met then
		return
	end
	s.met = true
	blip_off(s.blip)
	s.blip = nil
	pcall(vise.events.emit, "contractor_stash", {})
	pcall(N, "PED::SET_PED_KEEP_TASK", "h,b->", s.e.h, false)
	CREW.wander(s.e.h)
	if C.intel then
		K.intel = {}
		K.tell_intel = true
	end
end)

-- The intel: a marker on each bodyguard while they live.
local function intel_tick(job, sms)
	local guards = job.squad ~= nil and job.squad:all("guard") or {}
	if K.tell_intel then
		K.tell_intel = false
		sms("内应已标记保镖，注意避开队长。",9)
	end
	for _, h in guards do
		local mk = K.intel[h]
		local x, y, z = CREW.pos(h)
		if CREW.dead(h) or x == nil then
			if mk then
				blip_off(mk)
				K.intel[h] = false
			end
		elseif mk == nil then
			K.intel[h] = blip(x, y, z + 1, ORANGE)
			if K.intel[h] then
				pcall(N, "HUD::SET_BLIP_SCALE", "i32,f32->b", K.intel[h], 0.7)
			end
		elseif mk then
			pcall(N, "MAP::SET_BLIP_COORDS", "i32,v3->", mk, x, y, z + 1)
		end
	end
end

-- ---- The contract's life ------------------------------------------------------------------------
function M.stop()
	if K.job == nil then
		return
	end
	if K.boat then
		blip_off(K.boat.blip)
	end
	if K.ins then
		blip_off(K.ins.blip)
		if K.ins.e and K.ins.e.h and not K.ins.met then
			CREW.wander(K.ins.e.h)
		end
	end
	for _, mk in K.intel or {} do
		blip_off(mk)
	end
	pcall(vise.events.emit, "contractor_stash", {})
	if K.sq then
		local ok, x, y = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", K.player or "", true)
		K.sq:clear(ok and x or 0, ok and y or 0)
	end
	K = { job = nil }
end

function M.tick(job, player, clock, sms)
	if job ~= K.job then
		M.stop()
		if job == nil then
			return
		end
		K.job, K.sq = job, CREW.squad(true)
		local c = job.c
		if C.boat and c.kind == "yacht" then
			K.boat = {}
		end
		if C.insider and c.kind == "quiet" and c.detail ~= nil and (c.guards or 0) > 0 then
			K.ins = {}
		end
	end
	if job == nil or not CREW.available() then
		return
	end
	K.player = player
	local px, py, pz = CREW.pos(player)
	if px == nil or job.x == nil then
		return
	end
	K.sq:tick(clock, player)
	if K.boat and not K.boat.done then
		boat_tick(job, player, clock, sms, px, py)
	end
	if K.ins and not K.ins.done and not K.ins.met then
		insider_tick(job, player, clock, sms, px, py, pz)
	end
	if K.intel then
		intel_tick(job, sms)
	end
end

return M
