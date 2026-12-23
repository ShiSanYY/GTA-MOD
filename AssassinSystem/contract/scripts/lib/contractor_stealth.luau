-- contractor_stealth.luau (The Contractor): who sees what. Used by contractor_crew.luau (the
-- bodyguards and guards) and contractor_watch.luau (the people who look at a disguise).
--
-- The game's own "can this ped see that one" knew you through walls and hedges once it had seen you,
-- so sight is worked out here instead:
--   * a view cone: a watcher sees well ahead, less to the sides, and nothing behind;
--   * a line of sight: the game's ray from the watcher's eyes to you, stopped by walls, cars and
--     anything solid;
--   * bushes: the same ray with the game's foliage added. Stopped by leaves only, you are hidden
--     unless the watcher is right on top of you or you run. A low hedge is under that ray (it
--     runs from their eyes to your chest), so leaves round you from the hips up count as well
--     (S.leaves, S.in_leaves): standing in a hedge hides you the same way;
--   * how you move: standing still or walking slowly you are seen from less far; running you are
--     seen from further, and heard from behind.
-- A body is seen the same way (S.sees_body): in a bush or behind a wall it is not found.
-- After editing, save contractor.luau and contractor_cover.luau too so they reload with this file.
local S = {}
local N = vise.native.call
function S.use(f)   -- (the offline tests put a world of their own here)
	N = f
end

S.C = {
	far = 30,          -- metres a watcher sees you from, straight ahead, when you walk
	slow = 0.75,       -- of that when you stand still or move slowly (under `slow_speed`),
	fast = 1.2,        -- and when you run (over `run_speed`)
	slow_speed = 1.6,  -- metres a second
	run_speed = 3.2,
	ahead = 62,        -- degrees either side of straight ahead seen in full,
	side = 105,        -- and up to here out of the corner of the eye,
	side_far = 0.4,    -- from this much of the distance
	touch = 1.0,       -- metres within which you are noticed whatever way they face, unless you move slowly
	hear_run = 7,      -- metres within which running is heard from behind
	bush_near = 2.5,   -- metres within which leaves no longer hide you (or a body),
	bush_run = 9,      -- or this far when you run through them
	body = 22,         -- metres a body is seen from
	body_touch = 1.5,  -- and within which one is found whatever way they face
	eye = 0.6,         -- metres above a person's middle their eyes are,
	chest = 0.25,      -- and the point on you they look for
	low = 0.15,        -- and on a body lying down
	prone = 0.5,       -- of the distance you are seen from when you lie prone (and the point looked for is the low one)
	solid = 19,        -- the game's ray: the map, vehicles and objects (1 + 2 + 16),
	foliage = 256,     -- and its foliage
	leaf_reach = 2.5,  -- metres round a spot leaves are looked for in,
	leaf_sides = 5,    -- of 8 directions that must have them (3 let a pot plant beside you count, 16 Dec),
	stand = { -0.2, 0.25 },   -- at these heights from a standing person's middle (hips, chest: a
	                          -- hedge had leaves on 8 sides at the waist and 3 at the chest, 16 Dec),
	lie = { 0.4, 0.1, -0.3, -0.7 },   -- and these from where the game says a body is (on the ground
	                          -- or still at standing height: a body in a hedge had none at 0.35, 16 Dec)
	leaf_keep = 0.4,   -- seconds an answer about the leaves round someone is kept
	keep = 0.15,       -- seconds one answer is kept (several parts of the mod ask the same thing)
}
local C = S.C

local ZERO = string.rep("\0", 16)
local rb_hit, rb_at, rb_n, rb_e = buffer.create(8), buffer.create(32), buffer.create(32), buffer.create(32)
-- The game's ray from one point to another: true when something of `mask` is in the way, false
-- when nothing is, nil if the test could not be made.
function S.ray(x1, y1, z1, x2, y2, z2, mask)
	local ok, id = pcall(N, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,u32,h,u32->i32",
		x1, y1, z1, x2, y2, z2, mask, ZERO, 0)
	if not ok or type(id) ~= "number" or id == 0 then
		return nil
	end
	buffer.writei32(rb_hit, 0, 0)
	local ok2, st = pcall(N, "SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", id, rb_hit, rb_at, rb_n, rb_e, false)
	if not ok2 or st ~= 2 then
		return nil
	end
	return buffer.readi32(rb_hit, 0) ~= 0
end

-- Leaves round a spot: on how many of 8 sides the game's ray out from it is stopped by foliage and
-- by nothing solid, at any of `heights` (metres from z). One height is not enough: a hedge reaches
-- the waist, a tree's leaves start above it.
function S.leaves(x, y, z, heights, reach)
	local n = 0
	reach = reach or C.leaf_reach
	for i = 0, 7 do
		local a = i * math.pi / 4
		local tx, ty = x + math.cos(a) * reach, y + math.sin(a) * reach
		for _, dz in ipairs(heights) do
			local h = z + dz
			if S.ray(x, y, h, tx, ty, h, C.solid + C.foliage) and S.ray(x, y, h, tx, ty, h, C.solid) == false then
				n += 1
				break
			end
		end
	end
	return n
end

local function pos(h)
	local ok, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
	if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
		return x, y, z
	end
	return nil
end
local function speed(h)
	local ok, v = pcall(N, "ENTITY::GET_ENTITY_SPEED", "h->f32", h)
	return ok and type(v) == "number" and v or 0
end
-- The way a person faces, as a unit vector on the ground (nil if the game does not say).
function S.facing(h, x, y, z)
	local ok, fx, fy = pcall(N, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", h, 0.0, 1.0, 0.0)
	if not ok or type(fx) ~= "number" or type(fy) ~= "number" then
		return nil
	end
	fx, fy = fx - x, fy - y
	local l = math.sqrt(fx * fx + fy * fy)
	if l < 0.01 then
		return nil
	end
	return fx / l, fy / l
end
-- Degrees between the way `w` faces and the direction to a point (0: straight ahead, 180: behind).
function S.angle(w, wx, wy, wz, tx, ty)
	local fx, fy = S.facing(w, wx, wy, wz)
	local dx, dy = tx - wx, ty - wy
	local l = math.sqrt(dx * dx + dy * dy)
	if fx == nil or l < 0.01 then
		return 0
	end
	return math.deg(math.acos(math.clamp((fx * dx + fy * dy) / l, -1, 1)))
end

-- What has been counted since the mod loaded (S.stats() for the log: do walls and leaves stop the ray?).
local count = { asked = 0, seen = 0, wall = 0, leaves = 0, hedge = 0, behind = 0, no_ray = 0 }
function S.stats()
	return string.format("sight: %d asked, %d seen, %d behind or too far, %d stopped by something solid, %d hidden by leaves (%d of them by a hedge round you), %d rays failed",
		count.asked, count.seen, count.behind, count.wall, count.leaves, count.hedge, count.no_ray)
end

local clock = 0
local kept, leafy, lies = {}, {}, {}
function S.tick(dt)
	clock += dt
	S.now = clock
	if clock > (S.swept or 0) + 5 then
		S.swept = clock
		table.clear(kept)
		table.clear(leafy)
		table.clear(lies)
	end
end
-- Whether `t`, standing at x, y, z, has leaves round them (asked once for all who look at them).
function S.in_leaves(t, x, y, z)
	local e = leafy[t]
	if e == nil or clock - e[1] >= C.leaf_keep then
		e = { clock, S.leaves(x, y, z, C.stand) >= C.leaf_sides }
		leafy[t] = e
	end
	return e[2]
end

-- Loud music (a party barge's: lib\contractor_barge.luau sets S.muffle = { x, y, r, t } and keeps
-- t ahead of S.now while it plays): a watcher within r of it does not hear running steps.
function S.muffled(x, y)
	local m = S.muffle
	return m ~= nil and (S.now or 0) < m.t and (x - m.x) ^ 2 + (y - m.y) ^ 2 <= m.r ^ 2
end
-- Whether `t` lies prone (the game's stance count: 0 standing, 1 crouching, 2 prone).
local function lying(t)
	local m = lies[t]
	if m ~= nil and clock < m.t then
		return m.v
	end
	local ok, r = pcall(N, "PED::_GET_PED_MODE", "h->i32", t)
	local v = ok and r == 2
	lies[t] = { t = clock + C.keep, v = v }
	return v
end
-- Whether watcher `w` sees `t`. `body`: `t` is someone lying down (still, low). Returns whether,
-- and why not ("far", "behind", "wall", "leaves") or how ("seen", "heard", "touch").
local function look(w, t, body)
	local wx, wy, wz = pos(w)
	local tx, ty, tz = pos(t)
	if wx == nil or tx == nil then
		return false, "far"
	end
	local d = math.sqrt((tx - wx) ^ 2 + (ty - wy) ^ 2 + (tz - wz) ^ 2)
	local v = body and 0 or speed(t)
	local running, slow = v > C.run_speed, v < C.slow_speed
	local prone = not body and lying(t)
	local far = body and C.body or C.far * (running and C.fast or (slow and C.slow or 1)) * (prone and C.prone or 1)
	if d > math.max(far, C.hear_run) then
		return false, "far"
	end
	local a = S.angle(w, wx, wy, wz, tx, ty)
	local how = "seen"
	if a > C.side then
		-- Behind them: heard when you run, felt when you brush past; a quiet step is not noticed.
		if body then
			if d > C.body_touch then
				return false, "behind"
			end
		elseif running and d <= C.hear_run and not S.muffled(wx, wy) then
			how = "heard"
		elseif not slow and d <= C.touch then
			how = "touch"
		else
			return false, "behind"
		end
	elseif d > (a > C.ahead and far * C.side_far or far) then
		return false, "far"
	end
	if how == "heard" or how == "touch" then
		return true, how
	end
	local ez, lz = wz + C.eye, tz + ((body or prone) and C.low or C.chest)
	local wall = S.ray(wx, wy, ez, tx, ty, lz, C.solid)
	if wall == nil then
		-- No ray: the game's own answer, as before.
		count.no_ray += 1
		local ok, r = pcall(N, "PED::_CAN_PED_SEE_TARGET_ENTITY", "h,h->b", w, t)
		return ok and (r == true or r == 1), "seen"
	end
	if wall then
		return false, "wall"
	end
	local near = (not body and running) and C.bush_run or C.bush_near
	if d > near and S.ray(wx, wy, ez, tx, ty, lz, C.solid + C.foliage) then
		return false, "leaves"
	end
	if not body and d > near and S.in_leaves(t, tx, ty, tz) then
		count.hedge += 1
		return false, "leaves"
	end
	return true, how
end

local function answer(w, t, body)
	local k = w .. t
	local e = kept[k]
	if e ~= nil and clock - e[1] < C.keep then
		return e[2], e[3]
	end
	local yes, why = look(w, t, body)
	kept[k] = { clock, yes, why }
	count.asked += 1
	if yes then
		count.seen += 1
	elseif why == "wall" then
		count.wall += 1
	elseif why == "leaves" then
		count.leaves += 1
	else
		count.behind += 1
	end
	return yes, why
end

function S.sees(w, t)
	return answer(w, t, false)
end
function S.sees_body(w, b)
	return answer(w, b, true)
end

-- Whether `me` stands behind `t`, within `reach` metres and unseen by them: the place for a takedown.
function S.behind(me, t, reach)
	local mx, my, mz = pos(me)
	local tx, ty, tz = pos(t)
	if mx == nil or tx == nil then
		return false
	end
	local d = math.sqrt((tx - mx) ^ 2 + (ty - my) ^ 2 + (tz - mz) ^ 2)
	return d <= reach and S.angle(t, tx, ty, tz, mx, my) > 100, d
end

return S
