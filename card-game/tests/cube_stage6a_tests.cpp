// Behaviour tests for the Stage 6 part 1 cube cards: a planeswalker, and cards that reach them.
#include "abilities.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage6a_cards_with_tests = {
    "The Wandering Emperor", "Archon of Cruelty", "Sheoldred's Edict", "Baleful Mastery", "Unholy Heat", "Sear"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        engine_detail::grant_priority(b, player);
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    // A planeswalker put straight onto the battlefield with its printed loyalty.
    int walker(int player, const std::string& name) {
        const int id = field(player, name);
        find_permanent(b, id)->counters["loyalty"] = get(name).loyalty;
        return id;
    }
    int loyalty(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->counter_count("loyalty") : -1;
    }
    bool activate(int player, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, player);
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    bool choose_trigger_targets(int player, std::vector<target> targets) {
        return apply_game_action(b, {player, trigger_action{0, std::move(targets)}});
    }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    // Resolves everything; a sacrifice picks `sacrifice` if it is an option, a discard the first card.
    void resolve_choosing(int sacrifice = 0) {
        for (int i = 0; i < 20; ++i) {
            resolve_pending(b);
            bool answered = false;
            for (int player = 0; player < 2; ++player) {
                if (const auto view = permanent_choice_for(b, player)) {
                    std::vector<int> pick = default_permanent_choice(*view);
                    for (const auto& option : view->options)
                        if (option.object_id == sacrifice) pick = {sacrifice};
                    CHECK(choose_permanents(b, player, view->request_id, pick));
                    answered = true;
                } else if (const auto hand = hand_choice_for(b, player)) {
                    std::vector<int> pick;
                    for (const auto& each : hand->cards)
                        if (each.eligible && static_cast<int>(pick.size()) < hand->min) pick.push_back(each.object_id);
                    CHECK(choose_hand_cards(b, player, hand->request_id, pick));
                    answered = true;
                }
            }
            if (!answered) return;
        }
    }
    void main_phase_of(int player) {
        next_upkeep_of(player);
        advance_to(b, turn_step::main1);
    }
    // Four card types in player 0's graveyard: creature, land, instant, artifact.
    void delirium() {
        for (const char* name : {"Grizzly Bear", "Forest", "Lightning Bolt", "Sol Ring"})
            add_to_graveyard(b, 0, get(name));
    }
};

void test_wandering_emperor(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Wandering Emperor";
    fixture f(deck, all);
    f.main_phase_of(1);
    const int bear = f.field(0, "Grizzly Bear");
    report(f.cast_with(0, name, pool_of(2, 0, 0, 0, 0, 2), {}, {}) > 0, name, "flash: cast on an opponent's turn");
    resolve_pending(f.b);
    const int emperor = f.first(0, name);
    report(f.loyalty(emperor) == 3, name, "enters with 3 loyalty");
    report(f.activate(0, emperor, 1, {at(bear)}), name, "entered this turn: loyalty abilities at instant speed");
    resolve_pending(f.b);
    const auto* grown = find_permanent(f.b, bear);
    report(f.loyalty(emperor) == 4 && grown && grown->counter_count("+1/+1") == 1 &&
           current_has_keyword(f.b, *grown, keyword::first_strike), name,
           "+1: a +1/+1 counter on up to one target creature, which gains first strike");
    report(!f.activate(0, emperor, 2), name, "one loyalty ability a turn");
    f.main_phase_of(0);
    report(!current_has_keyword(f.b, *find_permanent(f.b, bear), keyword::first_strike), name,
           "first strike until end of turn");
    report(f.activate(0, emperor, 2) && f.loyalty(emperor) == 3, name, "-1 is paid as it is activated");
    resolve_pending(f.b);
    const int samurai = f.first(0, "Samurai");
    const auto* token = find_permanent(f.b, samurai);
    report(token && token->source->token && current_power(f.b, *token) == 2 &&
           current_has_keyword(f.b, *token, keyword::vigilance) && printed_colors(*token->source) == color_bit(card_color::white), name,
           "-1: a 2/2 white Samurai token with vigilance");
    f.main_phase_of(1);
    report(!f.activate(0, emperor, 1, {target{}}), name, "on later turns, sorcery speed only");
    f.main_phase_of(0);
    const int theirs = f.field(1, "Grizzly Bear");
    report(!f.activate(0, emperor, 3, {at(theirs)}), name, "-2: target tapped creature");
    find_permanent(f.b, theirs)->tapped = true;
    const int life = f.b.players[0].life;
    report(f.activate(0, emperor, 3, {at(theirs)}) && f.loyalty(emperor) == 1, name, "-2 from 3 leaves 1");
    resolve_pending(f.b);
    report(f.named(f.b.exile, "Grizzly Bear") == 1 && f.b.players[0].life == life + 2, name,
           "exile it and you gain 2 life");
    f.main_phase_of(0);
    report(!f.activate(0, emperor, 3, {at(bear)}), name, "-2 needs 2 loyalty");
    report(f.activate(0, emperor, 1, {target{}}) && f.loyalty(emperor) == 2, name, "+1 with no target");
}

void test_archon_of_cruelty(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Archon of Cruelty";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int emperor = f.walker(1, "The Wandering Emperor");
    put_in_hand(f.b, 1, f.get("Forest"));
    const auto their_hand = f.b.players[1].hand.size();
    const auto my_hand = f.b.players[0].hand.size();
    const int my_life = f.b.players[0].life;
    report(f.start(0, name, pool_of(0, 0, 2, 0, 0, 6)) > 0, name, "cast for {6}{B}{B}");
    resolve_pending(f.b);
    report(trigger_choice_player(f.b) == 0, name, "when it enters");
    report(!f.choose_trigger_targets(0, {player_target(0)}), name, "target opponent");
    CHECK(f.choose_trigger_targets(0, {player_target(1)}));
    f.resolve_choosing(emperor);
    report(!find_permanent(f.b, emperor) && find_permanent(f.b, bear), name,
           "they sacrifice a creature or planeswalker of their choice");
    report(f.b.players[1].hand.size() == their_hand - 1 && f.b.players[1].life == 17, name,
           "discards a card and loses 3 life");
    report(f.b.players[0].hand.size() == my_hand + 1 && f.b.players[0].life == my_life + 3, name,
           "you draw a card and gain 3 life");
    report(current_has_keyword(f.b, *find_permanent(f.b, f.first(0, name)), keyword::flying), name, "flying");
    // Whenever it attacks: the same again.
    f.main_phase_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    const int archon = f.first(0, name);
    const int second = f.walker(1, "The Wandering Emperor");
    CHECK(declare_attackers(f.b, {f.index_of(0, archon)}));
    report(trigger_choice_player(f.b) == 0, name, "whenever it attacks");
    CHECK(f.choose_trigger_targets(0, {player_target(1)}));
    f.resolve_choosing(second);
    report(!find_permanent(f.b, second) && find_permanent(f.b, bear) && f.b.players[1].life == 14 &&
           f.b.players[0].life == my_life + 6, name,
           "attacking: sacrifice a creature or planeswalker, lose 3 life, gain 3 life");
}

void test_sheoldreds_edict(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sheoldred's Edict";
    for (int mode = 1; mode <= 3; ++mode) {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int samurai = f.field(1, "Samurai");
        const int emperor = f.walker(1, "The Wandering Emperor");
        cost_choice choice;
        choice.modes = {mode};
        CHECK(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 1), {}, choice) > 0);
        // They would rather lose something the mode doesn't allow.
        f.resolve_choosing(mode == 1 ? samurai : bear);
        const bool kept[] = {find_permanent(f.b, bear) != nullptr, find_permanent(f.b, samurai) != nullptr,
                             find_permanent(f.b, emperor) != nullptr};
        const char* what[] = {"", "each opponent sacrifices a nontoken creature",
                               "each opponent sacrifices a creature token", "each opponent sacrifices a planeswalker"};
        report(kept[0] == (mode != 1) && kept[1] == (mode != 2) && kept[2] == (mode != 3), name, what[mode]);
    }
}

void test_baleful_mastery(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Baleful Mastery";
    for (const bool alternative : {false, true}) {
        fixture f(deck, all);
        const int emperor = f.walker(1, "The Wandering Emperor");
        const int bear = f.field(1, "Grizzly Bear");
        cost_choice choice;
        choice.option = alternative ? 1 : 0;
        const auto mana = alternative ? pool_of(0, 0, 1, 0, 0, 1) : pool_of(0, 0, 1, 0, 0, 3);
        report(!f.cast_with(0, name, mana, {player_target(1)}, choice), name, "target creature or planeswalker");
        const auto theirs = f.b.players[1].hand.size();
        CHECK(f.cast_with(0, name, mana, {at(alternative ? emperor : bear)}, choice) > 0);
        report(f.b.players[0].mana.total() == 0, name, alternative ? "or {1}{B}" : "{3}{B}");
        resolve_pending(f.b);
        report(f.named(f.b.exile, alternative ? "The Wandering Emperor" : "Grizzly Bear") == 1, name,
               alternative ? "exiles a planeswalker" : "exiles a creature");
        report(f.b.players[1].hand.size() == theirs + (alternative ? 1 : 0), name,
               alternative ? "if the {1}{B} cost was paid, an opponent draws a card" : "full cost: no draw");
    }
}

void test_unholy_heat(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Unholy Heat";
    for (const bool delirium : {false, true}) {
        fixture f(deck, all);
        f.b.players[0].graveyard.clear();
        if (delirium) f.delirium();
        const int archon = f.field(1, "Archon of Cruelty");
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(archon)}, {}) > 0);
        resolve_pending(f.b);
        const auto* still = find_permanent(f.b, archon);
        if (delirium)
            report(!still, name, "delirium: 6 damage instead");
        else
            report(still && still->damage_marked == 2, name, "2 damage to target creature");
    }
    {
        fixture f(deck, all);   // 6 instead of 2, not as well
        f.b.players[0].graveyard.clear();
        f.delirium();
        const int emperor = f.walker(1, "The Wandering Emperor");
        find_permanent(f.b, emperor)->counters["loyalty"] = 10;
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(emperor)}, {}) > 0);
        resolve_pending(f.b);
        report(f.loyalty(emperor) == 4, name, "delirium: 6 damage instead of 2");
    }
    fixture f(deck, all);
    f.b.players[0].graveyard.clear();
    const int emperor = f.walker(1, "The Wandering Emperor");
    report(!f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, {}), name, "not a player");
    CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(emperor)}, {}) > 0);
    resolve_pending(f.b);
    report(f.loyalty(emperor) == 1, name, "2 damage to target planeswalker");
}

void test_sear(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sear";
    fixture f(deck, all);
    const int emperor = f.walker(1, "The Wandering Emperor");
    const int archon = f.field(1, "Archon of Cruelty");
    const auto mana = pool_of(0, 0, 0, 1, 0, 1);
    report(!f.cast_with(0, name, mana, {player_target(1)}, {}), name, "not a player");
    CHECK(f.cast_with(0, name, mana, {at(emperor)}, {}) > 0);
    resolve_pending(f.b);
    report(!find_permanent(f.b, emperor) && f.named(f.b.players[1].graveyard, "The Wandering Emperor") == 1, name,
           "4 damage to a 3-loyalty planeswalker: it dies");
    CHECK(f.cast_with(0, name, mana, {at(archon)}, {}) > 0);
    resolve_pending(f.b);
    report(find_permanent(f.b, archon)->damage_marked == 4, name, "4 damage to target creature");
}
}

void run_cube_stage6a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 6 part 1\n";
    test_wandering_emperor(deck, all);
    test_archon_of_cruelty(deck, all);
    test_sheoldreds_edict(deck, all);
    test_baleful_mastery(deck, all);
    test_unholy_heat(deck, all);
    test_sear(deck, all);
}
