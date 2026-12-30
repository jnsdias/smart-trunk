-- The screen of the bags in a trunk: choose a bag, look into it, move some of its loot into another bag or take it along.
-- Only draws and asks: everything that touches the game is in smart_trunk.luau. Drawn with VISE's UI kit (scripts/lib/ui_kit).
-- It looks like the game's own view into a bag: tiles with the game's pictures, the number below, the name of the chosen one.
-- The game draws about 360 pieces a frame, and each letter is one.

local Screen = {}
Screen.__index = Screen

local INK, WHITE, GREY = { 38, 35, 46, 1 }, { 249, 249, 249, 1 }, { 168, 163, 178, 1 }
local PANEL, FOOT, TILE, CHOSEN = { 74, 69, 92, 0.9 }, { 88, 84, 112, 0.95 }, { 128, 122, 130, 0.6 }, { 214, 210, 208, 0.95 }
local MUTED, FULL_INK = { 205, 202, 214, 1 }, { 217, 116, 60, 1 }
local LEFT, TOP, GAP = 110, 236, 14
local CARD_W, CARD_H, LOOT, LOOT_H, FOOT_H = 190, 154, 130, 156, 34
local HEAD = TOP + CARD_H + 40 -- the name of the chosen loot, the loot below it
local SIDE, SIDE_TO = 430, 620 -- width of the panel on the right
local PLACES, LINES = 7, 2 -- shown at once: places the loot can go to, rows of loot
-- VISE makes a picture of letters its font lacks and, when another one comes up, deletes the old picture while the game
-- still draws it: the game crashes (VISE 1.1.0). So only plain letters are drawn as text, their accents are put on here.
-- They are cut out of the small letters that the font does have.
local ACCENTS = {}
for base, list in pairs({ A = "áÁéàÀèâÂ^ãÃñ", E = "éÉéêÊ^", I = "íÍé", O = "óÓéôÔ^õÕñ", U = "úÚéüÜü", C = "çÇç", N = "ñÑñ" }) do
    local chars = {}
    for char in string.gmatch(list, "[%z\1-\127\194-\244][\128-\191]*") do
        table.insert(chars, char)
    end
    for i = 1, #chars, 3 do
        local accent = { base = base, from = chars[i + 2], whole = chars[i + 1] }
        ACCENTS[chars[i]], ACCENTS[chars[i + 1]] = accent, accent
    end
end

-- "Cédulas" -> "CEDULAS", { { 2, the accent } }
local function plain(text)
    local out, marks = {}, {}
    for char in string.gmatch(text, "[%z\1-\127\194-\244][\128-\191]*") do
        local accent = ACCENTS[char]
        table.insert(out, accent and accent.base or #char == 1 and string.upper(char) or "?")
        if accent then
            table.insert(marks, { #out, accent })
        end
    end
    return table.concat(out), marks
end

-- api: bags() (with other = true: no bag, an animal) label(item) take_other(bag) fill(bag) size(item) name(item) price(item) money(amount) can_tidy() carried() whole(bag) take_bag(bag) store() take_room(loot, bag) tidy() take(loot, bag, n) move(loot, bag, to, n)
function Screen.new(kit, texts, api)
    return setmetatable({ kit = kit, T = texts, api = api, blur = true, phase = "bags", bag = 1, row = 1, to = 1, n = 1, busy = false, bags = {} }, Screen)
end

function Screen:open()
    self.phase, self.bag, self.row, self.busy = "bags", 1, 1, false
    self.bags = self.api.bags()
    self.own, self.hands = self.api.carried()
    self.note = nil
    self.used, self.waited = false, 0 -- has any button arrived, seconds since it was opened
    self.px, self.py = self.kit.draw.width() / 2, self.kit.draw.height() / 2
    self.pointing, self.moved, self.zones, self.tops = false, false, {}, {}
    self.left_was, self.right_was, self.click_rest = true, true, 0 -- a button held since before is no click
    self.kit.focus(self)
end

-- The pointer. What it can touch is noted while drawing: over() chooses it, a click is the same as the button "act".
function Screen:mouse(dx, dy)
    if dx == 0 and dy == 0 then
        return
    end
    local D = self.kit.draw
    self.px, self.py = math.clamp(self.px + dx, 0, D.width() - 1), math.clamp(self.py + dy, 0, D.height() - 1)
    self.pointing, self.moved = true, true
    self.kit.input.set_device("keyboard")
end

function Screen:zone(x, y, w, h, act, over, after)
    table.insert(self.zones, { x = x, y = y, w = w, h = h, act = act, over = over, after = after })
end

function Screen:zone_at()
    for i = #self.zones, 1, -1 do
        local z = self.zones[i]
        if self.px >= z.x and self.px < z.x + z.w and self.py >= z.y and self.py < z.y + z.h then
            return z
        end
    end
    return nil
end

-- The first of the rows shown: the list only moves when the chosen one would be out of sight.
function Screen:top(name, chosen, rows, total)
    local first = math.clamp(self.tops[name] or 1, chosen - rows + 1, chosen)
    first = math.clamp(first, 1, math.max(total - rows + 1, 1))
    self.tops[name] = first
    return first
end

function Screen:_opened()
    self.is_open = true
end

function Screen:_closed()
    self.is_open = false
end

local function index_of(list, id, get)
    for i, x in ipairs(list) do
        if get(x) == id then
            return i
        end
    end
    return nil
end

-- The bags were read again, maybe in another order: stay at the same bag, loot and target if they are still there
function Screen:refresh()
    local bag = self.bags[self.bag]
    local loot = bag and bag.stacks[self.row]
    self.bags = self.api.bags()
    self.own, self.hands = self.api.carried()
    local at = bag and index_of(self.bags, bag.id, function(b) return b.id end)
    self.bag = at or math.clamp(self.bag, 1, math.max(#self.bags, 1))
    local now = self.bags[self.bag]
    if not at or not now or #now.stacks == 0 then
        self.phase = "bags"
        return
    end
    local row = loot and index_of(now.stacks, loot.id, function(s) return s.id end)
    self.row = row or math.clamp(self.row, 1, #now.stacks)
    if self.phase == "to" then
        if row then
            local target = self.places[self.to]
            target = target and target.bag and target.bag.id
            self:list_places()
            self.to = target and index_of(self.places, target, function(p) return p.bag and p.bag.id end) or self.to
            self.n = math.clamp(self.n, 1, now.stacks[self.row].quantity)
        else
            self.phase = "loot"
        end
    end
end

function Screen:list_places()
    local bag = self.bags[self.bag]
    local loot = bag.stacks[self.row]
    local size = self.api.size(loot.item)
    local room, carried, one, both = self.api.take_room(loot, bag)
    self.places = { { room = room, carried = carried, one = one, both = both } }
    for i, other in ipairs(self.bags) do
        if i ~= self.bag and not other.other then
            local f = self.api.fill(other)
            local fits = f and size and size > 0 and math.floor((1 - f) / size + 0.0001) or 0
            table.insert(self.places, { bag = other, number = i, fill = f, size = size, room = math.max(fits, 0) })
        end
    end
    self.to = math.clamp(self.to, 1, #self.places)
end

local function step(value, by, count)
    return (value - 1 + by) % count + 1
end

function Screen:can_take(bag) -- the whole bag
    return #bag.stacks > 0 and self.hands < 2 and self.api.whole(bag)
end

function Screen:update(dt)
    self.waited += dt or 0
    local input = self.kit.input
    local left, right = self.api.key("LMB"), self.api.key("RMB")
    local click, away = left and not self.left_was, right and not self.right_was
    self.left_was, self.right_was = left, right
    self.click_rest = (left or right) and 0.2 or math.max(self.click_rest - (dt or 0), 0)
    if self.click_rest > 0 then -- the game has its own "accept" and "back" on the mouse, wherever the pointer is
        input.consume("accept")
        input.consume("back")
        input.set_device("keyboard")
    end
    if self.busy then
        return true
    end
    local act, after = away and "back" or nil, nil
    if self.moved or click then
        local z = self.pointing and self:zone_at()
        self.moved = false
        if z and z.over then
            z.over()
        end
        if z and click then
            act, after = z.act, z.after
        end
        self.pointing = true
    end
    local function pressed(name)
        return act == name or input.pressed(name)
    end
    -- The keyboard also plays a controller for the game: E is its "right" as well, Q its RB.
    if self.api.key("E") then
        input.consume("right")
    end
    if self.api.key("Q") then
        input.consume("tab_right")
    end
    local way = (pressed("down") and 1 or 0) - (pressed("up") and 1 or 0)
    local side = (pressed("right") and 1 or 0) - (pressed("left") and 1 or 0)
    local accept, back = pressed("accept"), pressed("back")
    self.used = self.used or accept or back or way ~= 0 or side ~= 0 or pressed("extra") or pressed("alt")
        or pressed("tab_left") or pressed("tab_right")
    if not act and (accept or back or way ~= 0 or side ~= 0) then
        self.pointing = false
    end
    if accept or back or way ~= 0 or side ~= 0 then
        self.note = nil
    end
    local bag = self.bags[self.bag]
    if self.phase == "bags" then
        if back then
            return false
        elseif pressed("extra") and self.api.can_tidy() then
            self.busy = true
            self.api.tidy()
        elseif pressed("alt") and bag and bag.other then
            self.api.take_other(bag)
            return false
        elseif pressed("alt") and bag and self:can_take(bag) then
            self.busy = true
            self.api.take_bag(bag)
        elseif pressed("tab_right") and self.own > 0 then
            if self.api.has_space() then
                self.busy = true
                self.api.store()
            else
                self.note = self.api.full()
            end
        elseif accept and bag and #bag.stacks > 0 then
            self.phase, self.row, self.tops.loot = "loot", 1, 1
            if after then
                after()
            end
        elseif side ~= 0 and bag then
            self.bag = step(self.bag, side, #self.bags)
        end
    elseif self.phase == "loot" then
        if back then
            self.phase = "bags"
        elseif accept then
            self.phase, self.to, self.n, self.tops.to = "to", 1, 1, 1
            self:list_places()
        elseif side ~= 0 then
            self.row = step(self.row, side, #bag.stacks)
        elseif way ~= 0 then -- to the other row, or on if there is only one
            local across = self:across(SIDE)
            self.row = #bag.stacks <= across and step(self.row, way, #bag.stacks) or math.clamp(self.row + way * across, 1, #bag.stacks)
        end
    else
        local loot, place = bag.stacks[self.row], self.places[self.to]
        if back then
            self.phase = "loot"
        elseif accept then
            if place.room >= self.n then
                local n = self.n
                if place.bag then
                    self.busy, self.n = true, 1
                    self.api.move(loot, bag, place.bag, n)
                else
                    self.busy, self.phase, self.n = true, "loot", 1
                    self.api.take(loot, bag, n)
                end
            end
        elseif way ~= 0 then
            self.to = step(self.to, way, #self.places)
        elseif pressed("tab_right") then -- as many as fit there
            self.n = math.clamp(place.room, 1, loot.quantity)
        elseif pressed("tab_left") then
            self.n = 1
        elseif side ~= 0 then
            self.n = math.clamp(self.n + side, 1, loot.quantity)
        end
    end
    return true
end

-- ---- Drawing ----

local FULL = 0.982 -- not even a piece of jewelry fits (0.019)

-- Next to the number of a bag: the bar tells the rest
function Screen:level(f)
    return not f and "?" or f > FULL and self.T.full or ""
end

function Screen:text(words, x, y, cap, color, align, width, face)
    if words == "" then
        return 0
    end
    face = face or "condensed"
    local D = self.kit.draw
    local text, marks = plain(words)
    local size = D.cap_size(cap, face)
    local used = D.text(text, x, y, { size = size, face = face, color = color, align = align, capline = true, max_width = width })
    local whole = #marks > 0 and D.measure(text, size, face) or 0
    if #marks == 0 or (width and whole > width) then
        return used
    end
    local left = align == "right" and x - whole or align == "center" and x - whole / 2 or x
    for _, m in ipairs(marks) do
        local from = m[2].from
        if D.text_ready(from) then
            local before = D.measure(string.sub(text, 1, m[1] - 1), size, face)
            local mid = left + before + D.measure(string.sub(text, m[1], m[1]), size, face) / 2
            if from == "^" then
                D.text("^", mid, y - cap * 0.38, { size = size * 0.6, face = face, color = color, align = "center", capline = true })
            else
                local up = from == "ç" and 0 or cap * 0.25
                D.clip(from == "ç" and { mid - cap, y + cap * 1.01, cap * 2, cap } or { mid - cap, y - up - cap * 0.5, cap * 2, cap * 0.71 })
                D.text(from, mid, y - up, { size = size, face = face, color = color, align = "center", capline = true })
                D.clip(nil)
            end
        end
    end
    return used
end

-- What the bags are worth, nil if that is not known of all their loot
function Screen:worth(bags)
    local sum = 0
    for _, bag in ipairs(bags) do
        sum += bag.other and self.api.price(bag.item) or 0
        for _, s in ipairs(bag.stacks) do
            local price = self.api.price(s.item)
            if not price then
                return nil
            end
            sum += price * s.quantity
        end
    end
    return self.api.money(sum)
end

function Screen:bar(x, y, w, h, f, more, dark)
    local D = self.kit.draw
    D.rect(x, y, w, h, { 20, 18, 26, 0.45 })
    local full = w * math.clamp(f or 0, 0, 1)
    D.rect(x, y, full, h, dark and INK or WHITE)
    if more and more > 0 then
        D.rect(x + full, y, math.min(w * more, w - full), h, FULL_INK)
    end
end

-- One of the game's own pictures. The kit only draws pictures out of a set, these are single ones: drawn with the game's
-- call for them, into the same list. False while it is not loaded, or if this VISE or game does not have it.
local PICTURE, PICTURE_SIG = "0x8D4DB9B0A2CE7065", "u64,u64,f32,f32,f32,f32,f32,i32,i32,i32,i32,f32,f32,f32,f32->" -- GRAPHICS::_DRAW_SPRITE_WITH_UV
function Screen:picture(key, x, y, w, h, alpha, cut)
    local D = self.kit.draw
    if not key or self.no_pictures or not self.api.picture(key) then
        return false
    end
    self.held = self.held or {}
    self.held[key] = true
    local state, side = D.state, cut or 0 -- cut: how much is left out on each side
    if state.skipped then
        return true
    end
    if D.backend() == "record" then
        table.insert(state.record, { "picture", x, y, w, h, 255, 255, 255, alpha, key, 0, side, 0, 1 - side, 1, 0 })
        return true
    elseif D.backend() ~= "game" then
        return false
    end
    self.pieces += 1
    local ok, why = pcall(D.native_call, PICTURE, PICTURE_SIG, key, key, (x + w / 2) / D.width(), (y + h / 2) / D.height(), w / D.width(), h / D.height(),
        0, 255, 255, 255, math.floor(255 * alpha * state.alpha + 0.5), side, 0, 1 - side, 1)
    if not ok then
        self.no_pictures = true
        self.api.log("no pictures: " .. string.sub(tostring(why), 1, 150))
    end
    return ok
end

-- The sign of a kind of loot, white in a grey circle. False if there is none to draw.
function Screen:sign(kind, x, y, size)
    local key = self.api.sign_of[kind]
    if not key or self.no_pictures or not self.api.picture(key) then
        return false
    end
    self.kit.draw.shape("circle", x, y, size, size, { 92, 89, 102, 1 })
    return self:picture(key, x + size * 0.1, y + size * 0.1, size * 0.8, size * 0.8, 1)
end

-- The game holds what was asked for until it is given back
function Screen:release()
    for key in pairs(self.held or {}) do
        self.api.release(key)
    end
    self.held = nil
end

-- A picture above, words below, a white frame around the chosen one. Without a picture: a name in its place.
function Screen:tile(x, y, w, h, key, words, on, name, wide, low, worth)
    local D = self.kit.draw
    local foot = worth and FOOT_H + 24 or FOOT_H
    local high = h - foot
    if on then
        D.rect(x - 4, y - 4, w + 8, h + 8, WHITE)
        D.rect(x, y, w, high, { 150, 145, 152, 1 })
    end
    D.rect(x, y, w, high, on and CHOSEN or TILE)
    D.rect(x, y + high, w, foot, FOOT)
    local drawn
    if wide then -- a photo, twice as wide as high: fills the tile, cut left and right
        drawn = self:picture(key, x, y, w, high, on and 1 or 0.75, math.max(0.5 - w / high / 4, 0))
    else
        local size = high * (low and 0.7 or 0.86) -- low: there is something written above it
        drawn = self:picture(key, x + (w - size) / 2, y + (low and 20 or (high - size) / 2), size, size, on and 1 or 0.8)
    end
    if not drawn and name and (on or not self.crowded) then
        self:text(name, x + 8, y + high / 2 - 7, 14, on and INK or WHITE, "left", w - 16)
    end
    self:text(words, x + w / 2, y + high + (FOOT_H - 19) / 2, 19, WHITE, "center", w - 12)
    if worth then
        self:text(worth, x + w / 2, y + high + FOOT_H + 1, 15, MUTED, "center", w - 12)
    end
end

-- The buttons of the controller, or the keys the kit reads for the same if the keyboard was used last
local ACTION = { btn_a = "accept", btn_b = "back", btn_x = "alt", btn_y = "extra", btn_lb = "tab_left", btn_rb = "tab_right" }

local EDGE, KEY_INK = { 2, 2, 4, 1 }, { 28, 28, 33, 1 }
local MOST = 335 -- pieces in a frame: the kit stops at 360, and accents are not counted beforehand

-- As the game shows them: bottom right, the word before its button, heavy letters with a dark edge. The edge costs a
-- second to fifth set of letters: only as much of it as the frame has room for.
function Screen:hints(list)
    local D, input = self.kit.draw, self.kit.input
    local H = self.kit.look.hints
    local keys = input.device() == "keyboard"
    local letters = 0
    for _, h in ipairs(list) do
        letters += #h[2] + #h[1] * (keys and 20 or 4)
    end
    local edges = math.clamp(math.floor((MOST - D.count() - self.pieces - letters) / math.max(letters, 1)), 0, 4)
    local round = MOST - D.count() - self.pieces - letters > 0
    local x, size = D.width() - H.right, D.cap_size(H.cap, "heavy")
    for i = #list, 1, -1 do
        local names, word, right = list[i][1], list[i][2], x
        for n = #names, 1, -1 do
            local name = names[n]
            if keys then
                local key = self.T.keys[ACTION[name]] or input.name(ACTION[name])
                local cap = H.cap * 0.8
                local w = math.max(D.measure((plain(key)), D.cap_size(cap, "heavy"), "heavy") + H.button * 0.6, H.button)
                x -= w
                if round then
                    D.round_rect(x, H.button_top, w, H.button, H.button * 0.25, KEY_INK)
                    D.round_rect(x + 2, H.button_top + 2, w - 4, H.button - 4, H.button * 0.2, WHITE)
                else
                    D.rect(x, H.button_top, w, H.button, WHITE)
                end
                self:text(key, x + w / 2, H.button_top + (H.button - cap) / 2, cap, KEY_INK, "center", nil, "heavy")
            else
                local w, high = D.button_size(name, H.button)
                x -= w
                D.icon(name, x, H.button_top + (H.button - high) / 2, w, high)
            end
            if #names > 1 then
                self:zone(x, H.button_top - 6, right - x, H.button + 12, ACTION[name])
                right = x
            end
            x -= n > 1 and 6 or H.word_gap
        end
        local o = H.outline
        for e, d in ipairs({ { o, o }, { -o, -o }, { o, -o }, { -o, o } }) do
            if e <= edges then
                self:text(word, x + d[1], H.cap_top + d[2], H.cap, EDGE, "right", nil, "heavy")
            end
        end
        self:text(word, x, H.cap_top, H.cap, WHITE, "right", nil, "heavy")
        x -= D.measure((plain(word)), size, "heavy")
        if #names == 1 then
            self:zone(x - 6, H.button_top - 6, right - x + 12, H.button + 12, ACTION[names[1]])
        end
        x -= H.pair_gap * 1.5
    end
end

-- How many tiles of loot fit beside a panel of this width
function Screen:across(side)
    return math.max(math.floor((self.kit.draw.width() - 2 * LEFT - side - 30 + GAP) / (LOOT + GAP)), 1)
end

function Screen:draw_loot(bag, side)
    local api = self.api
    local across, count, chosen = self:across(side), #bag.stacks, self.phase ~= "bags" and self.row or nil
    local line = self:top("loot", chosen and (chosen - 1) // across + 1 or 1, LINES, math.ceil(count / across))
    for i = (line - 1) * across + 1, math.min((line - 1 + LINES) * across, count) do
        local s, n = bag.stacks[i], i - (line - 1) * across - 1
        local x, y = LEFT + n % across * (LOOT + GAP), HEAD + 50 + n // across * (LOOT_H + GAP)
        if self.phase == "loot" then
            self:zone(x, y, LOOT, LOOT_H, "accept", function() self.row = i end)
        elseif self.phase == "bags" then
            self:zone(x, y, LOOT, LOOT_H, "accept", nil, function() self.row = i end)
        end
        local price = api.price(s.item)
        self:tile(x, y, LOOT, LOOT_H, api.picture_of(s.item), string.format("%.0f", s.quantity), i == chosen, api.name(s.item), false, false,
            price and api.money(price * s.quantity) or "")
    end
    if count > LINES * across then
        self:text(string.format("%d/%d", chosen or 1, count), LEFT, HEAD + 50 + LINES * (LOOT_H + GAP) + 4, 15, MUTED)
    end
end

-- The game's words for an animal, "Canada Goose (Pristine)", in two parts
function Screen:animal(bag)
    local words = self.api.label(bag.item) or self.T.animal
    if string.find((plain(words)), "?", 1, true) then -- letters we do not have
        words = self.T.animal
    end
    local name, state = string.match(words, "^(.-)%s*%((.-)%)$")
    return name or words, state or ""
end

function Screen:draw_cards()
    local D, T = self.kit.draw, self.T
    local shown = math.min(#self.bags, math.max(math.floor((D.width() - 2 * LEFT + GAP) / (CARD_W + GAP)), 1))
    local first = self:top("bags", self.bag, shown, #self.bags)
    for i = first, first + shown - 1 do
        local bag, on = self.bags[i], i == self.bag
        local x, y = LEFT + (i - first) * (CARD_W + GAP), TOP
        if self.phase == "bags" then
            self:zone(x, y, CARD_W, CARD_H, "accept", function() self.bag = i end)
        end
        if bag.other then
            local name, state = self:animal(bag)
            local price = self.api.price(bag.item)
            self:tile(x, y, CARD_W, CARD_H, self.api.picture_of_animal(bag), price and self.api.money(price) or state, on, name, true)
        else
            local f = self.api.fill(bag)
            self:tile(x, y, CARD_W, CARD_H, self.api.picture_of_bag, (on or self.phase ~= "to" or not self.crowded) and self:worth({ bag }) or "", on, nil, false, true)
            self:text((on or self.phase == "bags") and string.format(T.bag, i) or tostring(i), x + 10, y + 9, 13, on and INK or WHITE)
            self:text(self:level(f), x + CARD_W - 10, y + 9, 13, on and { 176, 72, 24, 1 } or { 255, 190, 140, 1 }, "right")
            self:bar(x + 10, y + CARD_H - FOOT_H - 14, CARD_W - 20, 7, f, nil, on)
        end
    end
end

-- As in the game: how full the bag is, and what each kind of its loot is worth
function Screen:draw_side(bag)
    local D, T, api = self.kit.draw, self.T, self.api
    local x, y = D.width() - LEFT - SIDE, HEAD
    D.rect(x, y, SIDE, 254, PANEL)
    local level = self:level(api.fill(bag))
    self:text(T.capacity .. (level ~= "" and " (" .. level .. ")" or ""), x + 20, y + 20, 20, WHITE)
    self:bar(x + 20, y + 52, SIDE - 40, 14, api.fill(bag))
    local sums = { narcotics = 0, jewelry = 0, money = 0 }
    for _, s in ipairs(bag.stacks) do
        local kind, price = api.kind(s.item), api.price(s.item)
        if sums[kind] then
            sums[kind] = price and sums[kind] + price * s.quantity or nil
        end
    end
    for i, kind in ipairs({ "narcotics", "jewelry", "money" }) do
        local at = y + 78 + (i - 1) * 57
        if i > 1 then
            D.rect(x + 20, at, SIDE - 40, 1.5, { 255, 255, 255, 0.3 })
        end
        self:sign(kind, x + 20, at + 10, 38)
        self:text(T[kind], x + 72, at + 19, 20, WHITE)
        self:text(sums[kind] and api.money(sums[kind]) or "?", x + SIDE - 20, at + 19, 20, WHITE, "right")
    end
end

function Screen:state()
    return self.busy and "   " .. self.T.moving or self.note and "   " .. self.note or ""
end

function Screen:draw(on_top)
    self.shown, self.zones, self.pieces = nil, {}, 0
    self:draw_bags(on_top)
    if self.shown then -- last, when it is known how much the rest took
        self:hints(self.shown)
    end
    if self.pointing and on_top then
        local D = self.kit.draw
        D.shape("circle", self.px - 11, self.py - 11, 22, 22, EDGE)
        D.shape("circle", self.px - 8, self.py - 8, 16, 16, WHITE)
    end
end

function Screen:draw_bags(on_top)
    local D, T = self.kit.draw, self.T
    local bag = self.bags[self.bag]
    if self.kit.world_dim() then
        D.rect(0, 0, D.width(), D.height(), { 0, 0, 0, 0.5 })
    end
    self:text(T.screen, LEFT, 104, 44, WHITE)
    local all, animals = self:worth(self.bags), 0
    for _, b in ipairs(self.bags) do
        animals += b.other and 1 or 0
    end
    self:text(string.format(T.count, #self.bags - animals) .. (animals > 0 and "   " .. string.format(T.animals, animals) or "") .. (all and "   " .. all or "") .. self:state(), LEFT, 170, 20, MUTED)
    if self.phase == "bags" and on_top then
        local list = bag and (bag.other and { { { "btn_x" }, T.take } } or { { { "btn_a" }, T.open } }) or {}
        if bag and self:can_take(bag) then
            table.insert(list, { { "btn_x" }, T.take_bag })
        end
        if self.api.can_tidy() then
            table.insert(list, { { "btn_y" }, T.tidy })
        end
        if self.own > 0 then
            table.insert(list, { { "btn_rb" }, self.own > 1 and T.store_all or T.store })
        end
        table.insert(list, { { "btn_b" }, T.leave })
        self.shown = list
    elseif on_top and self.phase == "loot" then
        self.shown = { { { "btn_a" }, T.choose }, { { "btn_b" }, T.back } }
    elseif on_top then
        self.shown = { { { "btn_a" }, T.confirm }, { { "btn_lb", "btn_rb" }, T.least_most }, { { "btn_b" }, T.back } }
    end
    if not bag then
        D.rect(LEFT, TOP, 760, 72, PANEL)
        self:text(T.empty, LEFT + 20, TOP + 24, 26, WHITE)
        return
    end
    -- each letter is a piece: with very much to show, some words are left out
    self.crowded = math.min(#self.bags, 8) + math.min(#bag.stacks, 16) > 12
    self:draw_cards()
    if bag.other then
        local name, state = self:animal(bag)
        self:text(name .. (state ~= "" and "   " .. state or ""), LEFT, HEAD, 28, WHITE)
        return
    end
    if self.phase == "bags" then
        self:text(string.format(T.bag, self.bag), LEFT, HEAD, 28, WHITE)
        self:draw_loot(bag, SIDE)
        self:draw_side(bag)
        return
    end
    local loot = bag.stacks[self.row]
    local price = self.api.price(loot.item)
    local side = self.phase == "to" and SIDE_TO or SIDE
    local left = self:sign(self.api.kind(loot.item), LEFT, HEAD - 4, 38) and 50 or 0
    self:text(self.api.name(loot.item), LEFT + left, HEAD, 28, WHITE, "left", D.width() - 2 * LEFT - side - 40 - left)
    self:draw_loot(bag, side)
    if self.phase == "loot" then
        self:draw_side(bag)
    else
        self:draw_places(loot, price)
    end
end

-- How many, and where to
function Screen:draw_places(loot, price)
    local D, T, w = self.kit.draw, self.T, SIDE_TO
    local x, top = D.width() - LEFT - w, HEAD
    D.rect(x, top, w, 72, FOOT)
    self:text(T.quantity .. (price and "   " .. self.api.money(price * self.n) or ""), x + 20, top + 24, 24, WHITE)
    D.shape("chevron_left", x + w - 190, top + 20, 32, 32, self.n > 1 and WHITE or GREY)
    self:text(string.format("%d / %.0f", self.n, loot.quantity), x + w - 95, top + 24, 24, WHITE, "center")
    D.shape("chevron_right", x + w - 46, top + 20, 32, 32, self.n < loot.quantity and WHITE or GREY)
    D.rect(x, top + 72, w, math.min(#self.places, PLACES) * 58 + 24, PANEL)
    self:zone(x + w - 200, top, 52, 72, "left")
    self:zone(x + w - 56, top, 52, 72, "right")
    local first = self:top("to", self.to, PLACES, #self.places)
    for i = first, math.min(#self.places, first + PLACES - 1) do
        local p, on = self.places[i], i == self.to
        local y, fits = top + 84 + (i - first) * 58, p.room >= self.n
        self:zone(x, y, w, 58, "accept", function() self.to = i end)
        if on then
            D.rect(x, y, w, 56, WHITE)
        end
        local color = fits and (on and INK or WHITE) or on and { 122, 117, 130, 1 } or GREY
        self:text(p.bag and string.format(T.bag, p.number) or T.take, x + 20, y + 18, 21, color)
        local words = T.no_room
        if fits and p.bag then
            words = "" -- how full it would be
            self:bar(x + w - 180, y + 20, 160, 16, p.fill, p.size * self.n, on)
        elseif fits then
            words = self.n <= p.carried and T.carried_bag or p.carried > 0 and T.carried_new or self.n <= p.one and T.new_bag or T.two_new
        elseif p.both and p.room <= 0 then
            words = T.hands_full
        elseif p.bag and self.crowded and not on then
            words = p.fill and "" or "?"
            self:bar(x + w - 180, y + 20, 160, 16, p.fill)
        end
        self:text(words, x + w - 20, y + 18, 21, color, "right")
    end
end

return Screen
