-- The Contractor's ratings and ranks (scripts\contractor.luau): how a finished contract went,
-- what that adds to or takes off the pay, and the rank your record earns.
-- After editing, save contractor.luau too so it reloads with this file.
local R = {}

-- A finished contract's rating, best first. sa: nobody was alerted, nobody warned you, nobody
-- else died, no police. clean: no alarm, no police. share: how much of the file's payout the
-- rating earns (a file's payout is what a Silent Assassin gets).
R.RATINGS = {
	{ code = "SA", name = "SILENT ASSASSIN", share = 1.00 },
	{ code = "PRO", name = "PROFESSIONAL", share = 0.80 },
	{ code = "LOUD", name = "CONTRACTOR", share = 0.60 },
	{ code = "MESS", name = "BUTCHER", share = 0.35 },
}
R.COLLATERAL = 0.05     -- taken off for each bodyguard killed,
R.COLLATERAL_MAX = 0.25 -- at most this much
-- Small extras on top: done in half the time, a stealth kill, and each hit in a row (at most).
R.FAST, R.SILENT, R.STREAK, R.STREAK_MAX = 0.05, 0.05, 0.02, 0.10
-- Killed while begging for his life (a story mark cornered with nowhere to run: job.cold).
R.COLD = 0.10

-- Ranks: hits needed, and silent assassin ratings needed.
R.RANKS = {
	{ 0, 0, "UNKNOWN" },
	{ 3, 0, "ASSET" },
	{ 8, 1, "OPERATIVE" },
	{ 15, 3, "SPECIALIST" },
	{ 25, 6, "PHANTOM" },
	{ 40, 10, "CICADA" },
}

-- j: alarm (a detail drew), warned (a detail told you off or looked hard at you), spotted (a
-- quiet mark made you and you got away with it), found (a body was found), collateral (bodyguards killed), police (a wanted level at any
-- point before the kill, or after it on a file that brings none).
function R.rate(j)
	local r
	if (j.collateral or 0) >= 3 then
		r = R.RATINGS[4]
	elseif j.alarm or j.police then
		r = R.RATINGS[3]
	elseif j.warned or j.spotted or j.found or (j.collateral or 0) > 0 then
		r = R.RATINGS[2]
	else
		r = R.RATINGS[1]
	end
	local off = math.min(R.COLLATERAL_MAX, (j.collateral or 0) * R.COLLATERAL)
	return r, off
end

-- What a finished contract pays: the file's payout times the rating's share, with the extras
-- and less the collateral. Returns the dollars (to $10), the reasons, the rating.
function R.payout(job, streak, bodies)
	local rated, off = R.rate({ alarm = job.alarm, warned = job.warned, spotted = job.eyes, found = job.found,
		collateral = bodies, police = not job.quiet })
	local why = { string.format("%s %d%%", string.lower(rated.name), math.floor(rated.share * 100 + 0.5)) }
	local extra = 0
	local function add(v, text)
		if v > 0 then
			extra += v
			table.insert(why, string.format("%s %+d%%", text, math.floor(v * 100 + 0.5)))
		end
	end
	add(job.fast and R.FAST or 0, "fast")
	add(job.silent and R.SILENT or 0, "silent")
	add(job.cold and R.COLD or 0, "cold blooded")
	add(math.min(streak or 0, R.STREAK_MAX / R.STREAK) * R.STREAK, "streak")
	if off > 0 then
		extra -= off
		table.insert(why, string.format("bodies -%d%%", math.floor(off * 100 + 0.5)))
	end
	local total = math.floor(job.pay * rated.share * math.max(0, 1 + extra) / 10 + 0.5) * 10
	if (job.front or 0) > 0 then   -- cash the Cicada fronted for the job (a parachute: lib\contractor_mansion.luau)
		total = math.max(0, total - job.front)
		table.insert(why, string.format("fronted -$%d", job.front))
	end
	if (job.cash or 0) > 0 then   -- cash picked up on the job (lib\contractor_mansion.luau)
		total += job.cash
		table.insert(why, string.format("cash $%d", job.cash))
	end
	return total, why, rated
end

-- The rank a record has, and what the next one needs ("" at the top).
function R.rank(save)
	local at = 1
	for i, k in R.RANKS do
		if save.hits >= k[1] and (save.sa or 0) >= k[2] then
			at = i
		end
	end
	local nxt = R.RANKS[at + 1]
	local need = ""
	if nxt ~= nil then
		local parts = {}
		if save.hits < nxt[1] then
			table.insert(parts, (nxt[1] - save.hits) .. " HITS")
		end
		if (save.sa or 0) < nxt[2] then
			table.insert(parts, (nxt[2] - (save.sa or 0)) .. " SA")
		end
		need = table.concat(parts, " + ") .. " TO " .. nxt[3]
	end
	return at, R.RANKS[at][3], need
end

return R
