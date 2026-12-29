// The screen of the bags in a trunk: choose a bag, look into it, move some of its loot into another bag or take it along.
// Only draws and asks, the same as scripts/lib/smart_trunk_screen.luau: everything that touches the game is in smart_trunk.cpp.
#pragma once
#include <cstdarg>
#include <functional>

#include "core.h"
#include "kerosene_addon.h"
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

constexpr uint32_t LIGHT = 0xE9E5E2F0, INK = 0x26232EFF, DARK = 0x2C2838F5, WHITE = 0xF9F9F9FF, GREY = 0x7A7582FF, PALE = 0xCDCAD6FF;
constexpr uint32_t EDGE = 0x020204FF, KEY_INK = 0x1C1C21FF;
constexpr float HEIGHT = 1080, X0 = 110, TOP = 250, GAP = 18, LINE = 58;
constexpr int CARDS = 6, ROWS_SHOWN = 7, FEW = 5, PLACES = 7;  // at once; FEW rows of loot beside the places it can go to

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
    std::vector<Zone> zones;
    float width = 1920, px = 960, py = 540;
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
            else if (way) row = step(row, way, bags[bag].rows.size());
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
        zones.clear();
        rect(0, 0, width, HEIGHT, 0x00000080);
        text(t->title, X0, 110, 44, WHITE);
        hints(phase == BAGS ? draw_bags() : draw_loot_of());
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
    void rect(float x, float y, float w, float h, uint32_t color) { api->draw_rect(api->context, x, y, w, h, color); }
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
    void bar(float x, float y, float w, float h, double fill, double more = 0) {
        rect(x, y, w, h, INK);
        rect(x + 2, y + 2, w - 4, h - 4, 0xD6D1CEFF);
        const float full = (w - 4) * float(std::clamp(fill, 0.0, 1.0));
        rect(x + 2, y + 2, full, h - 4, INK);
        if (more > 0) rect(x + 2 + full, y + 2, std::min((w - 4) * float(more), w - 4 - full), h - 4, 0xD9743CFF);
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

    void draw_rows(float x, float y, float w, int chosen, int rows) {
        const std::vector<Row>& list = bags[bag].rows;
        const int count = int(list.size()), first = chosen >= 0 ? top(TOP_LOOT, chosen, rows, count) : 0;
        for (int i = first; i < std::min(first + rows, count); ++i) {
            const Row& r = list[i];
            const float at = y + float(i - first) * LINE;
            const bool on = i == chosen;
            if (phase == LOOT) zones.push_back({x, at, w, LINE, ACCEPT, [this, i] { row = i; }, nullptr});
            else if (phase == BAGS) zones.push_back({x, at, w, LINE, ACCEPT, nullptr, [this, i] { row = i; }});
            if (on) rect(x, at, w, 56, DARK);
            else if (i > first) rect(x + 18, at, w - 36, 1.5f, 0x00000026);
            const uint32_t color = on ? WHITE : INK;
            text(form("%lldx %s", (long long)r.quantity, host.name(r.item).c_str()), x + 20, at + 18, 21, color, KEROSENE_TEXT_LEFT, w - 200);
            const double price = host.price(r.item);
            if (price > 0) text(money(price * double(r.quantity)), x + w - 20, at + 18, 21, color, KEROSENE_TEXT_RIGHT);
        }
        if (count > rows) text(form("%d/%d", chosen >= 0 ? chosen + 1 : rows, count), x + w - 20, y + float(rows) * LINE + 10, 15, GREY, KEROSENE_TEXT_RIGHT);
    }
    std::string state() const { return busy ? std::string("   ") + t->moving : note.empty() ? "" : "   " + note; }

    std::vector<Hint> draw_bags() {
        const std::string all = worth();
        const int animals = int(std::count_if(bags.begin(), bags.end(), [](const Shown& b) { return b.other; }));
        text(form(t->count, int(bags.size()) - animals) + (animals ? "   " + form(t->animals, animals) : "") + (bags.empty() ? "" : "   " + all) + state(), X0, 176, 20, PALE);
        std::vector<Hint> list;
        const bool any = bag < int(bags.size());
        if (any && bags[bag].other) list.push_back({{ALT}, t->take});
        else if (any) list.push_back({{ACCEPT}, t->open});
        if (any && can_take(bags[bag])) list.push_back({{ALT}, t->take_bag});
        if (host.can_tidy()) list.push_back({{EXTRA}, t->tidy});
        if (own > 0) list.push_back({{TAB_RIGHT}, t->store});
        list.push_back({{BACK}, t->leave});
        if (!any) {
            rect(X0, TOP, 760, 72, DARK);
            text(t->empty, X0 + 20, TOP + 24, 26, WHITE);
            return list;
        }
        const int shown = std::min(int(bags.size()), CARDS), first = top(TOP_BAGS, bag, CARDS, int(bags.size()));
        const float w = std::min((width - 2 * X0 - float(shown - 1) * GAP) / float(shown), 330.f);
        for (int i = first; i < first + shown; ++i) {
            const bool on = i == bag;
            const float x = X0 + float(i - first) * (w + GAP), y = TOP - (on ? 12 : 0);
            const double fill = core::fill_of(bags[i].bag);
            zones.push_back({x, TOP - 12, w, 186, ACCEPT, [this, i] { bag = i; }, nullptr});
            if (on) rect(x - 5, y - 5, w + 10, 184, WHITE);
            rect(x, y, w, 72, on ? DARK : 0x565261F0);
            rect(x, y + 72, w, 102, on ? 0xE9E5E2FF : 0xC8C4C2D9);
            if (bags[i].other) {
                std::string name = host.animal(bags[i].item), condition;  // "Canada Goose (Pristine)"
                const size_t open = name.rfind('(');
                if (open != std::string::npos && open > 1 && name.back() == ')') {
                    condition = name.substr(open + 1, name.size() - open - 2);
                    name.erase(name.find_last_not_of(' ', open - 1) + 1);
                }
                text(name.empty() ? t->animal : name, x + 16, y + 26, 22, WHITE, KEROSENE_TEXT_LEFT, w - 32);
                text(condition, x + 16, y + 92, 20, INK, KEROSENE_TEXT_LEFT, w - 32);
                if (host.price(bags[i].item) > 0) text(worth(i), x + 16, y + 133, 21, INK);
                continue;
            }
            text(form(t->bag, i + 1), x + 16, y + 26, 22, WHITE);
            text(level(fill), x + w - 16, y + 26, 22, WHITE, KEROSENE_TEXT_RIGHT);
            bar(x + 16, y + 92, w - 32, 18, fill);
            text(worth(i), x + 16, y + 133, 21, INK);
        }
        if (bags[bag].other) return list;
        const int count = int(bags[bag].rows.size());
        const float wide = std::min(width - 2 * X0, 760.f);
        rect(X0, TOP + 206, wide, float(std::min(count, ROWS_SHOWN)) * LINE + 24 + (count > ROWS_SHOWN ? 24 : 0), LIGHT);
        draw_rows(X0, TOP + 218, wide, -1, ROWS_SHOWN);
        return list;
    }

    std::vector<Hint> draw_loot_of() {
        const Shown& b = bags[bag];
        const std::string name = form(t->bag, bag + 1), price_of_all = worth(bag);
        const double fill = core::fill_of(b.bag);
        const int rows = phase == TO ? FEW : ROWS_SHOWN, count = int(b.rows.size());
        float w = 760;
        text(name + state(), X0, 176, 20, PALE);
        rect(X0, TOP, w, 72, DARK);
        text(name + "   " + price_of_all, X0 + 20, TOP + 24, 26, WHITE);
        text(level(fill), X0 + w - 20, TOP + 24, 26, WHITE, KEROSENE_TEXT_RIGHT);
        rect(X0, TOP + 72, w, 66 + float(std::min(count, rows)) * LINE + 12 + (count > rows ? 24 : 0), LIGHT);
        bar(X0 + 20, TOP + 94, w - 40, 22, fill);
        draw_rows(X0, TOP + 138, w, row, rows);
        if (phase == LOOT) return {{{ACCEPT}, t->choose}, {{BACK}, t->back}};

        const Row& loot = b.rows[row];
        const float x = X0 + w + 30;
        w = std::min(width - X0 - x, 700.f);
        rect(x, TOP, w, 72, DARK);
        const double price = host.price(loot.item);
        text(std::string(t->quantity) + (price > 0 ? "   " + money(price * double(n)) : ""), x + 20, TOP + 24, 24, WHITE);
        const auto arrow = [&](float at, float dir, uint32_t color) {
            const float line[] = {at - dir * 5, TOP + 26, at + dir * 5, TOP + 36, at - dir * 5, TOP + 46};
            api->draw_lines(api->context, line, 3, 4, color, 0);
        };
        arrow(x + w - 174, -1, n > 1 ? WHITE : GREY);
        text(form("%lld / %lld", (long long)n, (long long)loot.quantity), x + w - 102, TOP + 24, 24, WHITE, KEROSENE_TEXT_CENTER);
        arrow(x + w - 30, 1, n < loot.quantity ? WHITE : GREY);
        rect(x, TOP + 72, w, float(std::min(int(places.size()), PLACES)) * LINE + 24, LIGHT);
        zones.push_back({x + w - 200, TOP, 52, 72, LEFT, nullptr, nullptr});
        zones.push_back({x + w - 56, TOP, 52, 72, RIGHT, nullptr, nullptr});
        const int first = top(TOP_TO, to, PLACES, int(places.size()));
        for (int i = first; i < std::min(int(places.size()), first + PLACES); ++i) {
            const Place& p = places[i];
            const bool on = i == to, fits = p.most >= n;
            const float y = TOP + 84 + float(i - first) * LINE;
            zones.push_back({x, y, w, LINE, ACCEPT, [this, i] { to = i; }, nullptr});
            if (on) rect(x, y, w, 56, DARK);
            const uint32_t color = fits ? on ? WHITE : INK : on ? 0xA09BA8FF : GREY;
            text(p.bag >= 0 ? form(t->bag, p.bag + 1) : t->take, x + 20, y + 18, 21, color);
            std::string words = t->no_room;
            if (fits && p.bag >= 0) words = "", bar(x + w - 180, y + 19, 160, 18, p.fill, p.size * double(n));  // how full it would be
            else if (fits) words = n <= p.room.carried ? t->carried_bag : p.room.carried > 0 ? t->carried_new : n <= p.room.one ? t->new_bag : t->two_new;
            else if (p.bag < 0 && p.room.both && p.most <= 0) words = t->hands_full;
            text(words, x + w - 20, y + 18, 21, color, KEROSENE_TEXT_RIGHT);
        }
        return {{{ACCEPT}, t->confirm}, {{TAB_LEFT, TAB_RIGHT}, t->least_most}, {{BACK}, t->back}};
    }
};

}  // namespace screen
