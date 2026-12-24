local T=require("vise_test")
local P=require("wuming_picture")
T.test("double buffer paints once, reuses unchanged pages and falls back if upload fails",function()
    local names={}
    local function send(name,w,h,data)
        table.insert(names,name)
        T.equal(buffer.len(data),w*h*4)
        T.equal(buffer.readu8(data,0),123)
        return "0xAB"
    end
    local function paint(_,fill)
        fill(0,0,3,3,123,45,0,255)
    end
    local function draw(gen,upload)
        for i=1,6 do
            local result=P.page(25,{{}},gen,paint,{4,6,5},upload)
            if result~=true then return result end
        end
        error("renderer stuck")
    end
    T.equal(#draw(8,send),4)
    T.equal(draw(8,send)[4],"E")
    T.equal(#names,1)
    T.equal(draw(9,send)[1],"B 25 0 -1 -1 1")
    T.truthy(names[1]~=names[2])
    T.equal(draw(10,function()return nil end),nil)
end)
