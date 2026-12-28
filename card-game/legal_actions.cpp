// legal_game_actions: a capped, deterministic list of legal actions for the current decision.
//
// Candidates are built from the decision's own view (hand_choice_for, pending_combat_damage, a
// card's costs and target specs, ...) and each is kept only if is_legal_game_action accepts it, so
// the rules live in the engine alone. Where the full space is too large (target combinations, X,
// card subsets, attack and block declarations) the candidates have a fixed order and a number of
// them, spread evenly over that order, is listed: the caps in legal_action_caps (game_actions.h).
#include "game_actions.h"
#include "move_starts.h"
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "effects.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <utility>

namespace {
using namespace legal_action_caps;

// Counts of combinations, which may be huge: they stop at `countless`.
using count = std::uint64_t;
constexpr count countless = count{1} << 60;

count times(count a, count b) { return a != 0 && b > countless / a ? countless : a * b; }

count binomial(int n, int k) {
    if (k < 0 || k > n) return 0;
    count result = 1;
    for (int i = 1; i <= std::min(k, n - k); ++i) {
        const count next = times(result, static_cast<count>(n - std::min(k, n - k) + i));
        if (next >= countless) return countless;
        result = next / static_cast<count>(i);
    }
    return result;
}

// Which of `total` candidates in a fixed order to list, by position: all of them, or `cap` spread
// evenly over the whole order (the first among them), so that no card, creature or seat is left out
// for coming late in it. A stride near the golden ratio also spreads every part of a position that
// is made of several choices.
std::vector<count> spread(count total, std::size_t cap) {
    std::vector<count> result;
    if (total <= cap) {
        for (count i = 0; i < total; ++i) result.push_back(i);
        return result;
    }
    const auto divisor = [](count a, count b) {
        while (b != 0) a = std::exchange(b, a % b);
        return a;
    };
    count stride = total / 1000 * 618 + total % 1000 * 618 / 1000;
    while (stride == 0 || divisor(stride, total) != 1) ++stride;
    count at = 0;
    for (std::size_t i = 0; i < cap; ++i) {
        result.push_back(at);
        at = at >= total - stride ? at - (total - stride) : at + stride;
    }
    std::sort(result.begin(), result.end());
    return result;
}

// At most `cap` of these, spread over them.
template <class T>
void thin(std::vector<T>& items, std::size_t cap) {
    if (items.size() <= cap) return;
    std::vector<T> kept;
    for (const count at : spread(items.size(), cap)) kept.push_back(std::move(items[static_cast<std::size_t>(at)]));
    items = std::move(kept);
}

// The k-element subset of 0..n-1 at this position in lexicographic order.
std::vector<int> combination(int n, int k, count position) {
    std::vector<int> pick;
    for (int value = 0; static_cast<int>(pick.size()) < k; ++value) {
        const count with = binomial(n - value - 1, k - static_cast<int>(pick.size()) - 1);
        if (position < with) pick.push_back(value);
        else position -= with;
    }
    return pick;
}

// The k-element subsets of 0..n-1 in lexicographic order, at most `cap` of them, spread over all.
std::vector<std::vector<int>> combinations(int n, int k, std::size_t cap) {
    std::vector<std::vector<int>> result;
    if (k < 0 || k > n) return result;
    for (const count at : spread(binomial(n, k), cap)) result.push_back(combination(n, k, at));
    return result;
}

// Subsets of `ids` with lo..hi members, smallest first, at most `cap` in all. When there are more,
// each size gets an equal share (what a small size doesn't need goes to the others).
template <class T>
std::vector<std::vector<T>> id_subsets(const std::vector<T>& ids, int lo, int hi, std::size_t cap) {
    std::vector<std::vector<T>> result;
    const int n = static_cast<int>(ids.size());
    lo = std::max(lo, 0);
    hi = std::min(hi, n);
    if (lo > hi) return result;
    std::vector<int> sizes;
    for (int k = lo; k <= hi; ++k) sizes.push_back(k);
    std::stable_sort(sizes.begin(), sizes.end(), [n](int x, int y) { return binomial(n, x) < binomial(n, y); });
    std::vector<std::size_t> shares(static_cast<std::size_t>(hi + 1), 0);
    std::size_t left = cap;
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        const std::size_t share = (left + sizes.size() - i - 1) / (sizes.size() - i);
        const auto used = static_cast<std::size_t>(std::min<count>(binomial(n, sizes[i]), share));
        shares[static_cast<std::size_t>(sizes[i])] = used;
        left -= used;
    }
    for (int k = lo; k <= hi; ++k)
        for (const auto& pick : combinations(n, k, shares[static_cast<std::size_t>(k)])) {
            std::vector<T> chosen;
            for (int index : pick) chosen.push_back(ids[static_cast<std::size_t>(index)]);
            result.push_back(std::move(chosen));
        }
    return result;
}

// Sets of exactly `k` of `ids` that pay a cost: every single one, or cost_card_sets larger sets.
std::vector<std::vector<int>> cost_sets(const std::vector<int>& ids, int k) {
    return id_subsets(ids, k, k, k == 1 ? card_sets : cost_card_sets);
}

// Rows taking one item from each list (the last list varying fastest), at most `cap`, spread over all.
template <class T>
std::vector<std::vector<T>> product(const std::vector<std::vector<T>>& lists, std::size_t cap) {
    std::vector<std::vector<T>> result;
    count total = 1;
    for (const auto& list : lists) total = times(total, list.size());
    for (count at : spread(total, cap)) {
        std::vector<T> row(lists.size());
        for (std::size_t i = lists.size(); i-- > 0; at /= lists[i].size())
            row[i] = lists[i][static_cast<std::size_t>(at % lists[i].size())];
        result.push_back(std::move(row));
    }
    return result;
}

bool distinct(const std::vector<int>& ids) {
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (std::find(ids.begin(), ids.begin() + static_cast<std::ptrdiff_t>(i), ids[i]) !=
            ids.begin() + static_cast<std::ptrdiff_t>(i))
            return false;
    return true;
}

bool overlaps(const std::vector<int>& a, const std::vector<int>& b) {
    return std::any_of(a.begin(), a.end(), [&](int id) { return std::find(b.begin(), b.end(), id) != b.end(); });
}

std::vector<int> range(int lo, int hi) {
    std::vector<int> result;
    for (int value = lo; value <= hi; ++value) result.push_back(value);
    return result;
}

int mana_available(const Player& p) {
    int total = p.mana.total();
    for (const auto& extra : p.restricted_mana) total += extra.mana.total();
    return total;
}

// X from 0 to what could be affordable: every value up to max_x, then every fifth, the most, and
// `also` (the opponent's life).
std::vector<int> x_values(int upper, int also) {
    upper = std::max(upper, 0);
    auto result = range(0, std::min(upper, max_x));
    for (int x = max_x + 5; x < upper && x <= 200; x += 5) result.push_back(x);
    if (also > max_x && also < upper) result.push_back(also);
    if (upper > max_x) result.push_back(upper);
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

// Life or mana for each Phyrexian symbol: every combination for up to phyrexian_all_up_to symbols,
// otherwise all mana, all life and the engine's default ({}: the first payable combination).
std::vector<std::vector<bool>> phyrexian_choices(int count) {
    if (count <= 0) return {{}};
    if (count > phyrexian_all_up_to) return {{}, std::vector<bool>(static_cast<std::size_t>(count), false),
                                             std::vector<bool>(static_cast<std::size_t>(count), true)};
    std::vector<std::vector<bool>> result;
    for (int mask = 0; mask < (1 << count); ++mask) {
        std::vector<bool> life;
        for (int bit = 0; bit < count; ++bit) life.push_back(((mask >> bit) & 1) != 0);
        result.push_back(std::move(life));
    }
    return result;
}

bool permanent_matches(const Battle& b, const permanent& object, const target_filter& filter, int player) {
    return filter.empty() || matches_filter(filter, permanent_filter_subject(b, object), player);
}

bool card_matches(const Battle& b, const card& source, const target_filter& filter, int player) {
    return filter.empty() || matches_filter(filter, painted_subject(b, source, player), player);
}

// One permanent the player controls for each "sacrifice a ..." requirement, each different.
std::vector<std::vector<int>> sacrifice_choices(const Battle& b, int player, int source_id,
                                                const std::vector<sacrifice_requirement>& requirements) {
    std::vector<std::vector<int>> lists;
    for (const auto& requirement : requirements) {
        std::vector<int> fits;
        for (const auto& object : b.players[player].battlefield)
            if (!(requirement.another && object.id == source_id) &&
                permanent_matches(b, object, requirement.filter, player))
                fits.push_back(object.id);
        lists.push_back(std::move(fits));
    }
    // Lane Y: "Sacrifice ten nonland permanents": each set of them once.
    if (requirements.size() > 1 && std::all_of(requirements.begin() + 1, requirements.end(),
                                               [](const sacrifice_requirement& each) { return each.repeated; })) {
        const int count = static_cast<int>(requirements.size());
        return cost_sets(lists.front(), count);
    }
    std::vector<std::vector<int>> result;
    for (auto& row : product(lists, lists.size() == 1 ? card_sets : sacrifice_rows))
        if (distinct(row)) result.push_back(std::move(row));
    if (lists.size() > 1) thin(result, cost_card_sets);
    return result;
}

// A modal spell's mode choices, in printed order: every allowed count, repeats where allowed.
// (A permanent's modal abilities are card_ability_modes: ::mode_choices.)
std::vector<std::vector<int>> mode_choices(const card& definition) {
    if (!definition.modes) return {{}};
    const auto& rule = *definition.modes;
    std::vector<std::vector<int>> result;
    for (int k = std::max(rule.choose_min, 0); k <= rule.choose_max && result.size() < cost_variants; ++k) {
        if (!rule.repeatable) {
            for (auto pick : combinations(rule.count, k, cost_variants - result.size())) {
                for (int& mode : pick) ++mode;
                result.push_back(std::move(pick));
            }
            continue;
        }
        // Nondecreasing sequences of k modes.
        std::vector<int> pick(static_cast<std::size_t>(k), 1);
        while (result.size() < cost_variants) {
            result.push_back(pick);
            int i = k - 1;
            while (i >= 0 && pick[static_cast<std::size_t>(i)] == rule.count) --i;
            if (i < 0) break;
            const int next = pick[static_cast<std::size_t>(i)] + 1;
            for (int j = i; j < k; ++j) pick[static_cast<std::size_t>(j)] = next;
        }
    }
    return result;
}

// Everything a target spec could name, as the engine checks it (by position) and as a game
// action names it (by object ID).
struct target_option {
    target probe;
    target chosen;
};

// The opponent and their things come before the chooser's own, whichever seat that is.
std::vector<target_option> target_universe(const Battle& b, int chooser) {
    std::vector<target_option> all;
    const int seats[] = {1 - chooser, chooser};
    for (int seat : seats) all.push_back({target{seat}, target{seat}});
    for (int seat : seats) {
        const auto& field = b.players[seat].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i) {
            target chosen;
            chosen.permanent_id = field[i].id;
            all.push_back({target{seat, static_cast<int>(i)}, chosen});
        }
    }
    for (const auto& entry : b.priority.stack) all.push_back({target{-1, -1, entry.id}, target{-1, -1, entry.id}});
    for (int seat : seats)
        for (const auto& object : b.players[seat].graveyard)
            all.push_back({target{-1, -1, 0, object.id}, target{-1, -1, 0, object.id}});
    for (const auto& object : b.exile) all.push_back({target{-1, -1, 0, 0, object.id}, target{-1, -1, 0, 0, object.id}});
    return all;
}

bool same_target(const target& a, const target& b) {
    return a.player_index == b.player_index && a.permanent_id == b.permanent_id && a.stack_id == b.stack_id &&
           a.graveyard_id == b.graveyard_id && a.exile_id == b.exile_id;
}

// The ways to split `total` into `parts` shares of at least 1: how many there are, and the one at a
// position in lexicographic order (the places where one share ends and the next begins).
count share_count(int total, int parts) { return parts < 1 || total < parts ? 0 : binomial(total - 1, parts - 1); }

std::vector<int> shares_at(int total, int parts, count position) {
    std::vector<int> row;
    int before = 0;
    for (int end : combination(total - 1, parts - 1, position)) {
        row.push_back(end + 1 - before);
        before = end + 1;
    }
    row.push_back(total - before);
    return row;
}

// Target combinations for these specs (an unchosen target for "up to"), at most target_sets.
// `casting_id`: the card being cast, which can't target itself. Empty if a required target has
// no legal choice.
std::vector<std::vector<target>> target_choices(const Battle& b, int controller, const std::vector<target_spec>& specs,
                                             int casting_id) {
    const casting_card on_stack(casting_id);
    if (specs.empty()) return {{}};
    const auto universe = target_universe(b, controller);
    // The choices for each target, or for a whole run of targets whose order doesn't matter ("X target
    // lands", a divided amount, whose shares are listed separately): each set of them once.
    std::vector<std::vector<std::vector<target>>> blocks;
    for (std::size_t at = 0; at < specs.size();) {
        const auto& spec = specs[at];
        std::size_t run = 1;
        if (spec.group == divided_target_group)
            while (at + run < specs.size() && specs[at + run].group == divided_target_group) ++run;
        at += run;
        std::vector<target> options;
        if (spec.optional && run == 1) options.push_back(target{});
        for (const auto& option : universe) {
            if (casting_id != 0 && (option.chosen.graveyard_id == casting_id || option.chosen.exile_id == casting_id))
                continue;
            if (is_valid_target(b, spec, option.probe, controller)) options.push_back(option.chosen);
        }
        const int each = static_cast<int>(run);
        // "Up to X targets": fewer than X, the rest unchosen.
        blocks.push_back(id_subsets(options, spec.optional && run > 1 ? 0 : each, each, target_rows));
        for (auto& picks : blocks.back()) picks.resize(run);
        if (blocks.back().empty()) return {};
    }
    std::vector<std::vector<target>> result;
    for (const auto& picks : product(blocks, target_rows)) {
        std::vector<target> row;
        for (const auto& pick : picks) row.insert(row.end(), pick.begin(), pick.end());
        bool clash = false;   // one word "target" names an object once (rule 115.3)
        for (std::size_t i = 0; i < row.size() && !clash; ++i)
            for (std::size_t j = 0; j < i && !clash; ++j)
                clash = specs[i].group != 0 && specs[i].group == specs[j].group &&
                        !engine_detail::no_target(row[i]) && same_target(row[i], row[j]);
        // Lane Y (Goblin Welder): a card in the graveyard of the previous target's controller.
        for (std::size_t i = 1; i < row.size() && !clash; ++i)
            if (specs[i].owner_controls_previous) {
                const permanent* previous = find_permanent(b, row[i - 1].permanent_id);
                const auto location = engine_detail::locate_card(b, row[i].graveyard_id);
                clash = !previous || !location || location->player != previous->controller;
            }
        if (!clash) result.push_back(std::move(row));
    }
    thin(result, target_sets);
    return result;
}

struct lister {
    const Battle& b;
    int player;
    std::vector<game_action>& out;
    move_starts* starts = nullptr;   // set: spells and activated abilities go here instead, for the move builder

    bool probe(action_payload payload) const {
        game_action action{player, std::move(payload)};
        if (!is_legal_game_action(b, action)) return false;
        out.push_back(std::move(action));
        return true;
    }

    // Tries `make(targets)` for each target set, giving up early when they keep being refused.
    template <class Make>
    bool with_targets(const std::vector<std::vector<target>>& sets, Make make) const {
        int refused = 0;
        bool accepted = false;
        for (const auto& targets : sets) {
            if (probe(make(targets))) accepted = true;
            else if (!accepted && ++refused >= refusals_before_giving_up) return false;
        }
        return accepted;
    }

    // A divided amount over two or more targets: `make(targets, division)` builds the action. Only
    // tried once a single target (or none) was accepted, since the targets don't change the costs.
    template <class Make>
    void divisions_of(const card& definition, effect_event event, int ability_index, int source_id,
                      const std::vector<int>& modes, int x, int casting_id, Make make) const {
        const effect* divided = divided_instruction(definition, event, ability_index, modes);
        if (!divided) return;
        const int total = divided->amount_is_x ? x : divided->amount;
        // The target sets for each number of targets, and how many ways that makes with their shares.
        std::vector<std::vector<std::vector<target>>> by_count;
        for (int k = 2; k <= total && by_count.size() < divisions; ++k) {
            auto sets = target_choices(b, player, targets_needed(definition, event, ability_index, source_id, modes,
                                                                 static_cast<std::size_t>(k)),
                                       casting_id);
            if (sets.empty()) break;   // not that many different targets
            by_count.push_back(std::move(sets));
        }
        std::size_t listed = 0, left = divisions;
        int refused = 0;
        for (std::size_t i = 0; i < by_count.size(); ++i) {
            const int k = static_cast<int>(i) + 2;
            const auto& sets = by_count[i];
            const count ways = share_count(total, k);
            const auto picked = spread(times(sets.size(), ways), left / (by_count.size() - i));
            left -= picked.size();
            for (const count at : picked) {
                if (probe(make(sets[static_cast<std::size_t>(at / ways)], shares_at(total, k, at % ways)))) ++listed;
                else if (listed == 0 && ++refused >= refusals_before_giving_up) return;
            }
        }
    }

    std::vector<int> hand_ids_except(int except, const target_filter& filter) const {
        std::vector<int> ids;
        for (const auto& object : b.players[player].hand)
            if (object.id != except && card_matches(b, object.source, filter, player)) ids.push_back(object.id);
        return ids;
    }

    // The cost choices for casting `definition` (spell_id: its card, -1 for a copy).
    // `alternatives`: alternative and evoke costs may be used (casting from hand). `paid`: the
    // mana cost this way of casting pays instead of the printed one (a graveyard or permission
    // cost), or null; its X and Phyrexian symbols are the ones chosen. `escape`: other graveyard
    // cards exiled as part of an escape cost. `retrace`: a land card is discarded as well (rule 702.81a).
    // `increase`: what the permission it is cast with adds to the cost (Elite Spellbinder).
    std::vector<cost_choice> spell_costs(const card& definition, int spell_id, bool alternatives,
                                         const mana_cost* paid, int escape = 0, bool retrace = false,
                                         int increase = 0) const {
        const auto& state = b.players[player];
        const bool from_graveyard = std::any_of(state.graveyard.begin(), state.graveyard.end(),
                                                [spell_id](const card_instance& each) { return each.id == spell_id; });
        const bool from_hand = std::any_of(state.hand.begin(), state.hand.end(),
                                           [spell_id](const card_instance& each) { return each.id == spell_id; });
        std::vector<const cost_option*> options{nullptr};
        const cost_option* kicker = nullptr;
        const cost_option* buyback = nullptr;
        bool delve = false;
        for (const auto& option : definition.cost_options) {
            if (option.kind == cost_option_kind::kicker) kicker = kicker ? kicker : &option;
            else if (option.kind == cost_option_kind::buyback) buyback = buyback ? buyback : &option;
            else if (option.kind == cost_option_kind::delve) delve = true;
            else if (option.kind == cost_option_kind::plot || option.kind == cost_option_kind::miracle ||
                     option.kind == cost_option_kind::foretell ||
                     option.kind == cost_option_kind::splice)   // lane Y: paid while casting another spell
                continue;   // lane U: a special action, or only as the miracle trigger resolves
            else if (option.kind == cost_option_kind::overload && !definition.overloaded)
                continue;   // lane Y: listed with the overloaded form
            else if (option.kind == cost_option_kind::bestow && !definition.bestowed)
                continue;   // lane Y: listed with the bestowed form
            else if (option.kind == cost_option_kind::warp &&   // lane U: warp only from the hand
                     std::none_of(state.hand.begin(), state.hand.end(),
                                  [spell_id](const card_instance& each) { return each.id == spell_id; }))
                continue;
            else if (!is_counted_cost(option.kind) && alternatives) options.push_back(&option);
        }
        if (definition.bestowed)   // lane Y: only for the bestow cost
            options.erase(std::remove_if(options.begin(), options.end(), [](const cost_option* each) {
                              return !each || each->kind != cost_option_kind::bestow;
                          }),
                          options.end());
        if (definition.overloaded)   // lane Y: only for the overload cost
            options.erase(std::remove_if(options.begin(), options.end(), [](const cost_option* each) {
                              return !each || each->kind != cost_option_kind::overload;
                          }),
                          options.end());
        auto modes = mode_choices(definition);
        if (definition.modes && !definition.modes->more_if_controls.empty() &&   // MTGO cube
            controlled_matching(b, player, definition.modes->more_if_controls, 0) == 0)
            modes.erase(std::remove_if(modes.begin(), modes.end(), [&](const std::vector<int>& each) {
                            return static_cast<int>(each.size()) > definition.modes->choose_min;
                        }), modes.end());
        // A choice of additional costs (card::additional_choices): exactly one is paid (0: none to choose).
        std::vector<const additional_cost*> extras{nullptr};
        if (!definition.additional_choices.empty()) {
            extras.clear();
            for (const auto& each : definition.additional_choices) extras.push_back(&each);
        }
        std::vector<int> graveyard;
        for (const auto& object : state.graveyard)
            if (object.id != spell_id) graveyard.push_back(object.id);
        const auto replicate = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
            [](const cost_option& option) { return is_counted_cost(option.kind); });   // lane U: multikicker, squad
        std::vector<int> replicates{0};
        if (replicate != definition.cost_options.end())
            replicates = range(0, std::min(max_replicate, mana_available(state) /
                                                              std::max(1, replicate->mana.mana_value())));
        std::vector<cost_choice> result;
        for (const additional_cost* extra : extras)
        for (const cost_option* option : options) {
            // The sacrifices, discards and graveyard exiles this way of casting pays (see chosen_extra_costs).
            auto requirements = definition.additional_sacrifices;
            int discard_cost = retrace ? 1 : 0, exile_cost = 0;
            const auto add = [&](const additional_cost& cost) {
                if (cost.kind == additional_cost_kind::sacrifice) requirements.push_back({cost.filter, false});
                else if (cost.kind == additional_cost_kind::discard) discard_cost += cost.amount;
                else if (cost.kind == additional_cost_kind::exile_graveyard) exile_cost += cost.amount;
            };
            for (const auto& cost : definition.additional_costs) add(cost);
            if (extra) add(*extra);
            if (definition.cast_from_graveyard && paid == &definition.cast_from_graveyard->cost &&   // flashback's own
                definition.cast_from_graveyard->sacrifice_filter)
                requirements.push_back({*definition.cast_from_graveyard->sacrifice_filter, false});
            if (option)
                for (int i = 0; i < option->sacrifice; ++i) requirements.push_back({option->sacrifice_filter, false});
            const auto plain_sacrifices = sacrifice_choices(b, player, 0, requirements);
            auto bargained = plain_sacrifices;   // MTGO cube: with the kicker's own sacrifice
            if (kicker && kicker->sacrifice > 0) {
                for (int i = 0; i < kicker->sacrifice; ++i) requirements.push_back({kicker->sacrifice_filter, false});
                bargained = sacrifice_choices(b, player, 0, requirements);
            }
            const int types = definition.cast_from_graveyard && paid == &definition.cast_from_graveyard->cost
                                  ? definition.cast_from_graveyard->escape_types : 0;
            const int evidence = option ? option->collect_evidence : 0;   // MTGO cube
            const auto exiles = evidence > 0 ? evidence_sets(graveyard, evidence) : types > 0 ? type_sets(graveyard, types) : cost_sets(graveyard, exile_cost + escape);
            // Escape may exile what the other costs put into the graveyard too.
            const auto exiles_with = [&](const std::vector<int>& sacrificed, const std::vector<int>& discarded) {
                if (escape == 0 || (sacrificed.empty() && discarded.empty())) return exiles;
                auto ids = graveyard;
                for (int id : sacrificed)
                    if (const permanent* object = find_permanent(b, id);
                        object && !object->source->token && object->identity.owner == player)
                        ids.push_back(id);
                ids.insert(ids.end(), discarded.begin(), discarded.end());
                return cost_sets(ids, exile_cost + escape);
            };
            std::vector<std::vector<int>> pitches{{}}, returns{{}};
            if (option && option->exile_from_hand > 0)
                pitches = cost_sets(hand_ids_except(spell_id, option->exile_filter), option->exile_from_hand);
            if (option && option->return_to_hand > 0) {
                std::vector<int> ids;
                for (const auto& object : state.battlefield)
                    if (permanent_matches(b, object, option->return_filter, player)) ids.push_back(object.id);
                returns = cost_sets(ids, option->return_to_hand);
            }
            for (const bool kicked : {false, true})
            for (const bool bought : {false, true}) {
                if ((kicked && !kicker) || (bought && !buyback)) continue;
                const auto& sacrifices = kicked ? bargained : plain_sacrifices;
                mana_cost base = option ? option->mana : paid ? *paid : definition.cost;
                if (kicked) base += kicker->mana;
                if (bought) base += buyback->mana;
                std::vector<int> xs{0};
                if (base.x_count > 0) xs = x_values((mana_available(state) + graveyard_spell_reduction(b, player) +
                                                    spell_cost_reduction(b, player, definition, from_hand)) / base.x_count, opponent_life());
                // Lane R: kicker {X} can't have X 0.
                if (kicked && kicker->mana.x_count > 0) xs.erase(std::remove(xs.begin(), xs.end(), 0), xs.end());
                else if (definition.x_life_cost) xs = x_values(state.life, opponent_life());
                const auto phyrexian = phyrexian_choices(base.phyrexian_count());
                // What delve and improvise may pay: the generic mana after taxes and reductions.
                mana_cost raised = base;
                raised.generic_cost += increase;
                const int generic = std::max(0, adjusted_spell_cost(b, player, definition, raised, from_hand).generic_cost -
                                                    (from_graveyard ? graveyard_spell_reduction(b, player) : 0));
                for (const auto& chosen_modes : modes) {
                    // Lane Q: a kicker spell's mode follows the kicker (Tear Asunder).
                    if (definition.modes && definition.modes->kicker_picks &&
                        chosen_modes != std::vector<int>{kicked ? 2 : 1})
                        continue;
                    const int discards = discard_cost + (definition.modes ?
                        definition.modes->escalate_discard * std::max(0, static_cast<int>(chosen_modes.size()) - 1) : 0);
                    for (const int x : xs)
                        for (const auto& life : phyrexian)
                            for (const auto& sacrificed : sacrifices)
                                for (const auto& pitched : pitches)
                                    for (const auto& returned : returns) {
                                        if (overlaps(returned, sacrificed)) continue;
                                        std::vector<int> others;
                                        for (int id : hand_ids_except(spell_id, {}))
                                            if (std::find(pitched.begin(), pitched.end(), id) == pitched.end())
                                                others.push_back(id);
                                        for (const auto& discarded :
                                             retrace ? id_subsets(others, discards, discards, card_sets) : cost_sets(others, discards))
                                        for (const auto& exiled : exiles_with(sacrificed, discarded))
                                        for (const auto& delved : delve_choices(delve, graveyard, exiled, generic))
                                        for (const auto& tapped : improvise_choices(definition, generic - static_cast<int>(delved.size())))
                                        for (const int replicated : replicates) {
                                            if (retrace && std::none_of(discarded.begin(), discarded.end(), [&](int id) {
                                                    return std::any_of(state.hand.begin(), state.hand.end(),
                                                        [id](const card_instance& each) {
                                                            return each.id == id &&
                                                                   each.source->has_type(card_type::land);
                                                        });
                                                }))
                                                continue;
                                            cost_choice choice;
                                            choice.additional_choice = extra ? extra->position : 0;
                                            choice.exile_ids = exiled;
                                            choice.delve_ids = delved;
                                            choice.tap_ids = tapped;   // lane U: improvise
                                            choice.buyback = bought;
                                            choice.replicate = replicated;
                                            choice.x = x;
                                            choice.phyrexian_life = life;
                                            choice.sacrifice_ids = sacrificed;
                                            choice.option = option ? option->position : 0;
                                            choice.kicked = kicked;
                                            choice.pitch_ids = pitched;
                                            choice.return_ids = returned;
                                            choice.modes = chosen_modes;
                                            choice.discard_ids = discarded;
                                            result.push_back(std::move(choice));
                                            if (result.size() >= cost_variants_built) {
                                                thin(result, cost_variants);
                                                return result;
                                            }
                                        }
                                    }
                }
            }
        }
        thin(result, cost_variants);
        return result;
    }

    // MTGO cube, collect evidence: sets of graveyard cards with that total mana value that need every member, then all
    // the cards.
    std::vector<std::vector<int>> evidence_sets(const std::vector<int>& ids, int least) const {
        std::map<int, int> values;
        for (const auto& object : b.players[player].graveyard) values[object.id] = object.source->mana_value();
        const auto total = [&](const std::vector<int>& set, int left_out) {
            int sum = 0;
            for (int id : set)
                if (id != left_out) sum += values[id];
            return sum;
        };
        std::vector<std::vector<int>> result;
        for (int size = 1; size <= std::min(least, static_cast<int>(ids.size())); ++size)
            for (auto& set : id_subsets(ids, size, size, 2000)) {
                if (result.size() >= cost_card_sets) break;
                if (total(set, 0) >= least &&
                    std::none_of(set.begin(), set.end(), [&](int id) { return total(set, id) >= least; }))
                    result.push_back(std::move(set));
            }
        if (total(ids, 0) >= least && std::find(result.begin(), result.end(), ids) == result.end()) result.push_back(ids);
        return result;
    }

    // MTGO cube (Nethergoyf): sets of graveyard cards with `types` card types among them: those that need every
    // member, then all the cards.
    std::vector<std::vector<int>> type_sets(const std::vector<int>& ids, int types) const {
        std::map<int, unsigned> bits;
        for (const auto& object : b.players[player].graveyard) bits[object.id] = card_type_bits(object.source);
        const auto among = [&](const std::vector<int>& set, int left_out) {
            unsigned all = 0;
            for (int id : set)
                if (id != left_out) all |= bits[id];
            return count_bits(all);
        };
        std::vector<std::vector<int>> result;
        for (int size = 1; size <= types; ++size)
            for (auto& set : id_subsets(ids, size, size, 2000)) {
                if (result.size() >= cost_card_sets) break;
                if (among(set, 0) >= types &&
                    std::none_of(set.begin(), set.end(), [&](int id) { return among(set, id) >= types; }))
                    result.push_back(std::move(set));
            }
        if (among(ids, 0) >= types && std::find(result.begin(), result.end(), ids) == result.end()) result.push_back(ids);
        return result;
    }

    int opponent_life() const { return b.players[1 - player].life; }

    // Lane U: improvise (rule 702.126): sets of untapped artifacts that pay for up to `generic`, those without
    // mana abilities first; chosen like the cards for delve.
    std::vector<std::vector<int>> improvise_choices(const card& definition, int generic) const {
        if (!definition.has_keyword(keyword::improvise) || generic <= 0) return {{}};
        std::vector<int> plain, producing;
        for (const auto& object : b.players[player].battlefield)
            if (!object.tapped && current_has_type(b, object, card_type::artifact))
                (mana_abilities_of(b, object).empty() ? plain : producing).push_back(object.id);
        plain.insert(plain.end(), producing.begin(), producing.end());
        return delve_choices(true, plain, {}, generic);
    }

    // Delve (rule 702.66): graveyard cards (not the ones `taken` for another cost) exiled to pay for
    // up to `generic` of the generic mana. None; then sets of as many as possible; then each smaller
    // count down to one, each the first such cards (at most cost_card_sets choices in all).
    static std::vector<std::vector<int>> delve_choices(bool delve, const std::vector<int>& graveyard,
                                                       const std::vector<int>& taken, int generic) {
        std::vector<std::vector<int>> result{{}};
        if (!delve) return result;
        std::vector<int> free;
        for (int id : graveyard)
            if (std::find(taken.begin(), taken.end(), id) == taken.end()) free.push_back(id);
        const int most = std::min(generic, static_cast<int>(free.size()));
        if (most > 0)   // which cards stay behind matters: several sets of the most
            for (auto& set : id_subsets(free, most, most, cost_card_sets / 2)) result.push_back(std::move(set));
        for (int count = most - 1; count >= 1 && result.size() < cost_card_sets; --count)
            result.emplace_back(free.begin(), free.begin() + count);
        return result;
    }

    // The permanents whose "once each turn, from your graveyard" permission is a choice of its own: one of each
    // name, without the one used when none is named (`all`: another way comes first, so there is no such one).
    std::vector<int> other_grants(const card& c, bool all) const {
        std::vector<int> result;
        std::vector<std::string> names;
        for (int id : graveyard_cast_sources(b, player, c)) {
            const std::string& name = find_permanent(b, id)->source->card_name;
            if (std::find(names.begin(), names.end(), name) != names.end()) continue;
            if (all || !names.empty()) result.push_back(id);
            names.push_back(name);
        }
        return result;
    }

    // Each way to cast `definition`: `make(targets, choice)` builds the action.
    template <class Make>
    void spells(const card& definition, int spell_id, bool alternatives, cost_choice base, Make make,
                const mana_cost* paid = nullptr, int escape = 0, bool retrace = false, int increase = 0) const {
        if (starts) {
            const bool own = definition.cast_from_graveyard && paid == &definition.cast_from_graveyard->cost;
            starts->spells.push_back({definition, spell_id, alternatives, base, make,
                                      paid ? std::optional<mana_cost>(*paid) : std::nullopt, own, escape, retrace, increase});
            return;
        }
        // Lane Y: an Arcane spell may have one other card's effects spliced onto it.
        if (base.splice_ids.empty() && definition.has_subtype("Arcane"))
            for (const auto& object : b.players[player].hand) {
                mana_cost cost;
                const auto merged = spliced_definition(b, player, spell_id, definition, {object.id}, cost);
                if (!merged) continue;
                cost_choice spliced = base;
                spliced.splice_ids = {object.id};
                spells(*merged, spell_id, alternatives, spliced, make, paid, escape, retrace, increase);
            }
        if (alternatives && !definition.bestowed &&   // lane Y: bestow
            std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::bestow; }))
            spells(bestowed_definition(definition), spell_id, alternatives, base, make, paid, escape, retrace, increase);
        if (!definition.overload_effects.empty() && alternatives)   // lane Y: overload
            spells(overloaded_definition(definition), spell_id, alternatives, base, make, paid, escape, retrace, increase);
        for (auto choice : spell_costs(definition, spell_id, alternatives, paid, escape, retrace, increase)) {
            choice.splice_ids = base.splice_ids;
            choice.adventure = base.adventure;
            choice.back_face = base.back_face;
            choice.graveyard_play = base.graveyard_play;
            choice.graveyard_source = base.graveyard_source;
            // Lane U: "up to X targets": a multikicker count is X.
            const bool counted_x = std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                [](const cost_option& option) { return option.kind == cost_option_kind::multikicker || option.kind == cost_option_kind::squad; });
            // MTGO cube: "any number of target permanents you control": every set of them, then without the unchosen.
            const bool any_targets = std::any_of(definition.effects.begin(), definition.effects.end(), [](const effect& e) {
                return e.any_targets && e.event == effect_event::cast;
            });
            const auto slots = any_targets ? std::max<std::size_t>(b.players[player].battlefield.size(), 1)
                                           : counted_target_slots(definition, effect_event::cast, 1, counted_x ? choice.replicate : choice.x, 0);
            auto sets = target_choices(b, player, targets_needed(definition, effect_event::cast, 1, 0, choice.modes, slots),
                                          spell_id);
            if (any_targets)
                for (auto& row : sets)
                    row.erase(std::remove_if(row.begin(), row.end(), [](const target& each) { return engine_detail::no_target(each); }), row.end());
            if (with_targets(sets, [&](const std::vector<target>& targets) { return make(targets, choice); }))
                divisions_of(definition, effect_event::cast, 1, 0, choice.modes, choice.x, spell_id,
                             [&](const std::vector<target>& targets, const std::vector<int>& division) {
                                 auto divided = choice;
                                 divided.division = division;
                                 return make(targets, divided);
                             });
        }
    }

    // Creatures to tap for Crew `needed` (rule 702.122): untapped creatures the player controls
    // other than the source with power above 0. First the strongest ones until there is enough
    // power; then each set with enough power that needs every member, fewest members first, at most
    // cost_card_sets in all (after looking at crew_subsets_scanned sets). Empty if they can't crew.
    std::vector<std::vector<int>> crew_choices(int needed, int source_id, bool saddle = false) const {
        std::vector<int> ids, power;
        for (const auto& object : b.players[player].battlefield) {
            // Lane T: saddle counts power, without crew bonuses.
            const int each = saddle ? current_power(b, object) : crew_power(b, object);
            if (object.id != source_id && !object.tapped && current_has_type(b, object, card_type::creature) &&
                each > 0) {
                ids.push_back(object.id);
                power.push_back(each);
            }
        }
        std::vector<std::size_t> strongest(ids.size());
        for (std::size_t i = 0; i < strongest.size(); ++i) strongest[i] = i;
        std::stable_sort(strongest.begin(), strongest.end(), [&](std::size_t x, std::size_t y) { return power[x] > power[y]; });
        std::vector<int> greedy;
        int total = 0;
        for (std::size_t i : strongest) {
            if (total >= needed) break;
            greedy.push_back(ids[i]);
            total += power[i];
        }
        if (total < needed) return {};
        std::vector<std::vector<int>> result{greedy};
        std::sort(greedy.begin(), greedy.end());
        std::size_t scanned = 0;
        const int n = static_cast<int>(ids.size());
        for (int k = 1; k <= n && result.size() < cost_card_sets && scanned < crew_subsets_scanned; ++k)
            for (const auto& pick : combinations(n, k, crew_subsets_scanned - scanned)) {
                ++scanned;
                int sum = 0, weakest = power[static_cast<std::size_t>(pick.front())];
                std::vector<int> chosen;
                for (int index : pick) {
                    sum += power[static_cast<std::size_t>(index)];
                    weakest = std::min(weakest, power[static_cast<std::size_t>(index)]);
                    chosen.push_back(ids[static_cast<std::size_t>(index)]);
                }
                if (sum < needed || sum - weakest >= needed) continue;
                auto sorted = chosen;
                std::sort(sorted.begin(), sorted.end());
                if (sorted == greedy) continue;
                result.push_back(std::move(chosen));
                if (result.size() >= cost_card_sets) break;
            }
        return result;
    }

    // An activated ability of a permanent, or one activated from hand (source_id: that card).
    // `named`: the index actions name it by, if not its own (lent_ability).
    void activations(const card& definition, const activated_ability& ability, int source_id,
                     const permanent* source, int named = 0) const {
        if (starts) {
            starts->activations.push_back({definition, ability, source_id, source != nullptr, named});
            return;
        }
        const auto& state = b.players[player];
        std::vector<int> xs{0};
        if (ability.loyalty_x) xs = x_values(source ? source->counter_count("loyalty") : 0, opponent_life());
        else if (ability.mana.x_count > 0) xs = x_values(
            (mana_available(state) + ability_cost_reduction(b, player, source) + ability_cost_reduction(b, player, source, true)) /
                ability.mana.x_count, opponent_life());
        const auto sacrifices = sacrifice_choices(b, player, source_id, ability.sacrifices);
        std::vector<int> hand, graveyard;
        for (const auto& object : state.hand) hand.push_back(object.id);
        for (const auto& object : state.graveyard) graveyard.push_back(object.id);
        const auto discards = cost_sets(hand, ability.discard_cost);
        const auto exiles = cost_sets(graveyard, ability.exile_graveyard_cost);
        const auto pitches = cost_sets(hand, ability.exile_hand_cost);   // MTGO cube
        // Lane Y: ninjutsu: each unblocked attacker it could return.
        std::vector<std::vector<int>> returns{{}};
        if (ability.ninjutsu) {
            returns.clear();
            for (int id : unblocked_attackers(b, player)) returns.push_back({id});
        }
        if (ability.return_filter) {   // MTGO cube: each permanent it could return
            returns.clear();
            for (const auto& object : state.battlefield)
                if (permanent_matches(b, object, *ability.return_filter, player)) returns.push_back({object.id});
        }
        std::vector<std::vector<int>> crews{{}};
        if (ability.crew > 0) crews = crew_choices(ability.crew, source_id, ability.saddle);
        if (ability.waterbend) {   // lane Y: chosen like improvise
            std::vector<int> plain, producing;
            for (int id : waterbend_candidates(b, player, ability.tap_source ? source_id : 0))
                (mana_abilities_of(b, *find_permanent(b, id)).empty() ? plain : producing).push_back(id);
            plain.insert(plain.end(), producing.begin(), producing.end());
            const int generic = std::min(ability.mana.generic_cost,
                                         activation_mana_cost(b, player, ability, source, &definition).generic_cost);
            crews = delve_choices(true, plain, {}, generic);
        }
        if (ability.tap_filter) {   // lane Y
            crews.clear();
            for (int id : tap_cost_candidates(b, player, *ability.tap_filter)) crews.push_back({id});
        }
        const bool x_targets = std::any_of(definition.effects.begin(), definition.effects.end(), [&](const effect& e) {
            return e.targets_x && e.event == effect_event::activated && e.ability_index == ability.index;
        });
        std::vector<int> kinds{0};   // "remove a counter": which kind, if there are several
        if (ability.remove_counter_kind == "any" && source && source->counters.size() > 1) {
            kinds.clear();
            for (std::size_t i = 1; i <= source->counters.size(); ++i) kinds.push_back(static_cast<int>(i));
        }
        std::vector<activation_payment> payments;
        std::vector<std::vector<std::vector<target>>> target_sets_of;
        std::vector<std::size_t> payment_sets;   // which of those each payment goes with
        // A modal ability: each allowed choice of modes, with that choice's targets (rule 602.2b).
        for (const auto& modes : ::mode_choices(mode_rule_of(definition, effect_event::activated, ability.index),
                                                cost_variants))
            for (const int x : xs) {
                // "Untap X target lands": X targets, so the choices depend on X.
                const auto sets = target_choices(b, player, targets_needed(definition, effect_event::activated,
                                                                        ability.index, source_id, modes,
                                                                        x_targets ? static_cast<std::size_t>(x) : 0),
                                                 0);
                target_sets_of.push_back(sets);
                for (const auto& life : phyrexian_choices(ability.mana.phyrexian_count()))
                    for (const auto& sacrificed : sacrifices)
                        for (const auto& discarded : discards)
                            for (const auto& exiled : exiles)
                                for (const auto& tapped : crews)
                                for (const auto& pitched : pitches)
                                for (const int kind : kinds)
                                for (const auto& returned : returns) {
                                    if (payments.size() >= cost_variants_built) continue;
                                    activation_payment payment;
                                    payment.choice.x = x;
                                    payment.choice.phyrexian_life = life;
                                    payment.choice.sacrifice_ids = sacrificed;
                                    payment.choice.discard_ids = discarded;
                                    payment.choice.exile_ids = exiled;
                                    payment.choice.tap_ids = tapped;
                                    payment.choice.return_ids = returned;
                                    payment.choice.pitch_ids = pitched;
                                    payment.choice.counter_kind = kind;
                                    payment.choice.modes = modes;
                                    payments.push_back(std::move(payment));
                                    payment_sets.push_back(target_sets_of.size() - 1);
                                }
            }
        for (const count at : spread(payments.size(), cost_variants))
            with_targets(target_sets_of[payment_sets[static_cast<std::size_t>(at)]], [&](const std::vector<target>& targets) {
                return activate_action{source_id, named > 0 ? named : ability.index, targets, payments[static_cast<std::size_t>(at)]};
            });
    }

    void mana_activations(int object_id, const std::vector<mana_ability>& abilities) const {
        for (const auto& ability : abilities) {
            const auto sacrifices = sacrifice_choices(b, player, object_id, ability.sacrifices);
            // Lane W: "Tap an untapped artifact you control": each one that could be tapped.
            std::vector<std::vector<int>> taps{{}};
            if (ability.tap_cost) {
                taps.clear();
                for (const auto& each : b.players[player].battlefield)
                    if (!each.tapped && matches_filter(*ability.tap_cost, permanent_filter_subject(b, each), player))
                        taps.push_back({each.id});
            }
            for (std::size_t option = 0; option < ability.options.size(); ++option)
                for (const auto& sacrificed : sacrifices)
                    for (const auto& tapped : taps) {
                        cost_choice choice;
                        choice.sacrifice_ids = sacrificed;
                        choice.tap_ids = tapped;
                        probe(mana_action{object_id, ability.index, static_cast<int>(option), std::nullopt, choice});
                    }
        }
    }

    void all_mana_abilities() const {
        const auto& state = b.players[player];
        for (const auto& object : state.battlefield) mana_activations(object.id, mana_abilities_of(b, object));
        for (const auto& object : state.hand) mana_activations(object.id, hand_mana_abilities(object.source));
    }

    // Each spell `whole` may be cast as: itself (a split card's left half has the same rows), and its
    // adventure, modal back face or right half (rules 715.3, 712.11, 709.3).
    template <class Use>
    static void each_face(const card& whole, Use use) {
        if (!whole.has_type(card_type::land)) use(whole, cost_choice{});
        if (!whole.face_card || (whole.face != face_kind::adventure && !castable_back(whole.face)) ||
            whole.face_card->has_type(card_type::land))
            return;
        cost_choice form;
        form.adventure = whole.face == face_kind::adventure;
        form.back_face = castable_back(whole.face);
        use(*whole.face_card, form);
    }

    // Each land `whole` may be played as: the card itself, or the land on its back (rule 712.12).
    template <class Use>
    static void each_land(const card& whole, Use use) {
        if (whole.has_type(card_type::land)) use(whole, cost_choice{});
        if (!whole.has_land_back()) return;
        cost_choice form;
        form.back_face = true;
        use(*whole.face_card, form);
    }

    // The ways to use one permission to play or cast a card (permission_id 0: any of them).
    void permitted(const temporary_cast_permission& permission, int only_object = 0) const {
        if (permission.player != player || (only_object != 0 && permission.object_id != only_object)) return;
        const auto location = engine_detail::locate_card(b, permission.object_id);
        const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
        if (!object) return;
        each_land(object->source, [&](const card&, const cost_choice& form) {   // "you may play that card": a land play
            probe(permitted_cast_action{object->id, permission.id, {}, std::nullopt, form});
        });
        each_face(object->source, [&](const card& face, const cost_choice& form) {
            if (permission.terms.front_only && (form.adventure || form.back_face)) return;
            spells(face, object->id, permission.terms.alternatives && !permission.alternate_cost, form,
                   [id = object->id, by = permission.id](const std::vector<target>& targets, const cost_choice& choice) {
                return permitted_cast_action{id, by, targets, std::nullopt, choice};
            }, permission.alternate_cost ? &*permission.alternate_cost : nullptr, 0, false, permission.terms.cost_increase);
        });
    }

    void priority() const {
        probe(pass_action{});
        const auto& state = b.players[player];
        for (const auto& object : state.hand) {
            const card& definition = object.source;
            each_land(definition, [&](const card&, const cost_choice& form) { probe(play_action{object.id, {}, form}); });
            each_face(definition, [&](const card& face, const cost_choice& form) {
                spells(face, object.id, true, form, [id = object.id](const std::vector<target>& targets, const cost_choice& choice) {
                    return play_action{id, targets, choice};
                });
            });
            for (const auto& ability : definition.activated_abilities)
                if (ability.from_hand) activations(definition, ability, object.id, nullptr);
            if (std::any_of(definition.cost_options.begin(), definition.cost_options.end(),   // lane U
                            [](const cost_option& option) { return option.kind == cost_option_kind::plot || option.kind == cost_option_kind::foretell; }))
                probe(plot_action{object.id});
        }
        if (state.companion) probe(companion_action{});
        for (const auto& object : state.graveyard) {
            // A land played from the graveyard (Crucible of Worlds) goes through cast_from_graveyard.
            // So does one played or cast because of "you may play lands and cast spells from your graveyard".
            const bool any_card = may_play_from_graveyard(b, player);
            each_land(object.source, [&](const card& land, const cost_choice& form) {
                if (any_card || may_play_lands_from_graveyard(b, player) || graveyard_cast_source(b, player, land))
                    probe(graveyard_cast_action{object.id, {}, std::nullopt, form});
                for (int source : other_grants(land, any_card || may_play_lands_from_graveyard(b, player))) {
                    cost_choice by = form;
                    by.graveyard_source = source;
                    probe(graveyard_cast_action{object.id, {}, std::nullopt, by});
                }
            });
            const auto make = [id = object.id](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{id, targets, std::nullopt, choice};
            };
            const bool mine = object.identity.owner == player;
            const bool retrace = mine && has_granted_retrace(b, player, object.source);
            const int exiles = mine ? granted_escape_exiles(b, player, object.source) : 0;
            each_face(object.source, [&](const card& face, const cost_choice& form) {
                const auto& own = face.cast_from_graveyard;   // flashback or escape
                if (own && own->by_bestow) spells(bestowed_definition(face), object.id, true, form, make);   // MTGO cube
                else if (own) spells(face, object.id, false, form, make, &own->cost, own->escape_exiles);
                if (any_card) {   // for its own cost, or an alternative to it
                    cost_choice printed = form;
                    printed.graveyard_play = own.has_value();
                    spells(face, object.id, true, printed, make);
                }
                // Retrace from an emblem or a static ability: its mana cost or an alternative one, and a land
                // card discarded as well.
                if (retrace) spells(face, object.id, true, form, make, nullptr, 0, true);
                // Lane Q: escape granted by a static ability (Underworld Breach), for its mana cost. A
                // card's own flashback or escape is tried first, and this one when the exiles don't fit it.
                if (exiles > 0) spells(face, object.id, false, form, make, nullptr, exiles);
                // Lane U (Lurrus): once during each of your turns, for its mana cost or an alternative one.
                // (Lane Y: or mayhem.)
                if (!mine) return;
                const bool mayhem = !any_card && has_mayhem(b, player, object);
                const bool other_way = own || any_card || mayhem;
                if (mayhem) {
                    cost_choice printed = form;
                    printed.graveyard_play = own.has_value();   // not its own flashback or escape
                    spells(face, object.id, false, printed, make);
                } else if (!other_way && graveyard_cast_source(b, player, face)) {
                    spells(face, object.id, true, form, make);
                }
                for (int source : other_grants(face, other_way)) {   // by a permission named by the player
                    cost_choice by = form;
                    by.graveyard_source = source;
                    spells(face, object.id, true, by, make);
                }
            });
            for (const auto& ability : object.source->activated_abilities)
                if (ability.from_graveyard) activations(object.source, ability, object.id, nullptr);
        }
        // Lane Y (Bolas's Citadel): the top card of the library, a spell for life rather than mana.
        // MTGO cube (Mystic Forge): or some spells from there for their costs.
        if (!state.library.empty() && may_look_at_library_top(b, player)) {
            const bool for_life = may_play_from_library_top(b, player);
            const auto& top = state.library.back();
            const card& definition = top.source;
            const mana_cost no_mana{};
            const auto make = [id = top.id](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{id, targets, std::nullopt, choice};
            };
            if (for_life)
                each_land(definition, [&](const card&, const cost_choice& form) {
                    probe(graveyard_cast_action{top.id, {}, std::nullopt, form});
                });
            each_face(definition, [&](const card& face, const cost_choice& form) {
                if (for_life) spells(face, top.id, false, form, make, &no_mana);
                if (!may_cast_from_library_top(b, player, face)) return;
                cost_choice printed = form;
                printed.graveyard_play = for_life;
                spells(face, top.id, true, printed, make);
            });
        }
        for (const auto& permission : b.cast_permissions) permitted(permission);
        for (const auto& gained : b.exile_abilities)   // MTGO cube (Q)
            for (const auto& ability : gained.source->activated_abilities)
                if (ability.index == gained.ability_index) activations(gained.source, ability, gained.object_id, nullptr);
        for (const auto& object : state.battlefield) {
            if (object.manifested) {   // lane Y: each way to pay its mana cost
                const mana_cost& cost = object.whole_card->cost;
                const std::size_t hybrids = cost.hybrid.size(), lives = static_cast<std::size_t>(cost.phyrexian_count());
                for (unsigned picks = 0; picks < (1u << std::min<std::size_t>(hybrids + lives, 6)); ++picks) {
                    turn_up_action up{object.id};
                    for (std::size_t i = 0; i < hybrids; ++i) up.choice.hybrid.push_back((picks >> i) & 1u);
                    for (std::size_t i = 0; i < lives; ++i) up.choice.phyrexian_life.push_back((picks >> (hybrids + i)) & 1u);
                    probe(up);
                }
            }
            if (object.prepared && object.prepare_spell)
                spells(*object.prepare_spell, -1, false, {}, [id = object.id](const std::vector<target>& targets, const cost_choice& choice) {
                    return prepared_cast_action{id, targets, std::nullopt, choice};
                });
            for (const auto& ability : object.source->activated_abilities)
                if (!ability.from_hand && !ability.from_graveyard && !ability.from_exile)
                    activations(object.source, ability, object.id, &object);
            for (const auto& lent : lent_abilities(b, object))   // MTGO cube
                for (const auto& ability : lent.source->activated_abilities)
                    if (ability.index == lent.own_index) activations(lent.source, ability, object.id, &object, lent.index);
        }
        all_mana_abilities();
    }

    void opening_hand() const {
        probe(keep_action{});
        probe(mulligan_action{});
        const auto& state = b.players[player];
        if (b.begin_choice) {   // lane Y
            for (const auto& each : state.hand)
                if (can_begin_with(each.source)) {
                    if (state.hand.size() == 1) probe(begin_action{each.id, 0});
                    for (const auto& other : state.hand)
                        if (other.id != each.id) probe(begin_action{each.id, other.id});
                }
            return;
        }
        if (state.mulligans == 0 || state.mulligan_bottomed) return;
        std::vector<int> hand;
        for (const auto& object : state.hand) hand.push_back(object.id);
        for (auto& picked : id_subsets(hand, state.mulligans, state.mulligans, card_sets)) probe(bottom_action{picked});
    }

    void trigger() const {
        const auto& pending = b.priority.pending;
        for (std::size_t i = 0; i < pending.size(); ++i) {
            const auto& entry = pending[i];
            if (entry.controller != player || !can_be_placed_now(b, i)) continue;
            // A modal ability: each allowed choice of modes, with that choice's targets (rule 603.3c).
            for (const auto& modes : ::mode_choices(mode_rule_of(entry.source, entry.event, entry.ability_index),
                                                    cost_variants, entry.x)) {
                const auto sets = target_choices(b, player, targets_needed(entry.source, entry.event,
                                                                        entry.ability_index, entry.source_object_id,
                                                                        modes, engine_detail::counted_targets(entry)), 0);
                bool accepted = false;
                for (const auto& targets : sets) accepted = probe(trigger_action{i, targets, {}, modes}) || accepted;
                if (accepted)
                    divisions_of(entry.source, entry.event, entry.ability_index, entry.source_object_id, modes,
                                 entry.x, 0, [&](const std::vector<target>& targets, const std::vector<int>& division) {
                                     return trigger_action{i, targets, division, modes};
                                 });
            }
            if (unrevealed_miracle(entry)) probe(trigger_action{i, {}, {}, {0}});
        }
    }

    // Keep every target, or change some: each target unchanged (unchosen) or any legal choice.
    void copy_targets() const {
        const auto view = copy_targets_for(b, player);
        if (!view) return;
        auto specs = view->specs;
        for (auto& spec : specs) {
            spec.optional = true;   // unchosen: unchanged
            if (spec.group == divided_target_group) spec.group = 0;   // the division stays as it was
        }
        auto sets = target_choices(b, player, specs, 0);
        // A target that was left unchosen stays so.
        sets.erase(std::remove_if(sets.begin(), sets.end(), [&](const std::vector<target>& set) {
                       for (std::size_t i = 0; i < set.size() && i < view->targets.size(); ++i)
                           if (engine_detail::no_target(view->targets[i]) && !engine_detail::no_target(set[i])) return true;
                       return false;
                   }), sets.end());
        thin(sets, copy_target_sets);   // keeping them all is the first
        for (auto& targets : sets) probe(copy_action{view->request_id, std::move(targets)});
    }

    void attackers() const {
        const auto& field = b.players[player].battlefield;
        std::vector<int> able;
        for (const auto& object : field)
            if (can_attack(b, object)) able.push_back(object.id);
        std::vector<int> required;
        for (int index : required_attackers(b, player)) required.push_back(field[static_cast<std::size_t>(index)].id);
        std::vector<int> planeswalkers;
        for (const auto& object : b.players[1 - player].battlefield)
            if (current_has_type(b, object, card_type::planeswalker)) planeswalkers.push_back(object.id);

        // Each creature stays back or attacks the player or one of their planeswalkers (rule 508.1b):
        // every combination when they fit, or else these first, each at one defender: the creatures
        // that must attack, every creature, each alone and all but one; then others spread over all of
        // the combinations. Creatures that must attack join each of the first ones.
        const std::size_t defenders = planeswalkers.size() + 1;
        std::vector<std::vector<int>> ways(able.size());   // per creature: -1 stay, 0 the player, or a planeswalker
        count total = 1;
        for (std::size_t i = 0; i < able.size(); ++i) {
            if (std::find(required.begin(), required.end(), able[i]) == required.end()) ways[i].push_back(-1);
            ways[i].push_back(0);
            ways[i].insert(ways[i].end(), planeswalkers.begin(), planeswalkers.end());
            total = times(total, ways[i].size());
        }
        const auto as_attack = [&](const std::vector<int>& row) {
            attack_action action;
            for (std::size_t i = 0; i < row.size(); ++i)
                if (row[i] >= 0) {
                    action.attacker_ids.push_back(able[i]);
                    action.planeswalker_ids.push_back(row[i]);
                }
            if (std::all_of(action.planeswalker_ids.begin(), action.planeswalker_ids.end(), [](int id) { return id == 0; }))
                action.planeswalker_ids.clear();
            return action;
        };
        if (total <= attack_sets) {
            bool none = false;
            for (const auto& row : product(ways, attack_sets)) {
                auto action = as_attack(row);
                none = none || action.attacker_ids.empty();
                probe(std::move(action));
            }
            // A creature "must attack if able": staying back is listed when the engine allows it.
            if (!none) probe(attack_action{});
            return;
        }
        const auto with_required = [&](std::vector<int> ids) {
            for (int id : required)
                if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
            return ids;
        };
        std::vector<std::vector<int>> declarations{with_required({}), able};
        for (int id : able) declarations.push_back(with_required({id}));
        for (int id : able) {
            std::vector<int> rest;
            for (int other : able)
                if (other != id) rest.push_back(other);
            declarations.push_back(with_required(rest));
        }
        thin(declarations, attack_sets / 2 / defenders);
        std::vector<std::vector<int>> seen;
        std::vector<std::vector<std::pair<int, int>>> declared;
        std::size_t listed = 0;
        const auto attack = [&](attack_action action) {
            std::vector<std::pair<int, int>> key;
            for (std::size_t i = 0; i < action.attacker_ids.size(); ++i)
                key.push_back({action.attacker_ids[i], action.planeswalker_ids.empty() ? 0 : action.planeswalker_ids[i]});
            std::sort(key.begin(), key.end());
            if (listed >= attack_sets || std::find(declared.begin(), declared.end(), key) != declared.end()) return;
            declared.push_back(std::move(key));
            if (probe(std::move(action))) ++listed;
        };
        for (const auto& ids : declarations) {
            auto key = ids;
            std::sort(key.begin(), key.end());
            if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
            seen.push_back(std::move(key));
            // Every attacker at the player, then (for a planeswalker the defender controls) at it.
            attack(attack_action{ids});
            if (ids.empty()) continue;
            for (int walker : planeswalkers) attack(attack_action{ids, std::vector<int>(ids.size(), walker)});
        }
        for (const auto& row : product(ways, attack_sets)) {
            auto action = as_attack(row);
            // The same creatures all at the player come before a split among the defenders.
            if (!action.planeswalker_ids.empty()) attack(attack_action{action.attacker_ids});
            attack(std::move(action));
        }
    }

    void blockers() const {
        std::vector<int> attacking, creatures;
        for (const auto& object : b.players[1 - player].battlefield)
            if (object.attacking) attacking.push_back(object.id);
        for (const auto& object : b.players[player].battlefield)
            if (current_has_type(b, object, card_type::creature) && !object.tapped) creatures.push_back(object.id);
        std::vector<block_action> candidates;
        // Each creature blocks nothing (0) or one attacker: every combination when they fit.
        std::vector<std::vector<int>> choices(creatures.size(), attacking);
        for (auto& each : choices) each.insert(each.begin(), 0);
        std::size_t combinations_count = 1;
        for (const auto& each : choices) {
            combinations_count *= each.size();
            if (combinations_count > block_sets) break;
        }
        const auto as_blocks = [&](const std::vector<int>& row) {
            block_action blocks;
            for (std::size_t i = 0; i < row.size(); ++i)
                if (row[i] != 0) blocks.blocks.push_back({creatures[i], row[i]});
            return blocks;
        };
        if (combinations_count <= block_sets) {
            for (const auto& row : product(choices, block_sets)) candidates.push_back(as_blocks(row));
        } else {
            // Canonical declarations: no blocks; each single block; each attacker blocked by every
            // creature, and by each pair (for menace); the creatures spread over the attackers.
            candidates.push_back({});
            for (int blocker : creatures)
                for (int attacker : attacking) candidates.push_back({{{blocker, attacker}}});
            for (int attacker : attacking) {
                block_action all;
                for (int blocker : creatures) all.blocks.push_back({blocker, attacker});
                candidates.push_back(std::move(all));
            }
            for (int attacker : attacking)
                for (const auto& pair : combinations(static_cast<int>(creatures.size()), 2, block_pairs))
                    candidates.push_back({{{creatures[static_cast<std::size_t>(pair[0])], attacker},
                                           {creatures[static_cast<std::size_t>(pair[1])], attacker}}});
            block_action even;
            for (std::size_t i = 0; i < creatures.size() && !attacking.empty(); ++i)
                even.blocks.push_back({creatures[i], attacking[i % attacking.size()]});
            candidates.push_back(std::move(even));
            thin(candidates, block_sets / 2);
            for (const auto& row : product(choices, block_sets)) candidates.push_back(as_blocks(row));   // spread over all
        }
        std::vector<std::vector<std::pair<int, int>>> declared;
        std::size_t listed = 0;
        for (auto& candidate : candidates) {
            std::vector<std::pair<int, int>> key;
            for (const auto& each : candidate.blocks) key.push_back({each.blocker_id, each.attacker_id});
            std::sort(key.begin(), key.end());
            if (listed >= block_sets || std::find(declared.begin(), declared.end(), key) != declared.end()) continue;
            declared.push_back(std::move(key));
            if (probe(std::move(candidate))) ++listed;
        }
    }

    void combat_damage() const {
        const auto choices = pending_combat_damage(b);
        std::vector<std::vector<combat_damage_assignment>> per_attacker;
        for (const auto& choice : choices) {
            std::vector<combat_damage_assignment> options;
            const auto add = [&](combat_damage_assignment assignment) {
                const auto same = [&](const combat_damage_assignment& other) {
                    if (other.to_defender != assignment.to_defender || other.blockers.size() != assignment.blockers.size())
                        return false;
                    for (std::size_t i = 0; i < other.blockers.size(); ++i)
                        if (other.blockers[i].blocker_id != assignment.blockers[i].blocker_id ||
                            other.blockers[i].damage != assignment.blockers[i].damage)
                            return false;
                    return true;
                };
                if (std::none_of(options.begin(), options.end(), same)) options.push_back(std::move(assignment));
            };
            // Lethal damage to each blocker in order, the rest to the defender or to one blocker;
            // and everything to one blocker.
            const auto lethal_then = [&](int rest_to) {   // rest_to: a blocker's position, or -1 for the defender
                combat_damage_assignment assignment{choice.attacker_id, {}};
                int remaining = choice.damage;
                for (const auto& blocker : choice.blockers) {
                    const int amount = std::min(remaining, blocker.lethal_damage);
                    assignment.blockers.push_back({blocker.id, amount});
                    remaining -= amount;
                }
                if (rest_to < 0) assignment.to_defender = remaining;
                else assignment.blockers[static_cast<std::size_t>(rest_to)].damage += remaining;
                return assignment;
            };
            if (choice.can_damage_defender) add(lethal_then(-1));
            for (std::size_t k = 0; k < choice.blockers.size(); ++k) add(lethal_then(static_cast<int>(k)));
            for (std::size_t k = 0; k < choice.blockers.size(); ++k) {
                combat_damage_assignment all{choice.attacker_id, {}};
                for (std::size_t i = 0; i < choice.blockers.size(); ++i)
                    all.blockers.push_back({choice.blockers[i].id, i == k ? choice.damage : 0});
                add(std::move(all));
            }
            if (choice.can_damage_defender) {
                combat_damage_assignment all{choice.attacker_id, {}};
                for (const auto& blocker : choice.blockers) all.blockers.push_back({blocker.id, 0});
                all.to_defender = choice.damage;
                add(std::move(all));
            }
            // Any other split: the attacker's controller divides the damage as they choose (rule 510.1c).
            const int parts = static_cast<int>(choice.blockers.size()) + (choice.can_damage_defender ? 1 : 0);
            for (const count at : spread(share_count(choice.damage + parts, parts), damage_splits)) {
                const auto row = shares_at(choice.damage + parts, parts, at);
                combat_damage_assignment split{choice.attacker_id, {}};
                for (std::size_t i = 0; i < choice.blockers.size(); ++i)
                    split.blockers.push_back({choice.blockers[i].id, row[i] - 1});
                if (choice.can_damage_defender) split.to_defender = row.back() - 1;
                add(std::move(split));
            }
            per_attacker.push_back(std::move(options));
        }
        for (auto& assignments : product(per_attacker, damage_sets)) probe(damage_action{std::move(assignments)});
    }

    void discard() const {
        const auto& hand = b.players[player].hand;
        const auto limit = hand_size_limit(b, player);
        if (hand.size() <= limit) return;
        const int extra = static_cast<int>(hand.size() - limit);
        std::vector<int> ids;
        for (const auto& object : hand) ids.push_back(object.id);
        for (auto& picked : id_subsets(ids, extra, extra, card_sets)) probe(discard_action{std::move(picked)});
    }

    void replacement() const {
        const auto choice = zone_choice_for(b, player);
        if (!choice) return;
        // discard_land: 0 declines, N discards the Nth listed land card; copy (lane S): 0 enters as
        // itself, N as a copy of the Nth listed object.
        const bool declinable = choice->kind == zone_choice_kind::discard_land || choice->kind == zone_choice_kind::copy;
        const int count = choice->kind == zone_choice_kind::pay_life ? 2
                        : static_cast<int>(choice->options.size()) + (declinable ? 1 : 0);
        for (int selection = 0; selection < count; ++selection) probe(replacement_action{choice->id, selection});
    }

    void game_event() const {
        const auto choice = event_choice_for(b, player);
        if (!choice) return;
        if (choice->kind != event_choice_kind::damage_distribution) {
            for (std::size_t i = 0; i < choice->options.size(); ++i)
                probe(game_event_action{choice->id, static_cast<int>(i)});
            return;
        }
        // Each way to split the shield over the sources (each at most its limit), at most distributions.
        std::vector<std::vector<int>> splits;
        std::vector<int> split;
        const auto fill = [&](const auto& self, std::size_t at, int left) -> void {
            if (splits.size() >= cost_variants_built) return;
            if (at == choice->options.size()) {
                if (left == 0) splits.push_back(split);
                return;
            }
            for (int amount = std::min(left, choice->options[at].limit); amount >= 0; --amount) {
                split.push_back(amount);
                self(self, at + 1, left - amount);
                split.pop_back();
            }
        };
        fill(fill, 0, choice->amount_to_distribute);
        thin(splits, distributions);
        for (auto& each : splits) probe(game_event_action{choice->id, 0, std::move(each)});
    }

    void library_search() const {
        const auto search = library_search_for(b, player);
        if (!search) return;
        for (const auto& option : search->options) probe(search_action{search->request_id, option.object_id});
        if (library_search_may_fail(b)) probe(search_action{search->request_id, std::nullopt});
    }

    void library_look() const {
        const auto look = library_look_for(b, player);
        if (!look) return;
        std::vector<int> ids;
        for (const auto& each : look->cards) ids.push_back(each.object_id);
        const int n = static_cast<int>(ids.size());
        std::vector<library_look_choice> candidates;
        switch (look->spec.mode) {
            case look_mode::scry:
            case look_mode::surveil: {
                // Which cards stay on top (in the order seen; every order for up to scry_orders_up_to
                // cards). All on top and all away come first; then the choices for the first
                // scry_split_cards cards (the rest stay on top).
                const bool scry = look->spec.mode == look_mode::scry;
                const auto add = [&](const std::vector<bool>& moved) {
                    std::vector<int> top, away;   // both in the order seen
                    for (int i = 0; i < n; ++i)
                        (moved[static_cast<std::size_t>(i)] ? away : top).push_back(ids[static_cast<std::size_t>(i)]);
                    std::vector<int> order = top;
                    std::sort(order.begin(), order.end());
                    do {
                        if (candidates.size() >= look_sets) return;
                        library_look_choice choice;
                        choice.top = top.size() <= scry_orders_up_to ? order : top;
                        (scry ? choice.bottom : choice.graveyard) = away;
                        candidates.push_back(std::move(choice));
                    } while (top.size() <= scry_orders_up_to && std::next_permutation(order.begin(), order.end()));
                };
                const std::vector<bool> none(static_cast<std::size_t>(n), false), all(static_cast<std::size_t>(n), true);
                add(none);
                if (n > 0) add(all);
                const int split = std::min(n, scry_split_cards);
                for (int mask = 1; mask < (1 << split); ++mask) {
                    std::vector<bool> moved = none;
                    for (int i = 0; i < split; ++i) moved[static_cast<std::size_t>(i)] = ((mask >> i) & 1) != 0;
                    if (moved != all) add(moved);
                }
                break;
            }
            case look_mode::arrange: {
                std::vector<int> order = ids;
                std::sort(order.begin(), order.end());
                std::vector<std::vector<int>> orders;
                if (n <= arrange_orders_up_to) {
                    do orders.push_back(order); while (std::next_permutation(order.begin(), order.end()));
                } else {   // as seen, reversed, and each card moved to the top
                    orders.push_back(ids);
                    orders.emplace_back(ids.rbegin(), ids.rend());
                    for (int i = 1; i < n; ++i) {
                        auto moved = ids;
                        std::rotate(moved.begin(), moved.begin() + i, moved.begin() + i + 1);
                        orders.push_back(std::move(moved));
                    }
                }
                for (const auto& each : orders)
                    for (const bool shuffle : {false, true}) {
                        if (shuffle && !look->spec.may_shuffle) continue;
                        library_look_choice choice;
                        choice.top = each;
                        choice.shuffle = shuffle;
                        if (candidates.size() < look_sets) candidates.push_back(std::move(choice));
                    }
                break;
            }
            case look_mode::take: {
                std::vector<int> eligible;
                for (const auto& each : look->cards)
                    if (each.can_take) eligible.push_back(each.object_id);
                const int lo = look->spec.take_optional ? 0 : look->must_take;
                auto sets = look->spec.one_per_card_type ? sets_of_different_types(*look, lo)
                                                         : id_subsets(eligible, lo, look->must_take, look_sets);
                for (const auto& taken : sets) {
                    library_look_choice choice;
                    (look->spec.take_to_top ? choice.top : choice.hand) = taken;   // lane Q: keep_top
                    auto& rest = look->spec.rest_to_graveyard ? choice.graveyard : choice.bottom;
                    for (int id : ids)
                        if (std::find(taken.begin(), taken.end(), id) == taken.end()) rest.push_back(id);
                    candidates.push_back(std::move(choice));
                }
                break;
            }
        }
        for (auto& choice : candidates) probe(look_action{look->request_id, std::move(choice)});
    }

    // "For each card type, you may ... a card of that type": sets in which each card can stand for a type of its
    // own. Three quarters of the list for the largest ones, the rest spread over the smaller.
    static std::vector<std::vector<int>> sets_of_different_types(const library_look_view& look, int lo) {
        std::vector<const library_look_card*> cards;
        for (const auto& each : look.cards)
            if (each.can_take && cards.size() < 12) cards.push_back(&each);
        const auto n = cards.size();
        std::vector<std::vector<std::vector<int>>> by_size(n + 1);
        for (unsigned mask = 0; mask < (1u << n); ++mask) {
            // The sets of types the cards so far can use up.
            std::set<std::vector<card_type>> used{{}};
            std::vector<int> ids;
            for (std::size_t i = 0; i < n && !used.empty(); ++i) {
                if (((mask >> i) & 1u) == 0) continue;
                ids.push_back(cards[i]->object_id);
                std::set<std::vector<card_type>> next;
                for (const auto& before : used)
                    for (const card_type type : cards[i]->types) {
                        if (std::find(before.begin(), before.end(), type) != before.end()) continue;
                        auto after = before;
                        after.insert(std::upper_bound(after.begin(), after.end(), type), type);
                        next.insert(std::move(after));
                    }
                used = std::move(next);
            }
            if (!used.empty()) by_size[ids.size()].push_back(std::move(ids));
        }
        std::size_t largest = n;
        while (largest > 0 && by_size[largest].empty()) --largest;
        std::vector<std::vector<int>> result, smaller;
        for (std::size_t size = 0; size < largest; ++size)
            if (static_cast<int>(size) >= lo) smaller.insert(smaller.end(), by_size[size].begin(), by_size[size].end());
        const std::size_t few = std::min(smaller.size(), std::max(look_sets / 4, look_sets - std::min(look_sets, by_size[largest].size())));
        for (const count at : spread(by_size[largest].size(), look_sets - few))
            result.push_back(by_size[largest][static_cast<std::size_t>(at)]);
        for (const count at : spread(smaller.size(), few)) result.push_back(smaller[static_cast<std::size_t>(at)]);
        return result;
    }

    void hand_choice() const {
        const auto view = hand_choice_for(b, player);
        if (!view) return;
        std::vector<int> eligible;
        for (const auto& each : view->cards)
            if (each.eligible) eligible.push_back(each.object_id);
        if (!view->to_library_top) {
            for (auto& picked : id_subsets(eligible, view->min, view->count, card_sets))
                probe(hand_choice_action{view->request_id, std::move(picked)});
            return;
        }
        // "On top of your library in any order": every order of each set.
        std::size_t orders = 1;
        for (int i = 2; i <= std::min(view->count, static_cast<int>(eligible.size())); ++i) orders *= static_cast<std::size_t>(i);
        for (auto& picked : id_subsets(eligible, view->min, view->count, std::max<std::size_t>(ordered_card_sets / orders, 1))) {
            std::sort(picked.begin(), picked.end());
            do probe(hand_choice_action{view->request_id, picked});
            while (std::next_permutation(picked.begin(), picked.end()));
        }
    }

    void permanent_choice() const {
        const auto view = permanent_choice_for(b, player);
        if (!view) return;
        std::vector<int> ids;
        for (const auto& each : view->options) ids.push_back(each.object_id);
        std::vector<std::vector<int>> picks;
        if (view->purpose == permanent_choice_purpose::keep) picks.push_back(view->suggested);
        auto sets = id_subsets(ids, view->min, view->count, card_sets);
        if (const auto* request = std::get_if<permanent_choice_request>(&*b.priority.resolving->choice);
            request && view->purpose == permanent_choice_purpose::keep) {   // one permanent for each category
            std::vector<std::vector<int>> ways;
            for (const auto& category : request->filter.alternatives) {
                target_filter only;
                only.alternatives = {category};
                ways.emplace_back();
                for (int id : ids)
                    if (permanent_matches(b, *find_permanent(b, id), only, player)) ways.back().push_back(id);
                if (ways.back().empty()) ways.back().push_back(0);
            }
            std::set<std::vector<int>> kept;
            for (const auto& row : product(ways, card_sets)) {
                std::set<int> chosen(row.begin(), row.end());
                chosen.erase(0);
                kept.emplace(chosen.begin(), chosen.end());
            }
            sets.assign(kept.begin(), kept.end());
        }
        if (view->purpose == permanent_choice_purpose::untap) {
            // Your own first: every set of them is listed as if the opponent had none, then some with theirs.
            std::vector<int> own;
            for (int id : ids)
                if (const permanent* object = find_permanent(b, id); object && object->controller == player) own.push_back(id);
            if (own.size() < ids.size()) {
                sets = id_subsets(own, view->min, view->count, card_sets);
                for (auto& each : id_subsets(ids, view->min, view->count, card_sets))
                    if (std::any_of(each.begin(), each.end(), [&](int id) { return !std::count(own.begin(), own.end(), id); }))
                        sets.push_back(std::move(each));
            }
        }
        for (auto& each : sets) {
            auto sorted = each;
            auto suggested = view->suggested;
            std::sort(sorted.begin(), sorted.end());
            std::sort(suggested.begin(), suggested.end());
            if (view->purpose != permanent_choice_purpose::keep || sorted != suggested) picks.push_back(std::move(each));
        }
        for (auto& picked : picks) probe(permanent_choice_action{view->request_id, std::move(picked)});
    }

    void optional_choice() const {
        const auto view = optional_choice_for(b, player);
        if (!view) return;
        probe(optional_action{view->request_id, true});
        probe(optional_action{view->request_id, false});
        if (view->cast_object_id == 0) return;
        // "You may cast that card": no, or each way of casting it now; mana abilities to pay for it.
        for (const auto& permission : b.cast_permissions) permitted(permission, view->cast_object_id);
        all_mana_abilities();
    }

    void color_choice() const {
        const auto view = color_choice_for(b, player);
        if (!view) return;
        for (card_color color : {card_color::white, card_color::blue, card_color::black, card_color::red,
                                 card_color::green})
            probe(color_action{view->request_id, color_bit(color)});
        if (view->allow_colorless) probe(color_action{view->request_id, 0});
    }

    void mana_payment() const {
        const auto view = mana_payment_for(b, player);
        if (!view) return;
        probe(payment_action{view->request_id, true});
        probe(payment_action{view->request_id, false});
        all_mana_abilities();
    }
};
}

std::vector<game_action> legal_game_actions(const Battle& b) {
    const auto decision = current_decision(b);
    std::vector<game_action> result;
    const lister list{b, decision.player, result};
    switch (decision.kind) {
        case decision_kind::finished: break;
        case decision_kind::advance: list.probe(advance_action{}); break;
        case decision_kind::opening_hand: list.opening_hand(); break;
        case decision_kind::replacement: list.replacement(); break;
        case decision_kind::library_search: list.library_search(); break;
        case decision_kind::library_look: list.library_look(); break;
        case decision_kind::trigger: list.trigger(); break;
        case decision_kind::priority: list.priority(); break;
        case decision_kind::attackers: list.attackers(); break;
        case decision_kind::blockers: list.blockers(); break;
        case decision_kind::combat_damage: list.combat_damage(); break;
        case decision_kind::discard: list.discard(); break;
        case decision_kind::game_event: list.game_event(); break;
        case decision_kind::hand_choice: list.hand_choice(); break;
        case decision_kind::optional_choice: list.optional_choice(); break;
        case decision_kind::color_choice: list.color_choice(); break;
        case decision_kind::mana_payment: list.mana_payment(); break;
        case decision_kind::permanent_choice: list.permanent_choice(); break;
        case decision_kind::copy_targets: list.copy_targets(); break;
    }
    return result;
}

move_starts engine_detail::starts_of_moves(const Battle& b) {
    const auto decision = current_decision(b);
    move_starts result;
    const lister list{b, decision.player, result.whole, &result};
    if (decision.kind == decision_kind::priority) list.priority();
    else if (decision.kind == decision_kind::optional_choice) list.optional_choice();
    return result;
}

std::vector<move_target> engine_detail::everything_to_target(const Battle& b, int chooser) {
    std::vector<move_target> result;
    for (const auto& each : target_universe(b, chooser)) result.push_back({each.probe, each.chosen});
    return result;
}

std::vector<game_action> legal_game_actions(const Battle& b, int player) {
    if (current_decision(b).player != player) return {};
    return legal_game_actions(b);
}
