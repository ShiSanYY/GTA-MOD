-- AssassinSystem changes to The Contractor by ZazaTsar. GPL-3.0-only.
local Rules={}
local OFFER_LIMIT=2
-- A delayed asynchronous mark may still appear after a camera or terrain wait.
function Rules.allowCrowd(squad,own)
    return squad==nil and not own
end
local function enabled(category)
    return category=="hit" or category=="zombie"
end
function Rules.prepare(files)
    for _,c in ipairs(files) do
        local kind=c.kind
        c.story,c.prev,c.dossier,c.after,c.say,c.chute,c.done,c.near=nil,nil,nil,0,nil,nil,nil,nil
        if kind=="quiet" or kind=="driveby" or kind=="take" then
            c.kind=nil
            c.note={"ANY METHOD.","THE MARK IS THE ONLY OBJECTIVE."}
        end
        if kind=="driveby" then c.driver=100 end
        -- Keep scene controllers for the yacht and mansion. Their public category is hit.
        -- Preserve original career file numbers without offering retired long shots.
        c.category=if kind=="snipe" then nil elseif kind=="zombie" then "zombie" else "hit"
        c.heat=0
    end
    return files
end
function Rules.new(files,save,random)
    local board={}
    local offers={}
    local choices=nil
    -- Legacy saves may contain a wait timestamp. No future offer checks the clock.
    save.available=0
    -- Draw uniformly by category, independent of how many files it has.
    -- Both menu implementations use this same order until completion.
    function board.choices(groups,canSpawn)
        if not choices then
            local pool={}
            for _,group in ipairs(groups) do
                if enabled(group.key) and (group.key~="zombie" or canSpawn) then table.insert(pool,group) end
            end
            choices={}
            for i=1,math.min(OFFER_LIMIT,#pool) do
                choices[i]=table.remove(pool,random(1,#pool))
            end
        end
        return choices
    end
    function board.pick(category)
        if not enabled(category) then return end
        if choices then
            local listed=false
            for _,group in ipairs(choices) do
                if group.key==category then listed=true;break end
            end
            if not listed then return end
        end
        if not offers[category] then
            local pool={}
            for i,c in ipairs(files) do
                if c.category==category then table.insert(pool,i) end
            end
            if #pool==0 then return end
            local i=pool[random(1,#pool)]
            local c=files[i]
            local canPair=category=="hit" and not c.own and c.driver==0 and (c.guards or 0)==0
            local count=if category=="zombie" then random(c.minCount,c.maxCount) elseif canPair then random(1,2) else 1
            offers[category]={index=i,pay=if category=="zombie" then c.pay else random(500,2000),count=count}
        end
        local item=offers[category]
        return item.index,item.pay,item.count
    end
    function board.complete(i)
        save["file"..i]=1
        table.clear(offers)
        choices=nil
    end
    return board
end
-- Two independently spawned targets, one original squad. Each death pays exactly once.
function Rules.checkPair(pair,exists,dead,onDown)
    for i=1,2 do
        local h=pair[i]
        if h and exists(h) and dead(h) then
            pair[i]=false
            onDown(i)
        end
    end
    if not pair[1] and not pair[2] then return "complete" end
    for i=1,2 do
        if pair[i] and not exists(pair[i]) then return "lost" end
    end
    return "waiting"
end
return Rules
