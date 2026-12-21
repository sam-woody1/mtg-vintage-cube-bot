// Engine tests for Stage 7 part 6 (lane W): replacement effects (draws, connive, damage), cards
// linked to the permanent that exiled them, and library and graveyard manipulation, with original
// fixture cards 640-659 (cards.sql).
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_abilities.h"
#include "library_look.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

namespace {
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
    // Deals `amount` noncombat damage to a permanent from an outside source.
    void hurt(int id, int amount, bool deathtouch = false) {
        damage_hit hit{damage_recipient{object(id)->controller, id}, amount, 0, "test"};
        hit.deathtouch = deathtouch;
        engine_detail::deal_damage(b, {hit});
        engine_detail::grant_priority(b, b.active_player);
    }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Passes priority until `player` has a hand choice to make.
    std::optional<hand_choice_view> until_hand_choice(int player) {
        for (int i = 0; i < 6; ++i) {
            if (auto view = hand_choice_for(b, player)) return view;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
};

void test_draw_token_replacement(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Toll Diver");
    const auto before = f.hand(1);
    engine_detail::draw_cards(f.b, 1, 2);
    CHECK(f.hand(1) == before && f.count(0, "Squire") == 2);   // each draw is a Squire instead
    engine_detail::draw_cards(f.b, 0, 1);
    CHECK(f.count(0, "Squire") == 2);   // its controller's own draws are untouched
    // The opponent's first draw in their own draw step isn't replaced; a second one is.
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::draw);
    resolve_pending(f.b);
    CHECK(f.hand(1) == 1 && f.count(0, "Squire") == 2);
    engine_detail::draw_cards(f.b, 1, 1);
    CHECK(f.hand(1) == 1 && f.count(0, "Squire") == 3);
}

void test_extra_draws(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Riddle Owl");
    set_hand(f.b, 0, {f.get("Forest")});
    engine_detail::draw_cards(f.b, 0, 1);
    CHECK(f.hand(0) == 3);   // one or fewer cards in hand: one more
    engine_detail::draw_cards(f.b, 0, 2);
    CHECK(f.hand(0) == 5);   // three cards in hand: no more
    set_hand(f.b, 0, {});
    engine_detail::draw_cards(f.b, 0, 3);
    CHECK(f.hand(0) == 4);   // "that many cards plus one", once for the whole draw
    set_hand(f.b, 1, {});
    engine_detail::draw_cards(f.b, 1, 1);
    CHECK(f.hand(1) == 1);   // not the opponent's
    f.field(0, "Riddle Owl");
    set_hand(f.b, 0, {});
    engine_detail::draw_cards(f.b, 0, 1);
    CHECK(f.hand(0) == 3);   // two of them: plus two
}

void test_connive_extra_draw(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool mentor_draws : {true, false}) {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int mentor = f.field(0, "Scheme Mentor");
        set_hand(f.b, 0, {});
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        put_on_library_top(f.b, 0, f.get("Forest"));
        CHECK(f.activate(0, mentor, 1, {at(bear)}));
        if (!mentor_draws) {   // without the replacement it is a plain connive: draw one, discard one
            continuous_effect lose;
            lose.target_id = mentor;
            lose.change.operation = continuous_operation::remove_abilities;
            lose.expires_at_cleanup = true;
            CHECK(add_continuous_effect(f.b, lose));
        }
        const auto discard = f.until_hand_choice(0);
        if (!mentor_draws) {   // one card drawn (the Forest) and discarded with no choice: no counter
            resolve_pending(f.b);
            CHECK(!discard && f.hand(0) == 0 && f.counters(bear, "+1/+1") == 0 &&
                  f.b.players[0].graveyard.back().source->card_name == "Forest");
            continue;
        }
        CHECK(discard && discard->count == 1 && discard->cards.size() == 2u);
        if (!discard) continue;
        int bolt = 0;
        for (const auto& each : discard->cards)
            if (each.name == "Lightning Bolt") bolt = each.object_id;
        // With the replacement, the Bolt (a nonland card) was drawn too and is discarded.
        CHECK((bolt != 0) == mentor_draws);
        CHECK(choose_hand_cards(f.b, 0, discard->request_id, {mentor_draws ? bolt : discard->cards.front().object_id}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == (mentor_draws ? 1 : 0) && f.hand(0) == 1);
    }
}

void test_damage_heals(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int brute = f.field(0, "Mending Brute");
    const int bear = f.field(0, "Grizzly Bear");
    f.hurt(brute, 3);
    CHECK(f.object(brute) && f.object(brute)->damage_marked == 3);
    f.hurt(brute, 2);   // the earlier 3 is healed: 2, not 5
    CHECK(f.object(brute) && f.object(brute)->damage_marked == 2);
    f.hurt(brute, 1, true);
    CHECK(!f.object(brute));   // deathtouch damage still destroys it
    f.hurt(bear, 1);
    f.hurt(bear, 1);
    resolve_pending(f.b);
    CHECK(!f.object(bear));   // another creature's damage adds up as usual
    // Damage dealt to it at the same time is all dealt.
    fixture g(deck, all);
    const int other = g.field(0, "Mending Brute");
    damage_hit first{damage_recipient{0, other}, 2, 0, "one"};
    damage_hit second{damage_recipient{0, other}, 3, 0, "two"};
    g.hurt(other, 1);
    engine_detail::deal_damage(g.b, {first, second});
    CHECK(g.object(other) && g.object(other)->damage_marked == 5);
    engine_detail::grant_priority(g.b, 0);
    CHECK(!g.object(other));   // 5 damage at once: lethal
}

target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

// The object ID of the card named `name` in exile; 0 if there is none.
int exiled(const Battle& b, const std::string& name) {
    for (const auto& each : b.exile)
        if (each.source->card_name == name) return each.id;
    return 0;
}

void test_linked_card_types(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int warden = f.field(0, "Relic Warden");
    const int other = f.field(0, "Relic Warden");
    const int bolt = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const int shock = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    CHECK(f.activate(0, warden, 1, {in_graveyard(bolt)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.power(warden) == 1);   // one card type
    CHECK(f.activate(0, other, 1, {in_graveyard(bear)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.power(warden) == 1 && f.power(other) == 1);   // the creature card is the other's
    CHECK(f.activate(0, warden, 1, {in_graveyard(shock)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.power(warden) == 1);   // two instants are one card type
    const int bear2 = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    CHECK(f.activate(0, warden, 1, {in_graveyard(bear2)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.power(warden) == 3 && f.toughness(warden) == 3);   // an instant and a creature
    // A card that leaves exile no longer counts.
    engine_detail::move_card(f.b, exiled(f.b, "Grizzly Bear"), {zone::graveyard});
    engine_detail::move_card(f.b, exiled(f.b, "Grizzly Bear"), {zone::graveyard});
    CHECK(f.power(warden) == 1);
}

void test_linked_to_battlefield(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int jar = f.field(0, "Spirit Jar");
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const int bolt = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    CHECK(f.activate(0, jar, 1, {in_graveyard(bear)}));
    resolve_pending(f.b);
    f.find(jar)->tapped = false;
    CHECK(f.activate(0, jar, 1, {in_graveyard(bolt)}));
    resolve_pending(f.b);
    CHECK(exiled(f.b, "Grizzly Bear") && exiled(f.b, "Lightning Bolt"));
    f.find(jar)->tapped = false;
    CHECK(f.activate(0, jar, 2, {}, pool_of(0, 0, 0, 0, 0, 2)));
    CHECK(!f.object(jar));   // sacrificed as a cost; the cards are still linked to it
    resolve_pending(f.b);
    const int spirit = f.first(0, "Grizzly Bear");
    CHECK(spirit != 0 && f.object(spirit)->controller == 0);
    if (!spirit) return;
    CHECK(f.power(spirit) == 1 && f.toughness(spirit) == 1);
    CHECK(current_has_keyword(f.b, *f.object(spirit), keyword::flying) && f.counters(spirit, "flying") == 1);
    CHECK(current_has_subtype(f.b, *f.object(spirit), "Spirit") && current_has_type(f.b, *f.object(spirit), card_type::creature));
    CHECK(exiled(f.b, "Lightning Bolt") != 0);   // not a creature card: it stays
    // It stays a 1/1 Spirit past the turn.
    advance_to(f.b, turn_step::cleanup);
    f.next_upkeep_of(1);
    CHECK(f.power(spirit) == 1 && current_has_subtype(f.b, *f.object(spirit), "Spirit"));
}

void test_linked_to_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int press = f.field(0, "Coin Press");
    set_hand(f.b, 0, {f.get("Forest"), f.get("Lightning Bolt")});
    // Discarding asks "you may exile that card"; both are.
    for (int i = 0; i < 2; ++i) {
        engine_detail::discard_cards(f.b, {f.b.players[0].hand.front().id});
        engine_detail::grant_priority(f.b, 0);
        for (int step = 0; step < 4; ++step) {
            if (trigger_choice_player(f.b) == 0) CHECK(choose_trigger(f.b, 0, 0));
            else if (const auto ask = optional_choice_for(f.b, 0)) CHECK(choose_optional(f.b, 0, ask->request_id, true));
            else if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
        }
    }
    CHECK(exiled(f.b, "Forest") && exiled(f.b, "Lightning Bolt") && f.b.players[0].graveyard.empty());
    // {T}: two cards are linked: choose one.
    CHECK(f.activate(0, press, 2, {}));
    pass_pair(f.b);
    auto choice = event_choice_for(f.b, 0);
    CHECK(choice && choice->kind == event_choice_kind::exiled_card && choice->options.size() == 2);
    if (!choice) return;
    int forest = -1;
    for (std::size_t i = 0; i < choice->options.size(); ++i)
        if (choice->options[i].source_id == exiled(f.b, "Forest")) forest = static_cast<int>(i);
    CHECK(choose_game_event(f.b, 0, choice->id, forest));
    resolve_pending(f.b);
    CHECK(f.b.players[0].graveyard.size() == 1 && f.count(0, "Squire") == 1);   // a land card: a Squire
    // One left: no choice. A nonland card: no Squire.
    f.find(press)->tapped = false;
    CHECK(f.activate(0, press, 2, {}));
    resolve_pending(f.b);
    CHECK(!event_choice_for(f.b, 0) && f.b.players[0].graveyard.size() == 2 && f.count(0, "Squire") == 1);
    // None left: nothing.
    f.find(press)->tapped = false;
    CHECK(f.activate(0, press, 2, {}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].graveyard.size() == 2 && f.count(0, "Squire") == 1);
    // Declining the exile leaves the card in the graveyard.
    set_hand(f.b, 0, {f.get("Forest")});
    engine_detail::discard_cards(f.b, {f.b.players[0].hand.front().id});
    engine_detail::grant_priority(f.b, 0);
    for (int step = 0; step < 4; ++step) {
        if (trigger_choice_player(f.b) == 0) CHECK(choose_trigger(f.b, 0, 0));
        else if (const auto ask = optional_choice_for(f.b, 0)) CHECK(choose_optional(f.b, 0, ask->request_id, false));
        else if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
    }
    CHECK(f.b.players[0].graveyard.size() == 3 && !exiled(f.b, "Forest"));
}

void test_marked_exile(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int reaper = f.field(0, "Void Reaper");
    const int bear = f.field(1, "Grizzly Bear");
    set_hand(f.b, 1, {f.get("Lightning Bolt"), f.get("Forest")});
    engine_detail::discard_cards(f.b, {f.b.players[1].hand.front().id, f.b.players[1].hand.back().id});
    engine_detail::move_battlefield_to_graveyard(f.b, {bear});
    set_hand(f.b, 0, {f.get("Forest")});
    engine_detail::discard_cards(f.b, {f.b.players[0].hand.front().id});
    resolve_pending(f.b);
    CHECK(f.b.players[1].graveyard.empty() && f.b.players[0].graveyard.size() == 1);   // only the opponent's
    const int bolt = exiled(f.b, "Lightning Bolt");
    CHECK(bolt && exiled(f.b, "Grizzly Bear") && exiled(f.b, "Forest"));
    CHECK(f.b.exile_counters[bolt]["void"] == 1);
    // A card exiled some other way has no void counter.
    const int other = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    engine_detail::move_card(f.b, other, {zone::exile});
    CHECK(f.activate(0, reaper, 1, {}));
    CHECK(!f.object(reaper));
    pass_pair(f.b);
    const auto choice = event_choice_for(f.b, 0);
    CHECK(choice && choice->kind == event_choice_kind::exiled_card && choice->options.size() == 3);
    if (!choice) return;
    int bear_option = -1;
    for (std::size_t i = 0; i < choice->options.size(); ++i)
        if (choice->options[i].source_id == exiled(f.b, "Grizzly Bear")) bear_option = static_cast<int>(i);
    CHECK(choose_game_event(f.b, 0, choice->id, bear_option));
    resolve_pending(f.b);
    const int card = exiled(f.b, "Grizzly Bear");
    const auto options = temporary_cast_options(f.b, 0, card);
    CHECK(options.size() == 1 && temporary_cast_options(f.b, 0, bolt).empty());
    if (options.empty()) return;
    f.b.players[0].mana = {};
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, permitted_cast_action{card, options.front().id, {}, std::nullopt, {}}}));
    resolve_pending(f.b);
    CHECK(f.first(0, "Grizzly Bear") != 0);   // free, and under your control
    // The permission ends with the turn.
    advance_to(f.b, turn_step::cleanup);
    f.next_upkeep_of(1);
    CHECK(f.b.cast_permissions.empty() || temporary_cast_options(f.b, 0, bolt).empty());
}

// Casts `name` from player 0's hand with this cost choice; true if the cast was accepted.
bool cast_with(fixture& f, const std::string& name, const mana_pool& pool, const cost_choice& choice) {
    const int index = put_in_hand(f.b, 0, f.get(name));
    f.b.players[0].mana = pool;
    engine_detail::grant_priority(f.b, 0);
    return apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, choice}});
}

void test_first_spell_this_game(const std::vector<card>& deck, const std::vector<card>& all) {
    cost_choice free;
    free.option = 1;
    {
        fixture f(deck, all);
        const auto hand = f.hand(0);
        CHECK(cast_with(f, "Eager Start", {}, free));   // the first spell: free
        resolve_pending(f.b);
        CHECK(f.hand(0) == hand + 1 && f.b.players[0].spells_cast_this_game == 1);
        CHECK(!cast_with(f, "Eager Start", {}, free));   // not the second
        f.b.players[0].hand.pop_back();
        CHECK(cast_with(f, "Eager Start", pool_of(0, 0, 0, 0, 1, 2), {}));   // its mana cost still works
    }
    {   // The opponent's spells don't count; the count doesn't reset as turns pass.
        fixture f(deck, all);
        f.b.players[1].spells_cast_this_game = 3;
        f.b.players[0].spells_cast_this_game = 1;
        CHECK(!cast_with(f, "Eager Start", {}, free));
        f.b.players[0].hand.pop_back();
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        CHECK(f.b.players[0].spells_cast_this_game == 1);
        f.b.players[0].spells_cast_this_game = 0;
        CHECK(cast_with(f, "Eager Start", {}, free));
    }
}

void test_discarded_card_types(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const int x : {2, 3}) {
        fixture f(deck, all);
        set_hand(f.b, 0, {});
        put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        cost_choice with_x;
        with_x.x = x;
        CHECK(cast_with(f, "Sorting Rite", pool_of(0, 1, 0, 0, 0, x), with_x));
        resolve_pending(f.b);
        // X = 2: the two Bolts (one card type). X = 3: two Bolts and the Bear (two card types).
        CHECK(f.hand(0) == 0 && f.count(0, "Squire") == (x == 2 ? 1 : 2));
    }
}

void test_tap_artifact_for_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int adept = f.field(0, "Tinker Adept");
    const int ring = f.field(0, "Sol Ring");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Sol Ring");
    f.find(adept)->summoning_sick = true;   // its ability has no {T}: summoning sickness doesn't matter
    engine_detail::grant_priority(f.b, 0);
    cost_choice none;
    CHECK(!activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, none));   // something must be tapped
    cost_choice creature;
    creature.tap_ids = {bear};
    CHECK(!activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, creature));   // not an artifact
    cost_choice other;
    other.tap_ids = {theirs};
    CHECK(!activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, other));   // not one you control
    cost_choice two;
    two.tap_ids = {ring, ring};
    CHECK(!activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, two));
    cost_choice artifact;
    artifact.tap_ids = {ring};
    CHECK(activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, artifact));
    CHECK(f.b.players[0].mana.blue == 1 && f.find(ring)->tapped && !f.find(adept)->tapped);
    CHECK(!activate_mana_ability(f.b, 0, adept, 1, 0, std::nullopt, artifact));   // it's tapped now
    // Legal actions offer one mana action for each untapped artifact.
    std::size_t offered = 0;
    f.find(ring)->tapped = false;
    for (const auto& action : legal_game_actions(f.b, 0))
        if (const auto* mana = std::get_if<mana_action>(&action.payload); mana && mana->object_id == adept)
            offered += mana->choice.tap_ids == std::vector<int>{ring} ? 1 : 100;
    CHECK(offered == 1);
    // {1}: Shuffle your library.
    const int before = f.b.players[0].times_shuffled;
    CHECK(f.activate(0, adept, 2, {}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.b.players[0].times_shuffled == before + 1);
}

// "Whenever one or more permanent cards are put into your graveyard from anywhere while this has a
// -1/-1 counter on it": once for the cards moved together, wherever they came from.
void test_graveyard_batch(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
    CHECK(f.cast("Gloom Tide", pool_of(0, 0, 1, 0, 0, 0)));
    resolve_pending(f.b);
    const int tide = f.first(0, "Gloom Tide");
    CHECK(tide != 0 && f.find(tide)->counter_count("-1/-1") == 3 && f.power(tide) == 1);
    const auto pending = [&] {
        return std::count_if(f.b.priority.pending.begin(), f.b.priority.pending.end(),
                             [&](const stack_entry& each) { return each.source_object_id == tide; });
    };
    const auto settle = [&] {
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
    };
    // Two creature cards discarded and a land milled together: one trigger.
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Grizzly Bear")});
    const int forest = put_on_library_top(f.b, 0, f.get("Forest"));
    engine_detail::move_cards_simultaneously(f.b, {{hand[0], {zone::graveyard}, true},
                                                   {hand[1], {zone::graveyard}, true},
                                                   {forest, {zone::graveyard}}});
    CHECK(pending() == 1);
    settle();
    CHECK(f.find(tide)->counter_count("-1/-1") == 2);
    // A creature of yours dying, and a card from hand, together: still one.
    const int bear = f.field(0, "Grizzly Bear");
    const int another = set_hand(f.b, 0, {f.get("Grizzly Bear")}).front();
    engine_detail::move_cards_simultaneously(f.b, {{bear, {zone::graveyard}}, {another, {zone::graveyard}}});
    CHECK(pending() == 1);
    settle();
    CHECK(f.find(tide)->counter_count("-1/-1") == 1);
    // Not an instant card, not a token, not a card put into an opponent's graveyard.
    const int salve = set_hand(f.b, 0, {f.get("Healing Salve")}).front();
    const int theirs = f.field(1, "Grizzly Bear");
    const int token = f.field(0, "Squire");
    engine_detail::move_cards_simultaneously(f.b, {{salve, {zone::graveyard}}});
    CHECK(pending() == 0);
    engine_detail::move_cards_simultaneously(f.b, {{theirs, {zone::graveyard}}});
    CHECK(pending() == 0);
    engine_detail::move_cards_simultaneously(f.b, {{token, {zone::graveyard}}});
    CHECK(pending() == 0);
    // A creature card the opponent controls but you own goes to your graveyard.
    const int stolen = f.field(1, "Grizzly Bear");
    f.find(stolen)->identity.owner = 0;
    engine_detail::move_cards_simultaneously(f.b, {{stolen, {zone::graveyard}}});
    CHECK(pending() == 1);
    settle();
    CHECK(f.find(tide)->counter_count("-1/-1") == 0 && f.power(tide) == 4);
    // With no -1/-1 counter on it, it doesn't trigger.
    const int last = f.field(0, "Grizzly Bear");
    engine_detail::move_cards_simultaneously(f.b, {{last, {zone::graveyard}}});
    CHECK(pending() == 0);
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_draw_replacements SET token_card_id = NULL WHERE card_id = 640", "a token replacement with no token"},
        {"UPDATE card_draw_replacements SET token_card_id = 641 WHERE card_id = 640", "a token that isn't a token card"},
        {"UPDATE card_draw_replacements SET kind = 'skip', amount = 0 WHERE card_id = 640", "a skip with a token"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 641", "plus no cards"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 641", "extra draws for a permanent"},
        {"UPDATE card_static_abilities SET condition = 'delirium' WHERE card_id = 642", "a connive replacement with a condition"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 642", "a connive replacement with an amount"},
        {"UPDATE card_effects SET connive = 1 WHERE card_id = 642 AND position = 2", "a connive discard"},
        {"UPDATE card_effects SET connive = 1, target = 'opponent' WHERE card_id = 642 AND position = 1",
         "a connive draw for an opponent"},
        {"UPDATE card_static_abilities SET affects = NULL WHERE card_id = 643", "healing nothing"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 643", "healing others"},
        // Linked and marked exile.
        {"DELETE FROM card_static_abilities WHERE card_id = 644", "a linked exile nothing reads"},
        {"UPDATE card_static_abilities SET condition_count = 0 WHERE card_id = 644", "no card types"},
        {"UPDATE card_static_abilities SET condition_count = NULL WHERE card_id = 644", "card types without a count"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 644",
         "linked card types for other creatures"},
        {"UPDATE card_effects SET link = NULL WHERE card_id = 644", "card types of nothing linked"},
        {"UPDATE card_effects SET link = 'until_source_leaves' WHERE card_id = 644", "a graveyard card back to the battlefield"},
        {"UPDATE card_effects SET choice_filter = NULL WHERE card_id = 645 AND ability_index = 2", "linked cards of no kind"},
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 645 AND ability_index = 2", "an amount of no counter"},
        {"UPDATE card_effects SET then_toughness = NULL WHERE card_id = 645 AND ability_index = 2", "a power alone"},
        {"UPDATE card_effects SET then_power = -1 WHERE card_id = 645 AND ability_index = 2", "a negative power"},
        {"UPDATE card_effects SET then_power = 1, then_toughness = 1 WHERE card_id = 645 AND ability_index = 1",
         "a 1/1 that goes to exile"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 645 AND ability_index = 2", "a may on the return"},
        {"UPDATE card_effects SET event = 'triggered' WHERE card_id = 645 AND ability_index = 2", "a triggered return"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 646 AND ability_index = 1 AND event = 'triggered'",
         "exiling that card with a target"},
        {"UPDATE card_triggers SET event = 'player_attacks' WHERE card_id = 646", "exiling a card no event names"},
        {"UPDATE card_triggers SET once_per_batch = 1 WHERE card_id = 646", "exiling 'one or more' cards"},
        {"UPDATE card_effects SET condition = 'if_you_did' WHERE card_id = 646 AND event = 'triggered'",
         "a condition on that exile"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 646 AND action = 'linked_to_graveyard'",
         "a may on the graveyard move"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 646 AND action = 'linked_to_graveyard'",
         "an amount on the graveyard move"},
        {"DELETE FROM card_effects WHERE card_id = 646 AND action = 'linked_to_graveyard'",
         "a land card check with nothing moved"},
        {"UPDATE card_effects SET counter_kind = 'ice' WHERE card_id = 647", "a counter no replacement puts"},
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 647", "marked with nothing"},
        {"UPDATE card_zone_replacements SET exile_counter = NULL WHERE card_id = 647", "void counters never put"},
        {"UPDATE card_zone_replacements SET exile_counter = '' WHERE card_id = 647", "an empty counter"},
        {"UPDATE card_zone_replacements SET kind = 'enter_tapped' WHERE card_id = 647", "a counter on entering tapped"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 647", "playing a marked card with a target"},
        // The library and graveyard.
        {"UPDATE card_cost_options SET mana_cost = '{1}' WHERE card_id = 648", "a first spell that still costs mana"},
        {"UPDATE card_cost_options SET kind = 'kicker', mana_cost = '{1}' WHERE card_id = 648", "a first-spell kicker"},
        {"UPDATE card_cost_options SET life = 2 WHERE card_id = 648", "a first spell paid with life"},
        {"UPDATE card_effects SET amount_from = 'discarded_card_types' WHERE card_id = 649 AND position = 1",
         "drawing for each card type"},
        {"DELETE FROM card_effects WHERE card_id = 649 AND position = 2", "card types of no discard"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 649 AND position = 3", "an amount and card types"},
        {"UPDATE card_mana_abilities SET tap_source = 1 WHERE card_id = 650", "tapping the source and an artifact"},
        {"UPDATE card_mana_abilities SET tap_filter = 'tapped artifact' WHERE card_id = 650", "tapping a tapped artifact"},
        {"UPDATE card_mana_abilities SET tap_filter = 'artifact opponent_controls' WHERE card_id = 650",
         "tapping an opponent's artifact"},
        {"UPDATE card_mana_abilities SET sacrifice_source = 1 WHERE card_id = 650", "tapping and sacrificing"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 650", "shuffling an amount"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 650", "shuffling a creature"},
        {"UPDATE card_triggers SET if_source_counter = 'any' WHERE card_id = 651", "a counter of any kind"},
        {"UPDATE card_triggers SET if_source_counter = '' WHERE card_id = 651", "an empty counter kind"},
        {"UPDATE card_triggers SET event = 'enters' WHERE card_id = 651", "once_per_batch on enters"},
        {"UPDATE card_triggers SET once_per_batch = 0, event = 'enters' WHERE card_id = 651",
         "player 'you' on enters"},
    };
    expect_rejected_rows(rows, "lane W replacement rows");
}
}

void run_replacement_exile_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_draw_token_replacement(deck, all);
    test_extra_draws(deck, all);
    test_connive_extra_draw(deck, all);
    test_damage_heals(deck, all);
    test_linked_card_types(deck, all);
    test_linked_to_battlefield(deck, all);
    test_linked_to_graveyard(deck, all);
    test_marked_exile(deck, all);
    test_first_spell_this_game(deck, all);
    test_discarded_card_types(deck, all);
    test_tap_artifact_for_mana(deck, all);
    test_graveyard_batch(deck, all);
    test_rejected_rows();
}
