-- The Contractor app's MORE pages (for contractor.luau and lib\contractor_screen.luau): MORE, the
-- last row of the first list, and what it holds: CONTROLS (lib\contractor_keys.luau), HOW TO PLAY
-- and ABOUT. After editing, save contractor.luau too so it reloads with this file.
local M = {}
local KEYS = nil

M.VERSION = "2.0 BETA 5"
M.pages = { more = true, controls = true, guide = true, about = true }
M.opts = { disguise_tip = true }   -- the switches on MORE, kept between games (vise.storage "options")

-- MORE's rows: { words, page, icon, what the row is }. A page of "opt:<name>" is a switch on MORE
-- itself: picking it turns M.opts[name] on or off (M.opt), its words get ": ON" or ": OFF".
M.ITEMS = {
	{ "CONTROLS", "controls", "controls", "EVERY KEY AND BUTTON OF THE MOD, SET TO YOUR LIKING AND KEPT FOR THE NEXT GAME." },
	{ "DISGUISE TIP", "opt:disguise_tip", "controls", "THE NOTE THAT NAMES THE KEY FOR TAKING THE CLOTHES WHEN YOU STAND OVER A BODY. OFF: NO NOTE; THE KEY STILL WORKS. KEPT FOR THE NEXT GAME." },
	{ "HOW TO PLAY", "guide", "record", "THE WORK, THE DISGUISES AND THE PAY, IN SHORT." },
	{ "ABOUT", "about", "about", "WHO MADE THIS, THE VERSION, AND WHERE TO SAY WHAT IS WRONG." },
}

-- What the switches are, told to contractor_cover.luau (it keeps its own copy for the next load).
local function tell()
	pcall(vise.events.emit, "contractor_options", { disguise_tip = M.opts.disguise_tip })
end
function M.init(keys)
	KEYS = keys
	local ok, kept = pcall(vise.storage.get, "options")
	if ok and type(kept) == "table" and kept.disguise_tip == false then
		M.opts.disguise_tip = false
	end
	pcall(vise.events.on, "contractor_options_ask", function()
		tell()
	end)
	tell()
end

-- A switch picked on MORE (its act "opt:<name>"): turned over, kept, told. False for any other act.
function M.opt(act)
	local name = string.match(tostring(act), "^opt:(.+)$")
	if name == nil then
		return false
	end
	M.opts[name] = M.opts[name] == false
	pcall(vise.storage.set, "options", { disguise_tip = M.opts.disguise_tip })
	tell()
	vise.log("contractor: options: " .. name .. (M.opts[name] and " on" or " off"))
	return true
end

-- One of the story's named characters (lib\contractor_story.luau): never a contract's mark.
local ok_story, STORY = pcall(require, "contractor_story")
if not ok_story or type(STORY) ~= "table" then
	STORY = nil
end
function M.story(h)
	return STORY ~= nil and STORY.name(h) ~= nil
end

-- The game's list for a page: its rows and what each does ("go:<page>", "home", "ctl").
function M.rows(page)
	if page == "controls" then
		return KEYS.rows()
	elseif page == "more" then
		local rows, acts = {}, {}
		for i, it in M.ITEMS do
			rows[i], acts[i] = M.words(it), string.find(it[2], "^opt:") and it[2] or ("go:" .. it[2])
		end
		table.insert(rows, "BACK")
		table.insert(acts, "home")
		return rows, acts
	end
	return { "BACK" }, { "go:more" }
end

-- A row's words, with a switch's ON or OFF.
function M.words(it)
	local name = string.match(it[2], "^opt:(.+)$")
	if name == nil then
		return it[1]
	end
	return it[1] .. ": " .. (M.opts[name] == false and "OFF" or "ON")
end

-- The row of MORE a page is on (to come back to it), nil for MORE itself.
function M.from(page)
	for i, it in M.ITEMS do
		if it[2] == page then
			return i
		end
	end
	return nil
end

local function key(a, b)
	local n = KEYS and (KEYS.name(KEYS.get(a)) or (b and KEYS.name(KEYS.get(b))))
	return n or "ITS KEY"
end

-- HOW TO PLAY: its paragraphs, with the keys as they are set now.
function M.guide()
	return {
		"1. TAKE THE PHONE OUT AND OPEN THIS APP (" .. key("open_pad", "open_key") .. ", OR ITS TILE).",
		"2. PICK A FILE AND ACCEPT IT. THE AREA GOES ON YOUR MAP; LOCATE TARGET SAYS WHERE THE MARK IS.",
		"3. DO THE JOB THE FILE ASKS, THEN GET CLEAR OF THE BODY AND THE POLICE TO BE PAID.",
		"4. PUT SOMEONE OF YOUR OWN SEX DOWN AND HOLD " .. key("dis_pad", "dis_key")
			.. " OVER THEM: THEIR CLOTHES, AND THE POLICE LOSE YOUR DESCRIPTION.",
		"5. CLEAN WORK PAYS MORE. CLOSE FILES TO OPEN NEW ONES AND RISE IN RANK.",
	}
end

-- ABOUT: { label, value } lines.
function M.about()
	return {
		{ "VERSION", M.VERSION },
		{ "BY", "ZAZATSAR" },
		{ "LICENCE", "OPEN SOURCE, GPL-3.0" },
		{ "NEEDS", "VODKA AND VISE" },
	}
end
M.SITE = "GITHUB.COM/ZAZATSAR/THE-CONTRACTOR"

return M
