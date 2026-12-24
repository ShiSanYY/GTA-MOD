-- Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem. GPL-3.0-only with additional terms. See licenses/.
-- The Contractor app's screen (scripts\contractor.luau): its pages, drawn into the game's phone
-- by the helper plugin (plugins\contractor-helper.bin, the Drug Dealer mod's; "GFX" lines in vise.log, as
-- drug_menu.luau draws its own). Its letters are in contractor_font.luau.
-- After editing, save contractor.luau too so it reloads with this file.
local M = {}

local N = vise.native.call
local GLYPH, GN
do
	local ok, lib = pcall(require, "contractor_font")
	if ok and type(lib) == "table" and type(lib.GLYPH) == "table" and type(lib.GN) == "table" then
		GLYPH, GN = lib.GLYPH, lib.GN
	end
end

-- From the main script (M.init), and what it is doing now (M.compose and M.step).
local CONFIG, CONTRACTS, MAIN, JOB, STEP, RANK, KEYS, MORE
local money, clean, closed, is_open, pay_of, log
local app, job, save, phase, clock, tick, phone, last = nil, nil, nil, "idle", 0, 0, nil, nil
local spawning = false
local bands, gen = {}, 0

function M.init(k)
	CONFIG, CONTRACTS, MAIN, JOB, STEP, RANK, KEYS, MORE = k.CONFIG, k.CONTRACTS, k.MAIN, k.JOB, k.STEP, k.RANK, k.KEYS, k.MORE
	money, clean, closed, is_open, pay_of, log = k.money, k.clean, k.closed, k.is_open, k.pay_of, k.log
	-- The ladder is as tall as the chapters made; a kind whose files all became chapters is not listed.
	local n = 0
	for _, c in CONTRACTS do
		n = math.max(n, c.story or 0)
	end
	M.STORY.planned = n
	for g = #M.GROUPS, 1, -1 do
		if #M.files(M.GROUPS[g].key) == 0 then
			table.remove(M.GROUPS, g)
		end
	end
	return GLYPH ~= nil
end

local function take(S)
	app, job, save, phase, clock, tick, phone, last = S.app, S.job, S.save, S.phase, S.clock, S.tick, S.phone, S.last
	spawning = S.spawn == true
end


-- ---- What is on the display ----------------------------------------------------------------
-- The display is 230 wide and 402 high. A band is a strip of it (y0 to y1) with what is drawn
-- there: boxes { 1, x, y, w, h, r, g, b, a }, lines { 2, x1, y1, x2, y2, r, g, b, a, thick } and
-- texts { 3, x, y, words, r, g, b, a, size } (a letter is 6 wide and 8 high at size 1).
local BG = { 4, 6, 5 }
local INK = { 218, 232, 224 }
local GRN = { 0, 224, 110 }
local OLD = { 44, 150, 92 }
local DIM = { 96, 122, 106 }
local FAINT = { 36, 52, 43 }
local HASH = { 52, 80, 64 }
local RED = { 235, 60, 60 }

local building, ops = nil, nil
local function band(y0, y1)
	ops = {}
	building[#building + 1] = { y0 = y0, y1 = y1, ops = ops }
end
local function B(x, y, w, h, c)
	ops[#ops + 1] = { 1, x, y, w, h, c[1], c[2], c[3], 255 }
end
local function Ln(x1, y1, x2, y2, c, thick)
	ops[#ops + 1] = { 2, x1, y1, x2, y2, c[1], c[2], c[3], 255, thick or 1 }
end
M.GROUPS={
    {key="hit",label="普通暗杀",blurb="击杀目标，方式不限"},
    {key="zombie",label="生化泄露",blurb="击杀全部丧尸，统一结算"},
}
M.STORY={planned=0}
local ICONS = {
	story = {   -- a ladder, its top rung lit
		"..#.......#..",
		"..#+++++++#..",
		"..#.......#..",
		"..#.......#..",
		"..#########..",
		"..#.......#..",
		"..#.......#..",
		"..#########..",
		"..#.......#..",
		"..#.......#..",
		"..#########..",
		"..#.......#..",
		"-------------",
	},
	mansion = {   -- a house with columns
		".............",
		"......#......",
		"....#####....",
		"..#########..",
		"#############",
		".............",
		".#.#.#.#.#.#.",
		".#.#.#.#.#.#.",
		".#.#.###.#.#.",
		".#.#.#+#.#.#.",
		".#.#.#+#.#.#.",
		"#############",
		"-------------",
	},
	yacht = {   -- a superyacht
		".............",
		".............",
		"...+.........",
		"...#.........",
		"..###........",
		"..#-#-#......",
		".########....",
		".#-#-#-#####.",
		"#############",
		"############.",
		".#########...",
		"..-.-.-.-.-..",
		"-.-.-.-.-.-.-",
	},
	hit = {   -- a pistol
		".............",
		".............",
		"..#.......#..",
		".###########r",
		".###########.",
		".#-#-#-#####.",
		".######......",
		".####.#+#....",
		".####..+#....",
		".####.###....",
		"..####.......",
		"..####.......",
		"..####.......",
	},
	quiet = {   -- a knife
		"...........##",
		"..........###",
		".........###.",
		"........###..",
		".......###...",
		"......###....",
		".....###.....",
		"..+.###......",
		"...+##.......",
		"...-++.......",
		"..---.+......",
		".---.........",
		"--...........",
	},
	take = {   -- handcuffs
		".............",
		".............",
		"..-.......-..",
		".###.....###.",
		"#---#...#---#",
		"#...#...#...#",
		"#...#+++#...#",
		"#...#...#...#",
		"#...#...#...#",
		".###.....###.",
		".............",
		".............",
		".............",
	},
	zombie = {
		"....rrrrr....",
		"..rr#####rr..",
		".r#########r.",
		".r#########r.",
		".r##..#..##r.",
		".r#..r#r..#r.",
		".r####.####r.",
		"..r##...##r..",
		"...r#####r...",
		"...r#.#.#r...",
		"...r#.#.#r...",
		"....rrrrr....",
		".............",
	},
	driveby = {   -- a car with a shot from its window
		".............",
		".............",
		".............",
		"...######....",
		"..#-#.-.#....",
		".#--#.--#r+r.",
		"###########r.",
		"#############",
		"#############",
		".-##-...-##-.",
		"..--.....--..",
		".............",
		".............",
	},
	record = {   -- a dossier
		".#######.....",
		".#.....##....",
		".#.....#.#...",
		".#.....####..",
		".#.-----..#..",
		".#........#..",
		".#.-----..#..",
		".#........#..",
		".#.---+++.#..",
		".#........#..",
		".#.--.....#..",
		".##########..",
		".............",
	},
	more = {   -- three dots
		".............",
		".............",
		".............",
		".............",
		".............",
		".##..##..++..",
		".##..##..++..",
		".............",
		".............",
		".............",
		".............",
		".............",
		".............",
	},
	about = {   -- an i in a box
		".###########.",
		"#...........#",
		"#.....+.....#",
		"#...........#",
		"#....##.....#",
		"#.....#.....#",
		"#.....#.....#",
		"#.....#.....#",
		"#....###....#",
		"#...........#",
		".###########.",
		".............",
		".............",
	},
	controls = {   -- a controller
		".............",
		".............",
		".............",
		"..##.....##..",
		".###########.",
		"##+######-###",
		"#+++####-#-##",
		"##+######-###",
		"#############",
		"####.....####",
		"###.......###",
		".#.........#.",
		".............",
	},
}
local PAINT = { ["#"] = INK, ["+"] = GRN, ["-"] = DIM, r = RED }

-- A picture, s screen pixels to its pixel; one colour for all of it when tint is given.
local function icon(x, y, name, s, tint)
	local rows = ICONS[name]
	if rows == nil then
		return
	end
	for r, line in rows do
		local k = 1
		while k <= 13 do
			local ch = string.sub(line, k, k)
			local e = k
			while e < 13 and string.sub(line, e + 1, e + 1) == ch do
				e += 1
			end
			local c = PAINT[ch]
			if c ~= nil then
				B(x + (k - 1) * s, y + (r - 1) * s, (e - k + 1) * s, s, tint or c)
			end
			k = e + 1
		end
	end
end

-- Corner marks round a box, as a viewfinder's.
local function corners(x, y, w, h, c)
	for _, p in { { x, y, 1, 1 }, { x + w, y, -1, 1 }, { x, y + h, 1, -1 }, { x + w, y + h, -1, -1 } } do
		B(p[3] > 0 and p[1] or p[1] - 8, p[4] > 0 and p[2] or p[2] - 2, 8, 2, c)
		B(p[3] > 0 and p[1] or p[1] - 2, p[4] > 0 and p[2] or p[2] - 8, 2, 8, c)
	end
end

local function kind_of(c)
    return c.category
end
-- The files of a kind, in order.
function M.files(key)
	local t = {}
	if not key then return t end
	for i = 1, #CONTRACTS do
		if kind_of(CONTRACTS[i]) == key then
			table.insert(t, i)
		end
	end
	if key == "story" then   -- (the ladder lists the highest chapter first)
		table.sort(t, function(a, b)
			return CONTRACTS[a].story > CONTRACTS[b].story
		end)
	end
	return t
end
-- The row a kind's list opens on: STORY MODE's next chapter (the lowest open one not cut yet; the
-- top once all are cut), else the first.
function M.first(key)
	local pick = nil
	if key == "story" then
		for r, i in M.files(key) do
			if is_open(i) and not closed(i) then
				pick = r
			end
		end
	end
	return pick or 1
end
-- Where file i is: its kind, its place among them, and that kind's row on the home list.
function M.where(i)
	local key = kind_of(CONTRACTS[i])
	if key == "story" then
		return key, table.find(M.files(key), i) or 1, 0
	end
	for g, gr in M.GROUPS do
		if gr.key == key then
			return key, table.find(M.files(key), i) or 1, g
		end
	end
	return key, 1, 1
end
-- Mobile renderer. Text for each visible page stays UTF-8 until it reaches the
-- helper's box renderer. Native list rows keep using the game's own typeface.
local font=require("wuming_font_zh")
local function text(x,y,words,c,scale)
    if #words>0 then
        ops[#ops+1]={3,x,y,words,c[1],c[2],c[3],255,scale or 1}
    end
end
local function job_minutes()
    return math.max(0,math.ceil((job.deadline-clock)/60))
end
local function job_status()
    if job.kills then return "已消灭 "..job.kills.."/"..job.count end
    if phase=="travel" then return "前往现场" end
    if phase=="escape" then return "撤离现场" end
    if job.pair then return job.pair[1] and job.pair[2] and "两人已标记" or "还剩一人" end
    return job.target and "目标已标记" or "正在定位"
end
local function row(y,label,value,c)
    text(12,y,label,DIM)
    text(76,y,value,c or INK)
end
local function option(i,y,label)
    band(y,y+29)
    local on=i==app.sel
    if on then B(7,y+1,216,27,GRN) end
    text(16,y+7,label,on and BG or INK)
end
local function head()
    band(0,68)
    B(12,14,2,35,GRN)
    text(24,16,"无名",INK,2)
    text(133,12,"已完成",DIM)
    text(133,33,tostring(save.hits).." 单",GRN)
    B(10,61,210,1,FAINT)
end
local function work()
    local groups=app.groups
    band(68,102)
    text(12,75,"可接委托",GRN)
    text(175,75,app.sel.."/"..(#groups+1),DIM)
    for i=1,#groups+1 do
        local y=102+(i-1)*35
        band(y,y+35)
        local g=groups[i]
        local on=i==app.sel
        local c=on and BG or INK
        if on then B(7,y+1,216,33,GRN) end
        if g then icon(17,y+11,g.key,1,c) end
        text(43,y+10,g and g.label or "退出",c)
    end
    local g=groups[app.sel]
    band(102+35*(#groups+1),365)
    B(10,250,210,1,FAINT)
    if g then
        icon(102,263,g.key,2)
        text(12,303,g.blurb,INK)
        text(12,329,"选择后查看详情",DIM)
    else
        text(12,302,"关闭应用",DIM)
    end
end
local function details()
    local preview=app.page=="confirm"
    local accepted=app.page=="accepted"
    local o=preview and app.offer or job
    local c=o.c
    local zombie=c.kind=="zombie"
    band(68,117)
    text(12,75,preview and "委托详情" or (accepted and "已接单" or "执行中"),GRN)
    text(12,97,c.title,INK)
    band(117,187)
    row(121,"目标",o.count==2 and "两名目标" or o.who)
    row(143,"方位",o.where)
    row(165,"报酬",money(o.pay),GRN)
    band(187,274)
    if preview then
        row(189,"时限",c.minutes.." 分钟")
        if zombie then
            row(211,"要求","击杀全部丧尸")
            row(233,"结算","全灭后支付")
        else
            row(211,"保镖",(c.guards or 0).." 人")
            row(233,"防护",c.armour>0 and "有防弹衣" or "无防弹衣")
        end
        if app.note then text(12,256,app.note,RED)
        elseif not zombie then text(12,256,"方式不限",GRN)
        else text(12,256,"每只 "..money(c.pay),GRN) end
    else
        row(189,"剩余",job_minutes().." 分钟")
        row(211,"进度",job_status(),GRN)
        if job.dline then row(233,"保镖",job.dline,job.dline_c==2 and RED or DIM) end
        if accepted then text(12,256,"已标记任务区域",GRN)
        elseif app.note then text(12,256,app.note,GRN) end
    end
    local labels=preview and {"接单并导航","返回"} or (accepted and {"查看委托","关闭"} or {"重新导航","放弃委托","关闭"})
    for i=1,3 do option(i,274+29*(i-1),labels[i] or "") end
    band(361,365)
end
local function compose()
    building={}
    if app then
        head()
        if app.page=="work" then work() else details() end
        band(365,402)
        B(10,366,210,1,FAINT)
        row(375,save.owed>0 and "待付" or "累计",money(save.owed>0 and save.owed or save.earned),GRN)
    end
    bands,building,ops=building,nil,nil
    gen+=1
end

-- ---- Drawn into the phone's own display (the Drug Dealer mod's helper plugin) --------------
-- A surface is put on the phone and the helper plugin draws into it, asked as drug_menu.luau
-- asks ("GFX" lines in vise.log). It keeps what was drawn: only changed bands are sent.
local rt = { id = -1, ent = nil, was = -1, fail = 0, queue = {}, at = 1, wait = 0, live = false, painted = {}, gen = -1 }
local DOT = string.format("%04X%04X", math.floor(65535 / 230 + 0.5), math.floor(65535 / 402 + 0.5))

local function gfx(s)
	vise.log("drug_menu: GFX " .. s)
end

local function rt_put(e, id)
	pcall(N, "GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY", "h,i32,i32->i32", e, 0, id)
end

-- Gives the display back: the game's own surface on the phone again, then ours released.
local Picture=require("wuming_picture")
local function real_end()
    Picture.close()
    rt.whole,rt.nextBand=nil,nil
	if rt.id < 0 then
		return
	end
	gfx("X")
	if rt.was > 0 and rt.ent ~= nil and vise.native.handle_valid(rt.ent) then
		rt_put(rt.ent, rt.was)
	end
	pcall(N, "GRAPHICS::_DEALLOCATE_RENDER_TARGET", "i32->", rt.id)
	rt.id, rt.ent, rt.at, rt.wait, rt.live, rt.gen = -1, nil, 1, 0, false, -1
	table.clear(rt.queue)
	table.clear(rt.painted)
end

local function hexbox(x, y, w, h, r, g, b, a)
	if x < 0 then
		w += x
		x = 0
	end
	if y < 0 then
		h += y
		y = 0
	end
	w, h = math.min(w, 230 - x), math.min(h, 402 - y)
	if w <= 0 or h <= 0 then
		return nil
	end
	return string.format("%03X%03X%03X%03X%02X%02X%02X%02X", math.floor(x / 230 * 4095 + 0.5),
		math.floor(y / 402 * 4095 + 0.5), math.floor(w / 230 * 4095 + 0.5), math.floor(h / 402 * 4095 + 0.5), r, g, b, a)
end

-- A band as the plugin takes it: its ground, then boxes (20 hex digits each) and texts
-- ("T", where, a dot's size, the colour, the words).
local function paint_band(bd,emit)
    emit(0, bd.y0, 230, bd.y1 - bd.y0, BG[1], BG[2], BG[3], 255)
	for _, o in bd.ops do
		local kind = o[1]
		if kind == 1 then
			emit(o[2], o[3], o[4], o[5], o[6], o[7], o[8], o[9])
		elseif kind == 2 then
			-- A row of square dabs.
			local t = o[10]
			local dx, dy = o[4] - o[2], o[5] - o[3]
			local n = math.max(1, math.ceil(math.max(math.abs(dx), math.abs(dy)) / t))
			for i = 0, n do
				emit(o[2] + dx * i / n - t / 2, o[3] + dy * i / n - t / 2, t, t, o[6], o[7], o[8], o[9])
			end
        else
            local x,y,words,k=o[2],o[3],o[4],o[9]
            for ch in string.gmatch(words,"[%z\1-\127\194-\244][\128-\191]*") do
                local code=string.byte(ch)
                local wide=code>127
                local gl=if wide then font[ch] else GLYPH[code-31]
                assert(gl,"font missing "..ch)
                for j=1,#gl,4 do
                    emit(x+gl[j]*k,y+(gl[j+1]+(wide and 0 or 4))*k,gl[j+2]*k,gl[j+3]*k,o[5],o[6],o[7],o[8])
                end
                x+=(wide and 16 or 6)*k
            end
        end
	end
end
local function band_items(bd)
    local items={}
    paint_band(bd,function(...)
        local item=hexbox(...)
        if item then table.insert(items,item) end
    end)
    return items
end

-- Queues them in lists ("B" to "E") of at most 320 boxes (the game takes 400 a frame): boxes
-- ten to a line, each text a line.
local function real_queue(items)
	local q = rt.queue
	local n, row = 0, nil
	local function flush()
		if row ~= nil and #row > 1 then
			q[#q + 1] = table.concat(row)
		end
		row = { "R " }
	end
	for _, s in items do
		local text = string.byte(s) == 84   -- "T"
		local m = 1
		if text then
			m = 0
			for p = 25, #s do
				m += GN[string.byte(s, p) - 31] or 0
			end
		end
		if row == nil or n + m > 320 then
			if row ~= nil then
				flush()
				q[#q + 1] = "E"
			end
			q[#q + 1] = "B " .. rt.id .. " 0 -1 -1 1"
			q[#q + 1] = "P 0 FEE7DFDA875924C4 0000000082079169 0.5 0.5 0.5 0.5"
			n, row = 0, { "R " }
		end
		n += m
		if text then
			flush()
			q[#q + 1] = "T " .. string.sub(s, 2)
		else
			row[#row + 1] = s
			if #row > 10 then
				flush()
			end
		end
	end
	if row ~= nil then
		flush()
		q[#q + 1] = "E"
	end
end

-- Every tick. App open and phone in hand: the surface on the phone and the page on it.
-- Otherwise the phone's own screen is given back.
function M.picture(surface,upload)
    return Picture.page(surface,bands,gen,paint_band,BG,upload)
end
local function real_step()
    local show=app~=nil and rt.fail<2 and phone.out and phone.ent~=nil and not phone.veh and not phone.car
	if not show then
		real_end()
		return
	end
	if rt.id < 0 then
		local ok, id = pcall(N, "GRAPHICS::_ALLOCATE_RENDER_TARGET", "i32,i32,i32,b->i32", 690, 1206, 28, false)
		if not ok or type(id) ~= "number" or id < 0 then
			rt.fail += 1
			log("the game gave no surface for the phone's screen (" .. tostring(id) .. ")")
			return
		end
		rt.id = id
	end
	if rt.ent ~= phone.ent then
		local ok, was = pcall(N, "HUD::_GET_ENTITY_RENDER_TARGET_ID", "h,i32->i32", phone.ent, 0)
		rt.was = (ok and type(was) == "number" and was ~= rt.id) and was or -1
		rt_put(phone.ent, rt.id)
		rt.ent, rt.gen, rt.sent = phone.ent, -1, clock
		table.clear(rt.painted)
		if CONFIG.debug then
			log("the app is on the phone's screen (surface " .. rt.id .. ", the phone's own was " .. rt.was
				.. "); the helper plugin draws it. A blank screen means it is not loaded (contractor-pay.log says which helper is used)")
		end
	end
	-- The plugin stops listening after 20 s without a word: the bottom strip again now and then.
	if clock - (rt.sent or clock) > 8 and rt.at > #rt.queue and not rt.live then
		rt.painted[#bands] = nil
		rt.gen = -1
	end
	if rt.wait > 0 then
		rt.wait -= 1
		return
	end
	local q = rt.queue
	if rt.at <= #q then
		-- Twelve lines a tick (the log takes sixteen). A list is drawn from its "E" on.
		for _ = 1, 12 do
			local s = q[rt.at]
			if s == nil then
				break
			end
			rt.at += 1
			gfx(s)
			if s == "E" then
				rt.wait, rt.live, rt.sent = 2, true, clock
				break
			end
		end
	elseif rt.live then
		gfx("X")
		rt.live = false
    else
        if gen~=rt.gen or tick%900==0 then
            if tick%900==0 then table.clear(rt.painted) end
            local full=M.picture(rt.id,vise.gameui and vise.gameui.picture_rgba)
            if full==true then return end
            rt.whole=full~=nil
            if full then
                rt.gen,rt.nextBand,rt.queue,rt.at=gen,nil,full,1
                return
            end
            rt.gen,rt.nextBand=gen,1
            for i=#bands+1,#rt.painted do rt.painted[i]=nil end
        end
        -- Chinese characters take many boxes. Encode at most one changed band
        -- per tick, and compare the compact drawing commands before expanding.
        while rt.nextBand and rt.nextBand<=#bands do
            local i=rt.nextBand
            local bd=bands[i]
            rt.nextBand+=1
            local parts={tostring(bd.y0),tostring(bd.y1)}
            for _,op in ipairs(bd.ops) do table.insert(parts,table.concat(op,"|")) end
            local sig=table.concat(parts,";")
            if rt.painted[i]~=sig then
                table.clear(q)
                rt.at=1
                real_queue(band_items(bd))
                rt.painted[i]=sig
                break
            end
        end
    end
end

-- ---- For the main script ----------------------------------------------------------------------
function M.compose(S)
	take(S)
	compose()
end
function M.step(S)
	take(S)
    if app and phone.out then KEYS.guard(true) end
	real_step()
end
M.stop = real_end
function M.attached(ent)
    return rt.id>=0 and rt.ent==ent
end
function M.details_sent()
    if rt.whole then return rt.gen==gen and rt.at>#rt.queue and not rt.live end
    -- Bands 1-4 include the job title, pay, location and objective.
    return rt.gen==gen and rt.nextBand~=nil and
        (rt.nextBand>5 or (rt.nextBand==5 and rt.at>#rt.queue and not rt.live))
end
-- The words on the display, in order (for the offline tests).
function M.words()
	local t = {}
	for _, b in bands do
		
		for _, o in b.ops do
			if o[1] == 3 then
				for ch in string.gmatch(o[4],"[%z\1-\127\194-\244][\128-\191]*") do
                    assert(string.byte(ch)<128 or font[ch],"missing "..ch)
                end
                table.insert(t, o[4])
			end
		end
	end
	return table.concat(t, " | ")
end
function M.status(S)
	take(S)
	return job_status() .. job_minutes() .. tostring(job.dline)
end

return M
