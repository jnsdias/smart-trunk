-- Smart Trunk: logic only. Nothing in here calls the game or the mod loader, so it can be tested outside the game
-- and reused with another loader.
--
-- A bag is { id, place, trunk, stacks = { { item, quantity, ... } }, partial }
--   place : id of what the bag lies in (one trunk or one character). Only bags in the same place are merged.
--   trunk : true for a bag in a car
--   partial : true when not everything in the bag could be read, so its fill is not known

local Core = {}

local EPS = 0.000001
local MAX_PERMUTED = 4 -- up to this many bags, every order is tried

-- Share of a bag that one unit takes. The game does not refuse too much loot, so this has to be counted here.
-- Measured by NaveeleaL (Merge Da Bags). Loot that is not listed is never moved.
Core.SIZE = {
    [0x8F9D8CFA] = 0.08, -- Pills
    [0xBEFB879F] = 0.08, -- Weed
    [0x961EDE90] = 0.019, -- Jewelry
    [0xF0C21B48] = 0.019, -- Precious Jewelry
    [0x8F07F1C7] = 0.019, -- Imitation Jewelry
    [0xC7E59BAC] = 0.03, -- Jewelry #2
    [0xE60D02F5] = 0.125, -- Cocaine
    [0xC4068DE5] = 0.0625, -- Half Brick Cocaine
    [0x446B2FFD] = 0.08, -- Crystal
    [0xED5FEE9F] = 0.08, -- Ecstasy
    [0x0E75D177] = 0.05, -- Marked Bills
    [0x20B875FC] = 0.1, -- Marked Bills #2
    [0x38AA25DF] = 0.05, -- Marked Bills #3
    [0x4D394EFD] = 0.05, -- Marked Bills #4
    [0xFAEF2A6A] = 0.05, -- Marked Bills #5
    [0x2344AD8C] = 0.05, -- Purple Dank
    -- Not measured. The biggest size seen so far, so that a bag gets too empty rather than too full:
    [0xD298FD10] = 0.125, -- Skimmed Brick of Cocaine
    [0xF7E34C21] = 0.125, -- Molly
    [0x849EFA14] = 0.125, -- Shrooms
    [0x1447376B] = 0.125, -- Acid
    [0xB86E6A13] = 0.125, -- Anabolics
}

Core.NAMES = {
    [0x961EDE90] = "Jewelry", [0xC7E59BAC] = "Jewelry #2", [0xF0C21B48] = "Precious Jewelry",
    [0xB705AF17] = "Gems", [0xB6FB86ED] = "Gold", [0x8F07F1C7] = "Imitation Jewelry",
    [0x0E75D177] = "Marked Bills", [0x20B875FC] = "Marked Bills #2", [0x38AA25DF] = "Marked Bills #3",
    [0x4D394EFD] = "Marked Bills #4", [0xFAEF2A6A] = "Marked Bills #5", [0x661B9048] = "Cash Stacks",
    [0xE60D02F5] = "Cocaine", [0xC4068DE5] = "Half Brick Cocaine", [0xD298FD10] = "Skimmed Brick of Cocaine",
    [0xBEFB879F] = "Weed", [0x8F9D8CFA] = "Pills", [0xED5FEE9F] = "Ecstasy", [0xF7E34C21] = "Molly",
    [0x446B2FFD] = "Crystal", [0x2344AD8C] = "Purple Dank", [0x849EFA14] = "Shrooms", [0x1447376B] = "Acid",
    [0xB86E6A13] = "Anabolics",
}

-- Kinds of loot that are kept apart if that costs no bag. Everything not listed here counts as narcotics.
local KIND = { [0xB705AF17] = "jewelry", [0xB6FB86ED] = "jewelry", [0x661B9048] = "money" }
for item, name in pairs(Core.NAMES) do
    if string.find(name, "Jewelry", 1, true) then
        KIND[item] = "jewelry"
    elseif string.find(name, "Marked Bills", 1, true) then
        KIND[item] = "money"
    end
end

function Core.kind(item)
    return KIND[item] or (Core.NAMES[item] and "narcotics" or "other")
end

function Core.name(item)
    return Core.NAMES[item] or string.format("%08X", item)
end

-- 0 to 1 (more if the game overfilled it), or nil when it is not known
function Core.fill(bag)
    if bag.partial then
        return nil
    end
    local sum = 0
    for _, loot in ipairs(bag.stacks) do
        local size = Core.SIZE[loot.item]
        if not size then
            return nil
        end
        sum += size * loot.quantity
    end
    return sum
end

-- item -> units, over all bags
function Core.totals(bags)
    local sum = {}
    for _, bag in ipairs(bags) do
        for _, loot in ipairs(bag.stacks) do
            sum[loot.item] = (sum[loot.item] or 0) + loot.quantity
        end
    end
    return sum
end

function Core.same_totals(a, b)
    for item, n in pairs(a) do
        if b[item] ~= n then
            return false
        end
    end
    for item in pairs(b) do
        if a[item] == nil then
            return false
        end
    end
    return true
end

function Core.groups(bags)
    local list, by_place = {}, {}
    for _, bag in ipairs(bags) do
        if not by_place[bag.place] then
            by_place[bag.place] = {}
            table.insert(list, by_place[bag.place])
        end
        table.insert(by_place[bag.place], bag)
    end
    return list
end

-- How different kinds of loot may be put together: never, only if that empties a bag, or always
local MIXING = { "never", "to_empty", "always" }

local function kinds_in(b)
    local n = 0
    for _, units in pairs(b.kinds) do
        n += units > 0 and 1 or 0
    end
    return n
end

local function new_state(order, big_first)
    local state = {}
    for i, bag in ipairs(order) do
        local left, index, kinds, units = {}, {}, {}, 0
        for s, loot in ipairs(bag.stacks) do
            left[s] = loot.quantity
            index[s] = s
            units += loot.quantity
            local kind = Core.kind(loot.item)
            kinds[kind] = (kinds[kind] or 0) + loot.quantity
        end
        if big_first then
            table.sort(index, function(x, y)
                local sx, sy = Core.SIZE[bag.stacks[x].item] or 0, Core.SIZE[bag.stacks[y].item] or 0
                if sx ~= sy then
                    return sx > sy
                end
                return x < y
            end)
        end
        state[i] = { bag = bag, left = left, index = index, kinds = kinds, units = units, fill = Core.fill(bag) }
    end
    return state
end

local function result_of(state, moves)
    local freed, mixed, packed = 0, 0, 0
    for _, b in ipairs(state) do
        if b.units == 0 and not b.bag.partial then
            freed += 1
        end
        mixed += math.max(kinds_in(b) - 1, 0)
        packed += (b.fill or 0) ^ 2
    end
    return { moves = moves, freed = freed, mixed = mixed, packed = packed }
end

local function pour(target, source, moves, same_kind)
    for _, s in ipairs(source.index) do
        local loot = source.bag.stacks[s]
        local size, kind = Core.SIZE[loot.item], Core.kind(loot.item)
        if size and source.left[s] > 0 and (not same_kind or (target.kinds[kind] or 0) > 0) then
            local n = math.min(source.left[s], math.floor((1 - target.fill) / size + EPS))
            if n > 0 then
                table.insert(moves, { loot = loot, n = n, from = source.bag, to = target.bag })
                source.left[s] -= n
                source.units -= n
                source.kinds[kind] -= n
                target.units += n
                target.kinds[kind] = (target.kinds[kind] or 0) + n
                target.fill += n * size
                if source.fill then
                    source.fill -= n * size
                end
            end
        end
    end
end

-- Fills the bags in the given order, each one from the bags after it. A bag that was filled is never emptied again, so
-- the moves can be carried out one by one without a bag ever getting too full.
local function simulate(order, sources_backwards, big_first, mixing)
    local state, moves = new_state(order, big_first), {}
    for to = 1, #state - 1 do
        local target = state[to]
        if target.fill and target.units > 0 then -- the game removes empty bags, so they are no target
            local first, last, dir = to + 1, #state, 1
            if sources_backwards then
                first, last, dir = #state, to + 1, -1
            end
            for from = first, last, dir do
                pour(target, state[from], moves, true)
            end
            if mixing ~= "never" then
                for from = first, last, dir do
                    local source = state[from]
                    if mixing == "always" or (source.fill and target.fill + source.fill <= 1 + EPS) then
                        pour(target, source, moves, false)
                    end
                end
            end
        end
    end
    return result_of(state, moves)
end

local function permutations(list)
    local out = {}
    local function go(n)
        if n <= 1 then
            table.insert(out, table.clone(list))
            return
        end
        for i = 1, n do
            list[i], list[n] = list[n], list[i]
            go(n - 1)
            list[i], list[n] = list[n], list[i]
        end
    end
    go(#list)
    return out
end

local function better(a, b)
    if a.freed ~= b.freed then
        return a.freed > b.freed
    end
    if a.mixed ~= b.mixed then
        return a.mixed < b.mixed
    end
    if math.abs(a.packed - b.packed) > EPS then
        return a.packed > b.packed -- few full bags rather than many half full ones
    end
    return #a.moves < #b.moves
end

local function plan_group(group, apart)
    local sorted = table.clone(group)
    local position = {}
    for i, bag in ipairs(group) do
        position[bag] = i
    end
    table.sort(sorted, function(x, y)
        local fx, fy = Core.fill(x) or -1, Core.fill(y) or -1
        if fx ~= fy then
            return fx > fy
        end
        return position[x] < position[y]
    end)
    local orders = { sorted }
    if #sorted <= MAX_PERMUTED then
        orders = permutations(table.clone(sorted))
    else
        for i = 2, #sorted do -- each bag once as the first one to be filled
            local order = table.clone(sorted)
            table.insert(order, 1, table.remove(order, i))
            table.insert(orders, order)
        end
    end
    local as_is = result_of(new_state(group, false), {})
    local best = as_is
    for _, order in ipairs(orders) do
        for _, backwards in ipairs({ true, false }) do
            for _, big_first in ipairs({ false, true }) do
                for _, mixing in ipairs(apart and { "never" } or MIXING) do
                    local result = simulate(order, backwards, big_first, mixing)
                    if better(result, best) then
                        best = result
                    end
                end
            end
        end
    end
    return best.freed > as_is.freed and best or as_is -- loot is only moved if that frees a bag
end

-- Moves for all places, or only for those in `places` (a set). With `apart`, no kind is put to another one. First as few bags as
-- possible, then as little mixing of kinds as possible, then full bags. No moves if no bag is freed.
-- Returns { moves, freed, unknown = name of loot that was left alone or nil, pairs = two bags in one place }
function Core.plan(bags, places, apart)
    local out = { moves = {}, freed = 0, unknown = nil, pairs = false }
    for _, group in ipairs(Core.groups(bags)) do
        if #group > 1 and (not places or places[group[1].place]) then
            out.pairs = true
            for _, bag in ipairs(group) do
                for _, loot in ipairs(bag.stacks) do
                    if not Core.SIZE[loot.item] then
                        out.unknown = Core.name(loot.item)
                    end
                end
            end
            local result = plan_group(group, apart)
            table.move(result.moves, 1, #result.moves, #out.moves + 1, out.moves)
            out.freed += result.freed
        end
    end
    return out
end

-- ---------------------------------------------------------------------------------------------------------------------
-- Watcher: notices that a bag was put into a trunk.
-- ---------------------------------------------------------------------------------------------------------------------

local Watcher = {}
Watcher.__index = Watcher

function Core.new_watcher()
    return setmetatable({ known = {}, pending = {}, started = false }, Watcher)
end

local function trunks(bags)
    local out = {}
    for _, bag in ipairs(bags) do
        if bag.trunk then
            local t = out[bag.place] or { ids = {}, count = 0, parts = {} }
            out[bag.place] = t
            t.ids[bag.id] = true
            t.count += 1
            for _, loot in ipairs(bag.stacks) do
                table.insert(t.parts, string.format("%s:%08X:%.0f", bag.id, loot.item, loot.quantity))
            end
        end
    end
    for _, t in pairs(out) do
        table.sort(t.parts)
        t.signature = table.concat(t.parts, "|")
    end
    return out
end

-- Forget everything: another save or another character. The next look only takes note of what is there.
function Watcher:reset()
    self.known, self.pending, self.started = {}, {}, false
end

-- Take the current state as given, without reacting to it.
function Watcher:accept(bags)
    self.pending = {}
    self:_remember(trunks(bags))
end

function Watcher:_remember(now)
    for place in pairs(self.known) do
        self.known[place] = {} -- an emptied trunk stays known, so the next bags in it count as new
    end
    for place, t in pairs(now) do
        self.known[place] = t.ids
    end
    self.started = true
end

-- Returns a set of trunks to tidy up, or nil. A trunk is reported once it looked the same twice in a row, so that
-- nothing moves while bags are still being put in.
function Watcher:observe(bags)
    local now = trunks(bags)
    if not self.started then
        self:_remember(now)
        return nil
    end
    local ready = nil
    for place, signature in pairs(self.pending) do
        local t = now[place]
        if not t or t.count < 2 then
            self.pending[place] = nil
        elseif t.signature == signature then
            self.pending[place] = nil
            ready = ready or {}
            ready[place] = true
        else
            self.pending[place] = t.signature
        end
    end
    for place, t in pairs(now) do
        local before = self.known[place]
        if t.count > 1 and before and not (ready and ready[place]) then
            for id in pairs(t.ids) do
                if not before[id] then
                    self.pending[place] = t.signature
                    break
                end
            end
        end
    end
    self:_remember(now)
    return ready
end

return Core
