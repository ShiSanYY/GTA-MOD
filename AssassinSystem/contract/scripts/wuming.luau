-- Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem. GPL-3.0-only with additional terms. See licenses/.
-- 无名 · hit contracts as an app on the game's phone (VISE Luau script, GTA VI 1.0.2.1; for VODKA).
-- Phone out, then RB / R1 (Q or mouse button 5). How it plays: contractor.readme.txt, beside this
-- file. Its parts are in lib\: contractor_screen (pages), _font, _files, _snipe, _crew (who it makes),
-- _rank. Needs plugins\contractor-helper.bin (the screen, the
-- pad, the satnav path, the pay). The game call for random cars is never used: it faulted.
-- Edit CONFIG below and save: the file reloads while the game runs (close the app first).

local CONFIG = {
	enabled = true,
	app_name = "无名",
	pad_open = 0xC7,              -- the controller's button, as the plugin reads it: RB / R1
	keys_open = { 0x51, 0x06 },   -- Windows key codes: Q and mouse button 5, VODKA's keys for RB
	key_anywhere = 0x71,          -- F2: opens it without the phone, but only when the game
	game_prompt = true,           -- the app's name among the game's own phone prompts
	tile = true,                  -- the app's own tile on the phone's home screen (VISE 0.5.0)
	tile_icon = "lib/wuming.png",
	prompt_control = "input_frontend_rb",   -- the button that prompt shows
	list_pin = true,              -- the game's list sits beside the phone (on foot only);
	list_dx = 0.10,               -- how far right of the phone's middle, in metres,
	list_dz = 0.0115,             -- and how far up
	replay_pay = 0.4,             -- what a closed file pays when taken again (1 = in full)
	acquire_range = 70,           -- metres from the spot at which the mark is picked
	target_min = 12,              -- the mark is at least this far from you when picked
	target_max = 95,              -- and at most about this far
	escape_range = 150,           -- metres to put between you and the body
	grab_range = 15,              -- take contracts: aimed at from this close, the mark gives up
	meet_far = { 450, 900 },      -- and the meet is this far from where they did
	keep_target = true,           -- ask the game not to clear the mark away
	route = true,                 -- a path on the satnav to the area, from the helper plugin, as the
	route_slot = 3,               -- the plugin's route number (the Drug Dealer mod uses 1 and 2)
	pay_with_helper = true,       -- ask the helper plugin for the money
	pay_to_buckme = false,         -- into Buckme (needs plugins\contractor-pay.asi); else cash
	buckme_slot = 0x81CC2559,     -- the game's slot for the Buckme stack
	cash_cut = 0,                 -- this share of a Buckme payout comes in cash instead (0.1 =
	texts = "tip",                -- the Contractor's messages: "tip", the game's help box (top
	aim_keys = { 0xC9, 0x02 },    -- held while aiming at the mark, their name is shown: LT /
	name_range = 40,              -- metres within which it is
	marker_up = 1.0,              -- metres the mark's marker floats above their middle
	marker_icon = nil,            -- a blip picture's name for it (as "blip_ambient_cash");
	hud = false,                   -- a small tracker on screen while a contract runs (needs
	hud_x = 40,
	hud_y = 220,
	debug = true,                 -- say in vise.log how the mark was looked for
	spawn = true,                 -- false: always out of the crowd, nobody guards them
	women_guards = true,          -- when Lucia plays, a woman among the bodyguards (one whose
	run_speed = 4.5,              -- metres a second on foot the detail calls running
	spawn_cars = true,            -- cars too (the meet's car, the getaway car, a mark's own
	setup_range = 310,            -- metres from the area at which the mark and detail arrive
	getaway_heat = 4,             -- a file with this much heat or more leaves you a car
}
local CONTRACTS = require("contractor_files")
local SITES = require("wuming_sites")
local CREW = require("contractor_crew")
local RANK = require("contractor_rank")
local YACHT = require("contractor_yacht")
local KEYS = require("contractor_keys")
local MORE = require("contractor_more")
MORE.init(KEYS)
KEYS.owner(CONFIG, function(t) vise.log("contractor: " .. t) end)
local MAIN = 10
local JOB = { quiet = "KILL, UNSEEN", take = "BRING ALIVE", snipe = "LONG SHOT", driveby = "FROM A CAR", yacht = "AT SEA" }
local STEP = { load = "LOAD THEM", drive = "TO THE MEET", drop = "HANDOVER" }
local FINDERS = { "closest" }
local FIRST={"马可","丹尼","保罗","文森","里奥","凯文","米奇","托尼","雷"}
local FIRST_F={"安娜","艾米","莉萨","凯特","苏菲","玛雅"}
local LAST={"林","罗伊","科尔","金","李","贝克","戴维斯","布朗","陈","吉尔"}
local COMPASS = {"北","东北","东","东南","南","西南","西","西北"}
local TAG = "[Wuming] "
local STYLE = 0x9A7FB0BF
local COLOR_YELLOW = 0x0490DEB3
local COLOR_RED = 0x333FC632
local CASH = 0x7c407083
local WALLET, BANK, STASH = 0x96F2DE61, 0x545AA73A, 0xA1768710
local PLACES = { [WALLET] = "cash", [BANK] = "Buckme", [STASH] = "your stash" }
local QUANTITY = "INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID"
if not vise.native.available() then
	vise.log(TAG .. "natives unavailable; mod idle")
	return
end
local ListMenu
do
	local ok, lib = pcall(require, "list_menu_helpers")
	if not ok or type(lib) ~= "table" then
		vise.log(TAG .. "scripts\\lib\\list_menu_helpers.luau is missing (it comes with VISE 0.3.2); mod idle")
		return
	end
	ListMenu = lib
end
local N = vise.native.call
local overlay = false
do
	local ok, on = pcall(vise.ui.available)
	overlay = ok and on == true
end
local save = { done=0,hits=0,earned=0,owed=0,streak=0,failed=0,ops=0,sa=0,available=0 }
for i=1,#CONTRACTS do save["file"..i]=0 end
local rules=require("wuming_rules")
local outbreak=require("wuming_zombies")
local profile=require("wuming_profile")
local offersBoard=rules.new(CONTRACTS,save,math.random)
local last = nil
local clock = 0
local tick = 0
local slow_at = 0
local seeded = false
local player = nil
local px, py, pz = 0, 0, 0
local have_pos = false
local phase = "idle"            -- idle | travel | hunt | escape
local job = nil
local notifyAt,posAt=0,0
local function notifyJob(active)
    pcall(vise.events.emit,"wuming.job",active)
    notifyAt=clock+1.5
end
local paying = nil
local pay_at = nil
local hud_title, hud_1, hud_2 = nil, "", ""
local app = nil
local open_ok_at = 0
local dirty = true
local drug_open = false
local draw_failed = false
local phone = { out = false, state = -2, fails = 0, said = 0, veh = false, ent = nil, tries = 0 }
local function log(text)
	vise.log(string.sub(TAG .. text, 1, 250))
end
local function yes(value)
	return value == true or (type(value) == "number" and value ~= 0)
end
local function money(n)
	local out = tostring(math.floor(n + 0.5))
	while true do
		local changed
		out, changed = string.gsub(out, "^(%d+)(%d%d%d)", "%1,%2")
		if changed == 0 then
			break
		end
	end
	return "$" .. out
end
local function cstr(text)
	text = string.sub(string.gsub(text, "%c", " "), 1, 250)
	local b = buffer.create(#text + 1)
	buffer.writestring(b, 0, text)
	return b
end
local G = type(vise.gameui) == "table" and vise.gameui or nil
local tips, tip_id, tip_at, tip_told = {}, nil, -100, false
local function notice(kind, title, body, secs)
	if G == nil then
		return nil
	end
	local ok, id = pcall(G.notice, kind, title, string.sub(body, 1, 250), nil, secs)
	return (ok and type(id) == "number") and id or nil
end
local function tell(body, secs)
	log(body)
	if #tips == 4 then
		table.remove(tips, 1)
	end
	table.insert(tips, { body, secs or 7 })
end
local function sms(body, secs)
	if CONFIG.texts ~= "card" or notice("card", CONFIG.app_name, body, secs or 10) == nil then
		tell(CONFIG.app_name .. ": " .. body, secs)
	else
		log("text: " .. body)
	end
end
local function tip_step()
	if #tips == 0 or clock < tip_at + 3.5 then
		return
	end
	local t = table.remove(tips, 1)
	if tip_id ~= nil then
		pcall(G.cancel, tip_id)
	end
	tip_id, tip_at = notice("tip", "", t[1], t[2]), clock
	if tip_id == nil and not tip_told then
		tip_told = true
		log("the game's help box did not answer (VISE's game UI bridge): messages are in this log only")
	end
end
local function hex(handle)
	return string.format("%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x", string.byte(handle, 1, 16))
end
local function compass(dx, dy)
	return COMPASS[math.floor(math.atan2(dx, dy) / (math.pi / 4) + 0.5) % 8 + 1]
end
local function flat(x, y)
	local dx, dy = x - px, y - py
	return math.sqrt(dx * dx + dy * dy)
end
local function mmss(seconds)
	seconds = math.max(0, math.floor(seconds))
	return string.format("%02d:%02d", seconds // 60, seconds % 60)
end
local function number3(x, y, z)
	return type(x) == "number" and type(y) == "number" and type(z) == "number" and x == x and y == y and z == z
end
local function clean(text, n)
	text = string.upper(string.gsub(tostring(text), "[^\32-\126]", "?"))
	if n ~= nil and #text > n then
		text = string.sub(text, 1, n)
	end
	return text
end
local function load_career()
	local ok, kept = pcall(vise.storage.get, "career")
	if ok and type(kept) == "table" then
		for key in save do
			if type(kept[key]) == "number" and kept[key] >= 0 then
				save[key] = math.floor(kept[key])
			end
		end
		if kept.hits == nil then
			save.hits, save.done = save.done, 0
		end
	end
	save.available=0
	save.done = math.min(save.done, MAIN)
end
local function stamp()
    if os and os.clock then return os.clock()*1000 end
    local ok,stats=pcall(vise.stats)
    return ok and stats and stats.uptime_ms or 0
end
local careerDirty,saveRetry=false,nil
local function keep_career()
    local start=stamp()
    local ok,result=pcall(vise.storage.set,"career",save)
    careerDirty=not ok or result==false
    log(string.format("timing career save=%.1f ms ok=%s",stamp()-start,tostring(not careerDirty)))
end
local function load_last()
	local ok, kept = pcall(vise.storage.get, "last")
	if ok and type(kept) == "table" and type(kept.code) == "string" and type(kept.total) == "number"
		and type(kept.index) == "number" and CONTRACTS[kept.index] ~= nil and type(kept.bodies) == "number" then
		last = kept
	end
end
local function spawning()
	return CONFIG.spawn == true and CREW.available()
end
local function closed(i) return save["file"..i]==1 end
local function is_open(i) return CONTRACTS[i]~=nil end
local function pay_of(i)
    local _,pay=offersBoard.pick(CONTRACTS[i].category)
    return pay or 0
end
local function standing()
    return string.format("%d hits, %s earned, %s owed.",save.hits,money(save.earned),money(save.owed))
end
local function read_player()
	local ok, ped = pcall(N, "PLAYER::PLAYER_PED_ID", "->h")
	if not ok or not vise.native.handle_valid(ped) then
		player, have_pos = nil, false
		return
	end
	local same=player==ped
    player = ped
    if same and have_pos and not job and not app and not phone.pending and not phone.out and clock<posAt then return end
    posAt=clock+0.2
	local ok2, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
	have_pos = ok2 and number3(x, y, z)
	if have_pos then
		px, py, pz = x, y, z
		if not seeded then
			seeded = true
			local up = 0
			local ok3, stats = pcall(vise.stats)
			if ok3 and type(stats) == "table" and type(stats.uptime_ms) == "number" then
				up = stats.uptime_ms
			end
			math.randomseed(math.floor(math.abs(px * 1000 + py * 3571 + pz * 17) + up) % 2147483647)
		end
	end
end
local function wanted()
	local ok, stars = pcall(N, "PLAYER::GET_PLAYER_WANTED_LEVEL", "h->i32", player)
	if ok and type(stars) == "number" then
		return stars
	end
	return 0
end
local function dead(entity)
	local ok, gone = pcall(N, "ENTITY::IS_ENTITY_DEAD", "h->b", entity)
	return ok and yes(gone)
end
local function exists(entity)
	local ok, there = pcall(N, "ENTITY::DOES_ENTITY_EXIST", "h->b", entity)
	return ok and yes(there)
end
local function in_car(ped)
	local ok, sits = pcall(N, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", ped, false)
	return ok and yes(sits)
end
local function cash_of(ped)
	local ok, inv = pcall(N, "INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", ped)
	if not ok or type(inv) ~= "number" or inv == -1 or inv == 0 then
		return nil
	end
	local best = nil
	for _, flag in { false, true } do
		local ok2, n = pcall(N, QUANTITY, "i32,u32,b->i32", inv, CASH, flag)
		if ok2 and type(n) == "number" and n >= 0 and (best == nil or n > best) then
			best = n
		end
	end
	return best
end
local function blip_off(id)
	if type(id) == "number" and id ~= 0 then
		local b = buffer.create(4)
		buffer.writei32(b, 0, id)
		pcall(N, "MAP::REMOVE_BLIP", "buf->", b)
	end
end
local function blip_colour(id, colour)
	if type(id) == "number" and id ~= 0 then
		pcall(N, "MAP::_BLIP_OVERRIDE_COLOUR", "i32,b,u32->b", id, true, colour)
		return id
	end
	return nil
end
local function blip_at(x, y, z)
	local ok, id = pcall(N, "MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", vise.joaat("blip_style_objective"), x, y, z)
	if ok and type(id) == "number" and id ~= 0 then
		return blip_colour(id, COLOR_YELLOW)
	end
	ok, id = pcall(N, "MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", STYLE, x, y, z)
	return blip_colour(ok and id or nil, COLOR_YELLOW)
end
local function blip_on(entity)
	local ok, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", entity, true)
	local id = ok and type(z) == "number" and blip_at(x, y, z + CONFIG.marker_up) or nil
	if id and CONFIG.marker_icon then
		pcall(N, "MAP::SET_BLIP_SPRITE", "i32,u32,b->", id, vise.joaat(CONFIG.marker_icon), true)
	end
	return blip_colour(id, COLOR_RED)
end
local function route_ask(at)
	if CONFIG.route and not YACHT.route(at, CONFIG.route_slot) then
		vise.log("drug_dealer: ROUT " .. CONFIG.route_slot .. " " .. at)
	end
end
local function waypoint(on)
	if job == nil or (not on and not job.way) then
		return
	end
	route_ask(on and string.format("%.2f %.2f %.2f", job.x, job.y, job.z) or "off")
	job.way = on
end
local function usable(h, partner, far)
	if type(h) ~= "string" or #h ~= 16 or not vise.native.handle_valid(h) or h == player or h == partner then
		return false
	end
	if not exists(h) or dead(h) or CREW.in_water(h) then
		return false
	end
	local ok, is_car = pcall(N, "ENTITY::IS_ENTITY_A_VEHICLE", "h->b", h)
	if ok and yes(is_car) then
		return false
	end
	local ok2, is_ped = pcall(N, "ENTITY::IS_ENTITY_A_PED", "h->b", h)
	if ok2 and not yes(is_ped) then
		return false
	end
	local ok3, human = pcall(N, "PED::IS_PED_HUMAN", "h->b", h)
	if ok3 and not yes(human) then
		return false
	end
	local ok4, mission = pcall(N, "ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", h)
	if (ok4 and yes(mission)) or MORE.story(h) then
		return false
	end
	local ok5, x, y = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
	if not ok5 or type(x) ~= "number" or type(y) ~= "number" then
		return false
	end
	local d = flat(x, y)
	return d >= CONFIG.target_min and d <= far
end
local function partner_ped()
	local ok, ped = pcall(N, "PLAYER::_GET_PARTNER_PED", "->h")
	return ok and ped or nil
end
local function find_closest()
	local partner = partner_ped()
	local seen, good, cars, answers = {}, {}, {}, 0
	for i = 0, 6 do
		local x, y = job.x, job.y
		if i > 0 then
			local a = i * math.pi / 3 + job.spin
			x, y = x + math.sin(a) * 28, y + math.cos(a) * 28
		end
		local out = buffer.create(16)
		local ok, found = pcall(N, "PED::GET_CLOSEST_PED", "v3,f32,b,b,buf,b,b,b,b->b", x, y, job.z + 1.0, 30.0,
			true, true, out, false, true, true, true)
		if not ok then
			return nil, "the call failed: " .. tostring(found)
		end
		local h = buffer.tostring(out)
		if yes(found) and vise.native.handle_valid(h) and not seen[h] then
			seen[h] = true
			answers += 1
			if usable(h, partner, CONFIG.target_max * 1.5) then
				table.insert(good, h)
				if in_car(h) then
					table.insert(cars, h)
				end
			end
		end
	end
	if #good == 0 then
		return nil, answers .. " people answered, none usable"
	end
	local walk = {}
	for _, h in good do
		if not table.find(cars, h) then
			table.insert(walk, h)
		end
	end
	local from = (job.driver and #cars > 0) and cars or (#walk > 0 and walk or good)
	return from[math.random(#from)], #good .. " of " .. answers .. " usable, " .. #cars .. " in a car"
end
local FIND = {
	closest = { fn = find_closest, needs = { "PED::GET_CLOSEST_PED" } },
}
local function note(name, text)
	if CONFIG.debug and job.notes[name] ~= text then
		job.notes[name] = text
		log("finder " .. name .. ": " .. tostring(text))
	end
end
local function try_finder(name)
	local finder = FIND[name]
	if finder == nil then
		return nil
	end
	for _, native in finder.needs do
		if vise.native.resolve(native) == nil then
			note(name, "this game build has no " .. native)
			return nil
		end
	end
	local ok, h, why = pcall(finder.fn)
	if not ok then
		note(name, "error: " .. tostring(h))
		return nil
	end
	note(name, why)
	return h
end
local function find_mark()
	for _, name in FINDERS do
		local h = try_finder(name)
		if h ~= nil then
			return h
		end
	end
	return nil
end
local function routine()
	local h = job.target
	if job.mine ~= h or job.ride ~= nil or (job.detail and job.detail.state == "hostile") or (job.step and job.step ~= "grab") then
		return
	end
	if job.moved_at ~= nil and clock >= job.moved_at then
		local ok, x, y, z = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
		if ok and type(z) == "number" then
			job.x, job.y, job.z = x, y, z
		end
		job.moved_at, job.calling, job.rt_at = nil, true, clock
	end
	if job.moved_at == nil and clock >= (job.rt_at or 0) then
		if job.calling then
			CREW.stroll(h, job.x, job.y, job.z, 18)
			job.calling, job.rt_at = false, clock + 30 + math.random() * 25
		else
			CREW.stand(h, 11000)
			job.calling, job.rt_at = true, clock + 11
		end
	end
end
local function brief_mark(h)
	local sq = job.squad
	if sq == nil or sq:get("mark") ~= h or job.mine == h then
		return
	end
	job.mine = h
	local car = sq:get("ride")
	if job.c.chase then
        -- The boat controller already seated the driver and assigned native cruise.
        job.ride="boat"
    elseif car ~= nil and CREW.drive(h, car, 11.0) then
		job.ride = car
		log("the mark drives")
	else
		CREW.stroll(h, job.x, job.y, job.z, 18)
		job.rt_at = clock + 25 + math.random() * 20
	end
	local guards = sq:all("guard")
	if #guards > 0 then
		job.detail = CREW.detail(h, guards)
		local list = {}
		for _, g in guards do
			table.insert(list, CREW.hex(g))
		end
		pcall(vise.events.emit, "contractor_crew", list)
		log(#guards .. " bodyguards with the mark" .. (job.detail.lead and ", the first their lead" or ""))
	end
end
local function drop_pin(i)
    local pin=job.pins and job.pins[i]
    if pin then blip_off(pin.blip);job.pins[i]=nil end
end
local function pin_actor(i,h)
    drop_pin(i)
    job.pins=job.pins or {}
    local pin={h=h}
    job.pins[i]=pin
    CREW.attach_marker(pin,N,blip_on)
    return pin.blip
end
local function lock_on(h)
	job.target = h
	job.blip_mark = pin_actor(1,h)
	log(job.blip_mark and "the mark's marker is up" or "the game made no marker on the mark")
	if CONFIG.keep_target then
		pcall(N, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
	end
	if job.c.armour > 0 then
		for zone = 0, 5 do
			pcall(N, "PED::_FORCE_SET_PED_ARMOUR_ON_BODY_PART", "h,f32,i32,b->", h, job.c.armour, zone, false)
		end
	end
	blip_off(job.blip_area)
	job.blip_area = nil
	waypoint(false)
	local extra = ""
	if job.c.armour > 0 then
		extra = "目标穿着防弹衣。"
	end
	local how = ({snipe="请在高处远距离击杀。",yacht="目标在海上。"})[job.c.kind] or ""
	brief_mark(h)
	pcall(vise.events.emit, "contractor_mark", CREW.hex(h))
	if job.detail ~= nil then
		extra ..= job.detail:brief()
	end
    if not job.mute then
        local message=job.count==2 and "两名目标均已标记。" or job.who .. "已在地图上标记。"
        if not job.blip_mark then message="已找到目标，正在恢复地图标记。" end
        sms(message .. how .. extra, 8)
    end
end
local function release(e)
	if e ~= nil and exists(e) then
		if CREW.keep_body(e) then return end
		pcall(N, "ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED", "buf->", buffer.fromstring(e))
	end
end
local function let_go()
	if job.squad ~= nil then
		local ok,vehicle=pcall(N,"PED::GET_VEHICLE_PED_IS_USING","h,b->h",player,false)
        job.squad:clear(px,py,ok and vehicle or nil)
        -- The squad already released its own target, including any retained body.
        if job.target and job.squad.claimed and job.squad.claimed[job.target] then job.target=nil end
		job.squad = nil
	end
	blip_off(job.blip_car)
	if job.detail ~= nil then
		pcall(vise.events.emit, "contractor_crew", {})
	end
	job.blip_car, job.detail = nil, nil
	release(job.target)
	for _, e in job.crew or {} do
		release(e)
	end
	release(job.suv)
	job.target, job.crew, job.suv = nil, nil, nil
end
local function balances()
	local ok, inv = pcall(N, "INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", player)
	if not ok or type(inv) ~= "number" or inv == -1 or inv == 0 then
		return nil
	end
	local b = { all = cash_of(player) }
	for place in PLACES do
		local ok2, n = pcall(N, "INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_IN_PATHSET", "i32,u32,u32->i64", inv, CASH, place)
		if ok2 and type(n) == "number" and n >= 0 then
			b[place] = n
		end
	end
	return b
end
local function balance_words(b)
	local words = {}
	for place, name in PLACES do
		table.insert(words, name .. " " .. (b[place] ~= nil and money(b[place]) or "unreadable"))
	end
	return table.concat(words, ", ")
end
local function cash_list()
	vise.log("drug_dealer: INV Q " .. string.format("%08x", CASH) .. " 1 " .. hex(player) .. " 0")
end
local function cash_ask(p)
	p.layout, p.stop = 0, clock + 20
	vise.log("drug_dealer: INV A " .. string.format("%08x", CASH) .. " " .. p.amount .. " " .. hex(player) .. " 0")
end
local function pay_start()
	if paying ~= nil then
		pay_at = clock + 5
		return
	end
	if save.owed <= 0 or not CONFIG.pay_with_helper or player == nil then
		return
	end
	local b = balances()
	if b == nil or (b.all == nil and b[WALLET] == nil) then
		log("could not read your money; " .. money(save.owed) .. " stays on the tab")
		return
	end
    paying={before=b,amount=save.owed,stop=clock+20,layout=0,cut=0}
    log("cash requested "..money(paying.amount))
    cash_ask(paying)
end
local function pay_watch()
	local p = paying
	local got = nil
	local b, was = balances(), p.before
	if got == nil and b ~= nil then
		for place, name in PLACES do
			if b[place] ~= nil and was[place] ~= nil and b[place] - was[place] >= p.amount - p.cut then
				got = name
			end
		end
		if got == nil and b.all ~= nil and was.all ~= nil and b.all - was.all >= p.amount - p.cut then
			got = "cash"
		end
	end
	if got ~= nil then
		save.owed = math.max(0, save.owed - p.amount)
		keep_career()
		log("paid into " .. got)
        local text="已收到报酬 "..money(p.amount).."。"
		cash_list()
		sms(text, 8)
		paying, dirty = nil, true
	elseif clock > p.stop then
		tell("无名 · "..money(p.amount).." 尚未到账，重新打开应用时会再次支付。",9)
		paying = nil
	end
end
local function name_off()
	if job ~= nil then
		if job.name_id then
			pcall(G.cancel, job.name_id)
		end
		job.name_id = nil
	end
end
local function clear_job()
	name_off()
	if job ~= nil then
		if job.c.kind=="zombie" then outbreak.clear(job,blip_off) end
		blip_off(job.blip_area)
        drop_pin(1)
        drop_pin(2)
		waypoint(false)
		let_go()
	end
	job, phase, hud_title = nil, "idle", nil
    notifyJob(false)
	dirty = true
end
local function fail_job(text)
	clear_job()
	save.streak = 0
	save.failed += 1
	keep_career()
	sms("委托失败。" .. text, 10)
end
local function credit(amount)
    save.earned+=amount
    save.owed+=amount
    careerDirty=true
    pay_at=clock
end
local function finish_job()
    local index,total=job.index,job.pay
    local message=if job.c.kind=="zombie" then "《生化泄露》已清除全部丧尸" else "目标已解决"
    offersBoard.complete(index)
    save.hits+=1
    save.done=math.min(save.hits,MAIN)
    if not job.pair then credit(total) end
    careerDirty=true
    local start=stamp()
    clear_job()
    log(string.format("timing cleanup=%.1f ms",stamp()-start))
    log("completed file="..index.." reward="..total)
    sms(message.."，报酬 "..money(total).."。可立即接取下一单。",8)
end
local function road_near(x, y, z, r0, r1)
	for _ = 1, 10 do
		local a, r = math.random() * 2 * math.pi, r0 + math.random() * (r1 - r0)
		local rx, ry, rz = CREW.ground(x + math.sin(a) * r, y + math.cos(a) * r, z, 12)
		if CREW.on_road(rx, ry, rz) then
			return rx, ry, rz
		end
	end
	return nil
end
local function setup(x, y, z)
	local c = job.c
	local sq = CREW.squad(CONFIG.spawn_cars)
	CREW.collision(x,y,z)
    local function retry(why)
        job.landTries=(job.landTries or 0)+1
        if job.landTries%5==1 then log("land retry "..job.landTries.." reason="..tostring(why)) end
        job.landAt=clock+0.8
    end
	local hd = math.random(0, 359)
	if job.driver and CONFIG.spawn_cars and (c.guards or 0) == 0 then
		local rx, ry, rz = road_near(x, y, z, 5, 45)
		if rx ~= nil then
			sq:add("car", "ride", CREW.pick(CREW.CARS[c.car and "open" or "fast"]), rx, ry, rz, hd)
			x, y, z = rx + 2.5, ry, rz
		end
	end
    local mx,my,mz=CREW.land_near(x,y,z,sq.list,math.min(25,9+(job.landTries or 0)*2))
    if not mx then return retry(my) end
    x,y,z=mx,my,mz
    sq:add("ped","mark",CREW.pick(CREW.MARKS[c.look or "plain"] or CREW.MARKS.plain),x,y,z,hd).land=true
    if job.count==2 then
        local ax,ay,az=CREW.land_near(x,y,z,sq.list,9)
        if not ax then return retry(ay) end
        sq:add("ped","second",CREW.pick(CREW.MARKS.plain),ax,ay,az,hd+90).land=true
    end
	local team = CREW.GUARDS[c.detail or "security"] or CREW.GUARDS.security
	local okm, male = pcall(N, "PED::IS_PED_MALE", "h->b", player)
	local lucia = okm and not yes(male)
	for i = 1, c.guards or 0 do
		if lucia and i == c.guards and CONFIG.women_guards then
			team = CREW.WOMEN[c.detail or "security"] or CREW.WOMEN.security
		end
        local gx,gy,gz=CREW.land_near(x,y,z,sq.list,10)
        if not gx then return retry(gy) end
		sq:add("ped", "guard", CREW.pick(team, i), gx, gy, gz, hd, function(g)
			CREW.hold(g)
			CREW.arm(g)
			if c.armour > 0 then
				CREW.armour(g, math.min(100, c.armour))
			end
		end).land=true
    end
    job.x,job.y,job.z=x,y,z
    sq.checkLand=true
    job.squad,job.setup_at=sq,clock
    for _,e in ipairs(sq.list) do
        log(string.format("land %s %.1f %.1f %.1f",e.role,e.x,e.y,e.z))
    end
    log(string.format("setting up: the mark%s and %d bodyguards", sq.list[1].kind == "car" and ", a car" or "", c.guards or 0))
end
local function tick_travel()
	local d = flat(job.x, job.y)
	if job.squad == nil and job.c.kind ~= "snipe" and not job.c.own and spawning() and d <= CONFIG.setup_range and clock>=(job.landAt or 0) then
		setup(job.x, job.y, job.z)
	end
	hud_1 = string.format("前往标记区域（%d 米，%s）", math.floor(d), compass(job.x - px, job.y - py))
	if d <= CONFIG.acquire_range then
        if not job.squad and job.c.kind~="snipe" and not job.c.own and spawning() then
            job.localTries=(job.localTries or 0)
            if job.lastTry~=job.landTries then
                job.lastTry=job.landTries
                job.localTries+=1
            end
            if job.localTries>36 then
                clear_job()
                sms("附近没有安全的陆地位置，可重新接单。",6)
            end
            return
        end
		phase = "hunt"
		job.look_at = clock + 2
		job.look_stop = clock + 75
		sms("已接近目标区域，正在确认目标位置。",8)
	end
end
local function hunt_search()
	hud_1 = "留在附近，正在寻找" .. job.who
	if flat(job.x, job.y) > CONFIG.acquire_range * 2.5 then
		phase = "travel"
		return
	end
	if clock < job.look_at then
		return
	end
	job.look_at = clock + 1
	local sq, h = job.squad, nil
	if job.count==2 then
		local a=sq and sq:get("mark")
		local b=sq and sq:get("second")
		if not a or not b or a==b or CREW.in_water(a) or CREW.in_water(b) then
			if clock>job.look_stop then fail_job("未能找到两名目标。") end
			return
		end
		job.pair={a,b}
		lock_on(a)
		pin_actor(2,b)
		CREW.stroll(b,job.x,job.y,job.z,18)
		return
	end
	if sq ~= nil then
		local came = sq:came("mark")
		h = came and sq:get("mark") or nil
		if h ~= nil and (CREW.dead(h) or CREW.in_water(h)) then
			h = nil
		end
	end
	h = h or (rules.allowCrowd(sq,job.c.own) and find_mark() or nil)
	if h ~= nil then
		lock_on(h)
	elseif clock > job.look_stop then
		clear_job()
		sms("未找到目标，本次委托取消，可重新接单。", 10)
	end
end
local function on_kill()
    finish_job()
end
local function aim_held()
	return KEYS.down("aim_pad") or KEYS.down("aim_key")
end
local function aim_name(x, y, d)
	local on = false
	if d <= CONFIG.name_range and d > 0.5 then
		if aim_held() then
			local ok, _, _, rz = pcall(N, "CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2)
			if ok and type(rz) == "number" then
				local along = ((x - px) * -math.sin(rz) + (y - py) * math.cos(rz)) / d
				on = along >= math.cos(math.max(math.rad(8), math.atan(1.5 / d)))
			end
		end
	end
	if on and job.name_id == nil then
		job.name_id = notice("tip", "", "目标："..job.who.."（"..job.c.title.."）", 30) or false
	elseif not on and job.name_id ~= nil then
		if job.name_id then
			pcall(G.cancel, job.name_id)
		end
		job.name_id = nil
	end
	return on
end
local OPS = require("contractor_snipe")(lock_on, sms, tell)
local function nest_setup(nx, ny, nz)
	for _ = 1, 12 do
		local a, r = math.random() * 2 * math.pi, 50 + math.random() * 70
		local x, y = nx + math.sin(a) * r, ny + math.cos(a) * r
		local gx, gy, gz = CREW.ground(x, y, job.z, 15)
		if nz - gz >= 6 and (not job.c.car or CREW.on_road(gx, gy, gz)) then
			job.x, job.y, job.z = gx, gy, gz
			if job.c.car and CONFIG.spawn_cars then
				job.driver = true
			elseif job.c.car then
				return false
			end
			setup(gx, gy, gz)
			return true
		end
	end
	return false
end
local function nest_pick(nx, ny, nz)
	if not spawning() then
		return nil
	end
	if job.squad == nil and not job.nest_tried then
		job.nest_tried = true
		if not nest_setup(nx, ny, nz) then
			log("nest: no street within the shot for the mark: the crowd it is")
			return nil
		end
	end
	local sq = job.squad
	if sq == nil then
		return nil
	end
	local came = sq:came("mark")
	if came == nil and clock - job.setup_at < 20 then
		return false
	end
	local h = came and sq:get("mark") or nil
	if h == nil or CREW.dead(h) then
		return nil
	end
	local car = sq:get("ride")
	return { h, car, car and "a convertible" or nil }
end
local cover = 0
pcall(vise.events.on, "contractor_cover", function(s)
	cover = clock + (tonumber(s) or 0)
end)
local disguise = "none"
pcall(vise.events.on, "contractor_disguise", function(r)
	disguise = type(r) == "string" and r or "none"
	log("disguise: " .. disguise)
end)
pcall(vise.events.on, "contractor_body", function(x)
	if job == nil or type(x) ~= "string" or #x ~= 32 then
		return
	end
	local h = string.gsub(x, "%x%x", function(b)
		return string.char(tonumber(b, 16))
	end)
	if h ~= job.target and not table.find(job.bodies, h) and #job.bodies < 16 then
		table.insert(job.bodies, h)
	end
end)
local function you_now()
	return CREW.you(player, px, py, pz, job.bodies, job.detail, disguise, aim_held(), CONFIG.run_speed)
end
local function detail_said(ev, during)
	local dt = job.detail
	if ev == "warn" then
		job.warned = true
		tell("保镖发现了你，请保持距离。", 7)
	elseif ev == "suspect" then
		job.warned = true
		tell(dt.lead ~= nil and "保镖队长盯上了你。保持距离，别奔跑或拔枪。"
			or "有人在监视你，别奔跑或拔枪。", 7)
	elseif ev == "found" then
		job.found = true
		tell("有人发现了尸体，保镖正在转移" .. job.who .. "。", 8)
		job.moved_at = clock + 18
	elseif ev == "patrol" and flat(job.tx or job.x, job.ty or job.y) < 160 then
		tell("一名保镖正在外围单独巡逻。", 6)
	elseif ev == "turn" then
		job.alarm = true
		if during == "escape" then
			tell("保镖看到了，正在追赶你。", 7)
		elseif dt.why == "they saw through your disguise" then
			tell("伪装被识破，保镖已拔枪。" .. job.who .. (job.c.bar and "受到了惊吓。" or "正在逃跑。"), 7)
		else
			tell("保镖已拔枪。" .. job.who .. (job.c.bar and "受到了惊吓。" or "正在逃跑。"), 7)
		end
	end
end
local function hunt_watch()
	if job.pair then
		local status=rules.checkPair(job.pair,exists,dead,function(i)
            drop_pin(i)
            if i==1 then job.blip_mark=nil end
			credit(job.pay/2)
		end)
		if status=="complete" then finish_job();return end
		if status=="lost" then fail_job("目标失联。");return end
		job.target=job.pair[1] or job.pair[2]
		hud_1=if job.pair[1] and job.pair[2] then "两名目标已标记" else "还剩一名目标"
		return
	end
	local h = job.target
	if not exists(h) then
		name_off()
		job.target = nil
        drop_pin(1)
        job.blip_mark = nil
		job.relocks += 1
		if job.relocks > 2 then
			fail_job(job.who .. "已经逃脱。")
		else
			job.look_at, job.look_stop = clock + 2, clock + 60
			sms("目标脱离视野。返回任务区域重新定位。", 9)
			job.blip_area = blip_at(job.x, job.y, job.z)
			waypoint(true)
		end
		return
	end
	if dead(h) then
		local bad = OPS.shot(job, px, py, pz)
		if bad then
			fail_job(bad)
		else
			on_kill()
		end
		return
	end
	local ok, x, y = pcall(N, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
	if ok and type(x) == "number" and type(y) == "number" then
		local d = flat(x, y)
		job.tx, job.ty = x, y
		hud_1 = string.format("击杀%s（%d 米，%s）", job.who, math.floor(d), compass(x - px, y - py))
		local on = aim_name(x, y, d)
		job.aimed = on
		routine()
		local dt = job.detail
		if dt ~= nil then
			detail_said(dt:tick(0.2, player, d, on, you_now(), job.bodies), "hunt")
			local alive = dt:alive()
			job.dline=string.format("%d/%d ",alive,dt:total())..(dt.state=="wary" and "警觉" or dt.state=="hostile" and (alive>0 and "交战" or "已击倒") or dt.state=="alert" and "戒备" or "平静")
			job.dline_c = dt.state == "hostile" and 2 or ((dt.state == "wary" or dt.state == "alert") and 1 or 0)
			job.sus = dt.sus
			if dt.state == "hostile" and d > (job.lose or 320) and job.c.kind ~= "snipe" then
				fail_job(job.who .. "在保镖掩护下逃脱了。")
				return
			end
		end
	end
end
local function tick_escape()
	local d = flat(job.kx, job.ky)
	local stars = wanted()
	if stars > (job.c.heat or 0) then
		job.quiet = false
	end
	hud_1 = job.hold or string.format("撤离现场（%d/%d 米）", math.floor(math.min(d, CONFIG.escape_range)), CONFIG.escape_range)
	hud_2 = stars > 0 and "摆脱通缉" or ""
	if job.detail ~= nil then
		local ev = job.detail:tick(0.2, player, d, false, you_now(), job.bodies)
		if ev == "turn" or ev == "found" then
			detail_said(ev, "escape")
		end
		job.sus = job.detail.sus
	end
	if d >= CONFIG.escape_range and stars == 0 and not job.hold then
		finish_job()
	end
end
local function tick_outbreak()
    if not job.squad then
        local d=flat(job.x,job.y)
        if d>235 then
            outbreak.panic(job,clock,player,CREW,N)
            job.tip="《生化泄露》前往标记区域，消灭全部 "..job.count.." 只丧尸。"
            hud_1=string.format("前往标记区域（%d 米）",math.floor(d))
            return
        end
        if not spawning() then
            clear_job()
            sms("《生化泄露》角色生成功能不可用，请检查设置。",8)
            return
        end
        outbreak.start(job,CREW,N)
        job.squad.checkLand=true
    end
    -- Prepare early but keep navigation and the normal engagement radius.
    if phase=="travel" and flat(job.x,job.y)>CONFIG.acquire_range then
        outbreak.panic(job,clock,player,CREW,N)
        hud_1=string.format("前往标记区域（%d 米）",math.floor(flat(job.x,job.y)))
        return
    end
    if phase=="travel" then
        phase="hunt"
        waypoint(false)
        blip_off(job.blip_area)
        job.blip_area=nil
    end
    local state=outbreak.poll(job,clock,player,CREW,N,blip_on,blip_off)
    if state=="complete" then
        finish_job()
    elseif state=="waiting" then
        outbreak.panic(job,clock,player,CREW,N)
        local hint=outbreak.locate(job,clock,CREW,N,blip_on,blip_off,px,py,pz,compass)
        hud_1=string.format("%s（%d/%d）",hint or "消灭全部丧尸",job.kills,job.count)
        job.tip="《生化泄露》"..hud_1
    else
        log("outbreak void="..state)
        clear_job()
        sms("《生化泄露》目标生成失败或失联，委托作废，可重新接单。",8)
    end
end
local function await_site()
    if not job.provisional then return false end
    local d=flat(job.x,job.y)
    if job.c.kind=="zombie" then outbreak.panic(job,clock,player,CREW,N) end
    hud_1=string.format("前往标记区域（%d 米）",math.floor(d))
    if d>390 or clock<(job.resolveAt or 0) then return true end
    job.resolveAt=clock+1
    local x,y,z=SITES.resolve(job,N,CREW)
    if not x then
        if d<=80 then
            job.misses=(job.misses or 0)+1
            if job.misses>=15 then
                log("landmark unavailable after local ground checks")
                clear_job()
                sms("未能确认任务地点的地面，委托已取消，可重新接单。",8)
            end
        end
        return true
    end
    job.provisional=false
    job.x,job.y,job.z=x,y,z
    -- Keep the accepted evacuation center, correct only its unknown height.
    if job.evac then job.evac.z=z end
    blip_off(job.blip_area)
    job.blip_area=blip_at(x,y,z)
    if job.way then waypoint(true) end
    log(string.format("landmark resolved %.1f %.1f %.1f",x,y,z))
    return false
end
local function tick_job()
	if job.target or (job.squad and job.squad.claimed and next(job.squad.claimed)) then
        local start=stamp()
        profile.tick(job,player,CREW,N,clock)
        local elapsed=stamp()-start
        if elapsed>10 then log(string.format("timing profile=%.1f ms",elapsed)) end
    end
	if dead(player) then
		fail_job("你已死亡。")
		return
	end
	hud_title = "无名 · "..job.c.title
	if job.c.kind == "quiet" and phase ~= "escape" and wanted() > 0 then
		fail_job("已引起警方注意。")
		return
	end
    local oldX,oldY=job.x,job.y
	local void = YACHT.tick(job, player, clock, sms, wanted, px, py)
	if void then
		clear_job()
		sms(void, 10)
		return
	end
    -- The open-water scan can move the approach point by several rings.
    if job.sea and not job.target and job.blip_area and (oldX~=job.x or oldY~=job.y) then
        blip_off(job.blip_area)
        job.blip_area=blip_at(job.x,job.y,job.z)
        if job.way then waypoint(true) end
    end
	if phase == "escape" then
		if job.squad ~= nil then
			job.squad:tick(clock, player)
		end
		tick_escape()
		return
	end
	local left = job.deadline - clock
	if left <= 0 then
		fail_job(job.c.kind=="zombie" and "《生化泄露》未在时限内消灭全部丧尸。" or "未在规定时间内完成。")
		return
	end
    if await_site() then return end
	if left <= 60 and not job.minute then
		job.minute = true
		tell("只剩一分钟，目标是" .. job.who .. "。", 6)
	end
	hud_2 = "剩余时间 " .. mmss(left)
	if wanted() > 0 then
		job.quiet = false
	end
	if job.squad ~= nil then
		job.squad.guardSpawn=true
        job.squad:tick(clock, player, stamp)
        if job.squad.checkLand then CREW.check_land(job.squad,clock) end
    end
    if job.c.chase then
        local state,h=YACHT.chase_status(job,clock,CREW)
        if state=="dead" then on_kill();return end
        if state=="retry" then
            name_off()
            drop_pin(1)
            waypoint(false)
            let_go()
            job.mine,job.ride,job.blip_mark,job.sea,job.dline=nil,nil,nil,nil,nil
            job.tip=nil
            job.seaRetried=true
            phase="travel"
            job.x,job.y,job.z=YACHT.at(job.c,px,py)
            blip_off(job.blip_area)
            job.blip_area=blip_at(job.x,job.y,job.z)
            waypoint(true)
            sms("快艇位置异常，正在原海域重新安排目标。",6)
            return
        elseif state=="void" then
            clear_job()
            sms("快艇无法定位，委托取消，不计失败。",8)
            return
        elseif state=="invalid" then
            drop_pin(1)
            job.blip_mark=nil
            job.tip=nil
            hud_1="正在重新定位快艇"
            return
        elseif state=="waiting" then
            hud_1="前往标记区域"
            return
        end
        if job.target~=h then
            phase="hunt"
            log(string.format("chase acquired file=%d distance=%.1f xyz=%.1f %.1f %.1f",job.index,flat(job.x,job.y),job.x,job.y,job.z))
            lock_on(h)
        elseif not job.pins[1] then job.blip_mark=pin_actor(1,h) end
        if not job.blip_mark then
            job.tip=string.format("快艇在%s，约 %d 米",compass(job.x-px,job.y-py),math.floor(flat(job.x,job.y)/10)*10)
        else job.tip=nil end
        hunt_watch()
    elseif job.c.kind=="zombie" then
		tick_outbreak()
	elseif job.c.kind == "snipe" and OPS.nest(job, player, px, py, pz, clock) then
		phase, hud_1 = "hunt", job.hud     -- no mark yet: the nest comes first
	elseif phase == "travel" then
		tick_travel()
	elseif job.target == nil then
		hunt_search()
	else
		hunt_watch()
	end
end
local function name_for(c)
	local list, who = c.her and FIRST_F or FIRST, nil
	for _ = 1, 6 do
		who = list[math.random(#list)] .. "·" .. LAST[math.random(#LAST)]
		if who ~= (last and last.who) and who ~= (job and job.who) then
			break
		end
	end
	return who
end
local function make_offer(i)
	local c = CONTRACTS[i]
	local _,unit,count=offersBoard.pick(c.category)
	if not unit then return nil end
	if not spawning() then
		if c.kind=="zombie" then return nil end
		count=1
	end
    local x,y,z,source=SITES.pick(c,px,py,pz,N,YACHT.at)
    if not x then
        log("site unavailable category="..c.category.." file="..i)
        return nil
    end
    log(string.format("site file=%d source=%s distance=%.1f point=%.1f %.1f %.1f",i,source,flat(x,y),x,y,z))
    return {
        provisional=source=="landmark",
		index = i, c = c, x = x, y = y, z = z,
		who = if c.kind=="zombie" then count.." 只丧尸" else name_for(c),
        pay=unit*count,count=count,replay=false,
		where = string.format("%d 米 %s", math.floor(flat(x, y) / 10 + 0.5) * 10, string.upper(compass(x - px, y - py))),
	}
end
local function take_job(o)
	job = {
        provisional=o.provisional,
		count=o.count,
		index = o.index, c = o.c, x = o.x, y = o.y, z = o.z, who = o.who, pay = o.pay, where = o.where,
		started = clock, deadline = clock + o.c.minutes * 60,
		quiet = wanted() == 0, fast = false, relocks = 0, notes = {},
		driver = math.random(100) <= o.c.driver, spin = math.random() * math.pi,
		alarm = false, warned = false, found = false, bodies = {}, sus = 0,
	}
	notifyJob(true)
	job.nest_pick = function(nx, ny, nz)
		return nest_pick(nx, ny, nz)
	end
	phase = "travel"
	job.blip_area = blip_at(job.x, job.y, job.z)
	waypoint(true)
	if o.c.kind=="zombie" then
        outbreak.begin_evacuation(job,clock,player,CREW,N)
		sms("《生化泄露》前往标记区域，击杀全部 "..o.count.." 只丧尸。完成后支付 "..money(o.pay).."。",8)
	end
	log(string.format("contract accepted: %s, %s, %s, %d minutes, %s", o.who, string.lower(o.c.code), money(o.pay),
		o.c.minutes, string.lower(o.where)))
end
local function where_now()
    if not job then return "" end
    if job.kills then
        for _,e in ipairs(job.squad.list) do
            if e.h and e.focus and not e.down and CREW.exists(e.h) and not CREW.dead(e.h) then
                local x,y,z=CREW.pos(e.h)
                if x then
                    route_ask(string.format("%.2f %.2f %.2f",x,y,z))
                    job.way=true
                    return "已请求导航"
                end
            end
        end
        waypoint(false)
        return "正在定位目标"
    end
    if job.c.chase and job.sea and job.sea.badAt then return "正在重新定位目标" end
    if job.target and phase=="hunt" then
        if not exists(job.target) or dead(job.target) then return "正在定位目标" end
        local x,y,z=CREW.pos(job.target)
        if not x or (job.c.chase and not YACHT.surface_position(x,y,z)) then return "正在定位目标" end
        job.pinAt=0
        job.where=string.format("%d 米 %s",math.floor(flat(x,y)),compass(x-px,y-py))
        return "目标在"..job.where
    end
    if phase=="travel" then
        waypoint(true)
        return "已请求导航"
    end
    return job.target and "目标已标记" or "正在定位目标"
end
local function phone_look()
	local ok1, task = pcall(N, "PED::IS_PED_RUNNING_MOBILE_PHONE_TASK", "h,b->b", player, false)
	local ok2, state = pcall(N, "MOBILE::_GET_MOBILE_PHONE_STATE_FOR_PED", "h->i32", player)
	if not ok1 or not ok2 or type(state) ~= "number" then
        phone.fails+=1
        phone.out=false
        if phone.fails==5 then log("phone state unavailable; input suspended") end
        return
    end
	phone.fails = 0
	local ok3, foot = pcall(N, "PED::IS_PED_ON_FOOT", "h->b", player)
	phone.veh = not ok3 or not yes(foot)
    -- Match shared.cs. Require positive on-foot and negative vehicle results
    -- for every seat, including when stopped. No speed-based exception.
    local ok4,inside=pcall(N,"PED::IS_PED_IN_ANY_VEHICLE","h,b,b,b->b",player,false,false,true)
    phone.car=ok4 and yes(inside)
    phone.task=yes(task)
    phone.validMode=ok3 and ok4 and (inside==false or inside==0)
	if state~=-1 or not phone.task or phone.car or phone.veh then phone.recoverHand=nil end
    local out = (state>=0 and (task==true or (phone.veh and state==9))) or phone.recoverHand~=nil
	if state ~= phone.state or out ~= phone.out then
		if CONFIG.debug and phone.said < 30 then
			phone.said += 1
			log("the game's phone is " .. (out and "out" or "away") .. " (state " .. state
				.. (task == true and "" or ", no phone task") .. (phone.veh and ", in a vehicle)" or ")"))
		end
		phone.state, phone.out = state, out
	end
end
local function phone_find()
	phone.ent = nil
	local okm, model = pcall(N, "MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED", "h->u32", player)
	for _, name in { "ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND", "ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND" } do
		local ok, e = pcall(N, name, "h->h", player)
		if ok and e and vise.native.handle_valid(e) then
			local ok2, m = pcall(N, "ENTITY::GET_ENTITY_MODEL", "h->u32", e)
			if ok2 and okm and m == model and type(m) == "number" and m ~= 0 then
				phone.ent = e
				return
			end
		end
	end
	if app ~= nil then
		phone.tries += 1
		if phone.tries == 20 and not phone.told then
			phone.told = true
			log("the game does not say which entity your phone is: the app cannot be put on its screen")
		end
	end
end
local SCREEN
do
	local ok, lib = pcall(require, "contractor_screen")
	if not ok or type(lib) ~= "table" or not lib.init({ CONFIG = CONFIG, CONTRACTS = CONTRACTS, MAIN = MAIN, JOB = JOB,
		STEP = STEP, RANK = RANK, KEYS = KEYS, MORE = MORE, money = money, clean = clean, closed = closed, is_open = is_open, pay_of = pay_of, log = log }) then
		vise.log(TAG .. "scripts\\lib\\contractor_screen.luau or contractor_font.luau is missing or broken; mod idle")
		return
	end
	SCREEN = lib
end
local function screen_state()
	return { app = app, job = job, save = save, phase = phase, clock = clock, tick = tick, phone = phone, last = last,
		spawn = spawning() }
end
local function compose()
	SCREEN.compose(screen_state())
	dirty = false
end
local function real_step()
	SCREEN.step(screen_state())
end
local real_end = SCREEN.stop
local function mark_track()
    if not job or not job.pins or phase~="hunt" or clock<(job.pinAt or 0) then return end
    job.pinAt=clock+0.5
    for i,pin in pairs(job.pins) do
        if not exists(pin.h) or dead(pin.h) then continue end
        local x,y,z=CREW.pos(pin.h)
        if not x or (job.c.chase and not YACHT.surface_position(x,y,z)) then continue end
        local state=CREW.repair_marker(pin,clock,N,blip_on,blip_off,x,y,z)
        if i==1 then job.blip_mark=pin.blip end
        if not pin.lastState or (state~=pin.lastState and clock>=(pin.logAt or 0)) then
            log(string.format("target pin %d %s xyz=%.1f %.1f %.1f",i,state,x,y,z))
            pin.lastState,pin.logAt=state,clock+5
        end
    end
end
local function hud_draw()
	if hud_title ~= nil and CONFIG.hud and app == nil then
		local x, y = CONFIG.hud_x, CONFIG.hud_y
		vise.ui.draw_rect(x, y, 380, 70, 0.016, 0.024, 0.02, 0.86, 3.0)
		vise.ui.draw_rect(x, y, 3, 70, 0.0, 0.88, 0.43, 0.95, 0)
		vise.ui.draw_text(x + 14, y + 8, hud_title, 0.0, 0.88, 0.43, 1.0)
		vise.ui.draw_text(x + 14, y + 28, hud_1, 0.86, 0.91, 0.88, 1.0)
		vise.ui.draw_text(x + 14, y + 46, hud_2, 0.45, 0.55, 0.49, 1.0)
		local sus = job and job.sus or 0
		if sus > 0.02 then
			local hot = sus >= 0.5
			vise.ui.draw_rect(x, y + 72, 380, 22, 0.016, 0.024, 0.02, 0.86, 3.0)
			vise.ui.draw_text(x + 14, y + 75, disguise ~= "none" and disguise ~= "civilian" and "伪装可疑度" or "可疑度",
				hot and 0.95 or 0.86, hot and 0.25 or 0.91, hot and 0.2 or 0.88, 1.0)
			vise.ui.draw_rect(x + 200, y + 80, 166, 8, 0.2, 0.22, 0.21, 0.9, 0)
			vise.ui.draw_rect(x + 200, y + 80, 166 * sus, 8, hot and 0.95 or 0.95, hot and 0.25 or 0.75, hot and 0.2 or 0.2, 1.0, 0)
		end
	end
end
local prompt = { id = nil, bad = 0, at = 0 }
local function U(name, sig, ...)
	return pcall(N, "HUD::_UI_PROMPT_" .. name, sig, ...)
end
local function game_prompt(on)
	if prompt.id ~= nil then
		if on and tick % 60 ~= 0 then
			return
		end
		local ok, valid = U("IS_VALID", "i32->b", prompt.id)
		valid = ok and valid == true
		if on and valid then
			return
		end
		if valid then
			U("DELETE", "i32->", prompt.id)
		end
		prompt.id = nil
	end
	local ctl = KEYS.control(CONFIG.prompt_control)
	if not on or ctl == nil or prompt.bad > 2 or tick < prompt.at then
		return
	end
	prompt.at = tick + 60
	local label = vise.joaat("INTERACT_GREET")
	local ok, set = pcall(N, "VISE::_SET_TEXT_LABEL", "u32,buf->b", label, cstr(CONFIG.app_name))
	if not ok or set ~= true then
		prompt.bad = 3
		log("the game's prompt could not be given the app's name: no prompt (RB still opens the app)")
		return
	end
	local ok2, id = U("REGISTER_BEGIN", "->i32")
	if ok2 and type(id) == "number" and id ~= 0 then
		U("SET_CONTROL_ACTION", "i32,u32->i32", id, vise.joaat(ctl))
		pcall(N, "HUD::UI_PROMPT_SET_TEXT", "i32,u32->", id, label)
		U("SET_STANDARD_MODE", "i32,i32->", id, 1)
		for _, a in { 14, 17, 18 } do
			U("SET_ATTRIBUTE", "i32,i32,b->", id, a, true)
		end
		U("SET_TYPE", "i32,i32->", id, 18)
		U("SET_VISIBLE", "i32,b->", id, true)
		U("SET_ENABLED", "i32,b->", id, true)
		U("END_REGISTRATION", "i32->", id)
		prompt.id, prompt.bad = id, 0
		if CONFIG.debug and not prompt.said then
			prompt.said = true
			log("the game made the app's prompt (number " .. id .. ")")
		end
	else
		prompt.bad += 1
		if prompt.bad == 3 then
			log("the game made no prompt: none is shown (RB still opens the app)")
		end
	end
	pcall(N, "VISE::_CLEAR_TEXT_LABEL", "u32->b", label)
end
local function app_close(reason)
	if app ~= nil then
		pcall(ListMenu.close)
        pcall(real_end)
        if reason then log("close "..app.page.." reason="..reason) end
        phone.recoverHand,phone.pending=nil,nil
        phone.reopen=clock+0.35
        KEYS.cancel()
		app, dirty = nil, true
	end
end
local function show_page(page, sel)
	local rows, acts = {}, {}
    if page=="home" then page="work" end
    if page=="job" and job and job.target and phase=="hunt" then
        if job.sea and job.sea.badAt then job.where="正在定位目标"
        else where_now() end
    end
    if page=="work" then
        app.groups=offersBoard.choices(SCREEN.GROUPS,spawning())
        for _,group in ipairs(app.groups) do
            table.insert(rows,group.label)
            table.insert(acts,"cat")
        end
        table.insert(rows,"退出")
        table.insert(acts,"bye")
    elseif page=="confirm" then
        rows,acts={"接单并导航","返回"},{"take","back"}
    elseif page=="accepted" then
        rows,acts={"查看委托","关闭"},{"job","bye"}
    else
        rows,acts={"重新导航","放弃委托","关闭"},{"where","abort","bye"}
    end
    local opts={stay_open=true}
    opts.highlight=math.clamp(sel or 1,1,#rows)
    if app.pin ~= nil then
		opts.x, opts.y, opts.z = app.pin[1], app.pin[2], app.pin[3]
	end
	local ok, opened, why = pcall(ListMenu.open, rows, opts)
	if not ok or opened ~= true then
		log("the game's list would not open: " .. tostring(ok and why or opened))
		tell("无名 · 无法打开委托列表，请查看日志。",6)
		app_close()
		return false
	end
    app.allowAt=clock+0.28
    app.page, app.acts, app.sel, app.flash, app.key, app.note = page, acts, opts.highlight, nil, nil, nil
	dirty = true
	return true
end
local function phone_ready()
    return phone.out and (phone.state==9 or (phone.recoverHand~=nil and phone.ent==phone.recoverHand)) and phone.validMode and phone.fails==0
        and not phone.car and not phone.veh
end
local function app_open(request)
    if app or drug_open or not have_pos or clock<(phone.reopen or 0) then return end
    phone_look()
    if request and not phone.car and not phone.veh and phone.validMode and phone.fails==0 then
        -- The home tile may report its click before the phone state and hand
        -- entity agree after a reload. Queue only the open, never a pick.
        phone.pending={owner=player,untilAt=clock+1.2}
    end
    if phone.pending and phone.car then phone.pending=nil end
    if phone.pending and not phone_ready() then return end
    if not phone_ready() then
        if phone.car then
            log("vehicle blocked")
            if clock>=(phone.hintAt or 0) then
                tell("无名 · 请下车后再打开应用。",4)
                phone.hintAt=clock+5
            end
        else
            log("ignored stale open state="..tostring(phone.state))
        end
        phone.reopen=clock+0.5
        return
    end
    phone_find()
    if not phone.ent then
        if phone.pending then return end
        tell("无名 · 请等手机拿稳后再打开应用。",4)
        return
    end
    if save.owed>0 and paying==nil and pay_at==nil then pay_at=clock+1 end
    if phone.recoverHand then log("phone recovered by task and hand") end
    phone.pending=nil
    app={sel=1,owner=player,hand=phone.ent}
	if CONFIG.list_pin and phone.out and phone.ent ~= nil and not phone.veh then
		local ok, x, y, z = pcall(N, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", phone.ent,
			CONFIG.list_dx, 0, CONFIG.list_dz)
		if ok and number3(x, y, z) and not (x == 0 and y == 0 and z == 0) then
			app.pin = { x, y, z }
		end
	end
    show_page(job and "job" or "work")
end
local function app_step(event, row)
	if drug_open then
		app_close()
		return
	end
    if event=="back" then
        if app.page=="confirm" then show_page("work",app.categoryRow) else app_close() end
        return
    elseif event=="picked" then
        if clock<app.allowAt or not SCREEN.attached(app.hand) then
            log("ignored early selection "..app.page)
            return
        end
        local act=app.acts[row]
        if act=="take" and not SCREEN.details_sent() then
            log("ignored selection before details")
            return
        end
        if act=="cat" then
            app.categoryRow=row
            local key=app.groups[row].key
            local i=offersBoard.pick(key)
            local o=i and make_offer(i)
            if not o then
                if key=="zombie" and not spawning() then
                    tell("无名 · 《生化泄露》需要启用 VISE 角色生成。",6)
                else
                    tell("无名 · 指定距离内暂无合适地点，请重新预览。",6)
                end
                show_page("work",row)
            else
                app.offer=o
                log("preview row="..row.." category="..key.." file="..i)
                show_page("confirm",1)
            end
		elseif act == "take" and app.offer ~= nil and job == nil and wanted() > 0 then
			if show_page("confirm", 1) then
                app.note="请先摆脱通缉"
			end
		elseif act == "take" and app.offer ~= nil and job == nil then
			take_job(app.offer)
			if show_page("accepted", 1) then
				app.shut = clock + 4
			end
		elseif act == "job" and job ~= nil then
			show_page("job")
		elseif act == "back" and app.offer ~= nil then
            show_page("work",app.categoryRow)
		elseif act == "where" then
			local note = where_now()
			if show_page("job", row) then
				app.note = note
			end
		elseif act == "abort" and job ~= nil then
			app_close()
			fail_job("你已放弃委托。")
		else
			app_close()
		end
		return
	end
	if not ListMenu.is_open() then
		app_close()
		return
	end
	if (app.page == "job" or app.page == "accepted") and job == nil then
		app_close("job ended")
		return
	end
	if app.page == "accepted" and app.shut ~= nil and clock >= app.shut then
		show_page("job")
		return
	end
	local sel = ListMenu.highlighted()
	if sel ~= app.sel then
		app.sel, app.flash, dirty = sel, nil, true
	end
	if app.flash ~= nil and tick >= app.flash then
		app.flash, dirty = nil, true
	end
	if app.page == "job" and job ~= nil then
		local key = SCREEN.status(screen_state())
		if key ~= app.key then
			app.key, dirty = key, true
		end
	end
end
local function keys()
	local press = KEYS.hit("open_pad") and "the controller" or ((KEYS.hit("open_key") or KEYS.hit("open_key2")) and "a key")
	if phone.out and prompt.id ~= nil then
		local ok, hit = U("IS_JUST_PRESSED", "i32->b", prompt.id)
		if ok and hit == true then
			press = "the prompt"
		end
	end
	if KEYS.busy() or tick < open_ok_at or not press then
		return
	end
	open_ok_at = tick + 10
	if CONFIG.debug and (phone.out or app ~= nil) then
		log((app ~= nil and "closed" or "opened") .. " by " .. tostring(press or "the no-phone key"))
	end
	if app ~= nil then
		app_close()
    elseif press and phone.fails<5 then
        phone_look()
        if phone.out or (phone.task and phone.state==-1 and not phone.veh) then app_open(true) end
    end
end
pcall(vise.events.on, "drug_menu", function(text)
	if type(text) == "string" then
		local kind = string.match(text, "|(%d+)$")
		drug_open = kind ~= nil and kind ~= "0"
	end
end)
local tile = require("contractor_tile").new()
pcall(vise.on_unload, function()
	tile:remove()
end)
load_career()
load_last()
route_ask("off")     -- a satnav path an earlier load of this script left
compose()
log("loaded: " .. standing() .. " The app is on the phone: take it out and choose its tile or press " .. (KEYS.name(KEYS.get("open_pad")) or "its key") .. ". Spawning: "
	.. (spawning() and ("on" .. (CONFIG.spawn_cars and ", cars too" or ", no cars")) or "off (the crowd only)"))
if overlay then
	pcall(vise.ui.on_hud, function()
		local ok, why = pcall(hud_draw)
		if not ok and not draw_failed then
			draw_failed = true
			vise.log(TAG .. "drawing failed: " .. tostring(why))
		end
	end)
end
vise.on_tick(function(dt)
	if not CONFIG.enabled then
		return
	end
	tick += 1
	clock += (type(dt) == "number" and dt > 0 and dt < 1) and dt or 1 / 30
	read_player()
    if job and clock>=notifyAt then notifyJob(true) end
    -- Coalesce same-frame credits and completion into one atomic save.
    -- Never submit a payment until the owed amount is recorded.
    if careerDirty and (not saveRetry or clock>=saveRetry) then
        keep_career()
        saveRetry=careerDirty and clock+2 or nil
    end
    if player==nil then
        phone.pending,phone.recoverHand=nil,nil
        app_close("no player")
        game_prompt(false)
        return
    end
    -- Validate ownership before polling the list. Never carry a pick across
    -- an open/close, a change of protagonist, or the phone going away.
    local priorApp=app
    if app or phone.pending or tick%6==0 then phone_look() end
    if phone.pending then
        local pending=phone.pending
        if pending.owner~=player or drug_open or not have_pos or phone.car or phone.veh
            or not phone.validMode or dead(player) or phone.fails>0 then
            phone.pending,phone.recoverHand=nil,nil
        elseif clock>=pending.untilAt then
            phone.pending,phone.recoverHand=nil,nil
            log("tile expired state="..tostring(phone.state).." task="..tostring(phone.task))
            tell("无名 · 手机尚未就绪，请收起后重新打开。",4)
        elseif phone_ready() then
            app_open()
        elseif phone.state==-1 and phone.task then
            -- Only an explicit open can start this fallback. Validate the
            -- actual phone in hand continuously, then retire it on state 9.
            phone_find()
            if phone.ent then
                phone.recoverHand=phone.ent
                app_open()
            end
        end
    end
    if app then
        if not phone_ready() or app.owner~=player or not have_pos or dead(player) or drug_open then
            app_close("phone away or unavailable")
        else
            if phone.recoverHand or tick%6==0 then phone_find() end
            if phone.ent~=app.hand or not vise.native.handle_valid(app.hand) then app_close("phone changed") end
        end
    end
    if not phone.out then phone.ent,phone.tries=nil,0 end
    local owner=priorApp
    local ok,event,row=true,nil,nil
    if app then ok,event,row=pcall(ListMenu.update) end
    if not ok then app_close("menu error");event=nil end
	local ks = KEYS.step(type(dt) == "number" and dt or 1 / 30)
	if ks == "set" then
		game_prompt(false)
		if app ~= nil and app.page == "controls" then
			show_page("controls", app.sel)
		end
	elseif ks then
		dirty = true
	end
	keys()
	tile:step(type(dt) == "number" and dt or 1 / 30, CONFIG, log, function()
        if app==nil then app_open(true) end
    end)
	mark_track()
	if app and owner==app and clock>=app.allowAt then
        local back,held=pcall(vise.input.is_key_down,0x08)
        if back and held then app_close("backspace") end
    end
    if app and owner==app then
        if event=="picked" then phone_find() end
        if phone.ent~=app.hand then app_close("phone lost before selection")
        else app_step(event,row) end
    end
	game_prompt(CONFIG.game_prompt == true and phone_ready() and app == nil and not drug_open and phone.fails < 5)
	if dirty then
		if not pcall(compose) then app_close("compose failed") end
        dirty=false
	end
	local rendered,problem=true,nil
    if app then rendered,problem=pcall(real_step) end
	if app and (not rendered or not SCREEN.attached(app.hand)) then app_close("no display") end
    if not rendered and not draw_failed then log("FAULT phone "..tostring(problem));draw_failed=true end
	tip_step()
	if clock < slow_at then
		return
	end
	slow_at = clock + 0.2
	if have_pos then CREW.release_bodies(clock,px,py,false) end
	if not careerDirty and pay_at ~= nil and clock >= pay_at then
		pay_at = nil
		pay_start()
	end
	if paying ~= nil then
		pay_watch()
	end
	if job ~= nil and have_pos then
		local started=stamp()
        local ok, e = pcall(tick_job)
        local elapsed=stamp()-started
        if elapsed>10 then log(string.format("timing job=%.1f ms",elapsed)) end
		if not ok then
			vise.log("[Wuming] FAULT " .. tostring(e))
			clear_job()
			sms("委托出现异常，已取消。", 9)
		end
	end
	if app and not job and (app.page=="job" or app.page=="accepted") then app_close("job ended") end
    pcall(YACHT.guide, job, hud_1, hud_2)
end)
vise.on_unload(function(reason)
	if reason ~= "shutdown" then
		pcall(app_close)
		pcall(game_prompt, false)
		pcall(real_end)
		pcall(clear_job)
		pcall(CREW.release_bodies,clock,px,py,true)
		pcall(YACHT.guide)
		if tip_id ~= nil then
			pcall(G.cancel, tip_id)
		end
	end
end)
