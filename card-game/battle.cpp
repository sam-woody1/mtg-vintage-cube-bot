#include "battle.h"
#include "static_abilities.h"
#include "effects.h"
#include "player.h"
#include "combat.h"
#include "continuous_effects.h"
#include "mana_abilities.h"
#include "sacrifice_costs.h"
#include "triggers.h"
#include "zones.h"
#include "monarch.h"
#include "paying.h"
#include "sagas.h"
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

static bool is_main_phase_of(const Battle& b, int player_index){
    return b.active_player == player_index &&
           (b.step == turn_step::main1 || b.step == turn_step::main2);
}

bool engine_detail::sorcery_timing(const Battle& b, int player) {
    return is_main_phase_of(b, player) && b.priority.stack.empty();
}

static bool can_cast_now(const Battle& b, int player_index, const card& c){
    // "Can cast spells only any time they could cast a sorcery" beats flash (rule 101.2).
    if (casts_only_at_sorcery_speed(b, player_index)) return engine_detail::sorcery_timing(b, player_index);
    if (c.has_type(card_type::instant) || c.has_keyword(keyword::flash) || c.has_keyword(keyword::flash_sacrifice))
        return true;
    if (c.has_type(card_type::sorcery) && b.players[player_index].sorceries_as_flash) return true;
    return engine_detail::sorcery_timing(b, player_index);
}

// Plays the land with this object ID from wherever it is (the hand, or a graveyard with Crucible
// of Worlds, or exile with a permission). The caller checks that the player may play it from there.
// `resolving`: an effect lets them play it as it resolves, so the timing and priority don't matter.
static bool play_land_object(Battle& b, int player_index, int object_id, card_ref land, bool resolving = false){
    Player& p = b.players[player_index];
    if (!resolving && (!is_main_phase_of(b, player_index) || !b.priority.stack.empty())) return false;
    if (p.lands_played_this_turn >= land_plays_allowed(b, player_index)) return false;

    const auto from = engine_detail::locate_card(b, object_id);
    const int card_id = from ? engine_detail::identity_at(b, *from).id : 0;
    zone_destination to{zone::battlefield, player_index};
    to.transformed = land->is_face;   // MTGO cube: a modal double-faced card's land face
    if (!engine_detail::request_card_move(b, object_id, to))
        return false;
    p.lands_played_this_turn++;
    // The land played ("When you play another land"): the permanent it became, or the card where
    // it still is while its move waits for a replacement choice.
    int played_id = object_id;
    for (const permanent& each : p.battlefield)
        if (each.identity.id == card_id) played_id = each.id;
    engine_detail::game_event played{trigger_event::plays_land, played_id, player_index};
    played.nth_this_turn = p.lands_played_this_turn;
    played.object = painted_subject(b, land, player_index);
    engine_detail::raise_event(b, played);
    if (!resolving) engine_detail::grant_priority(b, player_index);
    return true;
}

static bool play_land(Battle& b, int player_index, int hand_index, const card_ref& land){
    return play_land_object(b, player_index, b.players[player_index].hand[hand_index].id, land);
}

// The land this choice plays `whole` as: a land card, or the land on a modal double-faced card's back
// (rule 712.12: the player chooses which face they are playing). Null: it isn't a land play.
static std::optional<card_ref> land_face(const card_ref& whole, const cost_choice& choice) {
    if (choice.adventure) return std::nullopt;
    if (choice.back_face) return whole->has_land_back() ? std::optional<card_ref>{card_ref{whole->face_card}} : std::nullopt;
    return whole->has_type(card_type::land) ? std::optional<card_ref>{whole} : std::nullopt;
}

// A land play takes no targets, mana or cost choices.
static bool plain_land_play(const std::vector<target>& targets, const std::optional<mana_pool>& allocation,
                            const cost_choice& choice) {
    return targets.empty() && !allocation && choice.x == 0 && choice.mana.empty() &&
           choice.hybrid.empty() && choice.phyrexian_life.empty() && choice.option == 0 && !choice.kicked &&
           choice.pitch_ids.empty() && choice.return_ids.empty() && choice.modes.empty() &&
           choice.discard_ids.empty() && choice.sacrifice_ids.empty() && !choice.adventure &&
           choice.splice_ids.empty() && choice.counter_kind == 0;   // back_face: see land_face
}

namespace {
// `spell`: the spell the mana pays for; null for a cost that isn't a spell's.
bool may_spend_on(mana_restriction restriction, const card* spell) {
    switch (restriction) {
        case mana_restriction::none:
        case mana_restriction::creature_spells_haste: return true;
        case mana_restriction::artifact_spells: return spell && spell->has_type(card_type::artifact);
        case mana_restriction::legendary_spells_uncounterable:
            return spell && spell->has_supertype(card_supertype::legendary);
        case mana_restriction::not_nonartifact_spells: return !spell || spell->has_type(card_type::artifact);
    }
    return false;
}

int* pool_slots(mana_pool& pool, int index) {
    int* slots[] = {&pool.white, &pool.blue, &pool.black, &pool.red, &pool.green, &pool.colorless};
    return slots[index];
}

// How a spell's cost is paid: the player's pools after payment and the life to pay.
struct spell_payment {
    mana_pool mana;
    std::vector<restricted_mana> restricted;
    int life = 0;
    bool uncounterable = false;
    bool gains_haste = false;   // lane Y (Arena of Glory)
    int colors = 0;   // how many colors of mana it spends (converge, sunburst)
};

// Lane Y (Arena of Glory): with no allocation chosen, a creature spell's generic cost takes the mana that
// gives it haste first. Nothing if there is no such mana.
std::optional<mana_pool> haste_mana_first(const Player& p, const card* spell, const mana_pool& pool, const mana_cost& cost) {
    if (!spell || !spell->has_type(card_type::creature)) return std::nullopt;
    mana_pool haste;
    for (const auto& extra : p.restricted_mana)
        if (extra.restriction == mana_restriction::creature_spells_haste) {
            mana_pool copy = extra.mana;
            for (int i = 0; i < 6; ++i) *pool_slots(haste, i) += *pool_slots(copy, i);
        }
    if (haste.total() == 0) return std::nullopt;
    mana_cost colored = cost;
    colored.generic_cost = 0;
    mana_pool spent = to_pool(colored), left = pool;
    int generic = cost.generic_cost;
    for (const bool only_haste : {true, false})
        for (const int i : {5, 0, 1, 2, 3, 4}) {   // as pay() does: colorless, then WUBRG
            const int free = *pool_slots(left, i) - *pool_slots(spent, i);
            const int have = only_haste ? std::min(free, *pool_slots(haste, i) - *pool_slots(spent, i)) : free;
            const int used = std::max(0, std::min(have, generic));
            *pool_slots(spent, i) += used;
            generic -= used;
        }
    return spent;
}

// Converge and sunburst count the colors of mana spent: with no allocation chosen, such a spell's generic
// cost takes one mana of each color its other symbols didn't, the colors with the most mana left first, then
// the rest as pay() does. Nothing for any other spell.
std::optional<mana_pool> most_colors(const card* spell, const mana_pool& pool, const mana_cost& cost) {
    if (!spell || (spell->entering_counters_per_color.empty() &&
                   std::none_of(spell->effects.begin(), spell->effects.end(), [](const effect& e) {
                       return e.amount_is_colors_spent || e.condition == effect_condition::target_mv_at_most_colors_spent;
                   })))
        return std::nullopt;
    mana_cost colored = cost;
    colored.generic_cost = 0;
    mana_pool spent = to_pool(colored), left = pool;
    int generic = cost.generic_cost;
    const auto free = [&](int i) { return *pool_slots(left, i) - *pool_slots(spent, i); };
    while (generic > 0) {
        int best = -1;
        for (int i = 0; i < 5; ++i)
            if (*pool_slots(spent, i) == 0 && free(i) > 0 && (best < 0 || free(i) > free(best))) best = i;
        if (best < 0) break;
        ++*pool_slots(spent, best);
        --generic;
    }
    for (const int i : {5, 0, 1, 2, 3, 4}) {
        const int used = std::max(0, std::min(free(i), generic));
        *pool_slots(spent, i) += used;
        generic -= used;
    }
    return spent;
}

// Restricted mana the spell (or, with no spell, the other cost) may use is spent before
// unrestricted mana of the same color, since it is good for less. `life`: what the player has
// left for Phyrexian symbols.
std::optional<spell_payment> plan_payment(const Player& p, const card* spell, int life, const mana_cost& cost,
                                          const cost_choice& mana_choice,
                                          const std::optional<mana_pool>& allocation) {
    mana_pool combined = p.mana;
    for (const auto& extra : p.restricted_mana)
        if (may_spend_on(extra.restriction, spell)) {
            mana_pool copy = extra.mana;
            for (int i = 0; i < 6; ++i) *pool_slots(combined, i) += *pool_slots(copy, i);
        }
    const auto chosen = choose_payment(combined, life, cost, mana_choice, allocation);
    if (!chosen) return std::nullopt;
    mana_pool after = combined;
    auto planned = allocation ? std::nullopt : most_colors(spell, combined, chosen->mana);
    if (!allocation && !planned) planned = haste_mana_first(p, spell, combined, chosen->mana);
    if (!(allocation    ? pay(after, chosen->mana, *allocation)
          : planned     ? pay(after, chosen->mana, *planned)
                        : pay(after, chosen->mana)))
        return std::nullopt;

    spell_payment result{p.mana, p.restricted_mana, chosen->life};
    for (int i = 0; i < 6; ++i) {
        int used = *pool_slots(combined, i) - *pool_slots(after, i);
        if (i < 5 && used > 0) ++result.colors;   // WUBRG; colorless mana has no color
        // Lane Y: mana that gives a creature spell haste goes first to a creature spell, last to anything else.
        const bool haste_last = !spell || !spell->has_type(card_type::creature);
        if (haste_last) {
            int others = *pool_slots(result.mana, i);
            for (auto& extra : result.restricted)
                if (extra.restriction != mana_restriction::creature_spells_haste && may_spend_on(extra.restriction, spell))
                    others += *pool_slots(extra.mana, i);
            for (auto& extra : result.restricted)
                if (extra.restriction == mana_restriction::creature_spells_haste && used > others) {
                    const int spent = std::min(*pool_slots(extra.mana, i), used - others);
                    *pool_slots(extra.mana, i) -= spent;
                    used -= spent;
                }
        }
        for (auto& extra : result.restricted) {
            if (used == 0) break;
            if (!may_spend_on(extra.restriction, spell)) continue;
            if (extra.restriction == mana_restriction::creature_spells_haste) {
                if (haste_last) continue;
                if (*pool_slots(extra.mana, i) > 0) result.gains_haste = true;
            }
            int& have = *pool_slots(extra.mana, i);
            const int spent = std::min(have, used);
            if (spent > 0 && extra.restriction == mana_restriction::legendary_spells_uncounterable)
                result.uncounterable = true;
            have -= spent;
            used -= spent;
        }
        *pool_slots(result.mana, i) -= used;
    }
    result.restricted.erase(std::remove_if(result.restricted.begin(), result.restricted.end(),
                                           [](const restricted_mana& extra) { return extra.mana.total() == 0; }),
                            result.restricted.end());
    return result;
}

std::optional<spell_payment> plan_spell_payment(const Player& p, const card& spell, const mana_cost& cost,
                                                const cost_choice& choice,
                                                const std::optional<mana_pool>& allocation) {
    // "Pay X life": X is chosen as the spell is cast and paid with the other costs; a player can
    // pay only as much life as they have (rule 119.4).
    cost_choice mana_choice = choice;
    int x_life = 0;
    if (spell.x_life_cost) {
        if (choice.x < 0) return std::nullopt;   // paying more life than you have fails below
        x_life = choice.x;
        mana_choice.x = 0;
    }
    auto result = plan_payment(p, &spell, p.life - x_life, cost, mana_choice, allocation);
    if (result) result->life += x_life;
    return result;
}
}

bool can_pay(const payment_due& due, const std::optional<mana_pool>& allocation) {
    const Player& p = due.game.players[due.game.paying_player];
    const auto planned = due.spell ? plan_spell_payment(p, *due.spell, due.cost, due.choice, allocation)
                                         : plan_payment(p, nullptr, p.life - due.life, due.cost, due.choice, allocation);
    return planned && due.life <= p.life - planned->life;
}

std::optional<payment_due> payment_due_for(const Battle& b, const game_action& action, bool any_targets) {
    Battle trial = b;
    trial.pause_to_pay = true;
    trial.any_targets = any_targets;
    try {
        apply_game_action(trial, action);
    } catch (payment_due& due) {
        due.game.any_targets = false;
        return std::move(due);
    }
    return std::nullopt;
}

std::optional<engine_detail::cost_payment> engine_detail::plan_cost_payment(
    const Player& p, int life, const mana_cost& cost, const cost_choice& choice,
    const std::optional<mana_pool>& allocation) {
    auto planned = plan_payment(p, nullptr, life, cost, choice, allocation);
    if (!planned) return std::nullopt;
    return cost_payment{planned->mana, std::move(planned->restricted), planned->life};
}

// Whether an alternative cost's condition lets the player use it now.
static bool cost_option_allowed(const Battle& b, int player, const cost_option& option) {
    switch (option.condition) {
        case cost_option_condition::none: return true;
        case cost_option_condition::not_your_turn: return b.active_player != player;
        case cost_option_condition::your_turn: return b.active_player == player;
        case cost_option_condition::first_spell_this_game: return b.players[player].spells_cast_this_game == 0;   // lane W
        case cost_option_condition::control:
            return std::any_of(b.players[player].battlefield.begin(), b.players[player].battlefield.end(),
                               [&](const permanent& each) {
                                   return matches_filter(option.condition_filter, permanent_filter_subject(b, each),
                                                         player);
                               });
    }
    return false;
}

// The cards and permanents an alternative cost moves: exactly as many as it asks for, each
// different, none of them the spell, and each matching its filter.
static bool cost_moves_fit(const Battle& b, int player, int spell_id, const cost_option* option,
                           const cost_choice& choice) {
    const int pitch = option ? option->exile_from_hand : 0;
    const int returns = option ? option->return_to_hand : 0;
    if (static_cast<int>(choice.pitch_ids.size()) != pitch || static_cast<int>(choice.return_ids.size()) != returns)
        return false;
    std::vector<int> seen;
    for (int id : choice.pitch_ids) {
        const auto& hand = b.players[player].hand;
        const auto found = std::find_if(hand.begin(), hand.end(), [id](const card_instance& each) { return each.id == id; });
        if (id == spell_id || found == hand.end() || std::count(seen.begin(), seen.end(), id) ||
            !matches_filter(option->exile_filter, painted_subject(b, found->source, player), player))
            return false;
        seen.push_back(id);
    }
    for (int id : choice.return_ids) {
        const permanent* object = find_permanent(b, id);
        if (!object || object->controller != player || std::count(seen.begin(), seen.end(), id) ||
            std::count(choice.sacrifice_ids.begin(), choice.sacrifice_ids.end(), id) ||
            !matches_filter(option->return_filter, permanent_filter_subject(b, *object), player))
            return false;
        seen.push_back(id);
    }
    return true;
}

// A modal spell's chosen modes in printed order (rule 700.2), or nothing if the choice isn't
// allowed. A spell that isn't modal chooses none (a permanent's modes belong to its abilities).
static std::optional<std::vector<int>> chosen_modes(const Battle& b, int player, const card& definition,
                                                    const cost_choice& choice) {
    const auto& rule = definition.modes;   // MTGO cube: "if you control a Wizard as you cast this spell"
    if (rule && !rule->more_if_controls.empty() && static_cast<int>(choice.modes.size()) > rule->choose_min &&
        controlled_matching(b, player, rule->more_if_controls, 0) == 0)
        return std::nullopt;
    return sorted_modes(mode_rule_of(definition, effect_event::cast, 1), choice.modes);
}

// The additional costs a cast pays besides its mana (card_additional_costs): the sacrifices (the
// card's own, then the chosen one, then an alternative cost's), and the cards discarded, cards
// exiled from the graveyard and life paid. Nothing if the choice of additional cost is wrong.
struct extra_costs {
    std::vector<sacrifice_requirement> sacrifices;
    int discard = 0;
    int exile = 0;
    int life = 0;
};
static std::optional<extra_costs> chosen_extra_costs(const card& definition, const cost_option* option,
                                                     const cost_option* kicker, const cost_choice& choice) {
    extra_costs result{definition.additional_sacrifices};
    const auto add = [&result](const additional_cost& cost) {
        switch (cost.kind) {
            case additional_cost_kind::sacrifice: result.sacrifices.push_back({cost.filter, false}); break;
            case additional_cost_kind::discard: result.discard += cost.amount; break;
            case additional_cost_kind::exile_graveyard: result.exile += cost.amount; break;
            case additional_cost_kind::life: result.life += cost.amount; break;
        }
    };
    for (const auto& cost : definition.additional_costs) add(cost);
    // A choice of additional costs: exactly one is paid (rule 601.2b).
    if (definition.additional_choices.empty() != (choice.additional_choice == 0)) return std::nullopt;
    if (choice.additional_choice != 0) {
        const auto& choices = definition.additional_choices;
        const auto found = std::find_if(choices.begin(), choices.end(), [&](const additional_cost& each) {
            return each.position == choice.additional_choice;
        });
        if (found == choices.end()) return std::nullopt;
        add(*found);
    }
    if (option)
        for (int i = 0; i < option->sacrifice; ++i) result.sacrifices.push_back({option->sacrifice_filter, false});
    if (kicker)   // MTGO cube: bargain
        for (int i = 0; i < kicker->sacrifice; ++i) result.sacrifices.push_back({kicker->sacrifice_filter, false});
    return result;
}

// The graveyard cards exiled to pay for a spell: exactly `wanted` for its additional cost
// (exile_ids), and any number for delve (delve_ids, only on a spell with delve). Each is a different
// card in the caster's graveyard other than the spell itself. Escape may also exile cards that another of
// its costs puts there (Underworld Breach's rulings): discarded cards and sacrificed permanents.
static bool graveyard_exiles_fit(const Battle& b, int player, int spell_id, const card& definition, int wanted,
                                 bool escape, int escape_types, int evidence, const cost_choice& choice) {
    const int exiled = static_cast<int>(choice.exile_ids.size());
    if (escape_types > 0 || evidence > 0 ? exiled < wanted : exiled != wanted) return false;
    if (evidence > 0) {   // MTGO cube: collect evidence N (rule 701.59a)
        int total = 0;
        for (int id : choice.exile_ids)
            if (const auto at = engine_detail::locate_card(b, id)) total += engine_detail::definition_at(b, *at).mana_value();
        if (total < evidence) return false;
    }
    if (escape_types > 0) {   // MTGO cube (Nethergoyf): "any number of other cards ... with four or more card types among them"
        unsigned types = 0;
        for (int id : choice.exile_ids)
            if (const auto at = engine_detail::locate_card(b, id)) types |= card_type_bits(engine_detail::definition_at(b, *at));
        if (count_bits(types) < escape_types) return false;
    }
    const bool delve = std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                                   [](const cost_option& each) { return each.kind == cost_option_kind::delve; });
    if (!delve && !choice.delve_ids.empty()) return false;
    const auto& graveyard = b.players[player].graveyard;
    std::vector<int> seen;
    const auto paid = [&](int id) {
        return std::count(choice.sacrifice_ids.begin(), choice.sacrifice_ids.end(), id) +
               std::count(choice.discard_ids.begin(), choice.discard_ids.end(), id) > 0;
    };
    if (escape && std::any_of(choice.exile_ids.begin(), choice.exile_ids.end(), paid)) {
        // Only what really reaches the graveyard: not a token, or a card a replacement effect sends elsewhere.
        Battle after = b;
        std::vector<int> cards;
        std::vector<zone_move> moves;
        for (int id : choice.sacrifice_ids) moves.push_back({id, engine_detail::sacrifice_destination()});
        for (int id : choice.discard_ids) moves.push_back({id, {zone::graveyard}, true});
        for (int id : choice.exile_ids) {
            if (!paid(id)) continue;
            const auto at = engine_detail::locate_card(b, id);
            if (!at) return false;
            cards.push_back(engine_detail::identity_at(b, *at).id);
        }
        engine_detail::move_cards_simultaneously(after, moves);
        const auto& reached = after.players[player].graveyard;
        for (int card : cards)
            if (std::none_of(reached.begin(), reached.end(),
                             [card](const card_instance& each) { return each.identity.id == card && !each.source->token; }))
                return false;
    }
    for (const auto* ids : {&choice.exile_ids, &choice.delve_ids})
        for (int id : *ids) {
            const bool there = (escape && ids == &choice.exile_ids && paid(id)) ||
                               std::any_of(graveyard.begin(), graveyard.end(),
                                           [id](const card_instance& each) { return each.id == id; });
            if (id == spell_id || !there || std::count(seen.begin(), seen.end(), id)) return false;
            seen.push_back(id);
        }
    return true;
}

void engine_detail::loosen_mana(mana_cost& total, cost_choice& paying, bool any_type) {
    total.generic_cost += total.w_cost + total.u_cost + total.b_cost + total.r_cost + total.g_cost +
                          static_cast<int>(total.hybrid.size());
    total.w_cost = total.u_cost = total.b_cost = total.r_cost = total.g_cost = 0;
    if (any_type) total.generic_cost += std::exchange(total.colorless_cost, 0);
    total.hybrid.clear();
    paying.hybrid.clear();
    const auto with_life = std::exchange(paying.phyrexian_life, {});
    std::size_t symbol = 0;
    for (auto& count : total.phyrexian)
        for (int left = std::exchange(count, 0); left > 0; --left, ++symbol) {
            if (symbol < with_life.size() && with_life[symbol]) {
                ++count;
                paying.phyrexian_life.push_back(true);
            } else {
                ++total.generic_cost;
            }
        }
}

// Escalate's discards and additional discard costs (`extra`): the right number of distinct cards
// from the hand, other than the spell and the cards exiled to pay for it.
static bool discards_fit(const Battle& b, int player, int spell_id, const card& definition, int modes, int extra,
                         const cost_choice& choice) {
    const int wanted = (definition.modes ? definition.modes->escalate_discard * std::max(0, modes - 1) : 0) + extra;
    if (static_cast<int>(choice.discard_ids.size()) != wanted) return false;
    const auto& hand = b.players[player].hand;
    std::vector<int> seen;
    for (int id : choice.discard_ids) {
        const bool in_hand = std::any_of(hand.begin(), hand.end(), [id](const card_instance& each) { return each.id == id; });
        if (id == spell_id || !in_hand || std::count(seen.begin(), seen.end(), id) ||
            std::count(choice.pitch_ids.begin(), choice.pitch_ids.end(), id))
            return false;
        seen.push_back(id);
    }
    return true;
}

// How a spell is cast besides from its card: as an adventure (the card is `whole_card`), or as a
// copy of a prepared permanent's prepare spell (`prepared_id`: that permanent).
struct cast_form {
    std::optional<card_ref> whole_card{};   // the card, when only one of its faces or halves is cast
    int prepared_id = 0;
    bool back_face = false;   // whole_card is a modal double-faced card cast as its back face
    int cost_increase = 0;    // a permission's "costs {N} more to cast"
    // Cast while an ability resolves ("You may cast that card"): no timing restriction, and the
    // spell goes on the stack under the resolving ability, which then carries on (rule 608.2g).
    bool during_resolution = false;
    // Retrace (rule 702.81a): discarding a land card is an additional cost.
    bool retrace = false;
    int escape_exiles = 0;    // escape: this many other graveyard cards are exiled as a cost
    int escape_types = 0;     // MTGO cube: escape: any number of them, with this many card types among them
    int life = 0;             // lane Y (Bolas's Citadel): life paid rather than the mana cost
    // Lane Y: splice: the card itself (the spell has other cards' effects added) and the splice costs.
    std::optional<card_ref> spliced{};
    mana_cost splice_cost{};
    bool any_mana = false;    // lane Y (Black Widow): mana of any type can be spent on it
    bool plotted = false;     // plot: only as a sorcery, whatever would let the player cast it as an instant
    bool only_graveyard_exiled = false;   // exile_on_leave_stack replaces only going to the graveyard
    int most_mana_value = -1;             // cascade: "a spell with lesser mana value" (-1: any)
    std::optional<target_filter> sacrifice{};   // MTGO cube: flashback's "Sacrifice a Mountain" (Lava Dart)
    bool on_copy = false;     // mana is made during the cast (cost_choice::mana): cast_spell works on a copy of the game
};

// The spell the player casts `whole` as: the card itself, its adventure (rule 715.3), its modal back
// face (rule 712.11) or one half of a split card (rule 709.3), noting the whole card in `form` for the
// last three. Nothing if the card has no such face. Wherever a card may be cast from, all of them may be.
std::optional<card_ref> chosen_face(const card_ref& whole, const cost_choice& choice, cast_form& form) {
    if (choice.adventure || choice.back_face) {
        if ((choice.adventure && choice.back_face) || !whole->face_card ||
            (choice.adventure ? whole->face != face_kind::adventure : !castable_back(whole->face)))
            return std::nullopt;
        form.whole_card = whole;
        form.back_face = choice.back_face;
        return card_ref{whole->face_card};
    }
    if (whole->face != face_kind::split) return whole;
    card left = whole;   // lane Y: the left half alone (rule 709.3b)
    left.front_mana_value = -1;
    left.color_indicator = 0;
    form.whole_card = whole;
    form.back_face = true;
    return card_ref{std::move(left)};
}

std::optional<card> spliced_definition(const Battle& b, int player, int spell_id, const card& definition,
                                       const std::vector<int>& ids, mana_cost& cost) {
    if (player < 0 || player > 1 || !definition.has_subtype("Arcane")) return std::nullopt;
    card merged = definition;
    const auto& hand = b.players[player].hand;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const auto found = std::find_if(hand.begin(), hand.end(),
                                        [&](const card_instance& each) { return each.id == ids[i]; });
        if (found == hand.end() || ids[i] == spell_id || std::find(ids.begin(), ids.begin() + i, ids[i]) != ids.begin() + i)
            return std::nullopt;
        const card& added = found->source;
        const auto option = std::find_if(added.cost_options.begin(), added.cost_options.end(),
            [](const cost_option& each) { return each.kind == cost_option_kind::splice; });
        if (option == added.cost_options.end()) return std::nullopt;
        cost += option->mana;
        // Its instructions follow the spell's own; its delayed triggers keep a number of their own.
        const int shift = 1000 * static_cast<int>(i + 1);
        for (effect each : added.effects) {
            if (each.event == effect_event::delayed) each.ability_index += shift;
            else if (each.event != effect_event::cast) continue;
            else if (each.then_delayed) each.delayed_index = shift + each.ability_index;
            merged.effects.push_back(std::move(each));
        }
    }
    return merged;
}

// `alternatives`: whether an alternative or evoke cost may replace `cost` (only when casting a
// card from hand for its own mana cost; rule 118.9a allows one alternative cost per spell).
static bool cast_spell(Battle& b, int player_index, zone_location from, const card_instance& object,
                       const mana_cost& cost, bool exile_on_leave_stack, const std::vector<target>& targets,
                       const std::optional<mana_pool>& allocation = std::nullopt,
                       const cost_choice& choice = {}, bool alternatives = false, cast_form form = {}){
    if (choice.counter_kind != 0) return false;   // only a "remove a counter" cost has one
    if (!choice.mana.empty() && !form.on_copy && !b.pause_to_pay) {   // whether it can be paid is known only once the mana is made
        form.on_copy = true;
        Battle trial = b;
        const card_instance spell = object;
        if (!cast_spell(trial, player_index, from, spell, cost, exile_on_leave_stack, targets, allocation, choice, alternatives, form))
            return false;
        b = std::move(trial);
        return true;
    }
    Player& p = b.players[player_index];
    const card& definition = object.source;
    // Lane Y: splice: cast it as the card with the revealed cards' effects added (rule 702.47).
    if (!choice.splice_ids.empty() && !form.spliced) {
        if (form.whole_card || form.prepared_id > 0) return false;
        const auto merged = spliced_definition(b, player_index, object.id, definition, choice.splice_ids, form.splice_cost);
        if (!merged) return false;
        form.spliced = object.source;
        const card_instance spell{card_ref{*merged}, object.id, object.identity};
        if (!cast_spell(b, player_index, from, spell, cost, exile_on_leave_stack, targets, allocation, choice, alternatives,
                        form))
            return false;
        for (int id : choice.splice_ids) p.hand_seen_by_opponent.push_back(id);   // revealed
        return true;
    }
    // Lane Y: overload: cast it as its overloaded form (rule 702.96b).
    if (const cost_option* overload = choice.option != 0 ? definition.cost_option_at(choice.option) : nullptr;
        overload && overload->kind == cost_option_kind::overload && !definition.overloaded) {
        if (form.whole_card || form.prepared_id > 0 || form.spliced) return false;
        form.spliced = object.source;
        const card_instance spell{card_ref{overloaded_definition(definition)}, object.id, object.identity};
        return cast_spell(b, player_index, from, spell, cost, exile_on_leave_stack, targets, allocation, choice,
                          alternatives, form);
    }
    // Lane Y: bestow: cast it as an Aura (rule 702.103b).
    if (const cost_option* bestow = choice.option != 0 ? definition.cost_option_at(choice.option) : nullptr;
        bestow && bestow->kind == cost_option_kind::bestow && !definition.bestowed) {
        if (form.whole_card || form.prepared_id > 0 || form.spliced) return false;
        form.spliced = object.source;
        const card_instance spell{card_ref{bestowed_definition(definition)}, object.id, object.identity};
        return cast_spell(b, player_index, from, spell, cost, exile_on_leave_stack, targets, allocation, choice,
                          alternatives, form);
    }
    // The callers turn these choices into a face of the card (chosen_face).
    if ((choice.adventure || choice.back_face) && !form.whole_card) return false;

    const cost_option* option = nullptr;
    if (choice.option != 0) {
        option = definition.cost_option_at(choice.option);
        if (!alternatives || !option ||
            (option->kind != cost_option_kind::alternative && option->kind != cost_option_kind::evoke &&
             option->kind != cost_option_kind::dash && option->kind != cost_option_kind::warp &&
             option->kind != cost_option_kind::overload && option->kind != cost_option_kind::bestow &&
             option->kind != cost_option_kind::impending) ||
            (option->kind == cost_option_kind::warp && from.area != zone::hand) ||   // lane U: from the hand only
            !cost_option_allowed(b, player_index, *option))
            return false;
    }
    const cost_option* kicker = nullptr;
    if (choice.kicked) {
        const auto found = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
                                        [](const cost_option& each) { return each.kind == cost_option_kind::kicker; });
        if (found == definition.cost_options.end()) return false;
        kicker = &*found;
        // Lane R: kicker {X} (Thieving Skydiver): "X can't be 0".
        if (kicker->mana.x_count > 0 && choice.x < 1) return false;
    }
    const cost_option* buyback = nullptr;
    if (choice.buyback) {
        const auto found = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
                                        [](const cost_option& each) { return each.kind == cost_option_kind::buyback; });
        if (found == definition.cost_options.end()) return false;
        buyback = &*found;
    }
    auto extra = chosen_extra_costs(definition, option, kicker, choice);
    if (!extra) return false;
    if (form.sacrifice) extra->sacrifices.push_back({*form.sacrifice, false});
    if (!cost_moves_fit(b, player_index, object.id, option, choice)) return false;
    const auto modes = chosen_modes(b, player_index, definition, choice);
    // Lane Q: "If this spell was kicked, ... instead": the kicker decides the mode.
    if (modes && definition.modes && definition.modes->kicker_picks &&
        *modes != std::vector<int>{choice.kicked ? 2 : 1})
        return false;
    if (!modes || !discards_fit(b, player_index, object.id, definition, static_cast<int>(modes->size()),
                                extra->discard + (form.retrace ? 1 : 0), choice))
        return false;
    // Retrace: one of the discarded cards is a land card.
    if (form.retrace && std::none_of(choice.discard_ids.begin(), choice.discard_ids.end(), [&](int id) {
            return std::any_of(p.hand.begin(), p.hand.end(), [id](const card_instance& each) {
                return each.id == id && each.source->has_type(card_type::land);
            });
        }))
        return false;
    if (!graveyard_exiles_fit(b, player_index, object.id, definition, extra->exile + form.escape_exiles,
                              form.escape_exiles > 0, form.escape_types, option ? option->collect_evidence : 0, choice))
        return false;
    mana_cost base = option ? option->mana : cost;
    if (kicker) base += kicker->mana;
    if (buyback) base += buyback->mana;
    base.generic_cost += form.cost_increase;
    base += form.splice_cost;   // lane Y
    // Replicate: its cost once for each copy (rule 702.56a). Lane U: multikicker and squad too.
    if (choice.replicate != 0) {
        const auto replicate = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
            [](const cost_option& each) { return is_counted_cost(each.kind); });
        if (replicate == definition.cost_options.end() || choice.replicate < 0 || choice.replicate > 1000) return false;
        for (int i = 0; i < choice.replicate; ++i) base += replicate->mana;
    }

    // check everything before changing anything
    // Lane Q: "Your opponents can't cast spells during your turn" stops every way of casting.
    if (definition.has_type(card_type::land) || cant_cast_spells(b, player_index) ||
        (form.during_resolution ? casts_only_at_sorcery_speed(b, player_index)
                                : !can_cast_now(b, player_index, definition)) ||
        (form.plotted && !engine_detail::sorcery_timing(b, player_index)))   // rule 702.170d
        return false;
    // "If you cast it any time a sorcery couldn't have been cast" (flash_sacrifice), decided now.
    const bool without_sorcery_timing =
        definition.has_keyword(keyword::flash_sacrifice) && !engine_detail::sorcery_timing(b, player_index);
    // Lane U: multikicker and squad: how many times it was paid is the spell's X.
    const bool counted_x = std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
        [](const cost_option& each) { return each.kind == cost_option_kind::multikicker || each.kind == cost_option_kind::squad; });
    if (counted_x && choice.x != 0) return false;
    // MTGO cube: "any number of targets": as many as were chosen.
    const bool any_targets = std::any_of(definition.effects.begin(), definition.effects.end(), [](const effect& each) {
        return each.any_targets && each.event == effect_event::cast;
    });
    const int x = any_targets ? static_cast<int>(targets.size()) : counted_x ? choice.replicate : base.x_count > 0 || definition.x_life_cost ? choice.x : 0;
    if (form.most_mana_value >= 0 && card_filter_subject(definition, player_index, x).mana_value > form.most_mana_value)
        return false;
    std::optional<casting_card> on_stack(std::in_place, object.id);
    auto captured = capture_targets(b, targets_needed(definition, effect_event::cast, 1, 0, *modes,
                                                      counted_target_slots(definition, effect_event::cast, 1, x,
                                                                           choice.division.size())),
                                    targets, player_index);
    if (!captured && b.any_targets) captured.emplace();
    if(!captured) return false;

    if (!b.any_targets && !division_fits(definition, effect_event::cast, 1, *modes, x, choice.division, *captured)) return false;
    // The source will be on the stack by the time its targets are chosen.
    if (std::any_of(captured->begin(), captured->end(), [&](const stack_target& target) {
            return target.graveyard_id == object.id || target.exile_id == object.id;
        })) return false;
    // Increases from static abilities (rule 601.2f), fixed as the spell is cast. X is part of the cost they change.
    const bool x_in_cost = base.x_count > 0;
    if (x_in_cost) {
        if (choice.x < 0 || choice.x > (1 << 20) / base.x_count) return false;
        base = base.with_x(choice.x);
    }
    mana_cost total = adjusted_spell_cost(b, player_index, definition, base, from.area == zone::hand && form.prepared_id == 0);
    if (option && option->emerge)   // MTGO cube: generic mana only (rule 702.119a)
        for (int id : choice.sacrifice_ids)
            if (const permanent* emerged_from = find_permanent(b, id))
                total.generic_cost = std::max(0, total.generic_cost - emerged_from->source->mana_value());
    if (from.area == zone::graveyard)   // lane Y (Green Goblin): generic mana only
        total.generic_cost = std::max(0, total.generic_cost - graveyard_spell_reduction(b, player_index));
    // Delve (rule 702.66a): each card exiled pays for one generic mana of the total cost.
    const int delved = static_cast<int>(choice.delve_ids.size());
    if (delved > total.generic_cost) return false;
    total.generic_cost -= delved;
    // Lane U: improvise (rule 702.126a): each untapped artifact the caster taps pays for {1}.
    if (!choice.tap_ids.empty()) {
        if (!definition.has_keyword(keyword::improvise) ||
            static_cast<int>(choice.tap_ids.size()) > total.generic_cost)
            return false;
        for (std::size_t i = 0; i < choice.tap_ids.size(); ++i) {
            const permanent* artifact = find_permanent(b, choice.tap_ids[i]);
            if (!artifact || artifact->controller != player_index || artifact->tapped ||
                !current_has_type(b, *artifact, card_type::artifact) ||
                std::find(choice.tap_ids.begin(), choice.tap_ids.begin() + i, choice.tap_ids[i]) !=
                    choice.tap_ids.begin() + i)
                return false;
        }
        total.generic_cost -= static_cast<int>(choice.tap_ids.size());
    }
    cost_choice paying = choice;
    if (x_in_cost) paying.x = 0;
    if (form.any_mana) engine_detail::loosen_mana(total, paying, true);   // lane Y
    const int option_life = (option ? option->life : 0) + extra->life + form.life;
    std::optional<spell_payment> payment;
    std::optional<std::vector<int>> sacrifices;
    const auto can_pay = [&] {
        payment = plan_spell_payment(p, definition, total, paying, allocation);
        if (!payment || option_life > p.life - payment->life) return false;   // rule 119.4
        // Sacrifices are paid with the other costs, after the spell is on the stack (rule 601.2h).
        sacrifices = engine_detail::check_sacrifices(b, player_index, 0, extra->sacrifices, choice.sacrifice_ids);
        return sacrifices.has_value();
    };
    if (choice.mana.empty() && !b.pause_to_pay && !can_pay()) return false;
    on_stack.reset();
    if (form.prepared_id > 0) {
        if (b.step == turn_step::game_over || b.zone_moves) return false;
        // A copy: nothing moves (rule 707.10). Casting it makes the permanent unprepared.
        b.priority.stack.push_back({stack_entry_kind::spell, player_index, object.source, effect_event::cast,
                                    std::move(*captured), 1, b.next_object_id++});
        b.priority.stack.back().copy = true;
        find_permanent(b, form.prepared_id)->prepared = false;
    } else if (!engine_detail::move_spell_to_stack(b, from, player_index, std::move(*captured), exile_on_leave_stack)) {
        return false;
    }
    // The resolving ability stays on top until it has finished.
    const bool beneath = form.during_resolution && b.priority.stack.size() >= 2;
    if (beneath) std::iter_swap(b.priority.stack.end() - 1, b.priority.stack.end() - 2);
    auto& entry = beneath ? b.priority.stack[b.priority.stack.size() - 2] : b.priority.stack.back();
    if (form.whole_card) {
        entry.adventure = !form.back_face;
        entry.back_face = form.back_face;
        entry.whole_card = *form.whole_card;
        entry.source = object.source;   // on the stack it has only that face's characteristics
    }
    if (form.spliced) {   // lane Y
        entry.spliced = true;
        entry.whole_card = *form.spliced;
        entry.source = object.source;
    }
    entry.exile_only_from_graveyard = form.only_graveyard_exiled;
    entry.x = x;
    entry.division = choice.division;
    entry.replicate = counted_x ? 0 : choice.replicate;   // lane U: a multikicker count is X instead
    entry.storm_count = b.players[0].spells_cast_this_turn + b.players[1].spells_cast_this_turn;
    if (!choice.mana.empty() || b.pause_to_pay) {
        // Mana made now, with the spell on the stack (rule 601.2g). It may have used up what another cost needs.
        engine_detail::raise_targeting_events(b, entry);
        if (!engine_detail::make_mana_while_paying(b, player_index, choice.mana) ||
            !cost_moves_fit(b, player_index, object.id, option, choice) ||
            !discards_fit(b, player_index, object.id, definition, static_cast<int>(modes->size()),
                          extra->discard + (form.retrace ? 1 : 0), choice) ||
            !graveyard_exiles_fit(b, player_index, object.id, definition, extra->exile + form.escape_exiles,
                                  form.escape_exiles > 0, form.escape_types, option ? option->collect_evidence : 0, choice) ||
            std::any_of(choice.tap_ids.begin(), choice.tap_ids.end(), [&](int id) {
                const permanent* artifact = find_permanent(b, id);
                return !artifact || artifact->tapped;
            }))
            return false;
        if (b.pause_to_pay) {
            b.pause_to_pay = false;
            b.paying_player = player_index;
            throw payment_due{b, total, paying, object.source, option_life};
        }
        if (!can_pay()) return false;
    }
    entry.uncounterable = payment->uncounterable || definition.has_keyword(keyword::cant_be_countered);
    entry.gains_haste = payment->gains_haste;   // lane Y
    entry.escaped = form.escape_exiles > 0 || form.escape_types > 0;
    entry.cast_from_exile = from.area == zone::exile;   // MTGO cube
    if (option && option->kind == cost_option_kind::impending) entry.time_counters = option->time_counters;
    entry.colors_spent = payment->colors;
    const auto mana_in_pool = [](const mana_pool& pool, const auto& restricted) {   // MTGO cube
        int total = pool.total();
        for (const auto& each : restricted) total += each.mana.total();
        return total;
    };
    entry.mana_spent = mana_in_pool(p.mana, p.restricted_mana) - mana_in_pool(payment->mana, payment->restricted);
    for (int id : choice.delve_ids)
        if (const auto location = engine_detail::locate_card(b, id)) {
            const card& delved = engine_detail::definition_at(b, *location);
            entry.delved_spells += delved.has_type(card_type::instant) || delved.has_type(card_type::sorcery);
        }
    entry.kicked = kicker != nullptr || (counted_x && choice.replicate > 0 &&
                                          std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
                                                      [](const cost_option& each) { return each.kind == cost_option_kind::multikicker; }));
    entry.evoked = option && option->kind == cost_option_kind::evoke;
    entry.dashed = option && option->kind == cost_option_kind::dash;
    entry.warped = option && option->kind == cost_option_kind::warp;   // lane U
    entry.alternative = option && option->kind == cost_option_kind::alternative;
    entry.bought_back = buyback != nullptr;
    entry.without_sorcery_timing = without_sorcery_timing;
    entry.modes = *modes;
    p.mana = payment->mana;
    spend_combat_mana(p);
    p.restricted_mana = payment->restricted;
    for (int id : choice.tap_ids) engine_detail::tap_permanent(b, id);   // lane U: improvise
    if (payment->life + option_life > 0) lose_life(p, payment->life + option_life);
    // Abilities that trigger on becoming a target did so as the targets were chosen, before costs (rule 601.2c).
    if (choice.mana.empty()) engine_detail::raise_targeting_events(b, entry);
    // The costs that move objects are paid together (rule 601.2h).
    std::vector<zone_move> moves;
    for (int id : *sacrifices) moves.push_back({id, engine_detail::sacrifice_destination()});
    for (int id : choice.pitch_ids) moves.push_back({id, {zone::exile}});
    for (int id : choice.return_ids) moves.push_back({id, {zone::hand}});
    for (int id : choice.discard_ids) moves.push_back({id, {zone::graveyard}, true});   // discarded
    std::vector<int> first;   // cards the costs above put into the graveyard, exiled after that
    for (int id : choice.exile_ids) {
        if (std::any_of(moves.begin(), moves.end(), [id](const zone_move& each) { return each.object_id == id; }))
            first.push_back(engine_detail::identity_at(b, *engine_detail::locate_card(b, id)).id);
        else
            moves.push_back({id, {zone::exile}});
    }
    for (int id : choice.delve_ids) moves.push_back({id, {zone::exile}});
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    if (!first.empty()) {
        moves.clear();
        for (const auto& each : p.graveyard)
            if (std::count(first.begin(), first.end(), each.identity.id)) moves.push_back({each.id, {zone::exile}});
        engine_detail::move_cards_simultaneously(b, moves);
    }
    // The spell becomes cast once its costs are paid (rule 601.2i).
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::spell_cast, player_index, entry.id});
    if (!form.during_resolution) engine_detail::grant_priority(b, player_index);
    return true; 
}

static void draw_opening_hand(Battle& b, int player, int count){
    for (int i = 0; i < count; ++i)
        if (!engine_detail::draw_card(b, player)) return;
}

bool play_card(Battle& b, int player_index, int hand_index, const std::vector<target>& targets,
               const cost_choice& choice, const std::optional<mana_pool>& allocation){

    if(player_index < 0 || priority_player(b) != player_index) return false;
    Player& p = b.players[player_index];
    if(hand_index < 0 || static_cast<std::size_t>(hand_index) >= p.hand.size()) return false; 

    if (const auto land = land_face(p.hand[hand_index].source, choice))
        return targets.empty() && !allocation && choice.x == 0 && choice.mana.empty() && choice.hybrid.empty() &&
               choice.phyrexian_life.empty() && choice.option == 0 && !choice.kicked && choice.pitch_ids.empty() &&
               choice.return_ids.empty() && choice.modes.empty() && choice.discard_ids.empty() &&
               choice.additional_choice == 0 && choice.delve_ids.empty() && !choice.buyback && choice.tap_ids.empty() &&
               choice.division.empty() && choice.replicate == 0 && choice.splice_ids.empty() && play_land(b, player_index, hand_index, *land);
    // A copy: the hand card is gone once the spell is on the stack.
    cast_form form;
    const auto face = chosen_face(p.hand[hand_index].source, choice, form);
    if (!face) return false;
    const card_instance spell{*face, p.hand[hand_index].id, p.hand[hand_index].identity};
    return cast_spell(b, player_index, {zone::hand, player_index, static_cast<std::size_t>(hand_index)},
                      spell, spell.source->cost, false, targets, allocation, choice, true, form);
}

// Lane Y (Bolas's Citadel): the top card of the player's library: a land play, or a spell (or its
// adventure or back face) for life equal to its mana value rather than its mana cost.
static bool play_library_top(Battle& b, int player_index, zone_location from, const std::vector<target>& targets,
                             const std::optional<mana_pool>& allocation, const cost_choice& choice) {
    const auto& library = b.players[player_index].library;
    if (from.player != player_index || from.index + 1 != library.size() || !may_look_at_library_top(b, player_index))
        return false;
    const bool for_life = may_play_from_library_top(b, player_index);   // Bolas's Citadel
    // Copies: the card is gone once the spell is on the stack.
    const card_ref whole = library.back().source;
    const int id = library.back().id;
    const auto identity = library.back().identity;
    if (const auto land = land_face(whole, choice))
        return for_life && plain_land_play(targets, allocation, choice) && play_land_object(b, player_index, id, *land);
    cast_form form;
    const auto spell = chosen_face(whole, choice, form);
    if (!spell) return false;
    // MTGO cube (Mystic Forge): for its costs. With both permissions, graveyard_play says to pay the costs.
    if (may_cast_from_library_top(b, player_index, *spell) && (!for_life || choice.graveyard_play))
        return cast_spell(b, player_index, from, card_instance{*spell, id, identity}, (*spell)->cost, false, targets,
                          allocation, choice, true, form);
    if (!for_life) return false;
    form.life = (*spell)->cost.mana_value();   // X is 0 (rule 107.3b)
    return cast_spell(b, player_index, from, card_instance{*spell, id, identity}, mana_cost{}, false, targets, allocation,
                      choice, false, form);
}

// Lane Y (Serra Paragon): what the card played with `grant`'s permission gains (its granted trigger, the static
// ability's amount). Nothing for a grant without one (Lurrus).
static void add_gained_ability(Battle& b, int player, int grant, int card_id) {
    const permanent* source = find_permanent(b, grant);
    if (!source) return;
    for (const auto& ability : source->source->statics)
        if (ability.effect == static_effect::grant_graveyard_cast && ability.amount > 0)
            b.gains_as_permanent.push_back({card_id, {source->source, player, ability.amount, grant}});
}

bool cast_from_graveyard(Battle& b, int player_index, int object_id, const std::vector<target>& targets,
                         const std::optional<mana_pool>& allocation, const cost_choice& choice){
    if (player_index < 0 || player_index > 1 || priority_player(b) != player_index) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (location && location->area == zone::library)   // lane Y (Bolas's Citadel)
        return play_library_top(b, player_index, *location, targets, allocation, choice);
    if (!location || location->area != zone::graveyard || location->player != player_index) return false;
    const auto& object = b.players[player_index].graveyard[location->index];
    if (const auto played = land_face(object.source, choice)) {   // "You may play lands from your graveyard"
        const card_ref land = *played;
        if (const int grant = graveyard_cast_source(b, player_index, land, 0, choice.graveyard_source);   // lane Y (Serra Paragon)
            grant != 0 && object.identity.owner == player_index &&
            (choice.graveyard_source != 0 ||
             (!may_play_lands_from_graveyard(b, player_index) && !may_play_from_graveyard(b, player_index)))) {
            if (!plain_land_play(targets, allocation, choice)) return false;
            const int card_id = object.identity.id;
            const auto before = b.gains_as_permanent;
            add_gained_ability(b, player_index, grant, card_id);
            if (!play_land_object(b, player_index, object_id, land)) {
                b.gains_as_permanent = before;
                return false;
            }
            if (permanent* source = find_permanent(b, grant)) source->graveyard_cast_turn = b.turn_number;
            return true;
        }
        return object.identity.owner == player_index && choice.graveyard_source == 0 &&
               (may_play_lands_from_graveyard(b, player_index) || may_play_from_graveyard(b, player_index)) &&
               plain_land_play(targets, allocation, choice) && play_land_object(b, player_index, object_id, land);
    }
    if (object.identity.owner != player_index) return false;
    // (Copies: the graveyard card is gone once the spell is on the stack.)
    cast_form plain;
    const card_ref whole = object.source;
    const auto face = chosen_face(whole, choice, plain);
    if (!face) return false;
    const card_instance spell{*face, object.id, object.identity};
    const auto& permission = spell.source->cast_from_graveyard;
    // "You may cast spells from your graveyard": the card as printed, for its own cost or an
    // alternative to it. The card's own flashback or escape comes first unless the player says so.
    if (choice.graveyard_source != 0) {
        // the permission of that permanent, below
    } else if (!permission || choice.graveyard_play) {
        if (may_play_from_graveyard(b, player_index) &&
            cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice,
                       true, plain))
            return true;
    } else {
        cast_form form = plain;
        form.escape_exiles = permission->escape_exiles;
        form.escape_types = permission->escape_types;
        form.sacrifice = permission->sacrifice_filter;
        if (permission->by_bestow) {   // MTGO cube (Detective's Phoenix)
            const cost_option* option = choice.option != 0 ? spell.source->cost_option_at(choice.option) : nullptr;
            if (option && option->kind == cost_option_kind::bestow &&
                cast_spell(b, player_index, *location, spell, permission->cost, false, targets, allocation, choice, true, form))
                return true;
        } else if (cast_spell(b, player_index, *location, spell, permission->cost, permission->exile_on_leave_stack,
                       targets, allocation, choice, false, form))
            return true;
    }
    // Lane Y: mayhem: its mana cost and its own additional costs. Before a permission that can be used only once a
    // turn, which the player names (graveyard_source) to use it instead.
    if (choice.graveyard_source == 0 && has_mayhem(b, player_index, spell) &&
        cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice, false, plain))
        return true;
    // Lane U (Lurrus): "Once during each of your turns, you may cast a permanent spell with mana value
    // 2 or less from your graveyard": its mana cost and its own additional costs (Abhorrent Oculus's exiles).
    // Discards or exiles that are more than those belong to a way below.
    if (const int grant = graveyard_cast_source(b, player_index, spell.source, choice.x, choice.graveyard_source);
        grant != 0) {
        // An alternative cost may be paid (rule 118.9): the permission sets no cost of its own.
        if (cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice,
                       true, plain)) {
            if (permanent* source = find_permanent(b, grant)) source->graveyard_cast_turn = b.turn_number;
            add_gained_ability(b, player_index, grant, spell.identity.id);   // lane Y
            return true;
        }
    }
    if (choice.graveyard_source != 0) return false;
    // Retrace from an emblem or a static ability (rule 702.81a): its mana cost, and a land card
    // discarded as well. The discard tells it apart from a granted escape's exiles.
    if (!choice.discard_ids.empty() && has_granted_retrace(b, player_index, whole)) {
        cast_form form = plain;
        form.retrace = true;   // an additional cost, so an alternative one may be paid too
        return cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice,
                          true, form);
    }
    // Lane Q: escape granted by a static ability (Underworld Breach): its mana cost, and exiling
    // other cards from the graveyard (rule 702.138a).
    if (const int exiles = granted_escape_exiles(b, player_index, whole); exiles > 0) {
        cast_form form = plain;
        form.escape_exiles = exiles;
        return cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice,
                          false, form);
    }
    return false;
}

bool may_play_from_graveyard(const Battle& b, int player) {
    return player >= 0 && player <= 1 && b.players[player].graveyard_play_turn == b.turn_number;
}

// Lane U: plot (rule 702.170a), a special action: any time the player could cast a sorcery, they
// pay the plot cost and exile the card from their hand. On a later turn they may cast it from
// exile without paying its mana cost (as a sorcery: plot cards are never instants or flash).
bool plot_card(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation) {
    if (player < 0 || player > 1 || priority_player(b) != player) return false;
    auto& state = b.players[player];
    const auto in_hand = std::find_if(state.hand.begin(), state.hand.end(),
                                      [object_id](const card_instance& each) { return each.id == object_id; });
    if (in_hand == state.hand.end()) return false;
    const card& definition = in_hand->source;
    const auto plot = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
                                   [](const cost_option& option) {
                                       return option.kind == cost_option_kind::plot || option.kind == cost_option_kind::foretell;
                                   });
    if (plot == definition.cost_options.end()) return false;
    // MTGO cube, foretell (rule 702.143a): any time the player has priority during their turn, for {2}; the card is exiled
    // face down and may be cast on a later turn for its foretell cost.
    const bool foretell = plot->kind == cost_option_kind::foretell;
    if (foretell ? b.active_player != player : !engine_detail::sorcery_timing(b, player)) return false;
    mana_cost price = plot->mana, later_cost;
    if (foretell) {
        later_cost = plot->mana;
        price = mana_cost{};
        price.generic_cost = 2;
    }
    const auto payment = engine_detail::plan_cost_payment(state, state.life, price, cost_choice{}, allocation);
    if (!payment) return false;
    state.mana = payment->mana;
    spend_combat_mana(state);
    state.restricted_mana = payment->restricted;
    if (payment->life > 0) lose_life(state, payment->life);
    zone_destination to{zone::exile};
    to.face_down = foretell;
    const auto exiled = engine_detail::move_card(b, object_id, to);
    if (!exiled) {   // the cost is paid; a replacement may have put it elsewhere
        engine_detail::grant_priority(b, player);
        return true;
    }
    play_permission_terms later;
    later.later_turn = true;
    later.plotted = !foretell;
    grant_temporary_cast_permission(b, player, *exiled, later_cost, false, true, later);
    engine_detail::grant_priority(b, player);   // a special action: they keep priority (rule 116.3c)
    return true;
}

std::string companion_problem(const card& companion, const std::vector<card>& deck) {
    using condition = card::companion_condition;
    const auto permanent_card = [](const card& each) { return std::any_of(each.types.begin(), each.types.end(), is_battlefield_type); };
    // Mana abilities, loyalty abilities and the ones keywords stand for (equip, cycling, a basic land type's) all count;
    // an ability it would only gain ("This Saga gains ...") doesn't.
    const auto has_activated_ability = [](const card& each) {
        static const std::array<const char*, 5> basic_types{"Plains", "Island", "Swamp", "Mountain", "Forest"};
        const auto printed = [](const auto& ability) { return ability.gained == 0; };
        return each.produces.mana_value() > 0 || std::any_of(each.activated_abilities.begin(), each.activated_abilities.end(), printed) ||
               std::any_of(each.mana_abilities.begin(), each.mana_abilities.end(), printed) ||
               std::any_of(basic_types.begin(), basic_types.end(), [&](const char* type) { return each.has_subtype(type); });
    };
    const auto refused = [&](const card& each, const char* why) { return companion.card_name + " can't be the companion: " + each.card_name + why; };
    std::set<std::string> names;
    switch (companion.companion) {
        case condition::none: return companion.card_name + " has no companion ability";
        case condition::permanents_mv_at_most:
            for (const card& each : deck)
                if (permanent_card(each) && each.mana_value() > companion.companion_amount)
                    return refused(each, (" has mana value " + std::to_string(each.mana_value())).c_str());
            break;
        case condition::nonland_names_differ:
            for (const card& each : deck)
                if (!each.has_type(card_type::land) && !names.insert(each.card_name).second) return refused(each, " is in the deck more than once");
            break;
        case condition::permanents_have_activated_abilities:
            for (const card& each : deck)
                if (permanent_card(each) && !has_activated_ability(each)) return refused(each, " has no activated ability");
            break;
    }
    return {};
}

bool companion_to_hand(Battle& b, int player, const std::optional<mana_pool>& allocation) {
    if (player < 0 || player > 1 || priority_player(b) != player || !engine_detail::sorcery_timing(b, player)) return false;
    Player& state = b.players[player];
    if (!state.companion) return false;
    mana_cost cost;
    cost.generic_cost = 3;
    const auto payment = engine_detail::plan_cost_payment(state, state.life, cost, cost_choice{}, allocation);
    if (!payment) return false;
    state.mana = payment->mana;
    spend_combat_mana(state);
    state.restricted_mana = payment->restricted;
    card_instance object = std::move(*state.companion);
    state.companion.reset();
    object.id = b.next_object_id++;
    state.hand_seen_by_opponent.push_back(object.id);   // it was revealed
    state.hand.push_back(std::move(object));
    engine_detail::grant_priority(b, player);   // a special action: they keep priority (rule 116.3c)
    return true;
}

bool turn_face_up(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation,
                  const cost_choice& choice) {
    if (player < 0 || player > 1 || priority_player(b) != player) return false;
    permanent* object = find_permanent(b, object_id);
    if (!object || object->controller != player || !object->manifested) return false;
    const card& real = object->whole_card;
    if (!real.has_type(card_type::creature) || real.creature_elsewhere || real.has_type(card_type::land) || choice.x != 0 || !choice.mana.empty()) return false;
    Player& state = b.players[player];
    const auto payment = engine_detail::plan_cost_payment(state, state.life, real.cost, choice, allocation);
    if (!payment) return false;
    state.mana = payment->mana;
    spend_combat_mana(state);
    state.restricted_mana = payment->restricted;
    if (payment->life > 0) lose_life(state, payment->life);
    // Not a new object: its counters, damage and Auras stay, and nothing enters.
    if (object->copied) object->uncopied = object->whole_card;
    else object->source = object->whole_card;
    object->whole_card = card_ref{};
    object->manifested = false;
    object->timestamp = b.next_timestamp++;   // rule 613.7f
    engine_detail::grant_priority(b, player);
    return true;
}

static cast_form permitted_form(const temporary_cast_permission& option) {
    cast_form form;
    form.cost_increase = option.terms.cost_increase;
    form.any_mana = option.terms.any_mana;   // lane Y
    form.plotted = option.terms.plotted;
    form.only_graveyard_exiled = option.terms.only_graveyard_exiled;
    form.most_mana_value = option.terms.most_mana_value;
    return form;
}

bool cast_during_resolution(Battle& b, int player, int object_id, const std::vector<target>& targets,
                            const std::optional<mana_pool>& allocation, int permission_id,
                            const cost_choice& choice) {
    const auto* request = engine_detail::pending_resolution_choice<optional_choice_request>(b);
    if (!request || request->player != player || request->cast_object_id == 0 ||
        request->cast_object_id != object_id || permission_id < 0)
        return false;
    const auto location = engine_detail::locate_card(b, object_id);
    const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
    if (!object) return false;
    const bool other_face = choice.adventure || choice.back_face;
    const card_instance card = *object;
    for (const auto& option : temporary_cast_options(b, player, object_id)) {
        if (permission_id != 0 && permission_id != option.id) continue;
        if (const auto land = land_face(card.source, choice)) {   // "you may play that card" (rule 305.2)
            if (!option.terms.lands || b.active_player != player || !plain_land_play(targets, allocation, choice) ||
                (other_face && option.terms.front_only) || !play_land_object(b, player, object_id, *land, true))
                continue;
            b.priority.resolving->optional_answer = true;
            engine_detail::finish_resolution_choice(b);
            return true;
        }
        cast_form form = permitted_form(option);
        const auto face = chosen_face(card.source, choice, form);
        if (!face || (other_face && option.terms.front_only)) continue;
        const card_instance spell{*face, card.id, card.identity};
        if (!option.terms.types.empty() &&   // MTGO cube: "you may cast an artifact, instant, or sorcery spell"
            std::none_of(option.terms.types.begin(), option.terms.types.end(), [&](card_type type) { return spell.source->has_type(type); }))
            continue;
        const mana_cost& cost = option.alternate_cost ? *option.alternate_cost : spell.source->cost;
        form.during_resolution = true;
        if (!cast_spell(b, player, *location, spell, cost, option.exile_on_leave_stack, targets, allocation, choice,
                        option.terms.alternatives && !option.alternate_cost, form))
            continue;
        b.priority.resolving->optional_answer = true;   // it was cast
        engine_detail::finish_resolution_choice(b);
        return true;
    }
    return false;
}

bool cast_with_permission(Battle& b, int player, int object_id, const std::vector<target>& targets,
                          const std::optional<mana_pool>& allocation, int permission_id,
                          const cost_choice& choice) {
    if (player < 0 || player > 1 || priority_player(b) != player || permission_id < 0) return false;
    const auto options = temporary_cast_options(b, player, object_id);
    if (options.empty()) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
    if (!object) return false;
    const bool other_face = choice.adventure || choice.back_face;
    const auto land = land_face(object->source, choice);
    const bool plain = targets.empty() && !allocation && choice.x == 0 && choice.hybrid.empty() &&
                       choice.phyrexian_life.empty() && choice.sacrifice_ids.empty() && choice.discard_ids.empty() &&
                       choice.exile_ids.empty() && choice.option == 0 && !choice.kicked && choice.pitch_ids.empty() &&
                       choice.return_ids.empty() && choice.modes.empty() && choice.tap_ids.empty() &&
                       !choice.adventure && choice.splice_ids.empty() && choice.mana.empty();
    for (const auto& option : options) {
        if (permission_id != 0 && permission_id != option.id) continue;
        if (land) {   // "You may play that card": a land play (rule 305.1)
            if (option.terms.lands && plain && !(other_face && option.terms.front_only) &&
                play_land_object(b, player, object_id, *land))
                return true;
            continue;
        }
        cast_form form = permitted_form(option);
        const auto face = chosen_face(object->source, choice, form);
        if (!face || (other_face && option.terms.front_only)) continue;
        const card_instance spell{*face, object->id, object->identity};
        const mana_cost& cost = option.alternate_cost ? *option.alternate_cost : spell.source->cost;
        if (cast_spell(b, player, *location, spell, cost, option.exile_on_leave_stack, targets, allocation, choice,
                       option.terms.alternatives && !option.alternate_cost, form))
            return true;
    }
    return false;
}

bool cast_prepared(Battle& b, int player, int permanent_id, const std::vector<target>& targets,
                   const std::optional<mana_pool>& allocation, const cost_choice& choice) {
    if (player < 0 || player > 1 || priority_player(b) != player) return false;
    const permanent* source = find_permanent(b, permanent_id);
    if (!source || source->controller != player || !source->prepared || !source->prepare_spell) return false;
    // The copy is no card: id -1 matches no object its costs or targets could name.
    const card_instance spell{card_ref{source->prepare_spell}, -1, {}};
    return cast_spell(b, player, {zone::battlefield, player, 0}, spell, spell.source->cost, false, targets,
                      allocation, choice, false, {std::nullopt, permanent_id});
}

// Lane V: it becomes day or night (rule 726.1): daybound permanents transform as it becomes night,
// nightbound ones as it becomes day (rule 702.145c, f).
void engine_detail::set_time_of_day(Battle& b, Battle::day_night time) {
    if (b.time_of_day == time) return;
    b.time_of_day = time;
    turn_with_the_time(b);
}

// Rules 702.145c, f: "any time" it is night, a permanent that has daybound transforms, and by day one
// that has nightbound (as it is turned face up, or gets its abilities back).
void engine_detail::turn_with_the_time(Battle& b) {
    if (b.time_of_day == Battle::day_night::neither) return;
    const keyword bound = b.time_of_day == Battle::day_night::night ? keyword::daybound : keyword::nightbound;
    std::vector<int> turning;
    for (const auto& player : b.players)
        for (const auto& object : player.battlefield)
            if (!object.copied && object.source->has_keyword(bound) && current_has_keyword(b, object, bound))
                turning.push_back(object.id);
    for (int id : turning) transform_permanent(b, id);
}

static void untap_step(Battle& b){
    engine_detail::phase_in(b, b.active_player);   // before anything else (rule 502.1)
    // Lane V (rule 726.3a): as the untap step begins, day becomes night if the previous turn's active
    // player cast no spells that turn, and night becomes day if they cast two or more.
    if (b.last_turn_player >= 0 && b.time_of_day != Battle::day_night::neither) {
        const int spells = b.players[b.last_turn_player].spells_cast_this_turn;
        if (b.time_of_day == Battle::day_night::day && spells == 0)
            engine_detail::set_time_of_day(b, Battle::day_night::night);
        else if (b.time_of_day == Battle::day_night::night && spells >= 2)
            engine_detail::set_time_of_day(b, Battle::day_night::day);
    }
    b.last_turn_player = b.active_player;
    b.turn_number++; 
    b.players[b.active_player].turns_started++;
    expire_until_turn_of(b, b.active_player);   // "until your next turn" ends as it begins
    for(permanent& c : b.players[b.active_player].battlefield){
        const bool exerted = c.exerted_by == b.active_player;   // lane Y: "during your next untap step" only
        if (!exerted && untaps_during_untap(b, c) && c.tapped) engine_detail::untap_permanent(c);
        c.summoning_sick = false; 
    }
    for (auto& player : b.players)   // whoever controls it by now: that untap step has passed (rule 701.43b)
        for (permanent& c : player.battlefield)
            if (c.exerted_by == b.active_player) c.exerted_by = -1;
    b.discarded_this_turn.clear();   // lane Y
    b.graveyard_arrivals.clear();    // MTGO cube
    for (Player& each : b.players) each.extra_lands_this_turn = 0;
    b.players[b.active_player].lands_played_this_turn = 0;
    for (Player& each : b.players) each.lost_life_this_turn = each.gained_life_this_turn = false;   // lane Y
    for (Player& each : b.players)
        each.spells_cast_this_turn = each.cards_drawn_this_turn = each.noncreature_spells_cast_this_turn = 0;
    b.had_attackers = false;
    b.ability_resolutions.clear();

}

static void draw_step(Battle& b) { 
    engine_detail::draw_cards(b, b.active_player, 1);
}

// Discarding down to max_hand_size is the player's choice: see discard_to_hand_size.
void engine_detail::complete_cleanup(Battle& b){
    engine_detail::expire_cast_permissions(b);
    expire_continuous_effects(b);
    engine_detail::end_turn_copies(b);   // lane S
    b.combat_restrictions.clear();
    b.damage_prevention.clear();
    b.timed_draw_rules.clear();
    b.exile_if_dies.clear();   // "this turn" ends
    b.damage_by_toughness.clear();   // lane X
    b.damage_unpreventable_turn = 0;
    for (Player& each : b.players) each.graveyard_play_turn = each.graveyard_exile_turn = -1;
    b.must_attack_player.clear();
    b.granted_mana_abilities.clear();
    // "At the beginning of the next cleanup step" (flash_sacrifice): they trigger now and go on the
    // stack below (rule 514.3a).
    engine_detail::fire_delayed_triggers(b, trigger_step::cleanup);
    // A granted trigger lasts this turn, unless it lasts until its controller's next turn.
    b.turn_triggers.erase(std::remove_if(b.turn_triggers.begin(), b.turn_triggers.end(),
                                         [](const turn_trigger& each) { return each.until_turn_of < 0; }),
                          b.turn_triggers.end());
    for (Player& pl : b.players)
        for (auto* list : {&pl.battlefield, &pl.phased_out})   // phased-out permanents too (rule 514.2)
            for(permanent& c : *list){
                c.damage_marked = 0;
                c.hit_by_deathtouch = false;
                expire_stat_modifiers(c);
            }
    const bool changed = check_state_based_actions(b);
    if (b.step != turn_step::game_over && (changed || !b.priority.pending.empty())) {
        b.cleanup_priority = true;
        engine_detail::grant_priority(b, b.active_player);
    }
}

// "At the beginning of ..." triggers trigger as the step begins, after its turn-based actions.
static void raise_step_begins(Battle& b) {
    std::optional<trigger_step> step;
    switch (b.step) {
        case turn_step::upkeep: step = trigger_step::upkeep; break;
        case turn_step::draw: step = trigger_step::draw; break;
        case turn_step::main1: step = trigger_step::main1; break;
        case turn_step::begin_combat: step = trigger_step::begin_combat; break;
        case turn_step::main2: step = trigger_step::main2; break;
        case turn_step::end:
            engine_detail::expire_cast_permissions(b, true);   // "until your next end step" (rule 500.4)
            step = trigger_step::end;
            break;
        default: return;
    }
    engine_detail::game_event event{trigger_event::step_begins, 0, b.active_player};
    event.step = step;
    engine_detail::raise_event(b, event);
    if (step == trigger_step::end) engine_detail::monarch_end_step(b);   // rule 724.2
    engine_detail::fire_delayed_triggers(b, *step);
}

static void enter_step(Battle& b){
    b.combat_declared = false;
    switch(b.step){
        case turn_step::untap: untap_step(b); return;
        case turn_step::declare_attackers:
        case turn_step::declare_blockers: return;
        case turn_step::draw: draw_step(b); break;
        case turn_step::combat_damage:
            b.combat_damage_dealt = false;
            engine_detail::begin_combat_damage_step(b);
            engine_detail::begin_combat_damage(b);
            return;
        case turn_step::cleanup:
            if (b.players[b.active_player].hand.size() <= hand_size_limit(b, b.active_player))
                engine_detail::complete_cleanup(b);
            return;
        // As the precombat main phase begins, lore counters go on the active player's Sagas (714.3b).
        case turn_step::main1: engine_detail::add_saga_lore_counters(b); break;
        default: break;
    }
    raise_step_begins(b);
    engine_detail::grant_priority(b, b.active_player);
}

static bool is_choosing_hand(const Battle& b, int player_index){
    if(b.step != turn_step::opening_hand) return false; 
    if(player_index < 0 || player_index > 1) return false;
    if(b.players[player_index].kept_hand) return false;
    return true;
}


void advance_step(Battle& b){
    if (b.priority.resolving || engine_detail::pending_game_event(b)) return;
    const bool cleanup_complete = b.step == turn_step::cleanup &&
        b.players[b.active_player].hand.size() <= hand_size_limit(b, b.active_player);
    if (b.step == turn_step::untap || (cleanup_complete && priority_player(b) < 0 &&
                                      trigger_choice_player(b) < 0))
        engine_detail::next_step(b);
}

void engine_detail::next_step(Battle& b){
    // Mana that lasts until end of combat stays as a combat step ends, if unspent: spent mana is
    // taken from the rest of the pool first.
    const bool in_combat = b.step == turn_step::begin_combat || b.step == turn_step::declare_attackers ||
                           b.step == turn_step::declare_blockers || b.step == turn_step::combat_damage;
    for(Player& p : b.players) {
        mana_pool kept{};
        if (in_combat) {
            spend_combat_mana(p);
            kept = p.combat_mana;
        }
        p.mana = kept;
        p.combat_mana = kept;
        p.restricted_mana.clear();
    }

    if(b.step == turn_step::cleanup){
        if (b.cleanup_priority) {
            b.cleanup_priority = false;
            enter_step(b);
            return;
        }
        if (!b.extra_turns.empty()) {   // extra turns come directly after this one (rule 500.7)
            if (b.resume_player < 0) b.resume_player = 1 - b.active_player;
            b.active_player = b.extra_turns.back();
            b.extra_turns.pop_back();
        } else if (b.resume_player >= 0) {   // then the usual order resumes
            b.active_player = b.resume_player;
            b.resume_player = -1;
        } else {
            b.active_player = 1 - b.active_player;
        }
        b.step = turn_step::untap;
    } else if (b.step == turn_step::upkeep && b.turn_number == 1) {
        b.step = turn_step::main1;
    } else if (b.step == turn_step::declare_attackers && !b.had_attackers) {
        b.step = turn_step::end_combat;
    } else if (b.step == turn_step::combat_damage && b.combat_damage_step == Battle::damage_step::first_strike) {
        b.combat_damage_step = Battle::damage_step::regular;   // the second combat damage step
    } else{
        if (b.step == turn_step::end_combat) end_combat_step(b);
        if (b.step == turn_step::combat_damage) b.combat_damage_step = Battle::damage_step::only;
        if (b.step == turn_step::end_combat && b.extra_combats > 0) {   // lane Y: "an additional combat phase"
            --b.extra_combats;
            b.step = turn_step::begin_combat;
        } else {
            b.step = static_cast<turn_step>(static_cast<int>(b.step) + 1);
        }
    }
    
    enter_step(b);
}

void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed,
                  int starting_player, const companion_choices& companions){
    for (std::size_t player = 0; player < 2; ++player)
        if (companions[player]) {
            const auto problem = companion_problem(*companions[player], player == 0 ? deck0 : deck1);
            if (!problem.empty()) throw std::invalid_argument(problem);
        }
    if (starting_player < 0 || starting_player > 1) throw std::invalid_argument("Invalid starting player");
    if (deck0.size() < opening_hand_size || deck1.size() < opening_hand_size)
        throw std::invalid_argument("Each deck must have enough cards to draw an opening hand");
    b = Battle{};
    b.active_player = starting_player;
    b.rng.seed(seed);
    std::vector<card>* decks[2] = {&deck0, &deck1};
    for (int player = 0; player < 2; ++player) {
        auto& state = b.players[player];
        state.library.reserve(decks[player]->size());
        for (card& definition : *decks[player])
            state.library.push_back(engine_detail::make_card_instance(b, player, std::move(definition)));
        engine_detail::shuffle_library(b, player);
        draw_opening_hand(b, player, opening_hand_size);
    }
    for (int player = 0; player < 2; ++player)
        if (const auto& chosen = companions[static_cast<std::size_t>(player)])
            b.players[player].companion = engine_detail::make_card_instance(b, player, *chosen);
    b.step = turn_step::opening_hand;
}

// Shorthand for the built-in ability when it has a single output, such as a basic land.
bool tap_for_mana(Battle& b, int player_index, int permanent_index){
    if (!may_activate_mana_abilities(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(permanent_index < 0 || 
        static_cast<std::size_t>(permanent_index) >= p.battlefield.size()) return false;
    const permanent& object = p.battlefield[permanent_index];
    const auto abilities = mana_abilities_of(b, object);
    if (abilities.empty() || abilities.front().index != 0 || abilities.front().options.size() != 1) return false;
    return activate_mana_ability(b, player_index, object.id, 0, 0);
}

// Use the pointer right away; don't store it (removing a permanent can invalidate it).
permanent* find_permanent(Battle& b, int id){
    return const_cast<permanent*>(find_permanent(static_cast<const Battle&>(b), id));
}

const permanent* find_permanent(const Battle& b, int id) {
    for (const Player& p : b.players)
        for (const permanent& perm : p.battlefield)
            if (perm.id == id) return &perm;
    return nullptr;
}

void mark_damage(Battle& b, const target& t, int amount, bool deathtouch) {
    const auto recipient = engine_detail::capture_damage_recipient(b, t);
    if (recipient) engine_detail::deal_damage(b, {{*recipient, amount, 0, {}, deathtouch}});
}

bool mulligan(Battle& b, int player_index){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(p.mulligans >= opening_hand_size || p.mulligan_bottomed) return false;
    while (!p.hand.empty())
        engine_detail::move_card(b, p.hand.front().id, {zone::library});
    engine_detail::shuffle_library(b, player_index);
    draw_opening_hand(b, player_index, opening_hand_size);
    p.mulligans += 1;
    return true;
}
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes){
    if(b.step != turn_step::cleanup || b.cleanup_priority || engine_detail::pending_game_event(b)) return false;
    Player& p = b.players[b.active_player];
    if(p.hand.size() <= hand_size_limit(b, b.active_player)) return false;   // nothing to discard
    const std::size_t extra = p.hand.size() - hand_size_limit(b, b.active_player);
    if(hand_indexes.size() != extra) return false;   // must discard exactly the extra cards

    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::sort(hand_indexes.begin(), hand_indexes.end(), std::greater<int>());

    std::vector<zone_move> moves;
    for (int index : hand_indexes) moves.push_back({p.hand[index].id, {zone::graveyard}, true});
    engine_detail::move_cards_simultaneously(b, moves);
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::complete_cleanup});
    return true;
}

bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if (p.mulligan_bottomed || p.mulligans == 0) return false;
    if (hand_indexes.size() != static_cast<std::size_t>(p.mulligans)) return false; 
    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::vector<int> bottom;
    bottom.reserve(hand_indexes.size());
    for (int index : hand_indexes) bottom.push_back(p.hand[index].id);
    for (auto it = bottom.rbegin(); it != bottom.rend(); ++it)
        engine_detail::move_card(b, *it, {zone::library, -1, true});
    p.mulligan_bottomed = true;

    return true;
}

static void begin_first_turn(Battle& b) {
    b.begin_choice = false;
    b.step = turn_step::untap;
    enter_step(b);
}

bool can_begin_with(const card& c) {
    return std::any_of(c.statics.begin(), c.statics.end(), [](const static_ability& ability) {
        return ability.effect == static_effect::begins_on_battlefield;
    });
}

bool begin_with_card(Battle& b, int player_index, int card_id, int exile_id) {
    if (!b.begin_choice || player_index != 1 - b.active_player) return false;
    const auto& hand = b.players[player_index].hand;
    const auto in_hand = [&hand](int id) {
        return std::find_if(hand.begin(), hand.end(), [id](const card_instance& each) { return each.id == id; });
    };
    const auto chosen = in_hand(card_id);
    if (chosen == hand.end() || !can_begin_with(chosen->source)) return false;
    if (hand.size() == 1 ? exile_id != 0 : exile_id == card_id || in_hand(exile_id) == hand.end()) return false;
    zone_destination destination{zone::battlefield, player_index};
    destination.counter_kind = "luck";
    destination.counters = 1;
    engine_detail::move_card(b, card_id, destination);
    if (exile_id != 0) engine_detail::move_card(b, exile_id, {zone::exile});
    begin_first_turn(b);
    return true;
}

bool keep_hand(Battle& b, int player_index){
    if (b.begin_choice && player_index == 1 - b.active_player) {   // lane Y: begins with nothing
        begin_first_turn(b);
        return true;
    }
    if (!is_choosing_hand(b, player_index)) return false; 
    Player& p = b.players[player_index];
    const int required = opening_hand_size - p.mulligans;
    if(p.hand.size() != static_cast<std::size_t>(required)) return false; 
    p.kept_hand = true;
    if (b.players[0].kept_hand && b.players[1].kept_hand){
        const auto& hand = b.players[1 - b.active_player].hand;
        b.begin_choice = std::any_of(hand.begin(), hand.end(), [](const card_instance& each) { return can_begin_with(each.source); });
        if (!b.begin_choice) begin_first_turn(b);
    }
    return true;
}

