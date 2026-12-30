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
    float scale = 1;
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
    std::map<uint32_t, uint32_t> sizes;  // item -> units of 100000, none: the item has no tag
    int most = 99;
    // The screen of the bags
    KeroHudDescV1 hud = {};
    std::set<int> hidden;  // items of the menu
    bool visible = false, hud_off = false, hud_on = true, controls = true, still = false, list_ours = false, pause_ours = false;
    int cams = 0, spawns = 0, x_held = 0;
    uint32_t captured = 0;
    float heading = 0.4f, pitch = -0.3f;
    VhMouse mouse = {sizeof(VhMouse), 0.5f, 0.5f, TRUE, 0, 0};
    std::set<uint32_t> keys;
    std::vector<std::string> texts;  // drawn in the last frame, with where: "x y TEXT"
    std::vector<std::pair<KeroJobFn, void*>> jobs;
    std::vector<uint64_t> on_body;                 // objects
    uint64_t in_hands = 0;                         // not a bag
    Vector3 person{0, -3, 0, 0};
    std::vector<std::string> pictures;  // drawn in the last frame, "x y KEY", with " part" if cut
    std::map<int, std::string> created;
    int opening = 0, shapes = 0, wrong = 0;         // asks until the store of pictures is open, pictures drawn outside of the window
    bool animal = false, bag_first = false;
    uint8_t list[0x28 + 6 * 16] = {};
    std::map<uint64_t, Guid> linked;               // object -> item
    std::set<uint64_t> objects;
    bool no_object = false, no_bag = false, list_opened = false;
    int given = 0, spent = 0;                      // an animal, its item
    int body_shown = -1;
    bool falls = false, slips = false, lost = false, fell = false;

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

constexpr uint64_t GOOSE = 0x7777, PERSON = 0x8888;  // an animal, somebody unconscious
void lie_in_car(bool on);
uint32_t lying_count();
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
    case DOES_ENTITY_EXIST: arguments(2), answer(int(a[1] != 9 || game.objects.count(a[0]))); break;
    case GET_ENTITY_COORDS: arguments(3), answer(a[0] == PERSON ? game.person : game.ped); break;
    case GET_ENTITY_MODEL: arguments(2), answer(a[0] == GOOSE ? 0x19C29F14560B5178 : 0x1234); break;
    case IS_PED_HUMAN: arguments(2), answer(int(a[0] == PERSON)); break;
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
    case ITEM_HAS_ANY_TAG:
        arguments(5);
        for (uint32_t i = 0; i < uint32_t(a[2]); ++i)
            for (const auto& tag : core::SIZE_TAGS)
                if (tag[0] == reinterpret_cast<uint32_t*>(a[1])[i] && game.sizes.count(uint32_t(a[0])) && game.sizes[uint32_t(a[0])] == tag[1])
                    *reinterpret_cast<uint32_t*>(a[3]) = i, answer(1);
        break;
    case ITEM_MAX_COUNT_IN_SLOT: arguments(3), assert(uint32_t(a[1]) == SLOT_LOOT), answer(game.most); break;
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
    case INVENTORY_ADD_ITEM_BY_GUID: {
        arguments(2);
        const uint8_t* r = reinterpret_cast<uint8_t*>(a[1]);
        uint64_t kind;
        uint32_t item, n, slot;
        memcpy(&kind, r, 8), memcpy(&item, r + 0x24, 4), memcpy(&n, r + 0x28, 4), memcpy(&slot, r + 0x3C, 4);
        assert(kind == BASE + ADD_NUMBER_AT - 0x10 && n == 1);
        const int where = node_of(reinterpret_cast<uint64_t>(r + 0x2C));
        for (int kid : game.nodes[where].kids) assert(game.nodes[kid].slot != slot);
        if (!game.no_bag) game.add(where, item, slot);
        answer(0);
        break;
    }
    case SET_ITEM_FOR_ENTITY: arguments(4), game.linked[a[1]] = *reinterpret_cast<Guid*>(a[3]); break;
    case GET_ITEM_OF_ENTITY: arguments(4), *reinterpret_cast<Guid*>(a[3]) = game.linked[a[0]]; break;
    case FIRST_ENTITY_PED_IS_CARRYING: arguments(2), answer(game.in_hands && !game.bag_first ? Entity{game.in_hands, 9} : game.on_body.empty() ? Entity{} : Entity{game.on_body[0], 9}); break;
    case CARRIED_LIST: {
        arguments(4), assert(uint32_t(a[3]) == 0);
        const Entity e = a[2] == 0 ? Entity{game.in_hands, 9} : a[2] == 1 && !game.on_body.empty() ? Entity{game.on_body[0], 9} : Entity{};
        const uint32_t count = e.a != 0, size = 16;
        memcpy(game.list + 8, &count, 4), memcpy(game.list + 0x10, &size, 4), memcpy(game.list + 0x28, &e, 16);
        answer(reinterpret_cast<uint64_t>(game.list));
        break;
    }
    case IS_ENTITY_A_PED: arguments(2), answer(int(a[0] == GOOSE || (game.animal && a[0] == game.in_hands))); break;
    case CARRIABLE_WAY: arguments(3), answer(uint32_t(a[2]) == 1 ? 0x35682464 : 0); break;
    case SET_ENTITY_VISIBLE: arguments(3), assert(a[0] == GOOSE), game.body_shown = a[2] != 0; break;
    case INVENTORY_USE_ITEM: {
        arguments(2);
        const uint8_t* r = reinterpret_cast<uint8_t*>(a[1]);
        uint64_t kind;
        uint32_t reason, n;
        memcpy(&kind, r, 8), memcpy(&reason, r + 8, 4), memcpy(&n, r + 0x28, 4);
        assert(kind == BASE + USE_NUMBER_AT - 0x10 && reason == 0x9E01FDAB && n == 1);
        assert(game.in_hands == GOOSE && lying_count() == 0);  // only with the animal in the hands
        ++game.spent, remove_empty(node_of(reinterpret_cast<uint64_t>(r + 0x18)));
        answer(5);
        break;
    }
    case BAGS_CARRIED: arguments(2), answer(int(game.on_body.size())); break;
    case DELETE_ENTITY: {
        arguments(1);
        Entity* e = reinterpret_cast<Entity*>(a[0]);
        game.objects.erase(e->a);
        game.on_body.erase(std::remove(game.on_body.begin(), game.on_body.end(), e->a), game.on_body.end());
        *e = {};
        break;
    }
    case SET_ENTITY_AS_MISSION_ENTITY: arguments(4); break;
    case REQUEST_CARRIABLE_CONFIG: arguments(3); break;
    case HAS_CARRIABLE_CONFIG_LOADED: arguments(3), answer(1); break;
    case TASK_CARRIABLE:
        if (a[0] == GOOSE) {
            arguments(7), assert(uint32_t(a[2]) == 0 && uint32_t(a[5]) == 0 && a[6] == 0), ++game.given;
            if (game.falls && !game.fell) {
                game.fell = true, game.body_shown = 1, lie_in_car(false);
            } else {
                if (game.fell) assert(game.body_shown == 0);  // the fall is not seen
                if (game.lost) lie_in_car(false);
                else if (!game.slips) game.fell = false, game.in_hands = GOOSE, lie_in_car(false);
            }
            break;
        }
        arguments(7), assert(uint32_t(a[5]) == (game.on_body.empty() ? 0x831E3BE5 : 0xC9843C43)), game.on_body.push_back(a[0]); break;
    case DISABLE_CONTROL_ACTION: arguments(3); break;
    case SET_INPUT_EXCLUSIVE: arguments(2), game.list_ours |= uint32_t(a[1]) == LIST_CONTROL, game.pause_ours |= uint32_t(a[1]) == PAUSE_CONTROLS[0]; break;
    case GET_SCRIPT_TIME_SCALE: arguments(0), answer(game.scale); break;
    case IS_CONTROL_JUST_PRESSED: arguments(2), answer(int(game.keys.count(VK_SPACE))); break;
    case SET_HUD_ENABLED: arguments(1), game.hud_on = a[0] != 0; break;
    case SET_SHOW_MINIMAP_OVERRIDE: arguments(1); break;
    case CONTROLS_OFF: arguments(1), assert(game.controls), game.controls = false; break;
    case CONTROLS_ON: arguments(1), assert(!game.controls), game.controls = true; break;
    case GET_GAMEPLAY_CAM_COORD: arguments(0), answer(Vector3{1, 2, 3, 0}); break;
    case GET_GAMEPLAY_CAM_ROT: arguments(1), answer(Vector3{-0.3f, 0, 1.5f, 0}); break;
    case GET_GAMEPLAY_CAM_FOV: arguments(0), answer(50.f); break;
    case CREATE_CAMERA_WITH_PARAMS: arguments(8), ++game.cams, answer(7); break;
    case SET_CAM_ACTIVE: arguments(2); break;
    case RENDER_SCRIPT_CAMS: arguments(6), game.still = a[0] != 0; break;
    case DESTROY_CAM: arguments(2), --game.cams; break;
    case GET_CAM_RELATIVE_HEADING: arguments(0), answer(game.heading); break;
    case GET_CAM_RELATIVE_PITCH: arguments(0), answer(game.pitch); break;
    case SET_CAM_RELATIVE_HEADING_AND_PITCH: arguments(3), memcpy(&game.heading, &a[0], 4), memcpy(&game.pitch, &a[1], 4); break;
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
void blockGameInput(uint32_t) {}
BOOL holdGamePad(HMODULE, const char*, uint32_t mask) { return assert(mask == BUTTON_X), ++game.x_held, TRUE; }
BOOL getMouseState(VhMouse* out) { return *out = game.mouse, TRUE; }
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
    api.item_set_visible = [](void*, KeroItem item, int32_t on) -> int32_t { return on ? game.hidden.erase(int(item)) : game.hidden.insert(int(item)).second, KEROSENE_OK; };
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
    api.hud_create = [](void*, const KeroHudDescV1* desc) -> KeroHud { return game.hud = *desc, 1; };
    api.hud_set_visible = [](void*, KeroHud, int32_t on) -> int32_t { return game.visible = on != 0, KEROSENE_OK; };
    api.hud_redraw = [](void*, KeroHud) -> int32_t { return KEROSENE_OK; };
    api.key_state = [](void*, uint32_t vk) -> uint32_t { return game.keys.count(vk) ? KEROSENE_INPUT_DOWN : 0u; };
    api.input_capture = [](void*, uint32_t what) -> uint32_t { return game.captured = what; };
    api.post_job = [](void*, const char*, KeroJobFn fn, void* user) -> int32_t { return game.jobs.push_back({fn, user}), KEROSENE_OK; };
    api.spawn_object = [](void*, uint64_t model, float, float, float, float, uint64_t out[2]) -> int32_t {
        assert(model == BAG_MODEL);
        if (game.no_object) return KEROSENE_ERROR;
        out[0] = 100 + ++game.spawns, out[1] = 9;
        return game.objects.insert(out[0]), KEROSENE_OK;
    };
    api.delete_spawned = [](void*, const uint64_t e[2]) -> int32_t { return game.objects.erase(e[0]), KEROSENE_OK; };
    api.draw_rect = [](void*, float, float, float, float, uint32_t) {};
    api.draw_box = [](void*, float, float, float, float, const KeroBoxStyleV1*) {};
    api.draw_line = [](void*, float, float, float, float, float, uint32_t) {};
    api.draw_lines = [](void*, const float*, uint32_t, float, uint32_t, int32_t) {};
    api.draw_circle = [](void*, float, float, float, float, uint32_t) {};
    api.draw_text_ex = [](void*, float x, float y, const char* text, const KeroTextStyleV1*) {
        game.texts.push_back(std::to_string(int(x)) + " " + std::to_string(int(y)) + " " + text);
    };
    api.measure_text = [](void*, const char* text, const KeroTextStyleV1* s, float*) -> float { return float(strlen(text)) * s->font_size * 0.45f; };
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
int cars, car, trunk, carried;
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

// What lies in the car as the game's memory has it: handles, pools and the parts of entities
constexpr uint64_t LIE = 0x40000;
constexpr Entity BODY_OF_GOOSE{GOOSE, 9};
void link_goose(int item) {
    const Guid id = guid_of(item), kept = {{id.v[1], id.v[0], id.v[3], id.v[2]}};  // as the game keeps it there
    poke(LIE + 0x9000 + 0x1038, &kept, 16);
}
void lie_in_car(bool on) {
    const uint32_t n = on;
    poke(LIE + 0x6000 + 0x14, &n, 4);
}
uint32_t lying_count() {
    uint32_t n = 0;
    memRead(reinterpret_cast<void*>(LIE + 0x6014), &n, 4);
    return n;
}
void put_goose(int item) {
    game.objects.insert(GOOSE);
    game.memory[LIE] = std::vector<uint8_t>(0x10000);
    game.memory[BASE + lying::HANDLES] = std::vector<uint8_t>(16), game.memory[BASE + lying::POOLS] = std::vector<uint8_t>(8), game.memory[BASE + lying::PARTS] = std::vector<uint8_t>(0x60);
    game.memory[BASE + USE_NUMBER_AT] = std::vector<uint8_t>(8);
    const uint32_t code[] = {0xFBC36CF7, 0x5C1D1191}, one = 1, two = 2, size = 0x1000, must = 0x80000000, state = 0x80000000 | 1 << 17;
    poke(BASE + USE_NUMBER_AT, code, 8);
    poke(BASE + lying::HANDLES, &one, 4), poke64(BASE + lying::HANDLES + 8, LIE);
    for (int i = 0; i < 16; ++i) poke(LIE + i, "\x80", 1);
    const uint64_t first = LIE + 0x1000;  // the pool: the car is number 1, the goose 2
    const Entity who[] = {CAR, BODY_OF_GOOSE};
    for (uint32_t i = 0; i < 2; ++i) {
        const uint8_t mark = lying::hash(who[i]) & 0x7F;
        const uint64_t holder = LIE + 0x200 + i * 0x20, entity = first + (i + 1) * size, node = LIE + 0x300 + i * 0x80;
        const uint32_t ref = 1 << 22 | (i + 1);
        poke(LIE + i, &mark, 1), poke(LIE + 0x10 + i * 24, &who[i], 16), poke64(LIE + 0x20 + i * 24, holder), poke64(holder + 0x18, entity);
        poke(entity + 0x9C, &ref, 4), poke64(entity + 0x10, node);
        poke64(node, LIE + 0x500), poke64(node + 8, node + 0x10), poke64(node + 0x10, node + 0x20), poke(node + 0x28, &who[i], 16);  // another extension first
        poke(LIE + 0x700 + (i + 1) * 4, &state, 4);
    }
    poke64(BASE + lying::POOLS, LIE + 0x600), poke64(LIE + 0x600, first), poke(LIE + 0x608, &size, 4), poke64(LIE + 0x628, LIE + 0x700), poke(LIE + 0x630, &must, 4);
    const uint64_t t = BASE + lying::PARTS;
    poke(t + 0x14, &two, 4), poke64(t + 0x20, LIE + 0x800), poke64(t + 0x30, LIE + 0x900), poke(t + lying::HOLDS, "\0", 1), poke(t + lying::IS_ITEM, "\1", 1);
    const uint16_t numbers[] = {0xFFFF, 0xFFFF, 0, 0xFFFF, 0xFFFF, 0};  // the car holds, the goose is an item
    poke(LIE + 0x800, numbers, sizeof numbers);
    poke64(LIE + 0x900, LIE + 0x6000), poke64(LIE + 0x910, LIE + 0x9000);
    const uint32_t ref = 1 << 22 | 2;
    poke(LIE + 0x6000 + 0x58, &ref, 4);
    lie_in_car(true);
    if (item >= 0) link_goose(item);
}
int goose_item() { return game.add(trunk, 0xA73CBBBA, SPACES[1]); }

int bag(int where, std::vector<std::pair<uint32_t, int64_t>> loot) {
    uint32_t slot = 0;
    for (uint32_t space : SPACES) {  // the first that is free
        const std::vector<int>& kids = game.nodes[where].kids;
        if (where == trunk && !slot && std::none_of(kids.begin(), kids.end(), [&](int k) { return game.nodes[k].slot == space; })) slot = space;
    }
    const int b = game.add(where, BAG, slot);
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
    trunk = game.add(car, 0xD9F82267, SLOT_TRUNK);
    carried = game.add(jason, ITEM_CARRIED, SLOT_CARRIED);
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
    const uint32_t code[] = {0xDF027728, 0xD21B3990};
    game.memory[BASE + ADD_NUMBER_AT] = std::vector<uint8_t>(8), poke(BASE + ADD_NUMBER_AT, code, 8);
    // the prices: cocaine 1000, or 900 at another buyer; two other entries around it
    game.memory[BASE + PRICES_AT] = std::vector<uint8_t>(8), poke64(BASE + PRICES_AT, 0x30000);
    game.memory[0x30000] = std::vector<uint8_t>(0x1000);
    poke64(0x30060, 0x30100), poke64(0x30068, 3);
    const uint32_t keys[] = {5, COKE, 0xFFFFFFFF}, thousand[] = {CASH, 1000}, less[] = {CASH, 900};
    for (int i = 0; i < 3; ++i) poke(0x30100 + i * 0x28, &keys[i], 4);
    poke64(0x30128 + 0x18, 0x30200), poke64(0x30128 + 0x20, 2);
    poke64(0x30210, 0x30300), poke64(0x30218, 1), poke64(0x30240, 0x30310), poke64(0x30248, 1), poke(0x30300, less, 8), poke(0x30310, thousand, 8);
    const Guid id = guid_of(car);
    poke(0x20C00 + CARD_CAR, &id, 16), poke(0x20C00 + CARD_HANDLE, &CAR, 16);
}
int32_t load() { return api = table(), kerosene_addon_init(&api); }
void frame() {
    game.captured = 0, game.list_ours = game.pause_ours = false, game.x_held = 0;
    game.tick(nullptr, 1 / 60.0);
    const auto jobs = std::move(game.jobs);
    game.jobs.clear();
    for (const auto& [fn, user] : jobs) fn(user);
    game.texts.clear(), game.pictures.clear();
    KeroHudFrameV1 f = {};
    f.width = 1920, f.height = 1080, f.scale = 2, f.window_width = 3840, f.window_height = 2160;
    if (game.visible && !game.hud_off) game.hud.draw(nullptr, &f);
}
void run_for(double seconds) { for (double t = 0; t < seconds; t += 1 / 60.0) frame(); }
void press() { game.pressed = true, game.tick(nullptr, 1 / 60.0), game.pressed = false; }
int bags_in(int where) { int n = 0; for (int kid : game.nodes[where].kids) n += game.nodes[kid].item == BAG; return n; }
int64_t units(uint32_t item) { int64_t n = 0; for (const Node& node : game.nodes) if (!node.gone && node.item == item) n += node.quantity; return n; }
std::string prompt() { return game.shown.empty() ? "" : game.shown.begin()->second.first + (game.shown.begin()->second.second ? "" : " (dark)"); }
bool said(const std::string& text) { for (const std::string& n : game.notices) if (n.find(text) != std::string::npos) return true; return false; }
void option(int row, int value) { game.rows[row].value = value, game.rows[row].fn(game.rows[row].user, value); }

// For the screen
bool sees(const std::string& text) { for (const std::string& t : game.texts) if (t.find(text) != std::string::npos) return true; return false; }
void tap(uint32_t button) { game.pad.buttons = button, run_for(0.05), game.pad.buttons = 0, run_for(0.05); }
void type(uint32_t vk) { game.keys = {vk}, run_for(0.05), game.keys.clear(), run_for(0.05); }
void point(float x, float y) { game.mouse.x = x / 1920, game.mouse.y = y / 1080, run_for(0.05); }
void click(uint32_t button = 1) { game.mouse.buttons = button, run_for(0.05), game.mouse.buttons = 0, run_for(0.05); }
void empty_hands() { for (int kid : std::vector<int>(game.nodes[carried].kids)) { for (int loot : game.nodes[kid].kids) game.nodes[loot].gone = true; remove_empty(kid); } }
void open_screen() {
    std::ofstream(folder + "options.txt") << "browse=1\n";
    game.pad.connected = game.pad.in_use = 1;
    CHECK(load() == KEROSENE_OK);
    run_for(3);
    CHECK(prompt() == "" && g->x_ours && game.x_held && game.list_ours);
    tap(KEROSENE_PAD_X);
    CHECK(g->screen.is_open);
}
bool all_back() { return !game.visible && game.hud_on && game.controls && !game.still && game.cams == 0; }

// ViceHook's own drawing, with the game's pictures
void use_pictures() {
    const auto inside = [](float x, float y, float w, float h) { if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 1.001f || y + h > 1.001f) ++game.wrong; };
    static decltype(inside) check = inside;
    screen::Direct& d = screen::direct;
    d.rect = [](float x, float y, float w, float h, uint32_t) { check(x, y, w, h); };
    d.poly = [](const float* xy, int n, uint32_t) { assert(n >= 3 && n <= 64), ++game.shapes; for (int i = 0; i < n * 2; ++i) game.wrong += !(xy[i] > 0 && xy[i] < 1); };
    d.create = [](const char* path) {
        assert(!strncmp(path, "game-picture:#", 14) && strlen(path) == 30);
        if (game.opening < 0) return -1;
        if (game.opening > 0) return --game.opening, -2;
        const int id = int(game.created.size());
        return game.created[id] = path + 14, id;
    };
    d.image = [](int id, float x, float y, float w, float h, float) { check(x, y, w, h), game.pictures.push_back(game.created.at(id)); };
    d.part = [](int id, float sx, float sy, float sw, float sh, float x, float y, float w, float h, float) {
        assert(sx > 0 && sx + sw < 512 && sy == 0 && sh == 256 && std::fabs(sw / sh - w * 3840 / (h * 2160)) < 0.01f), check(x, y, w, h), game.pictures.push_back(game.created.at(id) + " part");
    };
    d.info = [](int id, int* w, int* h, int*, int*) -> BOOL { return assert(game.created.count(id)), *w = 512, *h = 256, TRUE; };
}
bool pictured(const std::string& what) { return std::find(game.pictures.begin(), game.pictures.end(), what) != game.pictures.end(); }

void test(const char* name, const std::function<void()>& f) {
    const int before = failures;
    std::remove((folder + "options.txt").c_str());
    world();
    f();
    CHECK(game.shown.size() <= 1);
    if (g) kerosene_addon_shutdown();
    CHECK(game.shown.empty() && all_back());
    screen::direct = screen::Direct();
    printf("%s  %s\n", failures == before ? "ok" : "FAILED", name);
    ++count;
}

int main(int, char** args) {
    folder = args[2];
    printf("-- the same moves as the VISE version\n");
    std::ifstream file(args[1]);
    std::string line;
    int cases = 0, with_moves = 0, regrouped = 0, different = 0;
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
        Guid first;
        first.v[0] = 1;
        const std::vector<core::Move> together = core::regroup(bags, first, apart);
        in >> moves;
        same = same && in && int(together.size()) == moves;
        for (const core::Move& m : together) {
            long long from, stack, to, units;
            in >> from >> stack >> to >> units;
            same = same && in && from == m.from && stack == m.stack && to == m.to && units == m.n;
        }
        regrouped += moves > 0;
        ++cases, with_moves += p.moves.size() > 0, different += !same;
    }
    printf("%d trunks, %d with something to move, %d with loot to put together, %d different\n", cases, with_moves, regrouped, different);
    CHECK(cases == 6000 && with_moves > 1000 && regrouped > 500 && different == 0);

    printf("-- in the game\n");
    test("sizes: the game's own count, ours only if it does not answer", [] {
        static constexpr uint32_t ACID = 0x1447376B, CASH = 0x661B9048;
        const auto tidy = [](std::map<uint32_t, uint32_t> sizes, int most, bool cash, bool missing) {
            if (g) kerosene_addon_shutdown();
            world();
            game.sizes = sizes, game.most = most;
            if (missing) game.missing.insert(ITEM_HAS_ANY_TAG);
            if (cash) bag(trunk, {{CASH, 60}}), bag(trunk, {{CASH, 60}});
            else bag(trunk, {{ACID, 4}, {COKE, 5}}), bag(trunk, {{ACID, 3}});
            CHECK(load() == KEROSENE_OK);
            run_for(3);
            press(), run_for(6);
            CHECK(units(ACID) == (cash ? 0 : 7) && units(CASH) == (cash ? 120 : 0));
            return bags_in(trunk) == 1;  // else the same loot was only put together
        };
        CHECK(!tidy({}, 99, false, false));
        CHECK(!tidy({}, 99, false, true));
        CHECK(tidy({{ACID, 5000}, {COKE, 12500}}, 99, false, false));
        CHECK(!tidy({{ACID, 5000}, {COKE, 12500}}, 99, false, true));  // nothing is left over from the last save
        CHECK(!tidy({{CASH, 100}}, 99, true, false));  // 99 at most: left alone
        CHECK(tidy({{CASH, 100}}, 2500, true, false));
    });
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
        load(), option(3, 0), option(5, 0), kerosene_addon_shutdown();
        game.rows.clear(), game.language = int(joaat("pt-br"));
        bag(trunk, {{COKE, 1}}), bag(trunk, {{NOTES, 1}});
        load();
        CHECK(game.rows[3].label == "Mostrar \"Nada a organizar\"" && game.rows[3].value == 0 && game.rows[5].value == 0 && game.rows[4].value == 1 && game.rows[1].value == 0);
        run_for(3);
        CHECK(prompt() == "");  // two kinds, kept apart
        option(5, 1), run_for(1);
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
    printf("-- the screen of the bags\n");
    test("X at the open trunk opens it, the game is kept away, B gives everything back", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 6}, {NOTES, 2}});
        open_screen();
        CHECK(sees("BAG 1") && sees("BAGS: 2") && sees("175 595 6") && sees("COCAINE") && !sees("%") && !sees("FULL") && sees("$6,000") && sees("$3,000"));
        CHECK(game.still && game.cams == 1 && !game.hud_on && !game.controls && game.captured == 11 && game.pause_ours && game.list_ours);
        tap(KEROSENE_PAD_B);
        CHECK(!g->screen.is_open && all_back());
        run_for(1);
        CHECK(!game.captured && !game.pause_ours && g->x_ours);
    });
    test("X in the game's own loadout (LB held, slow motion) is the game's", [] {
        bag(trunk, {{COKE, 3}});
        load(), option(1, 1), game.lid = 1, run_for(3);
        CHECK(g->x_ours);
        const auto given = [] { return game.list_ours = false, run_for(0.1), !game.list_ours && !g->x_ours && !g->screen.is_open; };
        game.pad.buttons = KEROSENE_PAD_LB;
        CHECK(given());
        game.scale = 0.1f, game.pad.buttons = KEROSENE_PAD_LB | KEROSENE_PAD_X;
        CHECK(given());
        game.scale = 1, game.pad.buttons = KEROSENE_PAD_X, run_for(1);
        CHECK(!g->screen.is_open);
        game.pad.buttons = 0, game.scale = 0.1f, run_for(0.1), game.keys.insert(VK_SPACE);
        CHECK(given());
        game.keys.clear(), game.scale = 1, run_for(0.1), tap(KEROSENE_PAD_X);
        CHECK(g->screen.is_open);
    });
    test("with an animal or a thing that is no bag in the hands X is the game's", [] {
        bag(trunk, {{COKE, 3}});
        load(), option(1, 1), game.lid = 1, run_for(3);
        const auto given = [] { return run_for(0.5), game.list_ours = false, tap(KEROSENE_PAD_X), run_for(0.3), !game.list_ours && !g->x_ours && !g->screen.is_open && prompt() == ""; };
        CHECK(g->x_ours);
        game.in_hands = 0x7777, game.objects.insert(0x7777), game.animal = true;
        CHECK(given());
        game.on_body.push_back(0x7778), game.objects.insert(0x7778);  // and a bag on the back
        CHECK(given());
        game.bag_first = true;
        CHECK(given());
        game.in_hands = 0, game.list_ours = false, run_for(0.5);  // only the bag
        CHECK(game.list_ours);
        game.in_hands = 0x7777, game.bag_first = false;
        game.on_body.clear(), game.animal = false;  // a thing
        CHECK(given());
        option(2, 1), game.lid = 0, game.animal = true;  // the closed trunk
        CHECK(given());
        game.lid = 1, game.in_hands = 0, run_for(0.5), tap(KEROSENE_PAD_X);
        CHECK(g->screen.is_open);
    });
    test("somebody in the trunk: X is the game's until they are out", [] {
        bag(trunk, {{COKE, 3}});
        load(), option(1, 1), game.lid = 1, run_for(3);
        CHECK(g->x_ours);
        const auto given = [] { return run_for(0.5), game.list_ours = false, tap(KEROSENE_PAD_X), run_for(0.3), !game.list_ours && !g->x_ours && !g->screen.is_open; };
        game.in_hands = PERSON, game.objects.insert(PERSON), game.animal = true;
        CHECK(given());
        game.in_hands = 0, game.person = {0, -1.5f, 0.5f, 0};  // lies in it
        CHECK(given() && g->persons.size() == 1);
        game.in_hands = PERSON;  // out again
        CHECK(given());
        game.in_hands = 0, game.person = {0, -9, 0, 0}, run_for(0.5), tap(KEROSENE_PAD_X);
        CHECK(g->screen.is_open);
        tap(KEROSENE_PAD_B), game.person = {0, -1.5f, 0.5f, 0}, run_for(0.5);
        CHECK(!g->x_ours);
        game.objects.erase(PERSON), run_for(0.5);  // the game removed them
        CHECK(g->x_ours && g->persons.empty());
    });
    test("an animal never counts as a person, and without the native nobody does", [] {
        bag(trunk, {{COKE, 3}});
        game.missing.insert(IS_PED_HUMAN), game.missing.insert(GET_ENTITY_MODEL);
        load(), option(1, 1), game.lid = 1, run_for(3);
        game.in_hands = GOOSE, game.objects.insert(GOOSE), run_for(0.5);
        game.in_hands = PERSON, game.objects.insert(PERSON), game.animal = true, run_for(0.5);
        CHECK(g->persons.empty() && !g->x_ours);
        game.in_hands = 0, run_for(0.5);
        CHECK(g->x_ours);
    });
    test("the game's pictures: bag, loot, signs, an animal's photo", [] {
        use_pictures();
        game.opening = 5;
        bag(trunk, {{COKE, 3}, {NOTES, 2}}), put_goose(goose_item());
        open_screen(), run_for(0.5);
        CHECK(pictured("c3a7c04fceddf9db") && pictured("30e488f5e9557ed0") && game.shapes > 6);
        char photo[17];
        snprintf(photo, sizeof photo, "%016llx", (unsigned long long)pictures::of_animal(0x19C29F14560B5178));
        CHECK(pictures::of_animal(0x19C29F14560B5178) && pictured(std::string(photo) + " part") && !sees("COCAINE") && !game.wrong);
        CHECK(sees("CAPACITY") && sees("NARCOTICS") && sees("JEWELRY") && sees("MARKED BILLS"));
        tap(KEROSENE_PAD_A);
        CHECK(sees("COCAINE") && sees("CAPACITY"));  // the name of the chosen one
        tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_A);
        CHECK(sees("QUANTITY") && !sees("CAPACITY") && !game.wrong);
    });
    test("pictures the game does not have: names in their place", [] {
        use_pictures();
        game.opening = -1;
        bag(trunk, {{COKE, 3}});
        open_screen();
        CHECK(game.pictures.empty() && sees("COCAINE") && sees("NARCOTICS"));
    });
    test("much loot: to the other row and back", [] {
        bag(trunk, {{0xE60D02F5, 1}, {0xC4068DE5, 1}, {0xD298FD10, 1}, {0xBEFB879F, 1}, {0x8F9D8CFA, 1}, {0xED5FEE9F, 1}, {0x446B2FFD, 1}, {0x2344AD8C, 1}, {0x849EFA14, 1}, {0x1447376B, 1}, {0x961EDE90, 1}});
        open_screen(), tap(KEROSENE_PAD_A);
        const auto name = [] { for (const std::string& t : game.texts) if (t.rfind("110 44", 0) == 0) return t.substr(8); return std::string(); };
        const std::string first = name();
        tap(KEROSENE_PAD_DOWN);
        const std::string below = name();
        CHECK(!first.empty() && below != first);
        tap(KEROSENE_PAD_DOWN), tap(KEROSENE_PAD_UP), tap(KEROSENE_PAD_UP);
        CHECK(name() == first);
    });
    test("one bag to stow, or two", [] {
        bag(trunk, {{COKE, 3}});
        open_screen();
        CHECK(sees("STOW BAGS"));
        kerosene_addon_shutdown(), world(), bag(trunk, {{COKE, 3}}), empty_hands(), bag(carried, {{COKE, 1}}), open_screen();
        CHECK(sees("STOW BAG") && !sees("STOW BAGS"));
    });
    test("an animal in the car is shown once, with or without its item", [] {
        const Entity known{0x0706050403020100, 0x0F0E0D0C0B0A0908}, another{0x8899AABBCCDDEEFF, 0x0011223344556677};
        CHECK(lying::hash(known) == 0x91903F30 && lying::hash(another) == 0x80668914);
        bag(trunk, {{COKE, 3}}), put_goose(-1);
        open_screen(), run_for(0.5);
        CHECK(sees("BAGS: 1") && sees("ANIMALS: 1") && sees("ANIMAL"));
        const int item = goose_item();  // read a moment before the game linked it
        run_for(3);
        CHECK(sees("ANIMALS: 1"));
        link_goose(item), run_for(1);
        CHECK(sees("ANIMALS: 1"));
        lie_in_car(false), remove_empty(item), run_for(3);
        CHECK(sees("BAGS: 1") && !sees("ANIMAL"));
    });
    test("an animal's name in the game's own words", [] {
        bag(trunk, {{COKE, 3}}), put_goose(goose_item());
        open_screen();
        label_of = [](uint32_t label, char* out, int cap) { return label == 0xA73CBBBA ? snprintf(out, size_t(cap), "Canada Goose (Pristine)") : 0; };
        run_for(0.5);
        CHECK(sees("CANADA GOOSE") && sees("PRISTINE") && !sees("(PRISTINE"));
        label_of = nullptr;
    });
    test("an animal is handed over: the very one in the car, and its item goes", [] {
        for (int way = 0; way < 4; ++way) {
            if (way) kerosene_addon_shutdown(), world();
            const int item = way == 1 ? -1 : (bag(trunk, {{COKE, 3}}), goose_item());
            if (way == 1) bag(trunk, {{COKE, 3}});
            put_goose(way == 3 ? -1 : item), game.falls = way != 0;
            open_screen(), run_for(0.5);
            if (way == 3) link_goose(item), run_for(0.5);
            tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_X);
            CHECK(!g->screen.is_open);
            run_for(5);
            CHECK(game.given == (way ? 2 : 1) && game.in_hands == GOOSE && game.body_shown == 1);
            CHECK(game.spent == (way == 1 ? 0 : 1) && game.nodes[trunk].kids.size() == 1 && !g->has_taking && !g->x_ours);
            const int again = goose_item();  // stored once more: the game makes a new item
            game.in_hands = 0, lie_in_car(true), run_for(3), tap(KEROSENE_PAD_X), run_for(0.3);
            CHECK(g->screen.is_open && sees("ANIMALS: 1"));  // still linked with the item it had before
            link_goose(again), run_for(0.5);
            CHECK(sees("ANIMALS: 1"));
        }
    });
    test("an animal that does not come into the hands is neither lost nor hidden", [] {
        bag(trunk, {{COKE, 3}}), put_goose(goose_item());
        game.slips = true;
        open_screen(), run_for(0.5), tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_X), run_for(6);
        CHECK(game.given == 5 && !game.spent && game.nodes[trunk].kids.size() == 2 && said("stays in the trunk") && game.body_shown == 0);
        game.slips = false, game.lost = true, run_for(1);
        tap(KEROSENE_PAD_X), run_for(0.3), tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_X), run_for(6);
        CHECK(game.body_shown == 1 && !game.spent);  // it lies on the ground
        lie_in_car(true), run_for(3), tap(KEROSENE_PAD_X), run_for(0.3), tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_X), run_for(0.5);
        CHECK(g->has_taking);
        kerosene_addon_shutdown();
        CHECK(game.body_shown == 1);
    });
    test("no body found: the next X is the game's", [] {
        bag(trunk, {{COKE, 3}}), goose_item();
        open_screen(), run_for(2);
        CHECK(sees("ANIMALS: 1"));
        tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_X), run_for(1);
        CHECK(!game.given && said("game's list") && !g->x_ours && !g->screen.is_open);
        game.ped.y = -20, run_for(1), game.ped.y = -3, run_for(1);
        CHECK(g->x_ours);
    });
    test("X right after loading waits for the bags, the game does not get it", [] {
        bag(trunk, {{COKE, 3}});
        for (int i = 0; i < 3000; ++i) game.add(0, 0x7778);  // much to read
        load(), option(1, 1), game.lid = 1;
        for (int i = 0; i < 300 && !g->x_ours; ++i) frame();
        CHECK(g->x_ours && !g->has_snapshot);
        tap(KEROSENE_PAD_X);
        CHECK(!g->screen.is_open && game.list_ours);
        run_for(8);
        CHECK(g->screen.is_open);
        tap(KEROSENE_PAD_B), run_for(3);
        CHECK(!g->screen.is_open);  // only once
    });
    test("off by default, and only at the open trunk", [] {
        bag(trunk, {{COKE, 3}});
        load(), run_for(3), tap(KEROSENE_PAD_X);
        CHECK(!g->screen.is_open && !game.x_held);
        option(1, 1), game.lid = 0, run_for(1), tap(KEROSENE_PAD_X);
        CHECK(!g->screen.is_open && !game.x_held && prompt() == "");
        option(2, 1), run_for(1);
        CHECK(prompt() == "Trunk bags");
        press(), run_for(0.2);
        CHECK(g->screen.is_open);
    });
    test("a bag nothing more fits into is called full", [] {
        bag(trunk, {{COKE, 8}});
        open_screen();
        CHECK(sees("FULL"));
    });
    test("in order again after every change, still at the same bag and target", [] {
        const int a = bag(trunk, {{COKE, 5}}), c = bag(trunk, {{COKE, 3}}), d = bag(trunk, {{COKE, 2}});
        open_screen();
        const auto in = [](int b) { return game.nodes[game.nodes[b].kids[0]].quantity; };
        tap(KEROSENE_PAD_A), tap(KEROSENE_PAD_A), tap(KEROSENE_PAD_DOWN), tap(KEROSENE_PAD_DOWN);
        for (int i = 0; i < 3; ++i) tap(KEROSENE_PAD_A), run_for(2);  // d passes c on the way
        CHECK(in(a) == 2 && in(c) == 3 && in(d) == 5);
        tap(KEROSENE_PAD_B), tap(KEROSENE_PAD_B);
        std::string all;
        for (const std::string& t : game.texts) all += t + "|";
        CHECK(sees("175 595 2") && all.find(" $5,000|") < all.find(" $3,000|") && all.find(" $3,000|") < all.find(" $2,000|") && sees(" $2,000"));
    });
    test("moving some of the loot into another bag", [] {
        const int a = bag(trunk, {{COKE, 6}}), b = bag(trunk, {{COKE, 1}});
        open_screen();
        tap(KEROSENE_PAD_A), tap(KEROSENE_PAD_A), tap(KEROSENE_PAD_DOWN), tap(KEROSENE_PAD_RIGHT), tap(KEROSENE_PAD_A);
        run_for(2);
        CHECK(game.nodes[game.nodes[a].kids[0]].quantity == 4 && game.nodes[game.nodes[b].kids[0]].quantity == 3 && !g->screen.busy && sees("175 595 4"));
        tap(KEROSENE_PAD_RB); CHECK(sees("4 / 4"));
        tap(KEROSENE_PAD_LB); CHECK(sees("1 / 4"));
        tap(KEROSENE_PAD_B), tap(KEROSENE_PAD_B); CHECK(g->screen.is_open);
        tap(KEROSENE_PAD_B); CHECK(!g->screen.is_open);
    });
    test("taking bags along, two at most, and storing them again", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 5}}), bag(trunk, {{COKE, 8}});
        empty_hands();
        open_screen();
        tap(KEROSENE_PAD_X), run_for(4);
        CHECK(bags_in(trunk) == 2 && bags_in(carried) == 1 && game.on_body.size() == 1 && units(COKE) == 16 && !g->screen.busy);
        CHECK(game.linked[game.on_body[0]] == guid_of(game.nodes[carried].kids[0]));
        tap(KEROSENE_PAD_X), run_for(4);
        CHECK(bags_in(trunk) == 1 && bags_in(carried) == 2 && game.on_body.size() == 2 && !sees("TAKE BAG"));
        tap(KEROSENE_PAD_X), run_for(2);
        CHECK(bags_in(trunk) == 1);
        tap(KEROSENE_PAD_RB), run_for(5);
        CHECK(bags_in(carried) == 0 && game.on_body.empty() && game.objects.empty() && units(COKE) == 16 && said("in the trunk") && !g->screen.busy);
    });
    test("taking some of the loot: into the carried bag, the rest into a new one", [] {
        bag(trunk, {{COKE, 8}});
        empty_hands();
        bag(carried, {{COKE, 6}});
        open_screen();
        tap(KEROSENE_PAD_A), tap(KEROSENE_PAD_A);
        for (int i = 0; i < 3; ++i) tap(KEROSENE_PAD_RIGHT);
        CHECK(sees("4 / 8") && sees("CARRIED BAG + NEW"));
        tap(KEROSENE_PAD_A), run_for(5);
        CHECK(bags_in(carried) == 2 && units(COKE) == 14 && game.nodes[game.nodes[game.nodes[trunk].kids[0]].kids[0]].quantity == 4);
    });
    test("no object: the loot goes back", [] {
        bag(trunk, {{COKE, 3}});
        empty_hands();
        game.no_object = true;
        open_screen();
        tap(KEROSENE_PAD_X), run_for(8);
        CHECK(bags_in(trunk) == 1 && bags_in(carried) == 0 && units(COKE) == 3 && said("could not be made") && !g->screen.busy);
    });
    test("no bag from the game: nothing is moved", [] {
        bag(trunk, {{COKE, 3}});
        empty_hands();
        game.no_bag = true;
        open_screen();
        tap(KEROSENE_PAD_X), run_for(9);
        CHECK(bags_in(trunk) == 1 && game.transfers == 0 && said("could not be taken") && !g->screen.busy);
    });
    test("every space of the trunk is used, in a trunk of 2, 4, 6, 8 or 10", [] {
        for (const auto& [item, room] : std::initializer_list<std::pair<uint32_t, int>>{{0x37055C7C, 2}, {0x53511513, 4}, {0xD9F82267, 6}, {0x151E18AE, 8}, {0xC6986959, 10}, {0x1234, 2}}) {
            game.nodes[trunk].item = item;
            std::vector<Record> inside;
            Record it;
            it.item = item;
            for (int i = 0; i < room; ++i) {
                CHECK(free_space(it, inside) == SPACES[i]);
                Record bag{};
                bag.slot = SPACES[i], inside.push_back(bag);
            }
            CHECK(free_space(it, inside) == 0);
        }
    });
    test("an empty trunk: the carried bags can be stored", [] {
        open_screen();
        CHECK(sees("THE TRUNK IS EMPTY"));
        tap(KEROSENE_PAD_RB), run_for(5);
        CHECK(bags_in(trunk) == 1 && units(COKE) == 2 && sees("BAGS: 1"));
    });
    test("the automatic puts the same loot together too, in one go, and leaves nothing to do at the trunk", [] {
        bag(trunk, {{COKE, 4}, {NOTES, 8}}), bag(trunk, {{COKE, 2}, {NOTES, 7}}), bag(trunk, {{COKE, 1}});
        std::ofstream(folder + "options.txt") << "auto=1\nbrowse=1\nclosed=1\n";
        game.pad.connected = game.pad.in_use = 1;
        load(), run_for(25);
        CHECK(bags_in(trunk) == 2 && units(COKE) == 9 && units(NOTES) == 15);
        for (int b : game.nodes[trunk].kids) {
            int kinds = 0;
            for (int l : game.nodes[b].kids) kinds += !game.nodes[l].gone;
            CHECK(game.nodes[b].gone || kinds == 1);
        }
        const int n = game.transfers;
        run_for(20), tap(KEROSENE_PAD_X);
        CHECK(game.transfers == n && prompt() == "" && !g->screen.is_open && !game.x_held && !game.list_ours);
        // turned off: the screen is back
        option(0, 0), run_for(3), tap(KEROSENE_PAD_X);
        CHECK(g->screen.is_open);
        option(0, 1), run_for(1);
        CHECK(!g->screen.is_open && all_back());
    });
    test("the menu only shows what matters", [] {
        const auto shown = [] { std::string s; for (int i = 0; i < 7; ++i) s += game.hidden.count(int(g->rows[i])) ? '-' : 'x'; return s; };
        load();
        CHECK(shown() == "xx-xxxx");
        option(1, 1); CHECK(shown() == "xxx--xx");
        option(0, 1); CHECK(shown() == "x----xx");
        option(0, 0); CHECK(shown() == "xxx--xx");
        option(1, 0); CHECK(shown() == "xx-xxxx");
    });
    test("tidying on the screen, also only putting the same loot together", [] {
        bag(trunk, {{COKE, 4}, {NOTES, 8}}), bag(trunk, {{COKE, 3}, {NOTES, 7}});
        open_screen();
        CHECK(sees("TIDY BAGS"));
        tap(KEROSENE_PAD_Y), run_for(6);
        CHECK(game.transfers > 0 && units(COKE) == 9 && units(NOTES) == 15 && said("Same loot") && !sees("TIDY BAGS") && !g->screen.busy && game.anims == 0);
    });
    test("keyboard: its names, Esc leaves", [] {
        bag(trunk, {{COKE, 3}});
        std::ofstream(folder + "options.txt") << "browse=1\n";
        load(), run_for(3), type(VK_SPACE);
        CHECK(g->screen.is_open && sees("ESC") && sees("ENTER") && !sees(" LB"));
        type(VK_RETURN); CHECK(sees("CHOOSE"));
        type(VK_ESCAPE); CHECK(g->screen.is_open);
        type(VK_ESCAPE); CHECK(!g->screen.is_open);
    });
    test("mouse: points, clicks, goes back", [] {
        bag(trunk, {{COKE, 6}}), bag(trunk, {{COKE, 1}});
        open_screen();
        point(400, 300); CHECK(sees("175 595 1"));
        click(); CHECK(sees("CHOOSE") && sees("BAG 2"));
        click(2); CHECK(sees("CLOSE") && g->screen.is_open);
        game.mouse.wheel += 120, run_for(0.1);
        click(2); CHECK(!g->screen.is_open);
    });
    test("mouse held by the launcher: what it turns moves the pointer, the camera is put back", [] {
        bag(trunk, {{COKE, 6}}), bag(trunk, {{COKE, 1}});
        open_screen();
        game.heading += 0.8f, run_for(0.05);  // 560 to the left, 240 up
        game.pitch += 0.34f, run_for(0.05);
        CHECK(std::fabs(game.heading - 0.4f) < 0.001f && std::fabs(game.pitch + 0.3f) < 0.001f && sees("175 595 1"));
    });
    test("walking away, the menu, a crash and a reload end it", [] {
        bag(trunk, {{COKE, 3}});
        open_screen();
        game.ped.y = -20, run_for(0.5);
        CHECK(!g->screen.is_open && all_back());
        game.ped.y = -3, run_for(3), tap(KEROSENE_PAD_X); CHECK(g->screen.is_open);
        game.state = KEROSENE_STATE_MENU_OPEN, run_for(0.1); CHECK(!g->screen.is_open && all_back());
        game.state = 0, run_for(3), tap(KEROSENE_PAD_X); CHECK(g->screen.is_open);
        g->in_tick = true, run_for(0.1); CHECK(g->fault && !g->screen.is_open && all_back());
        kerosene_addon_shutdown();
        world(), bag(trunk, {{COKE, 3}}), open_screen();
        kerosene_addon_shutdown(); CHECK(all_back());
    });
    test("turned off in Kerosene's settings: says so and lets go", [] {
        bag(trunk, {{COKE, 3}});
        game.hud_off = true;
        open_screen(), run_for(2);
        CHECK(!g->screen.is_open && all_back() && said("HUD Widgets"));
    });
    test("Portuguese", [] {
        bag(trunk, {{COKE, 3}, {NOTES, 1}});
        game.language = int(joaat("pt-br"));
        open_screen();
        CHECK(sees("BOLSA 1") && sees("COCAÍNA") && sees("CÉDULAS MARCADAS (MÉDIAS)") && sees("SAIR"));
    });
    test("a native of the screen is missing: the rest works", [] {
        bag(trunk, {{COKE, 3}}), bag(trunk, {{COKE, 2}});
        game.missing.insert(TASK_CARRIABLE);
        std::ofstream(folder + "options.txt") << "browse=1\n";
        load(), run_for(3);
        CHECK(prompt() == "Tidy bags");
        press(), run_for(5); CHECK(bags_in(trunk) == 1);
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
