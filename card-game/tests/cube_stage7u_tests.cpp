// Behaviour tests for the Stage 7 part 6 (lane R) cube cards: Equipment and attachments.
// Nettlecyst, Kaldra Compleat, Sword of the Meek, Iron Man Armor, Lion Sash, Thieving Skydiver,
// Tony Stark, Esika's Chariot, The Fantasticar and Urza's Saga.
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7u_cards_with_tests = {
    "Nettlecyst", "Kaldra Compleat", "Sword of the Meek", "Iron Man Armor", "Lion Sash", "Thieving Skydiver",
    "Tony Stark // The Invincible Iron Man", "Esika's Chariot", "The Fantasticar", "Urza's Saga"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    int attached(int id) const { return object(id) ? object(id)->attached_to : -1; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    bool creature(int id) const { return object(id) && current_has_type(b, *object(id), card_type::creature); }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool,
                  std::vector<int> crew = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        activation_payment payment;
        payment.choice.tap_ids = std::move(crew);
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), payment}});
    }
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    // Resolves everything, answering each "you may" with `accept`; how many were asked.
    int settle(bool accept) {
        int asked = 0;
        for (int i = 0; i < 30; ++i) {
            resolve_pending(b);
            const auto ask = optional_choice_for(b, 0);
            if (!ask) break;
            ++asked;
            CHECK(choose_optional(b, 0, ask->request_id, accept));
        }
        return asked;
    }
    void attack(const std::vector<int>& attackers) {
        advance_to(b, turn_step::declare_attackers);
        std::vector<int> indexes;
        for (int id : attackers) indexes.push_back(index_of(0, id));
        CHECK(declare_attackers(b, indexes, {}));
    }
};

void test_nettlecyst(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Nettlecyst";
    fixture f(deck, all);
    f.field(0, "Sol Ring");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 3)), name, "casts for {3}");
    const int cyst = f.first(0, name);
    const int germ = f.first(0, "Phyrexian Germ");
    report(cyst && germ && f.attached(cyst) == germ && f.object(germ)->source->token, name,
           "living weapon: a Germ token, with it attached");
    report(f.power(germ) == 2 && f.toughness(germ) == 2, name, "+1/+1 for each artifact (two) you control");
    f.field(1, "Sol Ring");   // an opponent's doesn't count
    f.field(0, "Underworld Breach");   // an enchantment does
    report(f.power(germ) == 3 && f.toughness(germ) == 3, name, "and/or enchantment");
    const int bear = f.field(0, "Grizzly Bear");
    report(f.activate(0, cyst, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)), name, "equip {2}");
    resolve_pending(f.b);
    report(f.attached(cyst) == bear && f.power(bear) == 5 && !f.object(germ), name,
           "the Bear gets +3/+3; the 0/0 Germ dies");
}

void test_kaldra_compleat(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Kaldra Compleat";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 7)), name, "casts for {7}");
    const int kaldra = f.first(0, name);
    const int germ = f.first(0, "Phyrexian Germ");
    report(kaldra && germ && f.attached(kaldra) == germ, name, "living weapon");
    report(f.has(kaldra, keyword::indestructible), name, "the Equipment is indestructible");
    report(f.power(germ) == 5 && f.toughness(germ) == 5 && f.has(germ, keyword::first_strike) &&
               f.has(germ, keyword::trample) && f.has(germ, keyword::indestructible) && f.has(germ, keyword::haste),
           name, "+5/+5, first strike, trample, indestructible and haste");
    // Haste: it attacks the turn it was made. A creature it deals combat damage to is exiled.
    const int atraxa = f.field(1, "Atraxa, Grand Unifier");
    f.attack({germ});
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_blockers);
    CHECK(declare_blockers(f.b, {{f.index_of(1, atraxa), germ}}));
    advance_to(f.b, turn_step::main2);
    report(!f.object(atraxa) && f.in_zone(f.b.exile, "Atraxa, Grand Unifier"), name,
           "the 7/7 blocker survives the damage and is exiled");
    report(f.object(germ) != nullptr, name, "the Germ survives");
    // The Equipment is the trigger's source: unattached, its old creature has nothing.
    fixture g(deck, all);
    const int bear = g.field(0, "Grizzly Bear");
    const int other = g.field(0, name);
    const int blocker = g.field(1, "Atraxa, Grand Unifier");
    g.attack({bear});
    resolve_pending(g.b);
    advance_to(g.b, turn_step::declare_blockers);
    CHECK(declare_blockers(g.b, {{g.index_of(1, blocker), bear}}));
    advance_to(g.b, turn_step::main2);
    report(g.object(blocker) != nullptr && g.object(other) != nullptr, name, "only the equipped creature's damage");
}

void test_sword_of_the_meek(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sword of the Meek";
    {
        fixture f(deck, all);
        const int sword = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        report(f.activate(0, sword, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)), name, "equip {2}");
        resolve_pending(f.b);
        report(f.power(bear) == 3 && f.toughness(bear) == 4, name, "+1/+2");
    }
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        f.b.players[0].graveyard.clear();
        const int card_id = add_to_graveyard(f.b, 0, f.get(name));
        (void)card_id;
        // A 2/2 entering doesn't trigger it.
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) && f.settle(true) == 0, name,
               "not for a 2/2");
        // A 1/1 creature you control entering does.
        report(f.cast("Mother of Runes", pool_of(1, 0, 0, 0, 0, 0)), name, "a 1/1 enters");
        report(f.settle(accept) == 1, name, "you may return it");
        const int mother = f.first(0, "Mother of Runes");
        const int sword = f.first(0, name);
        if (accept) {
            report(sword && f.attached(sword) == mother && f.power(mother) == 2 && f.toughness(mother) == 3 &&
                       !f.in_zone(f.b.players[0].graveyard, name),
                   name, "returned to the battlefield, attached to it");
        } else {
            report(!sword && f.in_zone(f.b.players[0].graveyard, name), name, "declined: it stays");
        }
    }
    {   // Only from your own graveyard, for your own creatures.
        fixture f(deck, all);
        f.b.players[1].graveyard.clear();
        add_to_graveyard(f.b, 1, f.get(name));
        report(f.cast("Mother of Runes", pool_of(1, 0, 0, 0, 0, 0)) && f.settle(true) == 0 &&
                   !optional_choice_for(f.b, 1) && f.in_zone(f.b.players[1].graveyard, name),
               name, "an opponent's 1/1 doesn't trigger their Sword");
    }
}

void test_iron_man_armor(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Iron Man Armor";
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    f.field(0, "Sol Ring");
    report(f.start(0, name, pool_of(0, 0, 0, 0, 0, 3)) > 0, name, "casts for {3}");
    CHECK(pass_pair(f.b));
    const int armor = f.first(0, name);
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name,
           "the enters trigger targets a creature you control");
    resolve_pending(f.b);
    report(f.attached(armor) == bear && f.power(bear) == 4 && f.toughness(bear) == 3 && f.has(bear, keyword::flying),
           name, "attached: +2/+1 and flying");
    // {2}: a 0/0 Construct Hero artifact creature with flying, +1/+1 for each artifact you control.
    report(f.activate(0, armor, 1, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "{2}: animate");
    resolve_pending(f.b);
    report(f.creature(armor) && f.power(armor) == 2 && f.toughness(armor) == 2 && f.has(armor, keyword::flying) &&
               current_has_subtype(f.b, *f.object(armor), "Construct") &&
               current_has_subtype(f.b, *f.object(armor), "Hero"),
           name, "a 2/2 (two artifacts) Construct Hero with flying");
    report(f.attached(armor) == 0 && f.power(bear) == 2, name, "as a creature it becomes unattached");
    // Already a creature: nothing happens.
    report(f.activate(0, armor, 1, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "again");
    resolve_pending(f.b);
    report(f.power(armor) == 2 && f.toughness(armor) == 2, name, "if it isn't a creature: no second bonus");
    f.next_upkeep_of(1);
    report(!f.creature(armor), name, "until end of turn");
    // Equip {2}, as a sorcery.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.activate(0, armor, 2, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)), name, "equip {2}");
    resolve_pending(f.b);
    report(f.attached(armor) == bear, name, "equipped");
}

void test_lion_sash(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lion Sash";
    fixture f(deck, all);
    const int sash = f.field(0, name);
    f.b.players[1].graveyard.clear();
    const int bear_card = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const int bolt_card = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    report(f.activate(0, sash, 1, {in_graveyard(bolt_card)}, pool_of(1, 0, 0, 0, 0, 0)), name, "{W}: exile a card");
    resolve_pending(f.b);
    report(f.in_zone(f.b.exile, "Lightning Bolt") && f.counters(sash, "+1/+1") == 0, name,
           "an instant card: no counter");
    report(f.activate(0, sash, 1, {in_graveyard(bear_card)}, pool_of(1, 0, 0, 0, 0, 0)), name, "again");
    resolve_pending(f.b);
    report(f.in_zone(f.b.exile, "Grizzly Bear") && f.counters(sash, "+1/+1") == 1 && f.power(sash) == 2, name,
           "a permanent card: a +1/+1 counter");
    // Reconfigure {2}: attach to target creature you control, as a sorcery.
    const int bear = f.field(0, "Grizzly Bear");
    report(!f.activate(0, sash, 3, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "unattach only while attached");
    report(!f.activate(0, sash, 2, {at(sash)}, pool_of(0, 0, 0, 0, 0, 2)), name, "not to itself");
    report(f.activate(0, sash, 2, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)), name, "reconfigure: attach");
    resolve_pending(f.b);
    report(f.attached(sash) == bear && !f.creature(sash) && !current_has_subtype(f.b, *f.object(sash), "Cat") &&
               current_has_subtype(f.b, *f.object(sash), "Equipment"),
           name, "attached, it isn't a creature and has no creature types");
    report(f.power(bear) == 3 && f.toughness(bear) == 3, name, "+1/+1 for each +1/+1 counter on it");
    report(f.activate(0, sash, 1, {in_graveyard(add_to_graveyard(f.b, 1, f.get("Forest")))}, pool_of(1, 0, 0, 0, 0, 0)),
           name, "exile a land card");
    resolve_pending(f.b);
    report(f.power(bear) == 4, name, "a second counter");
    report(f.activate(0, sash, 3, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "reconfigure: unattach");
    resolve_pending(f.b);
    report(f.attached(sash) == 0 && f.creature(sash) && f.power(sash) == 3 && f.power(bear) == 2, name,
           "a 3/3 creature again");
    // Attached, it is unattached when the creature leaves; then it is a creature.
    CHECK(f.activate(0, sash, 2, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)));
    resolve_pending(f.b);
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Swords to Plowshares", pool_of(1, 0, 0, 0, 0, 0), {at(bear)}) > 0);
    resolve_pending(f.b);
    report(!f.object(bear) && f.attached(sash) == 0 && f.creature(sash), name, "the creature leaves: a creature again");
}

void test_thieving_skydiver(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Thieving Skydiver";
    {   // Kicked with X 1: gains control of an artifact with mana value 1 or less, attaching Equipment.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int boots = f.field(1, "Lavaspur Boots");
        const int sword = f.field(1, "Sword of the Meek");
        find_permanent(f.b, boots)->attached_to = bear;
        engine_detail::grant_priority(f.b, 0);
        cost_choice kicked;
        kicked.kicked = true;
        report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 1), {}, kicked) == 0, name, "X can't be 0");
        f.b.players[0].hand.clear();
        kicked.x = 1;
        report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 1), {}, kicked) == 0, name, "kicker {X} is paid");
        f.b.players[0].hand.clear();
        report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 2), {}, kicked) > 0, name, "kicker {X}, X = 1");
        CHECK(pass_pair(f.b));
        const int diver = f.first(0, name);
        report(diver && f.has(diver, keyword::flying) && f.b.priority.pending.size() == 1, name,
               "flying; it was kicked, so the enters trigger waits for a target");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(sword)}}}), name, "not mana value 2");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "an artifact");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(boots)}}}), name, "the Boots (mana value 1)");
        resolve_pending(f.b);
        report(f.first(0, "Lavaspur Boots") == boots && f.attached(boots) == diver && f.power(diver) == 3 &&
                   f.has(diver, keyword::haste) && f.power(bear) == 2,
               name, "gains control of it and attaches it to itself");
    }
    {   // A non-Equipment artifact isn't attached; with X 2 a mana value 2 artifact can be taken.
        fixture f(deck, all);
        const int sol = f.field(1, "Sol Ring");
        const int sword = f.field(1, "Sword of the Meek");
        cost_choice kicked;
        kicked.kicked = true;
        kicked.x = 2;
        CHECK(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 3), {}, kicked) > 0);
        CHECK(pass_pair(f.b));
        report(apply_game_action(f.b, {0, trigger_action{0, {at(sol)}}}), name, "X 2: a target");
        resolve_pending(f.b);
        report(f.first(0, "Sol Ring") == sol && f.attached(sol) == 0 && f.first(1, "Sword of the Meek") == sword,
               name, "Sol Ring is taken, not attached");
    }
    {   // Not kicked: no trigger.
        fixture f(deck, all);
        f.field(1, "Sol Ring");
        CHECK(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 1), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        report(f.first(0, name) && f.b.priority.pending.empty() && f.b.priority.stack.empty() &&
                   f.first(1, "Sol Ring"),
               name, "unkicked: no trigger");
    }
}

void test_tony_stark(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tony Stark // The Invincible Iron Man";
    fixture f(deck, all);
    const int tony = f.field(0, "Tony Stark");
    for (const char* each : {"Forest", "Sol Ring", "Grizzly Bear", "Lightning Bolt"})
        put_on_library_top(f.b, 0, f.get(each));
    report(f.power(tony) == 1 && f.toughness(tony) == 3, name, "a 1/3");
    report(f.activate(0, tony, 1, {}, pool_of(0, 0, 0, 0, 0, 1)), name, "{1}, {T}: look at the top four");
    resolve_pending(f.b);
    const auto look = library_look_for(f.b, 0);
    report(look && look->cards.size() == 4 && look->spec.bottom_random &&
               std::count_if(look->cards.begin(), look->cards.end(),
                             [](const library_look_card& each) { return each.can_take; }) == 1,
           name, "only the artifact card may be taken; the rest go to the bottom in a random order");
    if (look) {
        library_look_choice choice;
        for (const auto& each : look->cards)
            (each.can_take ? choice.hand : choice.bottom).push_back(each.object_id);
        CHECK(apply_game_action(f.b, {0, look_action{look->request_id, choice}}));
    }
    resolve_pending(f.b);
    report(f.in_zone(f.b.players[0].hand, "Sol Ring") && f.object(tony)->tapped, name, "Sol Ring to hand");
    f.b.players[0].hand.clear();
    f.object(tony);
    find_permanent(f.b, tony)->tapped = false;
    report(f.activate(0, tony, 2, {}, pool_of(0, 1, 0, 1, 0, 4)), name, "{4}{U}{R}: transform");
    resolve_pending(f.b);
    report(f.object(tony) && f.object(tony)->source->card_name == "The Invincible Iron Man" && f.power(tony) == 5 &&
               f.has(tony, keyword::flying) && f.has(tony, keyword::haste),
           name, "The Invincible Iron Man: a 5/5 with flying and haste");
    // At the beginning of combat on your turn: you may put an artifact card from your hand onto the
    // battlefield; an Equipment is attached to it.
    put_in_hand(f.b, 0, f.get("Skullclamp"));
    put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    const auto pick = hand_choice_for(f.b, 0);
    report(pick && pick->put_onto_battlefield && pick->min == 0 &&
               std::count_if(pick->cards.begin(), pick->cards.end(),
                             [](const hand_choice_card& each) { return each.eligible; }) == 1,
           name, "you may put an artifact card (only) from your hand");
    int clamp = 0;
    if (pick)
        for (const auto& each : pick->cards)
            if (each.eligible) clamp = each.object_id;
    if (pick && clamp) CHECK(choose_hand_cards(f.b, 0, pick->request_id, {clamp}));
    resolve_pending(f.b);
    const int on_field = f.first(0, "Skullclamp");
    report(on_field && f.attached(on_field) == tony && f.power(tony) == 6 && f.toughness(tony) == 4, name,
           "Skullclamp, attached to it");
    // A non-Equipment artifact isn't attached; declining puts nothing.
    f.next_upkeep_of(0);
    put_in_hand(f.b, 0, f.get("Sol Ring"));
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    const auto again = hand_choice_for(f.b, 0);
    report(static_cast<bool>(again), name, "asked again next turn");
    if (again)
        for (const auto& each : again->cards)
            if (each.eligible) CHECK(choose_hand_cards(f.b, 0, again->request_id, {each.object_id}));
    resolve_pending(f.b);
    const int ring = f.first(0, "Sol Ring");
    report(ring && f.attached(ring) == 0 && f.attached(on_field) == tony, name, "Sol Ring isn't attached");
}

void test_esikas_chariot(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Esika's Chariot";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 1, 3)), name, "casts for {3}{G}");
    const int chariot = f.first(0, name);
    report(chariot && f.count(0, "Cat") == 2 && !f.creature(chariot), name, "two 2/2 Cat tokens; a noncreature Vehicle");
    std::vector<int> cats;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Cat") cats.push_back(each.id);
    CHECK(cats.size() == 2);
    if (cats.size() != 2) return;
    report(f.power(cats[0]) == 2 && f.toughness(cats[0]) == 2 && f.object(cats[0])->source->token, name, "2/2 tokens");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(!f.activate(0, chariot, 3, {}, {}, {cats[0]}), name, "crew 4: one Cat isn't enough");
    report(f.activate(0, chariot, 3, {}, {}, cats), name, "crew 4 with both Cats");
    resolve_pending(f.b);
    report(f.creature(chariot) && f.power(chariot) == 4, name, "it becomes a 4/4 artifact creature");
    f.attack({chariot});
    report(apply_game_action(f.b, {0, trigger_action{0, {at(cats[0])}}}), name, "the attack trigger targets a token");
    resolve_pending(f.b);
    report(f.count(0, "Cat") == 3, name, "a token copy of it");
    const int bear = f.field(0, "Grizzly Bear");
    (void)bear;
}

void test_the_fantasticar(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Fantasticar";
    const target opponent = [] { target t; t.player_index = 1; return t; }();
    {
        fixture f(deck, all);
        const int car = f.field(0, name);
        report(!f.creature(car) && f.has(car, keyword::flying), name, "a noncreature Vehicle with flying");
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        report(f.settle(true) == 1 && f.creature(car) && f.power(car) == 4, name,
               "a noncreature spell: it may become an artifact creature");
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) > 0);
        report(f.settle(true) == 0, name, "not for a creature spell");
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        report(f.settle(false) == 1, name, "the second noncreature spell");
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        report(f.settle(false) == 1 && f.object(car), name, "the third");
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        report(f.settle(true) == 2, name, "the fourth noncreature spell (the fifth spell) asks twice");
        report(!f.object(car) && f.in_zone(f.b.players[0].graveyard, name) && f.count(0, "Flying Construct") == 4,
               name, "sacrificed: four Construct tokens");
        const int construct = f.first(0, "Flying Construct");
        report(f.power(construct) == 4 && f.has(construct, keyword::flying) && f.has(construct, keyword::haste) &&
                   current_has_type(f.b, *f.object(construct), card_type::artifact),
               name, "4/4 artifact creatures with flying and haste");
    }
    {   // Until end of turn; declining the sacrifice keeps it.
        fixture f(deck, all);
        const int car = f.field(0, name);
        for (int i = 0; i < 4; ++i) {
            CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
            f.settle(i == 0);
        }
        report(f.object(car) && f.count(0, "Flying Construct") == 0 && f.creature(car), name,
               "declined: it stays");
        f.next_upkeep_of(1);
        report(!f.creature(car), name, "a creature until end of turn");
        // An opponent's spells don't count.
        engine_detail::grant_priority(f.b, 1);
        target me;
        me.player_index = 0;
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {me}) > 0);
        report(f.settle(true) == 0, name, "only your spells");
    }
}

void test_urzas_saga(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Urza's Saga";
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    report(f.start(0, name, {}) != 0, name, "played as a land");
    const int saga = f.first(0, name);
    report(saga && f.counters(saga, "lore") == 1, name, "with a lore counter");
    if (!saga) return;
    report(mana_abilities_of(f.b, *f.object(saga)).empty(), name, "no mana ability before chapter I resolves");
    resolve_pending(f.b);
    const auto abilities = mana_abilities_of(f.b, *f.object(saga));
    report(abilities.size() == 1 && abilities[0].options.size() == 1 &&
               abilities[0].options[0] == parse_mana_cost("{C}"),
           name, "I: it gains \"{T}: Add {C}.\"");
    report(!f.activate(0, saga, 5, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "no Construct ability yet");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.counters(saga, "lore") == 2 && mana_abilities_of(f.b, *f.object(saga)).size() == 1, name,
           "II after the draw step; it keeps the mana ability");
    f.field(0, "Sol Ring");
    report(f.activate(0, saga, 5, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "{2}, {T}: create a Construct");
    resolve_pending(f.b);
    const int construct = f.first(0, "Artifact Construct");
    report(construct && f.power(construct) == 2 && f.toughness(construct) == 2 &&
               current_has_type(f.b, *f.object(construct), card_type::artifact),
           name, "a 0/0 artifact Construct, +1/+1 for each artifact you control (two)");
    f.field(0, "Sol Ring");
    report(f.power(construct) == 3, name, "it grows with each artifact");
    // III: an artifact card with mana cost {0} or {1}, onto the battlefield; then it is sacrificed.
    for (const char* each : {"Walking Ballista", "Portable Hole", "Black Lotus", "Mishra's Bauble", "Grizzly Bear"})
        put_on_library_top(f.b, 0, f.get(each));
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::draw);
    for (int i = 0; i < 6 && !library_search_for(f.b, 0); ++i) advance_one(f.b);
    const auto view = library_search_for(f.b, 0);
    const auto offered = [&](const char* card_name) {
        return view && std::any_of(view->options.begin(), view->options.end(),
                                   [&](const library_search_option& each) { return each.name == card_name; });
    };
    report(offered("Black Lotus") && offered("Mishra's Bauble") && !offered("Walking Ballista") &&
               !offered("Portable Hole") && !offered("Grizzly Bear"),
           name, "III: {0} or {1} artifact cards only (not {X}{X} or {W})");
    if (view)
        for (const auto& each : view->options)
            if (each.name == "Black Lotus") CHECK(choose_library_card(f.b, 0, view->request_id, each.object_id));
    resolve_pending(f.b);
    report(f.first(0, "Black Lotus") != 0, name, "onto the battlefield");
    report(!f.object(saga) && f.in_zone(f.b.players[0].graveyard, name), name, "sacrificed after III");
}
}

void run_cube_stage7u_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 6 (lane R)\n";
    test_nettlecyst(deck, all);
    test_kaldra_compleat(deck, all);
    test_sword_of_the_meek(deck, all);
    test_iron_man_armor(deck, all);
    test_lion_sash(deck, all);
    test_thieving_skydiver(deck, all);
    test_tony_stark(deck, all);
    test_esikas_chariot(deck, all);
    test_the_fantasticar(deck, all);
    test_urzas_saga(deck, all);
}
