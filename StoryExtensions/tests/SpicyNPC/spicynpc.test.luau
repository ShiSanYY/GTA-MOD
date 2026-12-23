local T = require("vise_test")
T.test("SpicyNPC starts in Chinese", function()
    T.wait(50)
    T.logged("SpicyNPC 0.3.9e zh-CN.2 registered")
    T.logged(" -> zh")
    T.logged("spicynpc: loaded v0.3.9e")
end)

T.test("Chinese strings match the English schema", function()
    local en = require("spicynpc_lang/en")
    local zh = require("spicynpc_lang/zh")
    local count = 0
    local function check(a, b)
        T.equal(type(b), type(a))
        if type(a) == "table" then
            for k, v in pairs(a) do check(v, b[k]) end
            for k in pairs(b) do assert(a[k] ~= nil) end
        else
            count += 1
            assert(string.find(b, "[\128-\255]"))
            for _, token in ipairs({"%%s","{me}","{name}"}) do
                local _, n = a:gsub(token,"")
                local _, m = b:gsub(token,"")
                T.equal(n,m)
            end
        end
    end
    check(en, zh)
    T.equal(count,256)
    T.equal(zh.actions.smalltalk.label,"闲聊")
    T.equal(zh.ui.number_saved_body:format("Kayla"),"Kayla 已加入通讯录")
end)


T.test("F2 and Ctrl+F2 are exclusive, T greets, old keys inactive", function()
    T.fake("PLAYER::PLAYER_PED_ID", "h", 1)
    T.fake("PLAYER::GET_PLAYER_INDEX", "i32", 0)
    T.fake("PLAYER::GET_PLAYER_TARGET_ENTITY", "b", true)
    T.fake_out_buf("PLAYER::GET_PLAYER_TARGET_ENTITY", 2, "u32", 2)
    T.fake("PED::IS_PED_HUMAN", "b", true)
    T.fake("ENTITY::IS_ENTITY_DEAD", "b", false)
    T.fake("ENTITY::DOES_ENTITY_EXIST", "b", true)
    T.wait(225)
    local contact = "spicynpc: F2 contacts"
    local diag = "spicynpc diag: model="
    local face = "TASK::TASK_TURN_PED_TO_FACE_ENTITY"
    T.press("G")
    T.press("F9")
    T.press("F10")
    T.wait(40)
    T.equal(T.log_count(contact),0)
    T.equal(T.log_count(diag),0)
    T.press("F2")
    T.wait(40)
    T.equal(T.log_count(contact),1)
    T.equal(T.log_count(diag),0)
    T.hold("CTRL")
    T.hold("F2")
    T.wait(40)
    T.release("CTRL")
    T.wait(40)
    T.release("F2")
    T.wait(40)
    T.equal(T.log_count(diag),1)
    T.equal(T.log_count(contact),1)
    T.press("T")
    T.wait(2400)
    T.equal(T.call_count(face),0)
    T.wait(180)
    T.equal(T.call_count(face),1)
end)

T.test("F2 hints in each language", function()
    for _, code in ipairs({"zh","en","fr","de","es"}) do
        local ui = require("spicynpc_lang/" .. code).ui
        assert(ui.phone_call_hint:find("F2") and ui.phone_retry:find("F2"))
    end
end)
