-- lib\contractor_routine.luau (The Contractor): people who keep a routine. A routine is a list of
-- stops (a place and how long to stay there); the person walks from one to the next, on a round or
-- there and back, for as long as all is calm. Used by lib\contractor_mansion.luau for the boss's
-- day and the guards' beats: a routine you can watch, learn and plan round.
--
-- Nothing here decides what calm is: the caller says each time (R.step's `go`). Held, the routine
-- only waits: it gives the person nothing to do (whoever holds it may have: a guard called to a
-- whistle, a house gone loud), and the clock of a stay stops. Let go again, a walk that was cut
-- short is taken up where it was.
local R = {}
local CREW = require("contractor_crew")

R.C = {
	near = 1.9,        -- metres from a stop that count as there
	high = 2.5,        -- and this much up or down at most (another floor is not there)
	check = 0.5,       -- seconds between looks at where they are
	stuck = 8,         -- seconds without getting nearer before they are sent again
	leg_most = 75,     -- seconds a walk may take before the stop is given up and the next one tried
	walk_r = 1.2,      -- metres round a stop the game is asked to bring them to
}
local C = R.C

-- What it does to the world (the offline tests put their own here).
R.io = {
	pos = function(h)
		return CREW.pos(h)
	end,
	alive = function(h)
		return CREW.exists(h) and not CREW.dead(h)
	end,
	walk = function(h, x, y, z)
		CREW.stroll(h, x, y, z, C.walk_r)
	end,
	stand = function(h)
		CREW.stand(h, 600000)
	end,
}

-- A routine for `h`. stops: { { x, y, z, stay = seconds, name = "..." }, ... }, the first one being
-- where they are now. o.loop: "round" (after the last stop the first again) or "back" (there and
-- back the same way); o.first: of the first stay, how much is left (0 to 1).
function R.new(h, stops, o)
	o = o or {}
	return { h = h, stops = stops, k = 1, dir = 1, loop = o.loop or "round", state = "stay",
		left = (stops[1].stay or 10) * (o.first or 1), t = 0, held = false, name = o.name or "someone" }
end

local function next_stop(r)
	local n = #r.stops
	if n < 2 then
		return r.k
	end
	if r.loop == "back" then
		if r.k + r.dir > n or r.k + r.dir < 1 then
			r.dir = -r.dir
		end
		return r.k + r.dir
	end
	return r.k % n + 1
end
local function set_off(r)
	local p = r.stops[r.k]
	r.state, r.leg, r.best, r.since = "go", 0, math.huge, 0
	R.io.walk(r.h, p[1], p[2], p[3])
end

-- Where they are in it: the stop they are at or walking to, and whether they are there.
function R.at(r)
	return r.stops[r.k], r.state == "stay"
end

-- What they should be doing now is asked of them again (something else gave them other things to do).
function R.again(r)
	if r.state == "stay" then
		R.io.stand(r.h)
	elseif r.state == "go" then
		set_off(r)
	end
end

-- Every tick. go: false holds the routine. Returns what happened, if anything, and the
-- stop it is about: "to" (set off for it), "at" (arrived), "skip" (could not get there; the next
-- one is tried), "over" (dead or gone: the routine is done).
function R.step(r, dt, go)
	if r.state == "over" then
		return nil
	end
	r.t += dt
	if r.t < C.check then
		return nil
	end
	local passed = r.t
	r.t = 0
	if not R.io.alive(r.h) then
		r.state = "over"
		return "over", r.stops[r.k]
	end
	if not go then
		r.held = true
		return nil
	end
	if r.held then
		r.held = false
		if r.state == "go" then
			set_off(r)
		end
		return nil
	end
	if r.state == "stay" then
		r.left -= passed
		if r.left > 0 or #r.stops < 2 then
			return nil
		end
		r.k = next_stop(r)
		set_off(r)
		return "to", r.stops[r.k]
	end
	local p = r.stops[r.k]
	local x, y, z = R.io.pos(r.h)
	r.leg += passed
	if x ~= nil then
		local d = math.sqrt((x - p[1]) ^ 2 + (y - p[2]) ^ 2)
		if d <= C.near and math.abs((z or p[3]) - p[3]) <= C.high then
			r.state, r.left = "stay", p.stay or 10
			R.io.stand(r.h)
			return "at", p
		end
		if d < r.best - 0.4 then
			r.best, r.since = d, 0
		else
			r.since += passed
			if r.since >= C.stuck then
				r.since = 0
				R.io.walk(r.h, p[1], p[2], p[3])
			end
		end
	end
	if r.leg >= C.leg_most then
		r.k = next_stop(r)
		set_off(r)
		return "skip", p
	end
	return nil
end

return R
