-- Smart Trunk 1.3.0 for VISE (Luau, GTA VI 1.0.2.1)
--
-- Behind your car, trunk open or closed, A (Cross) packs the loot in that trunk into as few bags as possible. The prompt
-- is dark while there is nothing to tidy. Bags you carry are left alone.
-- If no bag can be freed (any more), the same loot is put together.
-- The automatic does the same for all your trunks when you turn it on and when the game starts, and for a trunk you put
-- a bag into.
-- With the option "Manage the bags", X at the open trunk opens a screen instead of the game's list: tidy, move loot from
-- bag to bag, take some of it along, store the bags you carry.
--   Hold RB (R1) and tap D-pad down twice : turns the automatic on and off.
--
-- Install: copy smart_trunk.luau to VISE's "scripts" folder and the files of lib to "scripts/lib".
--
-- Idea: Jonas. Inventory code adapted from Merge Da Bags 1.0.4 by NaveeleaL (MIT), which credits Maxello1's Stash Bag addon and Kerosene's
-- inventory.cpp (github.com/ACDevkit/Kerosene, MIT) for the layout of the inventory. Adding a bag after Real Garages VI by
-- korpsicle (MIT), carrying one after ViceNET by trevaun23 (MIT). See LICENSE.

local MenuBridge = require("menu_bridge")
local Core = require("smart_trunk_core")
local Screen = require("smart_trunk_screen")
Core.Pictures = require("smart_trunk_pictures")
local has_kit, Kit = pcall(require, "ui_kit") -- comes with VISE

-- Hold the first button and tap the second one twice to turn the automatic on and off. A short tap down only shows the
-- objective and the map. Taken by the game: LB (weapon wheel), RB + right (other character), holding a direction.
-- Taken by VISE's menu: RB + left, RB + A, LB + left, LB + right.
local PAD_HOLD_BUTTON = "RB"
local PAD_TAP_BUTTON = "DPAD_DOWN"
local PAD_TAP_TIME = 0.5 -- seconds at most from one tap to the next
local WATCH_EVERY = 2 -- seconds between two looks into the trunks
local FIRST_LOOK_AFTER = 0.3 -- the prompt has to wait for the first look
local FIND_CARS_EVERY = 30 -- seconds until the cars are searched again, if none were found
local MENU_POLL_S = 0.1
local TRUNK_CHECK_EVERY = 0.2 -- seconds between two looks at where the player stands
local BEHIND_FOR = 0.5 -- seconds behind the car before the prompt appears, not when just passing by
-- The game's own movement of bending into a trunk and moving things about, two seconds long, repeated while loot is moved
local LID_OPEN = 0.3 -- of 1; with a big spoiler the lid does not open all the way
local GESTURE_DICT = "gameplay@interaction_prop@veh_storage@car_sedan@outfit_swap@default@stand@2h@mid"
local GESTURE_CLIP = 0x4297EC12
local GESTURE_LENGTH = 1.9
local GESTURE_MAX = 12 -- seconds, whatever happens
local NO_ENTITY = string.rep("\0", 16)
local LINES_PER_TICK = 8 -- VISE drops lines when a script logs more than 16 per tick
local WAIT_AFTER_MOVE = 0.4 -- the game works a transfer off in a queue
local WAIT_BEFORE_CHECK = 1.5
local SCREEN_WAIT_LIMIT = 6 -- release the controls even if a move or a refresh never finishes
local MAX_PASSES = 6 -- of tidying, each one leaves fewer bags or fewer places with the same loot
local READS_PER_TICK = 150
local READS_PER_TICK_WATCH = 40
local MAX_RECORDS = 40000
local MAX_DEPTH = 10
local MAX_STACKS = 64

local SLOTS_CHARACTER = { 0xD07C7F8D, 0xDEA71BFA } -- Jason, Lucia
local ITEM_CHARACTER = 0x4F31C2D3
local ITEM_WARDROBE = 0x350BCC77 -- thousands of clothes, never searched
local ITEM_CARRIED = 0xADD53A2D
local ITEM_CARS = 0x87C367A9
local SLOT_LOOT = 0xE2F17C38
local SLOT_TRUNK = 0x23C538BE

local TEXTS = {
    ["en"] = {
        desc = "Packs the loot in your trunk into as few bags as possible, or puts the same loot together.",
        auto = "Tidy trunk automatically",
        auto_desc = "Frees bags, or else puts the same loot together: when you turn this on, when the game starts, and when you put a bag into a trunk that already holds one. There is nothing left to do at the trunk then.",
        nothing = "Show \"Nothing to tidy\"",
        nothing_desc = "Off: the prompt at the trunk is only there when something can be tidied.",
        mix = "Mix kinds of loot to free a bag",
        mix_desc = "Off: money, narcotics and jewelry are never put together, even if that takes more bags.",
        movement = "Movement",
        movement_desc = "Your character goes through the bags when you tidy an open trunk. Off: only the loot moves.",
        browse = "Manage the bags",
        browse_desc = "X at the open trunk opens a screen instead of the game's list: tidy, move loot between bags, take or store. For when the automatic is off.",
        browse_prompt = "Trunk bags",
        keys = {},
        closed = "Manage the bags with the trunk closed too",
        closed_desc = "Off: the bags can only be managed while the trunk is open, like the game's own list.",
        bag = "Bag %d",
        screen = "Trunk", count = "Bags: %d", thousands = ",", open = "Open", tidy = "Tidy bags", leave = "Close", choose = "Choose", back = "Back",
        confirm = "Confirm", quantity = "Quantity", take = "Take", least_most = "One / most", new_bag = "New bag",
        carried_bag = "Carried bag", hands_full = "Two bags carried", two_new = "Two new bags", take_bag = "Take bag", store = "Stow bag", store_all = "Stow bags", carried_new = "Carried bag + new",
        stored = "Your bags are in the trunk.", not_stored = "Not everything could be stored.", trunk_full = "No room in the trunk.",
        not_taken = "The loot could not be taken.", not_all_taken = "Not all of the loot could be taken.",
        taken_back = "The bag could not be made. The loot is back in the trunk.",
        bag_hidden = "The loot is in a bag you carry, but the bag cannot be seen.",
        no_room = "No room", capacity = "Capacity", narcotics = "Narcotics", jewelry = "Jewelry", money = "Marked Bills", animal = "Animal", animals = "Animals: %d", game_list = "Press X again: take it from the game's list.", not_given = "The animal stays in the trunk.", full = "Full", empty = "The trunk is empty",
        other = "Unknown item",
        list_failed = "The screen of the bags failed",
        shortcut = "Controller shortcut",
        shortcut_desc = "Hold RB and tap D-pad down twice to turn the automatic on or off.",
        prompt = "Tidy bags",
        prompt_nothing = "Nothing to tidy",
        moving = "Moving loot...",
        grouped = "Same loot put together",
        merged = "Loot packed - bags freed: %d",
        partial = "Loot packed - bags freed: %d. Left alone (size unknown): %s",
        stopped = "Stopped early, no loot lost",
        changed = "Loot amount changed! Check your bags before saving.",
        failed = "Bags could not be read",
        auto_on = "Automatic trunk tidying: ON",
        auto_off = "Automatic trunk tidying: OFF",
        fault = "Error, mod disabled. Details in vise.log",
    },
    ["pt"] = {
        desc = "Junta o saque do porta-malas no menor número de bolsas possível.",
        auto = "Organizar porta-malas automaticamente",
        auto_desc = "Libera bolsas ou, se não der, agrupa os itens iguais: ao ligar, ao iniciar o jogo e ao guardar uma bolsa num porta-malas que já tem outra. Com ele ligado, não há nada a fazer no porta-malas.",
        nothing = "Mostrar \"Nada a organizar\"",
        nothing_desc = "Desligado: o aviso no porta-malas só aparece quando há algo para organizar.",
        mix = "Misturar tipos para liberar bolsa",
        mix_desc = "Desligado: notas, narcóticos e joias nunca são juntados, mesmo que ocupem mais bolsas.",
        movement = "Animação",
        movement_desc = "O personagem mexe nas bolsas ao organizar com o porta-malas aberto. Desligado: só o saque é movido.",
        browse = "Gerenciar as bolsas",
        browse_desc = "O X no porta-malas aberto abre uma tela no lugar da lista do jogo: organizar, mover entre bolsas, pegar ou guardar. Para usar com o automático desligado.",
        browse_prompt = "Bolsas do porta-malas",
        keys = { alt = "Espaço" },
        closed = "Gerenciar também com o porta-malas fechado",
        closed_desc = "Desligado: só dá para gerenciar as bolsas com o porta-malas aberto, como na lista do próprio jogo.",
        bag = "Bolsa %d",
        screen = "Porta-malas", count = "Bolsas: %d", thousands = ".", open = "Abrir", tidy = "Organizar", leave = "Sair", choose = "Escolher", back = "Voltar",
        confirm = "Confirmar", quantity = "Quantidade", take = "Pegar", least_most = "Um / máximo", new_bag = "Nova bolsa",
        carried_bag = "Na bolsa das costas", hands_full = "Já tem duas bolsas", two_new = "Duas novas bolsas", take_bag = "Pegar bolsa", store = "Colocar bolsa", store_all = "Colocar bolsas", carried_new = "Bolsa das costas + nova",
        stored = "Suas bolsas estão no porta-malas.", not_stored = "Não foi possível guardar tudo.", trunk_full = "Sem espaço no porta-malas.",
        not_taken = "Não foi possível pegar o saque.", not_all_taken = "Não foi possível pegar todo o saque.",
        taken_back = "Não foi possível criar a bolsa. O saque voltou para o porta-malas.",
        bag_hidden = "O saque está em uma bolsa que você carrega, mas ela não aparece.",
        no_room = "Sem espaço", capacity = "Capacidade", narcotics = "Narcóticos", jewelry = "Joias", money = "Cédulas marcadas", animal = "Animal", animals = "Animais: %d", game_list = "Aperte X de novo: retire pela lista do jogo.", not_given = "O animal continua no porta-malas.", full = "Cheia", empty = "Porta-malas vazio",
        other = "Item desconhecido",
        list_failed = "A tela das bolsas falhou",
        shortcut = "Atalho do controle",
        shortcut_desc = "Segure RB e toque duas vezes na seta para baixo para ligar ou desligar o automático.",
        prompt = "Organizar bolsas",
        prompt_nothing = "Nada a organizar",
        moving = "Movendo o saque...",
        grouped = "Itens iguais agrupados",
        merged = "Saque organizado - bolsas liberadas: %d",
        partial = "Saque organizado - bolsas liberadas: %d. Não movido (tamanho desconhecido): %s",
        stopped = "Interrompido antes do fim, nenhum saque perdido",
        changed = "A quantidade de saque mudou! Confira as bolsas antes de salvar.",
        failed = "Não foi possível ler as bolsas",
        auto_on = "Porta-malas automático: LIGADO",
        auto_off = "Porta-malas automático: DESLIGADO",
        fault = "Erro, mod desativado. Detalhes em vise.log",
        names = {
            -- the words of the game itself
            ["Jewelry"] = "Joia", ["Precious Jewelry"] = "Joia preciosa", ["Imitation Jewelry"] = "Joia falsa",
            ["Necklace"] = "Colar", ["Gold"] = "Ouro", ["Marked Bills"] = "Cédulas marcadas", ["Marked Bills (large)"] = "Cédulas marcadas (grandes)",
            -- several kinds have one name in the game: told apart by what they are worth
            ["Marked Bills (valuable)"] = "Cédulas marcadas (valiosas)", ["Marked Bills (medium)"] = "Cédulas marcadas (médias)",
            ["Marked Bills (small)"] = "Cédulas marcadas (pequenas)", ["Marked Bills (tiny)"] = "Cédulas marcadas (miúdas)",
            ["Jewelry (rare)"] = "Joia (rara)", ["Cash"] = "Dinheiro",
            ["Cash Stacks"] = "Pilhas de dinheiro", ["Cash Cassette"] = "Cassete de dinheiro", ["Cocaine"] = "Cocaína",
            ["Half Brick Cocaine"] = "Meio tijolo de cocaína", ["Skimmed Brick of Cocaine"] = "Tijolo de cocaína surrupiado",
            ["Weed"] = "Maconha", ["Cannabis Vape Oil"] = "Óleo de cannabis para vape", ["Pills"] = "Pílulas",
            ["Crystal"] = "Metanfetamina", ["Molly"] = "MD", ["Shrooms"] = "Cogumelos", ["Acid"] = "Ácido",
            ["Anabolics"] = "Anabolizantes",
        },
    },
}

local T = TEXTS["en"]
local auto = false -- until the player turns it on
local options = { browse = false, closed = false, nothing = true, mix = true, movement = true, shortcut = true } -- as in the menu
local fault = false -- something is wrong with the game's inventory: the mod stays off until it is reloaded
local job = nil -- a search through the inventory that is running
local plan = nil -- moves still to be sent, then the check
local cars = nil -- where the cars are in the inventory, so that a look into the trunks does not search everything
local last_inv = nil
local asked, sizes_off, tags = {}, false, nil -- see ask_sizes
local watcher = Core.new_watcher()
-- The game keeps the animal itself in the car, hidden, and counts it from there. The item in the trunk only comes with a saved
-- game. known: "model|condition" of the animal each item stands for, seen when one is stored or taken out
watcher.animals = { known = { ["A73CBBBA"] = "0x19C29F14560B5178|3" }, before = {}, time = 0, bodies = {}, seen_bodies = {}, persons = {}, wait = 0 }
local watch_timer = 0
local tidy_trunks = false -- the automatic was just turned on: all trunks are due once
local poll_timer = 0
local pad_was_down = false
local pad_tap_left = 0 -- time left for the second tap
local listing = {} -- lines about the bags still to be written
local trunk_guids = {} -- trunk -> its GUID, also of one without a bag
local snapshot = nil -- the bags as last seen
local car = nil -- the car the player stands behind, or else the one last there
local car_id = nil -- its number in the inventory, from the cards
local last_car = nil -- the car the player is in or last sat in
local cards = nil -- the current cars of both characters as the game knows them, false if they cannot be read
local used = {} -- cars used since the mod was loaded, the newest first
local learned = {} -- model of a car -> its trunk in the inventory, false if there are two cars of that model
local car_trunk = {} -- the same for the very cars used since the mod was loaded
local trunks = {} -- all trunks of the player's cars that are out, also empty ones -> the car they are in
local visit = 0 -- counts up whenever the player walks up to a car
local snapshot_visit = nil
local prompt_off = false -- something about the prompt failed: only the prompt stays off
local prompt_id = nil
local prompt_place = nil
local x_place = nil -- the open trunk whose bags X shows; no prompt of ours then, the game has one for the X
local prompt_text = nil
local prompt_bright = nil -- can it be used right now? Dark if not, like the prompts of the game
local prompt_timer = 0
local prompt_tries = 0
local behind_for = 0
local at_trunk = false
local screen = nil
local moving = nil -- loot was moved on the screen: the trunk has to be read again
local list_off = not has_kit -- the screen failed: A tidies as without the option
local kit_left = 0 -- the kit is still called for a moment after the screen closed
-- The bags are managed on the screen, and only there. The automatic leaves nothing to manage.
local function manages()
    return options.browse and not auto and not list_off
end
local gesture = nil -- the player's character is going through the trunk
local taking = nil
local gesture_off = false -- the movement failed: loot is still tidied, only without it
local message = nil
local message_left = 0
local bridge = MenuBridge.new()
local page = nil

-- The VISE menu keeps the value it shows for an id it knows, whatever the script sends. After a change that did not
-- come from the menu the row gets its other id: the menu takes it for a new one and shows the right value.
local function show_auto()
    local row = page._items_by_id.auto
    if row.value ~= auto then
        row.value = auto
        row.id = row.id == "auto" and "auto_2" or "auto"
        bridge._dirty = true
    end
end

local function log(text)
    vise.log("smart_trunk: " .. text)
end

-- A notice of the game itself. The game cuts it after two short lines, so a longer text gets several.
local function notice(text)
    local parts = { "" }
    for word in string.gmatch(text, "%S+") do
        local last = parts[#parts]
        local letters = string.gsub(last .. word, "[\128-\191]", "") -- counts letters, not bytes
        if last ~= "" and #letters > 50 then
            table.insert(parts, word)
        else
            parts[#parts] = last == "" and word or last .. " " .. word
        end
    end
    for _, part in ipairs(parts) do
        local shown = false
        for _, kind in ipairs({ "card", "toast", "tip" }) do
            local ok, id = pcall(vise.gameui.notice, kind, "Smart Trunk", part, nil, 6)
            if ok and id then
                shown = true
                break
            end
        end
        if not shown then
            return false
        end
    end
    return true
end

local function say(text)
    message = nil
    log(text)
    if screen and screen.is_open then
        screen.note = text
        return
    end
    local ok, shown = pcall(notice, text)
    if not (ok and shown) then
        message = text
        message_left = 8
    end
end

local function busy(text)
    if screen and screen.is_open then
        return -- it says so itself
    end
    message = text
    message_left = 60
end

local function disable(reason)
    if fault then
        return
    end
    fault = true
    job = nil
    plan = nil
    log("disabled: " .. reason)
    say(T.fault)
end

-- After the first failure nothing is called any more: a crashed native can leave locks behind in the game.
local function N(name, sig, ...)
    if fault then
        return nil
    end
    local ok, result = pcall(vise.native.call, name, sig, ...)
    if not ok then
        disable(name .. " failed: " .. string.sub(tostring(result), 1, 150))
        return nil
    end
    return result
end

-- ---------------------------------------------------------------------------------------------------------------------
-- Inventory records
-- ---------------------------------------------------------------------------------------------------------------------

local function guid_text(b, at)
    return string.format("%08X-%08X-%08X-%08X", buffer.readu32(b, at), buffer.readu32(b, at + 4),
        buffer.readu32(b, at + 8), buffer.readu32(b, at + 12))
end

local function guid_copy(b, at)
    local g = buffer.create(32)
    buffer.copy(g, 0, b, at, 16)
    return g
end

local function guid_empty(b, at)
    return buffer.readu32(b, at) == 0 and buffer.readu32(b, at + 4) == 0
        and buffer.readu32(b, at + 8) == 0 and buffer.readu32(b, at + 12) == 0
end

-- Record: 0x00 GUID, 0x10 item, 0x14 parent GUID, 0x24 slot, 0x30 quantity (64 bit), 0x38 children
local function parse(b)
    return {
        guid = guid_copy(b, 0),
        id = guid_text(b, 0),
        item = buffer.readu32(b, 0x10),
        parent = guid_copy(b, 0x14),
        parent_id = guid_text(b, 0x14),
        has_parent = not guid_empty(b, 0x14),
        slot = buffer.readu32(b, 0x24),
        quantity = buffer.readu32(b, 0x30) + buffer.readu32(b, 0x34) * 4294967296,
        kids = math.min(buffer.readu32(b, 0x38), 8192),
    }
end

local function read_record(inv, guid)
    local out = buffer.create(256)
    if N("INVENTORY::INVENTORY_GET_INVENTORY_ITEM", "i32,buf,buf,b->b", inv, guid, out, false) == true then
        return parse(out)
    end
    return nil
end

local function read_child(inv, guid, index)
    local out = buffer.create(256)
    if N("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD", "i32,buf,i32,buf->b", inv, guid, index, out) == true
        and not guid_empty(out, 0) then
        return parse(out)
    end
    return nil
end

local function find_guid(inv, parent, item, slot)
    local out = buffer.create(32)
    if N("INVENTORY::INVENTORY_GET_GUID_FROM_ITEMID", "i32,buf,u32,u32,buf->b", inv, parent, item, slot, out) == true
        and not guid_empty(out, 0) then
        return out
    end
    return nil
end

local function read_bag(inv, r, trunk, holder)
    local stacks = {}
    for i = 0, math.min(r.kids, MAX_STACKS) - 1 do
        local loot = read_child(inv, r.guid, i)
        if fault then
            return nil
        end
        if loot and loot.slot == SLOT_LOOT then
            -- VISE does not tell scripts the version of the game. Loot that does not name its own bag as parent means
            -- that a patch changed the records, and then nothing in them can be trusted.
            if loot.parent_id ~= r.id then
                disable("the inventory looks different from GTA VI 1.0.2.1, was the game updated?")
                return nil
            end
            table.insert(stacks, loot)
        end
    end
    return { r = r, id = r.id, place = r.parent_id, trunk = trunk, holder = holder, stacks = stacks, partial = r.kids > MAX_STACKS }
end

-- ---------------------------------------------------------------------------------------------------------------------
-- Search. Modes: "watch" (a look into the trunks), "auto", "check"
-- ---------------------------------------------------------------------------------------------------------------------

local function current_inventory()
    local ped = N("PLAYER::PLAYER_PED_ID", "->h")
    if fault or not vise.native.handle_valid(ped) then
        return nil
    end
    local inv = N("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", ped)
    if inv == nil or inv == -1 or inv == 0 then
        return nil
    end
    return inv
end

local function find_root(inv)
    local root = nil
    for _, slot in ipairs(SLOTS_CHARACTER) do
        local who = find_guid(inv, buffer.create(32), ITEM_CHARACTER, slot)
        root = root or (who and read_record(inv, who))
    end
    for _ = 1, 16 do
        if not root or not root.has_parent then
            break
        end
        root = read_record(inv, root.parent)
    end
    return root
end

-- Starts at the cars found earlier, or nil if they are not there any more
local function cars_stack(inv)
    if not cars or #cars == 0 then
        return nil
    end
    local stack = {}
    for _, car in ipairs(cars) do
        local r = read_record(inv, car.guid)
        if not r or r.item ~= ITEM_CARS then
            return nil
        end
        table.insert(stack, { r = r, i = 0, depth = car.depth, cars = true })
    end
    return stack
end

local function start(mode, places)
    if fault then
        if mode ~= "watch" then
            say(T.fault)
        end
        return false
    end
    local inv = current_inventory()
    if inv ~= last_inv then -- loading screen, other save or other character
        last_inv = inv
        asked = {}
        cars = nil
        snapshot = nil
        watcher:reset()
    end
    if not inv then
        return false
    end
    local stack = mode == "watch" and cars_stack(inv) or nil
    local whole = stack == nil
    if whole then
        local root = find_root(inv)
        if fault then
            return false
        end
        if not root then
            if mode ~= "watch" then
                say(T.failed)
            end
            return false
        end
        stack = { { r = root, i = 0, depth = 0 } }
    end
    job = { mode = mode, places = places, inv = inv, stack = stack, whole = whole, cars = {}, trunks = {}, guids = {}, found = {}, others = {}, read = 0 }
    return not fault
end

-- The game knows how much of a bag each kind of loot takes. Asked once per kind and save.
local function ask_sizes(found)
    for _, bag in ipairs(found) do
        for _, loot in ipairs(bag.stacks) do
            local item = loot.item
            if sizes_off then
                return
            elseif not asked[item] then
                asked[item] = true
                if not tags then
                    tags = buffer.create(#Core.SIZE_TAGS * 4)
                    for i, tag in ipairs(Core.SIZE_TAGS) do
                        buffer.writeu32(tags, (i - 1) * 4, tag[1])
                    end
                end
                local out = buffer.create(16)
                local ok, hit = pcall(vise.native.call, "ITEMDATABASE::_ITEMDATABASE_DOES_ITEM_HAVE_ANY_TAG", "u32,buf,i32,buf,u32->b",
                    item, tags, #Core.SIZE_TAGS, out, 0)
                local ok2, most = pcall(vise.native.call, "ITEMDATABASE::_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT", "u32,u32,u32->i32",
                    item, SLOT_LOOT, 0)
                if not ok or not ok2 then
                    sizes_off = true
                    log("the game does not tell the sizes: " .. string.sub(tostring(ok and most or hit), 1, 120))
                    return
                end
                local tag = hit == true and Core.SIZE_TAGS[buffer.readu32(out, 0) + 1]
                local size = tag and tag[2] / Core.BAG_UNITS or nil
                log(string.format("size of %s: %s, counted with %s until now, at most %s", Core.name(item), tostring(size),
                    tostring(Core.SIZE[item]), tostring(most)))
                if size and most * size < 1 then -- the number would be full before the bag, which the planning does not know
                    Core.SIZE[item] = nil
                elseif size then
                    Core.SIZE[item] = size
                end
            end
        end
    end
end

local learn -- further down

local function say_result(r)
    if r.stopped then
        say(T.stopped)
    elseif r.freed <= 0 and r.grouped then
        say(T.grouped)
    elseif r.unknown then
        say(string.format(T.partial, r.freed, r.unknown))
    else
        say(string.format(T.merged, r.freed))
    end
end

local make_plan
local function check(done)
    local found = done.found
    local p = plan
    local now = Core.totals(found)
    if not Core.same_totals(p.totals, now) then
        if not p.checked_twice then -- the game may still be working off the last transfer
            p.checked_twice = true
            p.wait = WAIT_BEFORE_CHECK
            return
        end
        for item, n in pairs(p.totals) do
            if now[item] ~= n then
                log(string.format("%s: %.0f before, %.0f now", Core.name(item), n, now[item] or 0))
            end
        end
        plan = nil
        watcher:accept(found)
        say(T.changed)
        return
    end
    plan = nil
    watcher:accept(found)
    local r = { freed = (p.so_far and p.so_far.freed or 0) + p.bags - #found, grouped = p.grouped or (p.so_far and p.so_far.grouped),
        unknown = p.unknown, stopped = p.stopped, pass = (p.so_far and p.so_far.pass or 0) + 1 }
    if p.stopped or r.pass >= MAX_PASSES then
        say_result(r)
    else -- on until there is nothing left to do: a freed bag can leave the same loot in two others
        make_plan({ inv = p.inv, places = p.places, found = found, so_far = r })
    end
end

function make_plan(done)
    local places = done.places
    if places == "trunks" then
        places = {}
        for _, bag in ipairs(done.found) do
            if bag.trunk then
                places[bag.place] = true
            end
        end
    end
    local result = Core.plan(done.found, places, not options.mix)
    if #result.moves == 0 then -- no bag can be freed: at least the same loot together
        for place in pairs(places) do
            for _, m in ipairs(Core.regroup(done.found, place, not options.mix)) do
                table.insert(result.moves, m)
            end
        end
        result.grouped = #result.moves > 0
    end
    if #result.moves == 0 then
        watcher:accept(done.found)
        if done.so_far then
            say_result(done.so_far)
            return
        end
        log("trunk checked, nothing to move" .. (result.unknown and ", size unknown: " .. result.unknown or ""))
        return
    end
    plan = { inv = done.inv, moves = result.moves, unknown = result.unknown, grouped = result.grouped, totals = Core.totals(done.found),
        bags = #done.found, i = 1, wait = 0, places = places, so_far = done.so_far }
    if not done.so_far then
        busy(T.moving)
    end
end

local function finish()
    local done = job
    job = nil
    if done.read >= MAX_RECORDS then
        plan = nil
        if done.mode == "watch" then
            auto = false -- would fail every time
            show_auto()
        end
        say(T.failed)
        return
    end
    if done.whole then
        cars = done.cars
    end
    ask_sizes(done.found)
    if done.mode == "watch" then
        learn(done)
    end
    snapshot, trunks, trunk_guids = done.found, done.trunks, done.guids
    watcher.others = done.others
    watcher.animals.learn(done)
    snapshot_visit = at_trunk and visit or nil
    if done.mode == "watch" then
        local places = watcher:observe(done.found)
        if places and auto then
            start("auto", places)
        end
    elseif done.mode == "check" then
        check(done)
    else
        make_plan(done)
    end
end

local function step()
    for _ = 1, job.mode == "watch" and READS_PER_TICK_WATCH or READS_PER_TICK do
        local top = job.stack[#job.stack]
        if not top or job.read >= MAX_RECORDS then
            finish()
            return
        end
        if top.i >= top.r.kids then
            table.remove(job.stack)
        else
            local child = read_child(job.inv, top.r.guid, top.i)
            if fault then
                return
            end
            top.i += 1
            job.read += 1
            if child and child.slot == SLOT_LOOT and top.bag then
                local below = job.stack[#job.stack - 1] -- the trunk
                local bag = read_bag(job.inv, top.r, top.cars == true, below and below.r)
                if not bag then
                    return
                end
                table.insert(job.found, bag)
                table.remove(job.stack)
            elseif child then
                if job.guids[top.r.id] and child.kids == 0 and child.item ~= 0x970D49AE then -- in a trunk, but no bag: an animal of a hunt
                    table.insert(job.others, { r = child, id = child.id, place = top.r.id, item = child.item, other = true, stacks = {}, worth = 0 })
                end
                if top.cars and child.slot == SLOT_TRUNK then
                    job.trunks[child.id] = top.r.id
                    job.guids[child.id] = child.guid
                end
                if child.item == ITEM_CARS and not top.cars then
                    table.insert(job.cars, { guid = child.guid, depth = top.depth + 1 })
                end
                if child.kids > 0 and top.depth < MAX_DEPTH and child.item ~= ITEM_WARDROBE then
                    table.insert(job.stack, { r = child, i = 0, depth = top.depth + 1,
                        cars = top.cars or child.item == ITEM_CARS, bag = top.cars or top.r.item == ITEM_CARRIED })
                end
            end
        end
    end
end

-- ---------------------------------------------------------------------------------------------------------------------
-- Moving
-- ---------------------------------------------------------------------------------------------------------------------

-- The last transfer, to go on as soon as the game has done it. The fixed times are the most to wait then.
local sent = nil
local function sent_done()
    if not sent then
        return true
    end
    local r = current_inventory() == sent.inv and read_record(sent.inv, sent.guid)
    if r == false or fault then
        return false
    end
    if not r or r.item ~= sent.item or r.parent_id ~= sent.from or r.quantity <= sent.rest then
        sent = nil
        return true
    end
    return false
end

local function send(inv, m)
    -- The player can try again after the screen gives back control. Don't submit the same move twice.
    if sent and sent.timed_out and sent.inv == inv and screen and screen.is_open and not sent_done() then
        return false
    end
    -- Look again right before the call: both records must still be what the search saw.
    if current_inventory() ~= inv then
        log("another character or save, rest skipped")
        return false
    end
    local now, target = read_record(inv, m.loot.guid), read_record(inv, m.to.r.guid)
    if fault then
        return false
    end
    if not now or not target or now.item ~= m.loot.item or now.slot ~= SLOT_LOOT or now.quantity < m.n
        or now.parent_id ~= m.from.id or target.item ~= m.to.r.item or target.parent_id ~= m.to.place then
        log("the bags changed in between, rest skipped")
        return false
    end
    -- (from inventory, to inventory, loot GUID, quantity, target bag GUID, slot, 16 bytes result)
    local out = buffer.create(32)
    local ok = N("INVENTORY::_INVENTORY_TRANSFER_ITEM", "i32,i32,buf,i64,buf,u32,buf->b",
        inv, inv, m.loot.guid, m.n, m.to.r.guid, SLOT_LOOT, out)
    log(string.format("MOVE %.0fx %s from %s to %s: %s", m.n, Core.name(m.loot.item), m.from.id, m.to.id, tostring(ok)))
    sent = ok == true and { inv = inv, guid = m.loot.guid, item = now.item, from = now.parent_id, rest = now.quantity - m.n } or nil
    return ok == true
end

-- One transfer at a time, then a new search that compares the loot with what was there before.
local function work_off(dt)
    plan.wait -= dt
    plan.time = (plan.time or 0) + dt
    local soon = plan.sent and plan.time > (plan.i > #plan.moves and 0.2 or 0) and sent_done()
    if plan.wait > 0 and not soon then
        return
    end
    -- On the bag screen a check of the old contents can plan the same move again.
    if plan.sent and not soon and screen and screen.is_open then
        if plan.time < SCREEN_WAIT_LIMIT then
            return
        end
        plan.stopped = true
    end
    plan.sent = false
    local m = plan.moves[plan.i]
    if m and not plan.stopped then
        local ok = send(plan.inv, m)
        if fault then
            return
        end
        plan.stopped = not ok
        plan.i += 1
        plan.sent, plan.time = ok, 0
        plan.wait = (plan.stopped or plan.i > #plan.moves) and WAIT_BEFORE_CHECK or WAIT_AFTER_MOVE
        return
    end
    if not start("check") then
        plan = nil
        if message then -- start() has not said anything itself
            say(T.failed)
        end
    end
end

-- ---------------------------------------------------------------------------------------------------------------------
-- The prompt at the trunk
-- ---------------------------------------------------------------------------------------------------------------------

-- Like N(), but a failure only turns the prompt off. Returns up to three values.
local function P(name, sig, ...)
    if prompt_off or fault then
        return nil
    end
    local ok, a, b, c = pcall(vise.native.call, name, sig, ...)
    if not ok then
        prompt_off = true
        log("prompt disabled, " .. name .. " failed: " .. string.sub(tostring(a), 1, 150))
        return nil
    end
    return a, b, c
end

-- For the movement: a failure turns off nothing else. Returns up to three values.
local function G(name, sig, ...)
    if gesture_off then
        return nil
    end
    local ok, a, b, c = pcall(vise.native.call, name, sig, ...)
    if not ok then
        gesture_off = true
        log("movement disabled, " .. name .. " failed: " .. string.sub(tostring(a), 1, 150))
        return nil
    end
    return a, b, c
end

local function gesture_stop()
    if gesture then
        local ped, dict = gesture.ped, GESTURE_DICT
        gesture = nil
        if vise.native.handle_valid(ped) then
            pcall(vise.anim.stop, ped, dict, GESTURE_CLIP, 0.3)
        end
    end
end

-- Has to be asked for some time before it is needed
local function gesture_load()
    if options.movement and vise.anim and not gesture_off then
        local ok, loaded = pcall(vise.anim.has_dict_loaded, GESTURE_DICT)
        if ok and not loaded then
            ok = pcall(vise.anim.request_dict, GESTURE_DICT)
        end
        gesture_off = not ok
    end
end

-- Only at an open trunk and facing the car: nobody rummages through a closed lid or the air.
local function gesture_ped()
    if not options.movement or not vise.anim or gesture_off or gesture then
        return nil
    end
    local ped = G("PLAYER::PLAYER_PED_ID", "->h")
    if not ped or not vise.native.handle_valid(ped) or not vise.native.handle_valid(car) then
        return nil
    end
    local lid = G("VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", car, 5) or 0
    log(string.format("trunk open: %.2f", lid))
    if lid < LID_OPEN then
        log("no movement: trunk closed")
        return nil
    end
    local px, py = G("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    local fx, fy = G("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", ped, 0, 1, 0)
    local cx, cy = G("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", car, 0, 0, 0)
    if not (px and py and fx and fy and cx and cy) then
        return nil
    end
    local dx, dy = cx - px, cy - py
    if (fx - px) * dx + (fy - py) * dy < 0.6 * math.sqrt(dx * dx + dy * dy) then -- more than about 50 degrees off
        log("no movement: not facing the car")
        return nil
    end
    return ped
end

local function gesture_start()
    local ped = gesture_ped()
    if not ped then
        return
    end
    local ok, loaded = pcall(vise.anim.has_dict_loaded, GESTURE_DICT)
    if not ok or not loaded then
        log("no movement: not loaded")
        return
    end
    local played, result = pcall(vise.anim.play, ped, GESTURE_DICT, GESTURE_CLIP, { blend_in = 0.25, blend_out = 0.3, loop = true })
    if played and result and result.status == "playing" then
        gesture = { ped = ped, time = 0 }
        log("movement started")
    else
        log("no movement: " .. (played and tostring(result and result.status) or tostring(result)))
    end
end

-- Ends with the work, but not in the middle of a movement. Walking away, an error or a new character ends it at once.
local function gesture_update(dt)
    if not gesture then
        return
    end
    gesture.time += dt
    local working = plan or (job and job.mode ~= "watch")
    if not working and not gesture.finish then
        gesture.finish = math.max(math.ceil(gesture.time / GESTURE_LENGTH), 1) * GESTURE_LENGTH
    end
    if fault or not at_trunk or gesture.time >= math.min(gesture.finish or GESTURE_MAX, GESTURE_MAX) then
        log(string.format("movement over after %.1f s", gesture.time))
        gesture_stop()
    end
end

local function hide_prompt()
    x_place = nil
    if prompt_id then
        pcall(vise.gameui.prompt_hide, prompt_id)
    end
    prompt_id, prompt_place, prompt_bright = nil, nil, nil
end

-- Why there is a prompt or not, in the log whenever it changes
local last_reason = nil
local function reason(text)
    if text ~= last_reason then
        last_reason = text
        log("prompt: " .. text)
    end
end

local function set_bright(bright)
    if prompt_id and prompt_bright ~= bright then
        prompt_bright = bright
        P("HUD::_UI_PROMPT_SET_ENABLED", "i32,b->", prompt_id, bright)
        if prompt_off then
            hide_prompt()
        end
    end
end

local function darken()
    if options.nothing then
        set_bright(false)
    else
        hide_prompt()
    end
end

local function valid(entity)
    return type(entity) == "string" and entity ~= NO_ENTITY and vise.native.handle_valid(entity) == true
end

-- Is the player on foot right behind the car?
local function behind(ped, car)
    local px, py, pz = P("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    local cx, cy, cz = P("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", car, 0, 0, 0)
    local bx, by, bz = P("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", car, 0, -1, 0)
    if not (px and py and pz and cx and cy and cz and bx and by and bz) then
        return false
    end
    local dx, dy, dz = px - cx, py - cy, pz - cz
    bx, by = bx - cx, by - cy
    local back = dx * bx + dy * by
    local side = math.abs(dx * by - dy * bx)
    return back > 1.5 and back < 4.5 and side < 1.3 and math.abs(dz) < 2
end

-- ---------------------------------------------------------------------------------------------------------------------
-- The game's own cards of the current cars, one per character, the ones its Scooter Bros app shows. Each names the car in
-- the world and its number in the inventory. Only read, with VISE's checked reads, and only in the version of the game the
-- places below are from. Everything read is checked again; if anything is different, the mod goes by what it has seen.
-- ---------------------------------------------------------------------------------------------------------------------
local IMAGE_SIZE, IMAGE_TIME = 0xB06D000, 0x6AF783D4 -- of 1.0.2.1
local IMAGE_EXTRA = 0x4000000 -- launchers that convert the game (LMB 0.9) add sections behind its own
-- Windows puts the image anywhere in this range, on a multiple of 64 KB, usually the same until Windows is restarted.
local LOW, HIGH, STRIDE = 0x7FF000000000, 0x800000000000, 0xB000000 -- a stride is a bit less than the image
local CARDS_AT, CARDS_WAY = 0x98C17E0, { 0x28, 0x58, 0x18, 0x10 }
-- The way ends at a table: its size and room at 0x08 (32 bit each), then entries of a key, the key again with another
-- top bit, and the card. The game moves the table when it grows.
local TABLE_FIRST, TABLE_ENTRY, TABLE_CARD, TABLE_MOST = 0x28, 0x18, 0x10, 64
local CARD_CAR, CARD_HANDLE = 0xB8, 0xF8
local READS = 3 -- per tick, one takes about 0.2 ms
local reader = { step = "saved", wait = 0, broken = 0 }

local function u64(b, at)
    return buffer.readu32(b, at) + buffer.readu32(b, at + 4) * 4294967296
end

local function read(address, size)
    if address < 0x10000 or address >= 2 ^ 47 then
        return nil
    end
    return vise.memory.read(address, size)
end

-- What lies in a car, found the way the game's own list does it: the handle of the car leads to its address, that to the list of what
-- it holds, and each entry back to a handle. Only checked reads, a few per tick, and nothing is believed that does not
-- lead back to the same handle. Offsets of GTA VI 1.0.2.1.
do
    local HANDLES, POOLS, PARTS = 0x7445E40, 0xABBE7C0, 0xABBF3B0
    local HOLDS, IS_ITEM = 0x5C, 0x59 -- which part of an entity: what it holds, and the item it stands for
    local WAIT = {}
    local memo, left, base = {}, 0, nil

    -- 64 bit numbers as two halves, high and low
    local function mul(ah, al, bh, bl)
        local a0, a1, b0, b1 = al % 65536, al // 65536, bl % 65536, bl // 65536
        local low = a0 * b0
        local m1 = a1 * b0 + low // 65536
        local mid = m1 % 65536 + a0 * b1
        local function part(x, y)
            return ((x % 65536) * y + ((x // 65536) * (y % 65536) % 65536) * 65536) % 4294967296
        end
        local high = a1 * b1 + m1 // 65536 + mid // 65536
        return (high + part(ah, bl) + part(al, bh)) % 4294967296, (mid % 65536) * 65536 + low % 65536
    end

    local function add(ah, al, bh, bl)
        local low = al + bl
        return (ah + bh + low // 4294967296) % 4294967296, low % 4294967296
    end

    local function rotate(h, l, n)
        if n >= 32 then
            h, l, n = l, h, n - 32
        end
        return bit32.bor(bit32.lshift(h, n), bit32.rshift(l, 32 - n)), bit32.bor(bit32.lshift(l, n), bit32.rshift(h, 32 - n))
    end

    local function mix(h, l)
        h, l = mul(h, bit32.bxor(l, bit32.rshift(h, 1)), 0xFF51AFD7, 0xED558CCD)
        h, l = mul(h, bit32.bxor(l, bit32.rshift(h, 1)), 0xC4CEB9FE, 0x1A85EC53)
        return h, bit32.bxor(l, bit32.rshift(h, 1))
    end

    -- MurmurHash3 (public domain, Austin Appleby), x64 128 bit, seed 0, of the 16 bytes at `at`: its lowest 32 bits
    local function hash(b, at)
        local ah, al = mul(buffer.readu32(b, at + 4), buffer.readu32(b, at), 0x87C37B91, 0x114253D5)
        ah, al = rotate(ah, al, 31)
        ah, al = mul(ah, al, 0x4CF5AD43, 0x2745937F)
        ah, al = rotate(ah, al, 27)
        ah, al = mul(ah, al, 0, 5)
        ah, al = add(ah, al, 0, 0x52DCE729)
        local bh, bl = mul(buffer.readu32(b, at + 12), buffer.readu32(b, at + 8), 0x4CF5AD43, 0x2745937F)
        bh, bl = rotate(bh, bl, 33)
        bh, bl = mul(bh, bl, 0x87C37B91, 0x114253D5)
        bh, bl = rotate(bh, bl, 31)
        bh, bl = add(bh, bl, ah, al)
        bh, bl = mul(bh, bl, 0, 5)
        bh, bl = add(bh, bl, 0, 0x38495AB5)
        al, bl = bit32.bxor(al, 16), bit32.bxor(bl, 16)
        ah, al = add(ah, al, bh, bl)
        bh, bl = add(bh, bl, ah, al)
        ah, al = mix(ah, al)
        bh, bl = mix(bh, bl)
        local _, low = add(ah, al, bh, bl)
        return low
    end

    -- A look takes more reads than one tick may cost: what was read is kept, and the look starts over in the next tick
    local function get(address, size)
        local key = string.format("%.0f/%d", address, size)
        if memo[key] == nil then
            if left == 0 then
                error(WAIT)
            end
            left -= 1
            memo[key] = read(address, size) or false
        end
        return memo[key] or nil
    end

    local function pointer(address)
        local b = get(address, 8)
        return b and u64(b, 0) or 0
    end

    local function entity_of(b, at)
        local head = get(base + HANDLES, 16)
        local groups = head and buffer.readu32(head, 0) or 0
        if groups == 0 or bit32.band(groups, groups - 1) ~= 0 then
            return nil
        end
        local h, wanted = hash(b, at), buffer.readstring(b, at, 16)
        local group = bit32.band(bit32.rshift(h, 7), groups - 1)
        for _ = 1, 8 do
            local g = get(u64(head, 8) + group * 0x190, 0x190) -- 16 marks, then 16 times a handle and a pointer
            local free = g == nil
            for i = 0, g and 15 or -1 do
                local mark = buffer.readu8(g, i)
                free = free or mark == 0x80
                if mark == h % 128 and buffer.readstring(g, 0x10 + i * 24, 16) == wanted then
                    return pointer(u64(g, 0x20 + i * 24) + 0x18)
                end
            end
            if free then
                return nil
            end
            group = bit32.band(group + 1, groups - 1)
        end
        return nil
    end

    local function handle_of(entity)
        local node = pointer(entity + 0x10)
        for _ = 1, 24 do
            local link = node ~= 0 and get(node, 16)
            if not link then
                return nil
            end
            local b = get(u64(link, 0) + 8, 16)
            if b and not guid_empty(b, 0) and entity_of(b, 0) == entity then
                return buffer.readstring(b, 0, 16)
            end
            node = u64(link, 8)
        end
        return nil
    end

    -- The game's short references: place in the pool, kind, and a count that tells a new entity from an old one
    local function entity_at(ref)
        local i = bit32.band(ref, 0x1FFFF)
        local pool = i ~= 0x1FFFF and get(pointer(base + POOLS + bit32.extract(ref, 17, 5) * 8), 0x38)
        local b = pool and get(u64(pool, 0x28) + i * 4, 4)
        if not b then
            return nil
        end
        local state, must = buffer.readu32(b, 0), buffer.readu32(pool, 0x30)
        if bit32.extract(state, 17, 10) ~= bit32.rshift(ref, 22) or bit32.band(state, must) ~= must then
            return nil
        end
        return u64(pool, 0) + buffer.readu32(pool, 8) * i
    end

    local function part_of(ref, which)
        local t = get(base + PARTS + bit32.extract(ref, 17, 5) * 0x238, 0x60)
        local n, kind = t and buffer.readu32(t, 0x14) or 0, t and buffer.readu8(t, which) or 0xFF
        if n == 0 or kind == 0xFF then
            return nil
        end
        -- four bytes from an even place, of which two are the number
        local at = u64(t, 0x20) + (n * bit32.band(ref, 0x1FFFF) + kind) * 2
        local b = get(at - at % 4, 4)
        local i = b and buffer.readu16(b, at % 4) or 0xFFFF
        local list = i ~= 0xFFFF and get(u64(t, 0x30) + kind * 16, 16)
        return list and u64(list, 0) + i * u64(list, 8) or nil
    end

    -- Kept there as two numbers of 8 bytes, each with its halves the other way round than in a record of the inventory
    local function as_record(g)
        if buffer.readu32(g, 0) ~= 0x80000000 and buffer.readu32(g, 4) == 0x80000000 then
            local r = buffer.create(32)
            for i = 0, 3 do
                buffer.writeu32(r, i * 4, buffer.readu32(g, bit32.bxor(i, 1) * 4))
            end
            return r
        end
        return g
    end

    local function in_trunk(id)
        for _, other in ipairs(watcher.others or {}) do
            if other.id == id then
                return true
            end
        end
        return false
    end

    -- nil if the way is another one in this version of the game, otherwise all that lies in the car
    local function look_into(vehicle)
        local a = watcher.animals
        if not a.ref then
            local entity = entity_of(buffer.fromstring(vehicle), 0)
            if not entity or entity == 0 or handle_of(entity) ~= vehicle then
                return nil
            end
            local b = get(entity + 0x9C, 4)
            a.ref = b and buffer.readu32(b, 0) or nil
            if not a.ref then
                return nil
            end
        end
        local holds, all = part_of(a.ref, HOLDS), {}
        local b = holds and get(holds + 0x14, 4)
        for i = 0, b and math.min(buffer.readu32(b, 0), 16) - 1 or -1 do
            local r = get(holds + 0x58 + i * 0x90, 4)
            local ref = r and buffer.readu32(r, 0) or 0x1FFFF
            if not a.seen_bodies[ref] then
                local entity = entity_at(ref)
                local handle = entity and handle_of(entity)
                if handle then
                    a.seen_bodies[ref] = { handle = handle }
                end
            end
            local seen = a.seen_bodies[ref]
            if seen and not (seen.id and in_trunk(seen.id)) then -- the item comes a moment after the animal, stored again it is a new one
                local item = part_of(ref, IS_ITEM)
                local g = item and get(item + 0x1038, 16)
                g = g and as_record(g)
                if g and not guid_empty(g, 0) and guid_text(g, 0) ~= seen.id then
                    a.seen_bodies[ref] = { handle = seen.handle, id = guid_text(g, 0), guid = guid_copy(g, 0) }
                end
            end
            table.insert(all, a.seen_bodies[ref])
        end
        return all
    end

    -- Every tick at the trunk. True: something else lies in the car than before.
    function watcher.animals.follow(dt, vehicle)
        local a = watcher.animals
        if a.car ~= vehicle or a.visit ~= visit then
            a.car, a.visit, a.ref, a.bodies, a.seen_bodies, a.pass, a.wait = vehicle, visit, nil, {}, {}, nil, 0
        end
        if not vehicle or a.unknown or #vehicle ~= 16 or not vise.memory or not vise.memory.read then
            return false
        end
        a.wait -= dt
        if not a.pass then
            if a.wait > 0 then
                return false
            end
            if not base then
                local ok, found = pcall(vise.native.call, "VISE::_GAME_IMAGE_BASE", "->u64")
                base = ok and tonumber(found) or reader.base
                if not base then
                    return false
                end
            end
            a.pass, memo = true, {}
        end
        left = READS
        local ok, all = pcall(look_into, vehicle)
        if not ok and all == WAIT then
            return false
        end
        a.pass, a.wait = nil, 0.2
        if not ok or not all then
            a.failed = (a.failed or 0) + 1
            if a.failed >= 5 then -- not just a car that is about to go
                a.unknown = true
                log("animals: what lies in the car cannot be read: " .. string.sub(tostring(all), 1, 120))
            end
            return false
        end
        a.failed = 0
        local changed = #all ~= #a.bodies
        for i, body in ipairs(all) do
            changed = changed or body ~= a.bodies[i]
        end
        a.bodies = all
        return changed
    end
end

local function is_image(address)
    local b = read(address, 0x40)
    if not b or buffer.readu16(b, 0) ~= 0x5A4D then
        return false
    end
    local pe = read(address + buffer.readu32(b, 0x3C), 0x54)
    if not pe or buffer.readu32(pe, 0) ~= 0x4550 or buffer.readu32(pe, 8) ~= IMAGE_TIME then
        return false
    end
    local size = buffer.readu32(pe, 0x50)
    return size >= IMAGE_SIZE and size <= IMAGE_SIZE + IMAGE_EXTRA
end

local function cards_failed(why)
    cards = false
    log("current cars cannot be read, " .. why .. ": going by the cars used")
end

-- Nothing sensible there, also while a save is loading
local function no_cards(r)
    r.i, r.step, r.wait = nil, "way", 1
    r.broken += 1
    cards = cards and {} or cards
    if r.broken == 60 then -- tried again all the same: the player may just be in the menu
        cards_failed("not where they were")
    end
end

local function table_of_cards(address)
    local head = read(address, 0x10)
    local n = head and math.max(buffer.readu32(head, 8), buffer.readu32(head, 12)) or 0
    local b = n > 0 and n <= TABLE_MOST and read(address, TABLE_FIRST + n * TABLE_ENTRY)
    if not b then
        return nil
    end
    local list, keys = {}, 0
    for i = 0, n - 1 do
        local at = TABLE_FIRST + i * TABLE_ENTRY
        local key = bit32.band(buffer.readu32(b, at), 0x7FFFFFFF)
        if key ~= 0 and key == bit32.band(buffer.readu32(b, at + 8), 0x7FFFFFFF) then
            keys += 1
            local card = u64(b, at + TABLE_CARD)
            if card >= 0x10000 and card < 2 ^ 47 and card % 8 == 0 and not table.find(list, card) then
                table.insert(list, card)
            end
        end
    end
    return keys > 0 and list or nil
end

local function read_cards_step()
    local r = reader
    if r.step == "saved" then
        local known, saved = pcall(vise.storage.get, "image")
        local base = known and type(saved) == "string" and tonumber(saved, 16)
        if base and is_image(base) then
            r.base, r.step = base, "way"
        else
            r.step, r.probe = "probe", LOW
        end
    elseif r.step == "probe" then -- any module here?
        if r.probe >= HIGH then
            r.dead = true
            cards_failed("other version of the game or of LMB")
            return
        end
        r.at, r.probe = r.probe, r.probe + STRIDE
        if read(r.at, 8) then
            r.step, r.stop = "walk", r.at - IMAGE_SIZE
        end
    elseif r.step == "walk" then -- down to its first bytes
        local b = read(r.at, 4)
        if b and buffer.readu16(b, 0) == 0x5A4D then
            r.step = "probe"
            if is_image(r.at) then
                r.base, r.step = r.at, "way"
                pcall(vise.storage.set, "image", string.format("%X", r.base))
            end
        else
            r.at -= 0x10000
            if r.at < r.stop then
                r.step = "probe"
            end
        end
    elseif r.step == "way" then
        r.i = (r.i or 0) + 1
        local b = read(r.i == 1 and r.base + CARDS_AT or r.p + CARDS_WAY[r.i - 1], 8)
        r.p = b and u64(b, 0) or 0
        if r.p == 0 then
            no_cards(r)
        elseif r.i > #CARDS_WAY then
            r.i, r.step = nil, "list"
        end
    elseif r.step == "list" then
        local list = table_of_cards(r.p)
        if list then
            r.todo, r.found, r.step = list, {}, "cards"
        else
            no_cards(r)
        end
    else
        local card = table.remove(r.todo)
        local b = card and read(card, CARD_HANDLE + 16)
        if b and buffer.readu32(b, CARD_CAR) == 0x80000000 and buffer.readu32(b, CARD_CAR + 4) == 0 then
            local handle = buffer.readstring(b, CARD_HANDLE, 16)
            if valid(handle) then
                table.insert(r.found, { car = handle, id = guid_text(b, CARD_CAR) })
            end
        elseif not card then
            local names = {}
            for _, c in ipairs(r.found) do
                table.insert(names, string.sub(c.id, 19))
            end
            table.sort(names)
            local text = #names > 0 and table.concat(names, ", ") or "none"
            if text ~= r.said then
                r.said = text
                log("current cars: " .. text)
            end
            cards, r.found, r.step, r.wait, r.broken = r.found, nil, "way", 1, 0
        end
    end
end

local function read_cards(dt)
    if reader.dead or fault then
        return
    elseif not vise.memory or not vise.memory.read then
        reader.dead = true
        cards_failed("this VISE has no checked reads")
        return
    end
    reader.wait -= dt
    for _ = 1, READS do
        if reader.wait > 0 or reader.dead then
            return
        end
        local ok, problem = pcall(read_cards_step)
        if not ok then
            reader.dead = true
            cards_failed(string.sub(tostring(problem), 1, 120))
        end
    end
end

-- The car the player stands behind on foot, or nil. Without the cards only cars used before: there is no safe way to look for others.
-- VEHICLE::GET_CLOSEST_VEHICLE crashed the game (it fails while a car is being loaded), VISE's _POOL_ searches stop it
-- for 0.15 seconds each.
local function car_ahead(ped)
    if last_car ~= used[1] and valid(last_car) then
        local at = table.find(used, last_car)
        if at then
            table.remove(used, at)
        end
        table.insert(used, 1, last_car)
        used[9] = nil
    end
    if P("PED::IS_PED_ON_FOOT", "h->b", ped) ~= true then
        return nil
    end
    if cards ~= false then
        for _, c in ipairs(cards or {}) do
            if valid(c.car) and behind(ped, c.car) then
                return c.car, c.id
            end
        end
        return nil
    end
    for _, known in ipairs(used) do
        if valid(known) and behind(ped, known) then
            return known
        end
    end
    return nil
end

local function model_of_car()
    return tostring(P("ENTITY::GET_ENTITY_MODEL", "h->u64", car))
end

-- Which trunk of the inventory belongs to the car? Its card says so. Without the cards the game does not: the numbers differ, most cars have the same kind
-- of trunk, and the trunk of the car itself looks empty even when it is not. So only what the mod has seen counts.
local function trunk_of_car()
    if cards ~= false then
        for place, id in pairs(trunks) do
            if id == car_id then
                return place
            end
        end
        return nil
    end
    local place = car_trunk[car]
    if not place then
        place = learned[model_of_car()]
        for other, taken in pairs(car_trunk) do
            if taken == place and valid(other) then
                return nil -- that car is still around, this is only one like it
            end
        end
        if place and trunks[place] and car == last_car then
            car_trunk[car] = place
        end
    end
    return place and trunks[place] and place or nil
end

-- Asked several times a second, but only worked out again after a new look at the bags
local checked = {}
local function untidy(place)
    if checked.snapshot ~= snapshot or checked.mix ~= options.mix then
        checked = { snapshot = snapshot, mix = options.mix, places = {} }
    end
    if checked.places[place] == nil then
        checked.places[place] = #Core.plan(snapshot, { [place] = true }, not options.mix).moves > 0
            or #Core.regroup(snapshot, place, not options.mix) > 0
    end
    return checked.places[place]
end

-- For a car whose trunk is not known: is there nothing to tidy whichever trunk it is?
local function all_tidy()
    local model, others = model_of_car(), {}
    for m, place in pairs(learned) do
        if place and m ~= model then
            others[place] = true
        end
    end
    for _, bag in ipairs(snapshot) do
        if bag.trunk and not others[bag.place] and untidy(bag.place) then
            return false
        end
    end
    return true
end

-- A bag was put in or taken out while the player stood at the car all the time: that is the trunk of this car.
function learn(done)
    if cards ~= false or not at_trunk or not snapshot or snapshot_visit ~= visit or not valid(car) then
        return
    end
    local change = {}
    for _, bag in ipairs(snapshot) do
        change[bag.id] = bag.trunk and bag.place or nil
    end
    local places = {}
    for _, bag in ipairs(done.found) do
        if bag.trunk then
            if change[bag.id] == bag.place then
                change[bag.id] = nil
            else
                places[bag.place] = true
            end
        end
    end
    for _, place in pairs(change) do
        places[place] = true
    end
    local place = next(places)
    if not place or next(places, place) or not trunks[place] or not done.trunks[place] then
        return -- nothing, two trunks at once, or a car that just came out of the garage
    end
    local model = model_of_car()
    if car_trunk[car] == place and learned[model] ~= nil then
        return
    end
    for other, taken in pairs(car_trunk) do
        if taken == place then
            car_trunk[other] = nil
        end
    end
    car_trunk[car] = place
    if learned[model] == nil then
        learned[model] = place
    elseif learned[model] ~= place then
        learned[model] = false -- two cars of this model
    end
    pcall(vise.storage.set, "cars", learned)
    log("trunk " .. place .. " belongs to car model " .. model .. (learned[model] and "" or ", which there are two of"))
end

-- Motorcycles and the like have no doors. If the game does not say, it counts as a car.
local doors = {}
local function has_doors()
    if doors.car ~= car then
        local ok, n = pcall(vise.native.call, "VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS", "h->i32", car)
        doors = { car = car, any = not ok or type(n) ~= "number" or n > 0 }
        log("doors of the vehicle: " .. tostring(n))
    end
    return doors.any
end

-- One line per bag, VISE cuts long ones
local function describe(place)
    for _, bag in ipairs(snapshot) do
        if bag.place == place then
            local f, loot = Core.fill(bag), {}
            for _, stack in ipairs(bag.stacks) do
                table.insert(loot, string.format("%.0fx %s", stack.quantity, Core.name(stack.item)))
            end
            table.insert(listing, string.format("  bag %08X slot %08X ", bag.r.item, bag.r.slot) .. (f and string.format("%.0f %%", f * 100) or "?") .. ": " .. table.concat(loot, ", "))
        end
    end
end

-- ---------------------------------------------------------------------------------------------------------------------
-- The screen of the bags, drawn by lib/smart_trunk_screen.luau
-- ---------------------------------------------------------------------------------------------------------------------

local function tidy(place, on_screen)
    if not taking and not plan and (not job or job.mode == "watch") then
        job = nil
        if start("auto", { [place] = true }) and not on_screen then
            gesture_start()
        end
    end
end

local function bags_in(place)
    local bags = {}
    for _, bag in ipairs(snapshot or {}) do
        if bag.place == place then
            table.insert(bags, bag)
        end
    end
    return bags
end

-- An animal of a hunt, or anything else in the hands that is not a bag, is put into the trunk with the game's own X, and
-- its name stands where our buttons are explained. A bag on the back counts as one, an animal does not.
local function hands_taken()
    local ped = P("PLAYER::PLAYER_PED_ID", "->h")
    watcher.animals.held = nil
    local thing = valid(ped) and P("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", "h->h", ped)
    if not valid(thing) then
        return false
    elseif P("ENTITY::IS_ENTITY_A_PED", "h->b", thing) == true then
        watcher.animals.held = thing
        return true
    elseif P("0x0A39FD3BB0CC7794", "h->i32", ped) == 0 then
        return true
    end
    -- The first one is the bag: is there an animal in the other hand? The game's list of what is carried in one of its ways
    -- (0x08 number, 0x10 size of each, 0x14 flags, 0x28 the entities)
    for way = 0, 3 do
        local ok, list = pcall(vise.native.call, "ENTITY::_GET_CARRIABLE_ENTITY_LIST_FROM_PED", "h,i32,u32->u64", ped, way, 0)
        list = ok and tonumber(list) or 0
        local b = list ~= 0 and read(list, 0x28 + 6 * 16)
        if b and buffer.readu32(b, 0x10) == 16 and buffer.readu32(b, 0x14) % 2 == 0 then
            for i = 0, math.min(buffer.readu32(b, 8), 6) - 1 do
                local other = buffer.readstring(b, 0x28 + i * 16, 16)
                if valid(other) and P("ENTITY::IS_ENTITY_A_PED", "h->b", other) == true then
                    watcher.animals.held = other
                    return true
                end
            end
        end
    end
    return false
end

local function can_browse(place)
    return manages() and place ~= nil and trunk_guids[place] ~= nil -- also an empty one: bags can be stored there
end

local function close_list()
    if screen and screen.is_open then
        Kit.unfocus(screen)
    end
end

-- Takes some loot out of a bag in the trunk. The loot itself is moved. Only the bag is asked for, with the game's own
-- command for adding an item (its layout: korpsicle, Real Garages VI, MIT), and only if none of the carried ones has room.
local ADD_NUMBER_AT = 0x3EAE9ED -- in the command's code: the number that the type of a request must have at +0x10
local CARRY_SLOTS = { 0x2A0DE6F6, 0x42ED18B0 }

local function add_bag(inv, holder, item, slot)
    local ok, base = pcall(vise.native.call, "VISE::_GAME_IMAGE_BASE", "->u64")
    base = ok and tonumber(base) or reader.base
    local b = base and read(base + ADD_NUMBER_AT, 8)
    if not b or buffer.readu32(b, 0) ~= 0xDF027728 or buffer.readu32(b, 4) ~= 0xD21B3990 then
        log("take: other version of the game, no bag asked for")
        return false
    end
    local kind = base + ADD_NUMBER_AT - 0x10
    local r = buffer.create(0x50)
    buffer.writeu32(r, 0, kind % 4294967296)
    buffer.writeu32(r, 4, kind // 4294967296)
    buffer.writeu32(r, 0x08, 0x9E01FDAB) -- the reason: the game's own transfer
    buffer.writeu32(r, 0x24, item)
    buffer.writeu32(r, 0x28, 1)
    buffer.copy(r, 0x2C, holder.guid, 0, 16)
    buffer.writeu32(r, 0x3C, slot)
    local ok2, result = pcall(vise.native.call, "INVENTORY::_INVENTORY_ADD_ITEM_BY_GUID", "i32,buf->i32", inv, r)
    log(string.format("take: asked for bag %08X at slot %08X: %s %s", item, slot, tostring(ok2),
        type(result) == "number" and string.format("%08X", result % 4294967296) or string.sub(tostring(result), 1, 150)))
    return ok2
end

local function holders(inv)
    local all = {}
    for _, slot in ipairs(SLOTS_CHARACTER) do
        local who = find_guid(inv, buffer.create(32), ITEM_CHARACTER, slot)
        local at = who and find_guid(inv, who, 0xADD53A2D, 0x5E21B84F)
        local r = at and read_record(inv, at)
        local seen = false
        for _, h in ipairs(all) do
            seen = seen or (r ~= nil and h.id == r.id)
        end
        if r and not seen then
            table.insert(all, r)
        end
    end
    return all
end

local function carried_bags(inv)
    local bags = {}
    for i, h in ipairs(holders(inv)) do
        for k = 0, math.min(h.kids, 8) - 1 do
            local r = read_child(inv, h.guid, k)
            local bag = r and read_bag(inv, r, false, i)
            if bag then
                table.insert(bags, bag)
            end
        end
    end
    return bags
end

local function describe_carried(what, bags)
    log("take: " .. what .. ", carried bags: " .. #bags)
    for _, bag in ipairs(bags) do
        local loot = {}
        for _, s in ipairs(bag.stacks) do
            table.insert(loot, string.format("%.0fx %s", s.quantity, Core.name(s.item)))
        end
        log(string.format("take:   %s item %08X slot %08X holder %d: %s", bag.id, bag.r.item, bag.r.slot, bag.holder, table.concat(loot, ", ")))
    end
end

-- A row of the screen can be made of several records: how many to move of each
local function split(row, n)
    local parts = {}
    for _, s in ipairs(row.parts) do
        local some = math.min(s.quantity, n)
        if some > 0 then
            table.insert(parts, { loot = s, n = some })
            n -= some
        end
    end
    return parts
end

-- Takes loot along: first into the bags that are carried, the rest into new ones, never more than the two the game allows.
local function take(row, from, n, whole)
    if taking or plan or fault then
        return
    end
    local inv = current_inventory()
    local held = inv and holders(inv) or {}
    if #held ~= 1 then
        log("take: places to carry a bag: " .. #held)
        say(T.not_taken)
        return
    end
    log(whole and "take: a whole bag" or string.format("take: %dx %s of %.0f", n, Core.name(row.item), row.quantity))
    describe_carried("before", carried_bags(inv))
    taking = { inv = inv, holder = held[1], from = from, size = Core.SIZE[row.item] or 1, parts = split(row, n), left = n,
        used = {}, new = {}, time = 0, step = "next", whole = whole }
end

-- All of a bag into a new one on the character's back; the game removes the empty one from the trunk
local function take_bag(bag)
    local row = { parts = {}, quantity = 0 }
    for _, r in ipairs(bag.stacks) do
        for _, part in ipairs(r.parts) do
            table.insert(row.parts, part)
            row.quantity += part.quantity
        end
    end
    take(row, bag, row.quantity, true)
end

-- A carried bag is an item and an object on the character's back. Making the object and linking the two as ViceNET does
-- (trevaun23, MIT).
local BAG_MODEL, BAG_CONFIG = "0xCC8B2EC5037E818D", 0xF381087C
local PLACES = { 0x831E3BE5, 0xC9843C43 } -- where the game itself hangs them: human_duffle_back, the second at human_left_hand
local BAGS_CARRIED, IS_CARRIED = "0x0A39FD3BB0CC7794", "0x744F16C49CD74411" -- (ped) -> number, (object) -> bool

local function Q(name, sig, ...)
    local ok, a, b = pcall(vise.native.call, name, sig, ...)
    if not ok then
        log("take: " .. name .. " failed: " .. string.sub(tostring(a), 1, 150))
        return nil
    end
    return a, b
end

local function on_back(ped)
    local thing = Q("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", "h->h", ped)
    return valid(thing) and thing or nil
end

local function is_carried(ped, t)
    if on_back(ped) == t.object then
        return true
    end
    local count = t.count and Q(BAGS_CARRIED, "h->i32", ped)
    return count ~= nil and count > t.count
end

local function next_step(t, step)
    t.step, t.time = step, 0
end

-- The loot must not stay in a bag nobody can see: back to where it was
local function show_failed(t, why)
    log("take: the bag cannot be seen: " .. why)
    if t.request then
        Q("VISE::_CREATE_RELEASE", "u32->", t.request)
    end
    if valid(t.object) then -- our own, nothing is in it
        Q("ENTITY::DELETE_ENTITY", "buf->", buffer.fromstring(t.object))
    end
    t.request, t.object, t.back = nil, nil, {}
    for _, bag in ipairs(carried_bags(t.inv)) do
        for _, hidden in ipairs(t.show) do
            if hidden.id == bag.id then
                for _, loot in ipairs(bag.stacks) do
                    table.insert(t.back, { loot = loot, bag = bag })
                end
            end
        end
    end
    if not read_record(t.inv, t.from.r.guid) then -- the game removed the emptied bag from the trunk: a new one there
        local hidden = {}
        for _, bag in ipairs(carried_bags(t.inv)) do
            for _, shown in ipairs(t.show) do
                if shown.id == bag.id then
                    table.insert(hidden, bag)
                end
            end
        end
        taking = { inv = t.inv, bags = hidden, place = { guid = t.from.r.parent, id = t.from.place }, emptied = {}, time = 0,
            step = "store", back_again = true }
        return
    end
    next_step(t, "back")
end

local function show_bag(t)
    local ped = N("PLAYER::PLAYER_PED_ID", "->h")
    if fault or not valid(ped) then
        taking = nil
        return
    end
    if t.step == "show" then
        t.object = nil
        if #t.show == 0 then
            describe_carried("done", carried_bags(t.inv))
            taking = nil
            if t.left > 0 then
                say(T.not_all_taken)
            end
            return
        end
        t.count = Q(BAGS_CARRIED, "h->i32", ped)
        local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, false)
        t.request = ok and Q("VISE::_CREATE_OBJECT_TRACKED", "u64,v3,b->u32", BAG_MODEL, x, y, z + 1.2, false) or 0
        log(string.format("take: object asked for: %s, bags on the character: %s", tostring(t.request), tostring(t.count)))
        if t.request == 0 then
            t.request = nil
            show_failed(t, "no object asked for")
            return
        end
        Q("TASK::_REQUEST_CARRIABLE_CONFIG", "u32,h->", BAG_CONFIG, ped)
        t.tries = on_back(ped) and 1 or 0 -- one hangs there already: begin with the second place
        t.last_try = t.tries + 4
        next_step(t, "object")
    elseif t.step == "object" then
        local state, object = Q("VISE::_CREATE_RESULT", "u32->i32,h", t.request)
        if state == 2 and valid(object) then
            t.object = object
            Q("VISE::_CREATE_RELEASE", "u32->", t.request)
            t.request = nil
            Q("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", object, true, true)
            next_step(t, "config")
        elseif state ~= 1 or t.time > 8 then
            show_failed(t, "object state " .. tostring(state))
        end
    elseif t.step == "config" then
        if Q("TASK::_HAS_REQUESTED_CARRIABLE_CONFIG_LOADED", "u32,h->b", BAG_CONFIG, ped) == true then
            t.place = PLACES[t.tries % 2 + 1]
            Q("TASK::TASK_CARRIABLE", "h,u32,h,u32,i32->", t.object, BAG_CONFIG, ped, t.place, 0)
            t.tries += 1
            next_step(t, "carry")
        elseif t.time > 5 then
            show_failed(t, "the way to carry it did not load")
        end
    elseif t.step == "carry" then
        if is_carried(ped, t) then
            local bag = table.remove(t.show, 1)
            Q("INVENTORY::_SET_ITEM_FOR_ENTITY", "i32,h,buf->", t.inv, t.object, bag.r.guid)
            log(string.format("take: carried at %08X after %.2f s, linked with %s, bags on the character: %s, object: %s", t.place, t.time,
                bag.id, tostring(Q(BAGS_CARRIED, "h->i32", ped)), tostring(Q(IS_CARRIED, "h->b", t.object))))
            next_step(t, "linked")
        elseif t.time > 1.5 then
            if t.tries >= t.last_try then
                show_failed(t, string.format("not carried, bags on the character: %s, object: %s",
                    tostring(Q(BAGS_CARRIED, "h->i32", ped)), tostring(Q(IS_CARRIED, "h->b", t.object))))
            else
                next_step(t, "config")
            end
        end
    elseif t.time > (#t.show > 0 and 0.5 or 0.05) then
        next_step(t, "show") -- the next one, if any
    end
end

-- The bags the character carries, as far as they hold loot only
local function own_bags(inv)
    local all, list = inv and carried_bags(inv) or {}, {}
    for _, bag in ipairs(all) do
        if #bag.stacks > 0 and bag.r.kids == #bag.stacks then
            table.insert(list, bag)
        end
    end
    return list, #all
end

local function children(inv, guid)
    local r, list = read_record(inv, guid), {}
    for i = 0, r and math.min(r.kids, 64) - 1 or -1 do
        table.insert(list, read_child(inv, guid, i))
    end
    return list
end

local GET_ITEM_OF = "0x55B7A478431ADA8F" -- (entity, address of the inventory, address of the item's GUID)
local function item_of(thing)
    local inv, guid = buffer.create(16), buffer.create(32)
    local ok = pcall(vise.native.call, GET_ITEM_OF, "h,buf,buf->", thing, inv, guid)
    return ok and guid_text(guid, 0) or nil
end

-- slotid_trunk_slot_0 to _9: each space of a trunk is a slot of its own. How many there are is told by the item of the
-- trunk, vehicle_trunk_storage_2 to _10.
local SPACES = { 0x4161789E, 0x334BDC73, 0x56FC23D3, 0x487186BE, 0x7A26EA28, 0x69D54985, 0x0082F6E2, 0xF2B8DB4E, 0xA4F5BFC9, 0xB566E0AB }

local function free_space(trunk, inside)
    local HOW_MANY = { [0x37055C7C] = 2, [0x53511513] = 4, [0xD9F82267] = 6, [0x151E18AE] = 8, [0xC6986959] = 10 }
    local used, many = {}, trunk and HOW_MANY[trunk.item] or 2
    for _, child in ipairs(inside) do
        used[child.slot] = true
        many = math.max(many, table.find(SPACES, child.slot) or 0) -- a kind of trunk not known here
    end
    for i = 1, many do
        if not used[SPACES[i]] then
            return SPACES[i]
        end
    end
    return nil
end

-- Into the room the bags in the trunk still have. All of it into one bag, the one that has most of the same loot and then
-- the fullest; with `spread` into several, to the same loot first. nil if not all of it fits.
local function into_bags(inv, inside, bag, spread)
    local others, moves, need = {}, {}, Core.fill(bag)
    if not need then
        return nil
    end
    for _, child in ipairs(inside) do
        local other = child.kids > 0 and read_bag(inv, child, true)
        local f = other and Core.fill(other)
        if f then
            local has, same = {}, 0
            for _, loot in ipairs(other.stacks) do
                has[loot.item] = true
            end
            for _, loot in ipairs(bag.stacks) do
                same += has[loot.item] and 1 or 0
            end
            table.insert(others, { bag = other, free = 1 - f, has = has, same = same })
        end
    end
    table.sort(others, function(a, b)
        if a.same ~= b.same then
            return a.same > b.same
        elseif a.free ~= b.free then
            return a.free < b.free
        end
        return a.bag.id < b.bag.id
    end)
    for _, o in ipairs(others) do
        if o.free + 0.000001 >= need then
            for _, loot in ipairs(bag.stacks) do
                table.insert(moves, { loot = loot, from = bag, to = o.bag, n = loot.quantity })
            end
            return moves
        end
    end
    if not spread then
        return nil
    end
    local order = table.clone(bag.stacks)
    table.sort(order, function(a, b)
        local x, y = Core.SIZE[a.item], Core.SIZE[b.item]
        if x ~= y then
            return x > y
        end
        return a.id < b.id
    end)
    for _, loot in ipairs(order) do
        local size, left = Core.SIZE[loot.item], loot.quantity
        for pass = 1, 2 do
            for _, o in ipairs(others) do
                local n = (pass == 2 or o.has[loot.item]) and math.min(left, math.floor(o.free / size + 0.0001)) or 0
                if n > 0 then
                    table.insert(moves, { loot = loot, from = bag, to = o.bag, n = n })
                    o.free -= n * size
                    o.has[loot.item] = true
                    left -= n
                end
            end
        end
        if left > 0 then
            return nil
        end
    end
    return moves
end

-- Puts the bags of the character into the trunk: into a bag there that has the room for it, or into a new
-- one if there is a space, or shared out among several. Then the empty one goes.
local function store(place)
    if taking or plan or fault then
        return
    end
    local inv = current_inventory()
    local bags = own_bags(inv)
    local guid = trunk_guids[place]
    if #bags == 0 or not guid then
        return
    end
    describe_carried("store", bags)
    taking = { inv = inv, bags = bags, place = { guid = guid, id = place }, emptied = {}, time = 0, step = "store" }
    local ped = N("PLAYER::PLAYER_PED_ID", "->h")
    local thing = valid(ped) and on_back(ped)
    if thing then
        taking.thing, taking.thing_id = thing, item_of(thing)
        log("store: on the back: " .. tostring(taking.thing_id))
        table.sort(bags, function(a, b) -- the one that can be reached first
            local x, y = a.id == taking.thing_id, b.id == taking.thing_id
            if x ~= y then
                return x
            end
            return a.id < b.id
        end)
    end
end

-- Takes the object of an emptied bag off the back; true if there was one
local function take_off(t)
    local ped = N("PLAYER::PLAYER_PED_ID", "->h")
    local thing = not fault and valid(ped) and on_back(ped) or nil
    local id = thing and (thing == t.thing and t.thing_id or item_of(thing))
    if not id or not t.emptied[id] then
        log("store: stays on the back: " .. tostring(id))
        return false
    end
    log("store: takes the empty bag off the back: " .. id)
    Q("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", thing, true, true)
    Q("ENTITY::DELETE_ENTITY", "buf->", buffer.fromstring(thing))
    t.emptied[id] = nil
    return true
end

local function nothing_on_back()
    local ped = N("PLAYER::PLAYER_PED_ID", "->h")
    return not fault and valid(ped) and on_back(ped) == nil
end

local function store_step(t)
    if t.step == "store" then
        t.bag = table.remove(t.bags, 1)
        if not t.bag then
            next_step(t, t.full and "not_stored" or "clear")
            return
        end
        if t.back_again then
            next_step(t, "place")
            return
        end
        local trunk, inside = read_record(t.inv, t.place.guid), children(t.inv, t.place.guid)
        if free_space(trunk, inside) or into_bags(t.inv, inside, t.bag, true) then
            next_step(t, "place")
        else
            t.full = true
            log("store: no space in the trunk " .. (trunk and string.format("%08X", trunk.item) or "?"))
            next_step(t, "store") -- the other bag may still fit
        end
    elseif t.step == "place" then
        local trunk, inside = read_record(t.inv, t.place.guid), children(t.inv, t.place.guid)
        t.slot, t.known = free_space(trunk, inside), {}
        t.sending = into_bags(t.inv, inside, t.bag, not t.slot) -- a space is only taken if no bag has the room
        if t.sending then
            log("store: into the bags that are there, transfers: " .. #t.sending)
            next_step(t, "into")
            return
        end
        for _, child in ipairs(inside) do
            t.known[child.id] = true
        end
        if t.slot then
            t.kinds = { t.bag.r.item, 0x8C703474 }
            next_step(t, add_bag(t.inv, t.place, table.remove(t.kinds, 1), t.slot) and "trunk_bag" or "not_stored")
            return
        end
        next_step(t, "not_stored") -- somebody else was quicker
    elseif t.step == "trunk_bag" then
        for _, child in ipairs(children(t.inv, t.place.guid)) do
            if not t.known[child.id] then
                log(string.format("store: new bag %s, item %08X slot %08X after %.2f s", child.id, child.item, child.slot, t.time))
                local to = { r = child, id = child.id, place = t.place.id }
                t.sending = {}
                for _, loot in ipairs(t.bag.stacks) do
                    table.insert(t.sending, { loot = loot, from = t.bag, to = to, n = loot.quantity })
                end
                next_step(t, "into")
                return
            end
        end
        if t.time > 3 then
            if #t.kinds > 0 and add_bag(t.inv, t.place, table.remove(t.kinds, 1), t.slot) then
                t.time = 0
            else
                next_step(t, "not_stored")
            end
        end
    elseif t.step == "into" then
        if t.time > 0.15 or sent_done() then
            t.time = 0
            local move = table.remove(t.sending, 1)
            if not move then
                next_step(t, "emptied")
            elseif not send(t.inv, move) then
                next_step(t, "not_stored")
            end
        end
    elseif t.step == "emptied" then
        if t.time > 0.05 then
            local r = read_record(t.inv, t.bag.r.guid)
            if r and t.time <= 0.6 then -- the game removes the empty bag itself, only then is there no need to wait
                return
            end
            if r and r.kids > 0 and r.id == t.bag.id then
                if t.time > 3 then
                    log("store: the carried bag is not empty")
                    next_step(t, "not_stored")
                end
                return
            end
            log("store: the carried bag " .. (r and "is empty" or "is gone"))
            t.emptied[t.bag.id] = true
            next_step(t, "off")
        end
    elseif t.step == "off" then
        if t.time > 0.3 or nothing_on_back() then
            take_off(t)
            next_step(t, "store")
        end
    elseif t.time > 0.3 or nothing_on_back() then -- "clear" and "not_stored": whatever empty bag is still there
        t.cleared = (t.cleared or 0) + 1
        if t.cleared <= 3 and take_off(t) then
            t.time = 0
            return
        end
        describe_carried("stored", carried_bags(t.inv))
        taking = nil
        say(t.step == "clear" and (t.back_again and T.taken_back or T.stored) or t.back_again and T.bag_hidden or t.full and T.trunk_full or T.not_stored)
    end
end

local function update_take(dt)
    if not taking then
        return
    end
    local t = taking
    t.time += dt
    if fault or current_inventory() ~= t.inv then
        if t.animal then
            watcher.animals.stop("other character")
        end
        taking = nil
        return
    end
    if t.animal then
        watcher.animals.carry()
    elseif t.bags then
        store_step(t)
    elseif t.step == "next" then
        local bags = carried_bags(t.inv)
        local to, room = nil, 0
        for _, bag in ipairs(bags) do
            local f = Core.fill(bag)
            local fits = f and not t.used[bag.id] and not t.whole and math.floor((1 - f) / t.size + 0.0001) or 0
            if fits > room then
                to, room = bag, fits
            end
        end
        if t.whole and t.new[1] then
            t.to, t.sending = t.new[1], {}
            local free = 1
            for _, part in ipairs(t.parts) do -- all of it, unless the game had put more than 100 % into the bag
                local size = Core.SIZE[part.loot.item]
                local some = math.min(part.n, math.floor(free / size + 0.0001))
                if some > 0 then
                    table.insert(t.sending, { loot = part.loot, n = some })
                    free -= some * size
                    t.left -= some
                end
            end
            t.last = true
            next_step(t, "send")
        elseif t.left > 0 and to then
            t.to, t.used[to.id], t.sending = to, true, {}
            room = math.min(room, t.left)
            t.left -= room
            while room > 0 do
                local part = t.parts[1]
                local some = math.min(part.n, room)
                table.insert(t.sending, { loot = part.loot, n = some })
                part.n -= some
                room -= some
                if part.n == 0 then
                    table.remove(t.parts, 1)
                end
            end
            next_step(t, "send")
        elseif t.left > 0 and #bags < 2 then
            t.known, t.slot = {}, CARRY_SLOTS[1]
            for _, bag in ipairs(bags) do
                t.known[bag.id] = true
                if bag.r.slot == CARRY_SLOTS[1] then
                    t.slot = CARRY_SLOTS[2]
                end
            end
            t.kinds = { t.from.r.item, 0x8C703474 } -- the second is the game's plain stash bag
            if add_bag(t.inv, t.holder, table.remove(t.kinds, 1), t.slot) then
                next_step(t, "bag")
            else
                next_step(t, "moved")
            end
        else
            next_step(t, "moved")
        end
    elseif t.step == "bag" then
        for _, bag in ipairs(carried_bags(t.inv)) do
            if not t.known[bag.id] then
                log(string.format("take: new bag %s after %.2f s", bag.id, t.time))
                table.insert(t.new, bag)
                next_step(t, "next")
                return
            end
        end
        if t.time > 3 then
            if #t.kinds > 0 and add_bag(t.inv, t.holder, table.remove(t.kinds, 1), t.slot) then
                t.time = 0
            else
                log("take: no bag came")
                next_step(t, "moved")
            end
        end
    elseif t.step == "send" then
        if t.time > 0.15 or sent_done() then -- one at a time
            t.time = 0
            local part = table.remove(t.sending, 1)
            if not part then
                next_step(t, "settle")
            elseif send(t.inv, { loot = part.loot, from = t.from, to = t.to, n = part.n }) then
                t.sent = true
            else
                t.left += part.n
                t.failed = true
                next_step(t, "moved")
            end
        end
    elseif t.step == "settle" then
        if t.time > 0.6 or (t.time > 0.05 and sent_done()) then
            next_step(t, t.last and "moved" or "next")
        end
    elseif t.step == "moved" then
        if t.time > 0.6 or (t.time > 0.05 and sent_done()) then
            describe_carried("moved", carried_bags(t.inv))
            local ped = N("PLAYER::PLAYER_PED_ID", "->h")
            if not t.sent then
                taking = nil
                say(T.not_taken)
                return
            end
            t.show = t.new
            if #t.new == 0 and valid(ped) and not on_back(ped) then
                t.show = { t.to } -- carried, but nothing to be seen: left from before
            end
            next_step(t, "show")
        end
    elseif t.step == "back" then
        if t.time > 0.15 or sent_done() then
            t.time = 0
            local part = table.remove(t.back, 1)
            if part and not send(t.inv, { loot = part.loot, from = part.bag, to = t.from, n = part.loot.quantity }) then
                t.stuck = true
            elseif not part then
                taking = nil
                say(t.stuck and T.bag_hidden or T.taken_back)
            end
        end
    else
        show_bag(t)
    end
end

-- -> at most, how many of them fit into the carried bags, how many into one new bag, whether a new one is out of the question
local function take_room(loot)
    local inv = current_inventory()
    local size = Core.SIZE[loot.item]
    if not inv or not size or size <= 0 then
        return 0, 0, 0, false
    end
    local bags = carried_bags(inv)
    local carried = 0
    for _, bag in ipairs(bags) do
        local f = Core.fill(bag)
        carried += f and math.max(math.floor((1 - f) / size + 0.0001), 0) or 0
    end
    local one = math.floor(1 / size + 0.0001)
    return carried + math.max(2 - #bags, 0) * one, carried, one, #bags >= 2
end

-- Of one name in the game, but not worth the same: $4000, 2000, 1000, 400 and 200, the large ones also take twice the room
local KINDS = {
    [0x20B875FC] = "Marked Bills (large)", [0x38AA25DF] = "Marked Bills (valuable)", [0x0E75D177] = "Marked Bills (medium)",
    [0x4D394EFD] = "Marked Bills (small)", [0xFAEF2A6A] = "Marked Bills (tiny)", [0xC7E59BAC] = "Jewelry (rare)",
}
local function loot_name(item)
    local name = KINDS[item] or Core.NAMES[item] or T.other
    return T.names and T.names[name] or name
end

-- What loot is worth: the most that any buyer pays, which is also what the game's own list of a bag adds up. Only read,
-- from the game's sorted table of the buyers' prices: entries of an item and its prices, each a list of currency and amount.
local PRICES_AT, PRICES_TABLE, PRICES_COUNT, CASH = 0xABB9AA8, 0x60, 0x68, 0x7C407083
local prices, prices_table, prices_count = {}, nil, nil -- item -> dollars, false if there is none

local function read_price(item)
    if not prices_table then
        local ok, base = pcall(vise.native.call, "VISE::_GAME_IMAGE_BASE", "->u64")
        base = ok and tonumber(base) or reader.base
        local at = base and is_image(base) and read(base + PRICES_AT, 8)
        local head = at and read(u64(at, 0) + PRICES_TABLE, 16)
        if not head then
            return nil
        end
        prices_table, prices_count = u64(head, 0), buffer.readu16(head, PRICES_COUNT - PRICES_TABLE)
    end
    local low, high = 0, prices_count - 1
    while low <= high do
        local middle = (low + high) // 2
        local entry = read(prices_table + middle * 0x28, 0x28)
        if not entry then
            return nil
        end
        local key = buffer.readu32(entry, 0)
        if key == item then
            local most = 0
            local n = math.min(buffer.readu16(entry, 0x20), 32)
            local list = n > 0 and read(u64(entry, 0x18), n * 0x30)
            for i = 0, list and n - 1 or -1 do
                local cost = buffer.readu16(list, i * 0x30 + 0x18) > 0 and read(u64(list, i * 0x30 + 0x10), 8)
                if cost and buffer.readu32(cost, 0) == CASH then
                    most = math.max(most, buffer.readu32(cost, 4))
                end
            end
            return most > 0 and most < 1000000 and most or nil
        elseif key < item then
            low = middle + 1
        else
            high = middle - 1
        end
    end
    return nil
end

-- One a tick: some twenty small reads
local function update_prices()
    if not manages() or not snapshot or not vise.memory or not vise.memory.read then
        return
    end
    for _, bag in ipairs(snapshot) do
        for _, s in ipairs(bag.stacks) do
            if prices[s.item] == nil then
                local ok, price = pcall(read_price, s.item)
                prices[s.item] = ok and price or false
                log(string.format("worth of %s: %s", Core.name(s.item), tostring(ok and price or price or "unknown")))
                return
            end
        end
    end
end

-- "$4.340"
local function money(amount)
    local text = string.format("%.0f", amount)
    local out = string.gsub(string.reverse(string.gsub(string.reverse(text), "(%d%d%d)", "%1" .. T.thousands)), "^%" .. T.thousands, "")
    return "$" .. out
end

-- The most valuable first, as in the game's own list; what is worth the same stays as it was
local function by_worth(list)
    for i, x in ipairs(list) do
        x.at = i
    end
    table.sort(list, function(a, b)
        if a.worth ~= b.worth then
            return a.worth > b.worth
        end
        return a.at < b.at
    end)
end

-- On the screen: several records of the same loot are one row. In order again after every change.
local function rows_in(place)
    local bags = {}
    for _, bag in ipairs(bags_in(place)) do
        local rows, by = {}, {}
        for _, s in ipairs(bag.stacks) do
            local id = s.item
            local row = by[id]
            if not row then
                row = { id = id, item = s.item, quantity = 0, parts = {} }
                by[id] = row
                table.insert(rows, row)
            end
            row.quantity += s.quantity
            table.insert(row.parts, s)
        end
        local sum = 0
        for _, row in ipairs(rows) do
            row.worth = (prices[row.item] or 0) * row.quantity
            sum += row.worth
        end
        by_worth(rows)
        table.insert(bags, setmetatable({ stacks = rows, worth = sum }, { __index = bag }))
    end
    by_worth(bags)
    return bags
end

-- The HUD and the game's own prompts would show through the screen. Only what was hidden here is shown again.
-- While a reason to disable the controls is set, the game listens to looking around and its menu buttons only (its own
-- scripts do this too), so "Open" on the trunk is not offered. The kit's list of blocked controls lacks the HUD's.
local HUD_CONTROLS = { 0xCF8A4ECA, 0x0F39B3D4, 0x5FEF1B6D, 0xCF0B11DE, 0x51AA7A35 } -- reveal HUD, radar: select, simple, expanded, regular
local CONTROLS_OFF, CONTROLS_ON = "0x72B00F2F7F2ACB0B", "0xB715BE854CEFEE53"
local hud_hidden, controls_off = false, false
local tried = {}

local function quiet(name, sig, ...)
    local ok, why = pcall(vise.native.call, name, sig, ...)
    if not ok and not tried[name] then
        tried[name] = true
        log("HUD: " .. name .. " failed: " .. string.sub(tostring(why), 1, 150))
    end
    return ok
end

local function show_hud(on)
    quiet("0xE51744387071BD00", "b->", on) -- HUD::_SET_HUD_ENABLED
    quiet("MAP::_SET_SHOW_MINIMAP_OVERRIDE", "b->", on)
end

local function disable_controls(off)
    if off ~= controls_off then
        controls_off = off -- the game counts: exactly one back for each
        quiet(off and CONTROLS_OFF or CONTROLS_ON, "u32->", vise.joaat("smart_trunk"))
        log("controls " .. (off and "for menus only" or "back"))
    end
end

-- Every tick
local function hide_hud(hidden)
    if hidden or kit_left > 0 then -- a moment longer: the button may still be held
        for _, control in ipairs(HUD_CONTROLS) do
            quiet("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, control, false)
        end
    end
    if hidden then
        show_hud(false)
    end
    if hidden ~= hud_hidden then
        hud_hidden = hidden
        if not hidden then
            show_hud(true)
        end
        disable_controls(hidden)
        log("HUD " .. (hidden and "hidden" or "shown again"))
    end
end

-- The work goes on behind the screen, then the bags are read again
local function wait_for_it()
    moving = { time = 1, parts = {}, wait = true }
end

-- What opened the screen tells which buttons it names first; after that the kit knows.
local function tell_device()
    local function any(read, names)
        for _, name in ipairs(names) do
            local ok, down = pcall(read, name)
            if ok and down == true then
                return true
            end
        end
        return false
    end
    if any(vise.input.is_down, { "SPACE", "RETURN", "E", "F" }) then -- first: keys can be passed on as buttons of a pad
        Kit.input.set_device("keyboard")
    elseif any(vise.input.pad_is_down, { "A", "X" }) then
        Kit.input.set_device("pad")
    end
end

-- Which animal is in the hands at the trunk, asked with every look at where the player stands
function watcher.animals.look()
    local a = watcher.animals
    if hands_taken() and a.held then
        local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", a.held)
        local ok2, clean = pcall(vise.native.call, "PED::_GET_PED_DAMAGE_CLEANLINESS", "h->i32", a.held)
        a.seen = ok and ok2 and type(clean) == "number" and { what = tostring(model) .. "|" .. clean, time = a.time } or nil
        local ok3, human = pcall(vise.native.call, "PED::IS_PED_HUMAN", "h->b", a.held)
        if ok3 and human == true and not table.find(a.persons, a.held) then
            table.insert(a.persons, a.held)
            log("a person is carried")
        end
    end
end

-- A person carried here who now lies in the car: only the game's own X gets them out again. They are not in the list of
-- what lies in the car, so it goes by who was in the hands and is still at the car.
function watcher.animals.person()
    local a = watcher.animals
    for i = #a.persons, 1, -1 do
        local who = a.persons[i]
        if not valid(who) then
            table.remove(a.persons, i)
        elseif who ~= a.held then
            local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", who, false)
            local ok2, cx, cy, cz = pcall(vise.native.call, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", car, 0, 0, 0)
            if ok and ok2 and z and cz and (x - cx) ^ 2 + (y - cy) ^ 2 + (z - cz) ^ 2 < 16 then
                return true
            end
        end
    end
    return false
end

-- The animals in the trunk for the screen: each body once, together with its item if it has one
function watcher.animals.list(place)
    local a, all, taken = watcher.animals, {}, {}
    for _, other in ipairs(watcher.others or {}) do
        if other.place == place then
            other.body = nil
            table.insert(all, other)
        end
    end
    for _, body in ipairs(place == trunk_of_car() and a.bodies or {}) do
        if body.animal == nil and valid(body.handle) then
            body.animal = P("ENTITY::IS_ENTITY_A_PED", "h->b", body.handle) == true
            local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", body.handle)
            local ok2, clean = pcall(vise.native.call, "PED::_GET_PED_DAMAGE_CLEANLINESS", "h->i32", body.handle)
            body.what = ok and ok2 and tostring(model) .. "|" .. tostring(clean) or nil
            log(string.format("animal in the car: %s, item %s", tostring(body.what), tostring(body.id)))
        end
        if body.animal and valid(body.handle) then
            local mine
            for _, other in ipairs(all) do
                if other.id == body.id then
                    mine = other
                end
            end
            for _, other in ipairs(mine and {} or all) do -- not linked, but the same animal
                if not mine and not other.body and not other.loose and a.known[string.format("%08X", other.item)] == body.what then
                    mine = other
                end
            end
            if mine then
                a.remember(string.format("%08X", mine.item), body.what)
                mine.body, mine.body_what = body.handle, body.what
            else
                local item = 0 -- stored since the game was loaded: no item, but maybe its name is known
                for key, what in pairs(a.known) do
                    if what == body.what then
                        item = tonumber(key, 16) or 0
                    end
                end
                table.insert(all, { id = "body " .. body.handle, place = place, item = item, other = true, loose = true, stacks = {}, worth = 0, body = body.handle, body_what = body.what, guid = body.guid })
            end
        end
    end
    return all
end

function watcher.animals.remember(key, what)
    local a = watcher.animals
    if what and a.known[key] ~= what then
        a.known[key] = what
        log("animal " .. key .. " is " .. what)
        pcall(vise.storage.set, "animals", a.known)
    end
end

-- After a look into the trunks: one item more after an animal was in the hands, or one less with one in them now, is that animal
function watcher.animals.learn(done)
    local a, changed, count = watcher.animals, nil, 0
    for place in pairs(done.guids) do
        local now = {}
        for _, other in ipairs(done.others) do
            if other.place == place then
                now[other.id] = other.item
            end
        end
        local before = a.before[place]
        for id, item in pairs(before and now or {}) do
            if not before[id] then
                changed, count = { item = item, within = 12 }, count + 1
            end
        end
        for id, item in pairs(before or {}) do
            if not now[id] then
                changed, count = { item = item, within = 0.5 }, count + 1
            end
        end
        a.before[place] = now
    end
    if count == 1 and a.seen and not taking and a.time - a.seen.time <= changed.within then
        a.remember(string.format("%08X", changed.item), a.seen.what)
    end
end

-- The game's own command for taking an item away, asked like the one for adding: nil if this is another version of the game
function watcher.animals.request(guid)
    local ok, base = pcall(vise.native.call, "VISE::_GAME_IMAGE_BASE", "->u64")
    base = ok and tonumber(base) or reader.base
    local at = base and base + 0x3EA4A85 -- in the command's code: the number that the type of a request must have at +0x10
    local b = at and read(at, 8)
    if not b or buffer.readu32(b, 0) ~= 0xFBC36CF7 or buffer.readu32(b, 4) ~= 0x5C1D1191 then
        return nil
    end
    local r = buffer.create(0x40)
    buffer.writeu32(r, 0, (at - 0x10) % 4294967296)
    buffer.writeu32(r, 4, (at - 0x10) // 4294967296)
    buffer.writeu32(r, 0x08, 0x9E01FDAB) -- the reason: the game's own transfer
    buffer.copy(r, 0x18, guid, 0, 16)
    buffer.writeu32(r, 0x28, 1)
    return r
end

-- Hands over an animal: the very one that lies in the car, never a copy. False: not possible, nothing done.
function watcher.animals.give(bag)
    local inv, ped = current_inventory(), Q("PLAYER::PLAYER_PED_ID", "->h")
    if not inv or not valid(ped) or not valid(bag.body) or hands_taken() then
        log("animal: not found in the car")
        return false
    end
    local way
    for i = 0, 2 do -- the ways to carry this animal
        local one = Q("0x1B73B694CB0FF758", "h,i32->u32", bag.body, i)
        way = way or (type(one) == "number" and one ~= 0 and one or nil)
    end
    if not way then
        log("animal: no way to carry it")
        return false
    end
    Q("TASK::_REQUEST_CARRIABLE_CONFIG", "u32,h->", way, ped)
    taking = { animal = bag, object = bag.body, inv = inv, guid = bag.r and bag.r.guid or bag.guid, way = way, step = "way", time = 0 }
    return true
end

function watcher.animals.in_car(handle)
    for _, body in ipairs(watcher.animals.bodies) do
        if body.handle == handle then
            return true
        end
    end
    return false
end

-- Nothing is ever deleted here: the animal is the player's
function watcher.animals.stop(why)
    local t = taking
    taking = nil
    log("animal: not handed over: " .. why)
    if watcher.animals.in_car(t.object) then
        say(T.not_given)
    elseif valid(t.object) and t.step ~= "way" then -- out of the car, but not in the hands: it must not stay hidden
        Q("ENTITY::SET_ENTITY_VISIBLE", "h,b->", t.object, true)
    end
end

function watcher.animals.carry()
    local t, stop = taking, watcher.animals.stop
    local ped = Q("PLAYER::PLAYER_PED_ID", "->h")
    if not valid(ped) or not valid(t.object) then
        stop("the character or the animal is gone")
    elseif t.step == "way" then
        if Q("TASK::_HAS_REQUESTED_CARRIABLE_CONFIG_LOADED", "u32,h->b", t.way, ped) == true then
            next_step(t, "hands")
            t.asked, t.next = 0, 0
        elseif t.time > 4 then
            stop("way to carry it not loaded")
        end
    elseif t.step == "hands" then
        if hands_taken() and watcher.animals.held == t.object then
            local shown = Q("ENTITY::IS_ENTITY_VISIBLE", "h->b", t.object)
            log(string.format("animal: in the hands after %.2f s, asked %d times", t.time, t.asked))
            if shown == false then
                Q("ENTITY::SET_ENTITY_VISIBLE", "h,b->", t.object, true)
            end
            next_step(t, "out")
        elseif t.time > 2.5 then
            stop("it does not come into the hands")
        else
            -- Asked for in the car it only comes out and would fall down. Asked for again, now lying free, it comes into the hands.
            -- Hidden until then, as it was in the car.
            if t.time >= t.next and t.asked < 5 then
                t.asked, t.next = t.asked + 1, t.time + 0.25
                log(string.format("animal: asked for, state %s, in the car's list: %s",
                    tostring(Q("ENTITY::GET_CARRIABLE_ENTITY_STATE", "h->u32", t.object)), tostring(watcher.animals.in_car(t.object))))
                Q("TASK::TASK_CARRIABLE", "h,u32,h,u32,i32->", t.object, 0, ped, 0, 0) -- 0: the game chooses hand, hands or shoulders
            end
            Q("ENTITY::SET_ENTITY_VISIBLE", "h,b->", t.object, false)
        end
    else -- out of the car's list by itself, but its item stays and would be counted as a second animal
        local listed = watcher.animals.in_car(t.object)
        local item = t.guid and read_record(t.inv, t.guid) ~= nil
        if item and not listed and not t.spent and hands_taken() and watcher.animals.held == t.object then -- only ever with the animal in the hands
            t.spent = true
            local request = watcher.animals.request(t.guid)
            local ok, result = false, "other version of the game"
            if request then
                ok, result = pcall(vise.native.call, "INVENTORY::_INVENTORY_USE_STACKABLE_ITEM", "i32,buf->i32", t.inv, request)
            end
            log(string.format("animal: its item asked away: %s %s", tostring(ok), string.sub(tostring(result), 1, 150)))
        elseif (not listed and not item and t.time > 0.5) or t.time > 3 then
            log(string.format("animal: handed over after %.2f s, still in the car's list: %s, item still there: %s", t.time, tostring(listed), tostring(item)))
            taking, watch_timer = nil, WATCH_EVERY
        end
    end
end

local function show_screen(place)
    tell_device()
    Kit.input.bind("back", { "ESCAPE", "BACK" }, nil, "Esc")
    if not screen then
        screen = Screen.new(Kit, T, {
            fill = Core.fill,
            key = function(name)
                local ok, down = pcall(vise.input.is_down, name)
                return ok and down == true
            end,
            size = function(item) return Core.SIZE[item] end,
            name = loot_name,
            price = function(item) return prices[item] or nil end,
            money = money,
            kind = Core.kind,
            log = log,
            picture_of = function(item) return Core.Pictures.loot(item, Core.kind(item)) end,
            picture_of_bag = Core.Pictures.BAG,
            sign_of = Core.Pictures.SIGN,
            picture_of_animal = function(bag)
                local what = bag.body_what or watcher.animals.known[string.format("%08X", bag.item)]
                return what and Core.Pictures.animal(string.match(what, "^[^|]+")) or nil
            end,
            picture = function(key) -- the game loads it, a moment later it is there
                local ok, there = pcall(vise.gameui.texture_set, key)
                return ok and there == true
            end,
            release = function(key) pcall(vise.gameui.texture_set_release, key) end,
            bags = function() -- and behind them what is no bag, in the spaces of the trunk
                local all = rows_in(screen.place)
                for _, other in ipairs(watcher.animals.list(screen.place)) do
                    if other.loose or table.find(SPACES, other.r.slot) then
                        if prices[other.item] == nil then
                            local ok, price = pcall(read_price, other.item)
                            prices[other.item] = ok and price or false
                        end
                        table.insert(all, other)
                    end
                end
                return all
            end,
            label = function(item) -- the game's own words, in the language of the player
                local out = buffer.create(256)
                local ok, n = pcall(vise.native.call, "VISE::_GET_TEXT_LABEL", "u32,buf,i32->i32", item, out, 256)
                return ok and type(n) == "number" and n > 0 and n < 256 and buffer.readstring(out, 0, n) or nil
            end,
            take_other = function(bag)
                if watcher.animals.give(bag) then
                    return
                end
                -- Its body was not found: the game hands it over, from its own list
                log("the game's list for what is no bag")
                reader.game_list = true
                say(T.game_list)
            end,
            can_tidy = function() return untidy(screen.place) end,
            tidy = function()
                tidy(screen.place, true)
                wait_for_it()
            end,
            carried = function()
                local own, all = own_bags(current_inventory())
                return #own, all
            end,
            whole = function(bag) return Core.fill(bag) ~= nil and bag.r.kids == #getmetatable(bag).__index.stacks end,
            take_bag = function(bag)
                take_bag(bag)
                wait_for_it()
            end,
            store = function()
                store(screen.place)
                wait_for_it()
            end,
            has_space = function()
                local inv, guid = current_inventory(), trunk_guids[screen.place]
                local trunk = inv and guid and read_record(inv, guid)
                if not trunk then
                    return false
                end
                local inside = children(inv, trunk.guid)
                if free_space(trunk, inside) then
                    return true
                end
                for _, bag in ipairs((own_bags(inv))) do
                    if into_bags(inv, inside, bag, true) then
                        return true
                    end
                end
                return false
            end,
            full = function() return T.trunk_full end,
            take_room = take_room,
            take = function(loot, from, n)
                take(loot, from, n)
                wait_for_it()
            end,
            move = function(loot, from, to, n)
                local inv = current_inventory()
                moving = { time = 0, inv = inv, from = from, to = to, parts = split(loot, n) }
            end,
        })
    end
    screen.place = place
    screen.seen = snapshot
    moving = nil
    screen:open()
end

local buttons_arrive = false -- seen to, at least once
local function update_screen(dt)
    update_prices()
    if list_off or not (screen or manages()) then
        hide_hud(false)
        return
    end
    local open = screen ~= nil and screen.is_open
    buttons_arrive = buttons_arrive or (open and screen.used == true)
    if open and (fault or not at_trunk or not manages()) then
        close_list()
    elseif open and not buttons_arrive and screen.waited > 30 then
        -- never leave the player stuck. Closed, not just the controls given back: the game would react behind the screen
        log("no button ever arrived: the screen is closed")
        close_list()
    elseif open and moving and moving.wait then -- tidying, taking or storing goes on
        moving.wait = plan ~= nil or taking ~= nil or (job ~= nil and job.mode ~= "watch")
    elseif open and moving then
        moving.time += dt
        if #moving.parts > 0 then -- one at a time
            if not moving.sent or sent_done() then
                local part = table.remove(moving.parts, 1)
                moving.time = 0
                moving.sent = moving.inv and send(moving.inv, { loot = part.loot, from = moving.from, to = moving.to, n = part.n })
                if not moving.sent then
                    moving.parts = {}
                    say(T.stopped)
                end
            elseif moving.time >= SCREEN_WAIT_LIMIT then
                moving.parts = {}
                say(T.stopped)
            end
        elseif not moving.read and (not moving.sent or moving.time >= SCREEN_WAIT_LIMIT or (moving.time > 0.05 and sent_done())) then
            job = nil
            moving.read, moving.old, moving.time = true, snapshot, 0
            start("watch")
        elseif moving.read and (snapshot ~= moving.old or moving.time > SCREEN_WAIT_LIMIT) then
            if sent and sent.inv == last_inv then
                sent.timed_out = true
            end
            moving, screen.busy, screen.seen = nil, false, snapshot
            screen:refresh()
        end
    elseif open and screen.seen ~= snapshot then
        screen.seen = snapshot
        screen:refresh()
    end
    hide_hud(screen ~= nil and screen.is_open == true)
    kit_left = open and 2 or math.max(kit_left - dt, 0)
    if screen and screen.held and not open and kit_left == 0 then
        screen:release()
    end
    if open or kit_left > 0 or (at_trunk and manages()) then
        local ok, why = pcall(Kit.tick, dt)
        if not ok then
            log("screen: " .. string.sub(tostring(why), 1, 200))
            list_off = true
            close_list()
            hide_hud(false)
            say(T.list_failed)
        end
    end
end

-- With the bags in our screen, X opens it in place of the game's own list. The game does not get the X then, the button
-- itself is read from the pad. Only at a trunk whose bags can be shown: anywhere else X is the game's.
local LIST_CONTROL = 0xE3BF959B -- INPUT_CONTEXT_X
local x_was, x_ours = true, false
local function update_x()
    local ok, down = pcall(vise.input.pad_is_down, "X")
    down = ok and down == true
    local pressed = down and not x_was
    x_was = down
    if (x_place or watcher.early) and not pressed then -- the same control on the keyboard
        local read, just = pcall(vise.native.call, "PAD::IS_CONTROL_JUST_PRESSED", "i32,u32->b", 0, LIST_CONTROL)
        pressed = read and just == true and not down
    end
    local ours = not prompt_off and not fault and at_trunk
        and not taking and not (screen and screen.is_open) and (can_browse(x_place) or watcher.early) and not reader.game_list
    -- The game's own loadout is there while LB is held, in slow motion (0.1), and its X puts the long guns away. The slow
    -- motion tells it on the keyboard as well.
    if ours then
        local ok, held = pcall(vise.input.pad_is_down, "LB")
        local read, scale = pcall(vise.native.call, "MISC::_GET_SCRIPT_TIME_SCALE", "->f32")
        ours = not (ok and held == true) and not (read and type(scale) == "number" and scale < 0.5)
    end
    if ours ~= x_ours then
        x_ours = ours
        log("X at the trunk: " .. (ours and "ours" or "the game's"))
    end
    -- "Disabled" is not enough, the game's list reads it all the same. Exclusive to scripts it does not; asked for every tick.
    if ours or (screen and screen.is_open) or kit_left > 0 then
        quiet("PAD::SET_INPUT_EXCLUSIVE", "i32,u32->", 0, LIST_CONTROL)
    end
    if ours and watcher.early then
        watcher.pressed_early = (pressed or watcher.pressed_early) and watcher.animals.time or nil
        return
    end
    if watcher.pressed_early and (ours or not at_trunk or watcher.animals.time - watcher.pressed_early > 1) then
        pressed = pressed or ours
        watcher.pressed_early = nil
    end
    if ours and pressed then
        log("X opens the screen")
        local place = x_place
        hide_prompt()
        show_screen(place)
    end
end

-- Esc leaves the screen, so it must not open the pause menu: neither meanwhile nor with the press that closed the screen.
local PAUSE_CONTROLS = { 0xD82E0BD2, 0x4A903C11 } -- INPUT_FRONTEND_PAUSE, INPUT_FRONTEND_PAUSE_ALTERNATE
local pause_left = 0
local function keep_pause(dt)
    if screen and screen.is_open then
        pause_left = 0.3
    elseif pause_left > 0 then
        local ok, down = pcall(vise.input.is_down, "ESCAPE")
        if not (ok and down == true) then -- let go
            pause_left -= dt
        end
    end
    if pause_left > 0 then
        for _, control in ipairs(PAUSE_CONTROLS) do
            quiet("PAD::SET_INPUT_EXCLUSIVE", "i32,u32->", 0, control)
            quiet("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, control, true)
            quiet("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 2, control, true)
        end
    end
end

-- The camera stands still behind the screen. The stick is kept from the game as a control; the mouse is not one, it turns
-- the camera itself. So the camera is put back every tick, and what it had turned moves the pointer of the screen.
local LOOK_CONTROLS = { 0xA987235F, 0xD2047988 } -- INPUT_LOOK_LR, INPUT_LOOK_UD
local POINTER_SPEED = 700 -- pixels of 1920 for one radian
local TURN = 2 * math.pi
local camera, camera_off = nil, false

-- What is seen meanwhile is a camera of our own that does not move: the game's would show the turn for a frame before it
-- is put back, and tremble.
local STILL_CAMERA, ORDER = vise.joaat("DEFAULT_SCRIPTED_CAMERA"), 2
local RENDER = "CAMERA::RENDER_SCRIPT_CAMS"
local still = nil
local function still_camera(on)
    if on and not still then
        still = false -- one try each time the screen is opened
        local ok, x, y, z = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_COORD", "->v3")
        local fine, rx, ry, rz = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", ORDER) -- radians
        local read, fov = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_FOV", "->f32")
        if not (ok and fine and read and type(fov) == "number" and fov >= 10 and fov <= 130) then
            log("camera: no still one, the game's cannot be read")
            return
        end
        local made, cam = pcall(vise.native.call, "CAMERA::CREATE_CAMERA_WITH_PARAMS", "u32,v3,v3,f32,b,i32->i32", STILL_CAMERA,
            x, y, z, rx, ry, rz, fov, true, ORDER)
        if not made or type(cam) ~= "number" or cam == 0 then
            log("camera: no still one: " .. string.sub(tostring(cam), 1, 120))
            return
        end
        still = cam
        quiet("CAMERA::SET_CAM_ACTIVE", "i32,b->", cam, true)
        quiet(RENDER, "b,b,i32,b,b,i32->", true, false, 0, true, false, 0)
        log("camera: still")
    elseif not on then
        if still then
            quiet(RENDER, "b,b,i32,b,b,i32->", false, false, 0, true, false, 0)
            quiet("CAMERA::SET_CAM_ACTIVE", "i32,b->", still, false)
            quiet("CAMERA::DESTROY_CAM", "i32,b->", still, false)
            log("camera: the game's again")
        end
        still = nil
    end
end

local function keep_camera()
    if not (screen and screen.is_open) then
        camera = nil
        still_camera(false)
        return
    end
    if still == nil then
        still_camera(true)
    end
    for _, control in ipairs(LOOK_CONTROLS) do
        quiet("PAD::SET_INPUT_EXCLUSIVE", "i32,u32->", 0, control)
        quiet("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, control, false)
    end
    if camera_off then
        return
    end
    local ok, heading = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_RELATIVE_HEADING", "->f32")
    local fine, pitch = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_RELATIVE_PITCH", "->f32")
    if not (ok and fine) or type(heading) ~= "number" or type(pitch) ~= "number" or heading ~= heading or pitch ~= pitch then
        camera_off = true
        log("camera: cannot be read, no pointer: " .. string.sub(tostring(heading) .. " " .. tostring(pitch), 1, 150))
        return
    end
    if not camera then
        camera = { heading = heading, pitch = pitch }
        return
    end
    local turned, raised = (heading - camera.heading + math.pi) % TURN - math.pi, pitch - camera.pitch
    if math.abs(turned) < 0.0002 and math.abs(raised) < 0.0002 then
        return
    end
    if not quiet("CAMERA::_CAM_SET_GAMEPLAY_RELATIVE_HEADING_AND_PITCH", "f32,f32,f32->", camera.heading, camera.pitch, 1) then
        camera_off = true
        return
    end
    screen:mouse(-turned * POINTER_SPEED, -raised * POINTER_SPEED)
end

local function update_prompt(dt)
    if prompt_off or fault or not vise.gameui or not vise.gameui.prompt then
        return
    end
    if prompt_id then
        local pressed, problem = vise.gameui.prompt_pressed(prompt_id)
        if problem then -- the game drops prompts, for example after loading
            hide_prompt()
        elseif pressed == true and prompt_bright then
            local place = prompt_place
            if can_browse(place) then
                hide_prompt()
                show_screen(place)
            else
                darken()
                tidy(place)
            end
            return
        end
    end
    prompt_timer += dt
    -- Walking up with the X already pressed: the game must not be faster with its own list
    if prompt_timer < (manages() and not at_trunk and 0.05 or TRUNK_CHECK_EVERY) then
        return
    end
    local passed = prompt_timer
    prompt_timer = 0
    local ped = P("PLAYER::PLAYER_PED_ID", "->h")
    if not valid(ped) then
        hide_prompt()
        return
    end
    last_car = P("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
    local ahead, id = car_ahead(ped)
    local was = at_trunk
    if ahead and (ahead ~= car or id ~= car_id) then
        car, car_id = ahead, id
        was = false
        behind_for = 0
        hide_prompt()
    end
    at_trunk = ahead ~= nil
    watcher.early = false
    if at_trunk and not was then
        visit += 1
        if not (cars and #cars == 0) then
            watch_timer = WATCH_EVERY -- look at once, a car may just have come out of the garage
        end
    end
    behind_for = at_trunk and behind_for + passed or 0
    if at_trunk and not taking then
        watcher.animals.look()
    end
    if prompt_off or not at_trunk or (behind_for < BEHIND_FOR and not manages()) then
        if not at_trunk then
            reader.game_list = nil
            reason("not behind the car")
        end
        hide_prompt()
        return
    end
    if (screen and screen.is_open) or taking then
        reason(taking and "loot is being taken" or "the screen is open")
        hide_prompt()
        return
    end
    if auto then
        reason("the automatic is on")
        hide_prompt()
        x_place = nil
        return
    end
    if plan or (job and job.mode ~= "watch") then -- at work
        x_place = nil
        darken()
        return
    end
    if not snapshot then
        reason("bags not read yet")
        -- Right after loading: the X already is ours, and opens the screen as soon as the bags are known. Not for ever.
        watcher.early = manages() and behind_for < 8 and has_doors() and not hands_taken() and not watcher.animals.person()
            and (P("VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", car, 5) or 0) >= LID_OPEN
        hide_prompt()
        return
    elseif not has_doors() then
        reason("no doors, no trunk")
        hide_prompt()
        return
    end
    local place = trunk_of_car()
    if not place and (cards ~= false or car ~= last_car or not all_tidy()) then -- never claim what is not certain
        reason("hidden, trunk of this car not known, model " .. model_of_car() .. (car == last_car and ", one is untidy" or ""))
        hide_prompt()
        return
    end
    local others = can_browse(place) and hands_taken()
    local person = can_browse(place) and not others and watcher.animals.person()
    others = others or person
    if others then
        reader.game_list = nil
    end
    local browse = can_browse(place) and not others
    if browse then
        local open = (P("VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", car, 5) or 0) >= LID_OPEN
        if open or not options.closed then
            reason(open and "trunk open, X shows the bags" or "trunk closed")
            hide_prompt()
            x_place = open and place or nil
            return
        elseif behind_for < BEHIND_FOR then -- only the prompt waits
            hide_prompt()
            return
        end
    elseif manages() then
        reason(person and "a person is in the car, X is the game's" or others and "something else is carried, X is the game's" or "trunk of this car not known, no screen")
        hide_prompt()
        x_place = nil
        return
    end
    local can_tidy = place ~= nil and untidy(place)
    local bright = browse or can_tidy
    if can_tidy then
        gesture_load()
    end
    if bright then
        -- always shown
    elseif not options.nothing then
        reason("nothing to tidy, not shown")
        hide_prompt()
        return
    end
    local text = browse and T.browse_prompt or bright and T.prompt or T.prompt_nothing
    if prompt_id and prompt_place == place and prompt_text == text then
        set_bright(bright)
        return
    end
    hide_prompt()
    local ok, id = pcall(vise.gameui.prompt, text) -- for A; the text cannot be changed later
    if ok and type(id) == "number" then
        prompt_id, prompt_place, prompt_text = id, place, text
        prompt_tries = 0
        local text_shown = bright and "shown bright" or "shown dark, nothing to tidy"
        local why = text_shown .. (place and ", trunk " .. place or ", in any trunk this can be")
        if why ~= last_reason and place then
            describe(place)
        end
        reason(why)
        set_bright(bright)
    else
        reason("the game made none")
        prompt_tries += 1
        if prompt_tries >= 50 then
            prompt_off = true
            log("prompt disabled, the game does not show it")
        end
    end
end

-- ---------------------------------------------------------------------------------------------------------------------
-- Menu and main loop
-- ---------------------------------------------------------------------------------------------------------------------

-- The menu only shows what matters now
local rows = nil
local function show_rows()
    if not page then
        return
    end
    rows = rows or page._items
    local hidden = { browse = auto, closed = not manages(), nothing = auto or manages(), movement = auto or manages() }
    local shown = {}
    for _, row in ipairs(rows) do
        if not hidden[row.id] then
            table.insert(shown, row)
        end
    end
    if #shown ~= #page._items or page._items == rows then
        page._items = shown
        bridge._dirty = true
    end
end

local function set_auto(on)
    auto = on
    watcher:reset()
    tidy_trunks = on -- also what was put in while it was off
    pcall(vise.storage.set, "auto", on)
    log("automatic " .. (on and "on" or "off"))
    show_rows()
end

-- True once on the second tap
local function pad_toggled(dt)
    local down = vise.input.pad_is_down
    if not down then -- a VISE without gamepad functions
        return false
    end
    pad_tap_left = math.max(pad_tap_left - dt, 0)
    local is_down = down(PAD_TAP_BUTTON)
    local tapped = is_down and not pad_was_down
    pad_was_down = is_down
    if not down(PAD_HOLD_BUTTON) then
        pad_tap_left = 0
        return false
    end
    if not tapped then
        return false
    end
    if pad_tap_left > 0 then
        pad_tap_left = 0
        return true
    end
    pad_tap_left = PAD_TAP_TIME
    return false
end

local function build_menu()
    local ok, hash = pcall(vise.native.call, "LOCALIZATION::GET_CURRENT_LANGUAGE", "->u32")
    if ok then
        for _, name in ipairs({ "pt", "pt-br" }) do
            if vise.joaat(name) == hash then
                T = TEXTS["pt"]
            end
        end
    end
    local read, saved = pcall(vise.storage.get, "auto")
    if read and type(saved) == "boolean" then
        auto = saved
    end
    local known, saved_cars = pcall(vise.storage.get, "cars")
    if known and type(saved_cars) == "table" then
        learned = saved_cars
    end
    local met, animals = pcall(vise.storage.get, "animals")
    for item, what in pairs(met and type(animals) == "table" and animals or {}) do
        watcher.animals.known[item] = what
    end
    page = bridge:add_menu("smart_trunk", "Smart Trunk", T.desc)
    page:add_toggle("auto", T.auto, T.auto_desc, auto, set_auto)
    page._items_by_id.auto_2 = page._items_by_id.auto -- see show_auto
    for _, name in ipairs({ "browse", "closed", "nothing", "movement", "mix", "shortcut" }) do
        local found, value = pcall(vise.storage.get, name)
        if found and type(value) == "boolean" then
            options[name] = value
        end
        page:add_toggle(name, T[name], T[name .. "_desc"], options[name], function(on)
            options[name] = on
            pcall(vise.storage.set, name, on)
            log("option " .. name .. " " .. (on and "on" or "off"))
            if name == "mix" then
                tidy_trunks = auto -- what is in one bag now may not be any more, or the other way round
            end
            show_rows()
        end)
    end
    show_rows()
    bridge:sync(true)
end

vise.on_tick(function(dt)
    watcher.animals.time += dt
    if message_left > 0 then
        message_left -= dt
    end
    if not vise.native.available() then
        return
    end
    if not page then
        build_menu()
    end
    poll_timer += dt
    if poll_timer >= MENU_POLL_S then
        poll_timer = 0
        bridge:poll()
    end
    if options.shortcut and pad_toggled(dt) then
        if fault then
            say(T.fault)
        else
            set_auto(not auto)
            show_auto()
            say(auto and T.auto_on or T.auto_off)
        end
    end
    if bridge:is_dirty() then
        bridge:sync(false)
    end
    for _ = 1, math.min(#listing, LINES_PER_TICK) do
        log(table.remove(listing, 1))
    end
    read_cards(dt)
    local could = list_off
    if watcher.animals.follow(dt, at_trunk and manages() and car or nil) and screen and not moving then
        screen.seen = nil -- read again
    end
    update_screen(dt)
    if list_off ~= could then
        show_rows()
    end
    update_take(dt)
    update_x()
    keep_pause(dt)
    keep_camera()
    update_prompt(dt)
    gesture_update(dt)
    if job then
        step()
    elseif plan then
        work_off(dt)
    elseif tidy_trunks and not fault and not taking and not (screen and screen.is_open) then
        tidy_trunks = false
        start("auto", "trunks")
    elseif (auto or at_trunk or not snapshot and manages()) and not fault then
        watch_timer += dt
        if watch_timer >= (not snapshot and FIRST_LOOK_AFTER or cars and #cars == 0 and FIND_CARS_EVERY or WATCH_EVERY) then
            watch_timer = 0
            start("watch")
        end
    end

    -- Both ways of opening the bag screen have run now. Keep the world slow during
    -- reads and refreshes. Give pending inventory writes and physical bags time to finish.
    if screen and screen.is_open and at_trunk and manages() and not fault then
        local manual = moving and not moving.read and (#moving.parts > 0 or (moving.sent and sent))
        local packing = plan and (plan.sent or (not plan.stopped and plan.moves[plan.i]))
        -- A timeout can release the screen before the game acknowledges the last write.
        local transfer = taking or manual or packing or (sent and sent.inv == last_inv and not sent_done())
        watcher.menu_mode = transfer and "transfer" or "browse"
    end
end)

-- A full pause stops the frame counter VISE uses for input and menu updates.
-- Leave the timer running. Only write the script scale when changing modes.
function watcher.bind_menu_speed()
    local SLOW = 0.01
    local saved, owned, skip = nil, false, false
    local function read_scale()
        local ok, value = pcall(vise.native.call, "MISC::_GET_SCRIPT_TIME_SCALE", "->f32")
        if ok and type(value) == "number" and value >= 0 and value < math.huge then
            return value
        end
        return nil
    end

    local function sync_speed(mode)
        local slow = mode == "browse"
        if not mode then
            skip = false
        end
        if skip or slow == owned then
            if not mode then
                saved = nil
            end
            return
        end
        if not vise.native.available() then
            return
        end
        local current = read_scale()
        if not current then
            skip = not owned -- retry a pending restore when reads recover
            return
        end
        if not saved then
            if current <= SLOW + 0.000001 or current > 1 then
                skip = true
                return
            end
            saved = current
        elseif math.abs(current - (owned and SLOW or saved)) > 0.000001 then
            -- Another script took over, including during a transfer. Leave its value alone.
            saved, owned, skip = nil, false, mode ~= nil
            return
        end

        local target = slow and SLOW or saved
        local ok = pcall(vise.native.call, "MISC::SET_TIME_SCALE", "f32->", target)
        local after = read_scale()
        if after and math.abs(after - target) <= 0.000001 then
            owned = slow
            if not mode then
                saved = nil
            end
        elseif slow then
            -- If the readback failed after a successful call, still check on release.
            owned = ok and after == nil
            skip = not owned
        end
        -- A rejected restore keeps ownership. Check the value again next tick.
    end

    -- VISE runs handlers in registration order. This one also releases the scale
    -- if the main handler errors out and VISE retires it while the menu is open.
    vise.on_tick(function()
        local mode = watcher.menu_mode
        watcher.menu_mode = nil
        sync_speed(mode)
    end)
    vise.on_unload(function(why)
        if why ~= "shutdown" then
            sync_speed(nil)
        end
    end)
end

vise.ui.on_hud(function()
    if message and message_left > 0 then
        vise.ui.draw_rect(24, 60, math.max(vise.ui.measure_text(message), 200) + 20, 30, 0.05, 0.07, 0.12, 0.8, 6.0)
        vise.ui.draw_text(34, 67, message, 1.0, 0.75, 0.25, 1.0)
    end
end)

if vise.on_unload then
    vise.on_unload(function(why)
        hide_prompt()
        if why ~= "shutdown" then
            if taking and taking.animal then
                watcher.animals.stop("reload")
            end
            close_list()
            hide_hud(false)
            still_camera(false)
            gesture_stop()
            if vise.anim then
                pcall(vise.anim.release_dict, GESTURE_DICT)
            end
        end
    end)
    watcher.bind_menu_speed()
end
log("1.3.0 loaded")
