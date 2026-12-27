// Runs the addon as it is against a stand-in for the game, ViceHook and Kerosene. See run.py.
#include "../src/smart_trunk.cpp"

#include <cassert>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

// ---- The game -------------------------------------------------------------------------------------------------------
struct Node {
    uint32_t item, slot;
    int64_t quantity;
    int parent;
    std::vector<int> kids;
    bool gone = false;
};
struct Game {
    std::vector<Node> nodes;  // a node's GUID is 0x80000000, 0, 7, its number
    int inv = 5, refuse_after = -1, transfers = 0, lose = 0, anims = 0, stops = 0, prompts = 0, language = 0;
    bool wrong_parent = false, loaded = true, crash = false;
    float lid = 1;
    Vector3 ped{0, -3, 0, 0}, facing{0, 1, 0, 0};  // the car stands at 0, 0 and faces north
    std::map<int, std::pair<std::string, bool>> shown;  // prompts: text, bright
    bool pressed = false;
    uint32_t state = 0;
    KeroPadStateV1 pad = {};
    std::vector<std::string> notices, logs;
    std::map<uint64_t, std::vector<uint8_t>> memory;
    std::string folder;
    KeroTickFn tick = nullptr;
    KeroEventFn everything_off = nullptr;
    struct Row { std::string label; int value; KeroToggleFn fn; void* user; };
    std::vector<Row> rows;
    std::set<uint64_t> missing;
    bool no_prompts = false;  // as ViceHook under larp-more-better
    int locked = 0;

    int add(int parent, uint32_t item, uint32_t slot = 0, int64_t quantity = 1) {
        nodes.push_back({item, slot, quantity, parent, {}});
        const int n = int(nodes.size()) - 1;
        if (parent >= 0) nodes[parent].kids.push_back(n);
        return n;
    }
} game;
const Entity PED{1, 1}, CAR{2, 2};
constexpr uint64_t BASE = 0x7FF600000000;

Guid guid_of(int n) { return n < 0 ? Guid{} : Guid{{0x80000000, 0, 7, uint32_t(n)}}; }
int node_of(uint64_t pointer) {
    const Guid id = *reinterpret_cast<Guid*>(pointer);
    return id.v[0] == 0x80000000 && id.v[3] < game.nodes.size() && !game.nodes[id.v[3]].gone ? int(id.v[3]) : -1;
}
bool give(int n, uint64_t pointer) {
    if (n < 0) return false;
    const Node& node = game.nodes[n];
    uint8_t* out = reinterpret_cast<uint8_t*>(pointer);
    const Guid id = guid_of(n), parent = guid_of(game.wrong_parent && node.slot == SLOT_LOOT ? 0 : node.parent);
    const uint32_t kids = uint32_t(node.kids.size());
    memcpy(out, &id, 16), memcpy(out + 0x10, &node.item, 4), memcpy(out + 0x14, &parent, 16), memcpy(out + 0x24, &node.slot, 4);
    memcpy(out + 0x30, &node.quantity, 8), memcpy(out + 0x38, &kids, 4);
    return true;
}
void remove_empty(int n) {
    Node& node = game.nodes[n];
    node.gone = true;
    std::vector<int>& list = game.nodes[node.parent].kids;
    list.erase(std::find(list.begin(), list.end(), n));
}
bool transfer(int loot, int64_t n, int target) {
    if (game.refuse_after >= 0 && game.transfers >= game.refuse_after) return false;
    ++game.transfers;
    Node& from = game.nodes[loot];
    const int bag = from.parent;
    const uint32_t item = from.item;
    assert(n > 0 && from.quantity >= n);
    from.quantity -= n;
    if (from.quantity == 0) {
        remove_empty(loot);
        if (game.nodes[bag].kids.empty()) remove_empty(bag);  // the game removes empty bags
    }
    n -= game.lose;
    for (int kid : game.nodes[target].kids)
        if (game.nodes[kid].item == item) return game.nodes[kid].quantity += n, true;
    game.add(target, item, SLOT_LOOT, n);
    return true;
}

uint64_t called, results[16];
std::vector<uint64_t> cells;
template <typename T> void answer(const T& v) { memset(results, 0, sizeof results), memcpy(results, &v, sizeof v); }

extern "C" {
void nativeInit(uint64_t id) { called = id, cells.clear(); }
void nativePush64(uint64_t cell) { cells.push_back(cell); }
BOOL nativeExists(uint64_t id) { return !game.missing.count(id); }
uint64_t* nativeCall() {
    const std::vector<uint64_t>& a = cells;
    memset(results, 0, sizeof results);
    const auto arguments = [&](size_t n) { if (a.size() != n) printf("native %llx got %zu cells\n", (unsigned long long)called, a.size()), exit(1); };
    switch (called) {
    case PLAYER_PED_ID: arguments(0), answer(game.inv ? PED : Entity{}); break;
    case IS_PED_ON_FOOT: arguments(2), answer(1); break;
    case DOES_ENTITY_EXIST: arguments(2), answer(1); break;
    case GET_ENTITY_COORDS: arguments(3), answer(game.ped); break;
    case GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS: {
        arguments(4);
        Vector3 v;
        memcpy(&v, &a[2], 16);
        if (a[0] == PED.a) v = Vector3{game.ped.x + game.facing.x * v.y, game.ped.y + game.facing.y * v.y, game.ped.z, 0};
        answer(v);
        break;
    }
    case INVENTORY_ID_FROM_PED: arguments(2), answer(game.inv); break;
    case INVENTORY_GUID_FROM_ITEM:
        arguments(5);
        for (size_t i = 0; i < game.nodes.size(); ++i)
            if (game.nodes[i].item == uint32_t(a[2]) && game.nodes[i].slot == uint32_t(a[3])) answer(int(give(int(i), a[4])));
        break;
    case INVENTORY_GET_ITEM: arguments(4), answer(int(give(node_of(a[1]), a[2]))); break;
    case INVENTORY_GET_CHILD: {
        arguments(4);
        const int n = node_of(a[1]);
        answer(int(n >= 0 && a[2] < game.nodes[n].kids.size() && give(game.nodes[n].kids[a[2]], a[3])));
        break;
    }
    case INVENTORY_TRANSFER_ITEM: arguments(7), answer(int(uint32_t(a[5]) == SLOT_LOOT && transfer(node_of(a[2]), int64_t(a[3]), node_of(a[4])))); break;
    case PROMPT_SET_ENABLED: arguments(2), game.shown.at(int(a[0])).second = a[1] != 0; break;
    case GET_CURRENT_LANGUAGE: arguments(0), answer(game.language); break;
    case GET_NUMBER_OF_VEHICLE_DOORS: arguments(2), answer(6); break;
    case GET_VEHICLE_DOOR_ANGLE_RATIO: arguments(3), answer(game.lid); break;
    case HAS_ANIM_DICT_LOADED: arguments(1), answer(int(game.loaded)); break;
    case REQUEST_ANIM_DICT: case REMOVE_ANIM_DICT: arguments(1); break;
    case PLAY_ENTITY_SCRIPTED_ANIM: {
        arguments(3), ++game.anims;
        const uint64_t* p = reinterpret_cast<uint64_t*>(a[2]);
        assert(p[1] == (uint64_t(GESTURE_CLIP) << 32 | joaat(GESTURE_DICT)) && p[7] == 1 && p[8] == 0 && p[9] == 0);
        break;
    }
    case STOP_ANIM_TASK: arguments(5), ++game.stops; break;
    case PROMPT_BEGIN: arguments(0), game.shown[++game.prompts] = {"?", true}, answer(game.prompts); break;
    case PROMPT_SET_ACTION: arguments(2), assert(uint32_t(a[1]) == 0x5181713D); break;
    case PROMPT_SET_TYPE: case PROMPT_SET_STANDARD_MODE: arguments(2); break;
    case PROMPT_END: arguments(1); break;
    case PROMPT_DELETE: arguments(1), game.shown.erase(int(a[0])); break;
    default: printf("unknown native %llx\n", (unsigned long long)called), exit(1);
    }
    return results;
}
int hudPrompt(const char* text) { if (game.no_prompts) return 0; return game.shown[++game.prompts] = {text, true}, game.prompts; }
BOOL hudPromptPressed(int handle) { return game.shown.count(handle) && game.shown[handle].second && game.pressed; }
BOOL hudPromptShown(int handle) { return game.shown.count(handle); }
void hudPromptDelete(int handle) { game.shown.erase(handle); }
void* getGameBase() { return reinterpret_cast<void*>(BASE); }
BOOL memRead(const void* address, void* out, size_t size) {
    const uint64_t at = reinterpret_cast<uint64_t>(address);
    auto region = game.memory.upper_bound(at);
    if (region == game.memory.begin()) return FALSE;
    --region;
    if (at + size > region->first + region->second.size()) return FALSE;
    memcpy(out, region->second.data() + (at - region->first), size);
    return TRUE;
}
void unloadHandlerRegister(HMODULE, void (*)()) {}
}

// ---- Kerosene -------------------------------------------------------------------------------------------------------
KeroseneApiV1 table() {
    KeroseneApiV1 api = {};
    api.size = sizeof api;
    api.abi_major = 1;
    api.abi_minor = 4;
    api.register_tick = [](void*, KeroTickFn fn, void*) -> int32_t { return game.tick = fn, KEROSENE_OK; };
    api.menu_create = [](void*, const char*) -> KeroMenu { return 1; };
    api.add_toggle = [](void*, KeroMenu, const char* label, const char*, int32_t initial, KeroToggleFn fn, void* user) -> KeroItem {
        return game.rows.push_back({label, initial, fn, user}), KeroItem(game.rows.size());
    };
    api.item_set_toggle = [](void*, KeroItem item, int32_t value) -> int32_t {
        Game::Row& row = game.rows.at(item - 1);
        row.value = value;
        return row.fn(row.user, value), KEROSENE_OK;  // the worst case: the change comes back to us
    };
    api.notify = [](void*, const char* text) { game.notices.push_back(text); };
    api.log = [](void*, int32_t, const char* text) { game.logs.push_back(text); };
    api.subscribe = [](void*, uint32_t, KeroEventFn fn, void*) -> int32_t { return game.everything_off = fn, 1; };
    api.get_data_dir = [](void*, char* out, uint32_t capacity) -> int32_t { return snprintf(out, capacity, "%s", game.folder.c_str()), KEROSENE_OK; };
    api.get_state = [](void*) -> uint32_t { return game.state; };
    api.pad_state = [](void*, KeroPadStateV1* out) -> int32_t { return *out = game.pad, KEROSENE_OK; };
    api.game_show = [](void*, int32_t, const char* text, const KeroGameOptionsV1*) -> int32_t { return game.notices.push_back(text), KEROSENE_OK; };
    return api;
}

// ---- The game's functions for a prompt's label --------------------------------------------------------------------
void* fake_code(uint32_t place) {
    static int prompt;
    switch (place) {
    case LOCK: return reinterpret_cast<void*>(+[](void*) { ++game.locked; });
    case UNLOCK: return reinterpret_cast<void*>(+[](void*) { --game.locked; });
    case PROMPT_LOOKUP: return reinterpret_cast<void*>(+[](int32_t n) -> void* { return assert(game.locked == 1), prompt = n, &prompt; });
    case PROMPT_SET_TEXT: return reinterpret_cast<void*>(+[](void* p, uint32_t, const char* text) { assert(game.locked == 1), game.shown[*static_cast<int*>(p)].first = text; });
    }
    return nullptr;
}
void put_code(std::vector<uint8_t> lock) {
    const std::vector<uint8_t> unlock = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8}, lookup = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8},
                               set_text = {0x48, 0x85, 0xC9, 0x74, 0x12, 0x4D, 0x85, 0xC0, 0x75, 0x05, 0xE9};
    game.no_prompts = true, locate = fake_code;
    game.memory[BASE + LOCK] = lock, game.memory[BASE + UNLOCK] = unlock, game.memory[BASE + PROMPT_LOOKUP] = lookup, game.memory[BASE + PROMPT_SET_TEXT] = set_text;
}

// ---- Tools ----------------------------------------------------------------------------------------------------------
int failures = 0, count = 0;
#define CHECK(what) do { if (!(what)) printf("   line %d: %s\n", __LINE__, #what), ++failures; } while (0)
std::string folder;
KeroseneApiV1 api;
int cars, car, trunk;
constexpr uint32_t COKE = 0xE60D02F5, NOTES = 0x0E75D177, GOLD = 0xB6FB86ED, BAG = 0x1234;

void poke(uint64_t at, const void* data, size_t size) {
    auto region = --game.memory.upper_bound(at);
    memcpy(region->second.data() + (at - region->first), data, size);
}
void poke64(uint64_t at, uint64_t v) { poke(at, &v, 8); }
// The game's table of the current cars: key, key again with the top bit, card
void card_table(uint64_t at, std::vector<uint64_t> list) {
    const uint32_t n = uint32_t(list.size());
    poke(at + 8, &n, 4), poke(at + 12, &n, 4);
    for (uint32_t i = 0; i < n; ++i) {
        const uint64_t entry = at + TABLE_FIRST + i * TABLE_ENTRY;
        poke64(entry, 0x1000 + i), poke64(entry + 8, 0x80001000 + i), poke64(entry + TABLE_CARD, list[i]);
    }
}

int bag(int where, std::vector<std::pair<uint32_t, int64_t>> loot) {
    const int b = game.add(where, BAG);
    for (const auto& [item, n] : loot) game.add(b, item, SLOT_LOOT, n);
    return b;
}
void world() {
    game = Game();
    game.folder = folder;
    const int root = game.add(-1, 0x48C58E62), jason = game.add(root, ITEM_CHARACTER, SLOTS_CHARACTER[0]);
    const int wardrobe = game.add(root, ITEM_WARDROBE);
    game.add(wardrobe, 1);
    cars = game.add(root, ITEM_CARS);
    car = game.add(cars, 0x77);
    trunk = game.add(car, 0x88, SLOT_TRUNK);
    const int carried = game.add(jason, ITEM_CARRIED);
    bag(carried, {{COKE, 1}});
    bag(carried, {{COKE, 1}});
    // the image and the cards
    game.memory[BASE] = std::vector<uint8_t>(0x400);
    game.memory[BASE + CARDS_AT] = std::vector<uint8_t>(8);
    game.memory[0x20000] = std::vector<uint8_t>(0x2000);
    const uint32_t at = 0x80, magic = 0x4550;
    poke(BASE, "MZ", 2), poke(BASE + 0x3C, &at, 4), poke(BASE + at, &magic, 4), poke(BASE + at + 8, &IMAGE_TIME, 4), poke(BASE + at + 0x50, &IMAGE_SIZE, 4);
    poke64(BASE + CARDS_AT, 0x20000), poke64(0x20000 + 0x28, 0x20100), poke64(0x20100 + 0x58, 0x20200), poke64(0x20200 + 0x18, 0x20280), poke64(0x20280 + 0x10, 0x20300);
    card_table(0x20300, {0x99999998, 0x20C00, 0});
    const Guid id = guid_of(car);
    poke(0x20C00 + CARD_CAR, &id, 16), poke(0x20C00 + CARD_HANDLE, &CAR, 16);
}
int32_t load() { return api = table(), kerosene_addon_init(&api); }
void run_for(double seconds) { for (double t = 0; t < seconds; t += 1 / 60.0) game.tick(nullptr, 1 / 60.0); }
void press() { game.pressed = true, game.tick(nullptr, 1 / 60.0), game.pressed = false; }
int bags_in(int where) { int n = 0; for (int kid : game.nodes[where].kids) n += game.nodes[kid].item == BAG; return n; }
int64_t units(uint32_t item) { int64_t n = 0; for (const Node& node : game.nodes) if (!node.gone && node.item == item) n += node.quantity; return n; }
std::string prompt() { return game.shown.empty() ? "" : game.shown.begin()->second.first + (game.shown.begin()->second.second ? "" : " (dark)"); }
bool said(const std::string& text) { for (const std::string& n : game.notices) if (n.find(text) != std::string::npos) return true; return false; }
void option(int row, int value) { game.rows[row].value = value, game.rows[row].fn(game.rows[row].user, value); }

void test(const char* name, const std::function<void()>& f) {
    const int before = failures;
    std::remove((folder + "options.txt").c_str());
    world();
    f();
    CHECK(game.shown.size() <= 1);
    if (g) kerosene_addon_shutdown();
    CHECK(game.shown.empty());
    printf("%s  %s\n", failures == before ? "ok" : "FAILED", name);
    ++count;
}

int main(int, char** args) {
    folder = args[2];
    printf("-- the same moves as the VISE version\n");
    std::ifstream file(args[1]);
    std::string line;
    int cases = 0, with_moves = 0, different = 0;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        int apart, n, freed, moves, unknown;
        in >> apart >> n;
        std::vector<Bag> bags(n);
        for (int i = 0; i < n; ++i) {
            int place, partial, stacks;
            in >> place >> partial >> stacks;
            bags[i].id.v[0] = i + 1, bags[i].place.v[0] = place, bags[i].partial = partial, bags[i].trunk = true;
            for (; stacks > 0; --stacks) {
                core::Stack s;
                in >> s.item >> s.quantity;
                bags[i].stacks.push_back(s);
            }
        }
        in >> freed >> moves >> unknown;
        const core::Plan p = core::plan(bags, nullptr, apart);
        bool same = in && p.freed == freed && int(p.moves.size()) == moves && p.unknown.empty() == !unknown;
        for (const core::Move& m : p.moves) {
            long long from, stack, to, units;
            in >> from >> stack >> to >> units;
            same = same && in && from == m.from && stack == m.stack && to == m.to && units == m.n;
        }
        ++cases, with_moves += moves > 0, different += !same;
    }
    printf("%d trunks, %d with something to move, %d different\n", cases, with_moves, different);
    CHECK(cases == 6000 && with_moves > 1000 && different == 0);

    printf("-- in the game\n");
    test("a press packs the trunk, the bags carried stay", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}}), bag(trunk, {{COKE, 8}});
        CHECK(load() == KEROSENE_OK);
        run_for(3);
        CHECK(prompt() == "Tidy bags");
        press();
        CHECK(prompt() == "Tidy bags (dark)" && game.anims == 1);
        run_for(6);
        CHECK(bags_in(trunk) == 2 && units(COKE) == 15 && said("bags freed: 1") && game.transfers == 1);
        CHECK(prompt() == "Nothing to tidy (dark)" && game.stops == 1);
        press();
        run_for(3);
        CHECK(game.transfers == 1);
    });
    test("nothing moves by itself while the automatic is off", [] {
        bag(trunk, {{COKE, 1}});
        load(), run_for(5);
        bag(trunk, {{COKE, 1}});
        run_for(12);
        CHECK(game.transfers == 0 && prompt() == "Tidy bags");
    });
    test("the automatic tidies when turned on and when a bag is put in", [] {
        bag(trunk, {{COKE, 1}}), bag(trunk, {{COKE, 1}});
        game.ped.y = -50;
        load(), run_for(3);
        CHECK(prompt() == "" && game.transfers == 0);
        option(0, 1), run_for(6);
        CHECK(bags_in(trunk) == 1 && game.anims == 0);
        bag(trunk, {{COKE, 2}});
        run_for(12);
        CHECK(bags_in(trunk) == 1 && units(COKE) == 6);
        game.everything_off(nullptr, nullptr);
        CHECK(game.rows[0].value == 0);
    });
    test("the automatic, left on, tidies when the game starts", [] {
        std::ofstream(folder + "options.txt") << "auto=1\n";
        bag(trunk, {{COKE, 1}}), bag(trunk, {{COKE, 1}});
        game.ped.y = -50;
        load();
        CHECK(game.rows[0].value == 1);
        run_for(12);
        CHECK(bags_in(trunk) == 1 && units(COKE) == 4 && game.transfers == 1);
        run_for(12);
        CHECK(game.transfers == 1);
    });
    test("RB and D-pad down twice, not while Kerosene's menu is open", [] {
        load();
        const auto tap = [] { game.pad.buttons = KEROSENE_PAD_RB | KEROSENE_PAD_DOWN, game.pad.pressed = KEROSENE_PAD_DOWN, game.tick(nullptr, 0.05),
                              game.pad.buttons = KEROSENE_PAD_RB, game.pad.pressed = 0, run_for(0.1); };
        tap(), run_for(1), tap();
        CHECK(game.rows[0].value == 0);
        tap();
        CHECK(game.rows[0].value == 1 && said("ON"));
        run_for(1), game.state = KEROSENE_STATE_MENU_OPEN, tap(), tap();
        CHECK(game.rows[0].value == 1);
    });
    test("a press in Kerosene's menu is not one at the trunk", [] {
        bag(trunk, {{COKE, 1}}), bag(trunk, {{COKE, 1}});
        load(), run_for(3);
        game.state = KEROSENE_STATE_MENU_OPEN, press(), game.state = 0, press(), run_for(5);
        CHECK(game.transfers == 0);
        press(), run_for(5);
        CHECK(bags_in(trunk) == 1);
    });
    test("options are kept, also in another language", [] {
        load(), option(1, 0), option(2, 0), kerosene_addon_shutdown();
        game.rows.clear(), game.language = int(joaat("pt-br"));
        bag(trunk, {{COKE, 1}}), bag(trunk, {{NOTES, 1}});
        load();
        CHECK(game.rows[1].label == "Mostrar \"Nada a organizar\"" && game.rows[1].value == 0 && game.rows[2].value == 0 && game.rows[3].value == 1);
        run_for(3);
        CHECK(prompt() == "");  // two kinds, kept apart
        option(2, 1), run_for(1);
        CHECK(prompt() == "Organizar bolsas");
    });
    test("a refused transfer stops the rest", [] {
        for (int i = 0; i < 4; ++i) bag(trunk, {{COKE, 2}});
        game.refuse_after = 1;
        load(), run_for(3), press(), run_for(8);
        CHECK(game.transfers == 1 && units(COKE) == 10 && said("Stopped early"));
    });
    test("lost loot is noticed", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        game.lose = 1;
        load(), run_for(3), press(), run_for(8);
        CHECK(said("Loot amount changed"));
    });
    test("bags changed in between: nothing is sent", [] {
        const int both[] = {bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}})};
        load(), run_for(3);
        game.pressed = true;
        for (int i = 0; i < 100 && !g->has_work; ++i) game.tick(nullptr, 1 / 60.0);
        game.pressed = false;
        CHECK(g->has_work);
        for (int b : both) game.nodes[game.nodes[b].kids[0]].quantity = 1;
        run_for(8);
        CHECK(game.transfers == 0);
    });
    test("other records than expected turn the mod off", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        game.wrong_parent = true;
        load(), run_for(5);
        CHECK(g->fault && prompt() == "" && game.transfers == 0 && said("Error"));
    });
    test("a crash turns the mod off", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        load(), run_for(3);
        CHECK(prompt() != "");
        g->in_tick = true;  // as Kerosene leaves it
        run_for(1), press(), run_for(3);
        CHECK(g->fault && prompt() == "" && game.transfers == 0);
    });
    test("no movement at a closed trunk or looking away", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        game.lid = 0;
        load(), run_for(3), press(), run_for(5);
        CHECK(bags_in(trunk) == 1 && game.anims == 0);
        bag(trunk, {{COKE, 1}}), game.lid = 1, game.facing = {0, -1, 0, 0};
        run_for(5), press(), run_for(5);
        CHECK(bags_in(trunk) == 1 && game.anims == 0);
    });
    test("walking away: no prompt, the movement ends, the loot is still packed", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        load(), run_for(3), press(), run_for(0.3);
        game.ped.y = -20, run_for(0.5);
        CHECK(game.stops == 1 && prompt() == "");
        run_for(5);
        CHECK(bags_in(trunk) == 1);
    });
    test("beside the car or for a moment only: no prompt", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        game.ped = {3, 0, 0, 0};
        load(), run_for(3);
        CHECK(prompt() == "");
        game.ped = {0, -3, 0, 0}, run_for(0.4);
        CHECK(prompt() == "");
    });
    test("a game converted by LMB 0.9.1 (a bigger image) is known, one far too big is not", [] {
        for (const uint32_t size : {0xB545000u, 0x20000000u}) {
            world();
            bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
            poke(BASE + 0x80 + 0x50, &size, 4);
            load(), run_for(3);
            CHECK(prompt() == (size == 0xB545000u ? "Tidy bags" : ""));
            kerosene_addon_shutdown();
        }
    });
    test("another version of the game: no prompt, the automatic works", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        poke64(BASE + 0x88, 1);
        load(), run_for(3);
        CHECK(prompt() == "");
        option(0, 1), run_for(6);
        CHECK(bags_in(trunk) == 1);
    });
    test("the game moves the table of cars when it grows", [] {
        bag(trunk, {{COKE, 1}}), bag(trunk, {{COKE, 1}});
        load(), run_for(4);
        CHECK(!prompt().empty());
        const std::vector<uint8_t> other(0x80, 0x34);
        poke(0x20300, other.data(), other.size());  // the old place is used for something else
        run_for(4);
        CHECK(prompt().empty());
        card_table(0x21000, {0x99999998, 0, 0, 0, 0x20C00});
        poke64(0x20280 + 0x10, 0x21000);
        run_for(4);
        CHECK(!prompt().empty());
    });
    test("loading: the game drops the prompt, then it is back", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        load(), run_for(3);
        game.shown.clear(), game.inv = 0, run_for(2);
        CHECK(prompt() == "");
        game.inv = 6, run_for(4);
        CHECK(prompt() == "Tidy bags");
    });
    test("larp-more-better: our own prompt when ViceHook makes none", [] {
        put_code({0xE9, 0xFB, 0xBC, 0xED, 0xFF, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19});
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        load(), run_for(3);
        CHECK(prompt() == "Tidy bags" && game.locked == 0);
        press(), run_for(5);
        CHECK(bags_in(trunk) == 1 && prompt() == "Nothing to tidy (dark)" && game.locked == 0);
    });
    test("other code than expected: no prompt of our own", [] {
        put_code({0xE8, 0xFB, 0xBC, 0xED, 0xFF, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19});
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        load(), run_for(20);
        CHECK(prompt() == "" && game.prompts == 0 && !g->prompt_ok);
    });
    test("size not known: said and left alone", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}}), bag(trunk, {{GOLD, 2}});
        load(), run_for(3), press(), run_for(5);
        CHECK(bags_in(trunk) == 2 && said("Gold"));
    });
    test("a missing native: refuses to start", [] {
        game.missing.insert(INVENTORY_TRANSFER_ITEM);
        CHECK(load() != KEROSENE_OK);
    });
    test("an older Kerosene: refuses to start", [] {
        api = table(), api.size = offsetof(KeroseneApiV1, game_show);
        CHECK(kerosene_addon_init(&api) == KEROSENE_UNSUPPORTED_ABI);
    });
    printf("%d tests, %d problems\n", count, failures);
    return failures ? 1 : 0;
}
