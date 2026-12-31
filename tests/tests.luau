local Core = SOURCES.core()
local COKE, PILLS, BILLS2, DANK, JEWEL, HALF, GOLD =
    0xE60D02F5, 0x8F9D8CFA, 0x20B875FC, 0x2344AD8C, 0x961EDE90, 0xC4068DE5, 0xB6FB86ED
local count = 0
local number = 0
local function test(name, f)
    number += 1
    if number % GROUPS ~= GROUP then return end -- run.py runs the others at the same time
    f()
    count += 1
    print("ok  " .. name)
end
-- How long it takes. A long one is measured again: the computer may have been busy with something else.
local function timed(f)
    local best = math.huge
    for _ = 1, 3 do
        local t = os.clock(); f(); best = math.min(best, os.clock() - t)
        if best < 0.03 then break end
    end
    return best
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
        slowest = math.max(slowest, timed(function() Core.plan(bags) end))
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

local function in_bags(bags, moves) -- in how many bags each loot is, all together
    local held, n = {}, 0
    for _, b in ipairs(bags) do held[b] = {}; for _, l in ipairs(b.stacks) do held[b][l.item] = (held[b][l.item] or 0) + l.quantity end end
    for _, m in ipairs(moves) do
        held[m.from][m.loot.item] -= m.n; held[m.to][m.loot.item] = (held[m.to][m.loot.item] or 0) + m.n
    end
    for _, h in pairs(held) do for _, q in pairs(h) do if q > 0 then n += 1 end end end
    return n
end

test("regroup: a full trunk from the game, six bags stay six", function()
    local ACID, PREC, IMIT, M5B
    for k, name in pairs(Core.NAMES) do
        if name == "Acid" then ACID = k elseif name == "Precious Jewelry" then PREC = k elseif name == "Imitation Jewelry" then IMIT = k
        elseif name == "Marked Bills #2" then M5B = k end
    end
    local old = Core.SIZE[ACID]; Core.SIZE[ACID] = 0.08
    local B1, B3, B4, B5
    for k, name in pairs(Core.NAMES) do
        if name == "Marked Bills" then B1 = k elseif name == "Marked Bills #3" then B3 = k elseif name == "Marked Bills #4" then B4 = k
        elseif name == "Marked Bills #5" then B5 = k end
    end
    local bags = { bag("1", { { B4, 9 }, { COKE, 4 }, { B3, 1 } }), bag("2", { { ACID, 4 }, { COKE, 5 } }), bag("3", { { B4, 12 } }),
        bag("4", { { PREC, 5 }, { JEWEL, 29 }, { IMIT, 4 }, { B1, 1 } }), bag("5", { { B4, 5 }, { B5, 7 }, { M5B, 4 } }),
        bag("6", { { COKE, 1 }, { B1, 8 }, { B4, 9 } }) }
    eq(#Core.plan(bags).moves, 0)
    local t = os.clock(); local moves = Core.regroup(bags, "T"); t = os.clock() - t
    eq(apply(bags, moves), 6)
    print(string.format("    loot in bags: %d, then %d, %d transfers, %.1f ms", in_bags(bags, {}), in_bags(bags, moves), #moves, t * 1000))
    assert(in_bags(bags, moves) <= 13); Core.SIZE[ACID] = old
end)

test("regroup: 2000 random trunks, each step fits, no bag lost, never worse", function()
    math.randomseed(5)
    local items, better, none, slowest = { COKE, PILLS, BILLS2, DANK, JEWEL, HALF, M1, M3 }, 0, 0, 0
    for round = 1, 2000 do
        local bags = {}
        for i = 1, math.random(2, 7) do
            local loot, room = {}, 1
            for _ = 1, math.random(1, 4) do
                local k = items[math.random(#items)]
                local most = math.min(math.floor(room / Core.SIZE[k] + 0.000001), 12)
                if most > 0 then local n = math.random(most); room -= n * Core.SIZE[k]; table.insert(loot, { k, n }) end
            end
            table.insert(bags, bag(tostring(i), loot))
        end
        local apart = round % 2 == 0
        local moves; slowest = math.max(slowest, timed(function() moves = Core.regroup(bags, "T", apart) end))
        eq(apply(bags, moves), #bags, "bags")
        local before, after = in_bags(bags, {}), in_bags(bags, moves)
        if #moves > 0 then assert(after < before); better += 1 else none += 1 end
        if apart then
            for _, m in ipairs(moves) do
                local had = false
                for _, l in ipairs(m.to.stacks) do had = had or Core.kind(l.item) == Core.kind(m.loot.item) end
                assert(had, "a kind was put to another one")
            end
        end
    end
    print(string.format("    tidier: %d, as before: %d, slowest: %.1f ms", better, none, slowest * 1000))
end)

test("regroup: unknown loot and other places are left alone", function()
    eq(#Core.regroup({ bag("a", { { COKE, 4 }, { 0x123, 1 } }), bag("b", { { COKE, 4 } }) }, "T"), 0)
    eq(#Core.regroup({ bag("a", { { COKE, 6 } }), bag("b", { { COKE, 6 } }, "U") }, "T"), 0)
    eq(#Core.regroup({}, "T"), 0)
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
        local b = g.add(place, 0x53511513, place.slot == 0x23C538BE and ({ 0x4161789E, 0x334BDC73, 0x56FC23D3, 0x487186BE, 0x7A26EA28, 0x69D54985, 0x0082F6E2, 0xF2B8DB4E, 0xA4F5BFC9, 0xB566E0AB })[#place.kids + 1] or nil)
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
            if item == CARRIED then buffer.writeu32(out, 0, 0x80000000); buffer.writeu32(out, 8, g.carried.id) return true end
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
            g.moved_at = g.moved_at or g.time
            if opts.lag then -- the game works it off later, one after the other
                assert(not g.late, "sent before the last one was done"); g.late = { time = (g.time or 0) + opts.lag, guid = guid, q = q, to = to }
                return true
            end
            return g.transfer(n, target, q)
        end,
    }
    function g.transfer(n, target, q)
            local source = n.parent
            n.q -= q
            if n.q == 0 then g.remove(n) end
            if #source.kids == 0 then g.remove(source) end
            for _, k in ipairs(target.kids) do
                if k.item == n.item then k.q += q - (opts.loses or 0) return true end
            end
            g.add(target, n.item, LOOT, q)
            return true
    end
    -- The size of loot, opts.sizes = item -> units of 100000 (nil: the item has no tag), opts.most = item -> number
    natives["ITEMDATABASE::_ITEMDATABASE_DOES_ITEM_HAVE_ANY_TAG"] = function(item, tags, n, out)
        if not opts.sizes then error("no such native") end
        for i = 0, n - 1 do
            for _, tag in ipairs(Core.SIZE_TAGS) do
                if buffer.readu32(tags, i * 4) == tag[1] and tag[2] == opts.sizes[item] then buffer.writeu32(out, 0, i) return true end
            end
        end
        return false
    end
    natives["ITEMDATABASE::_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT"] = function(item) return opts.most and opts.most[item] or 99 end
    g.words = {} -- on the screen of the bags in the last tick
    function g.tap(...)
        for _, button in ipairs({ ... }) do g.pad = { [button] = true }; g.run(0.1); g.pad = nil; g.run(0.1) end
    end
    g.natives = natives
    natives["VISE::_GAME_IMAGE_BASE"] = function() return "0x00007FFD91380000" end
    natives["INVENTORY::_INVENTORY_ADD_ITEM_BY_GUID"] = function(inv, r)
        eq(inv, g.inv); eq(buffer.len(r), 0x50); g.asked = (g.asked or 0) + 1
        local kind = buffer.readu32(r, 0) + buffer.readu32(r, 4) * 4294967296
        eq(g.memory[kind + 0x10], 0xDF027728); eq(g.memory[kind + 0x14], 0xD21B3990)
        eq(buffer.readu32(r, 8), 0x9E01FDAB); eq(buffer.readu32(r, 0x28), 1)
        if buffer.readu32(r, 0x34) == g.trunk.id then
            local place = buffer.readu32(r, 0x3C)
            assert(table.find({ 0x4161789E, 0x334BDC73, 0x56FC23D3, 0x487186BE, 0x7A26EA28, 0x69D54985, 0x0082F6E2, 0xF2B8DB4E, 0xA4F5BFC9, 0xB566E0AB }, place), "no space of a trunk")
            for _, k in ipairs(g.trunk.kids) do assert(k.slot ~= place, "space is taken") end
            if not opts.full_trunk then g.add(g.trunk, buffer.readu32(r, 0x24), buffer.readu32(r, 0x3C)) end
            return 5
        end
        eq(buffer.readu32(r, 0x34), g.carried.id)
        local item, slot = buffer.readu32(r, 0x24), buffer.readu32(r, 0x3C)
        for _, k in ipairs(g.carried.kids) do assert(k.slot ~= slot, "slot is taken") end
        if not opts.no_bag and (not opts.plain or item == 0x8C703474) then g.add(g.carried, item, slot) end
        return 5
    end
    natives["VISE::_CREATE_OBJECT_TRACKED"] = function() g.objects = (g.objects or 0) + 1; g.near = g.near or {}; for _, e in ipairs({ "bag", "bag2" }) do if not table.find(g.near, e) then table.insert(g.near, e) end end return opts.no_object and 0 or 9 end
    natives["VISE::_CREATE_RESULT"] = function(r) eq(r, 9) return 2, g.objects == 2 and "bag2" or "bag" end
    natives["VISE::_CREATE_RELEASE"] = function(r) eq(r, 9) end
    natives["ENTITY::SET_ENTITY_AS_MISSION_ENTITY"] = function(e) assert(e == "bag" or e == "bag2") end
    natives["ENTITY::DELETE_ENTITY"] = function(b) assert(table.find({ "bag", "bag2" }, buffer.tostring(b))); g.deleted = true; if g.gesture then g.cut = true end
        local e = buffer.tostring(b); g.gone = (g.gone or 0) + 1; for place, o in pairs(g.places or {}) do if o == e then g.places[place] = nil end end
        if e == g.back then g.back, g.back2 = g.back2, nil elseif e == g.back2 then g.back2 = nil end
        local at = table.find(g.near, e); if at then table.remove(g.near, at) end end
    natives["0xE51744387071BD00"] = function(on) g.hud_on = on end; natives["MAP::_SET_SHOW_MINIMAP_OVERRIDE"] = function(on) g.map = on end
    g.off = 0; natives["0x72B00F2F7F2ACB0B"] = function() g.off += 1 end; natives["0xB715BE854CEFEE53"] = function() g.off -= 1 end
    natives["0x55B7A478431ADA8F"] = function(e, _, out)
        local n = g.links and g.links[e]; if n then buffer.writeu32(out, 0, 0x80000000); buffer.writeu32(out, 8, n.id) end
    end
    natives["MISC::_GET_SCRIPT_TIME_SCALE"] = function() return g.scale or 1 end
    natives["MISC::SET_TIME_SCALE"] = function(scale)
        g.scale = scale
        g.scale_changes = (g.scale_changes or 0) + 1
    end
    natives["PAD::IS_CONTROL_JUST_PRESSED"] = function(_, control) return control == 0xE3BF959B and g.key == true end
    g.unseen = {}; natives["ENTITY::SET_ENTITY_VISIBLE"] = function(e, on) g.unseen[e] = not on or nil end
    natives["PAD::SET_INPUT_EXCLUSIVE"] = function(pad, control) eq(pad, 0); g.blocked = g.blocked or {}; g.blocked[control] = true end
    natives["PAD::DISABLE_CONTROL_ACTION"] = function() end
    g.heading, g.pitch = 3.1, -0.3 -- of the camera
    natives["CAMERA::GET_GAMEPLAY_CAM_RELATIVE_HEADING"] = function() return (g.heading + math.pi) % (2 * math.pi) - math.pi end
    natives["CAMERA::GET_GAMEPLAY_CAM_COORD"] = function() return 1, 2, 3 end
    natives["CAMERA::GET_GAMEPLAY_CAM_ROT"] = function() return -0.3, 0, 1.5 end
    natives["CAMERA::GET_GAMEPLAY_CAM_FOV"] = function() return 50 end
    g.cams = 0
    natives["CAMERA::CREATE_CAMERA_WITH_PARAMS"] = function(_, x, y, z, rx, _, rz, fov) eq(x + y + z, 6); eq(rx, -0.3); eq(rz, 1.5); eq(fov, 50); g.cams += 1; return 7 end
    natives["CAMERA::SET_CAM_ACTIVE"] = function(cam) eq(cam, 7) end
    natives["CAMERA::DESTROY_CAM"] = function(cam) eq(cam, 7); g.cams -= 1 end
    natives["CAMERA::RENDER_SCRIPT_CAMS"] = function(on) g.still = on end
    natives["CAMERA::GET_GAMEPLAY_CAM_RELATIVE_PITCH"] = function() return g.pitch end
    natives["CAMERA::_CAM_SET_GAMEPLAY_RELATIVE_HEADING_AND_PITCH"] = function(h, p, scale) eq(scale, 1); g.heading, g.pitch = h, p end
    natives["PLAYER::_SET_BLOCK_ENTITY_FOR_PLAYER_INTERACTION"] = function(player, e, on) eq(player, 0); eq(e, g.car); assert((g.kept ~= nil) ~= on, "twice"); g.kept = on and e or nil end
    natives["PLAYER::_GET_IS_BLOCKED_ENTITY_FOR_PLAYER_INTERACTION"] = function(_, e) return g.kept == e end
    natives["TASK::_REQUEST_CARRIABLE_CONFIG"] = function() end
    natives["TASK::_HAS_REQUESTED_CARRIABLE_CONFIG_LOADED"] = function() return true end
    natives["TASK::TASK_CARRIABLE"] = function(o, _, ped, place)
        eq(ped, "ped"); if opts.not_carried or (g.back and opts.one_back) then return end
        if g.gesture then g.cut = true end -- ends the movement, as in the game
        assert(place == 0x831E3BE5 or place == 0xC9843C43); g.places = g.places or { [opts.old_at or 0x831E3BE5] = g.back }
        if g.places[place] then return end -- as in the game: one bag a place, the other one stays in the air
        g.places[place] = o; if g.back then g.back2 = o else g.back = o end
    end
    natives["0x0A39FD3BB0CC7794"] = function() return (g.back and 1 or 0) + (g.back2 and 1 or 0) end
    natives["0x744F16C49CD74411"] = function(o) return o == g.back or o == g.back2 end
    natives["PED::_GET_FIRST_ENTITY_PED_IS_CARRYING"] = function() return not g.bag_first and g.hands or g.back or string.rep("\0", 16) end
    natives["VISE::_GET_TEXT_LABEL"] = function(item, out, size)
        local words = g.labels and g.labels[item]
        if not words then return 0 end
        assert(#words < size); buffer.writestring(out, 0, words); return #words
    end
    natives["ENTITY::_GET_CARRIABLE_ENTITY_LIST_FROM_PED"] = function(_, way, slot)
        eq(slot, 0)
        local what, at = way == 0 and g.hands or way == 1 and g.back or nil, 0x5000000
        g.memory = g.memory or {}
        for i = 0, 0x84, 4 do g.memory[at + i] = 0 end
        g.memory[at + 8], g.memory[at + 0x10] = what and 1 or 0, 16
        for i = 0, what and 12 or -1, 4 do g.memory[at + 0x28 + i] = string.unpack("<I4", what .. string.rep(" ", 16), i + 1) end
        return at
    end
    natives["ENTITY::IS_ENTITY_A_PED"] = function(e) return e == g.hands and g.animal == true end
    natives["INVENTORY::_SET_ITEM_FOR_ENTITY"] = function(_, o, guid) g.links = g.links or {}; g.links[o] = at(guid); g.linked = at(guid) end
    local cmd, seq
    seq = 0
    g.ticks = {}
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
        native = { available = function() return true end, handle_valid = function(h) return h == "ped" or h == g.car or h == g.hands or table.find(g.near or {}, h) ~= nil end,
            call = function(name, _, ...) return natives[name](...) end },
        anim = opts.anim ~= false and {
            has_dict_loaded = function(d)
                if string.find(d, "duffle", 1, true) then return (g.asked_dicts or {})[d] == true or (g.game_dict ~= nil and string.find(d, g.game_dict .. "@stow", 1, true) ~= nil) end
                return g.dict == true
            end,
            request_dict = function(d) g.dict = true; g.asked_dicts = g.asked_dicts or {}; g.asked_dicts[d] = true return true end,
            release_dict = function(d) if string.find(d, "duffle", 1, true) then g.asked_dicts[d] = nil else g.dict = false end end,
            is_playing = function() return g.gesture ~= nil and g.time - g.gesture_at < 4 and not g.cut end,
            play = function(who, dict, clip, o)
                if opts.anim_error then error("no such clip") end
                if clip == 0x645541C0 then
                    assert(who == "bag" or who == "bag2"); assert(g.gesture, "with the character"); g.along = (g.along or 0) + 1
                    return { status = opts.stiff and "unavailable" or "playing" }
                end
                if string.find(dict, "duffle", 1, true) then
                    assert(not g.gesture, "two movements"); assert(not o.loop); g.gesture, g.gesture_at = clip, g.time
                    g.motions = g.motions or {}; table.insert(g.motions, { dict = dict, at = g.time }) return { status = "playing" }
                end
                assert(not g.gesture, "two movements"); assert(g.dict and o.loop, "loaded, repeated")
                g.gesture, g.gestures, g.gesture_at = clip, (g.gestures or 0) + 1, g.time
                return { status = "playing" }
            end,
            stop = function(who) if who ~= "ped" then return true end g.gesture = nil; g.gesture_for = g.time - g.gesture_at return true end } or nil,
        gameui = {
            prompt = function(text) assert(not g.prompt, "two prompts"); g.next_prompt = (g.next_prompt or 0) + 1; g.prompt = { id = g.next_prompt, text = text }; return g.next_prompt end,
            prompt_pressed = function(id)
                if not g.prompt or g.prompt.id ~= id then return false, "no such prompt" end
                return g.press == true
            end,
            prompt_hide = function(id) if g.prompt and g.prompt.id == id then g.prompt = nil end return true end,
            notice = function(_, _, text) table.insert(g.notices, text) return 1 end },
        storage = { get = function(k) return g.store[k] end, set = function(k, v) g.store[k] = v return true end },
        input = { is_down = function(k) return g.keys ~= nil and g.keys[k] == true end,
            pad_is_down = function(b) return g.pad ~= nil and g.pad[b] == true end },
        menu = { sync = function(json) g.menu = json return true end, poll_cmd = function() return cmd end },
        ui = { on_hud = function(f) g.hud = f end, measure_text = function() return 100 end, draw_rect = function() end, draw_text = function() end },
        on_tick = function(f) table.insert(g.ticks, f) end,
        on_unload = function(f) local older = g.unload; g.unload = function(why) f(why); if older then older(why) end end end,
    }
    function g.click(id, kind, value)
        seq += 1
        cmd = string.format('{"session":"s","seq":%d,"menu_id":"smart_trunk","item_id":"%s","type":"%s","value":%s}', seq, id, kind, tostring(value))
    end
    function g.run(seconds)
        for _ = 1, seconds * 60 do g.time = (g.time or 0) + 1 / 60; table.clear(g.words)
            if g.late and g.time >= g.late.time then local l = g.late; g.late = nil; g.transfer(at(l.guid), at(l.to), l.q) end
            for _, tick in ipairs(g.ticks) do tick(1 / 60) end
            g.press = false; g.hud()
        end
    end
    g.vise = vise
    local menu = SOURCES.menu(vise)
    SOURCES.main(vise, function(name)
        if name == "ui_kit" then
            if opts.no_kit then error("module not found") end
            local loaded = {}
            local function get(module)
                if not loaded[module] then loaded[module] = SOURCES[module](vise, get) end
                return loaded[module]
            end
            local kit = get("ui_kit"); g.kit = kit
            local icon = kit.draw.icon
            kit.draw.icon = function(name, ...) assert(string.sub(name, 1, 4) == "btn_", "loads a picture of the game: " .. name) return icon(name, ...) end
            local draw, frame = kit.draw.text, kit.draw.end_frame
            kit.draw.text = function(words, ...)
                if opts.kit_error then error("no text") end
                assert(not string.find((string.gsub(string.gsub(string.gsub(string.gsub(words, "é", ""), "è", ""), "ñ", ""), "ç", "")), "[\128-\255]"), "makes VISE build a picture of letters: " .. words)
                table.insert(g.words, words)
                if string.find(words, "^%d+$") and g.tile then table.insert(g.words, words .. "X " .. g.tile) end -- a tile: what, and how many
                if not string.find(words, "[\128-\255]") then g.tile = words end
                return draw(words, ...)
            end
            kit.draw.end_frame = function() g.pieces = math.max(g.pieces or 0, kit.draw.count()); frame() end
            return kit
        end
        assert(name == "menu_bridge", name)
        return menu
    end)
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
    eq(g.scale_changes, nil, "automatic tidying leaves the game speed alone")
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

-- The list of the bags ------------------------------------------------------------------------------------------------
local function browsing(opts, fill)
    opts = opts or {}; opts.store = opts.store or { browse = true }; if opts.store.closed == nil then opts.store.closed = true end
    local g = with_cards(opts); g.at = {}
    fill = fill or function() g.bag(g.trunk, { { COKE, 4 }, { JEWEL, 5 }, { 0xC7E59BAC, 2 } }); g.bag(g.trunk, { { 0xBEFB879F, 3 } }) end
    fill(g); g.card(1, g.trunk.parent, "mine"); g.run(5)
    return g
end
local function sees(g, ...)
    local all = table.concat(g.words, "|")
    for _, w in ipairs({ ... }) do assert(string.find(all, w, 1, true), w .. " is not in " .. all) end
end
local function open(g) if #g.words == 0 then g.press = true; g.run(0.5) end end -- it stays open while taking and storing

test("screen: slows only while browsing and restores the previous speed on close or reload", function()
    local g = browsing()
    eq(g.scale_changes, nil)
    g.scale = 0.75
    open(g); g.tap("A", "B"); eq(g.scale, 0.01); eq(g.scale_changes, 1)
    g.tap("B"); eq(g.scale, 0.75)
    g.open = true; g.run(1); g.tap("X"); eq(g.scale, 0.01)
    g.unload("reload"); eq(g.scale, 0.75)
end)

test("screen: runs a pending transfer at the previous speed and slows again after it completes", function()
    local g = browsing({ lag = 0.12 })
    g.scale = 0.75
    open(g); g.tap("A", "A", "DPAD_DOWN"); eq(g.scale, 0.01)
    g.pad = { A = true }; g.run(0.05); g.pad = nil
    assert(g.late); eq(g.scale, 0.75)
    g.run(1); eq(g.late, nil); eq(g.moved, 1); eq(units(g), 14); eq(g.scale, 0.01)
end)

test("screen: a manual move still queued after 0.6 seconds keeps the previous speed", function()
    local g = browsing({ lag = 1 })
    g.scale = 0.75
    open(g); g.tap("A", "A", "DPAD_DOWN", "A"); g.run(0.6)
    assert(g.late); eq(g.scale, 0.75); eq(g.scale_changes, 2)
    g.run(1); eq(g.late, nil); eq(g.moved, 1); eq(units(g), 14); eq(g.scale, 0.01)
end)

test("screen: the final tidy move keeps the previous speed past the check timeout", function()
    local g = browsing({ lag = 2 })
    g.scale = 0.75
    open(g); g.tap("Y"); g.run(1.6)
    assert(g.late); eq(g.scale, 0.75); eq(g.scale_changes, 2)
    g.run(1); eq(g.late, nil); eq(g.moved, 1); eq(#g.trunk.kids, 1); eq(units(g), 14); eq(g.scale, 0.01)
end)

test("screen: a slow move split across two records waits for each one", function()
    local g = browsing({ lag = 0.5 }, function(g)
        g.bag(g.trunk, { { COKE, 1 }, { COKE, 1 } }); g.bag(g.trunk, { { COKE, 1 } })
    end)
    open(g); g.tap("A", "A", "DPAD_DOWN", "RB", "A"); g.run(0.6)
    assert(g.late); eq(g.moved, 2); eq(g.scale, 1); eq(g.scale_changes, 2)
    g.run(1); eq(g.late, nil); eq(#g.trunk.kids, 1); eq(units(g), 3); eq(g.scale, 0.01)
end)

test("screen: a timeout releases the controls but keeps the previous speed until the write lands", function()
    for _, tidy in ipairs({ false, true }) do
        local g = browsing({ lag = 8 })
        g.scale = 0.75
        open(g)
        if tidy then g.tap("Y") else g.tap("A", "A", "DPAD_DOWN", "A") end
        g.run(6.5)
        assert(g.late); eq(g.scale, 0.75); eq(g.scale_changes, 2)
        assert(#g.words > 0 and not string.find(table.concat(g.words, "|"), "MOVENDO"))
        g.tap(tidy and "Y" or "A"); eq(g.moved, 1, "no duplicate while the first move is queued")
        g.run(2); eq(g.late, nil); eq(g.moved, 1); eq(units(g), 14); eq(g.scale, 0.01)
    end
end)

test("screen: respects another script's speed and releases its own if the main tick stops", function()
    local g = browsing(); open(g); g.scale = 0.5; g.tap("B"); eq(g.scale, 0.5)
    g = browsing(); open(g); eq(g.scale, 0.01)
    table.remove(g.ticks, 1); g.run(0.1); eq(g.scale, 1)
end)

test("screen: bags, what is in one, and back; nothing is moved", function()
    local g = browsing(); eq(g.prompt.text, "Bolsas do porta-malas"); eq(g.prompt.bright, true)
    g.pad = { A = true }; open(g); g.pad = nil; g.run(0.2) -- the A that opened it is no pick
    sees(g, "PORTA-MALAS", "BOLSAS: 2", "BOLSA 1", "BOLSA 2", "4X COCAINA", "ORGANIZAR"); eq(g.prompt, nil, "no prompt behind it")
    local function none(g, word) assert(not string.find(table.concat(g.words, "|"), word, 1, true), word) end
    none(g, "%"); none(g, "CHEIA")
    g.tap("DPAD_RIGHT"); sees(g, "3X MACONHA"); g.tap("DPAD_RIGHT", "A"); sees(g, "ESCOLHER", "4X COCAINA", "5X JOIA")
    g.tap("A"); sees(g, "QUANTIDADE", "1 / 4", "PEGAR", "NOVA BOLSA", "BOLSA 2"); none(g, "%")
    g.tap("RB"); sees(g, "4 / 4"); g.tap("LB", "DPAD_RIGHT"); sees(g, "2 / 4"); g.tap("B", "B"); sees(g, "ABRIR"); g.tap("B"); eq(#g.words, 0, "closed")
    g.run(1); assert(g.prompt, "prompt again"); eq(g.moved, 0); eq(units(g), 14)
end)

test("screen: a bag nothing more fits into is called full, also one with more than that in it", function()
    for n, full in pairs({ [7] = false, [8] = true, [12] = true }) do
        local g = browsing(nil, function(g) g.bag(g.trunk, { { COKE, n } }) end); open(g)
        eq(string.find(table.concat(g.words, "|"), "CHEIA", 1, true) ~= nil, full, n .. " cocaine")
        g.tap("A"); eq(string.find(table.concat(g.words, "|"), "CHEIA", 1, true) ~= nil, full)
    end
end)

test("screen: moves the chosen number into another bag and goes on", function()
    local g = browsing(); open(g); g.tap("A", "A", "DPAD_DOWN", "DPAD_RIGHT", "A"); g.run(4) -- 2 of 4 cocaine into bag 2
    eq(g.moved, 1); eq(g.trunk.kids[1].kids[1].q, 2); eq(g.trunk.kids[2].kids[2].q, 2); eq(units(g), 14)
    sees(g, "BOLSA 1", "1 / 2"); g.tap("RB", "A"); g.run(4); eq(g.moved, 2); eq(#g.trunk.kids[1].kids, 2); sees(g, "ESCOLHER")
    -- too full: nothing is sent
    g = browsing(nil, function(g) g.bag(g.trunk, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 7 } }) end); open(g)
    g.tap("A", "A", "DPAD_DOWN", "DPAD_RIGHT"); sees(g, "SEM ESPACO"); g.tap("A"); g.run(2); eq(g.moved, 0)
    -- the last loot of a bag: the bag is gone, back at the bags
    g = browsing(nil, function(g) g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 2 } }) end); open(g)
    g.tap("A", "A", "DPAD_DOWN", "A"); g.run(4); eq(#g.trunk.kids, 1); sees(g, "BOLSAS: 1", "3X COCAINA")
end)

-- The buyers' prices as the game keeps them, sorted by item: { item, price, price ... }
local function sell(g, list)
    table.sort(list, function(a, b) return a[1] < b[1] end)
    local base, obj, tab, at = 0x7FFD91380000, 0x300000000, 0x310000000, 0x320000000
    for i = 0, 15 do g.memory[obj + 0x60 + i * 4] = 0 end
    for _, k in ipairs({ 0, 0x3C, 0x78, 0x80, 0xC8 }) do g.memory[base + k] = g.memory[IMAGE + k] end
    put(g, base + 0xABB9AA8, obj); put(g, obj + 0x60, tab); g.memory[obj + 0x68] = #list; g.memory[obj + 0x6C] = 0
    for i, e in ipairs(list) do
        local entry = tab + (i - 1) * 0x28
        for k = 0, 0x24, 4 do g.memory[entry + k] = 0 end
        g.memory[entry] = e[1]; put(g, entry + 0x18, at); g.memory[entry + 0x20] = #e - 1
        local records = at; at += (#e - 1) * 0x30
        for j = 2, #e do
            local r = records + (j - 2) * 0x30
            for k = 0, 0x2C, 4 do g.memory[r + k] = 0 end
            put(g, r + 0x10, at); g.memory[r + 0x18] = 1; g.memory[at] = 0x7C407083; g.memory[at + 4] = e[j]; at += 8
        end
    end
end

test("screen: kinds of bills are told apart, with what they are worth", function()
    local ONE, THREE, TWO = 0x0E75D177, 0x38AA25DF, 0x20B875FC
    local PRICES = { { ONE, 900, 1000, 400 }, { TWO, 3600, 4000 }, { THREE, 2000, 800 }, { COKE, 800, 1600 }, { 5, 1 }, { 0xFFFFFFF0, 2 } }
    local g = browsing(nil, function(g) sell(g, PRICES); g.bag(g.trunk, { { ONE, 2 }, { TWO, 1 }, { THREE, 3 }, { ONE, 1 } }); g.bag(g.trunk, { { ONE, 1 }, { COKE, 1 } }) end)
    open(g); sees(g, "3X CEDULAS MARCADAS (MEDIAS)", "1X CEDULAS MARCADAS (GRANDES)", "3X CEDULAS MARCADAS (VALIOSAS)", "$13.000", "$2.600", "BOLSAS: 2   $15.600")
    g.tap("A"); sees(g, "CEDULAS MARCADAS (VALIOSAS)", "$6.000", "$4.000", "$3.000"); g.tap("DPAD_RIGHT"); sees(g, "1X CEDULAS MARCADAS (GRANDES)"); g.tap("DPAD_RIGHT"); sees(g, "3X CEDULAS MARCADAS (MEDIAS)"); g.tap("A", "DPAD_DOWN", "DPAD_RIGHT", "DPAD_RIGHT"); sees(g, "QUANTIDADE   $3.000"); g.tap("A"); g.run(4)
    eq(g.moved, 2); eq(units(g), 9); eq(#g.trunk.kids[1].kids, 2); sees(g, "$10.000", "BOLSA 1")
    g = browsing(nil, function(g) sell(g, { { ONE, 1000 } }); g.bag(g.trunk, { { ONE, 1 }, { COKE, 1 } }) end) -- one price is not known: no sum
    open(g); sees(g, "$1.000", "1X COCAINA"); assert(not string.find(table.concat(g.words, "|"), "BOLSAS: 1   $", 1, true))
end)

test("screen: the most valuable first, in order again after every change, still at the same bag and target", function()
    local g = browsing(nil, function(g) sell(g, { { COKE, 1600 }, { JEWEL, 100 } }); g.bag(g.trunk, { { JEWEL, 3 }, { COKE, 1 } }); g.bag(g.trunk, { { JEWEL, 1 }, { COKE, 3 } }) end)
    local function order(...)
        local all, at = table.concat(g.words, "|"), 0
        for _, w in ipairs({ ... }) do at = string.find(all, w, at + 1, true); assert(at, w .. " not in order in " .. all) end
    end
    open(g); order("$4.900", "BOLSA 1", "$1.900", "BOLSA 2", "3X COCAINA", "1X JOIA")
    g.tap("A", "A", "RB", "DPAD_DOWN", "A"); g.run(4); eq(units(g), 8); g.tap("B") -- three cocaine into the other
    order("$6.700", "BOLSA 1", "$100", "BOLSA 2", "1X JOIA"); assert(not string.find(table.concat(g.words, "|"), "3X JOIA", 1, true), "the bag chosen before")
    -- one by one: the target passes the third bag, the second piece still goes there
    g = browsing(nil, function(g) sell(g, { { COKE, 1600 }, { JEWEL, 100 } }); g.bag(g.trunk, { { COKE, 5 } }); g.bag(g.trunk, { { JEWEL, 20 } }); g.bag(g.trunk, { { JEWEL, 5 } }) end)
    open(g); order("$8.000", "BOLSA 1", "$2.000", "BOLSA 2", "$500", "BOLSA 3")
    g.tap("A", "A", "DPAD_DOWN", "DPAD_DOWN", "A"); g.run(4); g.tap("A"); g.run(4); g.tap("B", "B"); g.run(0.2)
    eq(#g.trunk.kids[2].kids, 1, "not into the other one"); eq(#g.trunk.kids[3].kids >= 2, true); eq(units(g), 30); order("$4.800", "BOLSA 1", "$3.700", "BOLSA 2", "$2.000", "BOLSA 3")
end)

test("screen: the HUD is hidden only while it is open", function()
    local g = browsing(); eq(g.hud_on, nil); open(g); eq(g.hud_on, false); eq(g.off, 1); eq(g.map, false); g.tap("B"); g.run(0.5); eq(g.hud_on, true); eq(g.off, 0); eq(g.map, true)
    open(g); eq(g.hud_on, false); eq(g.off, 1); g.y = -8; g.run(1); eq(g.hud_on, true); eq(g.off, 0)
    g.y = -3; g.run(2); open(g); eq(g.hud_on, false); eq(g.off, 1); g.click("browse", "toggle", false); g.run(1); eq(g.hud_on, true); eq(g.off, 0)
end)

test("screen: Y tidies as A does without it", function()
    local g = browsing(); g.open = true; open(g); g.tap("Y"); sees(g, "MOVENDO"); g.run(15); eq(#g.trunk.kids, 1); eq(units(g), 14)
    eq(g.gestures, nil, "no movement behind the screen"); sees(g, "BOLSAS: 1", "BOLSAS LIBERADAS: 1"); assert(not string.find(table.concat(g.words, "|"), "ORGANIZAR")); g.tap("Y"); sees(g, "BOLSAS: 1")
end)

test("screen: Y puts the same loot together if no bag can be freed, the automatic too", function()
    local function fill(g) g.bag(g.trunk, { { COKE, 4 }, { JEWEL, 20 } }); g.bag(g.trunk, { { COKE, 3 }, { JEWEL, 22 } }) end
    local g = browsing(nil, fill); open(g); sees(g, "ORGANIZAR"); g.tap("Y"); g.run(15); eq(#g.trunk.kids, 2); eq(units(g), 49)
    eq(#g.trunk.kids[1].kids + #g.trunk.kids[2].kids, 2); sees(g, "ITENS IGUAIS AGRUPADOS"); assert(not string.find(table.concat(g.words, "|"), "ORGANIZAR"))
    g = browsing({ store = { auto = true } }, fill); g.run(20); eq(#g.trunk.kids, 2); eq(#g.trunk.kids[1].kids + #g.trunk.kids[2].kids, 2); eq(units(g), 49)
    local n = g.moved; g.run(30); eq(g.moved, n, "only once")
end)

test("tidying goes on until there is nothing left: a second press has nothing to do", function()
    for _, auto in ipairs({ true, false }) do
        local g = browsing({ store = { auto = auto, browse = not auto } }, function(g)
            g.bag(g.trunk, { { COKE, 4 }, { JEWEL, 20 } }); g.bag(g.trunk, { { COKE, 3 }, { JEWEL, 22 } }); g.bag(g.trunk, { { COKE, 1 } })
        end)
        if not auto then open(g); g.tap("Y") end
        g.run(25); eq(#g.trunk.kids, 2); eq(#g.trunk.kids[1].kids + #g.trunk.kids[2].kids, 2, "each loot in one bag"); eq(units(g), 50)
        local n = g.moved; g.run(20); eq(g.moved, n)
        if not auto then assert(not string.find(table.concat(g.words, "|"), "ORGANIZAR")) end
    end
end)

test("three ways: the automatic has no prompt and no screen, the screen no other prompt, the menu shows what matters", function()
    local g = browsing({ store = { auto = true, browse = true, closed = true } }); g.run(20); eq(#g.trunk.kids, 1); eq(g.prompt, nil); open(g); eq(#g.words, 0)
    local function menu(...)
        local want = { auto = 1, mix = 1, shortcut = 1 }
        for _, k in ipairs({ ... }) do want[k] = 1 end
        for _, k in ipairs({ "auto", "browse", "closed", "nothing", "movement", "mix", "shortcut" }) do
            eq(string.find(g.menu, '"id":"' .. k .. '"', 1, true) ~= nil, want[k] == 1, k)
        end
    end
    menu(); g.click("auto", "toggle", false); g.run(3); menu("browse", "closed"); eq(g.prompt.text, "Bolsas do porta-malas")
    open(g); sees(g, "BOLSAS: 1"); g.click("auto", "toggle", true); g.run(1); eq(#g.words, 0, "closed by the automatic"); eq(g.prompt, nil)
    g.click("auto", "toggle", false); g.run(1); g.click("browse", "toggle", false); g.run(3); menu("browse", "nothing", "movement"); eq(g.prompt.text, "Nada a organizar")
end)

test("the menu shows the automatic as it is, also after the shortcut", function()
    local g = with_cards({ store = { shortcut = true } }); g.at = {}; g.run(2)
    local shown, id, value = {}, nil, nil
    local function look() -- like the VISE menu: a value it already has for an id stays
        local new = {}
        for i, v in string.gmatch(g.menu, '"id":"([%w_]+)","label":"[^"]*","description":"[^"]*","type":"toggle","value":(%a+)') do
            if shown[i] == nil then new[i] = v == "true" else new[i] = shown[i] end
            if i == "auto" or i == "auto_2" then id, value = i, new[i] end
        end
        shown = new
    end
    local function shortcut()
        for _ = 1, 2 do g.pad = { RB = true, DPAD_DOWN = true }; g.run(0.1); g.pad = { RB = true }; g.run(0.1) end
        g.pad = nil; g.run(1)
    end
    local function click(on) shown[id] = on; g.click(id, "toggle", on); g.run(1) end
    local function same(on) look(); eq(value, on, "menu"); eq(g.store.auto, on, "mod") end
    look(); eq(value, false)
    shortcut(); same(true); shortcut(); same(false); shortcut(); same(true)
    click(false); same(false); click(true); same(true); shortcut(); same(false); click(true); same(true)
    shortcut(); shortcut(); same(true) -- twice before the menu looks
end)

test("the automatic tidies again when mixing is turned on", function()
    local g = world({ store = { auto = true, mix = false } })
    g.bag(g.trunk, { { COKE, 1 } }); g.bag(g.trunk, { { JEWEL, 2 } }); g.run(20); eq(#g.trunk.kids, 2)
    g.click("mix", "toggle", true); g.run(20); eq(#g.trunk.kids, 1)
end)

local function carrying(g, ...)
    g.memory[0x7FFD91380000 + 0x3EAE9ED] = 0xDF027728; g.memory[0x7FFD91380000 + 0x3EAE9F1] = 0xD21B3990
    g.links, g.near = {}, g.near or {}
    for i, loot in ipairs({ ... }) do
        local b = g.bag(g.carried, loot); b.slot = i == 1 and 0x2A0DE6F6 or 0x42ED18B0
        local e = i == 1 and "bag" or "bag2"; g.links[e] = b; table.insert(g.near, e); if i == 1 then g.back = e else g.back2 = e end
    end
end

test("screen: X takes the whole bag along", function()
    local g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 }, { JEWEL, 5 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    open(g); sees(g, "PEGAR BOLSA"); g.tap("X"); sees(g, "MOVENDO"); g.run(15); sees(g, "BOLSAS: 1", "COLOCAR BOLSA"); eq(units(g), 16); eq(#g.trunk.kids, 1); eq(#g.carried.kids, 1); eq(#g.carried.kids[1].kids, 2); eq(g.back, "bag")
    -- one is carried: a second one, the first is left as it is
    g = browsing(nil, function(g) carrying(g, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 4 } }) end)
    g.objects = 1; open(g); g.tap("X"); g.run(15); eq(units(g), 5); eq(#g.carried.kids, 2); eq(g.carried.kids[1].kids[1].q, 1); eq(g.back2, "bag2")
    -- two are carried: not offered
    g = browsing(nil, function(g) carrying(g, { { COKE, 1 } }, { { COKE, 1 } }); g.bag(g.trunk, { { COKE, 4 } }) end)
    open(g); assert(not string.find(table.concat(g.words, "|"), "PEGAR BOLSA")); g.tap("X"); g.run(5); eq(g.moved, 0)
    -- it cannot be seen: the loot goes back into a new bag, the old one is gone
    g = browsing({ store = { browse = true }, not_carried = true }, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    open(g); g.tap("X"); g.run(30); eq(units(g), 11); eq(#g.trunk.kids, 2); eq(#g.carried.kids, 0); eq(g.deleted, true)
    -- more than 100 % in it: what fits, the rest stays
    g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 11 } }) end)
    open(g); g.tap("X"); g.run(15); eq(units(g), 11); eq(g.carried.kids[1].kids[1].q, 8); eq(g.trunk.kids[1].kids[1].q, 3)
end)

test("screen: RB stores the carried bags, their empty ones go", function()
    local function said(g, w) local all = string.lower(table.concat(g.notices, "|") .. "|" .. table.concat(g.words, "|")); assert(string.find(all, w, 1, true), w .. " not in " .. all) end
    local g = browsing(nil, function(g) carrying(g, { { COKE, 3 }, { JEWEL, 2 } }, { { COKE, 8 } }); g.bag(g.trunk, { { COKE, 6 } }) end)
    open(g); sees(g, "COLOCAR BOLSAS"); g.tap("RB"); sees(g, "MOVENDO"); g.run(20)
    eq(units(g), 19); eq(#g.trunk.kids, 3); eq(#g.carried.kids, 0); eq(g.back, nil); eq(g.gone, 2); said(g, "suas bolsas"); eq(g.motions, nil, "trunk closed")
    open(g); sees(g, "BOLSAS: 3"); assert(not string.find(table.concat(g.words, "|"), "COLOCAR BOLSA"))
    -- a bag has the room for all of it: that one, no space is taken; the one with the same loot first
    g = browsing(nil, function(g) carrying(g, { { COKE, 2 } }); g.bag(g.trunk, { { JEWEL, 20 } }); g.bag(g.trunk, { { COKE, 1 } }) end)
    open(g); g.tap("RB"); g.run(15); eq(#g.trunk.kids, 2); eq(g.trunk.kids[2].kids[1].q, 3); eq(g.asked, nil); eq(g.back, nil); said(g, "suas bolsas")
    -- it would fit into two bags, but there is a space: stored as a bag
    g = browsing(nil, function(g) carrying(g, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 6 } }); g.bag(g.trunk, { { COKE, 6 } }) end)
    open(g); g.tap("RB"); g.run(15); eq(#g.trunk.kids, 3); eq(g.trunk.kids[3].kids[1].q, 4)
    -- no bag comes into the trunk: nothing moves, nothing is taken off the back
    g = browsing({ store = { browse = true }, full_trunk = true }, function(g) carrying(g, { { COKE, 3 } }); g.bag(g.trunk, { { COKE, 6 } }) end)
    open(g); g.tap("RB"); g.run(15); eq(g.moved, 0); eq(g.back, "bag"); eq(units(g), 9); said(g, "guardar tudo")
    -- all spaces are taken: shared out among the bags, or if it does not fit it says so and stays open
    local function full(n) return browsing(nil, function(g) carrying(g, { { COKE, n }, { JEWEL, 2 } }); for _ = 1, 6 do g.bag(g.trunk, { { COKE, 7 } }) end end) end
    g = full(5); open(g); g.tap("RB"); g.run(20); eq(#g.trunk.kids, 6); eq(#g.carried.kids, 0); eq(units(g), 49); eq(g.back, nil); said(g, "suas bolsas")
    g = full(7); open(g); g.tap("RB"); sees(g, "SEM ESPACO NO PORTA-MALAS"); g.run(10); eq(g.moved, 0); eq(g.back, "bag")
    g = browsing(nil, function(g) g.trunk.item = 0x1234; carrying(g, { { COKE, 7 } }); g.bag(g.trunk, { { COKE, 7 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    open(g); g.tap("RB"); g.run(15); eq(#g.trunk.kids, 2); eq(g.moved, 0)
    -- two bags, one space: the first is stored, the second stays
    g = browsing(nil, function(g) carrying(g, { { COKE, 7 } }, { { COKE, 8 } }); for _ = 1, 5 do g.bag(g.trunk, { { COKE, 7 } }) end end)
    open(g); g.tap("RB"); g.run(20); eq(#g.trunk.kids, 6); eq(#g.carried.kids, 1); eq(g.gone, 1); eq(g.back, "bag2"); eq(units(g), 50); said(g, "sem espa")
    -- the other way round: what cannot be stored does not keep the other from it
    g = browsing(nil, function(g) carrying(g, { { COKE, 8 } }, { { COKE, 1 } }); for _ = 1, 6 do g.bag(g.trunk, { { COKE, 7 } }) end end)
    open(g); g.tap("RB"); g.run(20); eq(units(g), 51); eq(#g.carried.kids, 1); eq(g.carried.kids[1].kids[1].q, 8); said(g, "sem espa")
    -- another thing on the back is left alone
    g = browsing(nil, function(g) carrying(g, { { COKE, 3 } }); g.links = {}; g.bag(g.trunk, { { COKE, 6 } }) end)
    open(g); g.tap("RB"); g.run(15); eq(#g.trunk.kids, 2); eq(g.back, "bag"); eq(g.gone, nil)
    -- not carrying any: not offered
    g = browsing(); open(g); assert(not string.find(table.concat(g.words, "|"), "COLOCAR BOLSA"))
end)

test("screen: stores at once, also with the trunk open", function()
    local g = browsing({}, function(g) carrying(g, { { COKE, 5 } }); g.bag(g.trunk, { { COKE, 6 } }) end)
    g.open = true; open(g); g.tap("RB"); g.run(5); eq(#g.trunk.kids, 2); eq(units(g), 11); eq(g.back, nil); eq(#g.carried.kids, 0); eq(g.motions, nil)
end)

test("screen: take a bag, store it, take it again without closing; the last one too", function()
    local g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    open(g); for _ = 1, 3 do g.tap("X"); g.run(8); eq(#g.carried.kids, 1); eq(#g.trunk.kids, 1); g.tap("RB"); g.run(8); eq(#g.carried.kids, 0); eq(#g.trunk.kids, 2); eq(units(g), 11) end
    g.tap("B"); eq(#g.words, 0); g.run(3); eq(g.off, 0)
    g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }) end)
    open(g); g.tap("X"); g.run(10); sees(g, "PORTA-MALAS VAZIO", "COLOCAR BOLSA"); assert(not string.find(table.concat(g.words, "|"), "COLOCAR BOLSAS"), "only one"); eq(g.back, "bag"); eq(units(g), 4)
    g.tap("RB"); g.run(8); sees(g, "BOLSAS: 1"); eq(g.back, nil); eq(units(g), 4); eq(#g.trunk.kids, 1); g.tap("B"); g.run(3); eq(#g.words, 0); eq(g.off, 0)
    g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    open(g); g.tap("X"); g.y = -8; g.run(10); eq(#g.words, 0); eq(units(g), 11); eq(#g.carried.kids, 1); eq(g.back, "bag"); eq(g.off, 0)
end)

test("screen: an empty trunk, with bags to store or without any; no button there does harm", function()
    local g = browsing(nil, function(g) carrying(g, { { COKE, 3 } }, { { JEWEL, 2 } }) end); open(g); sees(g, "PORTA-MALAS VAZIO", "COLOCAR BOLSAS")
    g.tap("RB"); g.run(12); eq(#g.carried.kids, 0); eq(units(g), 5); sees(g, "BOLSAS: 1"); eq(#g.trunk.kids, 1, "the second fits into the first")
    g = browsing(nil, function() end); open(g); sees(g, "PORTA-MALAS VAZIO")
    g.tap("A", "X", "Y", "RB", "LB", "DPAD_RIGHT", "DPAD_DOWN"); g.run(2); sees(g, "PORTA-MALAS VAZIO"); eq(g.moved, 0); g.tap("B"); g.run(1); eq(#g.words, 0)
end)

test("X in the game's own loadout (LB held, slow motion) is the game's", function()
    local X = 0xE3BF959B
    local function blocked(g) g.blocked = {}; g.run(0.3); return g.blocked[X] == true end
    local g = browsing({ store = { browse = true, closed = false } }); g.open = true; g.run(1); eq(blocked(g), true)
    g.pad = { LB = true }; eq(blocked(g), false, "LB, not slow yet"); g.scale = 0.1; eq(blocked(g), false)
    g.pad = { LB = true, X = true }; g.run(0.1); eq(#g.words, 0); eq(blocked(g), false)
    g.pad = { X = true }; g.scale = nil; g.run(1); eq(#g.words, 0, "still held as the loadout closes: no press"); g.pad = nil; eq(blocked(g), true)
    g.scale = 0.1; g.run(0.1); g.key = true; g.run(0.1); g.key = nil; eq(#g.words, 0, "keyboard"); eq(blocked(g), false); g.scale = nil; eq(blocked(g), true)
    g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 2")
end)

test("X with an animal or a thing that is no bag in the hands is the game's", function()
    local X = 0xE3BF959B
    local function given(g) g.run(0.5); g.blocked = {}; g.tap("X"); g.run(0.3); return not g.blocked[X] and #g.words == 0 end
    for _, bags in ipairs({ 0, 1 }) do -- also with a bag on the back
        local g = browsing({ store = { browse = true, closed = false } }, function(g)
            if bags == 1 then carrying(g, { { COKE, 1 } }) else carrying(g) end
            g.bag(g.trunk, { { COKE, 4 } })
        end)
        g.open = true; g.run(1); g.blocked = {}; g.run(0.3); eq(g.blocked[X], true)
        g.hands, g.animal = "deer____________", true; eq(given(g), true, "animal")
        if bags == 1 then
            g.bag_first = true; eq(given(g), true, "the bag is named first"); g.hands = nil; g.blocked = {}; g.run(0.5); eq(g.blocked[X], true, "only the bag"); g.hands, g.bag_first = "deer____________", nil
        end
        if bags == 0 then g.hands, g.animal = "box", false; eq(given(g), true, "thing") end
        g.hands = nil; g.run(0.5); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 1")
    end
    local g = browsing(); g.hands, g.animal = "deer____________", true; g.run(1); eq(g.prompt, nil, "closed trunk"); g.hands = nil; g.run(1); eq(g.prompt.text, "Bolsas do porta-malas")
end)

test("a person put into the trunk: X stays the game's until they are out and away, an animal does not do that", function()
    local X, WHO = 0xE3BF959B, "person__________"
    for _, human in ipairs({ true, false }) do
        local g = browsing({ store = { browse = true, closed = false } }, function(g) g.bag(g.trunk, { { COKE, 4 } }) end)
        local at, coords = 199, g.natives["ENTITY::GET_ENTITY_COORDS"]
        local near = g.near or {}; g.near = table.clone(near); table.insert(g.near, WHO)
        g.natives["PED::IS_PED_HUMAN"] = function(e) return e == WHO and human end
        g.natives["ENTITY::GET_ENTITY_COORDS"] = function(e, ...) if e == WHO then return 100, at, 10 end return coords(e, ...) end
        local function ours() g.blocked = {}; g.run(0.5); return g.blocked[X] == true end
        g.open = true; g.run(1); eq(ours(), true, "before")
        g.hands, g.animal = WHO, true; g.run(0.5); eq(ours(), false, "carried")
        g.hands = nil; g.run(0.5); eq(ours(), not human, "in the trunk"); g.tap("X"); g.run(0.3); eq(#g.words == 0, human)
        if human then
            g.y = -30; g.run(1); g.y = -3; g.run(1); eq(ours(), false, "after coming back")
            g.hands = WHO; g.run(0.5); eq(ours(), false, "taken out"); g.hands = nil; at = 260; g.run(0.5); eq(ours(), true, "left somewhere else")
            at = 199; g.run(0.5); eq(ours(), false); g.near = near; g.run(0.5); eq(ours(), true, "gone from the game")
        end
    end
end)

test("an animal in the trunk: on the screen behind the bags, the game's list hands it over", function()
    local X, GOOSE = 0xE3BF959B, 0xA73CBBBA
    local function with(bags)
        return browsing({ store = { browse = true } }, function(g)
            for _ = 1, bags do g.bag(g.trunk, { { COKE, 4 } }) end
            g.animal_kept = g.bag(g.trunk, {}); g.animal_kept.item, g.animal_kept.slot = GOOSE, 0x334BDC73
            g.labels = { [GOOSE] = "Ganso-do-Canadá (Imaculada)" }
        end)
    end
    local g = with(1); g.open = true; g.run(1); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 1", "ANIMAIS: 1", "GANSO-DO-CANADA", "IMACULADA", "BOLSA 1")
    g.tap("A", "A"); for _, w in ipairs(g.words) do assert(not string.find(w, "BOLSA 2")) end -- no place for loot
    g.tap("B", "B", "DPAD_RIGHT", "A"); sees(g, "ANIMAIS: 1") -- nothing to open
    g.tap("X"); g.run(3); eq(#g.words, 0, "closed"); g.blocked = {}; g.run(0.3); eq(g.blocked[X], nil, "the game's X"); g.tap("X"); eq(#g.words, 0); eq(g.moved, 0)
    g.hands, g.animal = "goose___________", true; g.run(0.5); table.remove(g.trunk.kids); g.hands = nil; g.run(6); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 1"); g.tap("B")
    g = with(0); g.open = true; g.run(1); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 0", "ANIMAIS: 1")
    g.labels[GOOSE] = "Гусь (Идеальный)"; g.run(0.3); sees(g, "ANIMAL")
    g = with(2); g.run(1); eq(#g.trunk.kids, 3); g.click("auto", "toggle", true); g.run(20); eq(#g.trunk.kids, 2, "tidying leaves it alone"); eq(g.trunk.kids[#g.trunk.kids].item == GOOSE or g.trunk.kids[1].item == GOOSE, true)
end)

-- What lies in the car as the game's memory has it: handles, pools and the parts of entities
local CARN, GOOSEN = "trunkcar________", "goose___________"
local function lying(g, at, list)
    local B = 0x7FFD91380000
    local function word(text, i) return (string.unpack("<I4", text, i * 4 + 1)) end
    if at == "all" then
        g.memory[B + 0x7445E40] = 1; put(g, B + 0x7445E48, 0x300000000)
        for i = 0, 3 do g.memory[0x300000000 + i * 4] = 0x80808080 end
        g.memory[0x300000000] = 0x80800000 + 0x48 + 0x54 * 256 -- the marks: lowest 7 bits of the hash of each handle
        for i, name in ipairs({ CARN, GOOSEN }) do
            local entry, holder, entity = 0x300000010 + (i - 1) * 24, 0x301000000 + i * 0x100, 0x302000000 + i * 0x1000
            for k = 0, 3 do g.memory[entry + k * 4] = word(name, k) end
            put(g, entry + 16, holder); put(g, holder + 0x18, entity)
            g.memory[entity + 0x9C] = 0x00400000 + i; put(g, entity + 0x10, 0x303000000 + i * 0x100)
            put(g, 0x303000000 + i * 0x100, 0x304000000); put(g, 0x303000000 + i * 0x100 + 8, 0x303000040 + i * 0x100) -- another extension first
            for k = 0, 3 do g.memory[0x304000008 + k * 4] = 0x1234 end
            put(g, 0x303000040 + i * 0x100, 0x305000000 + i * 0x100); put(g, 0x303000048 + i * 0x100, 0)
            for k = 0, 3 do g.memory[0x305000008 + i * 0x100 + k * 4] = word(name, k) end
            g.memory[0x306000100 + i * 4] = 0x80000000 + 131072
        end
        put(g, B + 0xABBE7C0, 0x306000000); put(g, 0x306000000, 0x302000000); g.memory[0x306000008] = 0x1000; put(g, 0x306000028, 0x306000100); g.memory[0x306000030] = 0x80000000
        local T = B + 0xABBF3B0
        g.memory[T + 0x14] = 2; put(g, T + 0x20, 0x307000000); put(g, T + 0x30, 0x307001000); g.memory[T + 0x58] = 0x0000FF * 0 + 0x01 * 256; g.memory[T + 0x5C] = 0
        put(g, 0x307001000, 0x308000000); put(g, 0x307001008, 0x3000); put(g, 0x307001010, 0x309000000); put(g, 0x307001018, 0x2000)
        g.memory[0x307000004] = 0xFFFF0000; g.memory[0x307000008] = 0x0000FFFF -- the car holds, the goose is an item
    end
    g.memory[0x308000014] = #list
    for i, ref in ipairs(list) do g.memory[0x308000058 + (i - 1) * 0x90] = ref end
end

local function handing(opts)
    local GOOSE = 0xA73CBBBA
    opts.store = { browse = true, animals = opts.animals }
    local g = with_cards(opts); g.at = {}
    g.bag(g.trunk, { { COKE, 4 } })
    if opts.item then
        g.kept = g.bag(g.trunk, {}); g.kept.item, g.kept.slot = opts.item, 0x334BDC73
        function g.link(on) for i, v in ipairs({ 0, 0x80000000, 0, g.kept.id }) do g.memory[0x309001038 + i * 4 - 4] = on and v or 0 end end
        g.link(not opts.unlinked)
    end
    lying(g, "all", opts.gone and {} or { 0x00400002 })
    if opts.other_game then g.memory[0x7FFD91380000 + 0x7445E40] = 3 end
    g.card(1, g.trunk.parent, CARN); table.insert(g.near, GOOSEN)
    local n = g.natives
    local is_ped = n["ENTITY::IS_ENTITY_A_PED"]
    n["ENTITY::IS_ENTITY_A_PED"] = function(e) return e == GOOSEN and not opts.a_box or is_ped(e) end
    n["ENTITY::GET_ENTITY_MODEL"] = function(e) return e == GOOSEN and "0x19C29F14560B5178" or "model " .. e end
    n["PED::_GET_PED_DAMAGE_CLEANLINESS"] = function() return opts.clean or 3 end
    n["0x1B73B694CB0FF758"] = function(_, i) return i == 1 and 0x35682464 or 0 end
    n["TASK::_REQUEST_CARRIABLE_CONFIG"] = function() end
    n["TASK::_HAS_REQUESTED_CARRIABLE_CONFIG_LOADED"] = function() return true end
    n["ENTITY::IS_ENTITY_VISIBLE"] = function() return g.shown == true end
    n["ENTITY::SET_ENTITY_VISIBLE"] = function(e, on) eq(e, GOOSEN); g.shown = on end
    n["ENTITY::DELETE_ENTITY"] = function() error("never") end
    n["ENTITY::GET_CARRIABLE_ENTITY_STATE"] = function() return 7 end
    g.memory[0x7FFD91380000 + 0x3EA4A85] = 0xFBC36CF7; g.memory[0x7FFD91380000 + 0x3EA4A89] = 0x5C1D1191
    n["INVENTORY::_INVENTORY_USE_STACKABLE_ITEM"] = function(inv, r)
        eq(inv, g.inv); eq(g.hands, GOOSEN, "in the hands first"); eq(g.memory[0x308000014], 0, "out of the car first"); g.spent = (g.spent or 0) + 1
        local kind = buffer.readu32(r, 0) + buffer.readu32(r, 4) * 4294967296
        eq(g.memory[kind + 0x10], 0xFBC36CF7); eq(buffer.readu32(r, 8), 0x9E01FDAB); eq(buffer.readu32(r, 0x20), g.kept.id); eq(buffer.readu32(r, 0x28), 1)
        g.remove(g.kept); return 5
    end
    n["TASK::TASK_CARRIABLE"] = function(e, config, _, place)
        eq(e, GOOSEN); eq(config, 0); eq(place, 0); g.given = (g.given or 0) + 1
        if opts.falls and not g.fell then g.fell = true; g.shown = true; lying(g, "list", {}); return end -- out of the car, not into the hands
        if g.fell then eq(g.shown, false, "the fall is not seen") end; if opts.lost then lying(g, "list", {}) elseif not opts.slips then g.fell = nil; g.hands, g.animal = GOOSEN, true; lying(g, "list", {}) end
    end
    g.open = true; g.run(6); g.tap("X"); g.run(1)
    return g
end

test("an animal lying in the car is on the screen, with or without an item, and only once", function()
    local g = handing({}); sees(g, "BOLSAS: 1", "ANIMAIS: 1")
    g = handing({ item = 0xA73CBBBA }); sees(g, "BOLSAS: 1", "ANIMAIS: 1")
    g = handing({ item = 0xA73CBBBA, unlinked = true }); sees(g, "ANIMAIS: 1")
    g = handing({ item = 0x1234, clean = 2 }); sees(g, "ANIMAIS: 1"); eq(g.store.animals["00001234"], "0x19C29F14560B5178|2", "known by its link")
    g = handing({ gone = true }); assert(not string.find(table.concat(g.words, "|"), "ANIMAIS")); lying(g, "list", { 0x00400002 }); g.run(2); sees(g, "ANIMAIS: 1")
    lying(g, "list", { 0x00800002 }); g.run(2); assert(not string.find(table.concat(g.words, "|"), "ANIMAIS"), "an old reference")
    g = handing({ a_box = true }); assert(not string.find(table.concat(g.words, "|"), "ANIMAIS"))
end)

test("an animal is handed over by the mod: the very one in the car, no copy, nothing deleted", function()
    for _, item in ipairs({ false, 0xA73CBBBA, 0x1234 }) do
        local g = handing({ item = item or nil }); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6)
        eq(g.given, 1); eq(g.spent, item and 1 or nil); eq(g.hands, GOOSEN); eq(g.shown, true); eq(#g.trunk.kids, 1); eq(#g.words, 0)
        g.hands = nil; lying(g, "list", { 0x00400002 }); g.run(3); g.tap("X"); g.run(1); sees(g, "BOLSAS: 1", "ANIMAIS: 1") -- stored again
        g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.given, 2, "and out again"); eq(g.hands, GOOSEN)
    end
end)

test("an animal just stored: its item comes a moment later and is not left behind", function()
    local g = handing({ item = 0x1234, unlinked = true }); g.link(true); g.run(1); sees(g, "ANIMAIS: 1")
    g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.given, 1); eq(g.spent, 1); eq(#g.trunk.kids, 1)
end)

test("an animal stored again has a new item: shown once, and that one goes when it is taken out again", function()
    for _, clean in ipairs({ 3, 2 }) do -- known by its model, or only by the link
        local g = handing({ item = 0xA73CBBBA, clean = clean }); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.spent, 1)
        g.hands = nil; lying(g, "list", { 0x00400002 }); g.kept = g.bag(g.trunk, {}); g.kept.item, g.kept.slot = 0xA73CBBBA, 0x334BDC73; g.run(1); g.link(true); g.run(3)
        g.tap("X"); g.run(1); sees(g, "ANIMAIS: 1"); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.spent, 2); eq(#g.trunk.kids, 1)
    end
end)

test("an animal that cannot be handed over stays in the trunk", function()
    local g = handing({ slips = true, item = 0xA73CBBBA }); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.given, 5); eq(g.spent, nil); eq(#g.trunk.kids, 2); eq(g.shown, false); eq(g.hands, nil)
    g.tap("X"); g.run(1); sees(g, "ANIMAIS: 1")
    g = handing({ lost = true }); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(1); eq(g.shown, false); g.run(5); eq(g.given, 5); eq(g.shown, true, "on the ground: never left hidden")
    g = handing({ falls = true }); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(3); eq(g.given, 2, "once more, then never again"); eq(g.hands, GOOSEN); eq(g.shown, true)
    g = handing({ other_game = true, item = 0xA73CBBBA }); sees(g, "ANIMAIS: 1"); g.tap("DPAD_RIGHT"); g.tap("X"); g.run(6); eq(g.given, nil, "the game's list"); eq(#g.trunk.kids, 2)
end)

test("the mod learns which animal an item is when it is stored or taken out", function()
    local E = "goose___________"
    for _, way in ipairs({ "stored", "taken" }) do
        local g = browsing(nil, function(g) g.bag(g.trunk, { { COKE, 4 } }); if way == "taken" then g.kept = g.bag(g.trunk, {}); g.kept.item = 0x1234 end end)
        g.natives["ENTITY::GET_ENTITY_MODEL"] = function(e) return e == E and "0xF16C7BAD00000001" or "model " .. e end
        g.natives["PED::_GET_PED_DAMAGE_CLEANLINESS"] = function() return 2 end
        g.open = true; g.run(3); eq(g.store.animals, nil)
        g.hands, g.animal = E, true
        if way == "stored" then g.run(1); g.hands = nil; local k = g.bag(g.trunk, {}); k.item = 0x1234 else g.remove(g.kept) end
        g.run(5); eq(g.store.animals and g.store.animals["00001234"], "0xF16C7BAD00000001|2", way)
    end
end)

test("X right after walking up to the open trunk is ours", function()
    local g = browsing({ store = { browse = true, closed = false } }); g.open = true; g.y = -8; g.run(3)
    g.blocked = {}; g.y = nil; g.run(0.1); eq(g.blocked[0xE3BF959B], true); g.tap("X"); g.run(0.2); sees(g, "BOLSAS: 2")
    g = browsing(); g.y = -8; g.run(3); g.y = nil; g.run(0.3); eq(g.prompt, nil, "the prompt still waits"); g.run(0.6); eq(g.prompt.text, "Bolsas do porta-malas")
end)

test("X right after loading waits for the bags, the game does not get it", function()
    local g = with_cards({ store = { browse = true } }); g.at = {}; g.open = true; g.bag(g.trunk, { { COKE, 4 } }); g.card(1, g.trunk.parent, "mine")
    local many = g.add(g.trunk.parent.parent.parent, 0x7777); for _ = 1, 3000 do g.add(many, 0x7778) end -- much to read
    for _ = 1, 200 do g.run(0.05); if g.blocked and g.blocked[0xE3BF959B] then break end end
    eq(#g.words, 0); g.pad = { X = true }; g.run(0.1); g.pad = nil; eq(#g.words, 0, "not read yet"); g.blocked = {}; g.run(0.1); eq(g.blocked[0xE3BF959B], true)
    g.run(8); sees(g, "BOLSAS: 1"); g.tap("B"); g.run(3); eq(#g.words, 0, "only once")
    -- away from the trunk they are read as well, so that nothing has to wait there
    g = with_cards({ store = { browse = true } }); g.at = {}; g.open = true; g.y = -8; g.bag(g.trunk, { { COKE, 4 } }); g.card(1, g.trunk.parent, "mine"); g.run(8)
    g.y = nil; g.run(0.1); g.tap("X"); g.run(0.2); sees(g, "BOLSAS: 1")
end)

test("store: every space of the trunk is used, in a trunk of 2, 4, 6, 8 or 10", function()
    for item, room in pairs({ [0x37055C7C] = 2, [0x53511513] = 4, [0xD9F82267] = 6, [0x151E18AE] = 8, [0xC6986959] = 10, [0x1234] = 2 }) do
        for _, left in ipairs({ 1, 0 }) do
            local g = browsing(nil, function(g)
                carrying(g, { { COKE, 8 } }); g.trunk.item = item
                for _ = 1, room - left do g.bag(g.trunk, { { COKE, 8 } }) end
            end)
            open(g); g.tap("RB"); g.run(8)
            eq(#g.trunk.kids, room, "trunk of " .. room .. ", free: " .. left); eq(#g.carried.kids, 1 - left)
        end
    end
end)

test("X at the trunk opens the screen, the game does not get it; elsewhere it is the game's", function()
    local X = 0xE3BF959B
    local function blocked(g) g.blocked = {}; g.run(0.3); return g.blocked[X] == true end
    local function browsing_open(opts, fill) local g = browsing(opts, fill); g.open = true; g.run(1); return g end
    local g = browsing_open(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }); g.bag(g.trunk, { { COKE, 7 } }) end)
    eq(blocked(g), true); g.pad = { X = true }; g.run(1); sees(g, "BOLSAS: 2"); eq(#g.carried.kids, 0, "the X that opened it takes nothing"); eq(blocked(g), true, "also while the screen is open"); g.pad = nil; g.run(0.2)
    g.tap("X"); g.run(8); eq(#g.carried.kids, 1); g.tap("B"); g.run(2); eq(#g.words, 0); eq(blocked(g), true)
    -- held while walking up to it: no press
    g = browsing_open(); g.y = -8; g.run(2); eq(blocked(g), false); g.pad = { X = true }; g.y = nil; g.run(3); eq(#g.words, 0)
    -- an empty trunk: the screen as well, with bags to store or without any; no button there does harm
    g = browsing_open(nil, function(g) carrying(g, { { COKE, 3 } }, { { JEWEL, 2 } }) end); eq(blocked(g), true); g.tap("X"); g.run(0.3); sees(g, "PORTA-MALAS VAZIO", "COLOCAR BOLSAS")
    g.tap("RB"); g.run(12); eq(#g.carried.kids, 0); eq(units(g), 5); sees(g, "BOLSAS: 1"); eq(#g.trunk.kids, 1, "the second fits into the first")
    g = browsing_open(nil, function() end); eq(blocked(g), true); g.tap("X"); g.run(0.3); sees(g, "PORTA-MALAS VAZIO")
    g.tap("A", "X", "Y", "RB", "LB", "DPAD_RIGHT", "DPAD_DOWN"); g.run(2); sees(g, "PORTA-MALAS VAZIO"); eq(g.moved, 0); g.tap("B"); g.run(1); eq(#g.words, 0)
    -- with the trunk closed it is the game's, unless the option is on
    g = browsing({ store = { browse = true, closed = false } }); eq(blocked(g), false); g.tap("X"); eq(#g.words, 0); g.open = true; g.run(1); eq(blocked(g), true); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 2")
    g.y = -8; g.run(5); eq(#g.words, 0); eq(blocked(g), false, "walked away")
    -- no prompt of ours at the open trunk; closed, with the option: ours for A, and the X is the game's
    g = browsing(); eq(g.prompt.text, "Bolsas do porta-malas"); eq(blocked(g), false); g.tap("X"); eq(#g.words, 0); g.open = true; g.run(1); eq(g.prompt, nil); eq(blocked(g), true)
    -- keyboard: the control instead of the pad
    g.key = true; g.run(0.1); g.key = nil; g.run(0.3); sees(g, "BOLSAS: 2"); g.tap("B"); g.run(3); eq(#g.words, 0); eq(g.prompt, nil); eq(blocked(g), true)
    -- the option is off
    g = browsing_open({ store = {} }); eq(blocked(g), false); g.tap("X"); eq(#g.words, 0)
end)

test("screen: left alone it stays and the game gets nothing; it closes itself only if no button ever arrived", function()
    local X = 0xE3BF959B
    local g = browsing(); g.open = true; g.run(1); g.tap("X"); g.run(20); sees(g, "BOLSAS: 2"); eq(g.prompt, nil); g.blocked = {}; g.run(0.3); eq(g.blocked[X], true)
    eq(g.off, 1, "the controls stay off"); g.run(15); eq(#g.words, 0, "closed"); eq(g.off, 0)
    g.run(1); g.tap("X"); g.run(0.3); g.tap("DPAD_RIGHT"); g.run(120); sees(g, "BOLSAS: 2"); eq(g.off, 1); g.tap("B"); g.run(3); eq(#g.words, 0); eq(g.off, 0)
    g.tap("X"); g.run(120); sees(g, "BOLSAS: 2") -- the buttons are known to arrive
end)

test("screen: goes on as soon as the game is done, and waits for a slow one", function()
    local function busy(g) local n = 0; while string.find(table.concat(g.words, "|"), "MOVENDO") do g.run(1 / 60 + 0.001); n += 1; assert(n < 1500, "never done") end return n / 60 end
    local function fill(g) carrying(g); g.bag(g.trunk, { { COKE, 2 }, { JEWEL, 5 }, { 0xBEFB879F, 1 } }); g.bag(g.trunk, { { COKE, 1 }, { JEWEL, 2 } }) end
    local report = {}
    for _, lag in ipairs({ 0, 0.03, 0.12 }) do
        local g = browsing({ store = { browse = true }, lag = lag > 0 and lag or nil }, fill); local all = units(g)
        local function did(name, limit) local time = busy(g); eq(units(g), all, name); eq(g.late, nil, name); table.insert(report, string.format("%s %.2f s", name, time)); assert(time < limit, name .. " " .. time) end
        open(g); g.pad = { X = true }; g.run(0.05); g.pad = nil; g.run(0.05); did("take", 1.2); eq(#g.carried.kids, 1)
        g.pad = { RB = true }; g.run(0.05); g.pad = nil; g.run(0.05); did("store", 1.2); eq(#g.carried.kids, 0)
        g = browsing({ store = { browse = true }, lag = lag > 0 and lag or nil }); all = units(g); open(g); g.pad = { Y = true }; g.run(0.05); g.pad = nil; g.run(0.05); did("tidy", 1.6); eq(#g.trunk.kids, 1)
    end
    print("    " .. table.concat(report, ", "))
end)

test("screen: names the keys if the keyboard is used, the buttons with the controller", function()
    local function key(g, name) g.keys = { [name] = true }; g.run(0.1); g.keys = nil; g.run(0.1) end
    local function shown(g, on) for _, word in ipairs({ "ENTER", "ESPACO", "ESC" }) do eq(table.find(g.words, word) ~= nil, on, word) end end
    local g = browsing(); g.open = true; g.run(1)
    g.keys = { SPACE = true }; g.key = true; g.run(0.1); g.key = nil; g.keys = nil; g.run(0.3); sees(g, "BOLSAS: 2"); shown(g, true)
    g.tap("DPAD_RIGHT"); g.run(0.5); shown(g, false); key(g, "LEFT"); shown(g, true)
    key(g, "RETURN"); sees(g, "ESCOLHER"); key(g, "BACK"); key(g, "BACK"); g.run(3); eq(#g.words, 0)
    g.tap("X"); g.run(0.5); sees(g, "BOLSAS: 2"); shown(g, false) -- opened with the controller
    g.run(0.5); key(g, "F"); g.run(10); sees(g, "BOLSAS: 1"); eq(units(g), 14)
end)

test("screen: a key that is a button of the game's as well does one thing only; the camera stands still", function()
    local g = browsing(); g.open = true; g.run(1); g.tap("X"); g.run(0.3); eq(g.blocked[0xA987235F], true); eq(g.blocked[0xD2047988], true)
    g.keys = { RETURN = true }; g.run(0.1); g.keys = nil; g.run(0.1); g.keys = { RETURN = true }; g.run(0.1); g.keys = nil; g.run(0.1); sees(g, "1 / 4")
    g.keys = { E = true }; g.pad = { DPAD_RIGHT = true }; g.run(0.1); g.keys, g.pad = nil, nil; g.run(0.1); sees(g, "4 / 4")
    g.keys = { Q = true }; g.pad = { RB = true }; g.run(0.1); g.keys, g.pad = nil, nil; g.run(0.1); sees(g, "1 / 4")
end)

test("screen: mouse: a pointer, choosing and clicking; the camera stays where it was", function()
    local g = browsing(); g.open = true; g.run(1); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 2")
    local x, y = 960, 540
    local function to(nx, ny)
        while math.abs(nx - x) > 1 or math.abs(ny - y) > 1 do
            local dx, dy = math.clamp(nx - x, -300, 300), math.clamp(ny - y, -300, 300)
            g.heading -= dx / 700; g.pitch -= dy / 700; x += dx; y += dy; g.run(1 / 60 + 0.001)
        end
        g.run(0.1); assert(math.abs(g.heading - 3.1) < 0.001 and math.abs(g.pitch + 0.3) < 0.001, "camera " .. g.heading .. " " .. g.pitch)
    end
    local function click(button, pad) g.keys = { [button or "LMB"] = true }; g.pad = { [pad or "A"] = true }; g.run(0.1); g.keys = nil; g.run(0.05); g.pad = nil; g.run(0.3) end
    to(1000, 800); click(); sees(g, "BOLSAS: 2") -- nothing there, although the game says "accept"
    to(400, 300); sees(g, "3X MACONHA"); click(); sees(g, "ESCOLHER", "3X MACONHA") -- the second card
    click("RMB", "B"); sees(g, "BOLSAS: 2"); to(200, 300); sees(g, "4X COCAINA"); click(); to(200, 540); click(); sees(g, "CONFIRMAR", "1 / 4")
    to(1780, 466); click(); sees(g, "2 / 4"); click(); sees(g, "3 / 4"); to(1636, 466); click(); sees(g, "2 / 4")
    to(1300, 600); click(); g.run(10); eq(units(g), 14); eq(g.moved, 1, "one click, one transfer"); local found = 0; for _, bag in ipairs(g.trunk.kids) do for _, loot in ipairs(bag.kids) do if loot.item == COKE and loot.q == 2 then found += 1 end end end; eq(found, 2, "two of four")
    -- a click on the words at the bottom
    click("RMB", "B"); sees(g, "ESCOLHER"); click("RMB", "B"); sees(g, "BOLSAS: 2"); to(1850, 1037); click(); g.run(3); eq(#g.words, 0, "left")
    g.heading = 1; g.run(1); eq(g.heading, 1, "the camera is free again"); eq(g.still, false); eq(g.cams, 0)
    g.tap("X"); g.run(0.3); eq(g.still, true); eq(g.cams, 1); g.y = -8; g.run(4); eq(g.still, false, "walked away"); eq(g.cams, 0)
    g.y = nil; g.run(3); g.tap("X"); g.run(0.3); eq(g.still, true); g.unload("reload"); eq(g.still, false, "script reloaded"); eq(g.cams, 0)
end)

test("screen: Esc leaves it and does not open the pause menu, afterwards it does", function()
    local ESC, ESC2 = 0xD82E0BD2, 0x4A903C11
    local function kept(g) g.blocked = {}; g.run(0.05); return g.blocked[ESC] == true and g.blocked[ESC2] == true end
    local g = browsing(); g.open = true; g.run(1); eq(kept(g), false); g.tap("X"); g.run(0.3); eq(kept(g), true)
    g.keys = { ESCAPE = true }; g.run(0.1); eq(#g.words, 0, "closed"); eq(kept(g), true); g.run(2); eq(kept(g), true, "still held")
    g.keys = nil; eq(kept(g), true); g.run(0.5); eq(kept(g), false)
    g.tap("X"); g.run(0.3); g.keys = { RETURN = true }; g.run(0.1); g.keys = nil; g.run(0.1); sees(g, "ESCOLHER"); g.keys = { ESCAPE = true }; g.run(0.1); g.keys = nil; g.run(0.1); sees(g, "BOLSAS: 2") -- one step back only
end)

test("option: the bags with the trunk closed, off at first: only while it is open", function()
    local g = browsing({ store = { browse = true, closed = false } }); eq(g.prompt, nil); g.tap("X"); eq(#g.words, 0)
    g.open = true; g.run(1); eq(g.prompt, nil); g.open = false; g.run(1); eq(g.prompt, nil); g.open = true; g.run(1); g.tap("X"); g.run(0.3); sees(g, "BOLSAS: 2"); g.tap("B"); g.run(3)
    g.open = false; g.run(1); g.click("closed", "toggle", true); g.run(1); eq(g.prompt.text, "Bolsas do porta-malas"); eq(g.store.closed, true)
end)

test("screen: a bag that is taken is never moved by a movement of its own", function()
    local g = browsing(nil, function(g) carrying(g); g.bag(g.trunk, { { COKE, 4 } }) end)
    g.open = true; open(g); g.tap("X"); g.run(15); eq(g.back, "bag"); eq(g.along, nil); eq(g.motions, nil); eq(units(g), 4)
end)

test("screen: closes when the car is gone or the option is turned off", function()
    for _, change in ipairs({ function(g) g.y = -8 end, function(g) g.click("browse", "toggle", false) end }) do
        local g = browsing(); open(g); assert(#g.words > 0); change(g); g.run(1); eq(#g.words, 0)
        eq(g.scale, 1, "restored on forced close")
    end
end)

test("screen: off by default; without the kit or if it fails, A tidies", function()
    local g = browsing({ store = {} }); eq(g.prompt.text, "Organizar bolsas"); g.press = true; g.run(15); eq(#g.trunk.kids, 1); eq(#g.words, 0)
    g = browsing({ store = { browse = true }, no_kit = true }); eq(g.prompt.text, "Organizar bolsas")
end)

test("screen: the game's own pictures, asked for while it is open and given back; an animal by its photo", function()
    local g = browsing(nil, function(g) g.bag(g.trunk, { { COKE, 4 }, { PILLS, 1 }, { GOLD, 2 } }) end)
    local held, drawn, loaded = {}, {}, false
    g.vise.gameui.texture_set = function(key) held[key] = true return loaded end
    g.vise.gameui.texture_set_release = function(key) assert(held[key], "not held"); held[key] = nil return true end
    g.natives["0x8D4DB9B0A2CE7065"] = function(key, group, x, y, w, h, _, _, _, _, a, u1, v1, u2, v2)
        eq(key, group); assert(loaded, "drawn before it is loaded"); assert(x > 0 and x < 1 and y > 0 and y < 1 and w > 0 and h > 0 and a > 0 and a <= 255 and u1 == 0 and u2 == 1 and v1 < v2); drawn[key] = true
    end
    g.natives["0x9F47B86CD5A28148"] = function() end; g.kit.draw.use("game")
    open(g); sees(g, "4X COCAINA"); eq(next(drawn), nil); loaded = true; g.run(0.1) -- names until the pictures are there
    for _, key in ipairs({ "0xC3A7C04FCEDDF9DB", "0x30E488F5E9557ED0", "0xDB84E2EAEB0BBFCA", "0x4F89D5B5D595403C", "0xA3F02D9B1D959077", "0x90923EA1780D853E", "0x03530319258D66AF" }) do assert(drawn[key], key) end
    assert(not string.find(table.concat(g.words, "|"), "COCAINA"), "the picture instead of the name"); g.tap("A"); sees(g, "|COCAINA|")
    g.tap("B", "B"); eq(#g.words, 0); g.run(3); eq(next(held), nil, "all given back")
    g.natives["0x8D4DB9B0A2CE7065"] = function() error("no such native") end; open(g); g.run(0.1); sees(g, "4X COCAINA") -- other game: names
    local P = SOURCES.pictures(); eq(P.animal("0x19C29F14560B5178"), "0x4E0F0DB3D9417FA1"); eq(P.animal("0x4E0F0DB3D9417FA1"), nil); eq(P.animal("0x6B6DFC5EEB3E19"), "0x318DE0C9E3C9E474"); eq(P.animal(nil), nil)
end)

test("screen: a full trunk stays below what the game draws in a frame", function()
    for _, pictures in ipairs({ false, true }) do local g = browsing(nil, function(g) local all = {}; for _, l in ipairs({ COKE, JEWEL, 0xC7E59BAC, 0xBEFB879F, 0x661B9048, PILLS, HALF, GOLD }) do table.insert(all, { l, 1200 }) end; sell(g, all); for i = 1, 10 do g.bag(g.trunk, { { COKE, 1 }, { JEWEL, 5 }, { 0xC7E59BAC, 2 }, { 0xBEFB879F, 1 }, { 0x661B9048, 1 }, { PILLS, 1 }, { HALF, 1 }, { GOLD, 1 } }) end end)
    if pictures then g.vise.gameui.texture_set = function() return true end; g.natives["0x8D4DB9B0A2CE7065"] = function() g.pics = (g.pics or 0) + 1 end end
    open(g); sees(g, "BOLSAS: 10"); for _ = 1, 9 do g.tap("DPAD_RIGHT") end; sees(g, "BOLSA 10"); g.tap("A"); for _ = 1, 7 do g.tap("DPAD_DOWN") end; g.tap("A"); g.run(1)
    local pad = g.pieces; g.pieces = 0; for _ = 1, 3 do g.keys = { UP = true }; g.run(0.1); g.keys = nil; g.run(0.1) end
    g.keys = { BACK = true }; g.run(0.1); g.keys = nil; g.run(0.1); g.keys = { BACK = true }; g.run(0.1); g.keys = nil; g.run(1)
    print("    most pieces, pictures " .. tostring(pictures) .. ": " .. pad .. ", with keys: " .. g.pieces); assert(pad < 355 and g.pieces < 355) end
end)

test("take: into a new bag or one that has room, never a third bag", function()
    local function take(opts, fill)
        opts.store = { browse = true }
        local g = browsing(opts, function(g)
            if not opts.other_game then g.memory[0x7FFD91380000 + 0x3EAE9ED] = 0xDF027728; g.memory[0x7FFD91380000 + 0x3EAE9F1] = 0xD21B3990 end
            g.bag(g.trunk, { { COKE, 4 }, { JEWEL, 5 } }); if fill then fill(g) end end)
        open(g); g.tap("A", "A", "DPAD_RIGHT", "A"); g.run(12); sees(g, "ESCOLHER") -- two of them
        return g
    end
    local g = take({}); eq(g.asked, 1); eq(#g.carried.kids, 1); eq(g.carried.kids[1].kids[1].q, 2); eq(g.trunk.kids[1].kids[1].q, 2); eq(units(g), 9)
    eq(g.objects, 1); eq(g.back, "bag"); eq(g.linked, g.carried.kids[1]); eq(g.deleted, nil)
    g = take({ not_carried = true }); eq(g.deleted, true); eq(g.linked, nil); eq(units(g), 9); eq(#g.carried.kids == 0 or #g.carried.kids[1].kids == 0, true); eq(g.trunk.kids[1].kids[1].q, 4)
    g = take({ no_object = true }); eq(g.deleted, nil); eq(units(g), 9)
    g = take({}, function(g) g.bag(g.carried, { { JEWEL, 5 } }) end); eq(g.asked, nil); eq(#g.carried.kids, 1); eq(#g.carried.kids[1].kids, 2)
    g = take({}, function(g) g.bag(g.carried, { { COKE, 7 } }).slot = 0x2A0DE6F6 end); eq(g.asked, 1); eq(#g.carried.kids, 2); eq(g.carried.kids[1].kids[1].q, 8); eq(g.carried.kids[2].kids[1].q, 1)
    g = take({ plain = true }); eq(g.asked, 2); eq(g.carried.kids[1].item, 0x8C703474); eq(units(g), 9)
    g = take({ no_bag = true }); eq(g.moved, 0); eq(units(g), 9)
    g = take({ other_game = true }); eq(g.moved, 0); eq(units(g), 9)
end)

test("take: fills the carried bag, the rest goes into a second one that is seen too", function()
    local function take(opts, inside, carried, ...)
        opts.store = { browse = true }
        local g = browsing(opts, function(g)
            g.memory[0x7FFD91380000 + 0x3EAE9ED] = 0xDF027728; g.memory[0x7FFD91380000 + 0x3EAE9F1] = 0xD21B3990
            g.bag(g.trunk, inside); if carried then g.bag(g.carried, carried).slot = 0x2A0DE6F6; g.back = "old"; g.near = { "old" } end end)
        open(g); g.tap("A", "A", ...); g.tap("A"); g.run(20); return g
    end
    local g = take({}, { { COKE, 8 } }, { { COKE, 5 } }, "RB"); eq(units(g), 13); eq(g.asked, 1); eq(#g.trunk.kids, 0)
    eq(g.carried.kids[1].kids[1].q, 8); eq(g.carried.kids[2].kids[1].q, 5); eq(g.objects, 1); eq(g.back2, "bag"); eq(g.links.bag, g.carried.kids[2]); eq(#g.notices, 0)
    g = take({}, { { COKE, 11 } }, nil, "RB"); eq(g.asked, 2); eq(g.objects, 2); eq(units(g), 11); eq(#g.carried.kids, 2)
    eq(g.links.bag, g.carried.kids[1]); eq(g.links.bag2, g.carried.kids[2]); eq(g.carried.kids[1].kids[1].q, 8); eq(g.carried.kids[2].kids[1].q, 3)
    -- the bag that is there already hangs at the second place
    g = take({ old_at = 0xC9843C43 }, { { COKE, 8 } }, { { COKE, 5 } }, "RB"); eq(units(g), 13); eq(g.back2, "bag"); eq(g.links.bag, g.carried.kids[2]); eq(g.deleted, nil)
    -- the second cannot be seen: its loot goes back, the first keeps what it got
    g = take({ one_back = true }, { { COKE, 8 }, { JEWEL, 1 } }, { { COKE, 5 } }, "RB"); eq(units(g), 14); eq(g.deleted, true)
    eq(g.carried.kids[1].kids[1].q, 8); eq(#g.carried.kids, 1); sees(g, "O SAQUE VOLTOU")
end)

test("take: says where it goes, or that it does not fit", function()
    local function words(carried, ...)
        local g = browsing(nil, function(g)
            g.bag(g.trunk, { { COKE, 9 } }); for i, n in ipairs(carried) do g.bag(g.carried, { { COKE, n } }).slot = i == 1 and 0x2A0DE6F6 or 0x42ED18B0 end end)
        open(g); g.tap("A", "A", ...); assert(not string.find(string.lower(table.concat(g.words, "|")), "carried")); return g
    end
    sees(words({}), "NOVA BOLSA"); sees(words({}, "RB"), "9 / 9", "DUAS NOVAS BOLSAS"); sees(words({}, "RB", "DPAD_LEFT"), "8 / 9", "NOVA BOLSA")
    sees(words({ 6 }, "DPAD_RIGHT"), "NA BOLSA DAS COSTAS"); sees(words({ 6 }, "DPAD_RIGHT", "DPAD_RIGHT"), "3 / 9", "BOLSA DAS COSTAS + NOVA")
    sees(words({ 8 }, "RB"), "8 / 9", "NOVA BOLSA"); sees(words({ 8 }, "RB", "DPAD_RIGHT"), "SEM ESPACO"); sees(words({ 8, 6 }, "RB"), "2 / 9", "NA BOLSA DAS COSTAS")
    sees(words({ 8, 6 }, "RB", "DPAD_RIGHT"), "SEM ESPACO"); sees(words({ 8, 8 }), "JA TEM DUAS BOLSAS")
end)

test("sizes: the game's own count, ours only if it does not answer", function()
    local ACID, CASH = 0x1447376B, 0x661B9048
    local function fill(g) g.bag(g.trunk, { { COKE, 5 } }); g.bag(g.trunk, { { ACID, 5 } }) end
    local g = browsing({ store = {} }, fill); eq(g.prompt.bright, false, "5 acid as 12.5 % do not fit")
    g = browsing({ store = {}, sizes = { [ACID] = 5000, [COKE] = 12500 } }, fill); eq(g.prompt.bright, true, "as 5 % they do")
    g.press = true; g.run(15); eq(#g.trunk.kids, 1); eq(units(g), 10)
    g = browsing({ store = {}, sizes = {} }, fill); eq(g.prompt.bright, false, "no tag: our size")
    local function cash(g) g.bag(g.trunk, { { CASH, 60 } }); g.bag(g.trunk, { { CASH, 60 } }) end
    g = browsing({ store = {}, sizes = { [CASH] = 100 } }, cash); eq(g.prompt.bright, false, "99 at most: left alone")
    g = browsing({ store = {}, sizes = { [CASH] = 100 }, most = { [CASH] = 2500 } }, cash); eq(g.prompt.bright, true)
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
print(count .. " of " .. number .. " tests passed")
