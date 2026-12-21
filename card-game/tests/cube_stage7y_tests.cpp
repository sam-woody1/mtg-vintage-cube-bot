// Behaviour tests for the Stage 7 part 6 (lane V) cube cards: choices as permanents enter, double-faced
// cards and the rest of the lane.
#include "abilities.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "protection.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7y_cards_with_tests = {
    "True-Name Nemesis", "Phyrexian Revoker", "Anointed Peacekeeper", "Multiversal Passage"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    // Passes priority until player 0 has a choice of this kind to make as something enters.
    std::optional<zone_replacement_choice> until_zone_choice(zone_choice_kind kind) {
        for (int i = 0; i < 6; ++i) {
            if (auto choice = zone_choice_for(b, 0); choice && choice->kind == kind) return choice;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
    // Answers player 0's entry choice with the option named `pick`.
    bool choose_entry(const std::string& pick) {
        const auto choice = until_zone_choice(zone_choice_kind::entry_choice);
        if (!choice) return false;
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            if (choice->options[i].source_name == pick)
                return choose_zone_replacement(b, 0, choice->id, static_cast<int>(i));
        return false;
    }
    // Casts `name` for player 0, choosing `pick` as it enters; its object ID.
    int enter_choosing(const std::string& name, const mana_pool& pool, const std::string& pick) {
        if (!start(0, name, pool) || !choose_entry(pick)) return 0;
        resolve_pending(b);
        return first(0, name);
    }
    // Player 1 gets priority (player 0 passes with an empty stack in their main phase).
    void opponent_priority() { engine_detail::grant_priority(b, 1); }
};

void test_true_name_nemesis(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "True-Name Nemesis";
    fixture f(deck, all);
    const int nemesis = f.enter_choosing(name, pool_of(0, 2, 0, 0, 0, 1), "Player 1");
    report(nemesis && f.object(nemesis)->chosen_player == 1, name, "chooses the opponent as it enters");
    // Protection from the chosen player: their spells can't target it.
    f.opponent_priority();
    const int index = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(!play_card(f.b, 1, index, {at(nemesis)}), name, "the opponent's Lightning Bolt can't target it");
    const int bear = f.field(1, "Grizzly Bear");
    report(has_protection_from(f.b, *f.object(nemesis), permanent_qualities(f.b, *f.object(bear))), name,
           "protection from the opponent's creatures");
    const int mine = f.field(0, "Grizzly Bear");
    report(!has_protection_from(f.b, *f.object(nemesis), permanent_qualities(f.b, *f.object(mine))), name,
           "not from its controller's");
}

void test_phyrexian_revoker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Phyrexian Revoker";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    f.field(1, "Forest");
    report(f.start(0, name, pool_of(0, 0, 0, 0, 0, 2)) != 0, name, "cast");
    const auto choice = f.until_zone_choice(zone_choice_kind::entry_choice);
    const auto listed = [&](const std::string& card) {
        return choice && std::any_of(choice->options.begin(), choice->options.end(),
                                     [&](const auto& option) { return option.source_name == card; });
    };
    report(listed("Sol Ring") && !listed("Forest"), name, "a nonland card name");
    report(f.choose_entry("Sol Ring"), name, "names Sol Ring");
    resolve_pending(f.b);
    f.opponent_priority();
    report(!tap_for_mana(f.b, 1, f.index_of(1, ring)), name, "Sol Ring's mana ability can't be activated");
    report(activation_forbidden(f.b, "Sol Ring") && !activation_forbidden(f.b, "Grizzly Bear"), name,
           "only sources with the chosen name");
}

void test_anointed_peacekeeper(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Anointed Peacekeeper";
    fixture f(deck, all);
    set_hand(f.b, 1, {f.get("Lightning Bolt")});
    const int keeper = f.enter_choosing(name, pool_of(1, 0, 0, 0, 0, 2), "Lightning Bolt");
    report(keeper && f.object(keeper)->chosen_name == "Lightning Bolt", name, "names a card from the opponent's hand");
    report(f.b.players[1].hand_seen_by_opponent.size() == 1, name, "has seen the opponent's hand");
    const auto& bolt = f.b.players[1].hand.front().source.get();
    report(adjusted_spell_cost(f.b, 1, bolt, bolt.cost).mana_value() == 3, name,
           "the opponent's spells with the chosen name cost {2} more");
    report(adjusted_spell_cost(f.b, 0, bolt, bolt.cost).mana_value() == 1, name, "not its controller's");
    f.opponent_priority();
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(!play_card(f.b, 1, 0, {target{}}), name, "{R} no longer pays for Lightning Bolt");
    report(ability_cost_increase(f.b, "Lightning Bolt") == 2 && ability_cost_increase(f.b, "Sol Ring") == 0, name,
           "activated abilities of sources with the chosen name cost {2} more");
    report(current_has_keyword(f.b, *f.object(keeper), keyword::vigilance), name, "vigilance");
}

void test_multiversal_passage(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Multiversal Passage";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get(name));
    report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}), name, "played");
    const auto pay = zone_choice_for(f.b, 0);
    report(pay && pay->kind == zone_choice_kind::pay_life && pay->life_cost == 2 &&
               choose_zone_replacement(f.b, 0, pay->id, 1),
           name, "pays 2 life");
    report(f.choose_entry("Swamp"), name, "chooses Swamp");
    const int land = f.first(0, name);
    report(land && !f.object(land)->tapped && f.b.players[0].life == 18, name, "enters untapped for 2 life");
    report(current_has_subtype(f.b, *f.object(land), "Swamp"), name, "it is a Swamp");
    report(tap_for_mana(f.b, 0, f.index_of(0, land)) && f.b.players[0].mana.black == 1, name, "taps for {B}");
    fixture g(deck, all);
    const int other = put_in_hand(g.b, 0, g.get(name));
    apply_game_action(g.b, {0, play_action{g.b.players[0].hand[other].id, {}, {}}});
    const auto decline = zone_choice_for(g.b, 0);
    if (decline) choose_zone_replacement(g.b, 0, decline->id, 0);
    report(g.choose_entry("Forest") && g.object(g.first(0, name))->tapped && g.b.players[0].life == 20, name,
           "without paying it enters tapped");
}
}

void run_cube_stage7y_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_true_name_nemesis(deck, all);
    test_phyrexian_revoker(deck, all);
    test_anointed_peacekeeper(deck, all);
    test_multiversal_passage(deck, all);
}
