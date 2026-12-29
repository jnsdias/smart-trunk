-- Random trunks and what the VISE version does with them, one case per line, for tests.cpp to compare with.
-- apart count | place partial stacks item quantity ... | freed moves unknown(0/1) | from stack to n ...
math.randomseed(20261227)
local items = {}
for item in pairs(Core.NAMES) do table.insert(items, item) end
table.sort(items)
for case = 1, 6000 do
    local few = {} -- mostly few kinds of loot, as in the game
    for i = 1, math.random(1, 5) do few[i] = items[math.random(#items)] end
    local bags, at, line = {}, {}, {}
    local apart, count = math.random(3) == 1, math.random(1, case % 20 == 0 and 9 or 5)
    table.insert(line, (apart and 1 or 0) .. " " .. count)
    for i = 1, count do
        local place, partial, stacks = math.random(3) == 1 and "B" or "A", math.random(40) == 1, {}
        local room = math.random() * 1.1
        for _ = 1, math.random(1, 4) do
            local item = few[math.random(#few)]
            local n = math.max(1, math.floor(math.random() * room / (Core.SIZE[item] or 0.1)))
            room -= n * (Core.SIZE[item] or 0.1)
            table.insert(stacks, { item = item, quantity = n })
            if room <= 0 then break end
        end
        bags[i] = { id = tostring(i), place = place, trunk = true, partial = partial, stacks = stacks }
        at[bags[i]] = i - 1
        table.insert(line, string.format("%d %d %d", place == "A" and 1 or 2, partial and 1 or 0, #stacks))
        for _, s in ipairs(stacks) do table.insert(line, string.format("%d %d", s.item, s.quantity)) end
    end
    local p = Core.plan(bags, nil, apart)
    table.insert(line, string.format("%d %d %d", p.freed, #p.moves, p.unknown and 1 or 0))
    for _, m in ipairs(p.moves) do
        table.insert(line, string.format("%d %d %d %d", at[m.from], table.find(m.from.stacks, m.loot) - 1, at[m.to], m.n))
    end
    local same = Core.regroup(bags, "A", apart)
    table.insert(line, #same)
    for _, m in ipairs(same) do
        table.insert(line, string.format("%d %d %d %d", at[m.from], table.find(m.from.stacks, m.loot) - 1, at[m.to], m.n))
    end
    print(table.concat(line, " "))
end
