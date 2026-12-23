-- Parked menu based on The Contractor by ZazaTsar. GPL-3.0-only with additional terms.
-- Retain its controller and keyboard mappings; the game help box displays rows.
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
local function own(read)
    local key_down=read or key_down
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

-- AssassinSystem: the stock hand-held surface isn't visible in a vehicle.
-- Use a native tip as the display, and only poll the Contractor controls
-- after the game's notice service accepted the current page.
function M.parked(show,cancel,read)
    local keys=own(read)
    local page,id,last,rows
    local menu={}
    function menu.close()
        keys.close()
        if id then pcall(cancel,id) end
        id,last,rows,page=nil,nil,nil,nil
    end
    local function paint()
        if id then pcall(cancel,id);id=nil end
        local lines={"无名 · "..page}
        last=keys.highlighted()
        for i,row in ipairs(rows) do
            table.insert(lines,(i==last and "＞ " or "    ")..row)
        end
        table.insert(lines,"上下选择  回车确认  退格退出")
        local body=table.concat(lines,"\n")
        if #body>250 then menu.close();return false end
        local ok,ticket=pcall(show,"tip","",body,18)
        if not ok or type(ticket)~="number" or ticket<0 then
            menu.close()
            return false
        end
        id=ticket
        return true
    end
    function menu.open(items,opts)
        menu.close()
        rows,page=items,opts.heading
        if not keys.open(items,opts) or not paint() then return false,"parked tip unavailable" end
        return true
    end
    function menu.update()
        if not id then return end
        local event,row=keys.update()
        if not event and last~=keys.highlighted() and not paint() then return "closed" end
        return event,row
    end
    function menu.is_open() return id~=nil and keys.is_open() end
    menu.highlighted=keys.highlighted
    return menu
end

return M
