// Behaviour tests for the Stage 7 part 6 (lane U) cube cards: named keyword mechanics.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "protection.h"
#include "static_abilities.h"
#include "test_support.h"
#include "spell_copies.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7x_cards_with_tests = {
    "Batroc the Leaper", "Sicarian Infiltrator", "Pest Infestation", "The Ruinous Wrecking Crew",
    "Bloodbraid Challenger", "Zirda, the Dawnwaker", "Lutri, the Spellchaser", "Lurrus of the Dream-Den",
    "Hexdrinker", "Kappa Cannoneer", "Pinnacle Emissary", "Pillage the Bog",
    "Metamorphosis Fanatic"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int who) const { return b.players[who].life; }
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of `who` waits to be put on the stack, or nothing is left.
    bool until_trigger(int who = 0) {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (trigger_choice_player(b) >= 0) {
                if (!choose_trigger(b, trigger_choice_player(b), 0)) return false;
                continue;
            }
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
};

cost_choice paid_times(int times) {
    cost_choice choice;
    choice.replicate = times;
    return choice;
}

void test_batroc(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Batroc the Leaper";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(f.cast_with(name, pool_of(0, 0, 0, 1, 0, 5), paid_times(2)), name, "multikicked twice for {1}{R}{2}{2}");
    report(f.until_trigger(), name, "enters, and his trigger waits for targets");
    const int batroc = f.first(0, name);
    report(f.counters(batroc, "+1/+1") == 2 && f.power(batroc) == 4, name, "a +1/+1 counter for each kick");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear), player(1)}}}), name, "up to two targets");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear) && f.life(1) == 16, name, "damage equal to his power to each");
    fixture g(deck, all);
    report(g.cast_with(name, pool_of(0, 0, 0, 1, 0, 1), {}), name, "unkicked");
    resolve_pending(g.b);
    report(g.power(g.first(0, name)) == 2 && g.life(1) == 20, name, "unkicked: a 2/2 that deals no damage");
}

void test_sicarian(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sicarian Infiltrator";
    fixture f(deck, all);
    const auto hand = f.b.players[0].hand.size();
    report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 6), paid_times(2)), name, "squad paid twice");
    resolve_pending(f.b);
    report(f.count(0, name) == 3, name, "two token copies");
    report(f.b.players[0].hand.size() == hand + 3, name, "each of the three draws a card as it enters");
    fixture g(deck, all);
    advance_to(g.b, turn_step::upkeep);
    engine_detail::grant_priority(g.b, 0);
    report(g.cast_with(name, pool_of(0, 1, 0, 0, 0, 2), {}), name, "flash, without squad");
    resolve_pending(g.b);
    report(g.count(0, name) == 1, name, "no copies");
}

void test_pest_infestation(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pest Infestation";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    cost_choice x2;
    x2.x = 2;
    report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 4), x2, {at(ring), target{}}), name,
           "X 2: up to two targets, one chosen");
    resolve_pending(f.b);
    report(!find_permanent(f.b, ring), name, "destroys the artifact");
    report(f.count(0, "Pest") == 4, name, "twice X Pests");
    const int pest = f.first(0, "Pest");
    f.b.players[0].life = 20;
    report(engine_detail::request_card_move(f.b, pest, engine_detail::sacrifice_destination()), name, "a Pest dies");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.life(0) == 21, name, "you gain 1 life");
    fixture g(deck, all);
    report(g.cast_with(name, pool_of(0, 0, 0, 0, 1, 0), {}), name, "X 0");
    resolve_pending(g.b);
    report(g.count(0, "Pest") == 0, name, "no Pests");
}

void test_wrecking_crew(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Ruinous Wrecking Crew";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int mine = f.field(0, "Grizzly Bear");
    f.b.players[0].hand.clear();
    put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    cost_choice x3;
    x3.x = 3;
    report(f.cast_with(name, pool_of(0, 0, 1, 1, 0, 3), x3), name, "X 3");
    report(f.until_trigger(), name, "its trigger waits for modes");
    const int crew = f.first(0, name);
    report(f.counters(crew, "+1/+1") == 3 && f.power(crew) == 5, name, "enters with X +1/+1 counters");
    report(!apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {1, 2, 3, 4}}}), name,
           "no more than X modes");
    report(apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {1, 2, 4}}}), name, "three modes");
    resolve_pending(f.b);
    // Discard: the one card in hand; each player sacrifices a creature of their choice.
    for (int i = 0; i < 4; ++i) {
        if (const auto choice = hand_choice_for(f.b, 0)) {
            CHECK(choose_hand_cards(f.b, 0, choice->request_id, {f.b.players[0].hand.front().id}));
        } else if (const auto pick = permanent_choice_for(f.b, 0)) {
            CHECK(choose_permanents(f.b, 0, pick->request_id, {mine}));
        } else if (const auto theirs = permanent_choice_for(f.b, 1)) {
            CHECK(choose_permanents(f.b, 1, theirs->request_id, {bear}));
        }
        resolve_pending(f.b);
    }
    report(f.life(1) == 18, name, "target opponent loses 2 life");
    const auto bears = std::count_if(f.b.players[0].graveyard.begin(), f.b.players[0].graveyard.end(),
                                     [](const card_instance& each) { return each.source->card_name == "Grizzly Bear"; });
    report(f.b.players[0].hand.size() == 1 && bears == 2, name,
           "discard a card, then draw a card");
    report(!find_permanent(f.b, bear) && !find_permanent(f.b, mine) && find_permanent(f.b, crew), name,
           "each player sacrifices a creature");
    fixture g(deck, all);
    report(g.cast_with(name, pool_of(0, 0, 1, 1, 0, 0), {}), name, "X 0");
    report(g.until_trigger(), name, "a trigger with no modes to choose");
    report(!apply_game_action(g.b, {0, trigger_action{0, {player(1)}, {}, {2}}}), name, "X 0: no mode");
    report(apply_game_action(g.b, {0, trigger_action{0, {}, {}, {}}}), name, "up to none");
    resolve_pending(g.b);
    report(g.life(1) == 20 && g.power(g.first(0, name)) == 2, name, "a 2/2 doing nothing");
}
}

void test_bloodbraid_challenger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Bloodbraid Challenger";
    fixture f(deck, all);
    f.b.players[0].library.clear();
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Mountain"));
    report(f.cast_with(name, pool_of(0, 0, 0, 1, 1, 3), {}), name, "cast for {3}{R}{G}");
    resolve_pending(f.b);
    const auto choice = optional_choice_for(f.b, 0);
    int bolt = 0;
    for (const auto& each : f.b.exile)
        if (each.source->card_name == "Lightning Bolt") bolt = each.id;
    report(choice && bolt && choice->cast_object_id == bolt, name, "cascade: exiles until Lightning Bolt");
    report(apply_game_action(f.b, {0, permitted_cast_action{bolt, 0, {player(1)}, std::nullopt, {}}}), name,
           "casts it without paying its mana cost");
    resolve_pending(f.b);
    const int challenger = f.first(0, name);
    report(f.life(1) == 17 && challenger && f.has(challenger, keyword::haste), name, "Bolt resolves; it has haste");
    report(f.b.players[0].library.size() == 1 && f.b.players[0].library.front().source->card_name == "Mountain",
           name, "the land goes to the bottom");
    // Escape: from the graveyard, exiling three other cards, and it cascades again.
    fixture g(deck, all);
    g.b.players[0].library.clear();
    put_on_library_top(g.b, 0, g.get("Grizzly Bear"));
    const int card = add_to_graveyard(g.b, 0, g.get(name));
    std::vector<int> others;
    for (int i = 0; i < 3; ++i) others.push_back(add_to_graveyard(g.b, 0, g.get("Mountain")));
    g.b.players[0].mana = pool_of(0, 0, 0, 1, 1, 3);
    cost_choice escape;
    escape.exile_ids = others;
    report(apply_game_action(g.b, {0, graveyard_cast_action{card, {}, std::nullopt, escape}}), name, "escapes");
    resolve_pending(g.b);
    const auto again = optional_choice_for(g.b, 0);
    report(again && again->cast_object_id != 0, name, "an escaped Challenger cascades too");
    report(again && choose_optional(g.b, 0, again->request_id, false), name, "declined");
    resolve_pending(g.b);
    report(g.count(0, name) == 1 && g.b.players[0].library.size() == 1, name, "the Bear goes back");
}

void test_zirda(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Zirda, the Dawnwaker";
    fixture f(deck, all);
    const int zirda = f.field(0, name);
    const int envoy = f.field(0, "Twinned Envoy");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(apply_game_action(f.b, {0, activate_action{envoy, 1}}) && f.b.players[0].mana.total() == 0, name,
           "a {3} ability costs {1}: never less than one mana");
    const int bear = f.field(1, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    if (auto* self = find_permanent(f.b, zirda)) self->entered_turn = 0;   // not summoning sick
    report(apply_game_action(f.b, {0, activate_action{zirda, 1, {at(bear)}}}), name, "{1}, {T}: target creature");
    resolve_pending(f.b);
    for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i) {}
    report(f.b.players[0].mana.total() == 0 && f.object(zirda)->tapped, name, "paid {1} and tapped");
    report(std::any_of(f.b.combat_restrictions.begin(), f.b.combat_restrictions.end(),
                       [&](const combat_restriction& each) { return each.cant_block && each.object_id == bear; }),
           name, "it can't block this turn");
}

void test_lutri(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lutri, the Spellchaser";
    fixture f(deck, all);
    report(f.cast_with("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {}, {player(1)}), name, "Bolt first");
    const int bolt = f.b.priority.stack.back().id;
    report(f.cast_with(name, pool_of(0, 0, 0, 2, 0, 1), {}), name, "flash, in response");
    report(f.until_trigger(), name, "it enters, cast: the trigger");
    target spell;
    spell.stack_id = bolt;
    report(apply_game_action(f.b, {0, trigger_action{0, {spell}}}), name, "targets your Bolt");
    for (int i = 0; i < 10 && !copy_targets_for(f.b, 0) && pass_pair(f.b); ++i) {}
    const auto view = copy_targets_for(f.b, 0);
    report(view && apply_game_action(f.b, {0, copy_action{view->request_id, {target{}}}}), name, "copies it");
    for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i) {}
    report(f.life(1) == 14 && f.count(0, name) == 1, name, "Bolt and its copy deal 6");
}

void test_lurrus(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lurrus of the Dream-Den";
    fixture f(deck, all);
    const int lurrus = f.field(0, name);
    report(f.has(lurrus, keyword::lifelink), name, "lifelink");
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const int big = add_to_graveyard(f.b, 0, f.get("Bloodbraid Challenger"));
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 1, 3);
    report(!apply_game_action(f.b, {0, graveyard_cast_action{bolt, {player(1)}}}), name, "not an instant");
    report(!apply_game_action(f.b, {0, graveyard_cast_action{big}}), name, "not mana value 5");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
    report(apply_game_action(f.b, {0, graveyard_cast_action{bear}}), name, "a 2-drop from the graveyard");
    resolve_pending(f.b);
    report(f.count(0, "Grizzly Bear") == 1, name, "it resolves");
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    report(graveyard_cast_source(f.b, 0, f.get("Grizzly Bear")) == 0, name, "once during each of your turns");
}

void test_hexdrinker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hexdrinker";
    fixture f(deck, all);
    const int snake = f.field(0, name);
    const auto level_up = [&](int times) {
        for (int n = 0; n < times; ++n) {
            f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
            if (!apply_game_action(f.b, {0, activate_action{snake, 1}})) return false;
            for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i) {}
        }
        return true;
    };
    report(f.power(snake) == 2 && f.toughness(snake) == 1, name, "2/1");
    report(level_up(2) && f.power(snake) == 2 && f.counters(snake, "level") == 2, name, "level 2: still 2/1");
    report(level_up(1) && f.power(snake) == 4 && f.toughness(snake) == 4, name, "LEVEL 3-7: 4/4");
    // Protection from instants: Lightning Bolt can't target it; a sorcery or creature ability can.
    const int bolt = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    engine_detail::grant_priority(f.b, 1);
    report(!apply_game_action(f.b, {1, play_action{f.b.players[1].hand[bolt].id, {at(snake)}}}), name,
           "protection from instants");
    engine_detail::grant_priority(f.b, 0);
    report(level_up(5) && f.power(snake) == 6 && f.toughness(snake) == 6, name, "LEVEL 8+: 6/6");
    const auto& field = f.b.players[0].battlefield;
    const auto& object = *std::find_if(field.begin(), field.end(), [&](const permanent& p) { return p.id == snake; });
    report(has_protection_from(f.b, object, source_qualities{0, 1, false}), name, "protection from everything");
}

void test_kappa_cannoneer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Kappa Cannoneer";
    fixture f(deck, all);
    const int stone = f.field(0, "Mind Stone");
    const int other = f.field(0, "Mind Stone");
    cost_choice improvise;
    improvise.tap_ids = {stone, other};
    report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 3), improvise), name, "improvise: two artifacts pay {2}");
    report(f.b.players[0].mana.total() == 0, name, "{3}{U} from the pool");
    for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i)
        if (trigger_choice_player(f.b) >= 0) choose_trigger(f.b, trigger_choice_player(f.b), 0);
    const int kappa = f.first(0, name);
    report(kappa && f.counters(kappa, "+1/+1") == 1 && f.power(kappa) == 5, name, "it entered: a +1/+1 counter");
    report(std::any_of(f.b.combat_restrictions.begin(), f.b.combat_restrictions.end(),
                       [&](const combat_restriction& each) { return !each.cant_block && each.object_id == kappa; }),
           name, "it can't be blocked this turn");
    report(f.cast_with("Mind Stone", pool_of(0, 0, 0, 0, 0, 2), {}), name, "another artifact");
    for (int i = 0; i < 10 && (!f.b.priority.stack.empty() || trigger_choice_player(f.b) >= 0); ++i) {
        if (trigger_choice_player(f.b) >= 0) choose_trigger(f.b, trigger_choice_player(f.b), 0);
        else if (!pass_pair(f.b)) break;
    }
    report(f.counters(kappa, "+1/+1") == 2, name, "another artifact entering: another counter");
    // Ward {4}: an opponent's Bolt is countered unless they pay {4}.
    const int bolt = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    engine_detail::grant_priority(f.b, 1);
    report(apply_game_action(f.b, {1, play_action{f.b.players[1].hand[bolt].id, {at(kappa)}}}), name, "Bolt it");
    for (int i = 0; i < 10 && !f.b.priority.stack.empty(); ++i) {
        if (const auto payment = mana_payment_for(f.b, 1)) {
            choose_mana_payment(f.b, 1, payment->request_id, false);
            continue;
        }
        if (!pass_pair(f.b)) break;
    }
    report(f.count(0, name) == 1 && f.counters(kappa, "+1/+1") == 2 && f.b.priority.stack.empty() &&
               f.b.players[1].graveyard.size() == 1 && f.object(kappa)->damage_marked == 0,
           name, "ward: the Bolt is countered");
}

void test_pinnacle_emissary(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pinnacle Emissary";
    fixture f(deck, all);
    cost_choice warp;
    warp.option = 1;
    report(!f.cast_with(name, pool_of(0, 0, 0, 0, 0, 1), warp), name, "warp is {U/R}, not {1}");
    f.b.players[0].hand.clear();
    report(f.cast_with(name, pool_of(0, 0, 0, 1, 0, 0), warp), name, "cast for its warp cost {U/R}");
    resolve_pending(f.b);
    const int emissary = f.first(0, name);
    report(emissary != 0, name, "it resolves");
    report(f.cast_with("Mind Stone", pool_of(0, 0, 0, 0, 0, 2), {}), name, "cast an artifact spell");
    resolve_pending(f.b);
    const int drone = f.first(0, "Drone");
    report(drone && f.has(drone, keyword::flying) && f.power(drone) == 1, name, "a 1/1 flying Drone");
    const permanent* token = f.object(drone);
    report(token && token->source->statics.size() == 1 &&
               token->source->statics.front().effect == static_effect::blocks_only_flying,
           name, "it can block only creatures with flying");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    int exiled = 0;
    for (const auto& each : f.b.exile)
        if (each.source->card_name == name) exiled = each.id;
    report(f.first(0, name) == 0 && exiled != 0, name, "warped: exiled at the beginning of the next end step");
    report(exiled && temporary_cast_options(f.b, 0, exiled).empty(), name, "not castable again this turn");
    advance_to(f.b, turn_step::cleanup);
    // Two turns later (the opponent's turn passes untouched here): its owner's next main phase.
    f.b.turn_number += 2;
    f.b.step = turn_step::main1;
    engine_detail::grant_priority(f.b, 0);
    f.b.players[0].mana = pool_of(0, 1, 0, 1, 0, 1);
    report(f.b.active_player == 0 &&
               apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {}, std::nullopt, {}}}),
           name, "a later turn: cast from exile for {1}{U}{R}");
    resolve_pending(f.b);
    report(f.first(0, name) != 0, name, "it is back");
}

void test_pillage_the_bog(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pillage the Bog";
    fixture f(deck, all);
    for (int i = 0; i < 3; ++i) f.field(0, "Mountain");
    f.b.players[0].hand.clear();
    f.b.players[0].library.clear();
    for (int i = 0; i < 7; ++i) put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));   // the 8th from the bottom: among the top six
    const int index = put_in_hand(f.b, 0, f.get(name));
    const int id = f.b.players[0].hand[index].id;
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 1, 0);
    report(!apply_game_action(f.b, {0, plot_action{id}}), name, "plot costs {1}{B}{G}");
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 1, 1);
    report(apply_game_action(f.b, {0, plot_action{id}}) && f.b.exile.size() == 1, name, "plotted: exiled");
    const int exiled = f.b.exile.front().id;
    report(temporary_cast_options(f.b, 0, exiled).empty(), name, "not cast the turn it was plotted");
    advance_to(f.b, turn_step::cleanup);
    f.b.turn_number += 2;
    f.b.step = turn_step::main1;
    engine_detail::grant_priority(f.b, 0);
    f.b.players[0].mana = mana_pool{};
    report(apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {}, std::nullopt, {}}}), name,
           "a later turn: cast without paying its mana cost");
    resolve_pending(f.b);
    const auto view = library_look_for(f.b, 0);
    report(view && view->cards.size() == 6, name, "X is twice the lands you control: 6");
    int bolt = 0;
    library_look_choice choice;
    if (view)
        for (const auto& each : view->cards) {
            if (each.name == "Lightning Bolt") bolt = each.object_id;
            (each.name == "Lightning Bolt" ? choice.hand : choice.bottom).push_back(each.object_id);
        }
    report(view && bolt && choose_library_look(f.b, 0, view->request_id, choice), name, "one to hand, the rest on the bottom");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 1 && f.b.players[0].hand.front().source->card_name == "Lightning Bolt" &&
               f.b.players[0].library.size() == 7,
           name, "Lightning Bolt is in hand");
}

void test_metamorphosis_fanatic(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Metamorphosis Fanatic";
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    f.b.players[0].library.clear();
    put_on_library_top(f.b, 0, f.get(name));
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].cards_drawn_this_turn = 0;
    report(engine_detail::draw_card(f.b, 0), name, "drawn");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const auto choice = optional_choice_for(f.b, 0);
    const int drawn = f.b.players[0].hand.empty() ? 0 : f.b.players[0].hand.front().id;
    report(choice && choice->cast_object_id == drawn, name, "miracle: the first card drawn this turn");
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    report(apply_game_action(f.b, {0, permitted_cast_action{drawn, 0, {}, std::nullopt, {}}}), name,
           "cast for its miracle cost {1}{B}");
    for (int i = 0; i < 10 && (!f.b.priority.stack.empty() || trigger_choice_player(f.b) >= 0); ++i) {
        if (trigger_choice_player(f.b) == 0) {
            target card;
            card.graveyard_id = bear;
            apply_game_action(f.b, {0, trigger_action{0, {card}}});
        } else if (!pass_pair(f.b)) {
            break;
        }
    }
    const int fanatic = f.first(0, name);
    const int returned = f.first(0, "Grizzly Bear");
    report(fanatic && f.has(fanatic, keyword::lifelink), name, "a 4/4 lifelink");
    report(returned && f.counters(returned, "lifelink") == 1 && f.has(returned, keyword::lifelink), name,
           "returns a creature card with a lifelink counter");
}

void run_cube_stage7x_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_batroc(deck, all);
    test_sicarian(deck, all);
    test_pest_infestation(deck, all);
    test_wrecking_crew(deck, all);
    test_bloodbraid_challenger(deck, all);
    test_zirda(deck, all);
    test_lutri(deck, all);
    test_lurrus(deck, all);
    test_hexdrinker(deck, all);
    test_kappa_cannoneer(deck, all);
    test_pinnacle_emissary(deck, all);
    test_pillage_the_bog(deck, all);
    test_metamorphosis_fanatic(deck, all);
}
