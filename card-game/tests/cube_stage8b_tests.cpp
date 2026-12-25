// Behaviour tests for the Stage 7 part 6 (lane Y) cube cards: rules-heavy cards.
#include "abilities.h"
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage8b_cards_with_tests = {
    "Oath of Druids", "Goblin Welder", "Doomsday",
    "Bolas's Citadel",
    "Magda, Brazen Outlaw",
    "Palantír of Orthanc",
    "Goryo's Vengeance",
    "Through the Breach",
    "Fallen Shinobi",
    "Iron Man, Titan of Innovation",
    "Otharri, Suns' Glory",
    "Malcolm, Alluring Scoundrel",
    "Fear of Missing Out",
    "Sunfall",
    "Winds of Abandon",
    "Kaito, Bane of Nightmares",
    "Sin, Spira's Punishment",
    "Emeritus of Ideation // Ancestral Recall",
    "Ocelot Pride",
    "Nadu, Winged Wisdom",
    "Summon: Good King Mog XII",
    "Badgermole Cub",
    "\"Name Sticker\" Goblin",
    "Etali, Primal Conqueror // Etali, Primal Sickness",
    "Karn, Scion of Urza",
    "Aang's Iceberg",
    "Aang, Swift Savior // Aang and La, Ocean's Fury",
    "Life // Death",
    "The Super Hero Civil War",
    "Hawkeye, Master Marksman",
    "Arena of Glory",
    "Gemstone Caverns",
    "Serra Paragon",
    "Norman Osborn // Green Goblin",
    "Wan Shi Tong, All-Knowing",
    "Emperor of Bones",
    "Cloak and Dagger, Entwined",
    "Black Widow, Super Spy",
    "Tamiyo, Collector of Tales",
    "Mister Fantastic",
    "Abhorrent Oculus",
    "Springheart Nantuko"};

namespace {
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    permanent* find(int id) { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
};

target card_target(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

bool answer(Battle& b, int player, bool yes) {
    const auto view = optional_choice_for(b, player);
    return view && choose_optional(b, player, view->request_id, yes);
}

void test_oath_of_druids(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Oath of Druids";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 1, 1)), name, "cast for {1}{G}");
    f.next_upkeep_of(1);
    report(f.b.priority.stack.empty() && !optional_choice_for(f.b, 1), name, "nobody has more creatures: no trigger");
    f.field(0, "Grizzly Bear");
    f.next_upkeep_of(0);
    report(!optional_choice_for(f.b, 0) && f.b.players[0].graveyard.empty(), name, "you have more: nothing in your upkeep");
    const int creature = put_on_library_top(f.b, 1, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 1, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 1, f.get("Forest"));
    CHECK(creature > 0);
    const std::size_t library = f.b.players[1].library.size();
    f.next_upkeep_of(1);
    report(optional_choice_player(f.b) == 1, name, "the opponent's upkeep: that player decides, not Oath's controller");
    report(answer(f.b, 1, true), name, "yes");
    resolve_pending(f.b);
    report(f.count(1, "Grizzly Bear") == 1 && f.b.players[1].graveyard.size() == 2 &&
               f.b.players[1].library.size() == library - 3,
           name, "the first creature card onto the battlefield, the other revealed cards into the graveyard");
    {   // Declined; and no longer legal as it resolves.
        fixture g(deck, all);
        g.field(0, name);
        g.field(0, "Grizzly Bear");
        g.next_upkeep_of(1);
        report(answer(g.b, 1, false) && g.b.players[1].graveyard.empty() && g.count(1, "Grizzly Bear") == 0, name,
               "no: nothing is revealed");
        fixture h(deck, all);
        h.field(0, name);
        const int bear = h.field(0, "Grizzly Bear");
        h.b.players[0].hand.clear();
        h.b.players[1].hand.clear();
        advance_to(h.b, turn_step::cleanup);
        advance_to(h.b, turn_step::upkeep);
        report(h.b.active_player == 1 && h.b.priority.stack.size() == 1, name, "the trigger waits on the stack");
        engine_detail::move_battlefield_to_graveyard(h.b, {bear});
        resolve_pending(h.b);
        report(!optional_choice_for(h.b, 1) && h.b.priority.stack.empty() && h.b.players[1].battlefield.empty(), name,
               "the target no longer has more creatures: nothing happens");
    }
    {   // No creature card in the library: every card is revealed.
        fixture g(deck, all);
        g.field(0, name);
        g.field(0, "Grizzly Bear");
        g.b.players[1].library.clear();
        put_on_library_top(g.b, 1, g.get("Forest"));
        put_on_library_top(g.b, 1, g.get("Forest"));
        g.b.players[0].hand.clear();
        g.b.players[1].hand.clear();
        advance_to(g.b, turn_step::cleanup);
        advance_to(g.b, turn_step::upkeep);
        resolve_pending(g.b);
        report(answer(g.b, 1, true) && g.b.players[1].library.empty() && g.b.players[1].graveyard.size() == 2, name,
               "no creature card: they all go to the graveyard");
    }
}

void test_goblin_welder(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Goblin Welder";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0)), name, "cast for {R}");
    const int welder = f.first(0, name);
    f.find(welder)->summoning_sick = false;
    const int lens = f.field(1, "Spinning Lens");
    const int mine = f.field(0, "Spinning Lens");
    const int card_id = add_to_graveyard(f.b, 1, f.get("Dormant Lantern"));
    report(!f.activate(0, welder, 1, {at(mine), card_target(card_id)}), name, "the card must be in that player's graveyard");
    report(!f.activate(0, welder, 1, {at(welder), card_target(card_id)}), name, "a creature isn't an artifact");
    const auto legal = legal_game_actions(f.b);
    int listed = 0;
    for (const auto& each : legal)
        if (const auto* action = std::get_if<activate_action>(&each.payload)) listed += action->object_id == welder;
    report(listed == 1, name, "one legal pair of targets is listed");
    report(f.activate(0, welder, 1, {at(lens), card_target(card_id)}), name, "{T}: an artifact and an artifact card");
    report(f.object(welder)->tapped, name, "tapped");
    resolve_pending(f.b);
    report(f.object(lens) == nullptr && f.first(1, "Dormant Lantern") != 0 && f.b.players[1].graveyard.size() == 1 &&
               f.b.players[1].graveyard.front().source->card_name == "Spinning Lens",
           name, "the two change places");
    {   // One target illegal: nothing at all.
        fixture g(deck, all);
        const int source = g.field(0, name);
        const int artifact = g.field(1, "Spinning Lens");
        const int gone = add_to_graveyard(g.b, 1, g.get("Dormant Lantern"));
        report(g.activate(0, source, 1, {at(artifact), card_target(gone)}), name, "activated");
        engine_detail::move_card(g.b, gone, {zone::exile});
        resolve_pending(g.b);
        report(g.object(artifact) != nullptr, name, "the card left the graveyard: the artifact isn't sacrificed");
    }
}

void test_doomsday(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Doomsday";
    fixture f(deck, all);
    f.b.players[0].life = 13;
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const int squire = put_on_library_top(f.b, 0, f.get("Lanky Sage"));
    const std::size_t cards = f.b.players[0].library.size() + f.b.players[0].graveyard.size();
    report(f.cast(name, pool_of(0, 0, 3, 0, 0, 0)), name, "cast for {B}{B}{B}");
    auto view = library_search_for(f.b, 0);
    report(view && view->options.size() == cards, name, "search the library and the graveyard");
    if (!view) return;
    report(!choose_library_card(f.b, 0, view->request_id, std::nullopt), name, "five cards: no stopping early");
    std::vector<int> picks{bolt, squire};
    for (const auto& option : view->options)
        if (picks.size() < 5 && option.object_id != bolt && option.object_id != squire) picks.push_back(option.object_id);
    for (std::size_t i = 0; i < picks.size(); ++i) {
        report(choose_library_card(f.b, 0, view->request_id, picks[i]), name, "a card picked");
        if (i == 0) report(!choose_library_card(f.b, 0, view->request_id, picks[0]), name, "each card once");
    }
    const auto& state = f.b.players[0];
    report(state.library.size() == 5 && state.library.back().source->card_name == "Lightning Bolt" &&
               state.library[3].source->card_name == "Lanky Sage",
           name, "the five on top in the order chosen");
    report(f.b.exile.size() == cards - 5, name, "the rest exiled");
    report(state.graveyard.size() == 1 && state.graveyard.front().source->card_name == name, name,
           "Doomsday itself goes to the graveyard");
    report(state.life == 6, name, "lose half your life, rounded up: 13 to 6");
}

void test_bolass_citadel(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Bolas's Citadel";
    fixture f(deck, all);
    const int early = put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    report(!cast_from_graveyard(f.b, 0, early, {player_target(1)}) && known_library_cards(f.b, 0, 0).empty(), name,
           "without it the top card can't be cast or seen");
    report(f.cast(name, pool_of(0, 0, 6, 0, 0, 0)), name, "cast for {3}{B}{B}{B}");
    report(known_library_cards(f.b, 0, 0) == std::vector<int>{early} && known_library_cards(f.b, 1, 0).empty(), name,
           "you may look at the top card; the opponent can't");
    f.b.players[0].life = 10;
    report(cast_from_graveyard(f.b, 0, early, {player_target(1)}), name, "a spell from the top of the library");
    report(f.b.players[0].life == 9, name, "for life equal to its mana value");
    resolve_pending(f.b);
    report(f.b.players[1].life == 17 && f.b.players[0].graveyard.size() == 1, name, "it resolves as usual");
    const int forest = put_on_library_top(f.b, 0, f.get("Forest"));
    const int second = f.b.players[0].library[f.b.players[0].library.size() - 2].id;
    report(!cast_from_graveyard(f.b, 0, second), name, "only the top card");
    report(cast_from_graveyard(f.b, 0, forest) && f.count(0, "Forest") == 1 && f.b.players[0].life == 9, name,
           "a land is played, for no life");
    const int another = put_on_library_top(f.b, 0, f.get("Forest"));
    report(!cast_from_graveyard(f.b, 0, another), name, "one land a turn");
    const int bear = put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].life = 1;
    report(!cast_from_graveyard(f.b, 0, bear), name, "life you don't have can't be paid");
    f.b.players[0].life = 2;
    bool listed = false;
    for (const auto& each : legal_game_actions(f.b))
        if (const auto* action = std::get_if<graveyard_cast_action>(&each.payload)) listed |= action->object_id == bear;
    report(listed, name, "listed as a legal action");
    {
        fixture g(deck, all);
        const int citadel = g.field(0, name);
        std::vector<int> food;
        for (int i = 0; i < 9; ++i) food.push_back(g.field(0, "Grizzly Bear"));
        g.field(0, "Forest");
        const auto offered = [&] {
            for (const auto& each : legal_game_actions(g.b))
                if (const auto* action = std::get_if<activate_action>(&each.payload))
                    if (action->object_id == citadel) return true;
            return false;
        };
        food.push_back(g.first(0, "Forest"));
        activation_payment payment;
        payment.choice.sacrifice_ids = food;
        report(!activate_ability(g.b, 0, citadel, 1, {}, payment), name, "a land isn't one of the ten");
        food.back() = citadel;   // it may be one of the ten
        payment.choice.sacrifice_ids = food;
        report(offered(), name, "ten nonland permanents: listed");
        report(activate_ability(g.b, 0, citadel, 1, {}, payment), name, "{T}, sacrifice ten nonland permanents");
        resolve_pending(g.b);
        report(g.b.players[1].life == 10 && g.b.players[0].battlefield.size() == 1, name, "the opponent loses 10 life");
    }
}

void test_magda(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Magda, Brazen Outlaw";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)), name, "cast for {1}{R}");
    const int magda = f.first(0, name);
    card dwarf = f.get("Grizzly Bear");
    dwarf.subtypes = {"Dwarf"};
    const auto dwarf_at = [&](Battle& b, int player) {
        put_in_hand(b, player, dwarf);
        const int id = b.players[player].hand.back().id;
        return *engine_detail::move_card(b, id, {zone::battlefield, player});
    };
    const int mine = dwarf_at(f.b, 0), theirs = dwarf_at(f.b, 1), bear = f.field(0, "Grizzly Bear");
    report(f.power(mine) == 3 && f.toughness(mine) == 2 && f.power(theirs) == 2 && f.power(bear) == 2 &&
               f.power(magda) == 2,
           name, "other Dwarves you control get +1/+0");
    engine_detail::tap_permanent(f.b, bear);
    engine_detail::tap_permanent(f.b, theirs);
    report(f.b.priority.pending.empty(), name, "not for another creature or an opponent's Dwarf");
    engine_detail::tap_permanent(f.b, mine);
    engine_detail::tap_permanent(f.b, mine);   // already tapped: it doesn't become tapped
    report(f.b.priority.pending.size() == 1, name, "once as a Dwarf you control becomes tapped");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 1, name, "a Treasure token");
    f.find(mine)->tapped = false;
    f.find(mine)->summoning_sick = false;
    f.find(magda)->summoning_sick = false;
    advance_to(f.b, turn_step::declare_attackers);
    report(declare_attackers(f.b, {f.index_of(0, magda), f.index_of(0, mine)}), name, "Magda and a Dwarf attack");
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 3, name, "attacking taps them: a Treasure for each");
    for (int i = 0; i < 2; ++i) f.field(0, "Treasure");
    put_on_library_top(f.b, 0, f.get("Spinning Lens"));
    std::vector<int> treasures;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Treasure") treasures.push_back(each.id);
    activation_payment payment;
    payment.choice.sacrifice_ids = {treasures.begin(), treasures.begin() + 4};
    report(!activate_ability(f.b, 0, magda, 2, {}, payment), name, "four Treasures aren't enough");
    payment.choice.sacrifice_ids = treasures;
    report(activate_ability(f.b, 0, magda, 2, {}, payment) && f.count(0, "Treasure") == 0, name, "sacrifice five Treasures");
    resolve_pending(f.b);
    const auto view = library_search_for(f.b, 0);
    report(view && !view->options.empty() &&
               std::all_of(view->options.begin(), view->options.end(),
                           [](const auto& each) { return each.name != "Forest" && each.name != "Grizzly Bear"; }),
           name, "an artifact or Dragon card");
    if (!view) return;
    report(choose_library_card(f.b, 0, view->request_id, view->options.front().object_id), name, "found");
    resolve_pending(f.b);
    report(f.count(0, "Spinning Lens") == 1, name, "onto the battlefield");
}

void test_palantir(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Palantír of Orthanc";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 3)), name, "cast for {3}");
    const int palantir = f.first(0, name);
    const auto end_step = [&] {
        advance_to(f.b, turn_step::end);
        if (trigger_choice_player(f.b) == 0) choose_trigger(f.b, 0, 0, {player_target(1)});
        resolve_pending(f.b);
        const auto look = library_look_for(f.b, 0);
        if (!look) return false;
        library_look_choice keep;
        for (const auto& each : look->cards) keep.top.push_back(each.object_id);
        return choose_library_look(f.b, 0, look->request_id, keep);
    };
    report(end_step(), name, "your end step: scry 2");
    report(f.object(palantir)->counter_count("influence") == 1, name, "an influence counter first");
    report(optional_choice_player(f.b) == 1, name, "the opponent is asked");
    const std::size_t hand = f.b.players[0].hand.size();
    report(answer(f.b, 1, true) && f.b.players[0].hand.size() == hand + 1 && f.b.players[0].graveyard.empty() &&
               f.b.players[1].life == 20,
           name, "yes: you draw a card");
    f.b.players[0].hand.clear();
    f.b.players[1].hand.clear();
    advance_to(f.b, turn_step::cleanup);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main2);
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    report(end_step(), name, "the next one");
    report(answer(f.b, 1, false), name, "no");
    report(f.b.players[0].graveyard.size() == 2 && f.b.players[1].life == 17, name,
           "mill two cards; that player loses 2 + 1 life");
}

void test_splice(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string goryo = "Goryo's Vengeance", breach = "Through the Breach";
    const auto put_creature = [](Battle& b, const std::string& name) {
        const auto view = hand_choice_for(b, 0);
        if (!view) return false;
        for (const auto& each : view->cards)
            if (each.name == name && each.eligible) return choose_hand_cards(b, 0, view->request_id, {each.object_id});
        return false;
    };
    {   // Each on its own.
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int legend = add_to_graveyard(f.b, 0, f.get("Magda, Brazen Outlaw"));
        report(!f.cast(goryo, pool_of(0, 0, 1, 0, 0, 1), {card_target(bear)}), goryo, "a legendary creature card only");
        f.b.players[0].hand.clear();
        report(f.cast(goryo, pool_of(0, 0, 1, 0, 0, 1), {card_target(legend)}), goryo, "cast for {1}{B}");
        resolve_pending(f.b);
        const int back = f.first(0, "Magda, Brazen Outlaw");
        report(back && current_has_keyword(f.b, *f.object(back), keyword::haste), goryo, "returned with haste");
        f.b.players[0].hand.clear();
        put_in_hand(f.b, 0, f.get("Ashen Hound"));
        report(f.cast(breach, pool_of(0, 0, 0, 1, 0, 4)), breach, "cast for {4}{R}");
        resolve_pending(f.b);
        report(put_creature(f.b, "Ashen Hound"), breach, "a creature card from your hand");
        resolve_pending(f.b);
        const int hound = f.first(0, "Ashen Hound");
        report(hound && current_has_keyword(f.b, *f.object(hound), keyword::haste), breach, "it gains haste");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Magda, Brazen Outlaw") == 0 && f.b.exile.size() == 1, goryo, "exiled at the next end step");
        report(f.count(0, "Ashen Hound") == 0, breach, "sacrificed at the next end step");
    }
    {   // Through the Breach spliced onto Goryo's Vengeance.
        fixture f(deck, all);
        const int legend = add_to_graveyard(f.b, 0, f.get("Magda, Brazen Outlaw"));
        const auto hand = set_hand(f.b, 0, {f.get(goryo), f.get(breach), f.get("Ashen Hound"), f.get("Lightning Bolt")});
        cost_choice choice;
        choice.splice_ids = {hand[1]};
        f.b.players[0].mana = pool_of(0, 0, 1, 2, 0, 2);
        report(!play_card(f.b, 0, 0, {card_target(legend)}, choice), breach, "the splice cost is paid too");
        f.b.players[0].mana = pool_of(0, 0, 1, 2, 0, 3);
        cost_choice wrong;
        wrong.splice_ids = {hand[3]};
        report(!play_card(f.b, 0, 0, {card_target(legend)}, wrong), breach, "only a card with splice");
        wrong.splice_ids = {hand[0]};
        report(!play_card(f.b, 0, 0, {card_target(legend)}, wrong), goryo, "not the spell itself");
        wrong.splice_ids = {hand[1], hand[1]};
        report(!play_card(f.b, 0, 0, {card_target(legend)}, wrong), breach, "each card once");
        bool listed = false;
        for (const auto& each : legal_game_actions(f.b))
            if (const auto* action = std::get_if<play_action>(&each.payload)) listed |= !action->choice.splice_ids.empty();
        report(listed, breach, "splicing is listed");
        report(play_card(f.b, 0, 0, {card_target(legend)}, choice), breach, "spliced onto an Arcane spell for {2}{R}{R}");
        report(f.b.players[0].hand.size() == 3 && known_hand_cards(f.b, 1) == std::vector<int>{hand[1]}, breach,
               "it stays in your hand, revealed");
        resolve_pending(f.b);
        report(f.first(0, "Magda, Brazen Outlaw") != 0, goryo, "the spell's own effect first");
        report(put_creature(f.b, "Ashen Hound"), breach, "then the added effect");
        resolve_pending(f.b);
        report(f.first(0, "Ashen Hound") != 0 && f.b.players[0].graveyard.size() == 1 &&
                   f.b.players[0].graveyard.front().source->effects.size() == f.get(goryo).effects.size(),
               goryo, "the card itself goes to the graveyard, without the added effects");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.b.exile.size() == 1 && f.b.exile.front().source->card_name == "Magda, Brazen Outlaw" &&
                   f.count(0, "Ashen Hound") == 0 && f.b.players[0].graveyard.size() == 2,
               breach, "one is exiled and the other sacrificed at the next end step");
    }
    {   // Goryo's Vengeance spliced: its target is chosen with the spell; the spell isn't an Arcane one otherwise.
        fixture f(deck, all);
        const int legend = add_to_graveyard(f.b, 0, f.get("Magda, Brazen Outlaw"));
        const auto hand = set_hand(f.b, 0, {f.get(breach), f.get(goryo), f.get("Lightning Bolt")});
        cost_choice choice;
        choice.splice_ids = {hand[1]};
        f.b.players[0].mana = pool_of(0, 0, 1, 2, 0, 6);
        report(!play_card(f.b, 0, 2, {player_target(1)}, choice), goryo, "Lightning Bolt isn't Arcane");
        report(!play_card(f.b, 0, 0, {}, choice), goryo, "the added effect needs its target");
        report(play_card(f.b, 0, 0, {card_target(legend)}, choice), goryo, "spliced for {2}{B}");
        resolve_pending(f.b);
        report(!hand_choice_for(f.b, 0), breach, "no creature card in hand: nothing to choose");
        report(f.first(0, "Magda, Brazen Outlaw") != 0, goryo, "the added effect follows");
        report(parse_game_action(format_game_action({0, play_action{hand[0], {}, choice}})).has_value(), goryo,
               "the choice survives as text");
    }
}

void test_fallen_shinobi(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fallen Shinobi";
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear"), blocked = f.field(0, "Grizzly Bear"), idle = f.field(0, "Grizzly Bear");
    const int blocker = f.field(1, "Grizzly Bear");
    f.b.players[0].hand.clear();
    f.b.players[1].hand.clear();
    put_in_hand(f.b, 0, f.get(name));
    const int card_id = f.b.players[0].hand.back().id;
    put_on_library_top(f.b, 1, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 1, f.get("Forest"));
    const auto ninjutsu = [&](int returned) {
        f.b.players[0].mana = pool_of(0, 1, 1, 0, 0, 2);
        activation_payment payment;
        payment.choice.return_ids = {returned};
        return activate_ability(f.b, 0, card_id, 1, {}, payment);
    };
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, bear), f.index_of(0, blocked)}));
    report(!ninjutsu(bear), name, "not before blockers are declared");
    f.b.players[0].mana = {};
    pass_pair(f.b);
    CHECK(f.b.step == turn_step::declare_blockers);
    CHECK(declare_blockers(f.b, {{f.index_of(1, blocker), blocked}}));
    report(!ninjutsu(blocked) && !ninjutsu(idle), name, "only an unblocked attacker");
    int listed = 0;
    for (const auto& each : legal_game_actions(f.b))
        if (const auto* action = std::get_if<activate_action>(&each.payload)) listed += action->object_id == card_id;
    report(listed == 1, name, "one way to use it is listed");
    report(ninjutsu(bear), name, "ninjutsu {2}{U}{B}: return an unblocked attacker");
    report(f.object(bear) == nullptr && f.b.players[0].hand.size() == 2 && f.count(0, name) == 0, name,
           "the cost is paid; the card stays in hand until it resolves");
    resolve_pending(f.b);
    const int ninja = f.first(0, name);
    report(ninja && f.object(ninja)->tapped && f.object(ninja)->attacking && !f.object(ninja)->blocked, name,
           "onto the battlefield tapped and attacking");
    f.b.players[0].mana = {};
    for (int i = 0; i < 6 && f.b.players[1].life == 20; ++i) {
        if (!pending_combat_damage(f.b).empty()) assign_default_damage(f.b);
        else if (!pass_pair(f.b)) break;
    }
    report(f.b.players[1].life == 15, name, "it deals its 5 combat damage");
    resolve_pending(f.b);
    report(f.b.exile.size() == 2, name, "that player exiles the top two cards");
    int bolt = 0;
    for (const auto& each : f.b.exile)
        if (each.source->card_name == "Lightning Bolt") bolt = each.id;
    report(cast_with_permission(f.b, 0, bolt, {player_target(1)}), name, "played without paying its mana cost");
    resolve_pending(f.b);
    report(f.b.players[1].life == 12, name, "the free spell resolves");
}

void test_iron_man(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Iron Man, Titan of Innovation";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 1, 0, 1, 0, 3)), name, "cast for {3}{U}{R}");
    const int iron = f.first(0, name);
    put_on_library_top(f.b, 0, f.get("Sol Ring"));            // mana value 1
    put_on_library_top(f.b, 0, f.get("Mishra's Bauble"));     // 0
    put_on_library_top(f.b, 0, f.get("Palantír of Orthanc")); // 3
    f.b.players[0].hand.clear();
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, iron)}));
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 1, name, "attacking: a Treasure token");
    report(answer(f.b, 0, true), name, "you may sacrifice");
    if (const auto view = permanent_choice_for(f.b, 0)) choose_permanents(f.b, 0, view->request_id, {f.first(0, "Treasure")});
    report(f.count(0, "Treasure") == 0, name, "a noncreature artifact (the Treasure)");
    const auto view = library_search_for(f.b, 0);
    report(view && view->options.size() == 1 && view->options.front().name == "Sol Ring", name,
           "only artifact cards with mana value 0 + 1");
    if (!view || view->options.empty()) return;
    report(choose_library_card(f.b, 0, view->request_id, view->options.front().object_id), name, "found");
    const int ring = f.first(0, "Sol Ring");
    report(ring && f.object(ring)->tapped, name, "onto the battlefield tapped");
    fixture g(deck, all);
    const int other = g.field(0, name);
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(0, other)}));
    resolve_pending(g.b);
    report(answer(g.b, 0, false) && !library_search_for(g.b, 0) && g.count(0, "Treasure") == 1, name,
           "nothing sacrificed: no search");
}

void test_otharri(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Otharri, Suns' Glory";
    fixture f(deck, all);
    const int bird = f.field(0, name);
    f.b.players[0].experience = 1;
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, bird)}));
    resolve_pending(f.b);
    report(f.b.players[0].experience == 2 && f.count(0, "Rebel") == 2, name,
           "attacking: an experience counter, then a Rebel for each");
    const int rebel = f.first(0, "Rebel");
    report(rebel && f.object(rebel)->tapped && f.object(rebel)->attacking && f.power(rebel) == 2, name,
           "2/2 Rebels, tapped and attacking");

    fixture g(deck, all);
    g.b.players[0].hand.clear();
    const int card_id = add_to_graveyard(g.b, 0, g.get(name));
    const int token = g.field(0, "Rebel"), bear = g.field(0, "Grizzly Bear");
    const auto use = [&](std::vector<int> tapped) {
        g.b.players[0].mana = pool_of(1, 0, 0, 1, 0, 2);
        activation_payment payment;
        payment.choice.tap_ids = std::move(tapped);
        return activate_ability(g.b, 0, card_id, 2, {}, payment);
    };
    report(!use({}) && !use({bear}), name, "the cost taps a Rebel");
    int listed = 0;
    for (const auto& each : legal_game_actions(g.b))
        if (const auto* action = std::get_if<activate_action>(&each.payload)) listed += action->object_id == card_id;
    report(listed == 1, name, "one way to use it is listed");
    report(use({token}) && g.object(token)->tapped && g.b.players[0].graveyard.size() == 1, name,
           "{2}{R}{W}, tap a Rebel; the card stays in the graveyard");
    resolve_pending(g.b);
    const int back = g.first(0, name);
    report(back && g.object(back)->tapped && g.b.players[0].graveyard.empty(), name, "it returns tapped");
    if (back) report(!use({token}), name, "only from the graveyard");
}

// Malcolm hits with `counters` chorus counters on it and Lightning Bolt is discarded.
void malcolm_hits(fixture& f, int counters) {
    const int malcolm = f.field(0, "Malcolm, Alluring Scoundrel");
    if (counters > 0) find_permanent(f.b, malcolm)->counters["chorus"] = counters;
    const auto hand = set_hand(f.b, 0, {f.get("Lightning Bolt")});
    put_on_library_top(f.b, 0, f.get("Forest"));
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, malcolm)}));
    for (int i = 0; i < 8 && f.b.players[1].life == 20; ++i) {
        if (!pending_combat_damage(f.b).empty()) assign_default_damage(f.b);
        else if (f.b.step == turn_step::declare_blockers && !f.b.combat_declared) CHECK(declare_blockers(f.b, {}));
        else if (!pass_pair(f.b)) break;
    }
    resolve_pending(f.b);
    const auto view = hand_choice_for(f.b, 0);
    CHECK(view.has_value());
    if (view) CHECK(choose_hand_cards(f.b, 0, view->request_id, {hand.front()}));
}

void test_malcolm(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Malcolm, Alluring Scoundrel";
    {
        fixture f(deck, all);
        malcolm_hits(f, 0);
        report(f.object(f.first(0, name))->counter_count("chorus") == 1 && f.b.players[0].hand.size() == 1 &&
                   f.b.players[0].graveyard.size() == 1 && !optional_choice_for(f.b, 0),
               name, "a chorus counter, draw and discard; no free spell before the fourth counter");
    }
    fixture f(deck, all);
    malcolm_hits(f, 3);
    const auto view = optional_choice_for(f.b, 0);
    report(view && view->cast_object_id > 0, name, "with four counters: you may cast the discarded card");
    if (!view) return;
    const int life = f.b.players[1].life;
    report(cast_during_resolution(f.b, 0, view->cast_object_id, {player_target(1)}), name, "for free");
    resolve_pending(f.b);
    report(f.b.players[1].life == life - 3, name, "the spell resolves");
    fixture g(deck, all);
    malcolm_hits(g, 3);
    report(answer(g.b, 0, false) && g.b.players[0].graveyard.size() == 1 && g.b.cast_permissions.empty(), name,
           "declined: it stays in the graveyard");
}

void test_fear_of_missing_out(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fear of Missing Out";
    {
        fixture f(deck, all);
        const auto hand = set_hand(f.b, 0, {f.get("Lightning Bolt")});
        put_on_library_top(f.b, 0, f.get("Forest"));
        report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)), name, "cast for {1}{R}");
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == 1 && f.b.players[0].hand.front().source->card_name == "Forest" &&
                   f.b.players[0].graveyard.size() == 1,
               name, "entering: discard a card, then draw a card");
    }
    const auto finish_combat = [](fixture& f) {
        for (int i = 0; i < 12 && f.b.step != turn_step::begin_combat && f.b.step != turn_step::main2; ++i) {
            if (!pending_combat_damage(f.b).empty()) assign_default_damage(f.b);
            else if (f.b.step == turn_step::declare_blockers && !f.b.combat_declared) CHECK(declare_blockers(f.b, {}));
            else if (!pass_pair(f.b)) break;
        }
    };
    const auto attack = [](fixture& f, int id) {
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, id)}));
        const int trigger = trigger_choice_player(f.b);
        if (trigger >= 0) CHECK(choose_trigger(f.b, trigger, 0, {target{0, f.index_of(0, id)}}));
        resolve_pending(f.b);
    };
    {   // No delirium: an ordinary attack.
        fixture f(deck, all);
        const int fear = f.field(0, name);
        attack(f, fear);
        report(f.object(fear)->tapped, name, "without delirium it doesn't trigger");
        finish_combat(f);
        report(f.b.step == turn_step::main2, name, "... and there is one combat phase");
    }
    fixture f(deck, all);
    for (const char* each : {"Lightning Bolt", "Forest", "Grizzly Bear", "Sol Ring"}) add_to_graveyard(f.b, 0, f.get(each));
    const int fear = f.field(0, name);
    attack(f, fear);
    report(!f.object(fear)->tapped && f.object(fear)->attacking, name, "delirium: untap target creature");
    finish_combat(f);
    report(f.b.step == turn_step::begin_combat && !f.object(fear)->attacking && f.b.players[1].life == 18, name,
           "an additional combat phase follows this one");
    attack(f, fear);
    report(f.object(fear)->tapped, name, "the second attack of the turn doesn't trigger");
    finish_combat(f);
    report(f.b.step == turn_step::main2 && f.b.players[1].life == 16, name, "then the main phase");
}

void test_sunfall(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sunfall";
    fixture f(deck, all);
    f.field(0, "Grizzly Bear");
    f.field(1, "Grizzly Bear");
    f.field(1, "Fear of Missing Out");
    f.field(1, "Sol Ring");
    report(f.cast(name, pool_of(2, 0, 0, 0, 0, 3)), name, "cast for {3}{W}{W}");
    report(f.b.exile.size() == 3 && f.b.players[1].battlefield.size() == 1, name, "exiles every creature");
    const int token = f.first(0, "Incubator");
    report(token && f.counters(token, "+1/+1") == 3 && !current_has_type(f.b, *f.object(token), card_type::creature), name,
           "an Incubator with a +1/+1 counter for each");
    if (!token) return;
    report(f.activate(0, token, 1, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "{2}: transform");
    resolve_pending(f.b);
    report(f.object(token) && current_has_type(f.b, *f.object(token), card_type::creature) && f.power(token) == 3 &&
               f.toughness(token) == 3 && f.object(token)->source->token,
           name, "a 0/0 Phyrexian artifact creature token with the counters: 3/3");
    engine_detail::move_card(f.b, token, {zone::hand});
    check_state_based_actions(f.b);
    report(f.first(0, "Incubator") == 0 && std::none_of(f.b.players[0].hand.begin(), f.b.players[0].hand.end(),
                                                         [](const card_instance& each) { return each.source->token; }),
           name, "a token that leaves the battlefield ceases to exist");
    fixture g(deck, all);
    report(g.cast(name, pool_of(2, 0, 0, 0, 0, 3)) && g.first(0, "Incubator") && g.counters(g.first(0, "Incubator"), "+1/+1") == 0,
           name, "nothing exiled: an Incubator without counters");
}

void test_winds_of_abandon(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Winds of Abandon";
    const auto find_land = [](fixture& f, int player) {
        const auto view = library_search_for(f.b, player);
        return view && !view->options.empty() &&
               choose_library_card(f.b, player, view->request_id, view->options.front().object_id);
    };
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear"), theirs = f.field(1, "Grizzly Bear"), other = f.field(1, "Grizzly Bear");
    put_on_library_top(f.b, 1, f.get("Forest"));
    put_on_library_top(f.b, 1, f.get("Forest"));
    report(!f.start(0, name, pool_of(1, 0, 0, 0, 0, 1), {at(mine)}), name, "not your own creature");
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 1), {at(theirs)}), name, "cast for {1}{W}");
    report(!f.object(theirs) && f.object(other), name, "exiles the target");
    report(find_land(f, 1) && !library_search_for(f.b, 1), name, "its controller searches for one basic land");
    report(f.b.players[1].battlefield.back().tapped &&
               f.b.players[1].battlefield.back().source->has_type(card_type::land), name, "put onto the battlefield tapped");

    fixture g(deck, all);
    const int own = g.field(0, "Grizzly Bear");
    g.field(1, "Grizzly Bear");
    g.field(1, "Grizzly Bear");
    for (int i = 0; i < 3; ++i) put_on_library_top(g.b, 1, g.get("Forest"));
    const int index = put_in_hand(g.b, 0, g.get(name));
    const int id = g.b.players[0].hand[index].id;
    g.b.players[0].mana = pool_of(2, 0, 0, 0, 0, 4);
    int overloads = 0;
    for (const auto& each : legal_game_actions(g.b))
        if (const auto* action = std::get_if<play_action>(&each.payload))
            overloads += action->object_id == id && action->choice.option == 1;
    report(overloads == 1, name, "the overload is listed once, without targets");
    cost_choice choice;
    choice.option = 1;
    report(play_card(g.b, 0, index, {}, choice), name, "overload {4}{W}{W}, without a target");
    resolve_pending(g.b);
    report(g.object(own) && g.count(1, "Grizzly Bear") == 0, name, "exiles each creature you don't control");
    report(find_land(g, 1) && find_land(g, 1) && !library_search_for(g.b, 1), name, "a basic land for each");
    report(g.count(1, "Forest") == 2 && g.b.players[0].graveyard.size() == 1 &&
               !g.b.players[0].graveyard.front().source->overloaded,
           name, "two lands; the card itself goes to the graveyard");
}

void test_kaito(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Kaito, Bane of Nightmares";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 1, 1, 0, 0, 2)), name, "cast for {2}{U}{B}");
    const int kaito = f.first(0, name);
    const auto is = [&](card_type type) { return current_has_type(f.b, *f.object(kaito), type); };
    report(f.counters(kaito, "loyalty") == 4, name, "enters with 4 loyalty");
    report(is(card_type::creature) && !is(card_type::planeswalker) && f.power(kaito) == 3 && f.toughness(kaito) == 4 &&
               current_has_subtype(f.b, *f.object(kaito), "Ninja") && current_has_keyword(f.b, *f.object(kaito), keyword::hexproof),
           name, "your turn: a 3/4 Ninja creature with hexproof");
    report(f.activate(0, kaito, 2, {}), name, "+1 while he is a creature");
    resolve_pending(f.b);
    report(f.counters(kaito, "loyalty") == 5 && f.power(kaito) == 4 && f.toughness(kaito) == 5, name,
           "an emblem: Ninjas you control get +1/+1");
    f.next_upkeep_of(1);
    report(is(card_type::planeswalker) && !is(card_type::creature) &&
               !current_has_keyword(f.b, *f.object(kaito), keyword::hexproof),
           name, "the opponent's turn: a planeswalker");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(is(card_type::creature) && f.power(kaito) == 4, name, "your next turn: a creature again");
    f.b.players[1].lost_life_this_turn = false;
    const std::size_t hand = f.hand(0);
    const auto look = [&] {
        const auto view = library_look_for(f.b, 0);
        CHECK(view.has_value());
        library_look_choice choice;
        if (view)
            for (const auto& each : view->cards) choice.graveyard.push_back(each.object_id);
        if (view) CHECK(choose_library_look(f.b, 0, view->request_id, choice));
        resolve_pending(f.b);
    };
    lose_life(f.b.players[1], 1);
    report(f.activate(0, kaito, 3, {}), name, "0: surveil 2");
    resolve_pending(f.b);
    look();
    report(f.hand(0) == hand + 1, name, "an opponent lost life this turn: draw a card");

    fixture g(deck, all);
    const int walker = g.field(0, name);
    g.find(walker)->counters["loyalty"] = 2;
    const int bear = g.field(1, "Grizzly Bear");
    report(g.activate(0, walker, 4, {at(bear)}), name, "-2: tap target creature");
    resolve_pending(g.b);
    report(g.object(bear)->tapped && g.counters(bear, "stun") == 2, name, "with two stun counters");
    report(!g.object(walker), name, "without loyalty he is a planeswalker again, and dies");

    fixture h(deck, all);
    const int attacker = h.field(0, "Grizzly Bear");
    h.b.players[0].hand.clear();
    put_in_hand(h.b, 0, h.get(name));
    const int card_id = h.b.players[0].hand.back().id;
    advance_to(h.b, turn_step::declare_attackers);
    CHECK(declare_attackers(h.b, {h.index_of(0, attacker)}));
    pass_pair(h.b);
    CHECK(declare_blockers(h.b, {}));
    h.b.players[0].mana = pool_of(0, 1, 1, 0, 0, 1);
    activation_payment payment;
    payment.choice.return_ids = {attacker};
    report(activate_ability(h.b, 0, card_id, 1, {}, payment), name, "ninjutsu {1}{U}{B}");
    resolve_pending(h.b);
    const int ninja = h.first(0, name);
    report(ninja && h.object(ninja)->attacking && h.object(ninja)->tapped && h.counters(ninja, "loyalty") == 4, name,
           "he enters tapped and attacking");
}

void test_sin(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sin, Spira's Punishment";
    fixture f(deck, all);
    add_to_graveyard(f.b, 0, f.get("Forest"));
    add_to_graveyard(f.b, 0, f.get("Forest"));
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const std::size_t exile = f.b.exile.size();
    report(f.cast(name, pool_of(0, 1, 1, 0, 1, 4)), name, "cast for {4}{B}{G}{U}");
    resolve_pending(f.b);
    report(f.count(0, "Forest") == 2 && f.b.exile.size() == exile + 2 && f.b.players[0].graveyard.size() == 1, name,
           "each exiled land repeats the process; the instant stays in the graveyard");
    const int forest = f.first(0, "Forest");
    report(forest && f.object(forest)->tapped && f.object(forest)->source->token, name, "the copies are tapped tokens");

    fixture g(deck, all);
    const int sin = g.field(0, name);
    add_to_graveyard(g.b, 0, g.get("Grizzly Bear"));
    add_to_graveyard(g.b, 0, g.get("Grizzly Bear"));
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(0, sin)}));
    resolve_pending(g.b);
    report(g.count(0, "Grizzly Bear") == 1 && g.b.players[0].graveyard.size() == 1, name,
           "attacks: one creature card, and no repeat");
}

void test_emeritus_of_ideation(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emeritus of Ideation";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 2, 0, 0, 0, 3)), name, "cast for {3}{U}{U}");
    const int emeritus = f.first(0, name);
    report(emeritus && f.object(emeritus)->prepared, name, "enters prepared");
    const std::size_t hand = f.hand(0);
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
    report(apply_game_action(f.b, {0, prepared_cast_action{emeritus, {player_target(0)}}}), name, "cast Ancestral Recall for {U}");
    resolve_pending(f.b);
    report(f.hand(0) == hand + 3 && !f.object(emeritus)->prepared, name, "draw three cards; no longer prepared");
    const auto attack = [&](int cards) {
        fixture g(deck, all);
        const int id = g.field(0, name);
        for (int i = 0; i < cards; ++i) add_to_graveyard(g.b, 0, g.get("Forest"));
        advance_to(g.b, turn_step::declare_attackers);
        CHECK(declare_attackers(g.b, {g.index_of(0, id)}));
        resolve_pending(g.b);
        return std::pair<Battle, int>{g.b, id};
    };
    {
        auto [b, id] = attack(7);
        report(!optional_choice_for(b, 0) && !find_permanent(b, id)->prepared && b.players[0].graveyard.size() == 7, name,
               "attacks with seven cards in the graveyard: nothing to exile");
    }
    {
        auto [b, id] = attack(8);
        report(answer(b, 0, false) && b.players[0].graveyard.size() == 8 && !find_permanent(b, id)->prepared, name, "no: nothing");
    }
    {
        auto [b, id] = attack(8);
        report(answer(b, 0, true), name, "eight cards: yes");
        resolve_pending(b);
        report(b.players[0].graveyard.empty() && find_permanent(b, id)->prepared, name, "they are exiled, and it is prepared");
    }
    {
        auto [b, id] = attack(10);
        report(answer(b, 0, true), name, "ten cards: yes");
        const int kept = b.players[0].graveyard.front().id;
        int picks = 0;
        for (; picks < 20 && event_choice_player(b) == 0; ++picks) {
            const auto view = event_choice_for(b, 0);
            if (!view || !choose_game_event(b, 0, view->id, static_cast<int>(view->options.size()) - 1)) break;
        }
        resolve_pending(b);
        report(picks == 8 && b.players[0].graveyard.size() == 2 && b.players[0].graveyard.front().id == kept &&
                   find_permanent(b, id)->prepared,
               name, "you pick the eight");
    }
}

void test_ocelot_pride(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ocelot Pride";
    fixture f(deck, all);
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0)), name, "cast for {W}");
    const int pride = f.first(0, name);
    report(pride && current_has_keyword(f.b, *f.object(pride), keyword::lifelink) &&
               current_has_keyword(f.b, *f.object(pride), keyword::first_strike),
           name, "first strike, lifelink");
    const auto end_step = [&](int permanents, bool life) {
        fixture g(deck, all);
        g.b.players[0].hand.clear();
        g.field(0, name);
        while (static_cast<int>(g.b.players[0].battlefield.size()) < permanents) g.field(0, "Forest");
        advance_to(g.b, turn_step::main2);
        if (life) gain_life(g.b.players[0], 1);
        advance_to(g.b, turn_step::end);
        resolve_pending(g.b);
        return std::pair<int, bool>{g.count(0, "White Cat"), g.b.players[0].city_blessing};
    };
    report(end_step(3, false).first == 0, name, "no life gained: no Cat");
    report(end_step(3, true) == std::pair<int, bool>{1, false}, name, "life gained: a Cat");
    report(end_step(9, true) == std::pair<int, bool>{2, true}, name,
           "the Cat is the tenth permanent: the city's blessing, and a copy of the Cat");
    fixture g(deck, all);
    g.field(0, name);
    for (int i = 0; i < 9; ++i) g.field(0, "Forest");
    check_state_based_actions(g.b);
    g.b.players[0].battlefield.resize(1);
    check_state_based_actions(g.b);
    report(g.b.players[0].city_blessing && !g.b.players[1].city_blessing, name, "the blessing lasts for the rest of the game");
}

void test_nadu(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Nadu, Winged Wisdom";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 1, 0, 0, 1, 1)), name, "cast for {1}{G}{U}");
    const int nadu = f.first(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    const auto bolt = [&](int id) {
        const bool cast = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(id)}) != 0;
        return cast;
    };
    const std::size_t library = f.b.players[0].library.size();
    const std::size_t hand = f.hand(0);
    report(bolt(nadu) && bolt(nadu) && bolt(nadu), name, "Nadu becomes a target three times");
    resolve_pending(f.b);
    report(f.count(0, "Forest") == 1 && f.hand(0) == hand + 1 && f.b.players[0].library.size() == library - 2, name,
           "twice only: a land onto the battlefield, another card into your hand");
    fixture g(deck, all);
    g.field(0, name);
    const int first = g.field(0, "Grizzly Bear");
    const int second = g.field(0, "Grizzly Bear");
    const int other = g.field(1, "Grizzly Bear");
    for (int i = 0; i < 4; ++i) put_on_library_top(g.b, 0, g.get("Forest"));
    for (int id : {first, second, other}) {
        CHECK(g.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(id)}) != 0);
        resolve_pending(g.b);
    }
    report(g.count(0, "Forest") == 2, name, "each creature you control has the ability; the opponent's don't");
    CHECK(bear > 0 && theirs > 0);
}

void test_good_king_mog(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Summon: Good King Mog XII";
    fixture f(deck, all);
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 4)), name, "cast for {4}{W}");
    resolve_pending(f.b);
    const int mog = f.first(0, name);
    report(f.count(0, "Moogle") == 2 && f.power(mog) == 4, name, "I: two Moogles");
    const auto bolt = [&] {
        const bool cast = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}) != 0;
        resolve_pending(f.b);
        const auto view = event_choice_for(f.b, 0);
        if (view) CHECK(choose_game_event(f.b, 0, view->id, 0));
        resolve_pending(f.b);
        return cast;
    };
    report(bolt() && f.count(0, "Moogle") == 2, name, "a noncreature spell before chapter II: nothing");
    const auto next_main = [&] {
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
    };
    next_main();
    report(f.counters(mog, "lore") == 2 && bolt() && f.count(0, "Moogle") == 3, name, "II: a noncreature spell copies a Moogle");
    next_main();
    report(bolt() && bolt() && f.count(0, "Moogle") == 5, name, "III: each noncreature spell that turn");
    next_main();
    const int moogle = f.first(0, "Moogle");
    report(f.power(moogle) == 3 && f.toughness(moogle) == 4, name, "IV: two +1/+1 counters on each other Moogle");
    report(!f.object(mog), name, "sacrificed after IV");
}

void test_badgermole_cub(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Badgermole Cub";
    const auto earthbent = [&](fixture& f) {
        const int land = f.field(0, "Forest");
        CHECK(f.start(0, name, pool_of(0, 0, 0, 0, 1, 1), {}) != 0);
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(f.b) == 0) {
                target chosen{0, f.index_of(0, land)};
                CHECK(choose_trigger(f.b, 0, 0, {chosen}));
            }
            if (!f.b.priority.stack.empty()) pass_pair(f.b);
        }
        return land;
    };
    fixture f(deck, all);
    const int land = earthbent(f);
    report(f.object(land) && current_has_type(f.b, *f.object(land), card_type::creature) &&
               current_has_type(f.b, *f.object(land), card_type::land) && f.power(land) == 1 && f.toughness(land) == 1 &&
               current_has_keyword(f.b, *f.object(land), keyword::haste),
           name, "earthbend 1: the land is a 0/0 creature with haste and a +1/+1 counter, still a land");
    engine_detail::grant_priority(f.b, 0);
    f.b.players[0].mana = {};
    CHECK(activate_mana_ability(f.b, 0, land, 0));
    report(f.b.players[0].mana.green == 2, name, "tapping a creature for mana adds an additional {G}");
    const int plain = f.field(0, "Forest");
    f.b.players[0].mana = {};
    CHECK(activate_mana_ability(f.b, 0, plain, 0));
    report(f.b.players[0].mana.green == 1, name, "but not a land that isn't a creature");
    engine_detail::move_card(f.b, land, {zone::graveyard});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    int back = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Forest" && each.id != plain) back = each.id;
    report(back != 0 && f.object(back)->tapped && !current_has_type(f.b, *f.object(back), card_type::creature), name,
           "it died: it returns tapped, no longer a creature");
    fixture g(deck, all);
    const int other = earthbent(g);
    engine_detail::move_card(g.b, other, {zone::exile});
    engine_detail::grant_priority(g.b, 0);
    resolve_pending(g.b);
    report(g.count(0, "Forest") == 1 && g.object(g.first(0, "Forest"))->tapped, name, "exiled: it returns as well");
    fixture h(deck, all);
    const int third = earthbent(h);
    engine_detail::move_card(h.b, third, {zone::hand});
    engine_detail::grant_priority(h.b, 0);
    resolve_pending(h.b);
    report(h.count(0, "Forest") == 0, name, "returned to hand: it stays there");
}

void test_name_sticker_goblin(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "\"Name Sticker\" Goblin";
    fixture f(deck, all);
    bool in_range = true;
    int seen = 0;
    for (int i = 0; i < 10; ++i) {
        CHECK(f.cast(name, pool_of(0, 0, 0, 1, 0, 2)));
        resolve_pending(f.b);
        const int red = f.b.players[0].mana.red;
        in_range = in_range && (i < 9 ? red >= 4 && red <= 6 : true);
        if (red > 0) ++seen;
        f.b.players[0].mana = {};
    }
    report(in_range, name, "enters from the stack: four, five or six {R}");
    report(seen == 9, name, "with ten of them there is no roll");
}

void test_etali(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Etali, Primal Conqueror";
    fixture f(deck, all);
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 1, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 1, f.get("Forest"));
    put_on_library_top(f.b, 1, f.get("Forest"));
    const std::size_t mine = f.b.players[0].library.size();
    const std::size_t theirs = f.b.players[1].library.size();
    report(f.cast(name, pool_of(0, 0, 0, 2, 0, 5)), name, "cast for {5}{R}{R}");
    resolve_pending(f.b);
    report(f.b.players[0].library.size() == mine - 2 && f.b.players[1].library.size() == theirs - 3, name,
           "each player exiles down to a nonland card");
    const auto cast_offered = [&](std::vector<target> targets) {
        const auto view = optional_choice_for(f.b, 0);
        return view && view->cast_object_id > 0 &&
               cast_during_resolution(f.b, 0, view->cast_object_id, targets);
    };
    // In the order they choose: the opponent's Grizzly Bear, then their own Sol Ring.
    const auto order = event_choice_for(f.b, 0);
    report(order && order->options.size() == 3, name, "asks which to cast first, or neither");
    if (order) CHECK(choose_game_event(f.b, 0, order->id, 2));
    const auto asked = optional_choice_for(f.b, 0);
    report(asked && asked->action.find("Grizzly Bear") != std::string::npos, name, "the card chosen comes first");
    report(cast_offered({}) && cast_offered({}), name, "you may cast both, the opponent's too");
    resolve_pending(f.b);
    report(f.count(0, "Sol Ring") == 1 && f.count(0, "Grizzly Bear") == 1, name, "both under your control");
    const int etali = f.first(0, name);
    report(f.activate(0, etali, 2, {}, pool_of(0, 0, 0, 0, 1, 9)), name, "{9}{G/P}: transform");
    resolve_pending(f.b);
    report(f.power(etali) == 11 && current_has_keyword(f.b, *f.object(etali), keyword::indestructible), name,
           "Etali, Primal Sickness: 11/11 indestructible");
    f.b.players[1].life = 40;
    f.b.players[1].battlefield.clear();
    f.find(etali)->summoning_sick = false;
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, etali)}));
    for (int i = 0; i < 8 && f.b.players[1].life == 40; ++i) {
        if (f.b.step == turn_step::declare_blockers && !f.b.combat_declared) CHECK(declare_blockers(f.b, {}));
        else pass_pair(f.b);
    }
    resolve_pending(f.b);
    report(f.b.players[1].poison == 11 && f.b.step == turn_step::game_over, name, "11 poison counters: that player loses");
}

void test_karn_scion(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Karn, Scion of Urza";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 4)), name, "cast for {4}");
    const int karn = f.first(0, name);
    f.b.players[0].hand.clear();
    const int bear = put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    const int ring = put_on_library_top(f.b, 0, f.get("Sol Ring"));
    CHECK(bear > 0 && ring > 0);
    report(f.activate(0, karn, 1, {}), name, "+1");
    resolve_pending(f.b);
    const auto view = event_choice_for(f.b, 1);
    report(event_choice_player(f.b) == 1 && view && view->options.size() == 2, name, "the opponent chooses one of the two");
    if (view) CHECK(choose_game_event(f.b, 1, view->id, view->options[0].source_id == bear ? 0 : 1));
    resolve_pending(f.b);
    report(f.hand(0) == 1 && f.b.players[0].hand.front().source->card_name == "Grizzly Bear" && f.b.exile.size() == 1, name,
           "that card into your hand, the other exiled");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    f.b.players[0].hand.clear();
    report(f.activate(0, karn, 2, {}), name, "-1");
    resolve_pending(f.b);
    report(f.hand(0) == 1 && f.b.players[0].hand.front().source->card_name == "Sol Ring" && f.b.exile.empty(), name,
           "the card with a silver counter returns to your hand");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.activate(0, karn, 3, {}), name, "-2");
    resolve_pending(f.b);
    const int construct = f.first(0, "Artifact Construct");
    report(construct && f.power(construct) == 1, name, "a Construct that counts itself");
}

void test_aangs_iceberg(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Aang's Iceberg";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int own = f.field(0, "Grizzly Bear");
    const int ring = f.field(0, "Sol Ring");
    const int land = f.field(0, "Forest");
    CHECK(f.start(0, name, pool_of(1, 0, 0, 0, 0, 2)) != 0);
    pass_pair(f.b);
    CHECK(trigger_choice_player(f.b) == 0 && choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}}));
    resolve_pending(f.b);
    report(!f.object(bear) && f.b.exile.size() == 1, name, "enters: exile another nonland permanent");
    const int iceberg = f.first(0, name);
    const auto use = [&](std::vector<int> tapped, int mana) {
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, mana);
        activation_payment payment;
        payment.choice.tap_ids = std::move(tapped);
        return activate_ability(f.b, 0, iceberg, 2, {}, payment);
    };
    report(!use({land}, 2), name, "waterbend: a land can't help");
    report(!use({own, own}, 1), name, "nor one creature twice");
    report(!use({own}, 1), name, "each pays for {1} only");
    report(use({own, ring}, 1) && f.object(own)->tapped && f.object(ring)->tapped, name,
           "waterbend {3}: a creature, an artifact and one mana");
    resolve_pending(f.b);
    report(!f.object(iceberg) && f.count(1, "Grizzly Bear") == 1, name, "sacrificed: the exiled permanent returns");
    report(library_look_for(f.b, 0).has_value(), name, "then scry 2");
    fixture g(deck, all);
    const int other = g.field(0, name);
    engine_detail::grant_priority(g.b, 0);
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    report(activate_ability(g.b, 0, other, 2, {}, {}), name, "or all mana");
}

void test_aang(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Aang, Swift Savior";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(f.start(0, name, pool_of(1, 1, 0, 0, 0, 1)) != 0);
    pass_pair(f.b);
    CHECK(trigger_choice_player(f.b) == 0);
    report(choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}}, {}, {1}), name, "enters: airbend a creature");
    resolve_pending(f.b);
    report(!f.object(bear) && f.b.exile.size() == 1, name, "it is exiled");
    const int exiled = f.b.exile.empty() ? 0 : f.b.exile.front().id;
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    const auto options = temporary_cast_options(f.b, 1, exiled);
    report(options.size() == 1 && options.front().alternate_cost && options.front().alternate_cost->generic_cost == 2 &&
               options.front().alternate_cost->mana_value() == 2 && temporary_cast_options(f.b, 0, exiled).empty(),
           name, "its owner may cast it for {2}, on a later turn too");

    fixture g(deck, all);
    const int bolt = g.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
    CHECK(bolt != 0);
    CHECK(g.start(0, name, pool_of(1, 1, 0, 0, 0, 1)) != 0);
    pass_pair(g.b);
    target spell;
    spell.stack_id = g.b.priority.stack.empty() ? 0 : g.b.priority.stack.front().id;
    CHECK(trigger_choice_player(g.b) == 0);
    report(choose_trigger(g.b, 0, 0, {spell}, {}, {2}), name, "or a spell");
    resolve_pending(g.b);
    report(g.b.players[1].life == 20 && g.b.exile.size() == 1 && g.b.players[0].graveyard.empty(), name, "the spell is exiled");

    fixture h(deck, all);
    const int aang = h.field(0, name);
    std::vector<int> help;
    for (int i = 0; i < 7; ++i) help.push_back(h.field(0, "Sol Ring"));
    help.push_back(aang);
    engine_detail::grant_priority(h.b, 0);
    activation_payment payment;
    payment.choice.tap_ids = help;
    report(activate_ability(h.b, 0, aang, 2, {}, payment), name, "waterbend {8}, tapping Aang too");
    resolve_pending(h.b);
    report(h.power(aang) == 5 && current_has_keyword(h.b, *h.object(aang), keyword::reach), name, "Aang and La: 5/5 with reach");
    h.find(aang)->tapped = false;
    h.find(aang)->summoning_sick = false;
    const int idle = h.field(0, "Grizzly Bear");
    const int resting = h.field(0, "Grizzly Bear");
    h.find(resting)->tapped = true;
    advance_to(h.b, turn_step::declare_attackers);
    CHECK(declare_attackers(h.b, {h.index_of(0, aang)}));
    resolve_pending(h.b);
    report(h.counters(aang, "+1/+1") == 1 && h.counters(resting, "+1/+1") == 1 && h.counters(idle, "+1/+1") == 0, name,
           "attack: a +1/+1 counter on each tapped creature you control");
}

void test_life_death(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Life // Death";
    fixture f(deck, all);
    const card& whole = f.get("Life");
    report(whole.mana_value() == 3 && whole.color_indicator != 0, name, "in hand: mana value 3, green and black");
    const int land = f.field(0, "Forest");
    const int other = f.field(1, "Forest");
    report(f.cast("Life", pool_of(0, 0, 0, 0, 1, 0)), name, "Life for {G}");
    report(current_has_type(f.b, *f.object(land), card_type::creature) && f.power(land) == 1 &&
               current_has_type(f.b, *f.object(land), card_type::land) &&
               !current_has_type(f.b, *f.object(other), card_type::creature),
           name, "your lands are 1/1 creatures, and still lands");
    report(f.b.players[0].graveyard.size() == 1 && f.b.players[0].graveyard.front().source->mana_value() == 3, name,
           "the whole card is in the graveyard");
    f.next_upkeep_of(1);
    report(!current_has_type(f.b, *f.object(land), card_type::creature), name, "until end of turn");

    fixture g(deck, all);
    const int bear = add_to_graveyard(g.b, 0, g.get("Grizzly Bear"));
    g.b.players[0].hand.clear();
    const int at_index = static_cast<int>(put_in_hand(g.b, 0, g.get("Life")));
    engine_detail::grant_priority(g.b, 0);
    g.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    cost_choice right;
    right.back_face = true;
    report(play_card(g.b, 0, at_index, {card_target(bear)}, right), name, "Death for {1}{B}");
    resolve_pending(g.b);
    report(g.count(0, "Grizzly Bear") == 1 && g.b.players[0].life == 18, name, "the creature returns; lose life equal to its mana value");
    report(g.b.players[0].graveyard.size() == 1 && g.b.players[0].graveyard.front().source->card_name == "Life", name,
           "Death's card is the whole card");
}

void test_super_hero_civil_war(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Super Hero Civil War";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int second = f.field(1, "Grizzly Bear");
    const int big = f.field(1, "Sin, Spira's Punishment");
    CHECK(f.start(0, name, pool_of(1, 0, 0, 1, 0, 3)) != 0);
    pass_pair(f.b);
    CHECK(trigger_choice_player(f.b) == 0);
    const auto on = [&](int player, int id) { return target{player, f.index_of(player, id)}; };
    report(!choose_trigger(f.b, 0, 0, {on(1, bear), on(1, big)}), name, "I: total mana value over 6 is refused");
    report(!choose_trigger(f.b, 0, 0, {on(1, bear), on(1, bear)}), name, "and one creature twice");
    report(choose_trigger(f.b, 0, 0, {on(1, bear), on(1, second)}), name, "two creatures with total mana value 4");
    resolve_pending(f.b);
    report(f.object(bear)->controller == 0 && f.object(second)->controller == 0 && f.object(big)->controller == 1, name,
           "you gain control of both");
    const int saga = f.first(0, name);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.power(bear) == 3 && current_has_keyword(f.b, *f.object(bear), keyword::vigilance) && f.object(bear)->controller == 0,
           name, "II: +1/+1 and vigilance; still yours");
    const int target_bear = f.field(1, "Grizzly Bear");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(trigger_choice_player(f.b) == 0);
    report(choose_trigger(f.b, 0, 0, {on(0, bear), on(1, target_bear)}), name, "III: yours fights another");
    resolve_pending(f.b);
    report(!f.object(bear) && !f.object(target_bear), name, "both deal damage");
    report(!f.object(saga) && f.object(second)->controller == 1, name, "the Saga leaves: the creature goes back");
}

void test_hawkeye(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hawkeye, Master Marksman";
    const auto pay = [&](fixture& f, int times, int mana) {
        const int hawkeye = f.field(0, name);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, mana);
        engine_detail::tap_permanent(f.b, hawkeye);
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, mana);
        resolve_pending(f.b);
        int asked = 0;
        for (; asked < 5 && mana_payment_player(f.b) == 0; ++asked) {
            const auto view = mana_payment_for(f.b, 0);
            if (!view || !choose_mana_payment(f.b, 0, view->request_id, asked < times)) break;
        }
        return asked;
    };
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(pay(f, 3, 3) == 3, name, "becomes tapped: pay {1} three times");
    CHECK(trigger_choice_player(f.b) == 0);
    report(choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}, player_target(1)}, {}, {1, 2}), name, "two of up to three modes");
    resolve_pending(f.b);
    report(f.b.players[1].life == 18, name, "Explosive: 2 damage to a player");
    fixture g(deck, all);
    report(pay(g, 1, 3) == 2, name, "paid once, then declined");
    CHECK(trigger_choice_player(g.b) == 0);
    report(!choose_trigger(g.b, 0, 0, {player_target(1)}, {}, {2, 3}), name, "no more modes than payments");
    const std::size_t hand = g.hand(0);
    report(choose_trigger(g.b, 0, 0, {}, {}, {3}), name, "Boomerang");
    resolve_pending(g.b);
    if (const auto view = hand_choice_for(g.b, 0)) CHECK(choose_hand_cards(g.b, 0, view->request_id, default_hand_choice(*view)));
    resolve_pending(g.b);
    report(g.hand(0) == hand && g.b.players[0].graveyard.size() == 1, name, "discard a card, then draw a card");
    fixture h(deck, all);
    report(pay(h, 0, 3) == 1 && trigger_choice_player(h.b) != 0 && h.b.priority.stack.empty(), name, "nothing paid: nothing more");
}

void test_arena_of_glory(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Arena of Glory";
    fixture f(deck, all);
    const int arena = f.field(0, name);
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(activate_mana_ability(f.b, 0, arena, 2, 0) && f.object(arena)->tapped, name, "{R}, {T}, exert");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}) &&
               f.b.players[0].restricted_mana.size() == 1 && f.b.players[0].restricted_mana.front().mana.red == 2,
           name, "other mana pays for a noncreature spell first");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 0)) && f.b.players[0].restricted_mana.size() == 1, name,
           "one of the {R} pays for a creature spell");
    const int bear = f.first(0, "Grizzly Bear");
    report(bear != 0 && current_has_keyword(f.b, *f.object(bear), keyword::haste), name, "which gains haste");
    f.next_upkeep_of(1);
    report(!current_has_keyword(f.b, *f.object(bear), keyword::haste), name, "until end of turn");
    f.next_upkeep_of(0);
    report(f.object(arena)->tapped, name, "it doesn't untap during your next untap step");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    report(!f.object(arena)->tapped, name, "but it does the one after");
}

void test_gemstone_caverns(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Gemstone Caverns";
    fixture f(deck, all);
    const int plain = f.field(0, name);
    const auto options = mana_abilities_of(f.b, *f.object(plain));
    report(options.size() == 1 && options.front().options.size() == 1 && options.front().options.front().colorless_cost == 1,
           name, "without the counter: {C}");
    const card caverns = f.get(name);
    std::vector<card> only(40, caverns);
    const auto begin = [&](Battle& b, int starting) {
        start_battle(b, only, only, 5, starting);
        CHECK(keep_hand(b, starting) && b.step == turn_step::opening_hand);
        CHECK(keep_hand(b, 1 - starting));
    };
    Battle b;
    begin(b, 0);
    report(b.step == turn_step::opening_hand && current_decision(b).player == 1, name, "the player who doesn't start is asked");
    const int first = b.players[1].hand[0].id, second = b.players[1].hand[1].id;
    report(!begin_with_card(b, 0, b.players[0].hand[0].id, b.players[0].hand[1].id), name, "not the starting player");
    report(!begin_with_card(b, 1, first, first) && !begin_with_card(b, 1, first, 0), name, "another card must be exiled");
    report(legal_game_actions(b).size() == 43, name, "each pair of cards, or none, is a legal action");
    report(apply_game_action(b, {1, begin_action{first, second}}), name, "begins on the battlefield");
    report(b.players[1].battlefield.size() == 1 && b.players[1].battlefield.front().counter_count("luck") == 1 &&
               b.exile.size() == 1 && b.players[1].hand.size() == 5 && b.step != turn_step::opening_hand,
           name, "with a luck counter; a card is exiled");
    report(mana_abilities_of(b, b.players[1].battlefield.front()).front().options.size() == 5, name, "any color instead");
    Battle declined;
    begin(declined, 1);
    report(keep_hand(declined, 0) && declined.players[0].battlefield.empty() && declined.players[0].hand.size() == 7 &&
               declined.step != turn_step::opening_hand, name, "you may decline");
}

void test_serra_paragon(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Serra Paragon";
    fixture f(deck, all);
    f.field(0, name);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const int angel = add_to_graveyard(f.b, 0, f.get(name));
    const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
    f.b.players[0].mana = pool_of(3, 0, 0, 0, 2, 3);
    report(!cast_from_graveyard(f.b, 0, angel, {}), name, "mana value 4 is too much");
    report(cast_from_graveyard(f.b, 0, bear, {}), name, "a permanent spell with mana value 3 or less");
    resolve_pending(f.b);
    report(f.count(0, "Grizzly Bear") == 1, name, "it resolves");
    report(!cast_from_graveyard(f.b, 0, forest, {}), name, "once each turn");
    const int life = f.b.players[0].life;
    const std::size_t exiled = f.b.exile.size();
    engine_detail::move_card(f.b, f.first(0, "Grizzly Bear"), {zone::graveyard});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.exile.size() == exiled + 1 && f.b.players[0].life == life + 2, name, "put into a graveyard: exiled, gain 2 life");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(cast_from_graveyard(f.b, 0, forest, {}) && f.b.players[0].lands_played_this_turn == 1, name, "or a land play");
    const int land = f.first(0, "Forest");
    CHECK(land != 0);
    engine_detail::move_card(f.b, land, {zone::graveyard});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.exile.size() == exiled + 2 && f.b.players[0].life == life + 4, name, "the land gains it too");
}

void test_norman_osborn(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Norman Osborn // Green Goblin";
    fixture f(deck, all);
    const int norman = f.field(0, "Norman Osborn");
    report(current_has_keyword(f.b, *f.object(norman), keyword::unblockable), name, "can't be blocked");
    f.b.players[0].mana = pool_of(0, 1, 1, 1, 0, 1);
    report(activate_ability(f.b, 0, norman, 1, {}), name, "{1}{U}{B}{R}");
    resolve_pending(f.b);
    report(f.object(norman)->transformed && current_has_keyword(f.b, *f.object(norman), keyword::flying), name, "Green Goblin");
    const int old = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].hand.clear();
    put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    put_in_hand(f.b, 0, f.get("Lightning Bolt"));
    engine_detail::discard_cards(f.b, {f.b.players[0].hand[0].id, f.b.players[0].hand[1].id});
    engine_detail::grant_priority(f.b, 0);
    const int bear = f.b.players[0].graveyard[1].id, bolt = f.b.players[0].graveyard[2].id;
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 1, 0);
    report(!cast_from_graveyard(f.b, 0, old, {}), name, "mayhem: only what was discarded this turn");
    report(cast_from_graveyard(f.b, 0, bear, {}), name, "for its mana cost, {2} less");
    resolve_pending(f.b);
    report(f.count(0, "Grizzly Bear") == 1 && f.b.players[0].mana.red == 1, name, "a creature spell resolves");
    report(cast_from_graveyard(f.b, 0, bolt, {player_target(1)}), name, "and an instant");
    resolve_pending(f.b);
    report(f.b.players[1].life == 17 && f.b.players[0].graveyard.size() == 2, name, "it goes back to the graveyard");
}

void test_wan_shi_tong(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Wan Shi Tong, All-Knowing";
    for (const bool second : {true, false}) {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.start(0, name, pool_of(0, 2, 0, 0, 0, 3)) != 0);
        pass_pair(f.b);
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}}));
        pass_pair(f.b);
        report(optional_choice_player(f.b) == 1, name, "the permanent's owner chooses");
        CHECK(answer(f.b, 1, second));
        const auto& library = f.b.players[1].library;
        report((second ? library[library.size() - 2] : library.front()).source->card_name == "Grizzly Bear", name,
               second ? "second from the top" : "or on the bottom");
        resolve_pending(f.b);
        report(f.count(0, "Colorless Spirit") == 2, name, "a card went into a library: two Spirits");
        if (!second) continue;
        const int wall = f.field(1, "Grizzly Bear");
        const int spirit = f.first(0, "Colorless Spirit");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, spirit)}));
        advance_to(f.b, turn_step::declare_blockers);
        report(!declare_blockers(f.b, {block{f.index_of(1, wall), spirit}}), name, "can't be blocked by a non-Spirit");
    }
}

void test_emperor_of_bones(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emperor of Bones";
    fixture f(deck, all);
    f.next_upkeep_of(0);
    const int emperor = f.field(0, name);
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    advance_to(f.b, turn_step::begin_combat);
    CHECK(trigger_choice_player(f.b) == 0);
    CHECK(choose_trigger(f.b, 0, 0, {card_target(bear)}));
    resolve_pending(f.b);
    report(f.b.players[1].graveyard.empty() && f.b.exile.size() == 1, name, "exiles a card from a graveyard");
    f.b.players[0].mana = pool_of(0, 0, 2, 0, 0, 2);
    report(activate_ability(f.b, 0, emperor, 1, {}), name, "{1}{B}: adapt 2");
    resolve_pending(f.b);
    report(f.power(emperor) == 4, name, "two +1/+1 counters");
    const int returned = f.first(0, "Grizzly Bear");
    report(returned != 0 && f.object(returned)->counter_count("finality") == 1 &&
               current_has_keyword(f.b, *f.object(returned), keyword::haste) && f.b.exile.empty(),
           name, "the exiled creature enters with a finality counter and haste");
    CHECK(activate_ability(f.b, 0, emperor, 1, {}));
    resolve_pending(f.b);
    report(f.power(emperor) == 4, name, "adapt does nothing with counters on it");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!f.object(returned) && f.b.exile.size() == 1 && f.b.players[1].graveyard.empty(), name,
           "sacrificed at the next end step, and exiled instead of dying");
}

void test_cloak_and_dagger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Cloak and Dagger, Entwined";
    for (const int pick : {0, 1, 2}) {   // nothing, the hand card, the creature
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        f.b.players[1].hand.clear();
        put_in_hand(f.b, 1, f.get("Forest"));
        put_in_hand(f.b, 1, f.get("Lightning Bolt"));
        CHECK(f.start(0, name, pool_of(1, 0, 1, 0, 0, 1)) != 0);
        pass_pair(f.b);
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(!choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}}));   // the opponent is a target too
        CHECK(choose_trigger(f.b, 0, 0, {target{1, -1}, target{1, f.index_of(1, bear)}}));
        pass_pair(f.b);
        const auto view = event_choice_for(f.b, 0);
        CHECK(view.has_value());
        if (!view) return;
        report(view->options.size() == 3 && known_hand_cards(f.b, 0).size() == 2, name, "their hand is revealed; nonland cards or the creature");
        CHECK(choose_game_event(f.b, 0, view->id, pick));
        resolve_pending(f.b);
        const std::size_t exiled = f.b.exile.size();
        report(exiled == (pick == 0 ? 0u : 1u) && f.b.players[1].hand.size() == (pick == 1 ? 1u : 2u) &&
                   f.count(1, "Grizzly Bear") == (pick == 2 ? 0 : 1),
               name, pick == 0 ? "you may choose nothing" : pick == 1 ? "the hand card is exiled" : "or the creature");
        engine_detail::move_card(f.b, f.first(0, name), {zone::graveyard});
        report(f.b.exile.empty() && f.b.players[1].hand.size() == 2 && f.count(1, "Grizzly Bear") == 1, name,
               "until they leave: it returns to where it was");
    }
}

void test_black_widow(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Black Widow, Super Spy";
    for (const bool counter : {true, false}) {
        fixture f(deck, all);
        const int widow = f.field(0, name);
        f.next_upkeep_of(0);
        put_on_library_top(f.b, 1, f.get("Grizzly Bear"));
        put_on_library_top(f.b, 1, f.get("Forest"));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, widow)}));
        advance_to(f.b, turn_step::declare_blockers);
        CHECK(declare_blockers(f.b, {}));
        while (f.b.players[1].life == 20) pass_pair(f.b);
        pass_pair(f.b);
        report(optional_choice_player(f.b) == 0 && f.b.exile.size() == 2, name, "exiles down to a nonland card");
        CHECK(answer(f.b, 0, counter));
        resolve_pending(f.b);
        const int bear = f.b.exile.back().id;
        report(f.object(widow)->counter_count("+1/+1") == (counter ? 1 : 0), name, counter ? "a +1/+1 counter" : "no counter");
        advance_to(f.b, turn_step::main2);
        f.b.players[0].mana = pool_of(0, 0, 0, 2, 0, 0);
        report(cast_with_permission(f.b, 0, bear) != counter, name,
               counter ? "then the card can't be cast" : "the card can be cast with mana of any type");
        if (counter) continue;
        resolve_pending(f.b);
        report(f.count(0, "Grizzly Bear") == 1, name, "and resolves");
    }
}

void test_tamiyo_collector(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tamiyo, Collector of Tales";
    fixture f(deck, all);
    const int tamiyo = f.field(0, name);
    f.find(tamiyo)->counters["loyalty"] = 5;
    for (const char* each : {"Grizzly Bear", "Forest", "Lightning Bolt", "Grizzly Bear"}) put_on_library_top(f.b, 0, f.get(each));
    f.b.players[0].hand.clear();
    CHECK(activate_ability(f.b, 0, tamiyo, 1, {}));
    pass_pair(f.b);
    const auto view = event_choice_for(f.b, 0);
    CHECK(view.has_value());
    if (!view) return;
    int bear = -1;
    bool land = false;
    for (std::size_t i = 0; i < view->options.size(); ++i) {
        if (view->options[i].description.rfind("Grizzly Bear", 0) == 0) bear = static_cast<int>(i);
        land |= view->options[i].description.rfind("Forest", 0) == 0;
    }
    report(bear >= 0 && !land, name, "choose a nonland card name");
    CHECK(choose_game_event(f.b, 0, view->id, bear));
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 2 && f.b.players[0].graveyard.size() == 2, name,
           "cards with that name go to the hand, the rest to the graveyard");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const int back = f.b.players[0].graveyard.front().id;
    const std::size_t hand = f.hand(0);
    report(activate_ability(f.b, 0, tamiyo, 2, {card_target(back)}), name, "-3");
    resolve_pending(f.b);
    report(f.hand(0) == hand + 1, name, "return a card to your hand");

    fixture g(deck, all);
    g.find(g.field(1, name))->counters["loyalty"] = 5;
    g.field(1, "Grizzly Bear");
    const std::size_t before = g.hand(1);
    CHECK(g.cast("Hymn to Tourach", pool_of(0, 0, 2, 0, 0, 0), {player_target(1)}));
    report(g.hand(1) == before, name, "an opponent can't make you discard");
    const int edict = static_cast<int>(put_in_hand(g.b, 0, g.get("Sheoldred's Edict")));
    g.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    cost_choice first_mode;
    first_mode.modes = {1};
    CHECK(play_card(g.b, 0, edict, {}, first_mode));
    resolve_pending(g.b);
    report(g.count(1, "Grizzly Bear") == 1, name, "or sacrifice");
}

void test_mister_fantastic(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mister Fantastic";
    fixture f(deck, all);
    const int fantastic = f.field(0, name);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::begin_combat);
    report(f.b.priority.stack.empty(), name, "no noncreature spell cast: no card");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}));
    advance_to(f.b, turn_step::begin_combat);
    report(f.b.priority.stack.size() == 1, name, "having cast one: the trigger");
    if (f.b.priority.stack.empty()) return;
    const std::size_t hand = f.hand(0);
    target trigger{-1, -1};
    trigger.stack_id = f.b.priority.stack.back().id;
    f.b.players[0].mana = pool_of(1, 1, 0, 1, 1, 0);
    report(activate_ability(f.b, 0, fantastic, 1, {trigger}), name, "copy target triggered ability you control");
    pass_pair(f.b);
    report(f.b.priority.stack.size() == 3, name, "twice");
    resolve_pending(f.b);
    report(f.hand(0) == hand + 3, name, "three cards");

    // Copies of a trigger with a target: Wan Shi Tong's.
    fixture g(deck, all);
    const int second = g.field(0, name);
    std::vector<int> bears;
    for (int i = 0; i < 3; ++i) bears.push_back(g.field(1, "Grizzly Bear"));
    CHECK(g.start(0, "Wan Shi Tong, All-Knowing", pool_of(0, 2, 0, 0, 0, 3)) != 0);
    pass_pair(g.b);
    CHECK(choose_trigger(g.b, 0, 0, {target{1, g.index_of(1, bears[0])}}));
    target enters{-1, -1};
    enters.stack_id = g.b.priority.stack.back().id;
    g.b.players[0].mana = pool_of(1, 1, 0, 1, 1, 0);
    CHECK(activate_ability(g.b, 0, second, 1, {enters}));
    pass_pair(g.b);
    for (int i = 1; i < 3; ++i) {
        const auto view = copy_targets_for(g.b, 0);
        report(view.has_value(), name, "you may choose new targets");
        if (!view) return;
        CHECK(choose_copy_targets(g.b, 0, view->request_id, {target{1, g.index_of(1, bears[static_cast<std::size_t>(i)])}}));
    }
    for (int i = 0; i < 8 && !g.b.priority.stack.empty(); ++i) {
        pass_pair(g.b);
        if (optional_choice_player(g.b) == 1) CHECK(answer(g.b, 1, false));
    }
    report(g.count(1, "Grizzly Bear") == 0, name, "each copy has its own target");
}

void test_abhorrent_oculus(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Abhorrent Oculus";
    fixture f(deck, all);
    const int index = static_cast<int>(put_in_hand(f.b, 0, f.get(name)));
    cost_choice six;
    for (int i = 0; i < 6; ++i) six.exile_ids.push_back(add_to_graveyard(f.b, 0, f.get("Forest")));
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    report(!play_card(f.b, 0, index, {}), name, "exiling six cards is part of the cost");
    CHECK(play_card(f.b, 0, index, {}, six));
    resolve_pending(f.b);
    report(f.count(0, name) == 1 && f.b.exile.size() == 6, name, "cast with six cards exiled");

    advance_to(f.b, turn_step::cleanup);
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get(name));
    f.next_upkeep_of(1);
    if (!event_choice_for(f.b, 0)) pass_pair(f.b);
    const auto view = event_choice_for(f.b, 0);
    report(view && view->options.size() == 2, name, "each opponent's upkeep: look at the top two cards");
    if (!view) return;
    CHECK(choose_game_event(f.b, 0, view->id, 0));
    const int hidden = f.first(0, "Face-down creature");
    CHECK(hidden != 0);
    if (hidden == 0) return;
    report(f.power(hidden) == 2 && f.toughness(hidden) == 2 && f.object(hidden)->source->cost.mana_value() == 0 &&
               !current_has_keyword(f.b, *f.object(hidden), keyword::flying) && f.b.players[0].graveyard.size() == 1,
           name, "one is a face-down 2/2, the other goes to the graveyard");
    engine_detail::grant_priority(f.b, 0);
    f.b.players[0].mana = {};
    report(!apply_game_action(f.b, {0, turn_up_action{hidden}}), name, "its mana cost must be paid");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    report(apply_game_action(f.b, {0, turn_up_action{hidden}}) && f.power(hidden) == 5 &&
               f.object(hidden)->source->card_name == name && f.b.exile.size() == 6,
           name, "turned face up for {2}{U}");

    fixture g(deck, all);   // a land can't be turned up; leaving, it is its card again
    g.field(0, name);
    advance_to(g.b, turn_step::cleanup);
    put_on_library_top(g.b, 0, g.get("Grizzly Bear"));
    put_on_library_top(g.b, 0, g.get("Forest"));
    g.next_upkeep_of(1);
    if (!event_choice_for(g.b, 0)) pass_pair(g.b);
    const auto choice = event_choice_for(g.b, 0);
    CHECK(choice.has_value());
    if (!choice) return;
    CHECK(choose_game_event(g.b, 0, choice->id, 0));
    const int land = g.first(0, "Face-down creature");
    engine_detail::grant_priority(g.b, 0);
    g.b.players[0].mana = pool_of(1, 1, 1, 1, 1, 5);
    report(!turn_face_up(g.b, 0, land), name, "only a creature card can be turned face up");
    engine_detail::move_card(g.b, land, {zone::graveyard});
    report(g.b.players[0].graveyard.back().source->card_name == "Forest", name, "it leaves as its card");
}

void test_springheart_nantuko(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Springheart Nantuko";
    const auto pay = [](fixture& f, bool yes) {
        const auto view = mana_payment_for(f.b, 0);
        return view && choose_mana_payment(f.b, 0, view->request_id, yes);
    };
    const auto bestow = [&](fixture& f, int host) {
        cost_choice choice;
        choice.option = 1;
        const int index = static_cast<int>(put_in_hand(f.b, 0, f.get(name)));
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
        return play_card(f.b, 0, index, {target{0, f.index_of(0, host)}}, choice);
    };
    fixture f(deck, all);
    CHECK(f.cast(name, pool_of(0, 0, 0, 0, 1, 1)));
    report(current_has_type(f.b, *f.object(f.first(0, name)), card_type::creature), name, "cast as a creature");
    CHECK(f.start(0, "Forest", {}) != 0);
    resolve_pending(f.b);
    report(f.count(0, "Insect") == 1, name, "landfall, not attached: an Insect");

    fixture g(deck, all);
    const int bear = g.field(0, "Grizzly Bear");
    report(bestow(g, bear), name, "bestow {1}{G}");
    resolve_pending(g.b);
    const int aura = g.first(0, name);
    CHECK(aura != 0);
    if (aura == 0) return;
    report(g.object(aura)->attached_to == bear && !current_has_type(g.b, *g.object(aura), card_type::creature) &&
               g.power(bear) == 3,
           name, "an Aura: the enchanted creature gets +1/+1");
    CHECK(g.start(0, "Forest", {}) != 0);
    pass_pair(g.b);
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
    report(pay(g, true), name, "landfall: pay {1}{G}");
    resolve_pending(g.b);
    report(g.count(0, "Grizzly Bear") == 2 && g.count(0, "Insect") == 0, name, "a token copy of the enchanted creature");
    engine_detail::move_card(g.b, bear, {zone::graveyard});
    engine_detail::grant_priority(g.b, 0);
    report(g.object(aura) && current_has_type(g.b, *g.object(aura), card_type::creature) && g.power(aura) == 1, name,
           "once unattached it is a creature again");
    engine_detail::move_card(g.b, aura, {zone::graveyard});
    report(g.b.players[0].graveyard.back().source->has_type(card_type::creature), name, "and its card in the graveyard");

    fixture h(deck, all);
    const int gone = h.field(0, "Grizzly Bear");
    CHECK(bestow(h, gone));
    engine_detail::move_card(h.b, gone, {zone::graveyard});
    resolve_pending(h.b);
    const int creature = h.first(0, name);
    report(creature != 0 && current_has_type(h.b, *h.object(creature), card_type::creature), name,
           "its target gone, it resolves as a creature");
}
}

void run_cube_stage8b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_oath_of_druids(deck, all);
    test_goblin_welder(deck, all);
    test_doomsday(deck, all);
    test_bolass_citadel(deck, all);
    test_magda(deck, all);
    test_palantir(deck, all);
    test_splice(deck, all);
    test_fallen_shinobi(deck, all);
    test_iron_man(deck, all);
    test_otharri(deck, all);
    test_malcolm(deck, all);
    test_fear_of_missing_out(deck, all);
    test_sunfall(deck, all);
    test_winds_of_abandon(deck, all);
    test_kaito(deck, all);
    test_sin(deck, all);
    test_emeritus_of_ideation(deck, all);
    test_ocelot_pride(deck, all);
    test_nadu(deck, all);
    test_good_king_mog(deck, all);
    test_badgermole_cub(deck, all);
    test_name_sticker_goblin(deck, all);
    test_etali(deck, all);
    test_karn_scion(deck, all);
    test_aangs_iceberg(deck, all);
    test_aang(deck, all);
    test_life_death(deck, all);
    test_super_hero_civil_war(deck, all);
    test_hawkeye(deck, all);
    test_arena_of_glory(deck, all);
    test_gemstone_caverns(deck, all);
    test_serra_paragon(deck, all);
    test_norman_osborn(deck, all);
    test_wan_shi_tong(deck, all);
    test_emperor_of_bones(deck, all);
    test_cloak_and_dagger(deck, all);
    test_black_widow(deck, all);
    test_tamiyo_collector(deck, all);
    test_mister_fantastic(deck, all);
    test_abhorrent_oculus(deck, all);
    test_springheart_nantuko(deck, all);
}
