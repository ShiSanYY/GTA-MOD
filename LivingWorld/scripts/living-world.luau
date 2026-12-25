-- Living World 1.0.0 | GTA VI single player | VISE
local function log(message)
    vise.log("[LivingWorld 1.0.0] "..message)
end
local expected={
    ["TASK::TASK_USE_SCENARIO_POINT"]="0xB4957DE3332519CD",
    ["HUD::_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT"]="0x3F87DCBC45A6BB22",
    ["TASK::GET_SCENARIO_POINTS_IN_AREA"]="0x1421E34ACBA13C48",
    ["TASK::_GET_SCENARIO_TYPE_OF_POINT"]="0x5197855056DBAF4A",
    ["TASK::_SCENARIO_POINT_GET_COORDS"]="0xDE9F8FD657BAD22C",
    ["TASK::_GET_SCENARIO_POINT_DIRECTION"]="0xB4557A3C46C158E7",
    ["TASK::_GET_PED_USING_SCENARIO_POINT"]="0xAC964F1DA459A66A",
    ["TASK::TASK_START_SCENARIO_AT_POSITION"]="0xCB50C32EB2E09E03",
    ["PED::IS_PED_USING_SCENARIO_HASH"]="0xA837DD93CB2953EE",
    ["STREAMING::_REQUEST_SCENARIO_TYPE_FOR_PED"]="0x1E5C6769E414BD3C",
    ["STREAMING::_HAS_SCENARIO_TYPE_LOADED"]="0xD1BF6B5B6BD836B2",
    ["STREAMING::_REMOVE_SCENARIO_ASSET"]="0x35A5067AB1222616",
    ["PED::IS_PED_USING_ACTION_MODE"]="0x2F7A08BAFF18CB97",
    ["PED::SET_PED_USING_ACTION_MODE"]="0x1F04AC9828A5330A",
}
local function setup()
    assert(vise.native.available() and vise.memory and vise.memory.read,"VISE native / point reader unavailable")
    for name,hash in expected do
        assert(vise.native.resolve(name)==hash,"incompatible native "..name)
    end
    local World=require("lw_session")
    local api={call=vise.native.call,read=vise.memory.read,log=log}
    local hud=require("lw_hud").new(api,vise.input,vise.ui)
    return World.new(api),hud
end
local ok,session,hud=pcall(setup)
if not ok then
    log("disabled: "..tostring(session))
    return
end
vise.events.on("wuming.job",function(state) session.job(state) end)
local stopped=false
local function update(dt)
    hud.sample(dt)
    session.tick(dt)
end
vise.on_tick(function(dt)
    if stopped then return end
    local success,why=pcall(update,dt)
    if not success then
        stopped=true
        log("FAULT disabled: "..tostring(why))
        pcall(session.stop)
    end
end)
vise.on_unload(function(reason)
    if reason~="shutdown" then session.stop() end
end)
log("ready | 1.0.2.1 | direct U / O")
