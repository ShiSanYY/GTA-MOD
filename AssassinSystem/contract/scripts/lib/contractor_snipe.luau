-- The Contractor's long shots (scripts\contractor.luau, files of kind "snipe" in
-- contractor_files.luau). You go to the marked area, get up high within reach of it (a rooftop,
-- a balcony, a parking deck), and only then is the mark picked: someone walking the street
-- below, or, for a file with car = true, someone coming past in a convertible or another
-- expensive car. The kill counts only from up there and from a distance.
-- With spawning on (contractor.luau's CONFIG.spawn), the mark is made for the contract down on
-- the street instead, in their car on a car file; the crowd is the fallback.
-- After editing, save contractor.luau too so it reloads with this file.
local C = {
	zone = 220,      -- metres from the marker within which a nest counts
	up = 7,          -- metres above the marked street a nest is, at least
	near = 35,       -- the mark is picked at least this far from you,
	far = 180,       -- at most this far,
	gone = 250,      -- and let go beyond this: another one is picked
	close = 30,      -- a kill from nearer than this is no shot from the nest
	long = 100,      -- a kill from at least this far pays more:
	long_pay = 0.2,  -- this share on top
	nice_wait = 12,  -- car files: seconds only a convertible or an expensive car will do,
	any_wait = 25,   -- and seconds before whoever is down there will do
}

local N = vise.native.call
local STAGE = require("contractor_stage")   -- a long shot at a place chosen by hand (a file with stage = ...)
local TAG = "contractor: nest: "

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
local function pos(e)
	local ok, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", e, true)
	if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
		return x, y, z
	end
	return nil
end
local function car_of(ped)
	if not ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", ped, false) then
		return nil
	end
	local ok, v = pcall(N, "PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
	return (ok and valid(v)) and v or nil
end
-- A living person who is not you, your partner or somebody's mission.
local function person(h, me, partner)
	if not valid(h) or h == me or h == partner then
		return false
	end
	if not ask("ENTITY::DOES_ENTITY_EXIST", "h->b", h) or ask("ENTITY::IS_ENTITY_DEAD", "h->b", h) then
		return false
	end
	if not ask("ENTITY::IS_ENTITY_A_PED", "h->b", h) or not ask("PED::IS_PED_HUMAN", "h->b", h) then
		return false
	end
	return not ask("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", h)
end

-- The people below: the game is asked for the person nearest to points on four rings around
-- you, at street height (the call main's own finder uses).
local function pick(job, me, px, py, pz, waited)
	local ok0, partner = pcall(N, "PLAYER::_GET_PARTNER_PED", "->h")
	partner = ok0 and partner or nil
	local seen, walk, nice, cars, answers = {}, {}, {}, {}, 0
	local function consider(h)
		if seen[h] then
			return
		end
		seen[h] = true
		answers += 1
		local x, y, z = nil, nil, nil
		if person(h, me, partner) then
			x, y, z = pos(h)
		end
		local d = x and math.sqrt((x - px) ^ 2 + (y - py) ^ 2) or 0
		if x == nil or d < C.near or d > C.far or pz - z < C.up - 1 then
			return
		end
		local v = car_of(h)
		if v == nil then
			table.insert(walk, { h })
		elseif ask("VEHICLE::IS_VEHICLE_A_CONVERTIBLE", "h,b->b", v, false) then
			table.insert(nice, { h, v, "a convertible" })
		elseif ask("VEHICLE::_IS_VEHICLE_OF_HIGH_CLASS", "h->b", v) then
			table.insert(nice, { h, v, "an expensive car" })
		else
			table.insert(cars, { h, v, "a car" })
		end
	end
	for ring = 1, 4 do
		for i = 0, 5 do
			local a = i * math.pi / 3 + job.spin + ring * 0.5
			local r = 20 + ring * 35
			local x, y = px + math.sin(a) * r, py + math.cos(a) * r
			local out = buffer.create(16)
			local ok, found = pcall(N, "PED::GET_CLOSEST_PED", "v3,f32,b,b,buf,b,b,b,b->b", x, y, job.z + 1.0, 30.0,
				true, true, out, false, true, true, true)
			if ok and yes(found) then
				consider(buffer.tostring(out))
			end
			-- Cars are not searched for: the game's "random vehicle in sphere" call faulted
			-- inside the game from a nest (2026-12-11 03:07) and the game went down. Someone in
			-- a car is only found when the people search itself answers with them.
		end
	end
	local why = string.format("%d people answered: %d on foot, %d in a convertible or an expensive car, %d in other cars",
		answers, #walk, #nice, #cars)
	if job.notes.nest ~= why then
		job.notes.nest = why
		vise.log(TAG .. why)
	end
	local from = nil
	if job.c.car then
		from = #nice > 0 and nice or (waited > C.nice_wait and #cars > 0 and cars)
			or (waited > C.any_wait and #walk > 0 and walk) or nil
	else
		from = #walk > 0 and walk or (waited > C.any_wait and (#nice > 0 and nice or (#cars > 0 and cars))) or nil
	end
	return from and from[math.random(#from)] or nil
end

return function(lock_on, sms, tell)
	local M = {}

	-- Each fifth of a second while a long shot runs. True while this file has the say (nobody
	-- is marked yet): job.hud is then the line for the tracker. False once the mark is up.
	function M.nest(job, me, px, py, pz, clock)
		if job.c.stage then
			return STAGE.tick(job, me, px, py, pz, clock, sms, lock_on)
		end
		if job.target ~= nil then
			local x, y, z = pos(job.target)
			if x == nil then
				return false     -- gone: the main script's own watch deals with that
			end
			job.tz = z
			local d = math.sqrt((x - px) ^ 2 + (y - py) ^ 2)
			if d <= C.gone or ask("ENTITY::IS_ENTITY_DEAD", "h->b", job.target) then
				return false
			end
			-- Out of reach: let go, and somebody else is picked.
			if type(job.blip_mark) == "number" and job.blip_mark ~= 0 then
				local b = buffer.create(4)
				buffer.writei32(b, 0, job.blip_mark)
				pcall(N, "MAP::REMOVE_BLIP", "buf->", b)
			end
			pcall(N, "ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED", "buf->", buffer.fromstring(job.target))
			job.target, job.blip_mark, job.ride = nil, nil, nil
			job.look_at = clock + 4
			vise.log(TAG .. "the mark is " .. math.floor(d) .. " m away: let go")
			sms(job.who .. "离开了射程。留在狙击点，等待目标返回。", 8)
		end

		local d = math.sqrt((job.x - px) ^ 2 + (job.y - py) ^ 2)
		if d > C.zone then
			job.hud = string.format("前往标记区域（%d 米）", math.floor(d))
			return true
		end
		local up = pz - job.z
		if up < C.up or car_of(me) ~= nil then
			if not job.told then
				job.told = true
				sms(string.format("到达区域。步行登上高出街面至少 %d 米的位置，等%s出现后从至少 30 米外狙击。", C.up, job.who), 12)
			end
			job.hud = string.format("下车并登上高处（当前高出街面 %d 米，至少需要 %d 米）", math.max(0, math.floor(up)), C.up)
			return true
		end
		if job.set == nil then
			job.set, job.look_at = clock, clock + 3
			vise.log(string.format("%sin position, %d m above the street, %d m from the marker", TAG, math.floor(up), math.floor(d)))
			sms(job.c.car and "狙击位置合适。留在原地，等待标记车辆或步行目标。"
				or "位置合适，保持不动。我会标记下方的步行目标。", 9)
		end
		job.hud = "已到达狙击点，等待" .. job.who
		if clock < (job.look_at or 0) then
			return true
		end
		job.look_at = clock + 1
		-- The main script's own mark, made down on the street (job.nest_pick: false while it is
		-- being made); otherwise somebody from the crowd.
		local got = nil
		if job.nest_pick ~= nil then
			got = job.nest_pick(px, py, pz)
			if got == false then
				return true
			elseif got ~= nil then
				local x, y = pos(got[1])
				if x == nil or math.sqrt((x - px) ^ 2 + (y - py) ^ 2) > C.gone - 10 then
					got = nil
				end
			end
		end
		got = got or pick(job, me, px, py, pz, clock - job.set)
		if got ~= nil then
			local h, v, what = got[1], got[2], got[3]
			local _, _, z = pos(h)
			job.tz, job.ride = z, v

			vise.log(TAG .. "the mark is " .. (what and ("in " .. what) or "on foot"))
			lock_on(h)
			if what ~= nil then
				tell(job.who .. "在车内。", 6)
			end
		end
		return true
	end

	-- The mark is dead: nil when it was a shot from the nest (or, on a drive-by, from a car;
	-- any other kind of file: nil), else what was wrong with it.
	function M.shot(job, px, py, pz)
		if job.c.kind == "driveby" then
			local ok, me = pcall(N, "PLAYER::PLAYER_PED_ID", "->h")
			if ok and valid(me) and not ask("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false) then
				vise.log(TAG .. "drive-by: the mark went down with you on foot")
				return "委托要求在车内完成击杀。"
			end
			return nil
		elseif job.c.kind ~= "snipe" then
			return nil
		end
		local d = job.tx and math.sqrt((job.tx - px) ^ 2 + (job.ty - py) ^ 2) or 0
		local up = pz - (job.tz or job.z)
		vise.log(string.format("%sthe mark went down %d m away, %d m below you", TAG, math.floor(d), math.floor(up)))
		if d < C.close or up < C.up - 2.5 then
			return "未达到狙击要求。请在高处从至少 30 米外击杀。"
		end
		-- AssassinSystem uses the price on the accepted offer for every valid shot.
		return nil
	end

	return M
end
