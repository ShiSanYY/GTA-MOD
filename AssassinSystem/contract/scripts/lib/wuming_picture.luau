-- Wuming's UTF-8 renderer. Based on the one-picture technique in
-- ZazaTsar/the-contractor#12, GPL-3.0-only with additional terms (licenses/).
-- Use the same geometry as the rectangular fallback, two native picture slots.
local P={}
local W,H=460,804
local pixels,work,ready,disabled
local slot=0

local function rect(x,y,w,h,r,g,b)
    local x0,y0=math.max(0,math.round(2*x)),math.max(0,math.round(2*y))
    local x1,y1=math.min(W,math.round(2*(x+w))),math.min(H,math.round(2*(y+h)))
    if x0>=x1 or y0>=y1 then return end
    local offset=(y0*W+x0)*4
    local stride=(x1-x0)*4
    buffer.writeu32(pixels,offset,0xff000000+b*65536+g*256+r)
    local bytes=4
    while bytes<stride do
        local part=math.min(bytes,stride-bytes)
        buffer.copy(pixels,offset+bytes,pixels,offset,part)
        bytes+=part
    end
    for y=y0+1,y1-1 do
        buffer.copy(pixels,(y*W+x0)*4,pixels,offset,stride)
    end
end

function P.close()
    pixels,work,ready=nil,nil,nil
end

local function render(surface,bands,gen,paint,bg,upload)
    if not ready or ready.gen~=gen then
        if not work or work.gen~=gen then
            work={gen=gen,band=1}
            pixels=pixels or buffer.create(W*H*4)
            rect(0,0,230,402,bg[1],bg[2],bg[3])
        end
        -- Bound each tick by page bands. Do not present a partially rendered page.
        for i=1,2 do
            local band=bands[work.band]
            if not band then break end
            paint(band,rect)
            work.band+=1
        end
        if work.band<=#bands then return true end
        local name="wuming_page_"..slot
        local key=upload(name,W,H,pixels)
        assert(type(key)=="string","picture rejected")
        local hex=string.match(string.upper(key),"^0X(%x+)$") or string.match(key,"^(%x+)$")
        assert(hex and #hex<=16 and string.find(hex,"[^0]"),"invalid picture")
        local texture=string.rep("0",16-#hex)..string.upper(hex)
        ready={gen=gen,cmd=string.format("P 0 %s %016X 0 0 1 1",texture,vise.joaat(name))}
        work=nil
        slot=1-slot
    end
    return {"B "..surface.." 0 -1 -1 1",ready.cmd,"R 000000FFFFFFFFFFFFFF","E"}
end

function P.page(surface,bands,gen,paint,bg,upload)
    if disabled or type(upload)~="function" then return nil end
    local ok,value=pcall(render,surface,bands,gen,paint,bg,upload)
    if ok then return value end
    disabled=true
    P.close()
    vise.log("[Wuming] picture fallback: "..tostring(value))
    return nil
end
return P
