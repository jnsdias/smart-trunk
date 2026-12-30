// Smart Trunk for Kerosene (GTA VI 1.0.2.1): the addon version of scripts/smart_trunk.luau.
//
// Behind your car, trunk open or closed, A (Cross) packs the loot in that trunk into as few bags as possible. The prompt
// is dark while there is nothing to tidy. If no bag can be freed (any more), the same loot is put together. The automatic does the same for all your trunks when you turn it on and
// when the game starts, and for a trunk you put a bag into. Bags you carry are left alone.
// With the option "Manage the bags", X at the open trunk opens a screen instead of the game's list: tidy, move loot from
// bag to bag, take some of it along, store the bags you carry.
//
// Idea: Jonas. Inventory code adapted from Merge Da Bags 1.0.4 by NaveeleaL (MIT), which credits Maxello1's Stash Bag
// addon and Kerosene's inventory.cpp (github.com/ACDevkit/Kerosene, MIT) for the layout of the inventory. Adding a bag after
// Real Garages VI by korpsicle (MIT), carrying one after ViceNET by trevaun23 (MIT). See LICENSE.
#define NOMINMAX
#include "kerosene_addon.h"

#include "nativecaller.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>

#include "core.h"
#include "screen.h"
#include "texts.h"

#define ADDON_ID "io.github.jnsdias.smart-trunk"
#define ADDON_NAME "Smart Trunk"
#define ADDON_VERSION "1.3.0"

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
constexpr int MAX_PASSES = 6;  // of tidying, each one leaves fewer bags or fewer places with the same loot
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
constexpr uint32_t SLOT_CARRIED = 0x5E21B84F;  // where the bags of a character are
constexpr uint32_t CARRY_SLOTS[] = {0x2A0DE6F6, 0x42ED18B0};
constexpr uint32_t ITEM_PLAIN_BAG = 0x8C703474;
constexpr uint32_t ITEM_BAG = 0x970D49AE;
// slotid_trunk_slot_0 to _9: each space of a trunk is a slot of its own. How many there are is told by the item of the
// trunk, vehicle_trunk_storage_2 to _10.
constexpr uint32_t SPACES[] = {0x4161789E, 0x334BDC73, 0x56FC23D3, 0x487186BE, 0x7A26EA28, 0x69D54985,
    0x0082F6E2, 0xF2B8DB4E, 0xA4F5BFC9, 0xB566E0AB};
constexpr uint32_t HOW_MANY[][2] = {{0x37055C7C, 2}, {0x53511513, 4}, {0xD9F82267, 6}, {0x151E18AE, 8}, {0xC6986959, 10}};

// ---- A carried bag: an object on the character, linked with the item ----
constexpr uint64_t BAG_MODEL = 0xCC8B2EC5037E818D;
constexpr uint32_t BAG_CONFIG = 0xF381087C;
constexpr uint32_t BODY[] = {0x831E3BE5, 0xC9843C43};  // where the game itself hangs them: on the back, the second in the left hand

// ---- Controls ----
constexpr uint32_t LIST_CONTROL = 0xE3BF959B;                      // INPUT_CONTEXT_X
constexpr uint32_t PAUSE_CONTROLS[] = {0xD82E0BD2, 0x4A903C11};    // INPUT_FRONTEND_PAUSE, INPUT_FRONTEND_PAUSE_ALTERNATE
constexpr uint32_t LOOK_CONTROLS[] = {0xA987235F, 0xD2047988};     // INPUT_LOOK_LR, INPUT_LOOK_UD
constexpr uint32_t HUD_CONTROLS[] = {0xCF8A4ECA, 0x0F39B3D4, 0x5FEF1B6D, 0xCF0B11DE, 0x51AA7A35};  // reveal HUD, radar
constexpr float POINTER_SPEED = 700;  // units for one radian the mouse turned the camera
constexpr uint32_t BUTTON_X = 0x4000;
constexpr float SLOW = 0.5f;  // the game's loadout: 0.1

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
    ITEM_HAS_ANY_TAG = 0x3B4847F6025E2FB2,
    ITEM_MAX_COUNT_IN_SLOT = 0x1D895AB517F1AF41,
    PROMPT_SET_ENABLED = 0xC59CF2DE75F04B2F,
    GET_CURRENT_LANGUAGE = 0x397CA033246E825A,
    GET_NUMBER_OF_VEHICLE_DOORS = 0x187C68171888220C,
    GET_VEHICLE_DOOR_ANGLE_RATIO = 0x098A5D55219FEBD4,
    HAS_ANIM_DICT_LOADED = 0xFF64BF35D8009017,
    REQUEST_ANIM_DICT = 0xCDE06B4B579D5D52,
    REMOVE_ANIM_DICT = 0xAC5CC2B9B89CEBAF,
    PLAY_ENTITY_SCRIPTED_ANIM = 0xB818030E885E113A,
    STOP_ANIM_TASK = 0x2BF15FF56800C95E,
    // Only for the screen of the bags
    INVENTORY_ADD_ITEM_BY_GUID = 0x89A26B655BE4EE2C,
    SET_ITEM_FOR_ENTITY = 0x9B10D2F10DC7C11E,
    GET_ITEM_OF_ENTITY = 0x55B7A478431ADA8F,
    FIRST_ENTITY_PED_IS_CARRYING = 0xB0D3D66927F932D5,
    BAGS_CARRIED = 0x0A39FD3BB0CC7794,
    IS_ENTITY_A_PED = 0xD225B15A307E896E,
    CARRIED_LIST = 0x69BBC28AFCC0AD86,
    DELETE_ENTITY = 0x42E65B68B32C7387,
    SET_ENTITY_AS_MISSION_ENTITY = 0xF7D1A79123E63D77,
    REQUEST_CARRIABLE_CONFIG = 0xB91E61D3008BA4FC,
    HAS_CARRIABLE_CONFIG_LOADED = 0x7B5833A6470AD5C0,
    TASK_CARRIABLE = 0x0CA3380A0F4B08A6,
    DISABLE_CONTROL_ACTION = 0xF863094301664992,
    SET_INPUT_EXCLUSIVE = 0x11D6124E121B891A,
    IS_CONTROL_JUST_PRESSED = 0xE224B6D0A7FBE8EF,
    GET_SCRIPT_TIME_SCALE = 0xAC6FA54338A21472,
    SET_HUD_ENABLED = 0xE51744387071BD00,
    SET_SHOW_MINIMAP_OVERRIDE = 0xA1EA197B49682366,
    CONTROLS_OFF = 0x72B00F2F7F2ACB0B,  // the game counts: exactly one back for each
    CONTROLS_ON = 0xB715BE854CEFEE53,
    GET_GAMEPLAY_CAM_COORD = 0xF467A691A6ACDFDF,
    GET_GAMEPLAY_CAM_ROT = 0xA7D6A859FDAD2D4A,
    GET_GAMEPLAY_CAM_FOV = 0x311391AF095691A5,
    CREATE_CAMERA_WITH_PARAMS = 0xD81D29F467466460,
    SET_CAM_ACTIVE = 0x9EC7FF3778D6A435,
    RENDER_SCRIPT_CAMS = 0x1B6BD1B0CCD7EE98,
    DESTROY_CAM = 0x2802AEBAB1981F49,
    GET_CAM_RELATIVE_HEADING = 0xFB7667553B540AC9,
    GET_CAM_RELATIVE_PITCH = 0x57FC07D866552144,
    SET_CAM_RELATIVE_HEADING_AND_PITCH = 0x9DE5429C2D9AB686,
    // Only for the animals in the trunk
    CARRIABLE_WAY = 0x1B73B694CB0FF758,
    INVENTORY_USE_ITEM = 0x57630A15EAAA0AC4,
    SET_ENTITY_VISIBLE = 0x37B27ED0E86B4B03,
    // The screen also works without these
    GET_ENTITY_MODEL = 0x6DEF2C9A2589560C,
    IS_PED_HUMAN = 0x566D8862467FF9E2,
};
constexpr Native NEEDED_FOR_ANIMALS[] = {CARRIABLE_WAY, INVENTORY_USE_ITEM, SET_ENTITY_VISIBLE};
constexpr Native NEEDED_FOR_SCREEN[] = {GET_VEHICLE_DOOR_ANGLE_RATIO, INVENTORY_ADD_ITEM_BY_GUID, SET_ITEM_FOR_ENTITY, GET_ITEM_OF_ENTITY,
    FIRST_ENTITY_PED_IS_CARRYING, BAGS_CARRIED, IS_ENTITY_A_PED, CARRIED_LIST, DELETE_ENTITY, SET_ENTITY_AS_MISSION_ENTITY, REQUEST_CARRIABLE_CONFIG, HAS_CARRIABLE_CONFIG_LOADED,
    TASK_CARRIABLE, DISABLE_CONTROL_ACTION, SET_INPUT_EXCLUSIVE, IS_CONTROL_JUST_PRESSED, GET_SCRIPT_TIME_SCALE, SET_HUD_ENABLED, SET_SHOW_MINIMAP_OVERRIDE, CONTROLS_OFF,
    CONTROLS_ON, GET_GAMEPLAY_CAM_COORD, GET_GAMEPLAY_CAM_ROT, GET_GAMEPLAY_CAM_FOV, CREATE_CAMERA_WITH_PARAMS, SET_CAM_ACTIVE, RENDER_SCRIPT_CAMS,
    DESTROY_CAM, GET_CAM_RELATIVE_HEADING, GET_CAM_RELATIVE_PITCH, SET_CAM_RELATIVE_HEADING_AND_PITCH};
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
struct SoFar {  // the result of the passes of tidying that are done
    int freed = 0, pass = 0;
    bool grouped = false;
};
struct Other {  // no bag, in a space of a trunk: the item of an animal
    Guid id, place;
    uint32_t item = 0;
};
struct Body {  // an animal that lies in the car
    uint32_t ref = 0;
    Entity handle;
    Guid item;  // comes a moment after the animal, or with a saved game
    bool operator==(const Body& b) const { return ref == b.ref && item == b.item; }
};
struct Job {  // a search through the inventory
    Mode mode;
    bool all_trunks = false;
    std::set<Guid> places;
    SoFar so_far;
    int inv = 0;
    std::vector<Level> stack;
    bool whole = false;
    std::vector<Found> cars;
    std::map<Guid, Guid> trunks;
    std::vector<Bag> found;
    std::vector<Other> others;
    int read = 0;
};
struct Work {  // moves to be sent, then the check
    int inv;
    std::set<Guid> places;
    SoFar so_far;
    std::vector<Bag> bags;
    core::Plan plan;
    core::Totals totals;
    size_t next = 0;
    double wait = 0;
    bool stopped = false, checked_twice = false, grouped = false, sent = false;
    double time = 0;
};
struct Target {  // a bag that loot goes into
    Guid id, place;
    uint32_t item = 0;
};
struct Shift {  // one transfer
    core::Stack loot;
    Guid from;
    Target to;
    int64_t n = 0;
};
struct Sent {  // the last transfer, to go on as soon as the game has done it. The fixed times are the most to wait then.
    bool on = false;
    int inv = 0;
    Guid loot, from;
    uint32_t item = 0;
    int64_t rest = 0;
};
enum class Step { NEXT, BAG, SEND, SETTLE, MOVED, SHOW, OBJECT, CONFIG, CARRY, LINKED, BACK,        // taking
                  STORE, PLACE, TRUNK_BAG, INTO, EMPTIED, OFF, CLEAR, NOT_STORED,                  // storing
                  WAY, HANDS, RELEASED };                                                               // handing over an animal
struct Taking {  // bags on their way between the trunk and the character
    int inv = 0;
    bool storing = false, animal = false;
    Step step = Step::NEXT;
    double time = 0;
    std::vector<Shift> sending;
    std::set<Guid> known;
    std::vector<uint32_t> kinds;
    uint32_t slot = 0;
    // taking
    Guid holder;
    Bag from;
    double size = 1;
    std::vector<core::Stack> parts;  // still to be sent; quantity: how many of it
    int64_t left = 0;
    std::set<Guid> used;
    std::vector<Bag> fresh, show;
    Target to;
    bool whole = false, last = false, sent = false, stuck = false;
    Entity object;
    uint32_t ticket = 0, body = 0;
    int count = 0, tries = 0, last_try = 0;
    // storing
    std::vector<Bag> bags;
    Bag bag;
    Guid trunk;
    std::set<Guid> emptied;
    Entity thing;
    Guid thing_id;
    bool full = false, back_again = false;
    int cleared = 0;
    // an animal: thing and thing_id
    uint32_t way = 0;
    int asked = 0;
    double next = 0;
    bool spent = false;
};
struct Moving {  // loot from one bag of the trunk to another, or waiting for other work behind the screen
    bool on = false, wait = false, read = false, sent = false;
    double time = 0;
    int inv = 0, seen = 0;
    std::vector<Shift> parts;
};
struct Card {
    Entity car;
    Guid id;
};

struct Options {
    bool automatic = false, browse = false, closed = false, nothing = true, mix = true, movement = true, shortcut = true;
};
struct OptionRow {
    const char* key;
    bool Options::*value;
    const char *Texts::*label, *Texts::*description;
};
constexpr OptionRow ROWS[] = {
    {"auto", &Options::automatic, &Texts::automatic, &Texts::automatic_desc},
    {"browse", &Options::browse, &Texts::browse, &Texts::browse_desc},
    {"closed", &Options::closed, &Texts::closed, &Texts::closed_desc},
    {"nothing", &Options::nothing, &Texts::nothing, &Texts::nothing_desc},
    {"movement", &Options::movement, &Texts::movement, &Texts::movement_desc},
    {"mix", &Options::mix, &Texts::mix, &Texts::mix_desc},
    {"shortcut", &Options::shortcut, &Texts::shortcut, &Texts::shortcut_desc},
};

// Everything that starts anew when the addon is switched off and on again
struct Mod {
    const KeroseneApiV1* api = nullptr;
    const Texts* t = &ENGLISH;
    Options options;
    KeroItem auto_row = 0;
    KeroItem rows[7] = {};  // all of them, like ROWS

    bool fault = false;  // something is wrong with the game's inventory: the mod stays off until it is reloaded
    bool in_tick = false;
    bool gesture_ok = true, prompt_ok = true;

    bool has_job = false, has_work = false;
    Job job;
    Work work;
    std::vector<Found> cars;  // where the cars are in the inventory, so that a look into the trunks does not search everything
    bool cars_known = false;
    int last_inv = 0;
    std::set<uint32_t> asked;  // see ask_sizes()
    core::Watcher watcher;
    double watch_timer = 0;
    bool tidy_trunks = false;  // the automatic was just turned on: all trunks are due once

    bool has_snapshot = false;  // the bags as last seen
    std::vector<Bag> snapshot;
    std::map<Guid, Guid> trunks;    // all trunks of the player's cars that are out, also empty ones -> the car they are in
    std::vector<Other> others;
    bool animals_ok = true;
    Entity bodies_car;            // whose are these?
    std::vector<Body> bodies;     // what lies in it
    std::vector<Entity> persons;  // people carried at a trunk
    double bodies_timer = 0;
    int bodies_failed = 0;
    bool early = false;           // the X is ours although the bags are not read yet
    double early_press = 0;       // that X still counts for so long
    bool game_list = false;       // the next X is the game's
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

    int snapshots = 0;  // counts them
    Sent sent;
    bool has_taking = false;
    Taking taking;

    screen::Screen screen;  // of the bags
    KeroHud hud = 0;
    bool screen_ok = true;
    Guid screen_place;
    int screen_seen = 0;
    std::map<uint32_t, double> prices;  // 0: not known
    Moving moving;
    bool has_x = false, x_was = true, x_ours = false;
    Guid x_place;  // the trunk that X opens
    double keep_left = 0, keep_for = 0;
    bool hud_hidden = false;
    int still = 0;  // our camera, -1: could not be made
    bool has_angle = false, mouse_known = false, mouse_moves = false;
    float heading = 0, pitch = 0, mouse_x = 0, mouse_y = 0;
    int wheel = 0;
};
Mod* g = nullptr;
HMODULE own_module = nullptr;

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
        g->asked.clear();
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
    bag.slot = r.slot;
    bag.kids = r.kids;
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

void say_result(const SoFar& r, const std::string& unknown) {
    if (r.freed <= 0 && r.grouped) say(g->t->grouped);
    else if (!unknown.empty()) say(text(g->t->partial, r.freed, unknown.c_str()));
    else say(text(g->t->merged, r.freed));
}

void make_plan(Job& done);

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
    Job next;
    next.inv = w.inv, next.places = w.places, next.found = found, next.so_far = w.so_far;
    next.so_far.freed += int(w.bags.size()) - int(found.size());
    next.so_far.grouped = next.so_far.grouped || w.grouped;
    if (w.stopped) say(g->t->stopped);
    else if (++next.so_far.pass >= MAX_PASSES) say_result(next.so_far, w.plan.unknown);
    else make_plan(next);  // on until there is nothing left to do: a freed bag can leave the same loot in two others
}

void make_plan(Job& done) {
    if (done.all_trunks)
        for (const Bag& b : done.found)
            if (b.trunk) done.places.insert(b.place);
    core::Plan plan = core::plan(done.found, &done.places, !g->options.mix);
    bool grouped = false;
    if (plan.moves.empty()) {  // no bag can be freed: at least the same loot together
        for (const Guid& place : done.places) {
            const std::vector<core::Move> moves = core::regroup(done.found, place, !g->options.mix);
            plan.moves.insert(plan.moves.end(), moves.begin(), moves.end());
        }
        grouped = !plan.moves.empty();
    }
    if (plan.moves.empty()) {
        g->watcher.accept(done.found);
        if (done.so_far.pass) {
            say_result(done.so_far, plan.unknown);
            return;
        }
        log("trunk checked, nothing to move%s%s", plan.unknown.empty() ? "" : ", size unknown: ", plan.unknown.c_str());
        return;
    }
    Work w;
    w.inv = done.inv;
    w.totals = core::totals(done.found);
    w.bags = done.found;
    w.plan = std::move(plan);
    w.grouped = grouped;
    w.places = done.places;
    w.so_far = done.so_far;
    g->work = std::move(w);
    g->has_work = true;
}

void set_auto(bool on);

// The game knows how much of a bag each kind of loot takes. Asked once per kind and save.
void ask_sizes(const std::vector<Bag>& found) {
    if (!nativeExists(ITEM_HAS_ANY_TAG) || !nativeExists(ITEM_MAX_COUNT_IN_SLOT)) return;
    constexpr int COUNT = int(sizeof core::SIZE_TAGS / sizeof core::SIZE_TAGS[0]);
    for (const Bag& bag : found)
        for (const core::Stack& s : bag.stacks) {
            if (!g->asked.insert(s.item).second) continue;
            alignas(16) uint32_t tags[COUNT], out[4] = {};
            for (int i = 0; i < COUNT; ++i) tags[i] = core::SIZE_TAGS[i][0];
            const bool hit = yes(ITEM_HAS_ANY_TAG, s.item, &tags[0], COUNT, &out[0], 0u);
            const int most = vh::invoke<int>(ITEM_MAX_COUNT_IN_SLOT, s.item, SLOT_LOOT, 0u);
            const double size = hit && out[0] < uint32_t(COUNT) ? core::SIZE_TAGS[out[0]][1] / core::BAG_UNITS : 0;
            log("size of %s: %g, counted with %g until now, at most %d", core::name_of(s.item).c_str(), size, core::size_of(s.item), most);
            // If the number is full before the bag, which the planning does not know, the loot is left alone.
            if (size > 0) core::told[s.item] = most * size < 1 ? 0 : size;
        }
}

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
    ask_sizes(done.found);
    g->snapshot = done.found;
    g->has_snapshot = true;
    ++g->snapshots;
    g->trunks = done.trunks;
    g->others = done.others;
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
        if (child.kids == 0 && child.item != ITEM_BAG && job.trunks.count(top.r.guid) && std::find(std::begin(SPACES), std::end(SPACES), child.slot) != std::end(SPACES))
            job.others.push_back({child.guid, top.r.guid, child.item});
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

bool sent_done() {
    const Sent& last = g->sent;
    if (!last.on) return true;
    Record r;
    const bool there = current_inventory() == last.inv && read_record(last.inv, last.loot, r);
    if (there && r.item == last.item && r.parent == last.from && r.quantity > last.rest) return false;
    g->sent.on = false;
    return true;
}

bool send(int inv, const Shift& m) {
    // Look again right before the call: both records must still be what the search saw.
    if (current_inventory() != inv) {
        log("another character or save, rest skipped");
        return false;
    }
    Record now, target;
    if (!read_record(inv, m.loot.guid, now) || !read_record(inv, m.to.id, target) || now.item != m.loot.item || now.slot != SLOT_LOOT ||
        now.quantity < m.n || now.parent != m.from || target.item != m.to.item || target.parent != m.to.place) {
        log("the bags changed in between, rest skipped");
        return false;
    }
    // (from inventory, to inventory, loot GUID, quantity, target bag GUID, slot, 16 bytes result)
    GuidBuffer what(m.loot.guid), where(m.to.id), out;
    const bool ok = yes(INVENTORY_TRANSFER_ITEM, inv, inv, &what, m.n, &where, SLOT_LOOT, &out);
    log("MOVE %lldx %s from %s to %s: %s", (long long)m.n, core::name_of(m.loot.item).c_str(), hex(m.from).c_str(), hex(m.to.id).c_str(), ok ? "ok" : "refused");
    g->sent.on = ok;
    g->sent.inv = inv, g->sent.loot = m.loot.guid, g->sent.from = m.from, g->sent.item = now.item, g->sent.rest = now.quantity - m.n;
    return ok;
}
Target target_of(const Bag& bag) {
    Target t;
    t.id = bag.id, t.place = bag.place, t.item = bag.item;
    return t;
}
Shift shift_of(const core::Stack& loot, const Guid& from, const Target& to, int64_t n) {
    Shift m;
    m.loot = loot, m.from = from, m.to = to, m.n = n;
    return m;
}
template <typename T>
T take_first(std::vector<T>& list) {
    T first = std::move(list.front());
    list.erase(list.begin());
    return first;
}

// One transfer at a time, then a new search that compares the loot with what was there before.
void work_off(double dt) {
    Work& w = g->work;
    w.wait -= dt;
    w.time += dt;
    const bool all_sent = w.next >= w.plan.moves.size();
    const bool soon = w.sent && w.time > (all_sent ? 0.2 : 0) && sent_done();
    if (w.wait > 0 && !soon) return;
    w.sent = false;
    if (!all_sent && !w.stopped) {
        const core::Move& m = w.plan.moves[w.next];
        const Bag &from = w.bags[m.from], &to = w.bags[m.to];
        w.sent = send(w.inv, shift_of(from.stacks[m.stack], from.id, target_of(to), m.n));
        w.stopped = !w.sent;
        w.time = 0;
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

// ---- What lies in a car ---------------------------------------------------------------------------------------------
// The game keeps an animal itself in the car, hidden, and counts it from there. Found the way its own list does it: the
// handle of the car leads to its address, that to the list of what it holds, and each entry back to a handle. Only
// checked reads, and nothing is believed that does not lead back to the same handle. Offsets of 1.0.2.1.
namespace lying {

constexpr uint64_t HANDLES = 0x7445E40, POOLS = 0xABBE7C0, PARTS = 0xABBF3B0;
constexpr int HOLDS = 0x5C, IS_ITEM = 0x59;  // which part of an entity: what it holds, and the item it stands for

template <typename T>
bool get(uint64_t address, T& out) { return read(address, &out, sizeof out); }

// MurmurHash3 (public domain, Austin Appleby), x64 128 bit, seed 0, of 16 bytes: its lowest 32 bits
uint32_t hash(const Entity& handle) {
    constexpr uint64_t C1 = 0x87C37B91114253D5, C2 = 0x4CF5AD432745937F;
    const auto rotate = [](uint64_t v, int n) { return v << n | v >> (64 - n); };
    const auto mix = [](uint64_t v) {
        v = (v ^ v >> 33) * 0xFF51AFD7ED558CCD;
        v = (v ^ v >> 33) * 0xC4CEB9FE1A85EC53;
        return v ^ v >> 33;
    };
    uint64_t k[2];
    memcpy(k, &handle, 16);
    uint64_t a = rotate(rotate(k[0] * C1, 31) * C2, 27) * 5 + 0x52DCE729;
    uint64_t b = (rotate(rotate(k[1] * C2, 33) * C1, 31) + a) * 5 + 0x38495AB5;
    a ^= 16, b ^= 16;
    a += b, b += a;
    return uint32_t(mix(a) + mix(b));
}

uint64_t entity_of(const Entity& handle) {
    struct { uint32_t groups, rest; uint64_t at; } head;
    if (!get(reader.base + HANDLES, head) || !head.groups || head.groups & (head.groups - 1)) return 0;
    struct Group { uint8_t mark[16]; struct { uint8_t handle[16]; uint64_t holder; } entry[16]; } group;
    static_assert(sizeof(Group) == 0x190);
    const uint32_t h = hash(handle);
    for (uint32_t n = 0; n < 8; ++n) {
        if (!get(head.at + uint64_t(((h >> 7) + n) & (head.groups - 1)) * sizeof group, group)) return 0;
        bool free = false;
        for (int i = 0; i < 16; ++i) {
            free = free || group.mark[i] == 0x80;
            uint64_t entity;
            if (group.mark[i] == (h & 0x7F) && !memcmp(group.entry[i].handle, &handle, 16)) return get(group.entry[i].holder + 0x18, entity) ? entity : 0;
        }
        if (free) return 0;
    }
    return 0;
}

bool handle_of(uint64_t entity, Entity& out) {
    uint64_t node = 0, link[2];  // an extension of the entity, and the next node
    if (!get(entity + 0x10, node)) return false;
    for (int i = 0; i < 24 && node; ++i) {
        if (!get(node, link)) return false;
        if (get(link[0] + 8, out) && out.valid() && entity_of(out) == entity) return true;
        node = link[1];
    }
    return false;
}

// The game's short references: place in the pool, kind, and a count that tells a new entity from an old one
uint64_t entity_at(uint32_t ref) {
    const uint32_t i = ref & 0x1FFFF;
    uint64_t at;
    struct { uint64_t first; uint32_t size, a; uint64_t b[3], states; uint32_t must, c; } pool;
    static_assert(sizeof pool == 0x38);
    uint32_t state;
    if (i == 0x1FFFF || !get(reader.base + POOLS + (ref >> 17 & 0x1F) * 8, at) || !get(at, pool) || !get(pool.states + i * 4, state)) return 0;
    if ((state >> 17 & 0x3FF) != ref >> 22 || (state & pool.must) != pool.must) return 0;
    return pool.first + uint64_t(pool.size) * i;
}

uint64_t part_of(uint32_t ref, int which) {
    uint8_t table[0x60];
    if (!get(reader.base + PARTS + (ref >> 17 & 0x1F) * 0x238, table)) return 0;
    uint32_t n;
    uint64_t numbers, lists, list[2];
    uint16_t i;
    memcpy(&n, table + 0x14, 4), memcpy(&numbers, table + 0x20, 8), memcpy(&lists, table + 0x30, 8);
    const uint8_t kind = table[which];
    if (!n || kind == 0xFF || !get(numbers + (uint64_t(n) * (ref & 0x1FFFF) + kind) * 2, i) || i == 0xFFFF || !get(lists + kind * 16, list)) return 0;
    return list[0] + i * list[1];
}

// False if the way is another one in this version of the game
bool look_into(const Entity& car, std::vector<Body>& all) {
    const uint64_t entity = entity_of(car);
    Entity back;
    uint32_t ref, count = 0;
    if (!entity || !handle_of(entity, back) || memcmp(&back, &car, 16) || !get(entity + 0x9C, ref)) return false;
    const uint64_t holds = part_of(ref, HOLDS);
    if (!holds || !get(holds + 0x14, count)) return true;  // none at all
    for (uint32_t i = 0; i < std::min(count, 16u); ++i) {
        Body body;
        if (!get(holds + 0x58 + i * 0x90, body.ref)) continue;
        const uint64_t thing = entity_at(body.ref);
        if (!thing || !handle_of(thing, body.handle)) continue;
        if (const uint64_t item = part_of(body.ref, IS_ITEM)) {
            get(item + 0x1038, body.item);
            // Kept there as two numbers of 8 bytes, each with its halves the other way round than in a record
            if (body.item.v[0] != 0x80000000 && body.item.v[1] == 0x80000000) std::swap(body.item.v[0], body.item.v[1]), std::swap(body.item.v[2], body.item.v[3]);
        }
        all.push_back(body);
    }
    return true;
}

}  // namespace lying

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
    g->has_x = false;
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
    return g->untidy[place] = !core::plan(g->snapshot, &places, !g->options.mix).moves.empty() || !core::regroup(g->snapshot, place, !g->options.mix).empty();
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

void tidy(const Guid& place, bool on_screen) {
    if (g->has_taking || working()) return;
    g->has_job = false;
    if (start(Mode::AUTO, false, {place}) && !on_screen) gesture_start();
}

// ---- Bags between the trunk and the character -----------------------------------------------------------------------
// The loot itself is moved. Only a bag is asked for, with the game's own command for adding an item, and only if none of
// those that are there has the room.

constexpr uint32_t ADD_NUMBER_AT = 0x3EAE9ED;  // in the command's code: the number that the type of a request must have at +0x10

bool add_bag(int inv, const Guid& holder, uint32_t item, uint32_t slot) {
    uint32_t code[2] = {};
    if (!reader.base || reader.dead || !read(reader.base + ADD_NUMBER_AT, code, sizeof code) || code[0] != 0xDF027728 || code[1] != 0xD21B3990) {
        log("take: other version of the game, no bag asked for");
        return false;
    }
    Buffer request;
    const auto put = [&](int at, const auto& v) { memcpy(request.b + at, &v, sizeof v); };
    put(0x00, reader.base + ADD_NUMBER_AT - 0x10);
    put(0x08, 0x9E01FDABu);  // the reason: the game's own transfer
    put(0x24, item);
    put(0x28, 1u);
    put(0x2C, holder);
    put(0x3C, slot);
    const uint32_t result = vh::invoke<uint32_t>(INVENTORY_ADD_ITEM_BY_GUID, inv, &request);
    log("take: asked for bag %08X at slot %08X: %08X", item, slot, result);
    return true;
}

std::vector<Record> holders(int inv) {
    std::vector<Record> all;
    for (uint32_t slot : SLOTS_CHARACTER) {
        GuidBuffer none, who, at;
        Record r;
        if (!yes(INVENTORY_GUID_FROM_ITEM, inv, &none, ITEM_CHARACTER, slot, &who) || who.id.empty()) continue;
        if (!yes(INVENTORY_GUID_FROM_ITEM, inv, &who, ITEM_CARRIED, SLOT_CARRIED, &at) || at.id.empty() || !read_record(inv, at.id, r)) continue;
        if (std::none_of(all.begin(), all.end(), [&](const Record& h) { return h.guid == r.guid; })) all.push_back(r);
    }
    return all;
}

std::vector<Record> children(int inv, const Guid& id) {
    std::vector<Record> list;
    Record r, child;
    if (!read_record(inv, id, r)) return list;
    for (uint32_t i = 0; i < std::min(r.kids, 64u); ++i)
        if (read_child(inv, id, i, child)) list.push_back(child);
    return list;
}

std::vector<Bag> carried_bags(int inv) {
    std::vector<Bag> bags;
    for (const Record& h : holders(inv))
        for (uint32_t i = 0; i < std::min(h.kids, 8u); ++i) {
            Record r;
            Bag bag;
            if (read_child(inv, h.guid, i, r) && read_bag(inv, r, false, bag)) bags.push_back(std::move(bag));
        }
    return bags;
}

// The bags the character carries, as far as they hold loot only
std::vector<Bag> own_bags(int inv, int* all = nullptr) {
    std::vector<Bag> list = inv ? carried_bags(inv) : std::vector<Bag>();
    if (all) *all = int(list.size());
    list.erase(std::remove_if(list.begin(), list.end(), [](const Bag& b) { return b.stacks.empty() || b.kids != b.stacks.size(); }), list.end());
    return list;
}

void describe_carried(const char* what, const std::vector<Bag>& bags) {
    log("take: %s, carried bags: %d", what, int(bags.size()));
    for (const Bag& bag : bags) {
        std::string loot;
        for (const core::Stack& s : bag.stacks) loot += (loot.empty() ? "" : ", ") + std::to_string(s.quantity) + "x " + core::name_of(s.item);
        log("take:   %s item %08X slot %08X: %s", hex(bag.id).c_str(), bag.item, bag.slot, loot.c_str());
    }
}

int64_t room_in(double fill, double size) { return fill < 0 || size <= 0 ? 0 : std::max<int64_t>(int64_t(std::floor((1 - fill) / size + 0.0001)), 0); }

// Takes loot along: first into the bags that are carried, the rest into new ones, never more than the two the game allows.
void take(const std::vector<core::Stack>& parts, const Bag& from, int64_t n, bool whole) {
    if (g->has_taking || g->has_work || g->fault || parts.empty()) return;
    const int inv = current_inventory();
    const std::vector<Record> held = inv ? holders(inv) : std::vector<Record>();
    if (held.size() != 1) {
        log("take: places to carry a bag: %d", int(held.size()));
        say(g->t->not_taken);
        return;
    }
    if (whole) log("take: a whole bag");
    else log("take: %lldx %s", (long long)n, core::name_of(parts[0].item).c_str());
    describe_carried("before", carried_bags(inv));
    Taking t;
    t.inv = inv, t.holder = held[0].guid, t.from = from, t.whole = whole;
    t.size = core::size_of(parts[0].item) > 0 ? core::size_of(parts[0].item) : 1;
    int64_t left = n;
    for (core::Stack s : parts) {
        s.quantity = std::min(s.quantity, left);
        if (s.quantity > 0) t.parts.push_back(s), t.left += s.quantity, left -= s.quantity;
    }
    g->taking = std::move(t);
    g->has_taking = true;
}

Entity player() {
    const Entity ped = vh::invoke<Entity>(PLAYER_PED_ID);
    return valid(ped) ? ped : Entity{};
}
Entity on_back(const Entity& ped) {  // none: not valid()
    if (!ped.valid()) return {};
    const Entity thing = vh::invoke<Entity>(FIRST_ENTITY_PED_IS_CARRYING, ped);
    return valid(thing) ? thing : Entity{};
}
bool nothing_on_back() {
    const Entity ped = player();
    return ped.valid() && !on_back(ped).valid();
}
Guid item_of(const Entity& thing) {
    GuidBuffer inv, id;
    vh::invoke<void>(GET_ITEM_OF_ENTITY, thing, &inv, &id);
    return id.id;
}
void delete_entity(Entity thing) {
    alignas(16) Entity handle[2] = {thing, {}};  // the game writes to it
    vh::invoke<void>(DELETE_ENTITY, &handle[0]);
}

void next_step(Step step) { g->taking.step = step, g->taking.time = 0; }
void taking_over(const char* words = nullptr) {
    g->has_taking = false;
    if (words) say(words);
}

// The object is made by Kerosene, in a job, as that has to wait for the game. A result nobody waits for any more is deleted.
struct Spawn {
    uint32_t ticket = 0;
    int state = 0;  // 1: on its way, 2: there, 3: failed
    float x = 0, y = 0, z = 0;
    Entity object;
} spawn;

void KEROSENE_CALL spawn_bag(void* user) {
    const uint32_t ticket = uint32_t(reinterpret_cast<uintptr_t>(user));
    if (!g || spawn.ticket != ticket) return;
    const KeroseneApiV1* api = g->api;
    uint64_t handle[2] = {};
    const int32_t result = api->spawn_object(api->context, BAG_MODEL, spawn.x, spawn.y, spawn.z, 0, handle);
    if (!g) return;
    if (spawn.ticket != ticket) {
        if (result == KEROSENE_OK) api->delete_spawned(api->context, handle);
        return;
    }
    memcpy(&spawn.object, handle, sizeof handle);
    spawn.state = result == KEROSENE_OK ? 2 : 3;
    if (result != KEROSENE_OK) log("take: the object was not made: %d", int(result));
}

// The loot must not stay in a bag nobody can see: back to where it was
void show_failed(const char* why) {
    Taking& t = g->taking;
    log("take: the bag cannot be seen: %s", why);
    ++spawn.ticket;
    spawn.state = 0;
    if (valid(t.object)) delete_entity(t.object);  // our own, nothing is in it
    t.object = {};
    std::vector<Bag> hidden;
    for (Bag& bag : carried_bags(t.inv))
        if (std::any_of(t.show.begin(), t.show.end(), [&](const Bag& b) { return b.id == bag.id; })) hidden.push_back(bag);
    Record from;
    if (!read_record(t.inv, t.from.id, from)) {  // the game removed the emptied bag from the trunk: a new one there
        Taking back;
        back.inv = t.inv, back.storing = back.back_again = true, back.step = Step::STORE;
        back.bags = hidden, back.trunk = t.from.place;
        g->taking = std::move(back);
        return;
    }
    t.sending.clear();
    for (const Bag& bag : hidden)
        for (const core::Stack& s : bag.stacks) t.sending.push_back(shift_of(s, bag.id, target_of(t.from), s.quantity));
    next_step(Step::BACK);
}

void show_bag() {
    Taking& t = g->taking;
    const Entity ped = player();
    if (!ped.valid()) {
        taking_over();
        return;
    }
    switch (t.step) {
    case Step::SHOW: {
        t.object = {};
        if (t.show.empty()) {
            describe_carried("done", carried_bags(t.inv));
            taking_over(t.left > 0 ? g->t->not_all_taken : nullptr);
            return;
        }
        t.count = vh::invoke<int>(BAGS_CARRIED, ped);
        const Vector3 at = vh::invoke<Vector3>(GET_ENTITY_COORDS, ped, 0);
        spawn.state = 1, spawn.x = at.x, spawn.y = at.y, spawn.z = at.z + 1.2f, spawn.object = {};
        ++spawn.ticket;
        log("take: object asked for, bags on the character: %d", t.count);
        if (g->api->post_job(g->api->context, ADDON_NAME, spawn_bag, reinterpret_cast<void*>(uintptr_t(spawn.ticket))) != KEROSENE_OK) {
            show_failed("no object asked for");
            return;
        }
        vh::invoke<void>(REQUEST_CARRIABLE_CONFIG, BAG_CONFIG, ped);
        t.tries = on_back(ped).valid() ? 1 : 0;  // one hangs there already: begin with the second place
        t.last_try = t.tries + 4;
        next_step(Step::OBJECT);
        return;
    }
    case Step::OBJECT:
        if (spawn.state == 2 && valid(spawn.object)) {
            t.object = spawn.object;
            vh::invoke<void>(SET_ENTITY_AS_MISSION_ENTITY, t.object, 1, 1);
            next_step(Step::CONFIG);
        } else if (spawn.state != 1 || t.time > 20) {
            show_failed(spawn.state == 1 ? "the object took too long" : "no object");
        }
        return;
    case Step::CONFIG:
        if (yes(HAS_CARRIABLE_CONFIG_LOADED, BAG_CONFIG, ped)) {
            t.body = BODY[t.tries % 2];
            vh::invoke<void>(TASK_CARRIABLE, t.object, BAG_CONFIG, ped, t.body, 0);
            ++t.tries;
            next_step(Step::CARRY);
        } else if (t.time > 5) {
            show_failed("the way to carry it did not load");
        }
        return;
    case Step::CARRY:
        if (on_back(ped) == t.object || vh::invoke<int>(BAGS_CARRIED, ped) > t.count) {
            const Bag bag = take_first(t.show);
            GuidBuffer id(bag.id);
            vh::invoke<void>(SET_ITEM_FOR_ENTITY, t.inv, t.object, &id);
            log("take: carried at %08X after %.2f s, linked with %s, bags on the character: %d", t.body, t.time, hex(bag.id).c_str(), vh::invoke<int>(BAGS_CARRIED, ped));
            next_step(Step::LINKED);
        } else if (t.time > 1.5) {
            if (t.tries >= t.last_try) show_failed("not carried");
            else next_step(Step::CONFIG);
        }
        return;
    default:
        if (t.time > (t.show.empty() ? 0.05 : 0.5)) next_step(Step::SHOW);  // the next one, if any
    }
}

uint32_t free_space(const Record& trunk, const std::vector<Record>& inside) {  // 0: none
    std::set<uint32_t> used;
    int many = 2;
    for (const auto& [item, n] : HOW_MANY)
        if (trunk.item == item) many = int(n);
    for (const Record& child : inside) {
        used.insert(child.slot);
        const int at = int(std::find(std::begin(SPACES), std::end(SPACES), child.slot) - std::begin(SPACES));
        if (at < int(std::size(SPACES))) many = std::max(many, at + 1);  // a kind of trunk not known here
    }
    for (int i = 0; i < many; ++i)
        if (!used.count(SPACES[i])) return SPACES[i];
    return 0;
}

// Into the room the bags in the trunk still have. All of it into one bag, the one that has most of the same loot and then
// the fullest; with `spread` into several, to the same loot first. Empty if not all of it fits.
std::vector<Shift> into_bags(int inv, const std::vector<Record>& inside, const Bag& bag, bool spread) {
    struct Other {
        Bag bag;
        double free;
        std::set<uint32_t> has;
        int same;
    };
    std::vector<Other> others;
    std::vector<Shift> moves;
    const double need = core::fill_of(bag);
    if (need < 0) return moves;
    for (const Record& child : inside) {
        Other o;
        if (!child.kids || !read_bag(inv, child, true, o.bag)) continue;
        o.free = 1 - core::fill_of(o.bag), o.same = 0;
        if (o.free > 1) continue;  // not known
        for (const core::Stack& s : o.bag.stacks) o.has.insert(s.item);
        for (const core::Stack& s : bag.stacks) o.same += int(o.has.count(s.item));
        others.push_back(std::move(o));
    }
    std::sort(others.begin(), others.end(), [](const Other& a, const Other& b) {
        if (a.same != b.same) return a.same > b.same;
        if (a.free != b.free) return a.free < b.free;
        return a.bag.id < b.bag.id;
    });
    for (const Other& o : others) {
        if (o.free + core::EPS < need) continue;
        for (const core::Stack& s : bag.stacks) moves.push_back(shift_of(s, bag.id, target_of(o.bag), s.quantity));
        return moves;
    }
    if (!spread) return moves;
    std::vector<core::Stack> order = bag.stacks;
    std::sort(order.begin(), order.end(), [](const core::Stack& a, const core::Stack& b) {
        const double x = core::size_of(a.item), y = core::size_of(b.item);
        return x != y ? x > y : a.guid < b.guid;
    });
    for (const core::Stack& s : order) {
        const double size = core::size_of(s.item);
        int64_t left = s.quantity;
        for (const bool any : {false, true})
            for (Other& o : others) {
                const int64_t n = any || o.has.count(s.item) ? std::min(left, room_in(1 - o.free, size)) : 0;
                if (n <= 0) continue;
                moves.push_back(shift_of(s, bag.id, target_of(o.bag), n));
                o.free -= double(n) * size;
                o.has.insert(s.item);
                left -= n;
            }
        if (left > 0) return {};
    }
    return moves;
}

// Puts the bags of the character into the trunk: into a bag there that has the room for it, or into a new one if there is
// a space, or shared out among several. Then the empty one goes.
void store(const Guid& trunk) {
    if (g->has_taking || g->has_work || g->fault) return;
    Taking t;
    t.inv = current_inventory();
    t.bags = own_bags(t.inv);
    if (t.bags.empty()) return;
    describe_carried("store", t.bags);
    t.storing = true, t.step = Step::STORE, t.trunk = trunk;
    t.thing = on_back(player());
    if (t.thing.valid()) {
        t.thing_id = item_of(t.thing);
        log("store: on the back: %s", hex(t.thing_id).c_str());
        std::stable_partition(t.bags.begin(), t.bags.end(), [&](const Bag& b) { return b.id == t.thing_id; });  // the one that can be reached first
    }
    g->taking = std::move(t);
    g->has_taking = true;
}

// Takes the object of an emptied bag off the character; true if there was one
bool take_off() {
    Taking& t = g->taking;
    const Entity thing = on_back(player());
    if (!thing.valid()) return false;
    const Guid id = thing == t.thing ? t.thing_id : item_of(thing);
    if (!t.emptied.count(id)) {
        log("store: stays on the back: %s", hex(id).c_str());
        return false;
    }
    log("store: takes the empty bag off the back: %s", hex(id).c_str());
    vh::invoke<void>(SET_ENTITY_AS_MISSION_ENTITY, thing, 1, 1);
    delete_entity(thing);
    t.emptied.erase(id);
    return true;
}

void store_step() {
    Taking& t = g->taking;
    switch (t.step) {
    case Step::STORE: {
        if (t.bags.empty()) {
            next_step(t.full ? Step::NOT_STORED : Step::CLEAR);
            return;
        }
        t.bag = take_first(t.bags);
        Record trunk;
        const bool there = read_record(t.inv, t.trunk, trunk);
        const std::vector<Record> inside = children(t.inv, t.trunk);
        if (t.back_again || (there && (free_space(trunk, inside) || !into_bags(t.inv, inside, t.bag, true).empty()))) {
            next_step(Step::PLACE);
        } else {
            t.full = true;
            log("store: no space in the trunk %08X", trunk.item);
            next_step(Step::STORE);  // the other bag may still fit
        }
        return;
    }
    case Step::PLACE: {
        Record trunk;
        if (!read_record(t.inv, t.trunk, trunk)) {
            next_step(Step::NOT_STORED);
            return;
        }
        const std::vector<Record> inside = children(t.inv, t.trunk);
        t.slot = free_space(trunk, inside);
        t.sending = into_bags(t.inv, inside, t.bag, !t.slot);  // a space is only taken if no bag has the room
        if (!t.sending.empty()) {
            log("store: into the bags that are there, transfers: %d", int(t.sending.size()));
            next_step(Step::INTO);
            return;
        }
        t.known.clear();
        for (const Record& child : inside) t.known.insert(child.guid);
        t.kinds = {ITEM_PLAIN_BAG};
        next_step(t.slot && add_bag(t.inv, t.trunk, t.bag.item, t.slot) ? Step::TRUNK_BAG : Step::NOT_STORED);
        return;
    }
    case Step::TRUNK_BAG:
        for (const Record& child : children(t.inv, t.trunk)) {
            if (t.known.count(child.guid)) continue;
            log("store: new bag %s, item %08X slot %08X after %.2f s", hex(child.guid).c_str(), child.item, child.slot, t.time);
            Target to;
            to.id = child.guid, to.place = t.trunk, to.item = child.item;
            t.sending.clear();
            for (const core::Stack& s : t.bag.stacks) t.sending.push_back(shift_of(s, t.bag.id, to, s.quantity));
            next_step(Step::INTO);
            return;
        }
        if (t.time <= 3) return;
        if (!t.kinds.empty() && add_bag(t.inv, t.trunk, take_first(t.kinds), t.slot)) t.time = 0;
        else next_step(Step::NOT_STORED);
        return;
    case Step::INTO:
        if (t.time <= 0.15 && !sent_done()) return;
        t.time = 0;
        if (t.sending.empty()) next_step(Step::EMPTIED);
        else if (!send(t.inv, take_first(t.sending))) next_step(Step::NOT_STORED);
        return;
    case Step::EMPTIED: {
        if (t.time <= 0.05) return;
        Record r;
        const bool there = read_record(t.inv, t.bag.id, r);
        if (there && t.time <= 0.6) return;  // the game removes the empty bag itself, only then is there no need to wait
        if (there && r.kids > 0) {
            if (t.time > 3) {
                log("store: the carried bag is not empty");
                next_step(Step::NOT_STORED);
            }
            return;
        }
        log("store: the carried bag %s", there ? "is empty" : "is gone");
        t.emptied.insert(t.bag.id);
        next_step(Step::OFF);
        return;
    }
    case Step::OFF:
        if (t.time <= 0.3 && !nothing_on_back()) return;
        take_off();
        next_step(Step::STORE);
        return;
    default:  // CLEAR and NOT_STORED: whatever empty bag is still there
        if (t.time <= 0.3 && !nothing_on_back()) return;
        if (++t.cleared <= 3 && take_off()) {
            t.time = 0;
            return;
        }
        describe_carried("stored", carried_bags(t.inv));
        taking_over(t.step == Step::CLEAR ? t.back_again ? g->t->taken_back : g->t->stored
                    : t.back_again        ? g->t->bag_hidden
                    : t.full              ? g->t->trunk_full
                                          : g->t->not_stored);
    }
}

// Where the next of the loot goes: a bag that is carried, one that was just made, or one still to be asked for
void take_next() {
    Taking& t = g->taking;
    const std::vector<Bag> bags = carried_bags(t.inv);
    const Bag* to = nullptr;
    int64_t room = 0;
    for (const Bag& bag : bags) {
        const int64_t fits = t.whole || t.used.count(bag.id) ? 0 : room_in(core::fill_of(bag), t.size);
        if (fits > room) to = &bag, room = fits;
    }
    t.sending.clear();
    if (t.whole && !t.fresh.empty()) {
        t.to = target_of(t.fresh[0]);
        double free = 1;
        for (const core::Stack& part : t.parts) {  // all of it, unless the game had put more than 100 % into the bag
            const double size = core::size_of(part.item);
            const int64_t some = std::min(part.quantity, room_in(1 - free, size));
            if (some <= 0) continue;
            t.sending.push_back(shift_of(part, t.from.id, t.to, some));
            free -= double(some) * size;
            t.left -= some;
        }
        t.last = true;
        next_step(Step::SEND);
    } else if (t.left > 0 && to) {
        t.to = target_of(*to);
        t.used.insert(to->id);
        room = std::min(room, t.left);
        t.left -= room;
        while (room > 0) {
            core::Stack& part = t.parts.front();
            const int64_t some = std::min(part.quantity, room);
            t.sending.push_back(shift_of(part, t.from.id, t.to, some));
            part.quantity -= some;
            room -= some;
            if (!part.quantity) t.parts.erase(t.parts.begin());
        }
        next_step(Step::SEND);
    } else if (t.left > 0 && bags.size() < 2) {
        t.known.clear();
        t.slot = CARRY_SLOTS[0];
        for (const Bag& bag : bags) {
            t.known.insert(bag.id);
            if (bag.slot == CARRY_SLOTS[0]) t.slot = CARRY_SLOTS[1];
        }
        t.kinds = {ITEM_PLAIN_BAG};
        next_step(add_bag(t.inv, t.holder, t.from.item, t.slot) ? Step::BAG : Step::MOVED);
    } else {
        next_step(Step::MOVED);
    }
}

// An animal of a hunt, or anything else in the hands that is not a bag, is put into the trunk with the game's own X, and
// its name stands where our buttons are explained. A bag on the back counts as one, an animal does not.
bool hands_taken(Entity* animal = nullptr) {
    const Entity ped = player(), thing = on_back(ped);
    if (!thing.valid()) return false;
    if (yes(IS_ENTITY_A_PED, thing)) {
        if (animal) *animal = thing;
        return true;
    }
    if (vh::invoke<int>(BAGS_CARRIED, ped) == 0) return true;
    // The first one is the bag: is there an animal in the other hand? The game's list of what is carried in one of its ways
    for (int way = 0; way < 4; ++way) {
        const auto* list = reinterpret_cast<const uint8_t*>(vh::invoke<uint64_t>(CARRIED_LIST, ped, way, 0));
        if (!list) continue;
        uint32_t count, size, flags;
        memcpy(&count, list + 8, 4), memcpy(&size, list + 0x10, 4), memcpy(&flags, list + 0x14, 4);
        if (size != sizeof(Entity) || flags & 1) continue;
        for (uint32_t i = 0; i < std::min(count, 6u); ++i) {
            Entity other;
            memcpy(&other, list + 0x28 + i * sizeof other, sizeof other);
            if (!valid(other) || !yes(IS_ENTITY_A_PED, other)) continue;
            if (animal) *animal = other;
            return true;
        }
    }
    return false;
}

// ---- Handing over an animal -----------------------------------------------------------------------------------------
// The very one that lies in the car, never a copy, and nothing is ever deleted: the animal is the player's.

bool same(const Entity& a, const Entity& b) { return !memcmp(&a, &b, sizeof a); }
bool in_car(const Entity& body) {
    return std::any_of(g->bodies.begin(), g->bodies.end(), [&](const Body& b) { return same(b.handle, body); });
}
bool in_hands(const Entity& body) {
    Entity held;
    return hands_taken(&held) && same(held, body);
}

bool give(const Entity& body, const Guid& item) {
    const Entity ped = player();
    const int inv = current_inventory();
    if (!g->animals_ok || !inv || !ped.valid() || !valid(body) || hands_taken()) {
        log("animal: not found in the car");
        return false;
    }
    uint32_t way = 0;
    for (int i = 0; i < 3 && !way; ++i) way = vh::invoke<uint32_t>(CARRIABLE_WAY, body, i);  // the ways to carry this animal
    if (!way) {
        log("animal: no way to carry it");
        return false;
    }
    vh::invoke<void>(REQUEST_CARRIABLE_CONFIG, way, ped);
    Taking t;
    t.inv = inv, t.animal = true, t.step = Step::WAY, t.thing = body, t.thing_id = item, t.way = way;
    g->taking = std::move(t);
    g->has_taking = true;
    return true;
}

void not_given(const char* why) {
    const Taking& t = g->taking;
    log("animal: not handed over: %s", why);
    const bool inside = in_car(t.thing);
    // Out of the car, but not in the hands: it must not stay hidden
    if (!inside && t.step != Step::WAY && valid(t.thing)) vh::invoke<void>(SET_ENTITY_VISIBLE, t.thing, 1);
    taking_over(inside ? g->t->not_given : nullptr);
}

constexpr uint32_t USE_NUMBER_AT = 0x3EA4A85;  // as ADD_NUMBER_AT, for the command that takes an item away

void use_item(int inv, const Guid& id) {
    uint32_t code[2] = {};
    if (!read(reader.base + USE_NUMBER_AT, code, sizeof code) || code[0] != 0xFBC36CF7 || code[1] != 0x5C1D1191) {
        log("animal: other version of the game, its item stays");
        return;
    }
    Buffer request;
    const auto put = [&](int at, const auto& v) { memcpy(request.b + at, &v, sizeof v); };
    put(0x00, reader.base + USE_NUMBER_AT - 0x10);
    put(0x08, 0x9E01FDABu);  // the reason: the game's own transfer
    put(0x18, id);
    put(0x28, 1u);
    log("animal: its item asked away: %08X", vh::invoke<uint32_t>(INVENTORY_USE_ITEM, inv, &request));
}

void hand_over() {
    Taking& t = g->taking;
    const Entity ped = player();
    if (!ped.valid() || !valid(t.thing)) {
        not_given("the character or the animal is gone");
    } else if (t.step == Step::WAY) {
        if (yes(HAS_CARRIABLE_CONFIG_LOADED, t.way, ped)) next_step(Step::HANDS);
        else if (t.time > 4) not_given("way to carry it not loaded");
    } else if (t.step == Step::HANDS) {
        if (in_hands(t.thing)) {
            log("animal: in the hands after %.2f s, asked %d times", t.time, t.asked);
            vh::invoke<void>(SET_ENTITY_VISIBLE, t.thing, 1);
            next_step(Step::RELEASED);
        } else if (t.time > 2.5) {
            not_given("it does not come into the hands");
        } else {
            // Asked for in the car it only comes out and would fall down. Asked for again, now lying free, it comes into
            // the hands. Hidden until then, as it was in the car.
            if (t.time >= t.next && t.asked < 5) {
                ++t.asked, t.next = t.time + 0.25;
                vh::invoke<void>(TASK_CARRIABLE, t.thing, 0, ped, 0, 0);  // 0: the game chooses hand, hands or shoulders
            }
            vh::invoke<void>(SET_ENTITY_VISIBLE, t.thing, 0);
        }
    } else {  // out of the car's list by itself, but its item stays and would be counted as a second animal
        Record r;
        const bool listed = in_car(t.thing), item = !t.thing_id.empty() && read_record(t.inv, t.thing_id, r);
        if (item && !listed && !t.spent && in_hands(t.thing)) {  // only ever with the animal in the hands
            t.spent = true;
            use_item(t.inv, t.thing_id);
        } else if ((!listed && !item && t.time > 0.5) || t.time > 3) {
            log("animal: handed over after %.2f s, still in the car's list: %d, item still there: %d", t.time, listed, item);
            taking_over();
            g->watch_timer = WATCH_EVERY;
        }
    }
}

// A person carried here who now lies in the car: only the game's own X gets them out again. They are not in the list of what
// lies in the car, so it goes by who was in the hands and is still at the car.
void note_person() {
    Entity held;
    if (!hands_taken(&held) || !held.valid() || !nativeExists(IS_PED_HUMAN) || !yes(IS_PED_HUMAN, held)) return;
    if (std::any_of(g->persons.begin(), g->persons.end(), [&](const Entity& e) { return same(e, held); })) return;
    g->persons.push_back(held);
    log("a person is carried");
}
bool person_here() {
    std::vector<Entity>& all = g->persons;
    all.erase(std::remove_if(all.begin(), all.end(), [](const Entity& e) { return !valid(e); }), all.end());
    if (all.empty()) return false;
    Entity held;
    hands_taken(&held);
    const Vector3 c = at_offset(g->car, 0, 0, 0);
    return std::any_of(all.begin(), all.end(), [&](const Entity& e) {
        if (same(e, held)) return false;
        const Vector3 p = vh::invoke<Vector3>(GET_ENTITY_COORDS, e, 0);
        return (p.x - c.x) * (p.x - c.x) + (p.y - c.y) * (p.y - c.y) + (p.z - c.z) * (p.z - c.z) < 16;
    });
}

// The bodies in the car the player stands at. True: something else lies in it than before.
bool follow(double dt) {
    const bool on = g->at_trunk && g->options.browse && !g->options.automatic && g->screen_ok && g->animals_ok && !reader.dead && reader.base;
    if (!on || !same(g->bodies_car, g->car)) g->bodies.clear(), g->bodies_car = on ? g->car : Entity{}, g->bodies_timer = 0;
    g->bodies_timer -= dt;
    if (!on || g->bodies_timer > 0) return false;
    g->bodies_timer = 0.2;
    std::vector<Body> now;
    if (!lying::look_into(g->car, now)) {
        if (++g->bodies_failed >= 5) {  // not just a car that is about to go
            g->animals_ok = false;
            log("animals: what lies in the car cannot be read");
        }
        return false;
    }
    g->bodies_failed = 0;
    now.erase(std::remove_if(now.begin(), now.end(), [](const Body& b) { return !valid(b.handle) || !yes(IS_ENTITY_A_PED, b.handle); }), now.end());
    if (now == g->bodies) return false;
    for (const Body& b : now) log("animal in the car: %08X, item %s", b.ref, hex(b.item).c_str());
    g->bodies = std::move(now);
    return true;
}

void update_taking(double dt) {
    if (!g->has_taking) return;
    Taking& t = g->taking;
    t.time += dt;
    if (g->fault || current_inventory() != t.inv) {
        ++spawn.ticket;
        if (t.animal) not_given("other character");
        else taking_over();
        return;
    }
    if (t.animal) {
        hand_over();
        return;
    }
    if (t.storing) {
        store_step();
        return;
    }
    switch (t.step) {
    case Step::NEXT:
        take_next();
        return;
    case Step::BAG:
        for (const Bag& bag : carried_bags(t.inv)) {
            if (t.known.count(bag.id)) continue;
            log("take: new bag %s after %.2f s", hex(bag.id).c_str(), t.time);
            t.fresh.push_back(bag);
            next_step(Step::NEXT);
            return;
        }
        if (t.time <= 3) return;
        if (!t.kinds.empty() && add_bag(t.inv, t.holder, take_first(t.kinds), t.slot)) {
            t.time = 0;
        } else {
            log("take: no bag came");
            next_step(Step::MOVED);
        }
        return;
    case Step::SEND: {  // one at a time
        if (t.time <= 0.15 && !sent_done()) return;
        t.time = 0;
        if (t.sending.empty()) {
            next_step(Step::SETTLE);
            return;
        }
        const Shift part = take_first(t.sending);
        if (send(t.inv, part)) {
            t.sent = true;
        } else {
            t.left += part.n;
            for (const Shift& rest : t.sending) t.left += rest.n;
            next_step(Step::MOVED);
        }
        return;
    }
    case Step::SETTLE:
        if (t.time > 0.6 || (t.time > 0.05 && sent_done())) next_step(t.last ? Step::MOVED : Step::NEXT);
        return;
    case Step::MOVED: {
        if (t.time <= 0.6 && (t.time <= 0.05 || !sent_done())) return;
        describe_carried("moved", carried_bags(t.inv));
        if (!t.sent) {
            taking_over(g->t->not_taken);
            return;
        }
        t.show = t.fresh;
        if (t.fresh.empty() && nothing_on_back()) {  // carried, but nothing to be seen: left from before
            Bag bag;
            bag.id = t.to.id, bag.place = t.to.place, bag.item = t.to.item;
            t.show = {bag};
        }
        next_step(Step::SHOW);
        return;
    }
    case Step::BACK:
        if (t.time <= 0.15 && !sent_done()) return;
        t.time = 0;
        if (t.sending.empty()) taking_over(t.stuck ? g->t->bag_hidden : g->t->taken_back);
        else if (!send(t.inv, take_first(t.sending))) t.stuck = true;
        return;
    default:
        show_bag();
    }
}

// ---- The screen of the bags, drawn by screen.h ----------------------------------------------------------------------

// What loot is worth: the most that any buyer pays, which is also what the game's own list of a bag adds up. Only read,
// from the game's sorted table of the buyers' prices: entries of an item and its prices, each a list of currency and amount.
constexpr uint64_t PRICES_AT = 0xABB9AA8, PRICES_TABLE = 0x60;
constexpr uint32_t CASH = 0x7C407083;

double read_price(uint32_t item) {
    uint64_t at = 0;
    struct { uint64_t table; uint16_t count; uint8_t rest[6]; } head;
    if (!reader.base || reader.dead || !read(reader.base + PRICES_AT, &at, 8) || !read(at + PRICES_TABLE, &head, sizeof head)) return 0;
    for (int low = 0, high = int(head.count) - 1; low <= high;) {
        const int middle = (low + high) / 2;
        uint8_t entry[0x28];
        uint32_t key;
        if (!read(head.table + uint64_t(middle) * sizeof entry, entry, sizeof entry)) return 0;
        memcpy(&key, entry, 4);
        if (key != item) {
            if (key < item) low = middle + 1;
            else high = middle - 1;
            continue;
        }
        uint64_t list;
        uint16_t count;
        uint32_t most = 0;
        memcpy(&list, entry + 0x18, 8), memcpy(&count, entry + 0x20, 2);
        for (int i = 0; i < std::min<int>(count, 32); ++i) {
            uint8_t price[0x30];
            uint64_t costs;
            uint16_t many;
            uint32_t cost[2];
            if (!read(list + uint64_t(i) * sizeof price, price, sizeof price)) break;
            memcpy(&costs, price + 0x10, 8), memcpy(&many, price + 0x18, 2);
            if (many && read(costs, cost, sizeof cost) && cost[0] == CASH) most = std::max(most, cost[1]);
        }
        return most < 1000000 ? most : 0;
    }
    return 0;
}
double price_of(uint32_t item) {
    const auto known = g->prices.find(item);
    return known == g->prices.end() ? 0 : known->second;
}
void update_prices() {  // one a tick: some twenty small reads
    for (const Bag& bag : g->snapshot)
        for (const core::Stack& s : bag.stacks) {
            if (g->prices.count(s.item)) continue;
            const double price = g->prices[s.item] = read_price(s.item);
            log("worth of %s: %.0f", core::name_of(s.item).c_str(), price);
            return;
        }
    for (const Other& o : g->others) {
        if (g->prices.count(o.item)) continue;
        g->prices[o.item] = read_price(o.item);
        return;
    }
}

// The game's own words, in the language of the player: "Canada Goose (Pristine)". Empty with a ViceHook before 0.16.
int (*label_of)(uint32_t label, char* out, int cap) = nullptr;
std::string animal_name(uint32_t item) {
    char out[256] = {};
    const int n = item && label_of ? label_of(item, out, sizeof out) : 0;
    return n > 0 && n < int(sizeof out) ? std::string(out, size_t(n)) : "";
}

std::string loot_name(uint32_t item) {
    const core::Loot* known = core::loot(item);
    std::string name = known ? known->name : g->t->other;
    for (const auto& kind : KINDS)
        if (kind.item == item) name = kind.name;
    if (g->t == &PORTUGUESE)
        for (const auto& pair : NAMES_PORTUGUESE)
            if (name == pair[0]) return pair[1];
    return name;
}

// Several records of the same loot are one row. The most valuable first, as in the game's own list, and in order
// again after every change.
std::vector<screen::Shown> bags_shown() {
    std::vector<screen::Shown> list;
    for (const Bag& bag : g->snapshot) {
        if (bag.place != g->screen_place) continue;
        screen::Shown b;
        b.bag = bag;
        for (const core::Stack& s : bag.stacks) {
            auto row = std::find_if(b.rows.begin(), b.rows.end(), [&](const screen::Row& r) { return r.item == s.item; });
            if (row == b.rows.end()) row = b.rows.emplace(b.rows.end()), row->item = s.item;
            row->quantity += s.quantity;
            row->parts.push_back(s);
        }
        for (screen::Row& r : b.rows) r.worth = price_of(r.item) * double(r.quantity), b.worth += r.worth;
        std::stable_sort(b.rows.begin(), b.rows.end(), [](const screen::Row& x, const screen::Row& y) { return x.worth > y.worth; });
        list.push_back(std::move(b));
    }
    std::stable_sort(list.begin(), list.end(), [](const screen::Shown& x, const screen::Shown& y) { return x.worth > y.worth; });
    // Behind them the animals: each body once, together with its item if it has one
    std::vector<screen::Shown> animals;
    for (const Other& o : g->others) {
        if (o.place != g->screen_place) continue;
        screen::Shown a;
        a.other = true, a.bag.id = o.id, a.bag.place = o.place, a.item = o.item;
        animals.push_back(std::move(a));
    }
    const auto linked = [](const Guid& id) { return std::any_of(g->bodies.begin(), g->bodies.end(), [&](const Body& b) { return b.item == id; }); };
    const auto here = g->trunks.find(g->screen_place);
    if (here != g->trunks.end() && here->second == g->car_id)
        for (const Body& body : g->bodies) {
            auto mine = std::find_if(animals.begin(), animals.end(), [&](const screen::Shown& a) { return a.bag.id == body.item; });
            if (mine == animals.end())  // not linked yet, or still with the item it had before: the one no other animal has
                mine = std::find_if(animals.begin(), animals.end(), [&](const screen::Shown& a) { return a.body.empty() && !linked(a.bag.id); });
            if (mine == animals.end()) {
                mine = animals.emplace(animals.end());
                mine->other = true, mine->bag.place = g->screen_place;
                mine->bag.id = body.item;
                if (body.item.empty()) memcpy(mine->bag.id.v, &body.handle, 16);
            }
            memcpy(mine->body.v, &body.handle, 16);
            if (nativeExists(GET_ENTITY_MODEL)) mine->model = vh::invoke<uint64_t>(GET_ENTITY_MODEL, body.handle);
        }
    std::move(animals.begin(), animals.end(), std::back_inserter(list));
    return list;
}

screen::Room take_room(const screen::Row& loot) {
    screen::Room room;
    const int inv = current_inventory();
    const double size = core::size_of(loot.item);
    if (!inv || size <= 0) return room;
    const std::vector<Bag> bags = carried_bags(inv);
    for (const Bag& bag : bags) room.carried += room_in(core::fill_of(bag), size);
    room.one = room_in(0, size);
    room.both = bags.size() >= 2;
    room.most = room.carried + std::max(2 - int(bags.size()), 0) * room.one;
    return room;
}

bool has_space() {
    const int inv = current_inventory();
    Record trunk;
    if (!inv || !read_record(inv, g->screen_place, trunk)) return false;
    const std::vector<Record> inside = children(inv, g->screen_place);
    if (free_space(trunk, inside)) return true;
    for (const Bag& bag : own_bags(inv))
        if (!into_bags(inv, inside, bag, true).empty()) return true;
    return false;
}

void quiet_control(Native native, uint32_t control) {
    if (native == SET_INPUT_EXCLUSIVE) vh::invoke<void>(native, 0, control);
    else vh::invoke<void>(native, 0, control, 0);
}

// The HUD and the game's own prompts would show through the screen. Only what was hidden here is shown again.
// While a reason to disable the controls is set, "Open" on the trunk is not offered.
void hide_hud(bool hidden) {
    if (hidden) {
        for (uint32_t control : HUD_CONTROLS) quiet_control(DISABLE_CONTROL_ACTION, control);
        vh::invoke<void>(SET_HUD_ENABLED, 0);
        vh::invoke<void>(SET_SHOW_MINIMAP_OVERRIDE, 0);
    }
    if (hidden == g->hud_hidden) return;
    g->hud_hidden = hidden;
    if (!hidden) {
        vh::invoke<void>(SET_HUD_ENABLED, 1);
        vh::invoke<void>(SET_SHOW_MINIMAP_OVERRIDE, 1);
    }
    vh::invoke<void>(hidden ? CONTROLS_OFF : CONTROLS_ON, joaat("smart_trunk"));
    log("HUD %s", hidden ? "hidden" : "shown again");
}

void close_screen() {
    if (!g->screen.is_open) return;
    g->screen.close();
    g->moving = Moving();
    g->api->hud_set_visible(g->api->context, g->hud, 0);
    log("screen closed");
}

// The bags are managed on the screen, and only there. The automatic leaves nothing to manage.
bool manages() { return g->options.browse && !g->options.automatic && g->screen_ok; }
bool can_browse(const Guid& place) { return manages() && !g->fault && g->trunks.count(place); }  // also an empty one: bags can be stored there

void wait_for_it() {  // the work goes on behind the screen, then the bags are read again
    g->moving = Moving();
    g->moving.on = g->moving.wait = true;
    g->moving.time = 1;
}

void show_screen(const Guid& place) {
    g->screen_place = place;
    g->screen_seen = g->snapshots;
    g->moving = Moving();
    screen::Host h;
    h.bags = bags_shown;
    h.name = loot_name;
    h.animal = animal_name;
    h.price = price_of;
    h.can_tidy = [] { return untidy(g->screen_place); };
    h.has_space = has_space;
    h.carried = [] {
        int all = 0;
        const int own = int(own_bags(current_inventory(), &all).size());
        return std::make_pair(own, all);
    };
    h.take_room = take_room;
    h.tidy = [] { tidy(g->screen_place, true), wait_for_it(); };
    h.store = [] { store(g->screen_place), wait_for_it(); };
    h.take_bag = [](const screen::Shown& b) { take(b.bag.stacks, b.bag, INT64_MAX, true), wait_for_it(); };
    h.take_other = [](const screen::Shown& a) {
        Entity body;
        memcpy(&body, a.body.v, 16);
        if (give(body, a.bag.id)) return;
        log("the game's list for what is no bag");  // its body was not found: the game hands it over
        g->game_list = true;
        say(g->t->game_list);
    };
    h.take = [](const screen::Row& loot, const screen::Shown& from, int64_t n) { take(loot.parts, from.bag, n, false), wait_for_it(); };
    h.move = [](const screen::Row& loot, const screen::Shown& from, const screen::Shown& to, int64_t n) {
        Moving m;
        m.on = true, m.inv = current_inventory();
        for (const core::Stack& s : loot.parts) {
            const int64_t some = std::min(s.quantity, n);
            if (some > 0) m.parts.push_back(shift_of(s, from.bag.id, target_of(to.bag), some));
            n -= some;
        }
        g->moving = std::move(m);
    };
    KeroPadStateV1 pad = {};
    pad.size = sizeof pad;
    g->screen.input.pad_used = g->api->pad_state(g->api->context, &pad) == KEROSENE_OK && pad.in_use;
    g->screen.open(g->api, g->t, std::move(h));
    g->mouse_known = g->mouse_moves = false;
    g->api->hud_set_visible(g->api->context, g->hud, 1);
    g->api->hud_redraw(g->api->context, g->hud);
}

void KEROSENE_CALL on_draw(void*, const KeroHudFrameV1* frame) {
    if (g) g->screen.draw(frame);
}

void update_moving(double dt) {
    Moving& m = g->moving;
    if (m.wait) {  // tidying, taking or storing goes on
        m.wait = g->has_taking || working();
        return;
    }
    m.time += dt;
    if (!m.parts.empty()) {  // one at a time
        if (m.sent && m.time <= 0.15 && !sent_done()) return;
        m.time = 0, m.sent = true;
        if (!m.inv || !send(m.inv, take_first(m.parts))) {
            m.parts.clear();
            say(g->t->stopped);
        }
    } else if (!m.read) {
        if (m.time <= 0.6 && (m.time <= 0.05 || !sent_done())) return;
        g->has_job = false;
        m.read = true, m.seen = g->snapshots;
        start(Mode::WATCH);
    } else if (g->snapshots != m.seen || m.time > 6) {
        m = Moving();
        g->screen.busy = false;
        g->screen_seen = g->snapshots;
        g->screen.refresh();
    }
}

// The pointer: ViceHook gives it, also while the launcher holds the mouse for looking around. Where it does not, what the
// mouse has turned the camera moves it, see keep_camera().
void update_pointer(bool& left, bool& right, int& wheel) {
    blockGameInput(VH_BLOCK_MOUSE_POINTER);
    VhMouse m = {};
    m.size = sizeof m;
    if (!getMouseState(&m)) return;
    left = (m.buttons & 1) != 0, right = (m.buttons & 2) != 0;
    if (g->mouse_known) {
        wheel = (m.wheel - g->wheel) / 120;
        if (std::fabs(m.x - g->mouse_x) > 0.0002f || std::fabs(m.y - g->mouse_y) > 0.0002f) {
            if (!g->mouse_moves) log("pointer: the mouse at %.2f %.2f", m.x, m.y);
            g->mouse_moves = true;
            g->screen.point_at(m.x * g->screen.wide(), m.y * screen::HEIGHT);
            g->mouse_x = m.x, g->mouse_y = m.y;
        }
        g->wheel += wheel * 120;
        return;
    }
    g->mouse_known = true, g->mouse_x = m.x, g->mouse_y = m.y, g->wheel = m.wheel;
}

void update_screen(double dt) {
    if (manages() && !g->fault) update_prices();
    const bool menu = (g->api->get_state(g->api->context) & KEROSENE_STATE_MENU_OPEN) != 0;
    if (g->screen.is_open) {
        if (g->fault || !g->at_trunk || !manages() || menu) {
            close_screen();
        } else if (g->screen.waited > 1.5 && !g->screen.drawn) {  // turned off by the player, or hidden for a recording
            log("screen: it is never drawn");
            close_screen();
            say(g->t->screen_failed);
        } else {
            if (g->moving.on) {
                update_moving(dt);
            } else if (g->screen_seen != g->snapshots) {
                g->screen_seen = g->snapshots;
                g->screen.refresh();
            }
            bool left = false, right = false;
            int wheel = 0;
            update_pointer(left, right, wheel);
            if (!g->screen.update(dt, left, right, wheel)) close_screen();
        }
    }
    hide_hud(g->screen.is_open);
}

// With the bags in our screen, X opens it in place of the game's own list. The game does not get the X then. Only at a
// trunk whose bags can be shown: anywhere else X is the game's.
void update_x(double dt) {
    if (!g->options.browse || !g->screen_ok) return;  // also with the automatic: it lets go of the X
    KeroPadStateV1 pad = {};
    pad.size = sizeof pad;
    const bool down = g->api->pad_state(g->api->context, &pad) == KEROSENE_OK && ((pad.buttons | pad.pressed) & BUTTON_X) != 0;
    bool pressed = down && !g->x_was;
    g->x_was = down;
    bool ours = ((g->has_x && can_browse(g->x_place)) || g->early) && g->at_trunk && !g->has_taking && !g->screen.is_open && !g->game_list && g->menu_closed_for >= AFTER_MENU;
    // The game's own loadout is there while LB is held, in slow motion, and its X puts the long guns away. The slow
    // motion tells it on the keyboard as well.
    if (ours) ours = !(pad.buttons & KEROSENE_PAD_LB) && !(vh::invoke<float>(GET_SCRIPT_TIME_SCALE) < SLOW);
    if (ours != g->x_ours) log("X at the trunk: %s", ours ? "ours" : "the game's");
    g->x_ours = ours;
    g->early_press = g->at_trunk ? g->early_press - dt : 0;
    if (!ours) return;
    pressed = pressed || (!down && yes(IS_CONTROL_JUST_PRESSED, 0, LIST_CONTROL));  // the same control on the keyboard
    // "Disabled" is not enough, the game's list reads it all the same. Exclusive to scripts it does not; asked for every tick.
    quiet_control(SET_INPUT_EXCLUSIVE, LIST_CONTROL);
    holdGamePad(own_module, ADDON_NAME, BUTTON_X);
    if (g->early) {  // right after loading: opens the screen as soon as the bags are known
        if (pressed || g->early_press > 0) g->early_press = 1;
        return;
    }
    if (!pressed && g->early_press <= 0) return;
    g->early_press = 0;
    log("X opens the screen");
    const Guid place = g->x_place;
    hide_prompt();
    show_screen(place);
}

// Nothing reaches the game while the screen is open, and not the press that closed it either: until everything is let go.
void keep_controls(double dt) {
    if (g->screen.is_open) {
        g->keep_left = 0.3, g->keep_for = 0;
    } else if (g->keep_left > 0) {
        g->screen.input.poll(g->api, dt);
        g->keep_for += dt;
        if (!g->screen.input.any_held || g->keep_for > 3) g->keep_left -= dt;
    }
    if (g->keep_left <= 0) return;
    g->api->input_capture(g->api->context, KEROSENE_CAPTURE_KEYBOARD | KEROSENE_CAPTURE_PAD | KEROSENE_CAPTURE_MOUSE);
    quiet_control(SET_INPUT_EXCLUSIVE, LIST_CONTROL);
    for (uint32_t control : PAUSE_CONTROLS) {  // Esc leaves the screen, so it must not open the pause menu
        vh::invoke<void>(SET_INPUT_EXCLUSIVE, 0, control);
        vh::invoke<void>(DISABLE_CONTROL_ACTION, 0, control, 1);
        vh::invoke<void>(DISABLE_CONTROL_ACTION, 2, control, 1);
    }
}

// What is seen behind the screen is a camera of our own that does not move: the mouse turns the game's own directly, and
// it would tremble when it is put back every tick.
void still_camera(bool on) {
    if (on && !g->still) {
        g->still = -1;  // one try each time the screen is opened
        const Vector3 at = vh::invoke<Vector3>(GET_GAMEPLAY_CAM_COORD), turn = vh::invoke<Vector3>(GET_GAMEPLAY_CAM_ROT, 2);  // radians
        const float fov = vh::invoke<float>(GET_GAMEPLAY_CAM_FOV);
        const int cam = fov >= 10 && fov <= 130 ? vh::invoke<int>(CREATE_CAMERA_WITH_PARAMS, joaat("DEFAULT_SCRIPTED_CAMERA"), at, turn, fov, 1, 2) : 0;
        log("camera: %s", cam > 0 ? "still" : "no still one");
        if (cam <= 0) return;
        g->still = cam;
        vh::invoke<void>(SET_CAM_ACTIVE, cam, 1);
        vh::invoke<void>(RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
    } else if (!on) {
        if (g->still > 0) {
            vh::invoke<void>(RENDER_SCRIPT_CAMS, 0, 0, 0, 1, 0, 0);
            vh::invoke<void>(SET_CAM_ACTIVE, g->still, 0);
            vh::invoke<void>(DESTROY_CAM, g->still, 0);
            log("camera: the game's again");
        }
        g->still = 0;
    }
}

void keep_camera() {
    if (!g->screen.is_open) {
        g->has_angle = false;
        still_camera(false);
        return;
    }
    still_camera(true);
    for (uint32_t control : LOOK_CONTROLS) {
        quiet_control(SET_INPUT_EXCLUSIVE, control);
        quiet_control(DISABLE_CONTROL_ACTION, control);
    }
    const float heading = vh::invoke<float>(GET_CAM_RELATIVE_HEADING), pitch = vh::invoke<float>(GET_CAM_RELATIVE_PITCH);
    if (!std::isfinite(heading) || !std::isfinite(pitch)) return;
    if (!g->has_angle) {
        g->has_angle = true, g->heading = heading, g->pitch = pitch;
        return;
    }
    const float turned = std::remainder(heading - g->heading, 6.2831853f), raised = pitch - g->pitch;
    if (std::fabs(turned) < 0.0002f && std::fabs(raised) < 0.0002f) return;
    vh::invoke<void>(SET_CAM_RELATIVE_HEADING_AND_PITCH, g->heading, g->pitch, 1.f);
    if (!g->mouse_moves) g->screen.point_by(-turned * POINTER_SPEED, -raised * POINTER_SPEED);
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
            if (can_browse(place)) {
                hide_prompt();
                show_screen(place);
            } else {
                darken();
                tidy(place, false);
            }
            return;
        }
    }
    g->prompt_timer += dt;
    // Walking up with the X already pressed: the game must not be faster with its own list
    if (g->prompt_timer < (manages() && !g->at_trunk ? 0.05 : TRUNK_CHECK_EVERY)) return;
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
    g->early = false;
    if (g->at_trunk && !was && !(g->cars_known && g->cars.empty())) g->watch_timer = WATCH_EVERY;  // a car may just have come out of the garage
    g->behind_for = g->at_trunk ? g->behind_for + passed : 0;
    if (!g->at_trunk || (g->behind_for < BEHIND_FOR && !manages())) {
        if (!g->at_trunk) reason("not behind the car"), g->game_list = false;
        hide_prompt();
        return;
    }
    if (g->screen_ok) note_person();
    if (g->screen.is_open || g->has_taking) {
        reason(g->has_taking ? "loot is being taken" : "the screen is open");
        hide_prompt();
        return;
    }
    if (g->options.automatic) {
        reason("the automatic is on");
        hide_prompt();
        g->has_x = false;
        return;
    }
    if (working()) {
        g->has_x = false;
        darken();
        return;
    }
    if (!g->has_snapshot || !has_doors()) {
        reason(g->has_snapshot ? "no doors, no trunk" : "bags not read yet");
        g->early = !g->has_snapshot && manages() && g->behind_for < 8 && has_doors() && !hands_taken() && !person_here() &&  // not for ever
                   vh::invoke<float>(GET_VEHICLE_DOOR_ANGLE_RATIO, g->car, 5) >= LID_OPEN;
        hide_prompt();
        return;
    }
    const auto place = std::find_if(g->trunks.begin(), g->trunks.end(), [](const auto& t) { return t.second == g->car_id; });
    if (place == g->trunks.end()) {
        reason("hidden, trunk of this car not found");
        hide_prompt();
        return;
    }
    const bool person = person_here(), others = can_browse(place->first) && (hands_taken() || person), browse = can_browse(place->first) && !others;
    if (others) g->game_list = false;
    if (browse) {
        const bool open = vh::invoke<float>(GET_VEHICLE_DOOR_ANGLE_RATIO, g->car, 5) >= LID_OPEN;
        if (open || !g->options.closed) {
            reason(open ? "trunk open, X shows the bags" : "trunk closed");
            hide_prompt();
            g->has_x = open;
            g->x_place = place->first;
            return;
        }
        if (g->behind_for < BEHIND_FOR) {  // only the prompt waits
            hide_prompt();
            return;
        }
    } else if (others) {
        reason(person ? "a person is in the car, X is the game's" : "something else is carried, X is the game's");
        hide_prompt();
        g->has_x = false;
        return;
    }
    const bool can_tidy = untidy(place->first), bright = browse || can_tidy;
    if (can_tidy) gesture_load();
    if (!bright && !g->options.nothing) {
        reason("nothing to tidy, not shown");
        hide_prompt();
        return;
    }
    const char* label = browse ? g->t->browse_prompt : bright ? g->t->prompt : g->t->prompt_nothing;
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

FILE* data_file(const char* file, const wchar_t* mode) {
    char folder[1024];
    wchar_t path[1100];
    if (g->api->get_data_dir(g->api->context, folder, sizeof folder) != KEROSENE_OK) return nullptr;
    const std::string name = std::string(folder) + file;
    return MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, path, 1100) ? _wfopen(path, mode) : nullptr;
}

void load_options() {
    FILE* f = data_file("options.txt", L"rb");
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
    FILE* f = data_file("options.txt", L"wb");
    if (!f) {
        log("options could not be saved");
        return;
    }
    for (const OptionRow& row : ROWS) fprintf(f, "%s=%d\n", row.key, int(g->options.*row.value));
    fclose(f);
}

// The menu only shows what matters now
void show_rows() {
    const bool automatic = g->options.automatic, screen = manages();
    for (size_t i = 0; i < std::size(ROWS); ++i) {
        const auto value = ROWS[i].value;
        const bool hidden = value == &Options::browse ? automatic : value == &Options::closed ? !screen
            : value == &Options::nothing || value == &Options::movement ? automatic || screen : false;
        if (g->rows[i]) g->api->item_set_visible(g->api->context, g->rows[i], !hidden);
    }
}

void set_auto(bool on) {
    if (g->options.automatic == on) return;
    g->options.automatic = on;
    g->watcher.reset();
    g->tidy_trunks = on;  // also what was put in while it was off
    g->api->item_set_toggle(g->api->context, g->auto_row, on);
    save_options();
    log("automatic %s", on ? "on" : "off");
    show_rows();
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
    if (row.value == &Options::mix) g->tidy_trunks = g->options.automatic;  // what is in one bag now may not be any more, or the other way round
    show_rows();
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
    if (!g->fault && follow(dt) && !g->moving.on) g->screen_seen = -1;  // shown again
    update_screen(dt);
    update_taking(dt);
    update_x(dt);
    keep_controls(dt);
    keep_camera();
    update_prompt(dt);
    gesture_update(dt);
    if (g->fault) return;
    if (g->has_job) {
        step();
    } else if (g->has_work) {
        work_off(dt);
    } else if (g->tidy_trunks && !g->has_taking && !g->screen.is_open) {
        g->tidy_trunks = false;
        start(Mode::AUTO, true);
    } else if (g->options.automatic || g->at_trunk || (!g->has_snapshot && manages())) {
        g->watch_timer += dt;
        if (g->watch_timer >= (!g->has_snapshot ? FIRST_LOOK_AFTER : g->cars_known && g->cars.empty() ? FIND_CARS_EVERY : WATCH_EVERY)) {
            g->watch_timer = 0;
            start(Mode::WATCH);
        }
    }
}

void clean_up() {
    if (!g) return;
    if (g->has_taking && g->taking.animal) not_given("reload");
    hide_prompt();
    close_screen();
    hide_hud(false);
    still_camera(false);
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
    core::told.clear();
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
    for (Native native : NEEDED_FOR_SCREEN)
        if (!nativeExists(native)) {
            g->screen_ok = false;
            log("no screen of the bags, native %016llX is missing", (unsigned long long)native);
        }
    if (const HMODULE vicehook = GetModuleHandleA("ViceHook.dll")) {
        const auto find = [&](auto& function, const char* name) { function = reinterpret_cast<std::decay_t<decltype(function)>>(reinterpret_cast<void*>(GetProcAddress(vicehook, name))); };
        find(label_of, "textLabelGet");
        screen::Direct& d = screen::direct;
        find(d.rect, "drawRect"), find(d.poly, "drawPoly"), find(d.create, "createTexture"), find(d.image, "drawImage"), find(d.part, "drawImagePart"), find(d.info, "getImageInfo");
        if (!d.all()) log("no pictures on the screen, this ViceHook is too old for them");
    }
    for (Native native : NEEDED_FOR_ANIMALS) g->animals_ok = g->animals_ok && nativeExists(native);
    KeroHudDescV1 hud = {};
    hud.size = sizeof hud;
    hud.id = "bags", hud.name = ADDON_NAME, hud.description = g->t->browse_desc;
    hud.scale = 1, hud.flags = KEROSENE_HUD_FULLSCREEN | KEROSENE_HUD_HIDE_IN_MENU;
    hud.draw = on_draw;
    g->hud = api->hud_create(c, &hud);
    if (g->hud) api->hud_set_visible(c, g->hud, 0);
    else g->screen_ok = false, log("no screen of the bags, Kerosene gave no place to draw");
    const KeroMenu page = api->menu_create(c, ADDON_NAME);
    for (const OptionRow& row : ROWS) {
        const KeroItem item = api->add_toggle(c, page, g->t->*row.label, g->t->*row.description, g->options.*row.value, on_option, const_cast<OptionRow*>(&row));
        if (row.value == &Options::automatic) g->auto_row = item;
        g->rows[&row - ROWS] = item;
    }
    show_rows();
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
    if (why == DLL_PROCESS_ATTACH) {
        own_module = module;
        unloadHandlerRegister(module, on_unload);
    }
    return TRUE;
}
