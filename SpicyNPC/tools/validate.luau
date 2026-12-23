local H=require("vise_helpers")
local names=require("spicynpc_adult_models")
local i=1
vise.on_tick(function()
    if i>#names then return end
    for row=1,8 do
        local hashes={}
        for col=1,8 do
            if i>#names then break end
            table.insert(hashes,H.model_hash64(names[i]))
            i+=1
        end
        if #hashes>0 then vise.log("MODEL_CHECK "..table.concat(hashes," ")) end
    end
    if i>#names then vise.log("MODEL_COUNT "..#names) end
end)
