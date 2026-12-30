// The screen of the bags in a trunk: choose a bag, look into it, move some of its loot into another bag or take it along.
// Only draws and asks, the same as scripts/lib/smart_trunk_screen.luau: everything that touches the game is in smart_trunk.cpp.
#pragma once
#include <cstdarg>
#include <functional>
#include <map>

#include "core.h"
#include "kerosene_addon.h"
#include "pictures.h"
#include "texts.h"

namespace screen {

using core::Bag;
using core::Guid;

struct Row {  // several records of the same loot are one row
    uint32_t item = 0;
    int64_t quantity = 0;
    std::vector<core::Stack> parts;
    double worth = 0;
};
struct Shown {  // a bag, or an animal of a hunt: no rows then
    Bag bag;
    std::vector<Row> rows;
    double worth = 0;
    bool other = false;  // an animal
    uint32_t item = 0;   // 0: it has none (yet)
    Guid body;           // the handle of the animal itself, empty if it was not found
    uint64_t model = 0;  // of its body
};
struct Room {  // for taking: at most, how many fit into the carried bags, how many into one new bag, no new one possible
    int64_t most = 0, carried = 0, one = 0;
    bool both = false;
};

struct Host {
    std::function<std::vector<Shown>()> bags;
    std::function<std::string(uint32_t)> name, animal;
    std::function<double(uint32_t)> price;  // 0: not known
    std::function<bool()> can_tidy, has_space;
    std::function<std::pair<int, int>()> carried;  // bags with loot only, all
    std::function<Room(const Row&)> take_room;
    std::function<void()> tidy, store;
    std::function<void(const Shown&)> take_bag, take_other;
    std::function<void(const Row&, const Shown&, int64_t)> take;
    std::function<void(const Row&, const Shown& from, const Shown& to, int64_t)> move;
};

enum Action { UP, DOWN, LEFT, RIGHT, ACCEPT, BACK, ALT, EXTRA, TAB_LEFT, TAB_RIGHT, ACTIONS, NONE = ACTIONS };

// ---- Buttons and keys as actions ------------------------------------------------------------------------------------

struct Input {
    static constexpr uint32_t PAD[ACTIONS] = {KEROSENE_PAD_UP, KEROSENE_PAD_DOWN, KEROSENE_PAD_LEFT, KEROSENE_PAD_RIGHT, KEROSENE_PAD_A,
        KEROSENE_PAD_B, KEROSENE_PAD_X, KEROSENE_PAD_Y, KEROSENE_PAD_LB, KEROSENE_PAD_RB};
    static constexpr uint32_t KEYS[ACTIONS] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_ESCAPE, VK_SPACE, 'F', 'Q', 'E'};
    static constexpr double FIRST = 0.38, NEXT = 0.085;  // seconds until a held direction repeats

    bool pressed[ACTIONS] = {}, was[ACTIONS] = {};
    double held[ACTIONS] = {}, next[ACTIONS] = {};
    bool pad_used = true, any_held = false;
    uint32_t pad_kind = 0;

    void open() {  // what is held now was not meant for the screen
        for (int a = 0; a < ACTIONS; ++a) was[a] = true, pressed[a] = false, next[a] = 1e9;
    }
    void poll(const KeroseneApiV1* api, double dt) {
        KeroPadStateV1 pad = {};
        pad.size = sizeof pad;
        if (api->pad_state(api->context, &pad) != KEROSENE_OK) pad = {};
        if (pad.connected) pad_kind = pad.kind;
        bool key[ACTIONS], keys = false;
        for (int a = 0; a < ACTIONS; ++a) {
            key[a] = (api->key_state(api->context, KEYS[a]) & (KEROSENE_INPUT_DOWN | KEROSENE_INPUT_PRESSED)) != 0;
            keys = keys || key[a];
        }
        const bool stick[4] = {pad.left_y > 0.6f, pad.left_y < -0.6f, pad.left_x < -0.6f, pad.left_x > 0.6f};
        any_held = keys || (pad.buttons & ~uint32_t(KEROSENE_PAD_START)) != 0;
        for (int a = 0; a < ACTIONS; ++a) {
            // While a key is held the pad does not count: launchers can pass keys on as buttons of a pad.
            const bool button = !keys && ((pad.buttons | pad.pressed) & PAD[a] || (a < 4 && stick[a]));
            const bool down = key[a] || button;
            if (down && !was[a]) pad_used = button;
            held[a] = down && was[a] ? held[a] + dt : 0;
            pressed[a] = down && !was[a];
            if (pressed[a]) next[a] = FIRST;
            if (a < 4 && down && held[a] >= next[a]) pressed[a] = true, next[a] = held[a] + NEXT;
            was[a] = down;
        }
    }
};

// ---- The screen -----------------------------------------------------------------------------------------------------

constexpr uint32_t INK = 0x26232EFF, WHITE = 0xF9F9F9FF, GREY = 0xA8A3B2FF, MUTED = 0xCDCAD6FF;
constexpr uint32_t PANEL = 0x4A455CE6, FOOT = 0x585470F2, TILE = 0x807A8299, CHOSEN = 0xD6D2D0F2;
constexpr uint32_t EDGE = 0x020204FF, KEY_INK = 0x1C1C21FF;
constexpr float HEIGHT = 1080, X0 = 110, TOP = 236, GAP = 14, LINE = 58;
constexpr float CARD_W = 190, CARD_H = 154, LOOT_W = 130, LOOT_H = 156, FOOT_H = 34;
constexpr float HEAD = TOP + CARD_H + 40;     // the name of the chosen loot, the loot below it
constexpr float SIDE = 430, SIDE_TO = 620;    // width of the panel on the right
constexpr int PLACES = 7, LINES = 2;          // shown at once: places the loot can go to, rows of loot

// ViceHook's own drawing. Kerosene cannot draw the game's pictures for an addon, and what an addon draws itself lies below
// everything it draws with Kerosene: so the areas and pictures are drawn with these, the words and buttons with Kerosene.
// Without them (an older ViceHook) Kerosene draws the areas, and names stand where the pictures would be.
struct Direct {
    void (*rect)(float x, float y, float w, float h, uint32_t rgba) = nullptr;
    void (*poly)(const float* xy, int n, uint32_t rgba) = nullptr;
    int (*create)(const char* path) = nullptr;
    void (*image)(int id, float x, float y, float w, float h, float opacity) = nullptr;
    void (*part)(int id, float sx, float sy, float sw, float sh, float x, float y, float w, float h, float opacity) = nullptr;
    BOOL (*info)(int id, int* w, int* h, int* frames, int* ms) = nullptr;
    bool all() const { return rect && poly && create && image && part && info; }
};
inline Direct direct;

inline std::string form(const char* format, ...) {
    char out[256];
    va_list args;
    va_start(args, format);
    vsnprintf(out, sizeof out, format, args);
    va_end(args);
    return out;
}
inline std::string capitals(const std::string& text) {  // also á to þ
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i) {
        uint8_t c = uint8_t(out[i]);
        if (c >= 'a' && c <= 'z') out[i] = char(c - 32);
        else if (i > 0 && uint8_t(out[i - 1]) == 0xC3 && c >= 0xA0 && c <= 0xBE && c != 0xB7) out[i] = char(c - 32);
    }
    return out;
}
constexpr double FULL = 0.982;  // not even a piece of jewelry fits (0.019)

struct Place {  // where loot can go: along with the player (no bag), or into another bag of the trunk
    int bag = -1;
    double fill = 0, size = 0;
    int64_t most = 0;
    Room room;
};
struct Hint {
    std::vector<Action> buttons;
    const char* word;
};

class Screen {
    enum Phase { BAGS, LOOT, TO };
    enum List { TOP_BAGS, TOP_LOOT, TOP_TO, LISTS };
    struct Zone {
        float x, y, w, h;
        Action act;
        std::function<void()> over, after;
    };

    const KeroseneApiV1* api = nullptr;
    const Texts* t = nullptr;
    Host host;
    Phase phase = BAGS;
    int bag = 0, row = 0, to = 0, tops[LISTS] = {};
    int64_t n = 1;
    std::vector<Shown> bags;
    std::vector<Place> places;
    int own = 0, hands = 0;
    std::string note;
    std::map<uint64_t, int> textures;  // key of a picture -> ViceHook's number for it, -1: there is none
    std::vector<Zone> zones;
    float width = 1920, px = 960, py = 540;
    float scale = 1, window_w = 1920, window_h = 1080;  // pixels
    bool pointing = false, moved = false, left_was = true, right_was = true;

public:
    Input input;
    bool is_open = false, busy = false;
    int drawn = 0;  // frames
    double waited = 0;

    void open(const KeroseneApiV1* with, const Texts* texts, Host asks) {
        api = with, t = texts, host = std::move(asks);
        phase = BAGS, bag = row = to = 0, n = 1, busy = false, note.clear(), zones.clear();
        for (int& top : tops) top = 0;
        px = width / 2, py = HEIGHT / 2;
        pointing = moved = false, left_was = right_was = true;
        drawn = 0, waited = 0;
        input.open();
        read();
        is_open = true;
    }
    void close() { is_open = busy = false, zones.clear(); }

    // The pointer. What it can touch is noted while drawing.
    void point_at(float x, float y) {
        px = std::clamp(x, 0.f, width - 1), py = std::clamp(y, 0.f, HEIGHT - 1);
        pointing = moved = true, input.pad_used = false;
    }
    void point_by(float dx, float dy) { point_at(px + dx, py + dy); }
    float wide() const { return width; }

    // The bags were read again: stay at the same bag and loot if they are still there
    void refresh() {
        const Guid at = bag < int(bags.size()) ? bags[bag].bag.id : Guid{};
        const uint32_t item = bag < int(bags.size()) && row < int(bags[bag].rows.size()) ? bags[bag].rows[row].item : 0;
        const Guid target = phase == TO && places[to].bag >= 0 ? bags[places[to].bag].bag.id : Guid{};
        read();  // maybe in another order: stay at the same bag, loot and target
        const auto same = std::find_if(bags.begin(), bags.end(), [&](const Shown& b) { return b.bag.id == at; });
        if (same == bags.end()) {
            bag = std::clamp(bag, 0, std::max(int(bags.size()) - 1, 0));
            phase = BAGS;
            return;
        }
        bag = int(same - bags.begin());
        if (same->rows.empty()) {
            phase = BAGS;
            return;
        }
        const auto loot = std::find_if(same->rows.begin(), same->rows.end(), [&](const Row& r) { return r.item == item; });
        const bool there = loot != same->rows.end();
        row = there ? int(loot - same->rows.begin()) : std::clamp(row, 0, int(same->rows.size()) - 1);
        if (phase != TO) return;
        if (!there) {
            phase = LOOT;
            return;
        }
        list_places();
        for (int i = 0; i < int(places.size()); ++i)
            if (places[i].bag >= 0 && bags[places[i].bag].bag.id == target) to = i;
        n = std::clamp<int64_t>(n, 1, loot->quantity);
    }

    // False once the player leaves
    bool update(double dt, bool left, bool right, int wheel) {
        waited += dt;
        input.poll(api, dt);
        const bool click = left && !left_was, away = right && !right_was;
        left_was = left, right_was = right;
        if (busy) return true;
        Action act = away ? BACK : NONE;
        std::function<void()> after;
        if (moved || click) {
            const Zone* z = pointing ? zone_at() : nullptr;
            const Zone at = z ? *z : Zone{0, 0, 0, 0, NONE, nullptr, nullptr};
            moved = false, pointing = true;
            if (at.over) at.over();
            if (click) act = at.act, after = at.after;
        }
        const auto pressed = [&](Action a) { return act == a || input.pressed[a]; };
        int way = int(pressed(DOWN)) - int(pressed(UP));
        const int side = int(pressed(RIGHT)) - int(pressed(LEFT));
        const bool accept = pressed(ACCEPT), back = pressed(BACK);
        if (act == NONE && (accept || back || way || side)) pointing = false;
        if (!way && wheel) way = wheel > 0 ? -1 : 1;
        if (accept || back || way || side) note.clear();
        const auto step = [](int value, int by, size_t count) { return (value + by + int(count)) % int(count); };
        const bool any = bag < int(bags.size());
        if (phase == BAGS) {
            if (back) return false;
            if (pressed(EXTRA) && host.can_tidy()) {
                busy = true, host.tidy();
            } else if (pressed(ALT) && any && bags[bag].other) {
                host.take_other(bags[bag]);
                return false;
            } else if (pressed(ALT) && any && can_take(bags[bag])) {
                busy = true, host.take_bag(bags[bag]);
            } else if (pressed(TAB_RIGHT) && own > 0) {
                if (host.has_space()) busy = true, host.store();
                else note = t->trunk_full;
            } else if (accept && any && !bags[bag].rows.empty()) {
                phase = LOOT, row = 0, tops[TOP_LOOT] = 0;
                if (after) after();
            } else if (side && any) {
                bag = step(bag, side, bags.size());
            }
        } else if (phase == LOOT) {
            if (back) phase = BAGS;
            else if (accept) phase = TO, to = 0, n = 1, tops[TOP_TO] = 0, list_places();
            else if (side) row = step(row, side, bags[bag].rows.size());
            else if (way) {  // to the other row, or on if there is only one
                const int count = int(bags[bag].rows.size()), n_across = across(SIDE);
                row = count <= n_across ? step(row, way, size_t(count)) : std::clamp(row + way * n_across, 0, count - 1);
            }
        } else {
            const Row loot = bags[bag].rows[row];
            const Place place = places[to];
            if (back) {
                phase = LOOT;
            } else if (accept) {
                if (place.most >= n) {
                    const int64_t some = n;
                    busy = true, n = 1;
                    if (place.bag >= 0) host.move(loot, bags[bag], bags[place.bag], some);
                    else phase = LOOT, host.take(loot, bags[bag], some);
                }
            } else if (way) {
                to = step(to, way, places.size());
            } else if (pressed(TAB_RIGHT)) {  // as many as fit there
                n = std::clamp<int64_t>(place.most, 1, loot.quantity);
            } else if (pressed(TAB_LEFT)) {
                n = 1;
            } else if (side) {
                n = std::clamp<int64_t>(n + side, 1, loot.quantity);
            }
        }
        return true;
    }

    void draw(const KeroHudFrameV1* frame) {
        if (!is_open) return;
        ++drawn;
        if (frame->width > 100) width = frame->width;
        if (frame->scale > 0 && frame->window_width > 0 && frame->window_height > 0) scale = frame->scale, window_w = frame->window_width, window_h = frame->window_height;
        zones.clear();
        rect(0, 0, width, HEIGHT, 0x00000080);
        text(t->title, X0, 104, 44, WHITE);
        hints(draw_bags());
        if (!pointing) return;
        api->draw_circle(api->context, px, py, 11, 0, EDGE);
        api->draw_circle(api->context, px, py, 8, 0, WHITE);
    }

private:
    void read() {
        bags = host.bags();
        std::tie(own, hands) = host.carried();
    }
    bool can_take(const Shown& b) const {  // the whole bag
        return !b.rows.empty() && hands < 2 && core::fill_of(b.bag) >= 0 && b.bag.kids == b.bag.stacks.size();
    }
    void list_places() {
        const Row& loot = bags[bag].rows[row];
        const double size = core::size_of(loot.item);
        places.assign(1, Place());
        places[0].room = host.take_room(loot);
        places[0].most = places[0].room.most;
        for (int i = 0; i < int(bags.size()); ++i) {
            if (i == bag || bags[i].other) continue;
            Place p;
            p.bag = i, p.size = size, p.fill = core::fill_of(bags[i].bag);
            if (p.fill >= 0 && size > 0) p.most = std::max<int64_t>(int64_t(std::floor((1 - p.fill) / size + 0.0001)), 0);
            places.push_back(p);
        }
        to = std::clamp(to, 0, int(places.size()) - 1);
    }
    const Zone* zone_at() const {
        for (size_t i = zones.size(); i-- > 0;) {
            const Zone& z = zones[i];
            if (px >= z.x && px < z.x + z.w && py >= z.y && py < z.y + z.h) return &z;
        }
        return nullptr;
    }
    // The first of the rows shown: the list only moves when the chosen one would be out of sight.
    int top(List list, int chosen, int rows, int total) {
        const int first = std::clamp(tops[list], chosen - rows + 1, chosen);
        return tops[list] = std::clamp(first, 0, std::max(total - rows, 0));
    }

    // ---- Drawing ----
    // Areas and pictures lie below all words and buttons, whatever the order: see Direct
    void rect(float x, float y, float w, float h, uint32_t color) {
        if (!direct.all()) return api->draw_rect(api->context, x, y, w, h, color);
        const float left = std::round(x * scale), up = std::round(y * scale), right = std::max(std::round((x + w) * scale), left + 1), down = std::max(std::round((y + h) * scale), up + 1);
        if (w > 0 && h > 0) direct.rect(left / window_w, up / window_h, (right - left) / window_w, (down - up) / window_h, color);
    }
    // One of the game's own pictures. cut: how much of it is left out on each side. False while it is not loaded, or if
    // this ViceHook or game does not have it.
    bool picture(uint64_t key, float x, float y, float w, float h, float opacity, float cut = 0) {
        if (!key || !direct.all()) return false;
        const auto known = textures.find(key);
        int id = known == textures.end() ? -2 : known->second;
        if (id == -2) {
            id = direct.create(form("game-picture:#%016llx", (unsigned long long)key).c_str());
            if (id == -2) return false;  // the game's store is being opened
            textures[key] = id;
        }
        int wide = 0, high = 0;
        if (id < 0 || !direct.info(id, &wide, &high, nullptr, nullptr) || wide <= 0 || high <= 0) return false;
        const float at_x = x * scale / window_w, at_y = y * scale / window_h, to_w = w * scale / window_w, to_h = h * scale / window_h;
        if (cut > 0) direct.part(id, float(wide) * cut, 0, float(wide) * (1 - 2 * cut), float(high), at_x, at_y, to_w, to_h, opacity);
        else direct.image(id, at_x, at_y, to_w, to_h, opacity);
        return true;
    }
    // A filled shape, its points in a box of size at x, y
    void shape(float x, float y, float size, const std::vector<float>& points, uint32_t color) {
        std::vector<float> xy(points.size());
        for (size_t i = 0; i + 1 < points.size(); i += 2) xy[i] = (x + points[i] * size) * scale / window_w, xy[i + 1] = (y + points[i + 1] * size) * scale / window_h;
        direct.poly(xy.data(), int(xy.size() / 2), color);
    }
    static void arc(std::vector<float>& to, float cx, float cy, float rx, float ry, float from, float turn, int steps) {
        for (int i = 0; i <= steps; ++i) {
            const float angle = from + turn * float(i) / float(steps);
            to.push_back(cx + rx * std::cos(angle)), to.push_back(cy + ry * std::sin(angle));
        }
    }
    // The sign of a kind of loot, white in a grey circle: a pill, a diamond, bills. Drawn here, as ViceHook cannot read the
    // format of the game's own signs. False if there is none to draw.
    bool sign(core::Kind kind, float x, float y, float size) {
        if (!direct.all() || kind == core::OTHER) return false;
        constexpr uint32_t GROUND = 0x5C5966FF;
        constexpr float HALF = 3.1415927f;
        std::vector<float> all;
        arc(all, 0.5f, 0.5f, 0.5f, 0.5f, 0, 2 * HALF, 40);
        shape(x, y, size, all, GROUND);
        x += size * 0.1f, y += size * 0.1f, size *= 0.8f;
        if (kind == core::NARCOTICS) {
            constexpr float LEFT_X = 0.348f, LEFT_Y = 0.61f, RIGHT_X = 0.648f, RIGHT_Y = 0.395f, R = 0.15f, INNER = 0.092f;
            const float down = std::atan2(LEFT_X - RIGHT_X, RIGHT_Y - LEFT_Y) + HALF;  // across the pill, towards its lower side
            const float cut_x = (LEFT_X + RIGHT_X) / 2, cut_y = (LEFT_Y + RIGHT_Y) / 2;
            all.clear();
            arc(all, LEFT_X, LEFT_Y, R, R, down, HALF, 14), arc(all, RIGHT_X, RIGHT_Y, R, R, down + HALF, HALF, 14);
            shape(x, y, size, all, WHITE);
            all.clear();
            arc(all, LEFT_X, LEFT_Y, INNER, INNER, down, HALF, 12);
            all.insert(all.end(), {cut_x - INNER * std::cos(down), cut_y - INNER * std::sin(down), cut_x + INNER * std::cos(down), cut_y + INNER * std::sin(down)});
            shape(x, y, size, all, GROUND);
        } else if (kind == core::JEWELRY) {
            shape(x, y, size, {0.28f, 0.21f, 0.72f, 0.21f, 0.855f, 0.38f, 0.505f, 0.815f, 0.145f, 0.38f}, WHITE);
            shape(x, y, size, {0.305f, 0.28f, 0.40f, 0.28f, 0.375f, 0.35f, 0.246f, 0.35f}, GROUND);
            shape(x, y, size, {0.455f, 0.28f, 0.555f, 0.28f, 0.58f, 0.35f, 0.43f, 0.35f}, GROUND);
            shape(x, y, size, {0.61f, 0.28f, 0.70f, 0.28f, 0.758f, 0.35f, 0.63f, 0.35f}, GROUND);
            shape(x, y, size, {0.246f, 0.414f, 0.365f, 0.414f, 0.426f, 0.632f}, GROUND);
            shape(x, y, size, {0.43f, 0.414f, 0.578f, 0.414f, 0.504f, 0.68f}, GROUND);
            shape(x, y, size, {0.641f, 0.414f, 0.762f, 0.414f, 0.578f, 0.632f}, GROUND);
        } else {
            shape(x, y, size, {0.14f, 0.504f, 0.64f, 0.223f, 0.86f, 0.348f, 0.86f, 0.38f, 0.367f, 0.664f, 0.14f, 0.535f}, WHITE);
            shape(x, y, size, {0.14f, 0.61f, 0.367f, 0.727f, 0.86f, 0.457f, 0.86f, 0.496f, 0.367f, 0.78f, 0.14f, 0.652f}, WHITE);
            all.clear();
            arc(all, 0.5f, 0.422f, 0.115f, 0.064f, 0, 2 * HALF, 24);
            shape(x, y, size, all, GROUND);
        }
        return true;
    }
    static KeroTextStyleV1 style(float cap, uint32_t color, uint32_t flags = 0) {
        KeroTextStyleV1 s = KEROSENE_TEXT_STYLE(cap / 0.7f, color);  // capitals are 0.7 of the size
        s.font = KEROSENE_FONT_CONDENSED;
        s.flags = flags | KEROSENE_TEXT_MIDDLE;
        return s;
    }
    // y is the top of the capitals, cap their height
    void text(const std::string& words, float x, float y, float cap, uint32_t color, uint32_t align = KEROSENE_TEXT_LEFT, float most = 0) {
        if (words.empty()) return;
        KeroTextStyleV1 s = style(cap, color, align | (most > 0 ? KEROSENE_TEXT_ELLIPSIS : 0));
        s.max_width = most;
        api->draw_text_ex(api->context, x, y + cap / 2, capitals(words).c_str(), &s);
    }
    float measure(const std::string& words, float cap) {
        const KeroTextStyleV1 s = style(cap, WHITE);
        return api->measure_text(api->context, capitals(words).c_str(), &s, nullptr);
    }
    // "$4,340"
    std::string money(double amount) const {
        std::string digits = form("%.0f", amount);
        for (int at = int(digits.size()) - 3; at > 0; at -= 3) digits.insert(size_t(at), t->thousands);
        return "$" + digits;
    }
    // What the bags are worth, empty if that is not known of all their loot
    std::string worth(int only = -1) const {
        double sum = 0;
        for (int i = 0; i < int(bags.size()); ++i) {
            if (only >= 0 && i != only) continue;
            if (bags[i].other) sum += host.price(bags[i].item);
            for (const Row& r : bags[i].rows) {
                const double price = host.price(r.item);
                if (price <= 0) return "";
                sum += price * double(r.quantity);
            }
        }
        return money(sum);
    }
    // Next to the number of a bag: the bar tells the rest
    std::string level(double fill) const { return fill < 0 ? "?" : fill > FULL ? t->full : ""; }
    void bar(float x, float y, float w, float h, double fill, double more = 0, bool dark = false) {
        rect(x, y, w, h, 0x14121A73);
        const float full = w * float(std::clamp(fill, 0.0, 1.0));
        rect(x, y, full, h, dark ? INK : WHITE);
        if (more > 0) rect(x + full, y, std::min(w * float(more), w - full), h, 0xD9743CFF);
    }

    std::string key_name(Action a) const {
        static constexpr const char* NAMES[ACTIONS] = {"Up", "Down", "Left", "Right", "Enter", "Esc", "", "F", "Q", "E"};
        return a == ALT ? t->space_key : NAMES[a];
    }
    // A button of the pad or a key, its right edge at x; returns its width
    float button(Action a, float x, float y, float size) {
        const auto box = [&](float w, float radius) {
            KeroBoxStyleV1 b = {};
            b.size = sizeof b, b.fill = WHITE, b.radius = radius, b.border = EDGE, b.border_width = 2;
            api->draw_box(api->context, x - w, y, w, size, &b);
        };
        const float middle = y + size / 2;
        if (!input.pad_used) {
            const float cap = size * 0.45f, w = std::max(measure(key_name(a), cap) + size * 0.6f, size);
            box(w, size * 0.2f);
            text(key_name(a), x - w / 2, middle - cap / 2, cap, KEY_INK, KEROSENE_TEXT_CENTER);
            return w;
        }
        const bool sony = input.pad_kind == KEROSENE_PAD_KIND_PLAYSTATION;
        if (a == TAB_LEFT || a == TAB_RIGHT) {
            const float w = size * 1.4f, cap = size * 0.45f;
            box(w, size * 0.3f);
            text(a == TAB_LEFT ? sony ? "L1" : "LB" : sony ? "R1" : "RB", x - w / 2, middle - cap / 2, cap, KEY_INK, KEROSENE_TEXT_CENTER);
            return w;
        }
        const float cx = x - size / 2, r = size * 0.22f;
        api->draw_circle(api->context, cx, middle, size / 2, 0, EDGE);
        api->draw_circle(api->context, cx, middle, size / 2 - 2, 0, WHITE);
        if (!sony) {
            const float cap = size * 0.5f;
            text(a == ACCEPT ? "A" : a == BACK ? "B" : a == ALT ? "X" : "Y", cx, middle - cap / 2, cap, KEY_INK, KEROSENE_TEXT_CENTER);
        } else if (a == ACCEPT) {
            api->draw_line(api->context, cx - r, middle - r, cx + r, middle + r, 2.5f, KEY_INK);
            api->draw_line(api->context, cx - r, middle + r, cx + r, middle - r, 2.5f, KEY_INK);
        } else if (a == BACK) {
            api->draw_circle(api->context, cx, middle, r * 1.2f, 2.5f, KEY_INK);
        } else {
            const float square[] = {cx - r, middle - r, cx + r, middle - r, cx + r, middle + r, cx - r, middle + r};
            const float triangle[] = {cx, middle - r * 1.3f, cx + r * 1.2f, middle + r * 0.8f, cx - r * 1.2f, middle + r * 0.8f};
            api->draw_lines(api->context, a == ALT ? square : triangle, a == ALT ? 4 : 3, 2.5f, KEY_INK, 1);
        }
        return size;
    }
    // As the game shows them: bottom right, the word before its button, white letters with a dark edge
    void hints(const std::vector<Hint>& list) {
        constexpr float RIGHT_EDGE = 39, CAP_TOP = 991, CAP = 17, SIZE = 30, Y = 985;
        float x = width - RIGHT_EDGE;
        for (size_t i = list.size(); i-- > 0;) {
            const Hint& h = list[i];
            const float right = x;
            for (size_t k = h.buttons.size(); k-- > 0;) {
                const float w = button(h.buttons[k], x, Y, SIZE);
                if (h.buttons.size() > 1) zones.push_back({x - w, Y - 6, w, SIZE + 12, h.buttons[k], nullptr, nullptr});
                x -= w + (k > 0 ? 6 : 10.5f);
            }
            KeroTextStyleV1 s = style(CAP, WHITE, KEROSENE_TEXT_RIGHT | KEROSENE_TEXT_OUTLINE);
            s.effect_color = EDGE, s.effect_size = 1.5f;
            api->draw_text_ex(api->context, x, CAP_TOP + CAP / 2, capitals(h.word).c_str(), &s);
            x -= measure(h.word, CAP);
            if (h.buttons.size() == 1) zones.push_back({x - 6, Y - 6, right - x + 12, SIZE + 12, h.buttons[0], nullptr, nullptr});
            x -= 25;
        }
    }

    std::string state() const { return busy ? std::string("   ") + t->moving : note.empty() ? "" : "   " + note; }

    struct Tile {
        uint64_t key = 0;
        std::string words, name, worth;  // the name stands in the place of a missing picture
        bool on = false, wide = false, low = false, has_worth = false;  // wide: a photo; low: there is something written above
    };
    // A picture above, words below, a white frame around the chosen one
    void tile(float x, float y, float w, float h, const Tile& c) {
        const float foot = c.has_worth ? FOOT_H + 24 : FOOT_H, high = h - foot;
        if (c.on) rect(x - 4, y - 4, w + 8, h + 8, WHITE), rect(x, y, w, high, 0x969198FF);
        rect(x, y, w, high, c.on ? CHOSEN : TILE);
        rect(x, y + high, w, foot, FOOT);
        bool shown;
        if (c.wide) {  // twice as wide as high: fills the tile, cut left and right
            shown = picture(c.key, x, y, w, high, c.on ? 1 : 0.75f, std::max(0.5f - w / high / 4, 0.f));
        } else {
            const float size = high * (c.low ? 0.7f : 0.86f);
            shown = picture(c.key, x + (w - size) / 2, y + (c.low ? 20 : (high - size) / 2), size, size, c.on ? 1 : 0.8f);
        }
        if (!shown) text(c.name, x + 8, y + high / 2 - 7, 14, c.on ? INK : WHITE, KEROSENE_TEXT_LEFT, w - 16);
        text(c.words, x + w / 2, y + high + (FOOT_H - 19) / 2, 19, WHITE, KEROSENE_TEXT_CENTER, w - 12);
        text(c.worth, x + w / 2, y + high + FOOT_H + 1, 15, MUTED, KEROSENE_TEXT_CENTER, w - 12);
    }
    // How many tiles of loot fit beside a panel of this width
    int across(float side) const { return std::max(int((width - 2 * X0 - side - 30 + GAP) / (LOOT_W + GAP)), 1); }

    void draw_loot(const Shown& b, float side) {
        const int in_line = across(side), count = int(b.rows.size()), chosen = phase == BAGS ? -1 : row;
        const int line = top(TOP_LOOT, std::max(chosen, 0) / in_line, LINES, (count + in_line - 1) / in_line);
        for (int i = line * in_line; i < std::min((line + LINES) * in_line, count); ++i) {
            const Row& r = b.rows[i];
            const int at = i - line * in_line;
            const float x = X0 + float(at % in_line) * (LOOT_W + GAP), y = HEAD + 50 + float(at / in_line) * (LOOT_H + GAP);
            if (phase == LOOT) zones.push_back({x, y, LOOT_W, LOOT_H, ACCEPT, [this, i] { row = i; }, nullptr});
            else if (phase == BAGS) zones.push_back({x, y, LOOT_W, LOOT_H, ACCEPT, nullptr, [this, i] { row = i; }});
            const double price = host.price(r.item);
            Tile c;
            c.key = pictures::of_loot(r.item), c.words = form("%lld", (long long)r.quantity), c.name = host.name(r.item), c.on = i == chosen;
            c.has_worth = true, c.worth = price > 0 ? money(price * double(r.quantity)) : "";
            tile(x, y, LOOT_W, LOOT_H, c);
        }
        if (count > LINES * in_line) text(form("%d/%d", std::max(chosen, 0) + 1, count), X0, HEAD + 50 + LINES * (LOOT_H + GAP) + 4, 15, MUTED);
    }

    // The game's words for an animal, "Canada Goose (Pristine)", in two parts
    std::pair<std::string, std::string> animal(const Shown& b) const {
        std::string name = host.animal(b.item), condition;
        const size_t open = name.rfind('(');
        if (open != std::string::npos && open > 1 && name.back() == ')') {
            condition = name.substr(open + 1, name.size() - open - 2);
            name.erase(name.find_last_not_of(' ', open - 1) + 1);
        }
        return {name.empty() ? t->animal : name, condition};
    }

    void draw_cards() {
        const int fit = std::max(int((width - 2 * X0 + GAP) / (CARD_W + GAP)), 1), shown = std::min(int(bags.size()), fit);
        const int first = top(TOP_BAGS, bag, shown, int(bags.size()));
        for (int i = first; i < first + shown; ++i) {
            const Shown& b = bags[i];
            const float x = X0 + float(i - first) * (CARD_W + GAP), y = TOP;
            if (phase == BAGS) zones.push_back({x, y, CARD_W, CARD_H, ACCEPT, [this, i] { bag = i; }, nullptr});
            Tile c;
            c.on = i == bag;
            if (b.other) {
                const auto [name, condition] = animal(b);
                c.key = pictures::of_animal(b.model), c.name = name, c.wide = true;
                c.words = host.price(b.item) > 0 ? worth(i) : condition;
                tile(x, y, CARD_W, CARD_H, c);
                continue;
            }
            const double fill = core::fill_of(b.bag);
            c.key = pictures::BAG, c.words = worth(i), c.low = true;
            tile(x, y, CARD_W, CARD_H, c);
            text(c.on || phase == BAGS ? form(t->bag, i + 1) : form("%d", i + 1), x + 10, y + 9, 13, c.on ? INK : WHITE);
            text(level(fill), x + CARD_W - 10, y + 9, 13, c.on ? 0xB04818FF : 0xFFBE8CFF, KEROSENE_TEXT_RIGHT);
            bar(x + 10, y + CARD_H - FOOT_H - 14, CARD_W - 20, 7, fill, 0, c.on);
        }
    }

    // As in the game: how full the bag is, and what each kind of its loot is worth
    void draw_side(const Shown& b) {
        const float x = width - X0 - SIDE, y = HEAD;
        const double fill = core::fill_of(b.bag);
        const std::string full = level(fill);
        rect(x, y, SIDE, 254, PANEL);
        text(t->capacity + (full.empty() ? "" : " (" + full + ")"), x + 20, y + 20, 20, WHITE);
        bar(x + 20, y + 52, SIDE - 40, 14, fill);
        double sums[core::KINDS] = {};
        bool unknown[core::KINDS] = {};
        for (const Row& r : b.rows) {
            const core::Kind kind = core::kind_of(r.item);
            const double price = host.price(r.item);
            sums[kind] += price * double(r.quantity), unknown[kind] = unknown[kind] || price <= 0;
        }
        const std::pair<core::Kind, const char*> kinds[] = {{core::NARCOTICS, t->narcotics}, {core::JEWELRY, t->jewelry}, {core::MONEY, t->money}};
        for (int i = 0; i < 3; ++i) {
            const auto [kind, word] = kinds[i];
            const float at = y + 78 + float(i) * 57;
            if (i) rect(x + 20, at, SIDE - 40, 1.5f, 0xFFFFFF4D);
            const float left = sign(kind, x + 20, at + 10, 38) ? 52 : 0;
            text(word, x + 20 + left, at + 19, 20, WHITE);
            text(unknown[kind] ? "?" : money(sums[kind]), x + SIDE - 20, at + 19, 20, WHITE, KEROSENE_TEXT_RIGHT);
        }
    }

    // Everything but the buttons, which it returns
    std::vector<Hint> draw_bags() {
        const std::string all = worth();
        const int animals = int(std::count_if(bags.begin(), bags.end(), [](const Shown& b) { return b.other; }));
        text(form(t->count, int(bags.size()) - animals) + (animals ? "   " + form(t->animals, animals) : "") + (all.empty() ? "" : "   " + all) + state(), X0, 170, 20, MUTED);
        const bool any = bag < int(bags.size());
        std::vector<Hint> list;
        if (phase == LOOT) {
            list = {{{ACCEPT}, t->choose}, {{BACK}, t->back}};
        } else if (phase == TO) {
            list = {{{ACCEPT}, t->confirm}, {{TAB_LEFT, TAB_RIGHT}, t->least_most}, {{BACK}, t->back}};
        } else {
            if (any && bags[bag].other) list.push_back({{ALT}, t->take});
            else if (any) list.push_back({{ACCEPT}, t->open});
            if (any && can_take(bags[bag])) list.push_back({{ALT}, t->take_bag});
            if (host.can_tidy()) list.push_back({{EXTRA}, t->tidy});
            if (own > 0) list.push_back({{TAB_RIGHT}, own > 1 ? t->store_all : t->store});
            list.push_back({{BACK}, t->leave});
        }
        if (!any) {
            rect(X0, TOP, 760, 72, PANEL);
            text(t->empty, X0 + 20, TOP + 24, 26, WHITE);
            return list;
        }
        draw_cards();
        const Shown& b = bags[bag];
        if (b.other) {
            const auto [name, condition] = animal(b);
            text(name + (condition.empty() ? "" : "   " + condition), X0, HEAD, 28, WHITE);
            return list;
        }
        if (phase == BAGS) {
            text(form(t->bag, bag + 1), X0, HEAD, 28, WHITE);
            draw_loot(b, SIDE);
            draw_side(b);
            return list;
        }
        const Row& loot = b.rows[row];
        const float side = phase == TO ? SIDE_TO : SIDE, left = sign(core::kind_of(loot.item), X0, HEAD - 4, 38) ? 50 : 0;
        text(host.name(loot.item), X0 + left, HEAD, 28, WHITE, KEROSENE_TEXT_LEFT, width - 2 * X0 - side - 40 - left);
        draw_loot(b, side);
        if (phase == LOOT) draw_side(b);
        else draw_places(loot);
        return list;
    }

    // How many, and where to
    void draw_places(const Row& loot) {
        const float w = SIDE_TO, x = width - X0 - w, up = HEAD;
        const double price = host.price(loot.item);
        rect(x, up, w, 72, FOOT);
        text(std::string(t->quantity) + (price > 0 ? "   " + money(price * double(n)) : ""), x + 20, up + 24, 24, WHITE);
        const auto arrow = [&](float at, float dir, uint32_t color) {
            const float line[] = {at - dir * 5, up + 26, at + dir * 5, up + 36, at - dir * 5, up + 46};
            api->draw_lines(api->context, line, 3, 4, color, 0);
        };
        arrow(x + w - 174, -1, n > 1 ? WHITE : GREY);
        text(form("%lld / %lld", (long long)n, (long long)loot.quantity), x + w - 102, up + 24, 24, WHITE, KEROSENE_TEXT_CENTER);
        arrow(x + w - 30, 1, n < loot.quantity ? WHITE : GREY);
        rect(x, up + 72, w, float(std::min(int(places.size()), PLACES)) * LINE + 24, PANEL);
        zones.push_back({x + w - 200, up, 52, 72, LEFT, nullptr, nullptr});
        zones.push_back({x + w - 56, up, 52, 72, RIGHT, nullptr, nullptr});
        const int first = top(TOP_TO, to, PLACES, int(places.size()));
        for (int i = first; i < std::min(int(places.size()), first + PLACES); ++i) {
            const Place& p = places[i];
            const bool on = i == to, fits = p.most >= n;
            const float y = up + 84 + float(i - first) * LINE;
            zones.push_back({x, y, w, LINE, ACCEPT, [this, i] { to = i; }, nullptr});
            if (on) rect(x, y, w, 56, WHITE);
            const uint32_t color = fits ? on ? INK : WHITE : on ? 0x7A7582FF : GREY;
            text(p.bag >= 0 ? form(t->bag, p.bag + 1) : t->take, x + 20, y + 18, 21, color);
            std::string words = t->no_room;
            if (fits && p.bag >= 0) words = "", bar(x + w - 180, y + 20, 160, 16, p.fill, p.size * double(n), on);  // how full it would be
            else if (fits) words = n <= p.room.carried ? t->carried_bag : p.room.carried > 0 ? t->carried_new : n <= p.room.one ? t->new_bag : t->two_new;
            else if (p.bag < 0 && p.room.both && p.most <= 0) words = t->hands_full;
            text(words, x + w - 20, y + 18, 21, color, KEROSENE_TEXT_RIGHT);
        }
    }
};

}  // namespace screen
