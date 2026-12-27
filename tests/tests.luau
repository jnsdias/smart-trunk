local Core = SOURCES.core()
local COKE, PILLS, BILLS2, DANK, JEWEL, HALF, GOLD =
    0xE60D02F5, 0x8F9D8CFA, 0x20B875FC, 0x2344AD8C, 0x961EDE90, 0xC4068DE5, 0xB6FB86ED
local count = 0
local function test(name, f)
    f()
    count += 1
    print("ok  " .. name)
end
local function eq(a, b, what)
    if a ~= b then
        error(string.format("%s: got %s, expected %s", what or "value", tostring(a), tostring(b)), 2)
    end
end

-- Planner -------------------------------------------------------------------------------------------------------------
local function bag(id, loot, place, trunk)
    local stacks = {}
    for _, s in ipairs(loot) do
        table.insert(stacks, { item = s[1], quantity = s[2] })
    end
    return { id = id, place = place or "T", trunk = trunk ~= false, stacks = stacks }
end

-- Carries the moves out one by one and checks each step. Returns the number of bags that still hold loot.
local function apply(bags, moves)
    local fill, before = {}, {}
    for _, b in ipairs(bags) do
        fill[b] = Core.fill(b) or 0
        before[b] = fill[b]
    end
    local left = {}
    for _, m in ipairs(moves) do
        eq(m.from.place, m.to.place, "place")
        left[m.loot] = (left[m.loot] or m.loot.quantity) - m.n
        assert(left[m.loot] >= 0 and m.n > 0, "moved more than there is")
        local d = m.n * Core.SIZE[m.loot.item]
        fill[m.from] -= d
        fill[m.to] += d
        assert(fill[m.to] <= 1.00001, "bag too full")
    end
    local n = 0
    for _, b in ipairs(bags) do
        n += fill[b] > 0.00001 and 1 or 0
    end
    return n
end

local function fits(sizes, k) -- can everything be packed into k bags at all?
    table.sort(sizes, function(a, b) return a > b end)
    local loads, seen = table.create(k, 0), {}
    local function go(i)
        if i > #sizes then return true end
        local sorted = table.clone(loads)
        table.sort(sorted)
        local key = i .. ":" .. table.concat(sorted, ",")
        if seen[key] then return false end
        seen[key] = true
        for j = 1, k do
            if loads[j] + sizes[i] <= 10000 then
                loads[j] += sizes[i]
                if go(i + 1) then return true end
                loads[j] -= sizes[i]
            end
        end
        return false
    end
    return go(1)
end

test("case where Merge Da Bags keeps 3 bags needs only 2", function()
    local bags = { bag("a", { { PILLS, 3 } }), bag("b", { { BILLS2, 7 }, { DANK, 5 } }), bag("c", { { BILLS2, 8 } }) }
    local p = Core.plan(bags)
    eq(p.freed, 1, "freed")
    eq(apply(bags, p.moves), 2, "bags left")
end)

test("unknown loot stays, single bags and other places are left alone", function()
    local bags = { bag("a", { { GOLD, 1 }, { COKE, 1 } }), bag("b", { { COKE, 2 } }), bag("c", { { COKE, 1 } }, "U"), bag("d", { { GOLD, 2 } }, "V") }
    eq(#Core.plan(bags).moves, 0, "the unknown loot keeps its bag, so none is freed"); eq(Core.plan(bags).unknown, "Gold")
    table.insert(bags, bag("e", { { COKE, 1 } }))
    local p = Core.plan(bags)
    eq(p.freed, 1); eq(p.unknown, "Gold")
    for _, m in ipairs(p.moves) do assert(m.loot.item ~= GOLD, "unknown loot moved") end
    eq(Core.plan({ bags[3], bags[4] }).unknown, nil, "unknown loot without a second bag")
    eq(#Core.plan(bags, { U = true }).moves, 0, "only the places asked for")
end)

test("tidy bags are not moved again", function()
    eq(#Core.plan({ bag("a", { { COKE, 8 } }), bag("b", { { COKE, 3 } }) }).moves, 0)
end)

local M1, M3, M4, M5, ECST = 0x0E75D177, 0x38AA25DF, 0x4D394EFD, 0xFAEF2A6A, 0xED5FEE9F
local function contents(bags, moves) -- bag id -> kind -> units
    local out = {}
    for _, b in ipairs(bags) do
        out[b.id] = {}
        for _, l in ipairs(b.stacks) do out[b.id][Core.kind(l.item)] = (out[b.id][Core.kind(l.item)] or 0) + l.quantity end
    end
    for _, m in ipairs(moves) do
        local k = Core.kind(m.loot.item)
        out[m.from.id][k] -= m.n
        out[m.to.id][k] = (out[m.to.id][k] or 0) + m.n
    end
    return out
end

test("kinds are not mixed if no bag is freed by it, but are if one is", function()
    local bags = { bag("notes", { { M1, 15 } }), bag("coke", { { COKE, 6 } }) } -- 75 % + 75 %
    eq(#Core.plan(bags).moves, 0, "moves")
    bags = { bag("notes", { { M1, 5 } }), bag("coke", { { COKE, 6 } }) } -- 25 % + 75 %
    eq(Core.plan(bags).freed, 1)
end)

test("nothing is moved if that frees no bag", function()
    eq(#Core.plan({ bag("a", { { M1, 12 } }), bag("b", { { M1, 15 } }) }).moves, 0, "60 % + 75 %, one kind")
    eq(#Core.plan({ bag("notes", { { M1, 12 } }), bag("coke", { { COKE, 6 } }), bag("mixed", { { M1, 8 }, { COKE, 4 } }) }).moves, 0, "a mixed bag")
    eq(Core.plan({ bag("a", { { M1, 12 } }), bag("b", { { M1, 8 } }) }).freed, 1, "60 % + 40 %")
end)

test("the real trunk of 25 December: still 2 bags freed, notes and narcotics apart", function()
    local bags = {
        bag("A1", { { COKE, 4 } }, "A"), bag("A2", { { DANK, 1 }, { JEWEL, 5 }, { ECST, 1 } }, "A"),
        bag("coke", { { COKE, 8 } }, "B"), bag("over", { { M1, 4 }, { M5, 13 }, { M3, 1 }, { M4, 9 } }, "B"),
        bag("mixed", { { M1, 3 }, { M3, 1 }, { COKE, 1 } }, "B"), bag("small", { { M4, 3 } }, "B"), bag("big", { { M1, 4 }, { M3, 1 }, { M5, 8 } }, "B"),
    }
    local p = Core.plan(bags)
    eq(p.freed, 2)
    for id, kinds in pairs(contents(bags, p.moves)) do
        if string.sub(id, 1, 1) ~= "A" then
            assert(not ((kinds.money or 0) > 0 and (kinds.narcotics or 0) > 0), id .. " is mixed")
        end
    end
end)

test("planning is quick", function()
    local bags, all = {}, { M1, M3, M4, M5, COKE, PILLS, JEWEL }
    local slowest = 0
    for n = 1, 12 do
        local loot = {}
        for i, k in ipairs(all) do table.insert(loot, { k, 1 + (n + i) % 2 }) end
        table.insert(bags, bag(tostring(n), loot))
        local t = os.clock()
        Core.plan(bags)
        slowest = math.max(slowest, os.clock() - t)
    end
    print(string.format("    slowest: %.1f ms", slowest * 1000))
    assert(slowest < 0.05)
end)

test("3000 random trunks: never too full, against the best possible", function()
    math.randomseed(1)
    local items, worse = { COKE, PILLS, BILLS2, DANK, JEWEL, HALF }, 0
    for _ = 1, 3000 do
        local bags, sizes = {}, {}
        for i = 1, math.random(2, 4) do
            local loot, room = {}, 10000
            local a = math.random(#items)
            for _, k in ipairs({ a, a % #items + 1 }) do
                local size = math.round(Core.SIZE[items[k]] * 10000)
                local most = math.min(room // size, 8)
                if most > 0 then
                    local n = math.random(most)
                    room -= n * size
                    table.insert(loot, { items[k], n })
                    for _ = 1, n do table.insert(sizes, size) end
                end
            end
            table.insert(bags, bag(tostring(i), loot))
        end
        local p = Core.plan(bags)
        local got = apply(bags, p.moves)
        eq(#bags - got, p.freed, "freed")
        if got > 1 and fits(sizes, got - 1) then worse += 1 end
    end
    print("    not the best possible: " .. worse)
    assert(worse <= 12)
end)

-- Watcher -------------------------------------------------------------------------------------------------------------
test("watcher: load, put in, still moving, take out", function()
    local w = Core.new_watcher()
    local a, b, c = bag("a", { { COKE, 1 } }), bag("b", { { COKE, 1 } }), bag("c", { { COKE, 1 } })
    eq(w:observe({ a }), nil, "loading"); eq(w:observe({ a, b }), nil, "still loading")
    assert(w:observe({ a, b }).T, "bags of a loaded save"); eq(w:observe({ a, b }), nil, "loaded, only once")
    w:reset(); w:accept({ a, b }); eq(w:observe({ a, b }), nil); eq(w:observe({ a, b }), nil, "accepted")
    eq(w:observe({ a, b, c }), nil, "first look")
    assert(w:observe({ a, b, c }).T, "second look"); eq(w:observe({ a, b, c }), nil, "only once")
    eq(w:observe({ a }), nil); eq(w:observe({ a }), nil, "taken out")
    w:observe({ a, b }); eq(w:observe({ a, b, c }), nil, "still changing"); assert(w:observe({ a, b, c }).T)
    w:observe({}); w:observe({ a, b }); assert(w:observe({ a, b }).T, "into an emptied trunk")
end)

-- The whole mod -------------------------------------------------------------------------------------------------------
local LOOT, CARS, CARRIED, CHAR = 0xE2F17C38, 0x87C367A9, 0xADD53A2D, 0x4F31C2D3
local function world(opts)
    opts = opts or {}
    local g = { nodes = {}, logs = {}, notices = {}, inv = 7, moved = 0, reads = 0, store = opts.store or { auto = true }, next = 0 }
    function g.add(parent, item, slot, q)
        g.next += 1
        local n = { id = g.next, item = item, slot = slot or 1, q = q or 1, kids = {}, parent = parent }
        g.nodes[n.id] = n
        if parent then table.insert(parent.kids, n) end
        return n
    end
    function g.remove(n)
        table.remove(n.parent.kids, table.find(n.parent.kids, n)); g.nodes[n.id] = nil
    end
    function g.bag(place, loot)
        local b = g.add(place, 0x53511513)
        for _, s in ipairs(loot) do g.add(b, s[1], LOOT, s[2]) end
        return b
    end
    g.root = g.add(nil, 1)
    g.char = g.add(g.root, CHAR, 0xDEA71BFA)
    g.carried = g.add(g.char, CARRIED)
    g.add(g.root, 0x350BCC77)
    for _ = 1, 500 do g.add(g.root, 99) end
    g.cars = g.add(g.root, CARS)
    g.trunk = g.add(g.add(g.cars, 0xCA4), 0xD9F82267, 0x23C538BE)
    local function write(n, out)
        g.reads += 1
        buffer.writeu32(out, 0, 0x80000000); buffer.writeu32(out, 8, n.id) -- numbers like those of the game
        buffer.writeu32(out, 0x10, n.item)
        if n.parent then
            buffer.writeu32(out, 0x14, 0x80000000); buffer.writeu32(out, 0x1C, opts.patched and n.slot == LOOT and 12345 or n.parent.id)
        end
        buffer.writeu32(out, 0x24, n.slot); buffer.writeu32(out, 0x30, n.q); buffer.writeu32(out, 0x38, #n.kids)
        return true
    end
    local at = function(b) return g.nodes[buffer.readu32(b, 8)] end
    local natives = {
        ["PLAYER::PLAYER_PED_ID"] = function() return "ped" end,
        ["PLAYER::GET_PLAYERS_LAST_VEHICLE"] = function() return g.car or string.rep("\0", 16) end,
        ["PED::IS_PED_ON_FOOT"] = function() return g.foot ~= false end,
        ["ENTITY::GET_ENTITY_COORDS"] = function() return 100, 200 + (g.y or -3), 10 end, -- the car is at 100, 200, 10
        ["ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"] = function(e, x, y, z)
            if e == "ped" then return 100, 200 + (g.y or -3) + (g.away and -y or y), 10 end
            return 100 + x + (g.at and g.at[e] or 0), 200 + y, 10 + z
        end,
        ["ENTITY::GET_ENTITY_MODEL"] = function(c) return opts.model or "model " .. c end,
        ["VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO"] = function(_, door) return door == 5 and g.open and (g.lid or 1) or 0 end,
        ["HUD::_UI_PROMPT_SET_ENABLED"] = function(id, on) eq(id, g.prompt.id); g.prompt.bright = on end,
        ["VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS"] = function() return g.doors or 5 end,
        ["INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_VEHICLE"] = function() return 99 end,
        ["LOCALIZATION::GET_CURRENT_LANGUAGE"] = function() return opts.language or "pt-br" end,
        ["INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED"] = function() return g.inv end,
        ["INVENTORY::INVENTORY_GET_GUID_FROM_ITEMID"] = function(inv, _, item, slot, out)
            if inv == 99 then return not g.unloaded and item == (g.kind or 0xD9F82267) end
            if item == CHAR and slot == g.char.slot then buffer.writeu32(out, 0, 0x80000000); buffer.writeu32(out, 8, g.char.id) return true end
            return false
        end,
        ["INVENTORY::INVENTORY_GET_INVENTORY_ITEM"] = function(_, guid, out)
            local n = at(guid)
            return n ~= nil and write(n, out)
        end,
        ["INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD"] = function(_, guid, i, out)
            local n = at(guid)
            return n ~= nil and n.kids[i + 1] ~= nil and write(n.kids[i + 1], out)
        end,
        ["INVENTORY::_INVENTORY_TRANSFER_ITEM"] = function(_, _, guid, q, to)
            local n, target = at(guid), at(to)
            g.moved += 1
            if opts.crash then error("access violation") end
            local source = n.parent
            n.q -= q
            if n.q == 0 then g.remove(n) end
            if #source.kids == 0 then g.remove(source) end
            for _, k in ipairs(target.kids) do
                if k.item == n.item then k.q += q - (opts.loses or 0) return true end
            end
            g.add(target, n.item, LOOT, q)
            return true
        end,
    }
    local cmd, seq
    seq = 0
    local vise = {
        log = function(t) table.insert(g.logs, t) end,
        joaat = function(t) return t end,
        memory = opts.memory and { read = function(address, size)
            g.checked = math.max(g.checked or 0, size); assert(size <= 4096)
            local b, any = buffer.create(size), false
            for at = 0, size - 4, 4 do
                local v = g.memory[address + at]
                if v then buffer.writeu32(b, at, v) any = true end
            end
            return any and b or nil
        end } or nil,
        native = { available = function() return true end, handle_valid = function(h) return h == "ped" or h == g.car or table.find(g.near or {}, h) ~= nil end,
            call = function(name, _, ...) return natives[name](...) end },
        anim = opts.anim ~= false and {
            has_dict_loaded = function() return g.dict == true end,
            request_dict = function() g.dict = true return true end,
            release_dict = function() g.dict = false end,
            play = function(_, _, clip, o)
                if opts.anim_error then error("no such clip") end
                assert(not g.gesture, "two movements"); assert(g.dict and o.loop, "loaded, repeated")
                g.gesture, g.gestures, g.gesture_at = clip, (g.gestures or 0) + 1, g.time
                return { status = "playing" }
            end,
            stop = function() g.gesture = nil; g.gesture_for = g.time - g.gesture_at return true end } or nil,
        gameui = {
            prompt = function(text) assert(not g.prompt, "two prompts"); g.next_prompt = (g.next_prompt or 0) + 1; g.prompt = { id = g.next_prompt, text = text }; return g.next_prompt end,
            prompt_pressed = function(id)
                if not g.prompt or g.prompt.id ~= id then return false, "no such prompt" end
                return g.press == true
            end,
            prompt_hide = function(id) if g.prompt and g.prompt.id == id then g.prompt = nil end return true end,
            notice = function(_, _, text) table.insert(g.notices, text) return 1 end },
        storage = { get = function(k) return g.store[k] end, set = function(k, v) g.store[k] = v return true end },
        input = { is_down = function() return false end,
            pad_is_down = function(b) return g.pad ~= nil and g.pad[b] == true end },
        menu = { sync = function(json) g.menu = json return true end, poll_cmd = function() return cmd end },
        ui = { on_hud = function(f) g.hud = f end, measure_text = function() return 100 end, draw_rect = function() end, draw_text = function() end },
        on_tick = function(f) g.tick = f end,
    }
    function g.click(id, kind, value)
        seq += 1
        cmd = string.format('{"session":"s","seq":%d,"menu_id":"smart_trunk","item_id":"%s","type":"%s","value":%s}', seq, id, kind, tostring(value))
    end
    function g.run(seconds)
        for _ = 1, seconds * 60 do g.time = (g.time or 0) + 1 / 60; g.tick(1 / 60); g.press = false g.hud() end
    end
    local menu = SOURCES.menu(vise)
    SOURCES.main(vise, function(name) assert(name == "menu_bridge", name) return menu end)
    return g
end
local function units(g)
    local n = 0
    for _, node in pairs(g.nodes) do if node.slot == LOOT then n += node.q end end
    return n
end

test("mod: bag put into the trunk is packed, carried bags are not", function()
    local g = world()
    g.bag(g.trunk, { { COKE, 3 } })
    g.bag(g.carried, { { PILLS, 2 } }); g.bag(g.carried, { { PILLS, 2 } })
    g.run(20)
    eq(g.moved, 0, "moves after loading")
    g.bag(g.trunk, { { COKE, 2 }, { PILLS, 1 } })
    g.run(20)
    eq(#g.trunk.kids, 1, "bags in the trunk"); eq(#g.carried.kids, 2, "carried"); eq(units(g), 10, "units")
    eq(g.notices[#g.notices], "Saque organizado - bolsas liberadas: 1")
    local moved = g.moved
    g.run(60)
    eq(g.moved, moved, "moves afterwards")
end)

test("mod: automatic off is saved and does nothing", function()
    local g = world()
    g.bag(g.trunk, { { COKE, 1 } })
    g.run(5); g.click("auto", "toggle", false); g.run(5)
    eq(g.store.auto, false)
    g.bag(g.trunk, { { COKE, 1 } }); g.run(20)
    eq(g.moved, 0)
    g.click("auto", "toggle", true); g.click("auto", "toggle", false); g.run(20)
    eq(g.moved, 0, "off again")
end)

test("mod: turning it on packs all trunks, but not the carried bags", function()
    local g = world({ store = { auto = false } })
    local other = g.add(g.add(g.cars, 0xCA5), 0xD9F82267, 0x23C538BE)
    for _, place in ipairs({ g.trunk, other, g.carried }) do
        g.bag(place, { { COKE, 1 } }); g.bag(place, { { PILLS, 2 } })
    end
    g.run(10); eq(g.moved, 0)
    g.click("auto", "toggle", true); g.run(20)
    eq(#g.trunk.kids, 1); eq(#other.kids, 1); eq(#g.carried.kids, 2, "carried"); eq(units(g), 9)
    eq(g.notices[#g.notices], "Saque organizado - bolsas liberadas: 2")
    g.bag(g.trunk, { { COKE, 1 } }); g.run(20)
    eq(#g.trunk.kids, 1, "new bags still noticed")
end)

test("mod: RB held + D-pad down twice turns the automatic off and on", function()
    local g = world()
    local function tap(hold, pause)
        g.pad = { [hold] = true, DPAD_DOWN = true }; g.run(0.1)
        g.pad = { [hold] = true }; g.run(pause)
    end
    g.run(1)
    tap("RB", 1); tap("RB", 1)
    eq(g.store.auto, true, "two slow taps")
    tap("LB", 0.1); tap("LB", 1)
    eq(g.store.auto, true, "weapon wheel")
    g.pad = { RB = true, DPAD_DOWN = true }; g.run(3); g.pad = nil; g.run(1)
    eq(g.store.auto, true, "held")
    tap("RB", 0.1); g.pad = nil; g.run(0.1); tap("RB", 1)
    eq(g.store.auto, true, "RB let go in between")
    tap("RB", 0.1); tap("RB", 1)
    eq(g.store.auto, false); eq(#g.notices, 1); eq(g.notices[1], "Porta-malas automático: DESLIGADO")
    assert(string.find(g.menu, '"type":"toggle","value":false', 1, true), "menu")
    tap("RB", 0.1); tap("RB", 1)
    eq(g.store.auto, true); assert(string.find(g.menu, '"type":"toggle","value":true', 1, true), "menu")
end)

test("mod: the automatic tidies what is in the trunk when the game starts", function()
    local g = world()
    g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.carried, { { COKE, 1 } }); g.bag(g.carried, { { COKE, 1 } })
    g.run(20)
    eq(#g.trunk.kids, 1); eq(#g.carried.kids, 2, "carried"); eq(units(g), 4)
    g = world({ store = { auto = false } })
    g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } }); g.run(20)
    eq(g.moved, 0, "automatic off")
end)

test("mod: other save (inventory) is tidied like at the start", function()
    local g = world()
    g.bag(g.trunk, { { COKE, 1 } }); g.run(10)
    g.inv = 8; g.bag(g.trunk, { { COKE, 1 } }); g.run(20)
    eq(#g.trunk.kids, 1); eq(units(g), 2)
end)

test("mod: changed records turn it off before anything is moved", function()
    local g = world({ patched = true })
    g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } })
    g.run(10)
    eq(g.moved, 0); eq(g.notices[1], "Erro, mod desativado. Detalhes em vise.log")
    local reads = g.reads
    g.run(10)
    eq(g.reads, reads, "reads after the error")
end)

test("mod: crash in the transfer and lost loot are reported", function()
    local g = world({ crash = true })
    for _ = 1, 3 do g.bag(g.trunk, { { COKE, 1 } }) end
    g.click("auto", "toggle", true); g.run(10)
    eq(g.moved, 1)
    g = world({ loses = 1 })
    g.bag(g.trunk, { { COKE, 2 } }); g.bag(g.trunk, { { COKE, 2 } })
    g.click("auto", "toggle", true); g.run(10)
    assert(string.find(g.notices[1], "mudou"), g.notices[1])
end)

test("mod: bag taken out while loot is moving is no false alarm", function()
    local g = world({ store = { auto = false } })
    local a = g.bag(g.trunk, { { COKE, 2 } })
    for _ = 1, 3 do g.bag(g.trunk, { { COKE, 2 } }) end
    g.run(5); g.click("auto", "toggle", true)
    while g.moved == 0 do g.run(0.1) end
    local b = g.trunk.kids[1]
    table.remove(g.trunk.kids, 1); b.parent = g.carried; table.insert(g.carried.kids, b)
    g.run(10)
    eq(units(g), 8); assert(not string.find(g.notices[#g.notices], "mudou"), g.notices[#g.notices])
end)

local function two_bags(g, trunk)
    g.bag(trunk, { { COKE, 1 } }); g.bag(trunk, { { COKE, 2 } })
end
local function id(n) -- as the mod writes it
    return string.format("80000000-00000000-%08X-00000000", n.id)
end
local function known(opts) -- the trunk is known from the day before, it is the first one made
    opts = opts or {}
    opts.store = { auto = false, cars = { ["model car"] = "TRUNK" } }
    local g = world(opts)
    opts.store.cars["model car"] = id(g.trunk)
    return g
end

test("prompt: A tidies only this car", function()
    local g = known()
    local other = g.add(g.add(g.cars, 0xCA5), 0x53511513, 0x23C538BE)
    two_bags(g, g.trunk); two_bags(g, other)
    g.car = "car"; g.y = -8; g.run(10)
    eq(g.prompt, nil, "too far")
    g.y = -3; g.run(8)
    eq(g.prompt.text, "Organizar bolsas"); eq(g.prompt.bright, true)
    g.press = true; g.run(15)
    eq(#g.trunk.kids, 1); eq(#other.kids, 2, "other car"); eq(g.prompt.bright, false, "nothing left to tidy")
end)

test("prompt: works with the trunk open, comes back if the game drops it", function()
    local g = known()
    two_bags(g, g.trunk); g.car = "car"; g.open = true; g.run(12)
    eq(g.prompt.bright, true)
    g.prompt = nil; g.run(1); assert(g.prompt, "made again")
    g.y = -8; g.run(1); eq(g.prompt, nil, "walked away"); g.press = true; g.run(5); eq(g.moved, 0)
    g.y = -3; g.run(0.3); eq(g.prompt, nil, "just arrived")
    g.run(1); g.press = true; g.run(15); eq(#g.trunk.kids, 1)
end)

test("prompt: dark while nothing can be tidied, A does nothing then", function()
    local g = known()
    g.bag(g.trunk, { { COKE, 8 } }); g.bag(g.trunk, { { COKE, 7 } }); g.car = "car"; g.run(12)
    eq(g.prompt.bright, false, "full bags"); eq(g.prompt.text, "Nada a organizar"); g.press = true; g.run(5); eq(g.moved, 0)
    g.bag(g.trunk, { { COKE, 1 } }); g.run(5); eq(g.prompt.bright, true, "one more bag"); eq(g.prompt.text, "Organizar bolsas")
    g.press = true; g.run(0.3); eq(g.prompt.bright, false, "at work"); eq(g.prompt.text, "Organizar bolsas")
    g.run(15); eq(#g.trunk.kids, 2); eq(g.prompt.bright, false, "tidy again"); eq(g.prompt.text, "Nada a organizar")
end)

local function at_open_trunk(opts)
    local g = known(opts)
    two_bags(g, g.trunk); g.car = "car"; g.open = true; g.run(12)
    eq(g.gesture, nil, "before A")
    return g
end

test("movement: runs while A tidies, ends after whole movements", function()
    local g = at_open_trunk(); g.press = true; g.run(1)
    eq(g.gesture, 0x4297EC12); g.run(14)
    eq(g.gesture, nil, "over"); eq(g.gestures, 1); eq(#g.trunk.kids, 1)
    local n = g.gesture_for / 1.9
    assert(n > 0.95 and math.abs(n - math.round(n)) < 0.05, "whole movements: " .. n)
end)

test("movement: none if closed, facing away, failing or missing, loot is tidied anyway", function()
    for what, change in pairs({ closed = function(g) g.open = false end, away = function(g) g.away = true end }) do
        local g = at_open_trunk(); change(g); g.press = true; g.run(15)
        eq(g.gestures, nil, what); eq(#g.trunk.kids, 1, what)
    end
    for _, opts in ipairs({ { anim = false }, { anim_error = true } }) do
        local g = at_open_trunk(opts); g.press = true; g.run(15); eq(g.gestures, nil); eq(#g.trunk.kids, 1)
    end
end)

test("movement: walking away or an error ends it, the automatic does without", function()
    local g = at_open_trunk(); g.press = true; g.run(0.5); assert(g.gesture)
    g.y = -8; g.run(0.5); eq(g.gesture, nil, "walked away"); g.run(10); eq(#g.trunk.kids, 1)
    g = at_open_trunk({ crash = true }); g.press = true; g.run(3); eq(g.gesture, nil, "error"); eq(g.gestures, 1)
    g = at_open_trunk(); g.click("auto", "toggle", true); g.run(15); eq(#g.trunk.kids, 1); eq(g.gestures, nil, "automatic")
end)

test("texts: English unless the game is in Portuguese", function()
    for language, text in pairs({ ["en-us"] = "Tidy bags", ["de-de"] = "Tidy bags", ["pt-br"] = "Organizar bolsas" }) do
        local g = known({ language = language })
        two_bags(g, g.trunk); g.car = "car"; g.run(12)
        eq(g.prompt.text, text, language)
    end
end)

test("prompt: not in the car, dark for one bag, for none and soon after arriving, none at a motorcycle", function()
    local g = known()
    two_bags(g, g.trunk); g.car = "car"; g.foot = false; g.run(10); eq(g.prompt, nil, "sitting")
    g = known(); g.bag(g.trunk, { { COKE, 1 } }); g.car = "car"; g.run(10)
    eq(g.prompt.bright, false, "one bag"); eq(g.prompt.text, "Nada a organizar"); g.press = true; g.run(5); eq(g.moved, 0)
    g = known(); g.car = "car"; g.run(2)
    eq(g.prompt.bright, false, "none"); g.press = true; g.run(5); eq(g.moved, 0)
    g.car = "motorcycle"; g.doors = 0; g.run(3); eq(g.prompt, nil, "motorcycle")
end)

test("prompt: unknown car, hidden while it could be an untidy one, dark if none is", function()
    local g = world({ store = { auto = false } })
    local other = g.add(g.add(g.cars, 0xCA5), 0xD9F82267, 0x23C538BE)
    g.bag(other, { { COKE, 1 } }); g.car = "car"; g.run(5)
    eq(g.prompt.bright, false, "nothing to tidy anywhere")
    g.y = -8; g.run(1); g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } }); g.y = -3; g.run(5)
    eq(g.prompt, nil, "not certain any more"); g.press = true; g.run(3); eq(g.moved, 0)
    eq(next(g.store.cars or {}), nil, "changes from elsewhere teach nothing")
end)

test("prompt: putting a bag in or taking it out tells which car it is, also the next day", function()
    for _, take in ipairs({ false, true }) do
        local store = { auto = false }
        local g = world({ store = store })
        local other = g.add(g.add(g.cars, 0xCA5), 0xD9F82267, 0x23C538BE)
        two_bags(g, g.trunk); two_bags(g, g.trunk); two_bags(g, other); g.car = "car"; g.run(5); eq(g.prompt, nil)
        if take then g.remove(g.trunk.kids[1]) else g.bag(g.trunk, { { COKE, 1 } }) end
        g.run(5); eq(g.prompt.bright, true, "learned"); eq(store.cars["model car"], id(g.trunk))
        g.car = "second car"; g.run(5); eq(g.prompt, nil, "the other one is untidy too")
        g = world({ store = store }); two_bags(g, g.trunk); g.car = "car"; g.run(5); eq(g.prompt.bright, true, "next day")
        g.press = true; g.run(15); eq(#g.trunk.kids, 1)
        two_bags(g, g.trunk); g.car = "stranger"; g.run(5); eq(g.prompt.bright, false, "the untidy trunk belongs to another model")
    end
end)

local IMAGE = 0x7FF972440000
local function put(g, address, value) g.memory[address] = value % 4294967296; g.memory[address + 4] = value // 4294967296 end
local function handle(name) return name .. string.rep("\0", 16 - #name) end
local function with_cards(opts) -- the game's memory with a list of two cards
    opts = opts or {}; opts.memory = true; opts.store = opts.store or { auto = false }
    local g = world(opts)
    g.memory = {}
    local probe = 0x7FF000000000 + math.ceil((IMAGE - 0x7FF000000000) / 0xB000000) * 0xB000000
    g.memory[probe] = 1; g.memory[probe - 0xB000000 * 3] = 1 -- the image, and another module without a start
    if not opts.searching then g.store.image = string.format("%X", IMAGE) end
    g.memory[IMAGE] = 0x5A4D; g.memory[IMAGE + 0x3C] = 0x78
    g.memory[IMAGE + 0x78] = 0x4550; g.memory[IMAGE + 0x80] = opts.time or 0x6AF783D4; g.memory[IMAGE + 0xC8] = opts.size or 0xB06D000
    put(g, IMAGE + 0x98C17E0, 0x283C0D570); put(g, 0x283C0D598, 0x283D00000); put(g, 0x283D00058, 0x283D10000); put(g, 0x283D10018, 0x283D20000)
    function g.table_at(at, list) -- key, key again with the top bit, card
        put(g, 0x283D20010, at); g.memory[at + 8] = #list; g.memory[at + 12] = #list
        for i, card in ipairs(list) do
            local entry = at + 0x28 + (i - 1) * 0x18
            g.memory[entry] = 0x1000 + i; g.memory[entry + 8] = 0x80001000 + i; put(g, entry + 0x10, card)
        end
    end
    g.table_at(0x283DF74B0, { 0x283F64338, 0x283F64D38, 0x283FFFFF8 })
    function g.card(n, node, name)
        local at = 0x283F64338 + (n - 1) * 0xA00
        g.memory[at + 0xB8] = 0x80000000; g.memory[at + 0xBC] = 0; g.memory[at + 0xC0] = node.id; g.memory[at + 0xC4] = 0
        local h = handle(name)
        for i = 0, 3 do g.memory[at + 0xF8 + i * 4] = string.byte(h, i * 4 + 1) + string.byte(h, i * 4 + 2) * 256 + string.byte(h, i * 4 + 3) * 65536 + string.byte(h, i * 4 + 4) * 16777216 end
        g.near = g.near or {}; table.insert(g.near, h)
        return h
    end
    return g
end

test("cards: the right trunk at once, never sat in, nothing learned before", function()
    local g = with_cards()
    local mine = g.trunk.parent
    local hers = g.add(g.cars, 0xCA5); local her_trunk = g.add(hers, 0xD9F82267, 0x23C538BE)
    two_bags(g, g.trunk); g.bag(her_trunk, { { COKE, 1 } })
    g.at = {}; local a, b = g.card(1, mine, "mine"), g.card(2, hers, "hers"); g.at[b] = 50
    g.run(4); eq(g.prompt and g.prompt.bright, true, "mine")
    g.press = true; g.run(15); eq(#g.trunk.kids, 1); eq(#her_trunk.kids, 1)
    g.at = { [a] = 50 }; g.run(3); eq(g.prompt.bright, false, "hers, one bag")
    g.at = { [a] = 50, [b] = 50 }; g.car = "stranger"; g.run(5); eq(g.prompt, nil, "a stranger's car, although used last")
end)

test("cards: the game moves the table when it grows", function()
    local g = with_cards(); g.at = {}
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine"); g.run(4); eq(g.prompt and g.prompt.bright, true, "small table")
    for at = 0x283DF74B0, 0x283DF7530, 4 do g.memory[at] = 0x1234 end -- the old place is used for something else
    g.table_at(0x284148530, { 0x283FFFFF8, 0, 0x283F64D38, 0, 0x283F64338 })
    g.run(4); eq(g.prompt and g.prompt.bright, true, "bigger, elsewhere, the fifth entry"); g.press = true; g.run(15); eq(#g.trunk.kids, 1)
end)

test("cards: something else where the table was falls back to the cars used, and back again", function()
    local g = with_cards({ store = { auto = false, cars = {} } }); g.at = {}
    g.store.cars["model car"] = id(g.trunk)
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine"); g.car = "car"; g.run(4); assert(g.prompt)
    for _, size in ipairs({ 0, 3, 5000 }) do
        put(g, 0x283D20010, 0x283E00000)
        for at = 0x283E00000, 0x283E00100, 4 do g.memory[at] = 0x7F001234 + at % 4096 end
        g.memory[0x283E00008] = size; g.memory[0x283E0000C] = size
        g.run(3); eq(g.prompt, nil, "not sure yet"); g.run(80); eq(g.prompt and g.prompt.bright, true, "the car used")
        put(g, 0x283D20010, 0x283DF74B0); g.run(4); eq(g.prompt and g.prompt.bright, true, "the cards again")
    end
end)

test("a mission's things in a trunk with more places than usual stay where they are", function()
    local g = with_cards(); g.at = {}
    local hunted = {}
    for i = 1, 6 do hunted[i] = g.bag(g.trunk, { { 0x12345670 + i, 1 } }) end
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine")
    g.run(4); eq(g.prompt and g.prompt.bright, true); g.press = true; g.run(20)
    eq(#g.trunk.kids, 7, "only the two bags of loot became one")
    for i, bag in ipairs(hunted) do eq(#bag.kids, 1); eq(bag.kids[1].item, 0x12345670 + i); eq(bag.kids[1].q, 1) end
end)

test("cards: a car called with the app, empty trunk", function()
    local g = with_cards(); g.at = {}
    two_bags(g, g.trunk); local a = g.card(1, g.trunk.parent, "mine"); g.run(4); assert(g.prompt)
    g.at[a] = 50; g.run(2); eq(g.prompt, nil)
    local new = g.add(g.cars, 0xCA6); g.add(new, 0x37055C7C, 0x23C538BE)
    g.card(1, new, "new"); g.run(4); eq(g.prompt.bright, false, "empty"); g.press = true; g.run(3); eq(g.moved, 0)
end)

test("cards: a game converted by LMB 0.9.1 (a bigger image) is known, one far too big is not", function()
    for _, size in ipairs({ 0xB545000, 0x20000000 }) do
        local g = with_cards({ searching = true, size = size, store = { auto = false } }); g.at = {}
        g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } })
        g.run(400); eq(g.store.image, size == 0xB545000 and string.format("%X", IMAGE) or nil)
    end
end)

test("cards: the image is searched for once, then remembered; a wrong place saved does no harm", function()
    for _, saved in ipairs({ "none", "7FF900000000", "rubbish" }) do
        local g = with_cards({ searching = true, store = { auto = false, image = saved ~= "none" and saved or nil } }); g.at = {}
        two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine")
        g.run(400); eq(g.prompt and g.prompt.bright, true, saved); eq(g.store.image, string.format("%X", IMAGE))
    end
end)

test("option: nothing to tidy is not shown", function()
    local g = with_cards({ store = { nothing = false } }); g.at = {}
    g.bag(g.trunk, { { COKE, 1 } }); g.card(1, g.trunk.parent, "mine"); g.run(5); eq(g.prompt, nil, "one bag")
    g.bag(g.trunk, { { COKE, 1 } }); g.run(5); eq(g.prompt and g.prompt.bright, true, "two")
    g.press = true; g.run(0.1); eq(g.prompt, nil, "at work"); g.run(15); eq(#g.trunk.kids, 1); eq(g.prompt, nil, "done")
    g.click("nothing", "toggle", true); g.run(3); eq(g.prompt and g.prompt.bright, false); eq(g.store.nothing, true)
end)

test("option: kinds are never mixed", function()
    local g = with_cards({ store = { mix = false } }); g.at = {}
    g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { 0x961EDE90, 1 } }); g.card(1, g.trunk.parent, "mine")
    g.run(5); eq(g.prompt and g.prompt.bright, false, "off")
    g.click("mix", "toggle", true); g.run(3); eq(g.prompt and g.prompt.bright, true, "on again"); eq(g.store.mix, true)
    g.press = true; g.run(15); eq(#g.trunk.kids, 1)
    g.click("mix", "toggle", false); g.run(2)
    g.bag(g.trunk, { { COKE, 1 } }); g.run(5); eq(g.prompt and g.prompt.bright, true, "same kind"); g.press = true; g.run(15); eq(#g.trunk.kids, 1)
end)

test("movement: also if a spoiler keeps the lid from opening all the way", function()
    local g = with_cards(); g.at = {}; g.open = true; g.lid = 0.5
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine"); g.run(4); g.press = true; g.run(15); eq(g.gestures, 1); eq(g.gesture, nil)
end)

test("option: no movement, no shortcut, and the log entry is gone from the menu", function()
    local g = with_cards({ store = { movement = false, shortcut = false } }); g.at = {}; g.open = true
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine"); g.run(4)
    g.press = true; g.run(15); eq(g.gestures, nil); eq(#g.trunk.kids, 1)
    for _ = 1, 2 do g.pad = { RB = true, DPAD_DOWN = true }; g.run(0.1); g.pad = { RB = true }; g.run(0.1) end
    eq(g.store.auto, nil); eq(string.find(g.menu, '"list"', 1, true), nil)
    g.click("shortcut", "toggle", true); g.pad = nil; g.run(1)
    for _ = 1, 2 do g.pad = { RB = true, DPAD_DOWN = true }; g.run(0.1); g.pad = { RB = true }; g.run(0.1) end
    eq(g.store.auto, true)
end)

test("first start: the automatic is off, the prompt works", function()
    local g = with_cards({ store = {} }); g.at = {}
    two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine")
    g.run(30); eq(g.moved, 0); eq(#g.trunk.kids, 2); eq(g.prompt and g.prompt.bright, true)
    g.press = true; g.run(15); eq(#g.trunk.kids, 1)
end)

test("cards: a long stay in the menu", function()
    local g = with_cards(); g.at = {}
    put(g, 0x283D00058, 0); two_bags(g, g.trunk); g.card(1, g.trunk.parent, "mine")
    g.run(300); eq(g.prompt, nil); put(g, 0x283D00058, 0x283D10000); g.run(6); eq(g.prompt and g.prompt.bright, true)
end)

test("cards: other version or broken way falls back to the cars used, without an error", function()
    for _, broken in ipairs({ "time", "way" }) do
        local g = with_cards({ time = broken == "time" and 1 or nil, store = { auto = false, cars = {} } })
        g.store.cars["model car"] = id(g.trunk)
        if broken == "way" then put(g, 0x283D00058, 0) end
        two_bags(g, g.trunk); g.car = "car"; g.run(3); eq(g.prompt, nil, "not yet")
        g.run(400); eq(g.prompt and g.prompt.bright, true, broken); eq(#g.notices, 0)
    end
end)

test("prompt: back at a car used before, without getting in again", function()
    local g = known(); two_bags(g, g.trunk); g.near = { "car", "other" }; g.at = { other = 50 }
    g.car = "car"; g.y = -8; g.run(1); g.car = "other"; g.run(1)
    g.y = -3; g.run(3); eq(g.prompt and g.prompt.bright, true); g.press = true; g.run(15); eq(#g.trunk.kids, 1)
    g.at = { car = 50, other = 50 }; g.near = { "never used" }; g.run(3); eq(g.prompt, nil, "never used")
end)

test("prompt: a car like mine is not taken for mine while mine is around", function()
    local store = { auto = false, cars = {} }
    local g = world({ model = "same", store = store }); store.cars.same = id(g.trunk)
    two_bags(g, g.trunk); g.car = "car"; g.at = { like = 50 }; g.near = { "car", "like" }; g.run(5)
    eq(g.prompt.bright, true, "mine"); g.car = "like"
    g.at = { car = 50 }; g.near = { "like", "car" }; g.run(5); eq(g.prompt, nil, "only like mine")
    g.at = { like = 50 }; g.run(5); eq(g.prompt.bright, true, "mine again")
end)

test("prompt: two cars of one model are not mixed up, a car from the garage teaches nothing", function()
    local g = known({ model = "same" }); g.store.cars = { same = id(g.trunk) }
    local other = g.add(g.add(g.cars, 0xCA5), 0xD9F82267, 0x23C538BE)
    two_bags(g, g.trunk); two_bags(g, other); g.car = "twin"; g.run(5)
    g.bag(other, { { COKE, 1 } }); g.run(5); eq(g.store.cars.same, false); eq(g.prompt.bright, true)
    g.press = true; g.run(15); eq(#other.kids, 1); eq(#g.trunk.kids, 2)
    g.car = "car"; g.run(5); eq(g.prompt, nil, "which of the two?")
    g = world({ store = { auto = false } }); g.car = "car"; g.run(5)
    local new = g.add(g.add(g.cars, 0xCA5), 0xD9F82267, 0x23C538BE); two_bags(g, new); g.run(5)
    eq(g.store.cars, nil); eq(g.prompt, nil)
end)

test("mod: a look into the trunks reads only the cars", function()
    local g = world()
    g.bag(g.trunk, { { COKE, 1 } }); g.run(10)
    local reads = g.reads
    g.run(20)
    print("    records read per look: " .. (g.reads - reads) / 10)
    assert(g.reads - reads < 100)
end)
print(count .. " tests passed")
