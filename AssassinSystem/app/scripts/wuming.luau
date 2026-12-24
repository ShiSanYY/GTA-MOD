-- Based on The Contractor by ZazaTsar. Modified by AssassinSystem.
-- GPL-3.0-only, see app/licenses. This trial has no NPCs or payment.
local app = require("wuming_app")
local menu = require("contractor_carlist").wrap(require("list_menu_helpers"))
app.mount(vise,menu)
