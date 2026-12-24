-- The Contractor's keys and buttons (for contractor.luau and contractor_cover.luau): their names,
-- reading them, and the app's CONTROLS page, where they are set in the game and kept for the
-- next one. After editing, save contractor.luau and contractor_cover.luau too so they reload.
--
-- A binding is up to two Windows key codes held together, kept as hex codes: "C7", "D1+D2", or
-- "" for none. The controller is read through the helper plugin, which answers Windows' gamepad key
-- codes (0xC3 A to 0xD2 the right stick pressed in); the keyboard and mouse through Windows.
-- Only the keys named below are ever asked for: the helper takes some unused key codes as
-- requests of its own (0xBA, 0xDA and 0xDB hold the game's controls, for one), so a key the
-- list does not name cannot be set.
local M = {}

local NAMES = {
	[0x02] = "RIGHT MOUSE", [0x04] = "MIDDLE MOUSE", [0x05] = "MOUSE 4", [0x06] = "MOUSE 5",
	[0x09] = "TAB", [0x0D] = "ENTER", [0x10] = "SHIFT", [0x11] = "CTRL", [0x12] = "ALT", [0x14] = "CAPS LOCK",
	[0x20] = "SPACE", [0x21] = "PAGE UP", [0x22] = "PAGE DOWN", [0x23] = "END", [0x24] = "HOME",
	[0x25] = "LEFT", [0x26] = "UP", [0x27] = "RIGHT", [0x28] = "DOWN", [0x2D] = "INSERT", [0x2E] = "DELETE",
	[0x6A] = "NUM *", [0x6B] = "NUM +", [0x6D] = "NUM -", [0x6E] = "NUM .", [0x6F] = "NUM /",
	[0xBB] = "=", [0xBC] = ",", [0xBD] = "-", [0xBE] = ".", [0xBF] = "/", [0xC0] = "`", [0xDD] = "]", [0xDE] = "'",
	-- The controller, by the Xbox names (LS and RS: a stick pressed in, L3 and R3 on a PlayStation pad).
	[0xC3] = "A", [0xC4] = "B", [0xC5] = "X", [0xC6] = "Y", [0xC7] = "RB", [0xC8] = "LB", [0xC9] = "LT", [0xCA] = "RT",
	[0xCB] = "D-PAD UP", [0xCC] = "D-PAD DOWN", [0xCD] = "D-PAD LEFT", [0xCE] = "D-PAD RIGHT",
	[0xCF] = "MENU", [0xD0] = "VIEW", [0xD1] = "LS", [0xD2] = "RS",
}
for c = 0x30, 0x39 do
	NAMES[c] = string.char(c)
end
for c = 0x41, 0x5A do
	NAMES[c] = string.char(c)
end
for c = 0x60, 0x69 do
	NAMES[c] = "NUM " .. (c - 0x60)
end
for c = 0x70, 0x7B do
	NAMES[c] = "F" .. (c - 0x6F)
end
local BACKSPACE = 0x08     -- while a key is being set: none

local function is_pad(c)
	return c >= 0xC3 and c <= 0xD2
end
local PAD_SCAN, KEY_SCAN = {}, {}
for c = 1, 255 do
	if NAMES[c] ~= nil then
		table.insert(is_pad(c) and PAD_SCAN or KEY_SCAN, c)
	end
end

-- "D1+D2" -> { 0xD1, 0xD2 }; anything not a named key is dropped.
function M.parse(s)
	local list = {}
	if type(s) == "number" then
		s = string.format("%X", s)
	end
	if type(s) == "table" then
		for _, c in s do
			if type(c) == "number" and NAMES[c] ~= nil and #list < 2 then
				list[#list + 1] = c
			end
		end
		return list
	end
	for h in string.gmatch(type(s) == "string" and s or "", "%x+") do
		local c = tonumber(h, 16)
		if c ~= nil and NAMES[c] ~= nil and #list < 2 then
			list[#list + 1] = c
		end
	end
	return list
end
function M.str(list)
	local t = {}
	for i, c in list do
		t[i] = string.format("%02X", c)
	end
	return table.concat(t, "+")
end
-- { 0xD1, 0xD2 } -> "LS + RS"; nil for none.
function M.name(list)
	if type(list) ~= "table" or #list == 0 then
		return nil
	end
	local t = {}
	for i, c in list do
		t[i] = NAMES[c] or string.format("KEY %02X", c)
	end
	return table.concat(t, " + ")
end
local function key_down(c)
	local ok, d = pcall(vise.input.is_key_down, c)
	return ok and d == true
end
-- All of a binding's keys held (none bound: false).
function M.held(list)
	if type(list) ~= "table" or #list == 0 then
		return false
	end
	for _, c in list do
		if not key_down(c) then
			return false
		end
	end
	return true
end

-- ---- The bindings (contractor.luau owns them) ------------------------------------------------
-- In the order of the CONTROLS page. `pad`: set with the controller's buttons, else with keys.
local SLOTS = {
	{ id = "open_pad", act = "OPEN APP", pad = true,
		what = "OPENS AND CLOSES THE APP WHILE THE PHONE IS OUT. THE PHONE'S PROMPT SHOWS IT WHEN IT IS RB, X, Y OR THE D-PAD." },
	{ id = "open_key", act = "OPEN APP", what = "THE SAME ON THE KEYBOARD OR MOUSE. VODKA ITSELF TURNS Q AND MOUSE 5 INTO RB." },
	{ id = "open_key2", act = "OPEN APP", n = 2, what = "A SECOND KEY FOR IT." },
	{ id = "anywhere", act = "NO PHONE", what = "OPENS THE APP WITHOUT THE PHONE, ONLY WHEN THE GAME CANNOT SAY WHETHER THE PHONE IS OUT." },
	{ id = "aim_pad", act = "AIM NAME", pad = true, what = "HOLD IT WHILE YOU AIM AT THE MARK TO SEE THEIR NAME." },
	{ id = "aim_key", act = "AIM NAME", what = "THE SAME ON THE KEYBOARD OR MOUSE." },
	{ id = "dis_pad", act = "DISGUISE HOLD", pad = true,
		what = "HOLD IT OVER A BODY TO TAKE THEIR CLOTHES. HOLD IT WITH NOBODY DOWN NEAR YOU FOR YOUR OWN CLOTHES BACK." },
	{ id = "dis_key", act = "DISGUISE HOLD", what = "THE SAME ON THE KEYBOARD." },
	{ id = "tap_pad", act = "DISGUISE TAP", pad = true,
		what = "ONE PRESS OVER A BODY TAKES THEIR CLOTHES. THE GAME'S FLOATING PROMPT CAN ONLY SHOW Y: ON ANY OTHER BUTTON A TIP NAMES IT INSTEAD." },
	{ id = "tap_key", act = "DISGUISE TAP", what = "THE SAME ON THE KEYBOARD. NONE AS THE MOD COMES." },
}
local BY_ID = {}
for i, s in SLOTS do
	BY_ID[s.id] = s
	s.row = i
	s.label = s.act .. " / " .. (s.pad and "PAD" or ("KEY" .. (s.n and (" " .. s.n) or "")))
end
local RESET_ROW, BACK_ROW = #SLOTS + 1, #SLOTS + 2

local DEF = { dis_pad = { 0xD1, 0xD2 }, dis_key = { 0x42 }, tap_pad = { 0xC6 }, tap_key = {} }   -- as contractor_cover.luau comes
local COVER = { "dis_key", "dis_pad", "tap_key", "tap_pad" }   -- what contractor_cover.luau reads
local saved = {}        -- id -> list: what was set on the CONTROLS page
local hit, was = {}, {}
local cap = nil         -- the binding being set: { slot, t, armed, got, held }
local note = nil       -- { words, on a key another uses, the row they are about }
local send = false      -- contractor_cover.luau is to be told
local log = function(_) end
local MINE = { "open_pad", "open_key", "open_key2", "anywhere", "aim_pad", "aim_key" }

function M.get(id)
	return saved[id] or DEF[id] or {}
end
local function same(a, b)
	if #a ~= #b or #a == 0 then
		return false
	end
	for _, c in a do
		if not table.find(b, c) then
			return false
		end
	end
	return true
end
-- The other bindings on the same keys.
local function clash(s)
	local mine, other = M.get(s.id), nil
	for _, o in SLOTS do
		if o ~= s and o.pad == s.pad and same(mine, M.get(o.id)) then
			other = o.label
		end
	end
	return other
end

local function store()
	local t = {}
	for id, list in saved do
		t[id] = M.str(list)
	end
	pcall(vise.storage.set, "keys", t)
	send = true
end

-- contractor.luau: the defaults from its CONFIG, then what was set in an earlier game.
function M.owner(CONFIG, logf)
	log = logf or log
	DEF.open_pad = M.parse({ CONFIG.pad_open })
	local ko = type(CONFIG.keys_open) == "table" and CONFIG.keys_open or {}
	DEF.open_key, DEF.open_key2 = M.parse({ ko[1] }), M.parse({ ko[2] })
	DEF.anywhere = M.parse({ CONFIG.key_anywhere })
	DEF.aim_pad, DEF.aim_key = {}, {}
	for _, c in type(CONFIG.aim_keys) == "table" and CONFIG.aim_keys or {} do
		local id = (type(c) == "number" and is_pad(c)) and "aim_pad" or "aim_key"
		if #DEF[id] == 0 then
			DEF[id] = M.parse({ c })
		end
	end
	local ok, kept = pcall(vise.storage.get, "keys")
	if ok and type(kept) == "table" then
		for id, s in kept do
			if BY_ID[id] ~= nil and type(s) == "string" then
				saved[id] = M.parse(s)
			end
		end
	end
	-- contractor_cover.luau says what its CONFIG has, and is told what was set here.
	pcall(vise.events.on, "contractor_keys_ask", function(t)
		if type(t) == "table" then
			for _, id in COVER do
				if t[id] ~= nil then
					DEF[id] = M.parse(t[id])
				end
			end
		end
		send = true
	end)
	send = true
end

-- Every tick, before anything reads a key: which bindings went down this tick, and the one being
-- set. Gives back "set" when a binding changed or setting one ended, true when only the page's
-- words did, else nil.
function M.step(dt)
	if send then
		send = false
		local t = {}
		for _, id in COVER do
			t[id] = saved[id] and M.str(saved[id])
		end
		pcall(vise.events.emit, "contractor_keys", t)
	end
	for _, id in MINE do
		local now = M.held(M.get(id))
		hit[id] = now and not was[id]
		was[id] = now
	end
	if cap == nil then
		return nil
	end
	cap.t += dt
	local now = {}
	for _, c in cap.slot.pad and PAD_SCAN or KEY_SCAN do
		if key_down(c) then
			now[#now + 1] = c
		end
	end
	local clear = key_down(BACKSPACE)
	local s = cap.slot
	if not cap.armed then
		-- What picked the row (A, Enter) is let go first.
		if #now == 0 and not clear and cap.t > 0.25 then
			cap.armed, cap.t = true, 0
		elseif cap.t > 10 then
			note, cap = { "NOTHING CHANGED.", false, s.row }, nil
			return "set"
		end
		return nil
	end
	local result = nil
	if clear then
		saved[s.id] = {}
		result = s.label .. " IS NOW NONE."
	else
		for _, c in now do
			if #cap.got < 2 and not table.find(cap.got, c) then
				table.insert(cap.got, c)
			end
		end
		if #cap.got > 0 and #now > 0 then
			cap.held += dt
		end
		if #cap.got > 0 and (#now == 0 or cap.held > 2.5) then
			saved[s.id] = cap.got
			result = s.label .. " IS NOW " .. M.name(cap.got) .. "."
		elseif #cap.got == 0 and cap.t > 10 then
			note, cap = { "NOTHING CHANGED.", false, s.row }, nil
			return "set"
		end
	end
	if result == nil then
		local shown = M.name(cap.got)
		if shown ~= cap.shown then
			cap.shown = shown
			return true
		end
		return nil
	end
	local other = clash(s)
	note = { result .. (other and (" " .. other .. " IS ON IT TOO.") or " SAVED."), other ~= nil, s.row }
	log("controls: " .. s.id .. " = " .. (M.name(M.get(s.id)) or "none"))
	cap = nil
	store()
	return "set"
end

function M.hit(id)
	return hit[id] == true
end
function M.down(id)
	return M.held(M.get(id))
end
function M.busy()
	return cap ~= nil
end
function M.cancel()
	cap = nil
end

-- The game's control the app's prompt on the phone shows: the open button's, if the game has one.
local CONTROL = { [0xC7] = "input_frontend_rb", [0xC5] = "input_frontend_x", [0xC6] = "input_frontend_y",
	[0xCB] = "input_frontend_up", [0xCC] = "input_frontend_down", [0xCD] = "input_frontend_left",
	[0xCE] = "input_frontend_right" }
function M.control(default)
	local list = M.get("open_pad")
	if #list ~= 1 then
		return nil
	end
	if same(list, DEF.open_pad) then
		return default
	end
	return CONTROL[list[1]]
end

-- ---- The CONTROLS page -----------------------------------------------------------------------
-- The game's list: a row per binding, RESET ALL, BACK.
function M.rows()
	local rows, acts = {}, {}
	for i, s in SLOTS do
		rows[i] = s.label .. ": " .. ((cap and cap.slot == s) and "..." or (M.name(M.get(s.id)) or "NONE"))
		acts[i] = "ctl"
	end
	rows[RESET_ROW], acts[RESET_ROW] = "RESET ALL", "ctl"
	rows[BACK_ROW], acts[BACK_ROW] = "BACK", "go:more"
	return rows, acts
end

-- A row picked: set that binding, or put them all back.
function M.pick(row)
	local s = SLOTS[row]
	if s ~= nil then
		cap, note = { slot = s, t = 0, armed = false, got = {}, held = 0 }, nil
	elseif row == RESET_ROW then
		saved, cap = {}, nil
		note = { "EVERY KEY AND BUTTON IS BACK AS THE MOD CAME.", false, RESET_ROW }
		log("controls: back to the defaults")
		store()
	end
end

-- For the phone's display: the rows (label, value, on a key another uses), the words under them.
function M.view(sel)
	local rows = {}
	for i, s in SLOTS do
		local busy = cap ~= nil and cap.slot == s
		rows[i] = { s.label, busy and (cap.shown or "...") or (M.name(M.get(s.id)) or "NONE"), not busy and clash(s) ~= nil }
	end
	rows[RESET_ROW] = { "RESET ALL", "" }
	rows[BACK_ROW] = { "BACK", "" }
	local v = { rows = rows, warn = false }
	if cap ~= nil then
		v.cap = cap.shown or (cap.armed and "PRESS IT NOW" or "LET GO...")
		v.note = (cap.slot.pad and "PRESS THE BUTTON YOU WANT ON THE CONTROLLER" or "PRESS THE KEY YOU WANT")
			.. ", OR TWO TOGETHER, THEN LET GO. BACKSPACE: NONE. NOTHING FOR 10 SECONDS: NO CHANGE."
	elseif note ~= nil and note[3] == sel then
		v.note, v.warn = note[1], note[2]
	else
		local s = SLOTS[sel or 0]
		v.note = s and s.what or (sel == RESET_ROW and "PUTS EVERY KEY AND BUTTON BACK AS THE MOD CAME." or "BACK TO MORE.")
		if s ~= nil and clash(s) ~= nil then
			v.note, v.warn = clash(s) .. " IS ON THE SAME KEY.", true
		end
	end
	return v
end
-- The home page's summary: { what, keys } lines.
function M.summary()
	local function both(a, b, c)
		local t = {}
		for _, id in { a, b, c } do
			local n = id and M.name(M.get(id))
			if n ~= nil then
				t[#t + 1] = n
			end
		end
		return #t > 0 and table.concat(t, " / ") or "NONE"
	end
	return {
		{ "OPEN APP", both("open_pad", "open_key", "open_key2") },
		{ "NO PHONE", both("anywhere") },
		{ "AIM NAME", both("aim_pad", "aim_key") },
		{ "DISGUISE", both("dis_pad", "dis_key") },
		{ "TAP", both("tap_pad", "tap_key") },
	}
end

M.ROWS = BACK_ROW
-- The Contractor PR #13. Only mask unused phone actions during an open page.
local guardIds={}
function M.guard(active)
    if not active then return end
    if #guardIds==0 then
        for _,name in {"INPUT_FRONTEND_X","INPUT_GAME_MENU_OPTION","INPUT_SCRIPT_RLEFT",
            "INPUT_FRONTEND_Y","INPUT_GAME_MENU_EXTRA_OPTION","INPUT_SCRIPT_RUP"} do
            table.insert(guardIds,vise.joaat(name))
        end
    end
    for _,id in guardIds do
        pcall(vise.native.call,"PAD::DISABLE_CONTROL_ACTION","i32,u32,b->",0,id,false)
    end
end
return M
