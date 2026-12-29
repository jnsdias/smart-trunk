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
    uint32_t slot = 0, kids = 0;
    std::vector<Stack> stacks;
};

struct Move {
    int from, stack, to;  // places in the list of bags given to plan(), and in the bag's stacks
    int64_t n;
};

enum Kind { MONEY, NARCOTICS, JEWELRY, OTHER, KINDS };

// size: share of a bag that one unit takes. The game does not refuse too much loot, so this has to be counted here.
// Measured by NaveeleaL (Merge Da Bags). The addon asks the game and puts its answer into `told`, so these only count when
// it does not tell. Loot with size 0 or not listed is never moved.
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
    {0x2344AD8C, 0.05, NARCOTICS, "Purple Drank"},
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
    {0xB09043FB, 0, NARCOTICS, "Cannabis Vape Oil"},
    {0xC79E8AFA, 0, JEWELRY, "Necklace"},
    {0xCD1039BD, 0, MONEY, "Cash"},
    {0x700874C8, 0, MONEY, "Cash Cassette"},
};
// How the game counts: loot carries one of these tags, and a bag holds 100000. Found by NaveeleaL (Merge Da Bags 1.0.5).
constexpr double BAG_UNITS = 100000;
inline constexpr uint32_t SIZE_TAGS[][2] = {
    {0x58229D71, 100}, {0xC4836E43, 130}, {0xA26A31FF, 200}, {0x3ECCEAC2, 400}, {0x8D2B51EB, 1000},
    {0x3F31C960, 1900}, {0xA2497C27, 2000}, {0x341B1FCC, 3000}, {0x57ADE6F1, 5000}, {0x645834EA, 6250},
    {0xE8B60903, 8000}, {0x244693E3, 8500}, {0x3EB51C2C, 8333}, {0x907E0278, 10000}, {0x69C14280, 12500},
    {0x1CCC1B16, 15000}, {0x598C1565, 20000}, {0xC53769A2, 30000}, {0xC656D24C, 100000},
};
inline std::map<uint32_t, double> told;  // item -> size, as the game says
inline const Loot* loot(uint32_t item) {
    for (const Loot& l : LOOT)
        if (l.item == item) return &l;
    return nullptr;
}
inline double size_of(uint32_t item) {
    const auto known = told.find(item);
    if (known != told.end()) return known->second;
    const Loot* l = loot(item);
    return l ? l->size : 0;
}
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

// ---- Putting the same loot together once no bag can be freed any more --------------------------------------

using Inside = std::map<uint32_t, int64_t>;  // item -> units, in one bag
constexpr size_t MAX_ITEMS = 8;  // kinds of loot in two bags together, up to which every way to share them out is tried

struct Score {  // in how many bags each loot is, all together; how many kinds are mixed; how much of it is in one place
    int spread = 0, mixed = 0;
    double close = 0, moved = 0;
    bool operator<(const Score& o) const {
        if (spread != o.spread) return spread < o.spread;
        if (mixed != o.mixed) return mixed < o.mixed;
        if (std::fabs(close - o.close) > EPS) return close > o.close;
        return moved < o.moved - EPS;
    }
};
inline Score score_of(const std::vector<Inside>& state) {
    Score r;
    for (const Inside& b : state) {
        std::set<Kind> kinds;
        for (const auto& [item, n] : b) {
            ++r.spread;
            r.close += std::pow(double(n) * size_of(item), 2);
            kinds.insert(kind_of(item));
        }
        r.mixed += std::max(int(kinds.size()) - 1, 0);
    }
    return r;
}
inline int64_t units_of(const Inside& b, uint32_t item) {
    const auto at = b.find(item);
    return at == b.end() ? 0 : at->second;
}

// The best way to share the loot of two bags out again: whole kinds of loot to either one, at most one kind to both.
// `allowed` = for each bag the kinds it may hold, or null
inline bool share_out(Inside& a, Inside& b, const std::set<Kind>* allowed_a, const std::set<Kind>* allowed_b) {
    Inside total = a;
    bool shared = false;
    for (const auto& [item, n] : b) shared = shared || a.count(item), total[item] += n;
    if (!shared || total.size() > MAX_ITEMS) return false;
    const std::vector<std::pair<uint32_t, int64_t>> items(total.begin(), total.end());
    const auto may = [](const std::set<Kind>* allowed, uint32_t item) { return !allowed || allowed->count(kind_of(item)); };
    Score best = score_of({a, b});
    const int spread = best.spread;
    Inside best_a, best_b;
    bool any = false;
    const auto attempt = [&](const Inside& in_a, const Inside& in_b) {
        if (in_a.empty() || in_b.empty()) return;
        Score s = score_of({in_a, in_b});
        for (const auto& [item, n] : items) s.moved += double(std::llabs(units_of(in_a, item) - units_of(a, item))) * size_of(item);
        if (s < best) best = s, best_a = in_a, best_b = in_b, any = true;
    };
    for (uint32_t set = 0; set < 1u << items.size(); ++set) {
        Inside in_a, in_b;
        double fill_a = 0, fill_b = 0;
        bool fits = true;
        for (size_t i = 0; i < items.size(); ++i) {
            const auto [item, n] = items[i];
            const bool first = (set >> i & 1) != 0;
            (first ? in_a : in_b)[item] = n;
            (first ? fill_a : fill_b) += double(n) * size_of(item);
            fits = fits && may(first ? allowed_a : allowed_b, item);
        }
        if (!fits || fill_a > 1 + EPS) continue;
        if (fill_b <= 1 + EPS) {
            attempt(in_a, in_b);
        } else if (spread > int(items.size())) {
            for (const auto& [item, q] : in_b) {  // one of them fills up the first bag
                const double size = size_of(item);
                const int64_t n = std::min(q - 1, int64_t(std::floor((1 - fill_a) / size + EPS)));
                if (n <= 0 || fill_b - double(n) * size > 1 + EPS || !may(allowed_a, item)) continue;
                Inside more = in_a, rest = in_b;
                more[item] = n, rest[item] = q - n;
                attempt(more, rest);
            }
        }
    }
    if (any) a = best_a, b = best_b;
    return any;
}

// From what is in the bags to what shall be in them. Each piece is moved once, straight to its new bag; no bag gets too
// full or empty on the way (the game removes empty ones). False if there is no such order.
inline bool way_to(const std::vector<Bag>& bags, const std::vector<int>& group, const std::vector<Inside>& start, const std::vector<Inside>& target,
                   std::vector<Move>& moves) {
    const int count = int(group.size());
    std::vector<Inside> now = start;
    std::vector<double> fill(count);
    std::vector<int64_t> units(count);
    std::vector<std::vector<int64_t>> left(count);
    for (int i = 0; i < count; ++i) {
        fill[i] = fill_of(bags[group[i]]);
        for (const Stack& s : bags[group[i]].stacks) units[i] += s.quantity, left[i].push_back(s.quantity);
    }
    moves.clear();
    for (;;) {
        Move best = {-1, 0, 0, 0};
        double best_worth = 0;
        bool open = false;
        for (int from = 0; from < count; ++from) {
            const std::vector<Stack>& stacks = bags[group[from]].stacks;
            for (int s = 0; s < int(stacks.size()); ++s) {
                const uint32_t item = stacks[s].item;
                const double size = size_of(item);
                const int64_t over = std::min(units_of(now[from], item) - units_of(target[from], item), left[from][s]);
                if (over <= 0) continue;
                open = true;
                for (int to = 0; to < count; ++to) {
                    const int64_t want = std::min(over, to == from ? 0 : units_of(target[to], item) - units_of(now[to], item));
                    const int64_t n = std::min({want, int64_t(std::floor((1 - fill[to]) / size + EPS)), units[from] - 1});
                    if (n <= 0) continue;
                    const double worth = (n == want ? 10 : 0) + double(n) * size;  // complete ones first: fewer transfers
                    if (best.from < 0 || worth > best_worth + EPS) best = {from, s, to, n}, best_worth = worth;
                }
            }
        }
        if (!open) return true;
        if (best.from < 0) return false;
        const uint32_t item = bags[group[best.from]].stacks[best.stack].item;
        const double size = size_of(item);
        moves.push_back({group[best.from], best.stack, group[best.to], best.n});
        left[best.from][best.stack] -= best.n;
        now[best.from][item] -= best.n, now[best.to][item] += best.n;
        fill[best.from] -= double(best.n) * size, fill[best.to] += double(best.n) * size;
        units[best.from] -= best.n, units[best.to] += best.n;
    }
}

// Moves that leave the loot of one place in fewer different bags, or none. Bags with loot of unknown size are left alone.
inline std::vector<Move> regroup(const std::vector<Bag>& bags, const Guid& place, bool apart) {
    std::vector<int> group;
    std::vector<Inside> state;
    std::vector<std::set<Kind>> allowed;
    for (size_t i = 0; i < bags.size(); ++i) {
        if (bags[i].place != place || bags[i].stacks.empty() || fill_of(bags[i]) < 0) continue;
        group.push_back(int(i));
        state.emplace_back();
        allowed.emplace_back();
        for (const Stack& s : bags[i].stacks) state.back()[s.item] += s.quantity, allowed.back().insert(kind_of(s.item));
    }
    const std::vector<Inside> start = state;
    int fewest = score_of(state).spread;
    std::vector<Move> best;
    std::map<std::pair<size_t, size_t>, std::pair<Inside, Inside>> same;  // pairs that were looked at and have not changed since
    for (int round = 0; round < 40; ++round) {
        bool changed = false;
        for (size_t i = 0; i + 1 < state.size(); ++i)
            for (size_t j = i + 1; j < state.size(); ++j) {
                const auto seen = same.find({i, j});
                if (seen != same.end() && seen->second.first == state[i] && seen->second.second == state[j]) continue;
                if (share_out(state[i], state[j], apart ? &allowed[i] : nullptr, apart ? &allowed[j] : nullptr)) {
                    changed = true;
                    const int spread = score_of(state).spread;
                    std::vector<Move> moves;
                    if (spread < fewest && way_to(bags, group, start, state, moves)) fewest = spread, best = std::move(moves);
                }
                same[{i, j}] = {state[i], state[j]};
            }
        if (!changed) break;
    }
    return best;
}

// ---- Watcher: notices a new trunk, and a bag put into one -----------------------------------------------------------

class Watcher {
    struct Trunk {
        std::set<Guid> ids;
        int count = 0;
        std::vector<std::tuple<Guid, uint32_t, int64_t>> parts;
    };
    using Trunks = std::map<Guid, Trunk>;
    std::map<Guid, std::set<Guid>> known;
    std::map<Guid, decltype(Trunk::parts)> pending;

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
    }

public:
    // Forget everything: another save or another character. All trunks count as not seen yet.
    void reset() {
        known.clear();
        pending.clear();
    }
    // Take the current state as given, without reacting to it.
    void accept(const std::vector<Bag>& bags) {
        pending.clear();
        remember(trunks(bags));
    }
    // The trunks to tidy up. A trunk is reported once it looked the same twice in a row, so that nothing moves while
    // bags are still being put in or a save is still loading.
    std::set<Guid> observe(const std::vector<Bag>& bags) {
        const Trunks now = trunks(bags);
        std::set<Guid> ready;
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
            if (t.count < 2 || ready.count(place)) continue;
            for (const Guid& id : t.ids)
                if (before == known.end() || !before->second.count(id)) {
                    pending[place] = t.parts;
                    break;
                }
        }
        remember(now);
        return ready;
    }
};

}  // namespace core
