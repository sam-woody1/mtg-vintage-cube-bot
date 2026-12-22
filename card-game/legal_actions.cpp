// legal_game_actions: a capped, deterministic list of legal actions for the current decision.
//
// Candidates are built from the decision's own view (hand_choice_for, pending_combat_damage, a
// card's costs and target specs, ...) and each is kept only if is_legal_game_action accepts it, so
// the rules live in the engine alone. Where the full space is too large (target combinations, X,
// card subsets, attack and block declarations) the candidates are walked in a fixed order and cut
// off at the caps in legal_action_caps (game_actions.h).
#include "game_actions.h"
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "effects.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <tuple>

namespace {
using namespace legal_action_caps;

// The k-element subsets of 0..n-1 in lexicographic order, at most `cap` of them.
std::vector<std::vector<int>> combinations(int n, int k, std::size_t cap) {
    std::vector<std::vector<int>> result;
    if (k < 0 || k > n || cap == 0) return result;
    std::vector<int> pick(static_cast<std::size_t>(k));
    for (int i = 0; i < k; ++i) pick[static_cast<std::size_t>(i)] = i;
    while (result.size() < cap) {
        result.push_back(pick);
        int i = k - 1;
        while (i >= 0 && pick[static_cast<std::size_t>(i)] == n - k + i) --i;
        if (i < 0) break;
        ++pick[static_cast<std::size_t>(i)];
        for (int j = i + 1; j < k; ++j) pick[static_cast<std::size_t>(j)] = pick[static_cast<std::size_t>(j - 1)] + 1;
    }
    return result;
}

// Subsets of `ids` with lo..hi members, smallest first, at most `cap` in all.
std::vector<std::vector<int>> id_subsets(const std::vector<int>& ids, int lo, int hi, std::size_t cap) {
    std::vector<std::vector<int>> result;
    const int n = static_cast<int>(ids.size());
    for (int k = std::max(lo, 0); k <= std::min(hi, n) && result.size() < cap; ++k)
        for (const auto& pick : combinations(n, k, cap - result.size())) {
            std::vector<int> chosen;
            for (int index : pick) chosen.push_back(ids[static_cast<std::size_t>(index)]);
            result.push_back(std::move(chosen));
        }
    return result;
}

// Every row taking one item from each list (the last list varying fastest), at most `cap`.
template <class T>
std::vector<std::vector<T>> product(const std::vector<std::vector<T>>& lists, std::size_t cap) {
    std::vector<std::vector<T>> result;
    for (const auto& list : lists)
        if (list.empty()) return result;
    std::vector<std::size_t> at(lists.size(), 0);
    while (result.size() < cap) {
        std::vector<T> row;
        for (std::size_t i = 0; i < lists.size(); ++i) row.push_back(lists[i][at[i]]);
        result.push_back(std::move(row));
        std::size_t i = lists.size();
        while (i > 0 && ++at[i - 1] == lists[i - 1].size()) at[--i] = 0;
        if (i == 0) break;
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

// X from 0 to what could be affordable, at most max_x.
std::vector<int> x_values(int upper) { return range(0, std::clamp(upper, 0, max_x)); }

// The engine's default ({}: the first payable combination), then explicit life-or-mana picks for
// each Phyrexian symbol: every combination for up to phyrexian_all_up_to symbols, otherwise all
// mana and all life.
std::vector<std::vector<bool>> phyrexian_choices(int count) {
    if (count <= 0) return {{}};
    if (count > phyrexian_all_up_to) return {{}, std::vector<bool>(static_cast<std::size_t>(count), false),
                                             std::vector<bool>(static_cast<std::size_t>(count), true)};
    std::vector<std::vector<bool>> result{{}};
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

bool card_matches(const card& source, const target_filter& filter, int player) {
    return filter.empty() || matches_filter(filter, card_filter_subject(source, player), player);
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
        return id_subsets(lists.front(), count, count, cost_card_sets);
    }
    std::vector<std::vector<int>> result;
    for (auto& row : product(lists, sacrifice_rows))
        if (distinct(row) && result.size() < cost_card_sets) result.push_back(std::move(row));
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

std::vector<target_option> target_universe(const Battle& b) {
    std::vector<target_option> all;
    for (int seat = 0; seat < 2; ++seat) all.push_back({target{seat}, target{seat}});
    for (int seat = 0; seat < 2; ++seat) {
        const auto& field = b.players[seat].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i) {
            target chosen;
            chosen.permanent_id = field[i].id;
            all.push_back({target{seat, static_cast<int>(i)}, chosen});
        }
    }
    for (const auto& entry : b.priority.stack) all.push_back({target{-1, -1, entry.id}, target{-1, -1, entry.id}});
    for (int seat = 0; seat < 2; ++seat)
        for (const auto& object : b.players[seat].graveyard)
            all.push_back({target{-1, -1, 0, object.id}, target{-1, -1, 0, object.id}});
    for (const auto& object : b.exile) all.push_back({target{-1, -1, 0, 0, object.id}, target{-1, -1, 0, 0, object.id}});
    return all;
}

bool same_target(const target& a, const target& b) {
    return a.player_index == b.player_index && a.permanent_id == b.permanent_id && a.stack_id == b.stack_id &&
           a.graveyard_id == b.graveyard_id && a.exile_id == b.exile_id;
}

bool target_before(const target& a, const target& b) {
    return std::tie(a.player_index, a.permanent_id, a.stack_id, a.graveyard_id, a.exile_id) <
           std::tie(b.player_index, b.permanent_id, b.stack_id, b.graveyard_id, b.exile_id);
}

// The ways to split `total` into `parts` shares of at least 1, in lexicographic order, at most `cap`.
std::vector<std::vector<int>> shares(int total, int parts, std::size_t cap) {
    std::vector<std::vector<int>> result;
    if (parts < 1 || total < parts) return result;
    std::vector<int> row(static_cast<std::size_t>(parts));
    const auto fill = [&](const auto& self, int at, int left) -> void {
        if (result.size() >= cap) return;
        if (at == parts - 1) {
            row[static_cast<std::size_t>(at)] = left;
            result.push_back(row);
            return;
        }
        for (int amount = 1; amount <= left - (parts - 1 - at); ++amount) {
            row[static_cast<std::size_t>(at)] = amount;
            self(self, at + 1, left - amount);
        }
    };
    fill(fill, 0, total);
    return result;
}

// Target combinations for these specs (an unchosen target for "up to"), at most target_sets.
// `casting_id`: the card being cast, which can't target itself. Empty if a required target has
// no legal choice.
std::vector<std::vector<target>> target_choices(const Battle& b, int controller, const std::vector<target_spec>& specs,
                                             int casting_id) {
    if (specs.empty()) return {{}};
    const auto universe = target_universe(b);
    std::vector<std::vector<target>> per_spec;
    for (const auto& spec : specs) {
        std::vector<target> options;
        if (spec.optional) options.push_back(target{});
        for (const auto& option : universe) {
            if (casting_id != 0 && (option.chosen.graveyard_id == casting_id || option.chosen.exile_id == casting_id))
                continue;
            if (is_valid_target(b, spec, option.probe, controller)) options.push_back(option.chosen);
        }
        if (options.empty()) return {};
        per_spec.push_back(std::move(options));
    }
    std::vector<std::vector<target>> result;
    for (auto& row : product(per_spec, target_rows)) {
        bool clash = false;   // one word "target" names an object once (rule 115.3)
        for (std::size_t i = 0; i < row.size() && !clash; ++i)
            for (std::size_t j = 0; j < i && !clash; ++j)
                clash = (specs[i].group != 0 && specs[i].group == specs[j].group &&
                         !engine_detail::no_target(row[i]) && same_target(row[i], row[j])) ||
                        // A divided amount's targets in one order only: their shares are listed separately.
                        (specs[i].group == divided_target_group && specs[j].group == divided_target_group &&
                         !target_before(row[j], row[i]));
        // Lane Y (Goblin Welder): a card in the graveyard of the previous target's controller.
        for (std::size_t i = 1; i < row.size() && !clash; ++i)
            if (specs[i].owner_controls_previous) {
                const permanent* previous = find_permanent(b, row[i - 1].permanent_id);
                const auto location = engine_detail::locate_card(b, row[i].graveyard_id);
                clash = !previous || !location || location->player != previous->controller;
            }
        if (!clash) result.push_back(std::move(row));
        if (result.size() >= target_sets) break;
    }
    return result;
}

struct lister {
    const Battle& b;
    int player;
    std::vector<game_action>& out;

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
        std::size_t listed = 0;
        int refused = 0;
        for (int k = 2; k <= total && listed < divisions; ++k) {
            const auto sets = target_choices(b, player, targets_needed(definition, event, ability_index, source_id,
                                                                       modes, static_cast<std::size_t>(k)),
                                             casting_id);
            if (sets.empty()) return;   // not that many different targets
            for (const auto& targets : sets)
                for (const auto& division : shares(total, k, divisions - listed)) {
                    if (listed >= divisions) return;
                    if (probe(make(targets, division))) ++listed;
                    else if (listed == 0 && ++refused >= refusals_before_giving_up) return;
                }
        }
    }

    std::vector<int> hand_ids_except(int except, const target_filter& filter) const {
        std::vector<int> ids;
        for (const auto& object : b.players[player].hand)
            if (object.id != except && card_matches(object.source, filter, player)) ids.push_back(object.id);
        return ids;
    }

    // The cost choices for casting `definition` (spell_id: its card, -1 for a copy).
    // `alternatives`: alternative and evoke costs may be used (casting from hand). `paid`: the
    // mana cost this way of casting pays instead of the printed one (a graveyard or permission
    // cost), or null; its X and Phyrexian symbols are the ones chosen. `escape`: other graveyard
    // cards exiled as part of an escape cost. `retrace`: a land card is discarded as well (rule 702.81a).
    std::vector<cost_choice> spell_costs(const card& definition, int spell_id, bool alternatives,
                                         const mana_cost* paid, int escape = 0, bool retrace = false) const {
        const auto& state = b.players[player];
        std::vector<const cost_option*> options{nullptr};
        const cost_option* kicker = nullptr;
        const cost_option* buyback = nullptr;
        bool delve = false;
        for (const auto& option : definition.cost_options) {
            if (option.kind == cost_option_kind::kicker) kicker = kicker ? kicker : &option;
            else if (option.kind == cost_option_kind::buyback) buyback = buyback ? buyback : &option;
            else if (option.kind == cost_option_kind::delve) delve = true;
            else if (option.kind == cost_option_kind::plot || option.kind == cost_option_kind::miracle ||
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
        const auto modes = mode_choices(definition);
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
            if (option)
                for (int i = 0; i < option->sacrifice; ++i) requirements.push_back({option->sacrifice_filter, false});
            const auto sacrifices = sacrifice_choices(b, player, 0, requirements);
            const auto exiles = id_subsets(graveyard, exile_cost + escape, exile_cost + escape, cost_card_sets);
            std::vector<std::vector<int>> pitches{{}}, returns{{}};
            if (option && option->exile_from_hand > 0)
                pitches = id_subsets(hand_ids_except(spell_id, option->exile_filter), option->exile_from_hand,
                                     option->exile_from_hand, cost_card_sets);
            if (option && option->return_to_hand > 0) {
                std::vector<int> ids;
                for (const auto& object : state.battlefield)
                    if (permanent_matches(b, object, option->return_filter, player)) ids.push_back(object.id);
                returns = id_subsets(ids, option->return_to_hand, option->return_to_hand, cost_card_sets);
            }
            for (const bool kicked : {false, true})
            for (const bool bought : {false, true}) {
                if ((kicked && !kicker) || (bought && !buyback)) continue;
                mana_cost base = option ? option->mana : paid ? *paid : definition.cost;
                if (kicked) base += kicker->mana;
                if (bought) base += buyback->mana;
                std::vector<int> xs{0};
                if (base.x_count > 0) xs = x_values(mana_available(state) / base.x_count);
                // Lane R: kicker {X} can't have X 0.
                if (kicked && kicker->mana.x_count > 0) xs.erase(std::remove(xs.begin(), xs.end(), 0), xs.end());
                else if (definition.x_life_cost) xs = x_values(state.life);
                const auto phyrexian = phyrexian_choices(base.phyrexian_count());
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
                                             id_subsets(others, discards, discards, retrace ? card_sets : cost_card_sets))
                                        for (const auto& exiled : exiles)
                                        for (const auto& delved : delve_choices(delve, graveyard, exiled, base.generic_cost))
                                        for (const auto& tapped : improvise_choices(definition, base.generic_cost - static_cast<int>(delved.size())))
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
                                            if (result.size() >= cost_variants) return result;
                                        }
                                    }
                }
            }
        }
        return result;
    }

    // Lane U: improvise (rule 702.126): none; then untapped artifacts for as much of `generic` as
    // they can pay, those without mana abilities first.
    std::vector<std::vector<int>> improvise_choices(const card& definition, int generic) const {
        std::vector<std::vector<int>> result{{}};
        if (!definition.has_keyword(keyword::improvise) || generic <= 0) return result;
        std::vector<int> plain, producing;
        for (const auto& object : b.players[player].battlefield)
            if (!object.tapped && current_has_type(b, object, card_type::artifact))
                (mana_abilities_of(b, object).empty() ? plain : producing).push_back(object.id);
        plain.insert(plain.end(), producing.begin(), producing.end());
        const int most = std::min(generic, static_cast<int>(plain.size()));
        if (most > 0) result.emplace_back(plain.begin(), plain.begin() + most);
        return result;
    }

    // Delve (rule 702.66): graveyard cards (not the ones `taken` for another cost) exiled to pay for
    // up to `generic` of the generic mana. None; then as many as possible; then each smaller count
    // down to one, each the first such cards (at most cost_card_sets choices in all).
    static std::vector<std::vector<int>> delve_choices(bool delve, const std::vector<int>& graveyard,
                                                       const std::vector<int>& taken, int generic) {
        std::vector<std::vector<int>> result{{}};
        if (!delve) return result;
        std::vector<int> free;
        for (int id : graveyard)
            if (std::find(taken.begin(), taken.end(), id) == taken.end()) free.push_back(id);
        const int most = std::min(generic, static_cast<int>(free.size()));
        for (int count = most; count >= 1 && result.size() < cost_card_sets; --count)
            result.emplace_back(free.begin(), free.begin() + count);
        return result;
    }

    // Each way to cast `definition`: `make(targets, choice)` builds the action.
    template <class Make>
    void spells(const card& definition, int spell_id, bool alternatives, cost_choice base, Make make,
                const mana_cost* paid = nullptr, int escape = 0, bool retrace = false) const {
        // Lane Y: an Arcane spell may have one other card's effects spliced onto it.
        if (base.splice_ids.empty() && definition.has_subtype("Arcane"))
            for (const auto& object : b.players[player].hand) {
                mana_cost cost;
                const auto merged = spliced_definition(b, player, spell_id, definition, {object.id}, cost);
                if (!merged) continue;
                cost_choice spliced = base;
                spliced.splice_ids = {object.id};
                spells(*merged, spell_id, alternatives, spliced, make, paid, escape, retrace);
            }
        if (alternatives && !definition.bestowed &&   // lane Y: bestow
            std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::bestow; }))
            spells(bestowed_definition(definition), spell_id, alternatives, base, make, paid, escape, retrace);
        if (!definition.overload_effects.empty() && alternatives)   // lane Y: overload
            spells(overloaded_definition(definition), spell_id, alternatives, base, make, paid, escape, retrace);
        for (auto choice : spell_costs(definition, spell_id, alternatives, paid, escape, retrace)) {
            choice.splice_ids = base.splice_ids;
            choice.adventure = base.adventure;
            choice.back_face = base.back_face;
            choice.graveyard_play = base.graveyard_play;
            // Lane U: "up to X targets": a multikicker count is X.
            const bool counted_x = std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                [](const cost_option& option) { return option.kind == cost_option_kind::multikicker || option.kind == cost_option_kind::squad; });
            const auto slots = counted_target_slots(definition, effect_event::cast, 1, counted_x ? choice.replicate : choice.x, 0);
            const auto sets = target_choices(b, player, targets_needed(definition, effect_event::cast, 1, 0, choice.modes, slots),
                                          spell_id);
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
    void activations(const card& definition, const activated_ability& ability, int source_id,
                     const permanent* source) const {
        const auto& state = b.players[player];
        std::vector<int> xs{0};
        if (ability.loyalty_x) xs = x_values(source ? source->counter_count("loyalty") : 0);
        else if (ability.mana.x_count > 0) xs = x_values(mana_available(state) / ability.mana.x_count);
        const auto sacrifices = sacrifice_choices(b, player, source_id, ability.sacrifices);
        std::vector<int> hand, graveyard;
        for (const auto& object : state.hand) hand.push_back(object.id);
        for (const auto& object : state.graveyard) graveyard.push_back(object.id);
        const auto discards = id_subsets(hand, ability.discard_cost, ability.discard_cost, cost_card_sets);
        const auto exiles = id_subsets(graveyard, ability.exile_graveyard_cost, ability.exile_graveyard_cost,
                                       cost_card_sets);
        // Lane Y: ninjutsu: each unblocked attacker it could return.
        std::vector<std::vector<int>> returns{{}};
        if (ability.ninjutsu) {
            returns.clear();
            for (int id : unblocked_attackers(b, player)) returns.push_back({id});
        }
        std::vector<std::vector<int>> crews{{}};
        if (ability.crew > 0) crews = crew_choices(ability.crew, source_id, ability.saddle);
        if (ability.waterbend) {   // lane Y: none, and as many as can help (those without mana abilities first)
            std::vector<int> plain, producing;
            for (int id : waterbend_candidates(b, player, ability.tap_source ? source_id : 0))
                (mana_abilities_of(b, *find_permanent(b, id)).empty() ? plain : producing).push_back(id);
            plain.insert(plain.end(), producing.begin(), producing.end());
            const int most = std::min(ability.mana.generic_cost, static_cast<int>(plain.size()));
            if (most > 0) crews.emplace_back(plain.begin(), plain.begin() + most);
        }
        if (ability.tap_filter) {   // lane Y
            crews.clear();
            for (int id : tap_cost_candidates(b, player, *ability.tap_filter)) crews.push_back({id});
        }
        const bool x_targets = std::any_of(definition.effects.begin(), definition.effects.end(), [&](const effect& e) {
            return e.targets_x && e.event == effect_event::activated && e.ability_index == ability.index;
        });
        std::size_t variants = 0;
        // A modal ability: each allowed choice of modes, with that choice's targets (rule 602.2b).
        for (const auto& modes : ::mode_choices(mode_rule_of(definition, effect_event::activated, ability.index),
                                                cost_variants))
            for (const int x : xs) {
                // "Untap X target lands": X targets, so the choices depend on X.
                const auto sets = target_choices(b, player, targets_needed(definition, effect_event::activated,
                                                                        ability.index, source_id, modes,
                                                                        x_targets ? static_cast<std::size_t>(x) : 0),
                                                 0);
                for (const auto& life : phyrexian_choices(ability.mana.phyrexian_count()))
                    for (const auto& sacrificed : sacrifices)
                        for (const auto& discarded : discards)
                            for (const auto& exiled : exiles)
                                for (const auto& tapped : crews)
                                for (const auto& returned : returns) {
                                    if (++variants > cost_variants) return;
                                    activation_payment payment;
                                    payment.choice.x = x;
                                    payment.choice.phyrexian_life = life;
                                    payment.choice.sacrifice_ids = sacrificed;
                                    payment.choice.discard_ids = discarded;
                                    payment.choice.exile_ids = exiled;
                                    payment.choice.tap_ids = tapped;
                                    payment.choice.return_ids = returned;
                                    payment.choice.modes = modes;
                                    with_targets(sets, [&](const std::vector<target>& targets) {
                                        return activate_action{source_id, ability.index, targets, payment};
                                    });
                                }
            }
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

    // The ways to use one permission to play or cast a card (permission_id 0: any of them).
    void permitted(const temporary_cast_permission& permission, int only_object = 0) const {
        if (permission.player != player || (only_object != 0 && permission.object_id != only_object)) return;
        const auto location = engine_detail::locate_card(b, permission.object_id);
        const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
        if (!object) return;
        if (object->source->has_type(card_type::land)) {   // "you may play that card": a land play
            probe(permitted_cast_action{object->id, permission.id, {}, std::nullopt, {}});
            return;
        }
        spells(object->source, object->id, permission.terms.alternatives && !permission.alternate_cost, {},
               [&](const std::vector<target>& targets, const cost_choice& choice) {
            return permitted_cast_action{object->id, permission.id, targets, std::nullopt, choice};
        }, permission.alternate_cost ? &*permission.alternate_cost : nullptr);
    }

    void priority() const {
        probe(pass_action{});
        const auto& state = b.players[player];
        for (const auto& object : state.hand) {
            const card& definition = object.source;
            if (definition.has_type(card_type::land)) {
                probe(play_action{object.id});
            } else {
                spells(definition, object.id, true, {}, [&](const std::vector<target>& targets, const cost_choice& choice) {
                    return play_action{object.id, targets, choice};
                });
            }
            // An adventure (rule 715.3) or a modal double-faced card's back face.
            if (definition.face_card && (definition.face == face_kind::adventure || castable_back(definition.face)) &&
                !definition.face_card->has_type(card_type::land)) {
                cost_choice form;
                form.adventure = definition.face == face_kind::adventure;
                form.back_face = castable_back(definition.face);
                spells(*definition.face_card, object.id, true, form,
                       [&](const std::vector<target>& targets, const cost_choice& choice) {
                           return play_action{object.id, targets, choice};
                       });
            }
            for (const auto& ability : definition.activated_abilities)
                if (ability.from_hand) activations(definition, ability, object.id, nullptr);
            if (std::any_of(definition.cost_options.begin(), definition.cost_options.end(),   // lane U
                            [](const cost_option& option) { return option.kind == cost_option_kind::plot; }))
                probe(plot_action{object.id});
        }
        for (const auto& object : state.graveyard) {
            // A land played from the graveyard (Crucible of Worlds) goes through cast_from_graveyard.
            // So does one played or cast because of "you may play lands and cast spells from your graveyard".
            const bool any_card = may_play_from_graveyard(b, player);
            if (object.source->has_type(card_type::land)) {
                if (any_card || may_play_lands_from_graveyard(b, player) || graveyard_cast_source(b, player, object.source))
                    probe(graveyard_cast_action{object.id, {}, std::nullopt, {}});
                continue;
            }
            const auto make = [&](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{object.id, targets, std::nullopt, choice};
            };
            const auto& own = object.source->cast_from_graveyard;   // flashback or escape
            if (own) spells(object.source, object.id, false, {}, make, &own->cost, own->escape_exiles);
            if (any_card) {   // for its own cost, or an alternative to it
                cost_choice printed;
                printed.graveyard_play = own.has_value();
                spells(object.source, object.id, true, printed, make);
            }
            // Retrace from an emblem or a static ability: its mana cost, and a land card discarded as well.
            if (object.identity.owner == player && has_granted_retrace(b, player, object.source))
                spells(object.source, object.id, false, {}, make, nullptr, 0, true);
            // Lane Q: escape granted by a static ability (Underworld Breach), for its mana cost. A
            // card's own flashback or escape is tried first, and this one when the exiles don't fit it.
            if (const int exiles = object.identity.owner == player ? granted_escape_exiles(b, player, object.source)
                                                                   : 0;
                exiles > 0)
                spells(object.source, object.id, false, {}, make, nullptr, exiles);
            // Lane U (Lurrus): once during each of your turns, for its mana cost.
            // (Lane Y: or mayhem.)
            if (!own && !any_card && object.identity.owner == player &&
                (graveyard_cast_source(b, player, object.source) || has_mayhem(b, player, object)))
                spells(object.source, object.id, false, {}, make);
            for (const auto& ability : object.source->activated_abilities)
                if (ability.from_graveyard) activations(object.source, ability, object.id, nullptr);
        }
        // Lane Y (Bolas's Citadel): the top card of the library, a spell for life rather than mana.
        if (!state.library.empty() && may_play_from_library_top(b, player)) {
            const auto& top = state.library.back();
            const card& definition = top.source;
            const mana_cost no_mana{};
            const auto make = [&](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{top.id, targets, std::nullopt, choice};
            };
            if (definition.has_type(card_type::land)) probe(graveyard_cast_action{top.id, {}, std::nullopt, {}});
            else spells(definition, top.id, false, {}, make, &no_mana);
            if (definition.face_card && (definition.face == face_kind::adventure || castable_back(definition.face)) &&
                !definition.face_card->has_type(card_type::land)) {
                cost_choice form;
                form.adventure = definition.face == face_kind::adventure;
                form.back_face = castable_back(definition.face);
                spells(*definition.face_card, top.id, false, form, make, &no_mana);
            }
        }
        for (const auto& permission : b.cast_permissions) permitted(permission);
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
            if (object.prepared && object.source->face_card)
                spells(*object.source->face_card, -1, false, {}, [&](const std::vector<target>& targets, const cost_choice& choice) {
                    return prepared_cast_action{object.id, targets, std::nullopt, choice};
                });
            for (const auto& ability : object.source->activated_abilities)
                if (!ability.from_hand && !ability.from_graveyard)
                    activations(object.source, ability, object.id, &object);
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
            if (entry.controller != player) continue;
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
        if (sets.size() > copy_target_sets) sets.resize(copy_target_sets);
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

        // First the creatures that must attack alone and every creature that can; then every subset
        // of up to attack_all_subsets_up_to attackers, beyond that each creature alone and all but
        // one. The creatures that must attack join each declaration, and repeats are dropped.
        const auto with_required = [&](std::vector<int> ids) {
            for (int id : required)
                if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
            return ids;
        };
        std::vector<std::vector<int>> declarations{with_required({}), able};
        if (able.size() <= attack_all_subsets_up_to) {
            for (auto& ids : id_subsets(able, 0, static_cast<int>(able.size()), std::size_t{1} << able.size()))
                declarations.push_back(with_required(std::move(ids)));
        } else {
            for (int id : able) declarations.push_back(with_required({id}));
            for (int id : able) {
                std::vector<int> rest;
                for (int other : able)
                    if (other != id) rest.push_back(other);
                declarations.push_back(with_required(rest));
            }
        }
        std::vector<std::vector<int>> seen;
        std::size_t listed = 0;
        const auto attack = [&](attack_action action) {
            if (listed < attack_sets && probe(std::move(action))) ++listed;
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
            block_action spread;
            for (std::size_t i = 0; i < creatures.size() && !attacking.empty(); ++i)
                spread.blocks.push_back({creatures[i], attacking[i % attacking.size()]});
            candidates.push_back(std::move(spread));
        }
        std::size_t tried = 0;
        for (auto& candidate : candidates) {
            if (++tried > block_sets) return;
            probe(std::move(candidate));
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
            if (splits.size() >= distributions) return;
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
        for (auto& each : splits) probe(game_event_action{choice->id, 0, std::move(each)});
    }

    void library_search() const {
        const auto search = library_search_for(b, player);
        if (!search) return;
        for (const auto& option : search->options) probe(search_action{search->request_id, option.object_id});
        probe(search_action{search->request_id, std::nullopt});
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
                for (const auto& taken : id_subsets(eligible, lo, look->must_take, look_sets)) {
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

    void hand_choice() const {
        const auto view = hand_choice_for(b, player);
        if (!view) return;
        std::vector<int> eligible;
        for (const auto& each : view->cards)
            if (each.eligible) eligible.push_back(each.object_id);
        for (auto& picked : id_subsets(eligible, view->min, view->count, card_sets))
            probe(hand_choice_action{view->request_id, std::move(picked)});
    }

    void permanent_choice() const {
        const auto view = permanent_choice_for(b, player);
        if (!view) return;
        std::vector<int> ids;
        for (const auto& each : view->options) ids.push_back(each.object_id);
        std::vector<std::vector<int>> picks;
        if (view->purpose == permanent_choice_purpose::keep) picks.push_back(view->suggested);
        for (auto& each : id_subsets(ids, view->min, view->count, card_sets)) {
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

std::vector<game_action> legal_game_actions(const Battle& b, int player) {
    if (current_decision(b).player != player) return {};
    return legal_game_actions(b);
}
