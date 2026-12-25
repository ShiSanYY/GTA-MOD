local Hud={}
function Hud.new(api,input,ui)
    local held,pressed={},{}
    local visible
    local function sample()
        local keys={u=input.is_down("U"),o=input.is_down("O"),
            back=input.is_down(8) or input.pad_is_down("B"),
            left=input.is_down(37),right=input.is_down(39)}
        for name,on in keys do pressed[name]=on and not held[name] end
        held=keys
    end
    function api.choice()
        if held.u and held.o then return nil end
        if pressed.u then return 1 elseif pressed.o then return 2 end
    end
    function api.cycle()
        if pressed.left then return -1 elseif pressed.right then return 1 end
    end
    function api.cancel() return pressed.back end
    function api.moving()
        return input.is_down("W") or input.is_down("S") or input.is_down("A") or input.is_down("D")
            or math.abs(input.pad_axis("LX"))>.28 or math.abs(input.pad_axis("LY"))>.28
    end
    function api.show(_,rows) visible=rows end
    function api.hide() visible=nil end
    -- All text is rasterized by the local build. No native calls on the render thread.
    ui.on_hud(function()
        if not visible then return end
        local y=56
        for i=1,2 do
            local row=visible[i]
            if row then
                ui.draw_image(row.image,48,y,480,48,1,1,1,1)
                y+=52
            end
        end
    end)
    return {sample=sample}
end
return Hud
