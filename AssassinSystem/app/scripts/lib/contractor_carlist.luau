-- The Contractor app's list while you drive (for contractor.luau).
--
-- On foot the app's rows are the game's own list (lib\list_menu_helpers.luau), and the game takes
-- all gameplay input away while that list is open: fine on foot, but in a vehicle you could neither
-- accelerate nor steer. So in a vehicle the app keeps its own list instead: the rows are the ones
-- drawn on the phone's screen, the buttons are read here, and the helper plugin is
-- asked to hold the game's own controls, all but the driving (its key code 0xDB, as the Drug Dealer
-- menu asks it), so the d-pad, A and B move the app and nothing else, while the triggers and the
-- stick still drive.
--
-- wrap(game_list) gives one list with the game list's calls (open, close, update, is_open,
-- highlighted) and driving(yes): which of the two is used. A list open as you get in or out moves
-- to the other one with the same rows and the same row lit.
local M = {}

M.HOLD = 0xDB          -- asked each tick the list is open: the game's controls held, all but the driving
M.REPEAT_AFTER = 14    -- ticks a direction is held before it repeats,
M.REPEAT_EVERY = 4     -- and ticks between repeats
-- The buttons: the controller as the plugin answers it (Windows' gamepad key codes), then the keyboard.
M.KEYS = {
	up = { 0xCB, 0x26 },      -- d-pad up, the up arrow
	down = { 0xCC, 0x28 },    -- d-pad down, the down arrow
	yes = { 0xC3, 0x0D },     -- A / Cross, Enter
	no = { 0xC4, 0x08 },      -- B / Circle, Backspace
}

local function key_down(c)
	local ok, d = pcall(vise.input.is_key_down, c)
	return ok and d == true
end

-- ---- The mod's own list ----------------------------------------------------------------------
local function own()
	local L = {}
	local open, count, enabled, highlight = false, 0, {}, 0
	local was, since = {}, {}
	local function down(name)
		for _, c in M.KEYS[name] do
			if key_down(c) then
				return true
			end
		end
		return false
	end
	-- Pressed this tick (not held since before); `again`: it repeats while held.
	local function hit(name, again)
		local d = down(name)
		local h = d and not was[name]
		since[name] = d and (h and 0 or (since[name] or 0) + 1) or nil
		was[name] = d
		if d and not h and again and since[name] >= M.REPEAT_AFTER
			and (since[name] - M.REPEAT_AFTER) % M.REPEAT_EVERY == 0 then
			return true
		end
		return h
	end
	function L.open(rows, opts)
		if type(rows) ~= "table" or #rows == 0 then
			return false, "no rows"
		end
		count, enabled = #rows, {}
		for i, r in rows do
			enabled[i] = not (type(r) == "table" and r.enabled == false)
		end
		local first = type(opts) == "table" and tonumber(opts.highlight) or 1
		highlight = math.clamp(math.floor(first), 1, count) - 1
		open = true
		-- A button held as the list opens (the A that chose this page) is not a press on it.
		for name in M.KEYS do
			was[name], since[name] = down(name), nil
		end
		return true, nil
	end
	function L.close()
		open = false
	end
	function L.is_open()
		return open
	end
	function L.highlighted()
		return highlight + 1
	end
	function L.update()
		if not open or count <= 0 then
			return nil, nil
		end
		key_down(M.HOLD)
		if hit("up", true) then
			highlight = (highlight - 1) % count
		elseif hit("down", true) then
			highlight = (highlight + 1) % count
		end
		local row = highlight + 1
		if hit("yes") then
			if enabled[row] == false then
				return "blocked", row
			end
			open = false
			return "picked", row
		elseif hit("no") then
			open = false
			return "back", row
		end
		return nil, nil
	end
	return L
end

-- ---- The two as one --------------------------------------------------------------------------
function M.wrap(game_list)
	local W = {}
	local car = own()
	local now = game_list      -- the list in use
	local want = game_list     -- the one the next open, or the next tick, moves to
	local rows, opts = nil, nil
	function W.driving(yes)
		want = yes and car or game_list
	end
	function W.in_car()
		return now == car and car.is_open()
	end
	local function open_on(list, r, o)
		local other = list == car and game_list or car
		pcall(other.close)
		now = list
		if list == car then
			return car.open(r, o)
		end
		return game_list.open(r, o)
	end
	function W.open(r, o)
		rows, opts = r, o
		return open_on(want, r, o)
	end
	function W.close()
		pcall(car.close)
		return game_list.close()
	end
	function W.is_open()
		return now.is_open()
	end
	function W.highlighted()
		return now.highlighted()
	end
	function W.update()
		-- The game's list wants its update every tick, open or not.
		local event, row = game_list.update()
		if now == car then
			event, row = car.update()
		end
		if event == nil and want ~= now and now.is_open() and rows ~= nil then
			-- You got in or out with the list open: the same rows on the other list.
			local o = {}
			for k, v in (type(opts) == "table" and opts or {}) do
				o[k] = v
			end
			o.highlight = now.highlighted()
			if want == car then
				o.x, o.y, o.z = nil, nil, nil
			end
			local to = want
			local ok, opened, why = pcall(open_on, to, rows, o)
			if not (ok and opened == true) then
				vise.log("contractor: the list could not move to the " .. (to == car and "mod's own" or "game's")
					.. ": " .. tostring(ok and why or opened))
				W.close()
			end
		end
		return event, row
	end
	return W
end

return M
