-- Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem. GPL-3.0-only with additional terms. See licenses/.
-- The Contractor's files (scripts\contractor.luau): the ten in order, then the side work.
-- After editing, save contractor.luau too so it reloads with them. Its CONFIG is in that file.
-- The files, in the order they open. pay: dollars, for a Silent Assassin (other ratings earn a
-- share of it: lib\contractor_rank.luau); the big money is only in the last, hardest files.
-- far: metres to the area. minutes: the time limit. armour: 0 to 100. heat: the wanted level
-- the kill brings (0 to 5; the police stay on you until you lose it). driver: of 100
-- marks, how many are looked for in a car. note: two lines of capitals, 35 letters at most.
-- guards: the bodyguards with the mark (0 to 4). look: what the mark looks like ("plain",
-- "suit", "rich", "night", "cartel", "guard"), detail: who guards them ("security", "escort",
-- "cartel"); the people are in contractor_crew.luau. Both need spawning (contractor.luau's
-- CONFIG.spawn); without it the mark is someone from the crowd and nobody guards them.
-- Horizontal distance from the player at preview. Fixed scenes use their own entrance.
local HIT={800,2500}
local SNIPE={1200,3500}
local OUTBREAK={1000,3000}
local CONTRACTS = {
	{ code = "THE DEBTOR", guards = 0, look = "plain", pay = 1000, far = HIT, minutes = 12, armour = 0, heat = 0, driver = 0,
		note = { "OWES THE WRONG PEOPLE.", "ALONE. NOBODY WILL LOOK FOR HIM." } },
	{ code = "THE WITNESS", guards = 0, look = "plain", pay = 2000, far = HIT, minutes = 11, armour = 0, heat = 2, driver = 0,
		note = { "SAW WHAT HE SHOULD NOT HAVE.", "A PATROL IS NEVER FAR AWAY." } },
	{ code = "THE COURIER", guards = 1, look = "plain", detail = "escort", pay = 3000, far = HIT, minutes = 10, armour = 0, heat = 2, driver = 70,
		note = { "CARRIES FOR A RIVAL OUTFIT.", "NEVER LEAVES THE CAR FOR LONG." } },
	{ code = "THE BROKER", guards = 1, look = "suit", detail = "security", pay = 5000, far = HIT, minutes = 10, armour = 25, heat = 3, driver = 0,
		note = { "SELLS NAMES TO THE HIGHEST BID.", "WEARS A VEST UNDER THE SUIT." } },
	{ code = "THE ENFORCER", guards = 2, look = "plain", detail = "cartel", pay = 8000, far = HIT, minutes = 9, armour = 50, heat = 3, driver = 20,
		note = { "COLLECTS FOR THE DOCKS.", "HAS BEEN SHOT BEFORE. IT SHOWS." } },
	{ code = "THE INFORMANT", guards = 2, look = "suit", detail = "escort", pay = 13000, far = HIT, minutes = 9, armour = 25, heat = 4, driver = 0,
		note = { "TALKS TO A FEDERAL HANDLER.", "THEY ANSWER FAST WHEN HE DROPS." } },
	{ code = "THE LIEUTENANT", guards = 2, look = "cartel", detail = "cartel", pay = 20000, far = HIT, minutes = 8, armour = 75, heat = 4, driver = 40,
		note = { "SECOND IN A CARTEL CELL.", "ARMOURED. RARELY ON FOOT." } },
	{ code = "THE JUDGE", guards = 3, look = "suit", detail = "security", pay = 40000, far = HIT, minutes = 8, armour = 50, heat = 5, driver = 0,
		note = { "BOUGHT, AND THEN BOUGHT AGAIN.", "THE CITY WILL TURN OUT FOR HIM." } },
	{ code = "THE KINGPIN", guards = 3, look = "rich", detail = "cartel", pay = 75000, far = HIT, minutes = 7, armour = 100, heat = 5, driver = 50,
		note = { "RUNS HALF THE COAST.", "FULL PLATE. ALWAYS MOVING." } },
	{ code = "THE ARCHITECT", guards = 3, look = "rich", detail = "escort", pay = 150000, far = HIT, minutes = 7, armour = 100, heat = 5, driver = 30,
		note = { "BUILT THE MACHINE THAT OWNS YOU.", "EVERY BADGE IN THE STATE ANSWERS." } },
}
local MAIN = #CONTRACTS

-- The other kinds of work, each on its own page in the app. kind "quiet": the kill must go unseen (the
-- mark fights or runs, or any police: it is off). kind "take": the mark is wanted alive, made
-- to give up at gunpoint and driven to a meet, where a car waits. kind "snipe": a long shot:
-- you get up high near the marked area first (a rooftop, a balcony, a parking deck), the mark
-- is picked only then, walking the street below or, with car = true, coming past in a
-- convertible or another expensive car, and the kill counts only from up there (its rules are
-- in lib\contractor_snipe.luau). kind "driveby": the mark is always on the road, and the kill
-- counts only while you are in a car (on foot, the contract fails). kind "yacht": a party on a
-- party on a superyacht out at sea (lib\contractor_yacht.luau): spot = where (1 off South Beach,
-- 2 off Ocean Beach, 3 South Vice Bay), yacht = 1 a Calder Dibnah, 2 a Calder Yakuruna, guards =
-- the mark's bodyguards, posts = security round the decks, guests = the party, her = the mark is
-- a woman (in formal wear; a man is in a suit); heat 0 (unseen, nobody knows you were there),
-- loud = the wanted level when you go loud. With chase = true, a speedboat chase instead: the
-- mark at the wheel of a speedboat with a bodyguard (guards = all the security), escorts = boats
-- of security behind (1-2, two in each); heat as any hit. after: opens once that
-- many files are closed. Each can be taken again. The game's list holds 12 rows: 11 of a kind
-- at most.
for _, c in {
	{ code = "THE SLEEPER", kind = "quiet", after = 0, guards = 0, look = "guard", pay = 2000, far = HIT, minutes = 12, armour = 0,
		heat = 0, driver = 0, note = { "A NIGHT GUARD WHO SAW TOO MUCH.", "NOBODY CAN SEE YOU DO IT." } },
	{ code = "THE ACCOUNTANT", kind = "take", after = 2, guards = 0, look = "suit", pay = 4000, far = HIT, minutes = 18, armour = 0,
		heat = 0, driver = 0, note = { "KEEPS THE BOOKS FOR A RIVAL.", "THEY WANT HIM BREATHING." } },
	{ code = "THE CONFESSOR", kind = "quiet", after = 4, guards = 1, look = "plain", detail = "escort", pay = 7000, far = HIT, minutes = 11, armour = 25,
		heat = 0, driver = 0, note = { "HEARS SECRETS. SELLS THEM.", "NO NOISE. NO POLICE. NO WITNESS." } },
	{ code = "THE NEPHEW", kind = "take", after = 5, guards = 1, look = "night", detail = "escort", pay = 10000, far = HIT, minutes = 18, armour = 0,
		heat = 0, driver = 0, note = { "THE BOSS'S NEPHEW. LEVERAGE.", "ALIVE, OR YOU ARE NOT PAID." } },
	{ code = "THE CHEMIST", kind = "quiet", after = 7, guards = 2, look = "plain", detail = "cartel", pay = 16000, far = HIT, minutes = 10, armour = 50,
		heat = 0, driver = 0, note = { "COOKS FOR THREE CREWS.", "IF HE SEES YOU, HE RUNS." } },
	{ code = "THE BANKER", kind = "take", after = 9, guards = 2, look = "suit", detail = "security", pay = 30000, far = HIT, minutes = 18, armour = 0,
		heat = 0, driver = 0, note = { "MOVES THE MONEY. KNOWS WHERE.", "THE CLIENT HAS QUESTIONS FOR HIM." } },
	{ code = "THE COLUMNIST", kind = "snipe", after = 1, guards = 0, look = "plain", pay = 2500, far = SNIPE, minutes = 15, armour = 0,
		heat = 2, driver = 0, note = { "PRINTS WHAT HE IS PAID NOT TO.", "FROM A ROOFTOP. HE WALKS PAST." } },
	{ code = "THE PLAYBOY", kind = "snipe", car = true, after = 3, guards = 0, look = "rich", pay = 5000, far = SNIPE, minutes = 15,
		armour = 0, heat = 2, driver = 0, note = { "SPENDS A RIVAL'S MONEY. LOUDLY.", "ROOFTOP. HE DRIVES PAST, TOP DOWN." } },
	{ code = "THE SENATOR", kind = "snipe", after = 6, guards = 2, look = "suit", detail = "security", pay = 14000, far = SNIPE, minutes = 14, armour = 25,
		heat = 4, driver = 0, note = { "VOTES THE WAY HE IS TOLD. NOT OURS.", "ONE SHOT FROM HIGH UP. THEN RUN." } },
	{ code = "THE HEIR", kind = "snipe", car = true, after = 8, guards = 0, look = "night", pay = 25000, far = SNIPE, minutes = 14,
		armour = 0, heat = 4, driver = 0, note = { "INHERITS THE COAST NEXT MONTH.", "ROOFTOP. A FAST CAR, COMING PAST." } },
	{ code = "THE PROMOTER", kind = "driveby", after = 2, guards = 0, look = "night", pay = 3500, far = HIT, minutes = 12,
		armour = 0, heat = 2, driver = 100, note = { "OWES A CLUB OWNER. DRIVES LIKE IT.", "FROM A CAR. NEVER ON FOOT." } },
	{ code = "THE RUNNER", kind = "driveby", after = 5, guards = 0, look = "cartel", pay = 11000, far = HIT, minutes = 11,
		armour = 50, heat = 3, driver = 100, note = { "MOVES PRODUCT UP THE COAST ROAD.", "ARMOURED. PULL UP BESIDE HIM." } },
	{ code = "THE CAPTAIN", kind = "driveby", after = 8, guards = 0, look = "suit", pay = 26000, far = HIT, minutes = 10,
		armour = 75, heat = 5, driver = 100, note = { "A PRECINCT ON HIS PAYROLL.", "FROM THE CAR. EVERY BADGE FOLLOWS." } },
	{ code = "THE FINANCIER", kind = "yacht", after = 3, spot = 1, yacht = 1, guards = 2, posts = 2, guests = 8,
		look = "suit", detail = "security", pay = 14000, far = { 0, 0 }, minutes = 20, armour = 25, heat = 0, loud = 5, driver = 0,
		note = { "TOASTS A DEAL OFF SOUTH BEACH.", "THE ONLY ONE ABOARD IN A SUIT." } },
	{ code = "THE SMUGGLER", kind = "yacht", chase = true, after = 4, spot = 1, escorts = 1, guards = 3, look = "cartel",
		detail = "cartel", pay = 18000, far = { 0, 0 }, minutes = 15, armour = 25, heat = 3, driver = 0,
		note = { "RUNS PRODUCT ON A 700 GT.", "A BOAT OF GUNS BEHIND HIM." } },
	{ code = "THE PRODUCER", kind = "yacht", after = 6, spot = 2, yacht = 2, guards = 2, posts = 3, guests = 10,
		her = true, look = "suit", detail = "escort", pay = 35000, far = { 0, 0 }, minutes = 20, armour = 50, heat = 0, loud = 5,
		driver = 0, note = { "HER YACHT PARTY, OFF OCEAN BEACH.", "THE ONLY ONE NOT IN SWIMWEAR." } },
	{ code = "THE SPEEDSTER", kind = "yacht", chase = true, after = 7, spot = 2, escorts = 2, guards = 5, look = "rich",
		detail = "security", pay = 45000, far = { 0, 0 }, minutes = 15, armour = 50, heat = 4, driver = 0,
		note = { "RACES DADDY'S MONEY ROUND THE BAY.", "TWO BOATS OF SECURITY CHASE YOU." } },
	{ code = "THE OLIGARCH", kind = "yacht", after = 9, spot = 3, yacht = 2, guards = 3, posts = 4, guests = 12,
		look = "suit", detail = "security", pay = 100000, far = { 0, 0 }, minutes = 20, armour = 75, heat = 0, loud = 5, driver = 0,
		note = { "HIS SUPERYACHT, IN SOUTH VICE BAY.", "GO LOUD AND THE WHOLE STATE COMES." } },
	-- barge = true: a party barge on the waterways (lib\contractor_barge.luau): at = where it is put
	-- on the water, hd = the way it points, cars = supercars on its deck (5 at most), guards = the
	-- mark's bodyguards, posts = guards round the deck, guests = the girls; beast = false for no
	-- animal. The boots of the cars hold product. heat 0: unseen, nobody knows you were there.
	{ code = "THE SHOWMAN", kind = "yacht", barge = true, after = 0, at = { -64.52, 1793.53, 0.0 }, hd = 124.5, cars = 3, suvs = 2,
		guards = 2, posts = 4, guests = 7, look = "rich", detail = "cartel", pay = 50000, far = { 0, 0 }, minutes = 25, armour = 25,
		heat = 0, loud = 4, driver = 0, note = { "HIS CAR SHOW, ON A PARTY BARGE.", "PRODUCT IN THE SUVS' BOOTS." } },
	-- kind "mansion": a level in one house (lib\contractor_mansion.luau): at = the house's middle
	-- (where you stood to save it), office = the boss's spot (else the roofed spot nearest the
	-- middle), guards = his bodyguards, posts = guards round the grounds, guests = the pool party.
	-- The boss and his tiger both, then get clear. The house is the first one saved (16 Dec); the
	-- second, at { 467.37, 1220.62, 2.91 }, is locked by the game once its own robbery there is done.
	{ code = "CARTEL MESSAGE", kind = "mansion", after = 0, at = { 548.40, 444.68, 3.08 }, guards = 2, posts = 6,
		guests = 12, look = "cartel", detail = "cartel", pay = 60000, far = { 0, 0 }, minutes = 25, armour = 50, heat = 3,
		driver = 0, note = { "A MESSAGE TO THE CARTEL.", "THE BOSS AND HIS TIGER. BOTH." } },
	-- kind "snipe" with stage = a place of lib\contractor_stage.luau: a long shot at a place chosen by
	-- hand. "maven": from the helipad of Maven Residences (a lift inside goes up), at the walkway by
	-- the concert hall, about 250 m off. The mark is one of a crowd there, marked.
	{ code = "THE PATRON", kind = "snipe", stage = "maven", after = 0, guards = 0, look = "suit", pay = 30000, far = { 0, 0 },
		minutes = 25, armour = 0, heat = 3, driver = 0, note = { "A PATRON OF THE CONCERT HALL.", "ONE OF A CROWD. FROM THE HELIPAD." } },
	-- STORY MODE (the app's ladder, lib\contractor_screen.luau): story = the chapter's number, from
	-- the bottom of the chain up. dossier: its page; say: the Cicada's texts when it is taken (with
	-- seconds after it), done: after the hit.
	-- Chapter 1: the rooftop bar of Effluvia (saved there with F9, 20 Dec 2026). A mansion level with
	-- bar = true (lib\contractor_mansion.luau): no tiger, a bar crowd; once the mark knows he is scared
	-- (he does not run: there is nowhere to go on a roof), and face to face he goes down and begs (killed
	-- then: the COLD BLOODED bonus). chute: a parachute first, the one quick way down, from the nearest
	-- of shops (Ammu-Nation doors, saved with F9: none yet, so none is marked); short of cash there,
	-- the Cicada fronts it, off the fee.
	{ code = "THE COURIER", kind = "mansion", bar = true, chute = true, story = 1, after = 0, at = { 1477.40, 1322.24, 43.23 },
		guards = 1, posts = 2, guests = 10, look = "suit", mark = "0x37E46824DE0001A9", detail = "escort", pay = 15000,
		far = { 0, 0 }, minutes = 30, armour = 0, heat = 2, driver = 0, shops = {},
		note = { "A COURIER WITH A HABIT.", "EFFLUVIA'S ROOF. BRING A PARACHUTE." },
		dossier = "EVERY NIGHT HE CARRIES UNCUT STONES ACROSS THE CITY, AND EVERY NIGHT HE STOPS FOR A DRINK ON THE ROOF OF EFFLUVIA. NOBODY PAYS HIM ENOUGH TO CHANGE HIS HABITS. THAT ROOF HAS ONE QUICK WAY DOWN: BRING A PARACHUTE.",
		say = { { 4, "You don't know us. We know you. One job, then we talk." },
			{ 14, "First, a parachute from Ammu-Nation: that roof has one quick way down. Short on cash? We'll front it.", chute = true } },
		near = "He's at the bar. One bodyguard, security on the stairs. Nowhere to run up there.",
		done = "Good. He carried for a man at the concert hall. Wait for our call." },
} do
	table.insert(CONTRACTS, c)
end
for _, c in CONTRACTS do
	c.own = c.kind == "yacht" or c.kind == "mansion" or nil
end
-- Demo mode (CONFIG demo in lib\contractor_crew.luau): a detail on every file but the rooftop and car ones.
if require("contractor_crew").C.demo then
	for _, c in CONTRACTS do
		if c.kind ~= "snipe" and c.kind ~= "driveby" and not c.own then
			c.guards = math.max(2, c.guards or 0)
			c.detail = c.detail or "security"
		end
	end
end
-- Appended after the original files so existing career keys keep their meaning.
table.insert(CONTRACTS, {
    code="BIOHAZARD", kind="zombie", guards=0, driver=0, armour=0, heat=0,
    far = OUTBREAK, minutes=20, pay=500, minCount=5, maxCount=15,
    note={"CLEAR ALL ZOMBIES.", "PAYMENT ON FULL CLEARANCE."},
})
local titles={"欠债人","证人","信使","中间人","打手","线人","副手","法官","黑帮头目","建筑师","潜伏者","会计","告密者","侄子","化学家","银行家","专栏作家","花花公子","参议员","继承人","推广人","跑腿人","船长","金主","走私客","制片人","飙车手","财阀","表演家","警告贩毒集团","赞助人","天台信使","生化泄露"}
for i,c in ipairs(CONTRACTS) do c.title=titles[i] end
return require("wuming_rules").prepare(CONTRACTS)
