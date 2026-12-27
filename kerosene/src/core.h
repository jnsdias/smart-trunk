// Smart Trunk: logic only, the same as scripts/lib/smart_trunk_core.luau. Nothing in here calls the game or Kerosene.
// tests/ compares both versions move by move: change them together.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace core {

struct Guid {
    uint32_t v[4] = {};
    bool empty() const { return !(v[0] | v[1] | v[2] | v[3]); }
    bool operator==(const Guid& o) const { return v[0] == o.v[0] && v[1] == o.v[1] && v[2] == o.v[2] && v[3] == o.v[3]; }
    bool operator!=(const Guid& o) const { return !(*this == o); }
    bool operator<(const Guid& o) const { return std::tie(v[0], v[1], v[2], v[3]) < std::tie(o.v[0], o.v[1], o.v[2], o.v[3]); }
};

struct Stack {
    Guid guid;
    uint32_t item = 0;
    int64_t quantity = 0;
};

struct Bag {
    Guid id;
    Guid place;  // what the bag lies in: one trunk or one character. Only bags in the same place are merged.
    uint32_t item = 0;
    bool trunk = false;    // in a car
    bool partial = false;  // not everything in it could be read, so its fill is not known
    std::vector<Stack> stacks;
};

struct Move {
    int from, stack, to;  // places in the list of bags given to plan(), and in the bag's stacks
    int64_t n;
};

enum Kind { MONEY, NARCOTICS, JEWELRY, OTHER, KINDS };

// size: share of a bag that one unit takes. The game does not refuse too much loot, so this has to be counted here.
// Measured by NaveeleaL (Merge Da Bags). Loot with size 0 or not listed is never moved.
struct Loot {
    uint32_t item;
    double size;
    Kind kind;
    const char* name;
};
inline constexpr Loot LOOT[] = {
    {0x8F9D8CFA, 0.08, NARCOTICS, "Pills"},
    {0xBEFB879F, 0.08, NARCOTICS, "Weed"},
    {0x961EDE90, 0.019, JEWELRY, "Jewelry"},
    {0xF0C21B48, 0.019, JEWELRY, "Precious Jewelry"},
    {0x8F07F1C7, 0.019, JEWELRY, "Imitation Jewelry"},
    {0xC7E59BAC, 0.03, JEWELRY, "Jewelry #2"},
    {0xE60D02F5, 0.125, NARCOTICS, "Cocaine"},
    {0xC4068DE5, 0.0625, NARCOTICS, "Half Brick Cocaine"},
    {0x446B2FFD, 0.08, NARCOTICS, "Crystal"},
    {0xED5FEE9F, 0.08, NARCOTICS, "Ecstasy"},
    {0x0E75D177, 0.05, MONEY, "Marked Bills"},
    {0x20B875FC, 0.1, MONEY, "Marked Bills #2"},
    {0x38AA25DF, 0.05, MONEY, "Marked Bills #3"},
    {0x4D394EFD, 0.05, MONEY, "Marked Bills #4"},
    {0xFAEF2A6A, 0.05, MONEY, "Marked Bills #5"},
    {0x2344AD8C, 0.05, NARCOTICS, "Purple Dank"},
    // Not measured. The biggest size seen so far, so that a bag gets too empty rather than too full:
    {0xD298FD10, 0.125, NARCOTICS, "Skimmed Brick of Cocaine"},
    {0xF7E34C21, 0.125, NARCOTICS, "Molly"},
    {0x849EFA14, 0.125, NARCOTICS, "Shrooms"},
    {0x1447376B, 0.125, NARCOTICS, "Acid"},
    {0xB86E6A13, 0.125, NARCOTICS, "Anabolics"},
    // Size not known
    {0xB705AF17, 0, JEWELRY, "Gems"},
    {0xB6FB86ED, 0, JEWELRY, "Gold"},
    {0x661B9048, 0, MONEY, "Cash Stacks"},
};
inline const Loot* loot(uint32_t item) {
    for (const Loot& l : LOOT)
        if (l.item == item) return &l;
    return nullptr;
}
inline double size_of(uint32_t item) { const Loot* l = loot(item); return l ? l->size : 0; }
inline Kind kind_of(uint32_t item) { const Loot* l = loot(item); return l ? l->kind : OTHER; }
inline std::string name_of(uint32_t item) {
    if (const Loot* l = loot(item)) return l->name;
    char hex[16];
    snprintf(hex, sizeof hex, "%08X", item);
    return hex;
}

constexpr double EPS = 0.000001;

// 0 to 1 (more if the game overfilled it), or -1 when it is not known
inline double fill_of(const Bag& bag) {
    if (bag.partial) return -1;
    double sum = 0;
    for (const Stack& s : bag.stacks) {
        const double size = size_of(s.item);
        if (size <= 0) return -1;
        sum += size * double(s.quantity);
    }
    return sum;
}

using Totals = std::map<uint32_t, int64_t>;  // item -> units, over all bags
inline Totals totals(const std::vector<Bag>& bags) {
    Totals sum;
    for (const Bag& b : bags)
        for (const Stack& s : b.stacks) sum[s.item] += s.quantity;
    return sum;
}

// ---- Planner -------------------------------------------------------------------------------------------------------

// How different kinds of loot may be put together: never, only if that empties a bag, or always
enum Mixing { NEVER, TO_EMPTY, ALWAYS };

struct State {
    int bag;
    std::vector<int64_t> left;
    std::vector<int> index;
    int64_t kinds[KINDS] = {};
    int64_t units = 0;
    bool known;
    double fill;
};

struct Result {
    std::vector<Move> moves;
    int freed = 0, mixed = 0;
    double packed = 0;
};

inline std::vector<State> new_state(const std::vector<Bag>& bags, const std::vector<int>& order, bool big_first) {
    std::vector<State> out;
    for (int i : order) {
        State b;
        b.bag = i;
        const std::vector<Stack>& stacks = bags[i].stacks;
        for (size_t s = 0; s < stacks.size(); ++s) {
            b.left.push_back(stacks[s].quantity);
            b.index.push_back(int(s));
            b.units += stacks[s].quantity;
            b.kinds[kind_of(stacks[s].item)] += stacks[s].quantity;
        }
        if (big_first)
            std::stable_sort(b.index.begin(), b.index.end(), [&](int x, int y) { return size_of(stacks[x].item) > size_of(stacks[y].item); });
        const double fill = fill_of(bags[i]);
        b.known = fill >= 0;
        b.fill = b.known ? fill : 0;
        out.push_back(std::move(b));
    }
    return out;
}

inline void rate(const std::vector<Bag>& bags, const std::vector<State>& state, Result& r) {
    for (const State& b : state) {
        if (b.units == 0 && !bags[b.bag].partial) ++r.freed;
        int kinds = 0;
        for (int64_t units : b.kinds) kinds += units > 0;
        r.mixed += std::max(kinds - 1, 0);
        r.packed += b.fill * b.fill;
    }
}

inline void pour(const std::vector<Bag>& bags, State& target, State& source, std::vector<Move>& moves, bool same_kind) {
    for (int s : source.index) {
        const Stack& stack = bags[source.bag].stacks[s];
        const double size = size_of(stack.item);
        const Kind kind = kind_of(stack.item);
        if (size <= 0 || source.left[s] <= 0 || (same_kind && target.kinds[kind] <= 0)) continue;
        const double room = std::floor((1 - target.fill) / size + EPS);
        const int64_t n = room < double(source.left[s]) ? int64_t(room) : source.left[s];
        if (n <= 0) continue;
        moves.push_back({source.bag, s, target.bag, n});
        source.left[s] -= n;
        source.units -= n;
        source.kinds[kind] -= n;
        target.units += n;
        target.kinds[kind] += n;
        target.fill += double(n) * size;
        if (source.known) source.fill -= double(n) * size;
    }
}

// Fills the bags in the given order, each one from the bags after it. A bag that was filled is never emptied again, so
// the moves can be carried out one by one without a bag ever getting too full.
inline Result simulate(const std::vector<Bag>& bags, const std::vector<int>& order, bool backwards, bool big_first, Mixing mixing) {
    std::vector<State> state = new_state(bags, order, big_first);
    Result r;
    const int count = int(state.size());
    for (int to = 0; to < count - 1; ++to) {
        State& target = state[to];
        if (!target.known || target.units <= 0) continue;  // the game removes empty bags, so they are no target
        const int first = backwards ? count - 1 : to + 1, end = backwards ? to : count, dir = backwards ? -1 : 1;
        for (int from = first; from != end; from += dir) pour(bags, target, state[from], r.moves, true);
        if (mixing == NEVER) continue;
        for (int from = first; from != end; from += dir)
            if (mixing == ALWAYS || (state[from].known && target.fill + state[from].fill <= 1 + EPS))
                pour(bags, target, state[from], r.moves, false);
    }
    rate(bags, state, r);
    return r;
}

inline bool better(const Result& a, const Result& b) {
    if (a.freed != b.freed) return a.freed > b.freed;
    if (a.mixed != b.mixed) return a.mixed < b.mixed;
    if (std::fabs(a.packed - b.packed) > EPS) return a.packed > b.packed;  // few full bags rather than many half full ones
    return a.moves.size() < b.moves.size();
}

inline void permute(std::vector<int>& list, int n, std::vector<std::vector<int>>& out) {
    if (n <= 1) {
        out.push_back(list);
        return;
    }
    for (int i = 0; i < n; ++i) {
        std::swap(list[i], list[n - 1]);
        permute(list, n - 1, out);
        std::swap(list[i], list[n - 1]);
    }
}

inline Result plan_group(const std::vector<Bag>& bags, const std::vector<int>& group, bool apart) {
    std::vector<int> sorted = group;
    std::stable_sort(sorted.begin(), sorted.end(), [&](int x, int y) { return fill_of(bags[x]) > fill_of(bags[y]); });
    std::vector<std::vector<int>> orders;
    if (sorted.size() <= 4) {  // every order is tried
        permute(sorted, int(sorted.size()), orders);
    } else {
        orders.push_back(sorted);
        for (size_t i = 1; i < sorted.size(); ++i) {  // each bag once as the first one to be filled
            std::vector<int> order = sorted;
            std::rotate(order.begin(), order.begin() + i, order.begin() + i + 1);
            orders.push_back(std::move(order));
        }
    }
    Result as_is;
    rate(bags, new_state(bags, group, false), as_is);
    Result best = as_is;
    for (const std::vector<int>& order : orders)
        for (bool backwards : {true, false})
            for (bool big_first : {false, true})
                for (Mixing mixing : {NEVER, TO_EMPTY, ALWAYS}) {
                    if (apart && mixing != NEVER) break;
                    Result r = simulate(bags, order, backwards, big_first, mixing);
                    if (better(r, best)) best = std::move(r);
                }
    return best.freed > as_is.freed ? best : as_is;  // loot is only moved if that frees a bag
}

struct Plan {
    std::vector<Move> moves;
    int freed = 0;
    std::string unknown;  // name of loot that was left alone, or empty
};

// Moves for all places, or only for those in `places`. With `apart`, no kind is put to another one. First as few bags
// as possible, then as little mixing of kinds as possible, then full bags. No moves if no bag is freed.
inline Plan plan(const std::vector<Bag>& bags, const std::set<Guid>* places, bool apart) {
    std::vector<std::vector<int>> groups;
    std::map<Guid, size_t> by_place;
    for (size_t i = 0; i < bags.size(); ++i) {
        const auto [at, added] = by_place.try_emplace(bags[i].place, groups.size());
        if (added) groups.emplace_back();
        groups[at->second].push_back(int(i));
    }
    Plan out;
    for (const std::vector<int>& group : groups) {
        if (group.size() < 2 || (places && !places->count(bags[group[0]].place))) continue;
        for (int i : group)
            for (const Stack& s : bags[i].stacks)
                if (size_of(s.item) <= 0) out.unknown = name_of(s.item);
        const Result r = plan_group(bags, group, apart);
        out.moves.insert(out.moves.end(), r.moves.begin(), r.moves.end());
        out.freed += r.freed;
    }
    return out;
}

// ---- Watcher: notices that a bag was put into a trunk ---------------------------------------------------------------

class Watcher {
    struct Trunk {
        std::set<Guid> ids;
        int count = 0;
        std::vector<std::tuple<Guid, uint32_t, int64_t>> parts;
    };
    using Trunks = std::map<Guid, Trunk>;
    std::map<Guid, std::set<Guid>> known;
    std::map<Guid, decltype(Trunk::parts)> pending;
    bool started = false;

    static Trunks trunks(const std::vector<Bag>& bags) {
        Trunks out;
        for (const Bag& b : bags) {
            if (!b.trunk) continue;
            Trunk& t = out[b.place];
            t.ids.insert(b.id);
            ++t.count;
            for (const Stack& s : b.stacks) t.parts.emplace_back(b.id, s.item, s.quantity);
        }
        for (auto& [place, t] : out) std::sort(t.parts.begin(), t.parts.end());
        return out;
    }
    void remember(const Trunks& now) {
        for (auto& [place, ids] : known) ids.clear();  // an emptied trunk stays known, so the next bags in it count as new
        for (const auto& [place, t] : now) known[place] = t.ids;
        started = true;
    }

public:
    // Forget everything: another save or another character. The next look only takes note of what is there.
    void reset() {
        known.clear();
        pending.clear();
        started = false;
    }
    // Take the current state as given, without reacting to it.
    void accept(const std::vector<Bag>& bags) {
        pending.clear();
        remember(trunks(bags));
    }
    // The trunks to tidy up. A trunk is reported once it looked the same twice in a row, so that nothing moves while
    // bags are still being put in.
    std::set<Guid> observe(const std::vector<Bag>& bags) {
        const Trunks now = trunks(bags);
        std::set<Guid> ready;
        if (started) {
            for (auto p = pending.begin(); p != pending.end();) {
                const auto t = now.find(p->first);
                if (t == now.end() || t->second.count < 2) {
                    p = pending.erase(p);
                } else if (t->second.parts == p->second) {
                    ready.insert(p->first);
                    p = pending.erase(p);
                } else {
                    p->second = t->second.parts;
                    ++p;
                }
            }
            for (const auto& [place, t] : now) {
                const auto before = known.find(place);
                if (t.count < 2 || before == known.end() || ready.count(place)) continue;
                for (const Guid& id : t.ids)
                    if (!before->second.count(id)) {
                        pending[place] = t.parts;
                        break;
                    }
            }
        }
        remember(now);
        return ready;
    }
};

}  // namespace core
