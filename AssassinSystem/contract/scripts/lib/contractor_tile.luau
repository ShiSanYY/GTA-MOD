-- Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.
-- Modified by AssassinSystem. GPL-3.0-only with additional terms. See licenses/.
-- The Contractor's tile on the phone's home screen (VISE 0.5.0's game UI bridge): the cicada
-- picture among the phone's own apps; choosing it opens the app as RB does. Without the bridge
-- (an older VISE) there is no tile and RB still works. A reload finds its picture already in
-- the game. new() gives a fresh tile for each load of the main script.
local M = {}

local Tile = {}
Tile.__index = Tile

function M.new()
	return setmetatable({ id = nil, key = nil, wait = 4, said = false }, Tile)
end

-- A few times a second: puts the tile up when the phone UI is ready; `open()` when it is chosen.
function Tile:step(dt, cfg, log, open)
	local g = vise.gameui
	if not cfg.tile or type(g) ~= "table" or type(g.phone) ~= "table" or type(g.phone.app_add) ~= "function" then
		return
	end
	if self.id ~= nil then
		if type(g.phone.app_poll) == "function" then
			local ok, opened = pcall(g.phone.app_poll, self.id)
			if ok and opened == self.id then
				log("opened from its tile")
				open()
			end
		end
		return
	end
	self.wait -= dt
	if self.wait > 0 then
		return
	end
	self.wait = 20
	local up, on = pcall(g.available)
	if not (up and on == true) then
		if not self.said then
			self.said = true
			local _, why = pcall(g.status)
			log("no phone tile yet: " .. tostring(why))
		end
		return
	end
	if self.key == nil then
		local ok, key, why = pcall(g.picture_load, cfg.tile_icon, "wuming_mark")
		if ok and (type(key) == "string" or type(key) == "number") then
			self.key = tostring(key)
		elseif ok and type(why) == "string" and string.find(why, "already named", 1, true)
			and type(vise.mm3_64) == "function" then
			self.key = vise.mm3_64("wuming_mark")
		else
			log("phone tile: the picture did not load: " .. tostring(ok and why or key))
			return
		end
	end
	local ok, id, why = pcall(g.phone.app_add, "wuming", "无名", self.key)
	if ok and type(id) == "number" then
		self.id = id
		local _, status = pcall(g.status)
		log("phone tile " .. tostring(id) .. " added (" .. tostring(why or "live") .. "); taps reported: "
			.. tostring(type(status) == "string" and string.find(status, "phone_app_events=ready", 1, true) ~= nil))
	else
		log("phone tile refused: " .. tostring(ok and why or id))
	end
end

-- The script unloads: the tile goes (the next load puts up its own).
function Tile:remove()
	local g = vise.gameui
	if self.id ~= nil and type(g) == "table" and type(g.phone) == "table" then
		pcall(g.phone.app_remove, self.id)
	end
	self.id = nil
end

return M
