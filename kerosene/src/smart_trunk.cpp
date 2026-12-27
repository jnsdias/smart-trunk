// Smart Trunk for Kerosene (GTA VI 1.0.2.1): the addon version of scripts/smart_trunk.luau.
//
// Behind your car, trunk open or closed, A (Cross) packs the loot in that trunk into as few bags as possible. The prompt
// is dark while there is nothing to tidy. The automatic does the same for all your trunks when you turn it on and
// when the game starts, and for a trunk you put a bag into. Bags you carry are left alone.
//
// Idea: Jonas. Inventory code adapted from Merge Da Bags 1.0.4 by NaveeleaL (MIT), which credits Maxello1's Stash Bag
// addon and Kerosene's inventory.cpp (github.com/ACDevkit/Kerosene, MIT) for the layout of the inventory. See LICENSE.
#define NOMINMAX
#include "kerosene_addon.h"

#include "nativecaller.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>

#include "core.h"
#include "texts.h"

#define ADDON_ID "io.github.jnsdias.smart-trunk"
#define ADDON_NAME "Smart Trunk"
#define ADDON_VERSION "1.1.2"

using core::Bag;
using core::Guid;

namespace {

// ---- Settings that are not in the menu ----
constexpr double PAD_TAP_TIME = 0.5;       // seconds at most from one tap to the next
constexpr double WATCH_EVERY = 2;          // seconds between two looks into the trunks
constexpr double FIRST_LOOK_AFTER = 0.3;   // the prompt has to wait for the first look
constexpr double FIND_CARS_EVERY = 30;     // seconds until the cars are searched again, if none were found
constexpr double TRUNK_CHECK_EVERY = 0.2;  // seconds between two looks at where the player stands
constexpr double BEHIND_FOR = 0.5;         // seconds behind the car before the prompt appears, not when just passing by
constexpr double AFTER_MENU = 0.3;         // the press that closed Kerosene's menu is not meant for the trunk
constexpr double WAIT_AFTER_MOVE = 0.4;    // the game works a transfer off in a queue
constexpr double WAIT_BEFORE_CHECK = 1.5;
constexpr float LID_OPEN = 0.3f;           // of 1; with a big spoiler the lid does not open all the way
// The game's own movement of bending into a trunk and moving things about, repeated while loot is moved
constexpr char GESTURE_DICT[] = "gameplay@interaction_prop@veh_storage@car_sedan@outfit_swap@default@stand@2h@mid";
constexpr uint32_t GESTURE_CLIP = 0x4297EC12;
constexpr double GESTURE_LENGTH = 1.9;
constexpr double GESTURE_MAX = 12;  // seconds, whatever happens
constexpr int READS_PER_TICK = 150;
constexpr int READS_PER_TICK_WATCH = 40;
constexpr int MAX_RECORDS = 40000;
constexpr int MAX_DEPTH = 10;
constexpr uint32_t MAX_STACKS = 64;

// ---- The game's inventory ----
constexpr uint32_t SLOTS_CHARACTER[] = {0xD07C7F8D, 0xDEA71BFA};  // Jason, Lucia
constexpr uint32_t ITEM_CHARACTER = 0x4F31C2D3;
constexpr uint32_t ITEM_WARDROBE = 0x350BCC77;  // thousands of clothes, never searched
constexpr uint32_t ITEM_CARRIED = 0xADD53A2D;
constexpr uint32_t ITEM_CARS = 0x87C367A9;
constexpr uint32_t SLOT_LOOT = 0xE2F17C38;
constexpr uint32_t SLOT_TRUNK = 0x23C538BE;

// ---- Natives, by the names in ViceHook's natives.h ----
enum Native : uint64_t {
    PLAYER_PED_ID = 0x6471F11FF69D8A77,
    IS_PED_ON_FOOT = 0x4C80A64DFE011982,
    DOES_ENTITY_EXIST = 0xD1F0E9882BD42914,
    GET_ENTITY_COORDS = 0x6C660BB25792A0F9,
    GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS = 0x4F1ED7B7E7660CD7,
    INVENTORY_ID_FROM_PED = 0x5C09919CEC2DCB5D,
    INVENTORY_GUID_FROM_ITEM = 0xE7A37576779202C1,
    INVENTORY_GET_ITEM = 0x3B546F7668FF1710,
    INVENTORY_GET_CHILD = 0xD4C7C4BB3265B7A0,
    INVENTORY_TRANSFER_ITEM = 0x7145869C1D7EF209,
    PROMPT_BEGIN = 0xA5AE6BE6FB06821B,
    PROMPT_SET_TYPE = 0x6406DC4E0B5A3BAF,
    PROMPT_SET_ACTION = 0x6B5F7DA74ACAD48B,
    PROMPT_SET_STANDARD_MODE = 0x66888BE43399A986,
    PROMPT_END = 0x5DD527460855D969,
    PROMPT_DELETE = 0xB2EC30A6FF121772,
    // The mod works without these
    PROMPT_SET_ENABLED = 0xC59CF2DE75F04B2F,
    GET_CURRENT_LANGUAGE = 0x397CA033246E825A,
    GET_NUMBER_OF_VEHICLE_DOORS = 0x187C68171888220C,
    GET_VEHICLE_DOOR_ANGLE_RATIO = 0x098A5D55219FEBD4,
    HAS_ANIM_DICT_LOADED = 0xFF64BF35D8009017,
    REQUEST_ANIM_DICT = 0xCDE06B4B579D5D52,
    REMOVE_ANIM_DICT = 0xAC5CC2B9B89CEBAF,
    PLAY_ENTITY_SCRIPTED_ANIM = 0xB818030E885E113A,
    STOP_ANIM_TASK = 0x2BF15FF56800C95E,
};
constexpr Native NEEDED[] = {PLAYER_PED_ID, IS_PED_ON_FOOT, DOES_ENTITY_EXIST, GET_ENTITY_COORDS, GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS,
    INVENTORY_ID_FROM_PED, INVENTORY_GUID_FROM_ITEM, INVENTORY_GET_ITEM, INVENTORY_GET_CHILD, INVENTORY_TRANSFER_ITEM};
constexpr Native NEEDED_FOR_GESTURE[] = {GET_VEHICLE_DOOR_ANGLE_RATIO, HAS_ANIM_DICT_LOADED, REQUEST_ANIM_DICT, REMOVE_ANIM_DICT,
    PLAY_ENTITY_SCRIPTED_ANIM, STOP_ANIM_TASK};

struct Record {
    Guid guid, parent;
    uint32_t item = 0, slot = 0, kids = 0;
    int64_t quantity = 0;
};

enum class Mode { WATCH, AUTO, CHECK };  // a look into the trunks, one before tidying, one after it
struct Level {
    Record r;
    uint32_t next = 0;
    int depth = 0;
    bool cars = false, bag = false;
};
struct Found {
    Guid guid;
    int depth;
};
struct Job {  // a search through the inventory
    Mode mode;
    bool all_trunks = false;
    std::set<Guid> places;
    int inv = 0;
    std::vector<Level> stack;
    bool whole = false;
    std::vector<Found> cars;
    std::map<Guid, Guid> trunks;
    std::vector<Bag> found;
    int read = 0;
};
struct Work {  // moves to be sent, then the check
    int inv;
    std::vector<Bag> bags;
    core::Plan plan;
    core::Totals totals;
    size_t next = 0;
    double wait = 0;
    bool stopped = false, checked_twice = false;
};
struct Card {
    Entity car;
    Guid id;
};

struct Options {
    bool automatic = false, nothing = true, mix = true, movement = true, shortcut = true;
};
struct OptionRow {
    const char* key;
    bool Options::*value;
    const char *Texts::*label, *Texts::*description;
};
constexpr OptionRow ROWS[] = {
    {"auto", &Options::automatic, &Texts::automatic, &Texts::automatic_desc},
    {"nothing", &Options::nothing, &Texts::nothing, &Texts::nothing_desc},
    {"mix", &Options::mix, &Texts::mix, &Texts::mix_desc},
    {"movement", &Options::movement, &Texts::movement, &Texts::movement_desc},
    {"shortcut", &Options::shortcut, &Texts::shortcut, &Texts::shortcut_desc},
};

// Everything that starts anew when the addon is switched off and on again
struct Mod {
    const KeroseneApiV1* api = nullptr;
    const Texts* t = &ENGLISH;
    Options options;
    KeroItem auto_row = 0;

    bool fault = false;  // something is wrong with the game's inventory: the mod stays off until it is reloaded
    bool in_tick = false;
    bool gesture_ok = true, prompt_ok = true;

    bool has_job = false, has_work = false;
    Job job;
    Work work;
    std::vector<Found> cars;  // where the cars are in the inventory, so that a look into the trunks does not search everything
    bool cars_known = false;
    int last_inv = 0;
    core::Watcher watcher;
    double watch_timer = 0;
    bool tidy_trunks = false;  // the automatic was just turned on: all trunks are due once

    bool has_snapshot = false;  // the bags as last seen
    std::vector<Bag> snapshot;
    std::map<Guid, Guid> trunks;    // all trunks of the player's cars that are out, also empty ones -> the car they are in
    std::map<Guid, bool> untidy;    // trunks of the snapshot already worked out
    std::vector<Card> cards;        // the current cars of both characters as the game knows them
    Entity car;                     // the car the player stands behind, or else the one last there
    Guid car_id;
    Entity doors_car;
    bool doors = true;

    int prompt = 0;
    Guid prompt_place;
    const char* prompt_text = nullptr;
    bool prompt_bright = false;
    int prompt_tries = 0;
    bool own_prompt = false;  // ViceHook cannot make one here
    double prompt_timer = 0, behind_for = 0, menu_closed_for = 0;
    bool at_trunk = false;
    std::string last_reason;

    bool gesture = false;  // the player's character is going through the trunk
    Entity gesture_ped;
    double gesture_time = 0, gesture_finish = 0;

    double tap_left = 0;  // time left for the second tap of the shortcut
};
Mod* g = nullptr;

void log(const char* format, ...) {
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    g->api->log(g->api->context, KEROSENE_LOG_INFO, text);
}

std::string hex(const Guid& id) {
    char text[40];
    snprintf(text, sizeof text, "%08X-%08X-%08X-%08X", id.v[0], id.v[1], id.v[2], id.v[3]);
    return text;
}

// A notice of the game itself. The game cuts it after two short lines, so a longer text gets several.
void say(const std::string& text) {
    log("%s", text.c_str());
    std::vector<std::string> parts(1);
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find(' ', at);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(at, end - at);
        std::string& last = parts.back();
        int letters = 0;  // not bytes
        for (char c : last + word) letters += (c & 0xC0) != 0x80;
        if (last.empty()) last = word;
        else if (letters > 50) parts.push_back(word);
        else last += " " + word;
        at = end + 1;
    }
    const KeroseneApiV1* api = g->api;
    for (const std::string& part : parts) {
        KeroGameOptionsV1 o = {};
        o.size = sizeof o;
        o.seconds = 6;
        o.look = KEROSENE_GAME_LOOK_TOAST;
        if (api->game_show(api->context, KEROSENE_GAME_NOTICE, part.c_str(), &o) == KEROSENE_OK) continue;
        o.look = KEROSENE_GAME_LOOK_TIP;
        if (api->game_show(api->context, KEROSENE_GAME_NOTICE, part.c_str(), &o) != KEROSENE_OK) api->notify(api->context, part.c_str());
    }
}

std::string text(const char* format, ...) {
    char out[256];
    va_list args;
    va_start(args, format);
    vsnprintf(out, sizeof out, format, args);
    va_end(args);
    return out;
}

void disable(const char* reason) {
    if (g->fault) return;
    g->fault = true;
    g->has_job = g->has_work = false;
    log("disabled: %s", reason);
    say(g->t->fault);
}

// ---- Calling the game -----------------------------------------------------------------------------------------------

template <typename... A>
bool yes(Native native, A... args) { return (vh::invoke<uint64_t>(native, args...) & 0xFF) != 0; }

bool valid(const Entity& e) { return e.valid() && yes(DOES_ENTITY_EXIST, e); }

uint32_t joaat(const char* name) {
    uint32_t h = 0;
    for (; *name; ++name) {
        h += uint8_t(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

struct alignas(16) Buffer {
    uint8_t b[256] = {};
    uint32_t u32(int at) const {
        uint32_t v;
        memcpy(&v, b + at, 4);
        return v;
    }
    Guid guid(int at) const {
        Guid id;
        memcpy(id.v, b + at, 16);
        return id;
    }
};
struct alignas(16) GuidBuffer {
    Guid id;
    uint64_t rest[2] = {};
    explicit GuidBuffer(const Guid& from = {}) : id(from) {}
};

// Record: 0x00 GUID, 0x10 item, 0x14 parent GUID, 0x24 slot, 0x30 quantity (64 bit), 0x38 children
Record parse(const Buffer& b) {
    Record r;
    r.guid = b.guid(0);
    r.item = b.u32(0x10);
    r.parent = b.guid(0x14);
    r.slot = b.u32(0x24);
    memcpy(&r.quantity, b.b + 0x30, 8);
    r.kids = std::min(b.u32(0x38), 8192u);
    return r;
}

bool read_record(int inv, const Guid& id, Record& out) {
    GuidBuffer guid(id);
    Buffer b;
    if (!yes(INVENTORY_GET_ITEM, inv, &guid, &b, 0)) return false;
    out = parse(b);
    return true;
}

bool read_child(int inv, const Guid& id, uint32_t index, Record& out) {
    GuidBuffer guid(id);
    Buffer b;
    if (!yes(INVENTORY_GET_CHILD, inv, &guid, int(index), &b) || b.guid(0).empty()) return false;
    out = parse(b);
    return true;
}

// ---- Search ---------------------------------------------------------------------------------------------------------

int current_inventory() {  // 0 if there is none
    const Entity ped = vh::invoke<Entity>(PLAYER_PED_ID);
    if (!ped.valid()) return 0;
    const int inv = vh::invoke<int>(INVENTORY_ID_FROM_PED, ped);
    return inv == -1 ? 0 : inv;
}

bool find_root(int inv, Record& root) {
    bool found = false;
    for (uint32_t slot : SLOTS_CHARACTER) {
        GuidBuffer none, out;
        if (!found && yes(INVENTORY_GUID_FROM_ITEM, inv, &none, ITEM_CHARACTER, slot, &out) && !out.id.empty())
            found = read_record(inv, out.id, root);
    }
    for (int i = 0; found && i < 16 && !root.parent.empty(); ++i) {
        const Guid parent = root.parent;
        found = read_record(inv, parent, root);
    }
    return found;
}

// Starts at the cars found earlier, or nothing if they are not there any more
std::vector<Level> cars_stack(int inv) {
    std::vector<Level> stack;
    for (const Found& car : g->cars) {
        Level level;
        if (!read_record(inv, car.guid, level.r) || level.r.item != ITEM_CARS) return {};
        level.depth = car.depth;
        level.cars = true;
        stack.push_back(level);
    }
    return stack;
}

bool start(Mode mode, bool all_trunks = false, const std::set<Guid>& places = {}) {
    if (g->fault) return false;
    const int inv = current_inventory();
    if (inv != g->last_inv) {  // loading screen, other save or other character
        g->last_inv = inv;
        g->cars_known = g->has_snapshot = false;
        g->cars.clear();
        g->watcher.reset();
    }
    if (!inv) return false;
    Job job;
    job.mode = mode;
    job.all_trunks = all_trunks;
    job.places = places;
    job.inv = inv;
    if (mode == Mode::WATCH) job.stack = cars_stack(inv);
    job.whole = job.stack.empty();
    if (job.whole) {
        Level root;
        if (!find_root(inv, root.r)) {
            if (mode != Mode::WATCH) say(g->t->failed);
            return false;
        }
        job.stack.push_back(root);
    }
    g->job = std::move(job);
    g->has_job = true;
    return true;
}

bool read_bag(int inv, const Record& r, bool trunk, Bag& bag) {
    bag.id = r.guid;
    bag.place = r.parent;
    bag.item = r.item;
    bag.trunk = trunk;
    bag.partial = r.kids > MAX_STACKS;
    for (uint32_t i = 0; i < std::min(r.kids, MAX_STACKS); ++i) {
        Record loot;
        if (!read_child(inv, r.guid, i, loot) || loot.slot != SLOT_LOOT) continue;
        // Loot that does not name its own bag as parent means that a patch changed the records, and then nothing in
        // them can be trusted.
        if (loot.parent != r.guid) {
            disable("the inventory looks different from GTA VI 1.0.2.1, was the game updated?");
            return false;
        }
        bag.stacks.push_back({loot.guid, loot.item, loot.quantity});
    }
    return true;
}

void check(const std::vector<Bag>& found) {
    Work& w = g->work;
    const core::Totals now = core::totals(found);
    if (now != w.totals && !w.checked_twice) {  // the game may still be working off the last transfer
        w.checked_twice = true;
        w.wait = WAIT_BEFORE_CHECK;
        return;
    }
    g->has_work = false;
    g->watcher.accept(found);
    if (now != w.totals) {
        for (const auto& [item, n] : w.totals) {
            const auto at = now.find(item);
            const long long left = at == now.end() ? 0 : at->second;
            if (left != n) log("%s: %lld before, %lld now", core::name_of(item).c_str(), (long long)n, left);
        }
        say(g->t->changed);
        return;
    }
    const int freed = int(w.bags.size()) - int(found.size());
    if (w.stopped) say(g->t->stopped);
    else if (!w.plan.unknown.empty()) say(text(g->t->partial, freed, w.plan.unknown.c_str()));
    else say(text(g->t->merged, freed));
}

void make_plan(Job& done) {
    if (done.all_trunks)
        for (const Bag& b : done.found)
            if (b.trunk) done.places.insert(b.place);
    core::Plan plan = core::plan(done.found, &done.places, !g->options.mix);
    if (plan.moves.empty()) {
        g->watcher.accept(done.found);
        log("trunk checked, nothing to move%s%s", plan.unknown.empty() ? "" : ", size unknown: ", plan.unknown.c_str());
        return;
    }
    Work w;
    w.inv = done.inv;
    w.totals = core::totals(done.found);
    w.bags = done.found;
    w.plan = std::move(plan);
    g->work = std::move(w);
    g->has_work = true;
}

void set_auto(bool on);

void finish() {
    Job done = std::move(g->job);
    g->has_job = false;
    if (done.read >= MAX_RECORDS) {
        g->has_work = false;
        if (done.mode == Mode::WATCH) set_auto(false);  // would fail every time
        say(g->t->failed);
        return;
    }
    if (done.whole) {
        g->cars = done.cars;
        g->cars_known = true;
    }
    g->snapshot = done.found;
    g->has_snapshot = true;
    g->trunks = done.trunks;
    g->untidy.clear();
    if (done.mode == Mode::WATCH) {
        const std::set<Guid> places = g->watcher.observe(done.found);
        if (!places.empty() && g->options.automatic) start(Mode::AUTO, false, places);
    } else if (done.mode == Mode::CHECK) {
        check(done.found);
    } else {
        make_plan(done);
    }
}

void step() {
    Job& job = g->job;
    for (int i = job.mode == Mode::WATCH ? READS_PER_TICK_WATCH : READS_PER_TICK; i > 0; --i) {
        if (job.stack.empty() || job.read >= MAX_RECORDS) {
            finish();
            return;
        }
        Level& top = job.stack.back();
        if (top.next >= top.r.kids) {
            job.stack.pop_back();
            continue;
        }
        Record child;
        const bool found = read_child(job.inv, top.r.guid, top.next, child);
        ++top.next;
        ++job.read;
        if (!found) continue;
        if (child.slot == SLOT_LOOT && top.bag) {
            Bag bag;
            if (!read_bag(job.inv, top.r, top.cars, bag)) return;
            job.found.push_back(std::move(bag));
            job.stack.pop_back();
            continue;
        }
        if (top.cars && child.slot == SLOT_TRUNK) job.trunks[child.guid] = top.r.guid;
        if (child.item == ITEM_CARS && !top.cars) job.cars.push_back({child.guid, top.depth + 1});
        if (child.kids > 0 && top.depth < MAX_DEPTH && child.item != ITEM_WARDROBE) {
            Level below;
            below.r = child;
            below.depth = top.depth + 1;
            below.cars = top.cars || child.item == ITEM_CARS;
            below.bag = top.cars || top.r.item == ITEM_CARRIED;
            job.stack.push_back(below);  // top is gone after this
        }
    }
}

// ---- Moving ---------------------------------------------------------------------------------------------------------

bool send(const Work& w, const core::Move& m) {
    const Bag &from = w.bags[m.from], &to = w.bags[m.to];
    const core::Stack& loot = from.stacks[m.stack];
    // Look again right before the call: both records must still be what the search saw.
    if (current_inventory() != w.inv) {
        log("another character or save, rest skipped");
        return false;
    }
    Record now, target;
    if (!read_record(w.inv, loot.guid, now) || !read_record(w.inv, to.id, target) || now.item != loot.item || now.slot != SLOT_LOOT ||
        now.quantity < m.n || now.parent != from.id || target.item != to.item || target.parent != to.place) {
        log("the bags changed in between, rest skipped");
        return false;
    }
    // (from inventory, to inventory, loot GUID, quantity, target bag GUID, slot, 16 bytes result)
    GuidBuffer what(loot.guid), where(to.id), out;
    const bool ok = yes(INVENTORY_TRANSFER_ITEM, w.inv, w.inv, &what, m.n, &where, SLOT_LOOT, &out);
    log("MOVE %lldx %s from %s to %s: %s", (long long)m.n, core::name_of(loot.item).c_str(), hex(from.id).c_str(), hex(to.id).c_str(), ok ? "ok" : "refused");
    return ok;
}

// One transfer at a time, then a new search that compares the loot with what was there before.
void work_off(double dt) {
    Work& w = g->work;
    w.wait -= dt;
    if (w.wait > 0) return;
    if (w.next < w.plan.moves.size() && !w.stopped) {
        w.stopped = !send(w, w.plan.moves[w.next]);
        ++w.next;
        w.wait = w.stopped || w.next >= w.plan.moves.size() ? WAIT_BEFORE_CHECK : WAIT_AFTER_MOVE;
        return;
    }
    if (!start(Mode::CHECK)) {
        g->has_work = false;
        if (!g->last_inv) say(g->t->failed);  // else start() has said it
    }
}

// ---- The movement at the trunk --------------------------------------------------------------------------------------

void gesture_stop() {
    if (!g->gesture) return;
    g->gesture = false;
    if (valid(g->gesture_ped)) vh::invoke<void>(STOP_ANIM_TASK, g->gesture_ped, joaat(GESTURE_DICT), GESTURE_CLIP, 0.3f);
}

bool gesture_loaded() { return yes(HAS_ANIM_DICT_LOADED, joaat(GESTURE_DICT)); }

// Has to be asked for some time before it is needed
void gesture_load() {
    if (g->options.movement && g->gesture_ok && !gesture_loaded()) vh::invoke<void>(REQUEST_ANIM_DICT, joaat(GESTURE_DICT));
}

Vector3 at_offset(const Entity& e, float x, float y, float z) {
    return vh::invoke<Vector3>(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS, e, Vector3{x, y, z, 0});
}

// Only at an open trunk and facing the car: nobody rummages through a closed lid or the air.
void gesture_start() {
    if (!g->options.movement || !g->gesture_ok || g->gesture) return;
    const Entity ped = vh::invoke<Entity>(PLAYER_PED_ID);
    if (!valid(ped) || !valid(g->car)) return;
    const float lid = vh::invoke<float>(GET_VEHICLE_DOOR_ANGLE_RATIO, g->car, 5);
    log("trunk open: %.2f", lid);
    if (!(lid >= LID_OPEN)) return;
    const Vector3 p = vh::invoke<Vector3>(GET_ENTITY_COORDS, ped, 1), f = at_offset(ped, 0, 1, 0), c = at_offset(g->car, 0, 0, 0);
    const float dx = c.x - p.x, dy = c.y - p.y;
    if ((f.x - p.x) * dx + (f.y - p.y) * dy < 0.6f * std::sqrt(dx * dx + dy * dy)) {  // more than about 50 degrees off
        log("no movement: not facing the car");
        return;
    }
    if (!gesture_loaded()) {
        log("no movement: not loaded");
        return;
    }
    // What PLAY_ENTITY_SCRIPTED_ANIM reads, filled as VISE does it (MIT, plugins/luau/src/anim_runtime.hpp). With the flags
    // ViceHook's vh.anim.play adds at 0x40 and 0x48, only the arms move and the body stays upright.
    alignas(16) uint8_t b[0x90] = {};
    const auto put = [&](int at, const auto& v) { memcpy(b + at, &v, sizeof v); };
    put(0x08, joaat(GESTURE_DICT));
    put(0x0C, GESTURE_CLIP);
    put(0x14, 1.f);          // speed
    put(0x18, 1.f);          // weight
    put(0x20, 0.25f);        // seconds to blend in
    put(0x24, 0.3f);         // and out
    put(0x28, int32_t(-1));  // no time limit
    put(0x38, uint64_t(1));  // repeat
    put(0x50, -1.f);
    vh::invoke<void>(PLAY_ENTITY_SCRIPTED_ANIM, ped, &b[0]);
    g->gesture = true;
    g->gesture_ped = ped;
    g->gesture_time = g->gesture_finish = 0;
    log("movement started");
}

bool working() { return g->has_work || (g->has_job && g->job.mode != Mode::WATCH); }

// Ends with the work, but not in the middle of a movement. Walking away, an error or a new character ends it at once.
void gesture_update(double dt) {
    if (!g->gesture) return;
    g->gesture_time += dt;
    if (!working() && !g->gesture_finish) g->gesture_finish = std::max(std::ceil(g->gesture_time / GESTURE_LENGTH), 1.0) * GESTURE_LENGTH;
    if (g->fault || !g->at_trunk || g->gesture_time >= std::min(g->gesture_finish ? g->gesture_finish : GESTURE_MAX, GESTURE_MAX)) {
        log("movement over after %.1f s", g->gesture_time);
        gesture_stop();
    }
}

// ---- The current cars -----------------------------------------------------------------------------------------------
// The game's own cards of them, one per character, the ones its Scooter Bros app shows. Each names the car in the world
// and its number in the inventory. Only read, with ViceHook's checked reads, and only in the version of the game the
// places below are from. Everything read is checked again.

constexpr uint32_t IMAGE_SIZE = 0xB06D000, IMAGE_TIME = 0x6AF783D4;  // of 1.0.2.1
constexpr uint32_t IMAGE_EXTRA = 0x4000000;  // launchers that convert the game (LMB 0.9) add sections behind its own
constexpr uint64_t CARDS_AT = 0x98C17E0, CARDS_WAY[] = {0x28, 0x58, 0x18, 0x10};
// The way ends at a table: its size and room at 0x08 (32 bit each), then entries of a key, the key again with another
// top bit, and the card. The game moves the table when it grows.
constexpr uint32_t TABLE_FIRST = 0x28, TABLE_ENTRY = 0x18, TABLE_CARD = 0x10, TABLE_MOST = 64;
constexpr int CARD_CAR = 0xB8, CARD_HANDLE = 0xF8;
constexpr int CARDS_PER_TICK = 16;

struct Reader {
    uint64_t base = 0;
    bool dead = false;
    double wait = 0;
    std::vector<uint64_t> todo;
    std::vector<Card> found;
    std::string said;
} reader;

bool read(uint64_t address, void* out, size_t size) {
    return address >= 0x10000 && address < 1ull << 47 && memRead(reinterpret_cast<const void*>(address), out, size);
}

bool is_image(uint64_t address) {
    uint8_t dos[0x40], pe[0x54];
    uint32_t at, magic, time, size;
    if (!read(address, dos, sizeof dos) || dos[0] != 'M' || dos[1] != 'Z') return false;
    memcpy(&at, dos + 0x3C, 4);
    if (!read(address + at, pe, sizeof pe)) return false;
    memcpy(&magic, pe, 4);
    memcpy(&time, pe + 8, 4);
    memcpy(&size, pe + 0x50, 4);
    if (magic == 0x4550 && time == IMAGE_TIME && size >= IMAGE_SIZE && size - IMAGE_SIZE <= IMAGE_EXTRA) return true;
    log("game image: time %08X, size %X", time, size);
    return false;
}

bool table_of_cards(uint64_t address, std::vector<uint64_t>& list) {
    uint32_t head[4];
    if (!read(address, head, sizeof head)) return false;
    const uint32_t n = std::max(head[2], head[3]);
    if (n == 0 || n > TABLE_MOST) return false;
    std::vector<uint8_t> b(TABLE_FIRST + n * TABLE_ENTRY);
    if (!read(address, b.data(), b.size())) return false;
    int keys = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* entry = b.data() + TABLE_FIRST + i * TABLE_ENTRY;
        uint32_t key, again;
        uint64_t card;
        memcpy(&key, entry, 4), memcpy(&again, entry + 8, 4), memcpy(&card, entry + TABLE_CARD, 8);
        if ((key & 0x7FFFFFFF) == 0 || (key & 0x7FFFFFFF) != (again & 0x7FFFFFFF)) continue;
        ++keys;
        if (card >= 0x10000 && card < 1ull << 47 && card % 8 == 0 && std::find(list.begin(), list.end(), card) == list.end())
            list.push_back(card);
    }
    return keys > 0;
}

void read_cards(double dt) {
    reader.wait -= dt;
    if (reader.dead || reader.wait > 0) return;
    if (!reader.base) {
        reader.base = reinterpret_cast<uint64_t>(getGameBase());
        if (!is_image(reader.base)) {
            reader.dead = true;
            log("other version of the game: no prompt at the trunk, only the automatic works");
            return;
        }
    }
    if (reader.todo.empty()) {
        uint64_t p = 0;
        bool ok = read(reader.base + CARDS_AT, &p, 8);
        for (uint64_t way : CARDS_WAY) ok = ok && p && read(p + way, &p, 8);
        if (!ok || !p || !table_of_cards(p, reader.todo)) {  // also while a save is loading
            g->cards.clear();
            reader.wait = 1;
            return;
        }
        reader.found.clear();
    }
    for (int i = 0; i < CARDS_PER_TICK && !reader.todo.empty(); ++i) {
        const uint64_t at = reader.todo.back();
        reader.todo.pop_back();
        uint8_t b[CARD_HANDLE + 16];
        Card card;
        if (!read(at, b, sizeof b)) continue;
        memcpy(card.id.v, b + CARD_CAR, 16);
        memcpy(&card.car, b + CARD_HANDLE, 16);
        if (card.id.v[0] == 0x80000000 && card.id.v[1] == 0 && valid(card.car)) reader.found.push_back(card);
    }
    if (!reader.todo.empty()) return;
    std::set<std::string> names;
    for (const Card& c : reader.found) names.insert(hex(c.id).substr(18));
    std::string all;
    for (const std::string& name : names) all += (all.empty() ? "" : ", ") + name;
    if (all.empty()) all = "none";
    if (all != reader.said) log("current cars: %s", all.c_str());
    reader.said = all;
    g->cards = reader.found;
    reader.wait = 1;
}

// ---- The prompt at the trunk ----------------------------------------------------------------------------------------

// ViceHook 0.33 to 0.35 make no prompt under larp-more-better: that one replaces the game's lock at 0x4B40 by a faster
// one, and ViceHook then no longer recognizes it. So the same prompt is made here, the way ViceHook and VISE (MIT,
// core/src/game_ui.cpp) do it. Only in 1.0.2.1, and only if everything that is called looks as expected.
constexpr uint32_t LOCK = 0x4B40, UNLOCK = 0x4D9DAB0, LOCK_OBJECT = 0xAAD44E0, PROMPT_LOOKUP = 0x29E8D30, PROMPT_SET_TEXT = 0x508D30;

void* in_game(uint32_t place) { return reinterpret_cast<void*>(reader.base + place); }
void* (*locate)(uint32_t place) = in_game;

template <size_t N>
bool looks_like(uint32_t place, const uint8_t (&expected)[N]) {
    uint8_t b[N];
    return read(reader.base + place, b, N) && !memcmp(b, expected, N);
}

bool label_functions_known() {
    static const uint8_t lock[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28}, jump[] = {0xE9}, rest[] = {0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19},
                         unlock[] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8}, lookup[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8},
                         set_text[] = {0x48, 0x85, 0xC9, 0x74, 0x12, 0x4D, 0x85, 0xC0, 0x75, 0x05, 0xE9};
    return (looks_like(LOCK, lock) || looks_like(LOCK, jump)) && looks_like(LOCK + 12, rest) && looks_like(UNLOCK, unlock) &&
           looks_like(PROMPT_LOOKUP, lookup) && looks_like(PROMPT_SET_TEXT, set_text);
}

int make_prompt(const char* label) {
    if (!g->own_prompt) {
        if (const int prompt = hudPrompt(label)) return prompt;
        if (!label_functions_known()) return 0;
        g->own_prompt = true;
        log("ViceHook makes no prompt here, making our own");
    }
    const int prompt = vh::invoke<int>(PROMPT_BEGIN);
    if (!prompt) return 0;
    vh::invoke<void>(PROMPT_SET_TYPE, prompt, 7);  // these two: no input test, shows anywhere
    vh::invoke<void>(PROMPT_SET_TYPE, prompt, 17);
    vh::invoke<void>(PROMPT_SET_ACTION, prompt, joaat("input_context_a"));
    vh::invoke<void>(PROMPT_SET_STANDARD_MODE, prompt, 0);
    void* const lock = locate(LOCK_OBJECT);
    reinterpret_cast<void (*)(void*)>(locate(LOCK))(lock);
    void* const found = reinterpret_cast<void* (*)(int32_t)>(locate(PROMPT_LOOKUP))(prompt);
    if (found) reinterpret_cast<void (*)(void*, uint32_t, const char*)>(locate(PROMPT_SET_TEXT))(found, 0, label);
    reinterpret_cast<void (*)(void*)>(locate(UNLOCK))(lock);
    if (!found) {
        vh::invoke<void>(PROMPT_DELETE, prompt);
        return 0;
    }
    vh::invoke<void>(PROMPT_END, prompt);
    return prompt;
}

void hide_prompt() {
    if (g->prompt) hudPromptDelete(g->prompt);
    g->prompt = 0;
}

// Why there is a prompt or not, in the log whenever it changes
void reason(const std::string& why) {
    if (why != g->last_reason) log("prompt: %s", why.c_str());
    g->last_reason = why;
}

void set_bright(bool bright) {
    if (!g->prompt || g->prompt_bright == bright) return;
    g->prompt_bright = bright;
    vh::invoke<void>(PROMPT_SET_ENABLED, g->prompt, bright);
}

void darken() {
    if (g->options.nothing) set_bright(false);
    else hide_prompt();
}

// Is the player on foot right behind the car?
bool behind(const Entity& ped, const Entity& car) {
    const Vector3 p = vh::invoke<Vector3>(GET_ENTITY_COORDS, ped, 1), c = at_offset(car, 0, 0, 0), b = at_offset(car, 0, -1, 0);
    const float dx = p.x - c.x, dy = p.y - c.y, bx = b.x - c.x, by = b.y - c.y;
    const float back = dx * bx + dy * by, side = std::fabs(dx * by - dy * bx);
    return back > 1.5f && back < 4.5f && side < 1.3f && std::fabs(p.z - c.z) < 2;
}

// The car the player stands behind on foot. Only current cars: VEHICLE::GET_CLOSEST_VEHICLE crashed the game (it fails
// while a car is being loaded).
const Card* car_ahead(const Entity& ped) {
    if (!yes(IS_PED_ON_FOOT, ped)) return nullptr;
    for (const Card& c : g->cards)
        if (valid(c.car) && behind(ped, c.car)) return &c;
    return nullptr;
}

// Asked several times a second, but only worked out again after a new look at the bags
bool untidy(const Guid& place) {
    const auto known = g->untidy.find(place);
    if (known != g->untidy.end()) return known->second;
    const std::set<Guid> places = {place};
    return g->untidy[place] = !core::plan(g->snapshot, &places, !g->options.mix).moves.empty();
}

// Motorcycles and the like have no doors.
bool has_doors() {
    if (g->doors_car != g->car) {
        g->doors_car = g->car;
        g->doors = !nativeExists(GET_NUMBER_OF_VEHICLE_DOORS) || vh::invoke<int>(GET_NUMBER_OF_VEHICLE_DOORS, g->car) > 0;
    }
    return g->doors;
}

void describe(const Guid& place) {
    for (const Bag& bag : g->snapshot) {
        if (bag.place != place) continue;
        std::string loot;
        for (const core::Stack& s : bag.stacks) loot += (loot.empty() ? "" : ", ") + std::to_string(s.quantity) + "x " + core::name_of(s.item);
        const double fill = core::fill_of(bag);
        log("  %s: %s", fill < 0 ? "?" : text("%.0f %%", fill * 100).c_str(), loot.c_str());
    }
}

void update_prompt(double dt) {
    if (!g->prompt_ok || g->fault || reader.dead) return;
    const bool menu = (g->api->get_state(g->api->context) & KEROSENE_STATE_MENU_OPEN) != 0;
    g->menu_closed_for = menu ? 0 : g->menu_closed_for + dt;
    if (g->prompt) {
        const bool pressed = hudPromptPressed(g->prompt);
        if (!hudPromptShown(g->prompt)) {  // the game drops prompts, for example after loading
            g->prompt = 0;
        } else if (pressed && g->prompt_bright && g->menu_closed_for >= AFTER_MENU) {
            const Guid place = g->prompt_place;
            darken();
            if (!working()) {
                g->has_job = false;
                if (start(Mode::AUTO, false, {place})) gesture_start();
            }
            return;
        }
    }
    g->prompt_timer += dt;
    if (g->prompt_timer < TRUNK_CHECK_EVERY) return;
    const double passed = g->prompt_timer;
    g->prompt_timer = 0;
    const Entity ped = vh::invoke<Entity>(PLAYER_PED_ID);
    if (!valid(ped)) {
        g->at_trunk = false;
        g->behind_for = 0;
        hide_prompt();
        return;
    }
    const Card* ahead = car_ahead(ped);
    bool was = g->at_trunk;
    if (ahead && (ahead->car != g->car || ahead->id != g->car_id)) {
        g->car = ahead->car;
        g->car_id = ahead->id;
        was = false;
        g->behind_for = 0;
        hide_prompt();
    }
    g->at_trunk = ahead != nullptr;
    if (g->at_trunk && !was && !(g->cars_known && g->cars.empty())) g->watch_timer = WATCH_EVERY;  // a car may just have come out of the garage
    g->behind_for = g->at_trunk ? g->behind_for + passed : 0;
    if (g->behind_for < BEHIND_FOR) {
        if (!g->at_trunk) reason("not behind the car");
        hide_prompt();
        return;
    }
    if (working()) {
        darken();
        return;
    }
    if (!g->has_snapshot || !has_doors()) {
        reason(g->has_snapshot ? "no doors, no trunk" : "bags not read yet");
        hide_prompt();
        return;
    }
    const auto place = std::find_if(g->trunks.begin(), g->trunks.end(), [](const auto& t) { return t.second == g->car_id; });
    if (place == g->trunks.end()) {
        reason("hidden, trunk of this car not found");
        hide_prompt();
        return;
    }
    const bool bright = untidy(place->first);
    if (bright) {
        gesture_load();
    } else if (!g->options.nothing) {
        reason("nothing to tidy, not shown");
        hide_prompt();
        return;
    }
    const char* label = bright ? g->t->prompt : g->t->prompt_nothing;
    if (g->prompt && g->prompt_place == place->first && g->prompt_text == label) {
        set_bright(bright);
        return;
    }
    hide_prompt();
    // Not Kerosene's own prompt (game_show): that one cannot be made dark
    g->prompt = make_prompt(label);
    if (!g->prompt) {
        reason("the game made none");
        if (++g->prompt_tries >= 50) {
            g->prompt_ok = false;
            log("prompt disabled, the game does not show it");
        }
        return;
    }
    g->prompt_tries = 0;
    g->prompt_place = place->first;
    g->prompt_text = label;
    g->prompt_bright = true;
    set_bright(bright);
    const std::string why = (bright ? "shown bright, trunk " : "shown dark, nothing to tidy, trunk ") + hex(place->first);
    if (why != g->last_reason) describe(place->first);
    reason(why);
}

// ---- Options --------------------------------------------------------------------------------------------------------
// Kept in a file of our own: Kerosene keeps values by the label of their row, and ours depend on the game's language.

FILE* options_file(const wchar_t* mode) {
    char folder[1024];
    wchar_t path[1100];
    if (g->api->get_data_dir(g->api->context, folder, sizeof folder) != KEROSENE_OK) return nullptr;
    const std::string name = std::string(folder) + "options.txt";
    return MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, path, 1100) ? _wfopen(path, mode) : nullptr;
}

void load_options() {
    FILE* f = options_file(L"rb");
    if (!f) return;
    char line[64], key[32];
    int value;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%31[a-z]=%d", key, &value) == 2)
            for (const OptionRow& row : ROWS)
                if (!strcmp(row.key, key)) g->options.*row.value = value != 0;
    fclose(f);
}

void save_options() {
    FILE* f = options_file(L"wb");
    if (!f) {
        log("options could not be saved");
        return;
    }
    for (const OptionRow& row : ROWS) fprintf(f, "%s=%d\n", row.key, int(g->options.*row.value));
    fclose(f);
}

void set_auto(bool on) {
    if (g->options.automatic == on) return;
    g->options.automatic = on;
    g->watcher.reset();
    g->tidy_trunks = on;  // also what was put in while it was off
    g->api->item_set_toggle(g->api->context, g->auto_row, on);
    save_options();
    log("automatic %s", on ? "on" : "off");
}

void KEROSENE_CALL on_option(void* user, int32_t value) {
    if (!g) return;
    const OptionRow& row = *static_cast<const OptionRow*>(user);
    if (row.value == &Options::automatic) {
        set_auto(value != 0);
        return;
    }
    if (g->options.*row.value == (value != 0)) return;
    g->options.*row.value = value != 0;
    g->untidy.clear();
    save_options();
    log("option %s %s", row.key, value ? "on" : "off");
}

// Hold RB and tap D-pad down twice. A short tap down only shows the objective and the map.
bool shortcut_used(double dt) {
    KeroPadStateV1 pad = {};
    pad.size = sizeof pad;
    g->tap_left = std::max(g->tap_left - dt, 0.0);
    if (g->api->pad_state(g->api->context, &pad) != KEROSENE_OK || !(pad.buttons & KEROSENE_PAD_RB) ||
        (g->api->get_state(g->api->context) & KEROSENE_STATE_MENU_OPEN)) {
        g->tap_left = 0;
        return false;
    }
    if (!(pad.pressed & KEROSENE_PAD_DOWN)) return false;
    const bool second = g->tap_left > 0;
    g->tap_left = second ? 0 : PAD_TAP_TIME;
    return second;
}

// ---- Running --------------------------------------------------------------------------------------------------------

void run(double dt) {
    if (g->options.shortcut && shortcut_used(dt)) {
        if (g->fault) {
            say(g->t->fault);
        } else {
            set_auto(!g->options.automatic);
            say(g->options.automatic ? g->t->auto_on : g->t->auto_off);
        }
    }
    if (!g->fault) read_cards(dt);
    update_prompt(dt);
    gesture_update(dt);
    if (g->fault) return;
    if (g->has_job) {
        step();
    } else if (g->has_work) {
        work_off(dt);
    } else if (g->tidy_trunks) {
        g->tidy_trunks = false;
        start(Mode::AUTO, true);
    } else if (g->options.automatic || g->at_trunk) {
        g->watch_timer += dt;
        if (g->watch_timer >= (!g->has_snapshot ? FIRST_LOOK_AFTER : g->cars_known && g->cars.empty() ? FIND_CARS_EVERY : WATCH_EVERY)) {
            g->watch_timer = 0;
            start(Mode::WATCH);
        }
    }
}

void clean_up() {
    if (!g) return;
    hide_prompt();
    gesture_stop();
    if (g->gesture_ok) vh::invoke<void>(REMOVE_ANIM_DICT, joaat(GESTURE_DICT));
}

void KEROSENE_CALL on_tick(void*, double dt) {
    if (!g) return;
    // Kerosene catches a crash and goes on calling us. A crashed native can leave locks behind in the game, so nothing is
    // called any more after the first one.
    if (g->in_tick && !g->fault) {
        hide_prompt();
        disable("crashed in the last frame");
    }
    g->in_tick = true;
    run(dt);
    g->in_tick = false;
}

void KEROSENE_CALL on_everything_off(void*, const KeroEventV1*) {
    if (g) set_auto(false);
}

const Texts* language() {
    if (nativeExists(GET_CURRENT_LANGUAGE)) {
        const uint32_t now = vh::invoke<uint32_t>(GET_CURRENT_LANGUAGE);
        if (now == joaat("pt") || now == joaat("pt-br")) return &PORTUGUESE;
    }
    return &ENGLISH;
}

// A reload of all plugins does not call kerosene_addon_shutdown
void on_unload() { clean_up(); }

}  // namespace

KEROSENE_ADDON_MANIFEST(ADDON_ID, ADDON_NAME, ADDON_VERSION, 4);

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 4;
    snprintf(out->id, sizeof out->id, ADDON_ID);
    snprintf(out->name, sizeof out->name, ADDON_NAME);
    snprintf(out->version, sizeof out->version, ADDON_VERSION);
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(api, game_info)) return KEROSENE_UNSUPPORTED_ABI;
    static Mod mod;
    mod = Mod();
    reader = Reader();
    g = &mod;
    g->api = api;
    void* c = api->context;
    for (Native native : NEEDED)
        if (!nativeExists(native)) {
            log("native %016llX is missing: other version of the game?", (unsigned long long)native);
            g = nullptr;
            return KEROSENE_ERROR;
        }
    for (Native native : NEEDED_FOR_GESTURE) g->gesture_ok = g->gesture_ok && nativeExists(native);
    g->t = language();
    load_options();
    const KeroMenu page = api->menu_create(c, ADDON_NAME);
    for (const OptionRow& row : ROWS) {
        const KeroItem item = api->add_toggle(c, page, g->t->*row.label, g->t->*row.description, g->options.*row.value, on_option, const_cast<OptionRow*>(&row));
        if (row.value == &Options::automatic) g->auto_row = item;
    }
    api->register_tick(c, on_tick, nullptr);
    api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, on_everything_off, nullptr);
    log(ADDON_VERSION " loaded");
    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    clean_up();
    g = nullptr;
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) unloadHandlerRegister(module, on_unload);
    return TRUE;
}
