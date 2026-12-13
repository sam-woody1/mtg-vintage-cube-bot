// Behaviour tests for the Stage 6 part 2 cube cards: Equipment and Vehicles.
#include "abilities.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_search.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage6b_cards_with_tests = {
    "Stoneforge Mystic", "Lavaspur Boots", "Skullclamp", "Lightning Greaves", "Reckoner Bankbuster",
    "Smuggler's Copter"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int player, int source, int index, std::vector<target> targets = {}, std::vector<int> crew = {}) {
        engine_detail::grant_priority(b, player);
        activation_payment payment;
        payment.choice.tap_ids = std::move(crew);
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), payment}});
    }
    bool equip(int equipment, int creature, const mana_pool& pool) {
        b.players[0].mana = pool;
        if (!activate(0, equipment, 1, {at(creature)})) return false;
        resolve_pending(b);
        return true;
    }
    int attached(int id) const { return find_permanent(b, id)->attached_to; }
    int power(int id) const { return current_power(b, *find_permanent(b, id)); }
    int toughness(int id) const { return current_toughness(b, *find_permanent(b, id)); }
    bool has(int id, keyword ability) const { return current_has_keyword(b, *find_permanent(b, id), ability); }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    void main_phase() {
        advance_to(b, turn_step::main1);
        b.players[0].hand.clear();
    }
};

void test_stoneforge_mystic(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Stoneforge Mystic";
    for (const bool search : {true, false}) {
        fixture f(deck, all);
        f.main_phase();
        put_on_library_top(f.b, 0, f.get("Skullclamp"));
        CHECK(f.start(0, name, pool_of(1, 0, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        const auto ask = optional_choice_for(f.b, 0);
        report(ask.has_value(), name, "you may search your library");
        if (ask) CHECK(choose_optional(f.b, 0, ask->request_id, search));
        if (!search) {
            report(!library_search_for(f.b, 0) && f.b.players[0].hand.empty(), name, "declined: no search");
            continue;
        }
        const auto view = library_search_for(f.b, 0);
        report(view && std::all_of(view->options.begin(), view->options.end(),
                                   [](const library_search_option& each) { return each.name == "Skullclamp"; }) &&
               !view->options.empty(), name, "for an Equipment card");
        if (!view || view->options.empty()) continue;
        CHECK(choose_library_card(f.b, 0, view->request_id, view->options.front().object_id));
        resolve_pending(f.b);
        report(f.named(f.b.players[0].hand, "Skullclamp") == 1, name, "put it into your hand");
        // {1}{W}, {T}: You may put an Equipment card from your hand onto the battlefield.
        const int mystic = f.first(0, name);
        find_permanent(f.b, mystic)->summoning_sick = false;
        put_in_hand(f.b, 0, f.get("Grizzly Bear"));
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        CHECK(f.activate(0, mystic, 2));
        resolve_pending(f.b);
        const auto pick = hand_choice_for(f.b, 0);
        report(pick && pick->put_onto_battlefield && pick->min == 0 &&
               std::count_if(pick->cards.begin(), pick->cards.end(), [](const hand_choice_card& each) {
                   return each.eligible;
               }) == 1, name, "you may put an Equipment card (only) from your hand");
        int clamp = 0;
        if (pick)
            for (const auto& each : pick->cards)
                if (each.eligible) clamp = each.object_id;
        if (pick && clamp) CHECK(choose_hand_cards(f.b, 0, pick->request_id, {clamp}));
        resolve_pending(f.b);
        report(f.count(0, "Skullclamp") == 1 && find_permanent(f.b, mystic)->tapped, name,
               "onto the battlefield");
    }
}

void test_lavaspur_boots(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lavaspur Boots";
    for (const bool they_pay : {false, true}) {
        fixture f(deck, all);
        f.main_phase();
        const int boots = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        find_permanent(f.b, bear)->summoning_sick = true;
        report(!f.equip(boots, bear, {}), name, "equip {1}");
        report(f.equip(boots, bear, pool_of(0, 0, 0, 0, 0, 1)) && f.attached(boots) == bear, name, "attach");
        report(f.power(bear) == 3 && f.toughness(bear) == 2 && f.has(bear, keyword::haste), name,
               "equipped creature gets +1/+0 and has haste");
        // Equip only as a sorcery: not with a spell on the stack.
        const int other = f.field(0, "Grizzly Bear");
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(f.field(1, "Grizzly Bear"))}) > 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(!f.activate(0, boots, 1, {at(other)}), name, "equip only as a sorcery");
        resolve_pending(f.b);
        // Ward {1}: an opponent's spell targeting it is countered unless they pay {1}.
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
        CHECK(pass_pair(f.b));
        const auto request = mana_payment_for(f.b, 1);
        report(request.has_value(), name, "ward {1}");
        if (!request) continue;
        f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {1, payment_action{request->request_id, they_pay}}));
        resolve_pending(f.b);
        report((find_permanent(f.b, bear) == nullptr) == they_pay, name,
               they_pay ? "paid: the Bolt resolves" : "not paid: the Bolt is countered");
    }
    // Your own spells don't trigger ward.
    fixture f(deck, all);
    f.main_phase();
    const int boots = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.equip(boots, bear, pool_of(0, 0, 0, 0, 0, 1)));
    CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear), name, "ward is for an opponent's spells");
}

void test_skullclamp(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Skullclamp";
    fixture f(deck, all);
    f.main_phase();
    const int clamp = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!f.activate(0, clamp, 1, {at(f.field(1, "Grizzly Bear"))}), name, "equip: target creature you control");
    report(f.equip(clamp, bear, pool_of(0, 0, 0, 0, 0, 1)), name, "equip {1}");
    report(f.power(bear) == 3 && f.toughness(bear) == 1, name, "equipped creature gets +1/-1");
    // A 1/1 dies at once: draw two.
    const int token = f.field(0, "Pilot");
    report(f.equip(clamp, token, pool_of(0, 0, 0, 0, 0, 1)) && !find_permanent(f.b, token), name,
           "a 1/1 equipped becomes 2/0 and dies");
    report(f.b.players[0].hand.size() == 2, name, "whenever equipped creature dies, draw two cards");
    report(find_permanent(f.b, clamp) && f.attached(clamp) == 0 && f.power(bear) == 2, name,
           "it stays on the battlefield, unattached");
    // Dying while not equipped: no draw.
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 2, name, "only the equipped creature");
}

void test_lightning_greaves(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lightning Greaves";
    fixture f(deck, all);
    f.main_phase();
    const int greaves = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, bear)->summoning_sick = true;
    report(f.equip(greaves, bear, {}) && f.attached(greaves) == bear, name, "equip {0}");
    report(f.has(bear, keyword::haste) && f.has(bear, keyword::shroud) && f.power(bear) == 2, name,
           "equipped creature has haste and shroud");
    report(!f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}), name,
           "shroud: not even your own spells target it");
    advance_to(f.b, turn_step::declare_attackers);
    report(declare_attackers(f.b, {f.index_of(0, bear)}), name, "haste: it attacks the turn it came");
}

void test_reckoner_bankbuster(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Reckoner Bankbuster";
    fixture f(deck, all);
    f.main_phase();
    CHECK(f.start(0, name, pool_of(0, 0, 0, 0, 0, 2)) > 0);
    resolve_pending(f.b);
    const int bank = f.first(0, name);
    report(f.counters(bank, "charge") == 3, name, "enters with three charge counters");
    report(!current_has_type(f.b, *find_permanent(f.b, bank), card_type::creature), name, "a Vehicle isn't a creature");
    for (int i = 0; i < 3; ++i) {
        find_permanent(f.b, bank)->tapped = false;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, bank, 1));
        resolve_pending(f.b);
        const bool last = i == 2;
        report(f.b.players[0].hand.size() == static_cast<std::size_t>(i + 1), name,
               "{2}, {T}, Remove a charge counter: Draw a card");
        report((f.count(0, "Treasure") == 1 && f.count(0, "Pilot") == 1) == last, name,
               last ? "then if there are no charge counters, a Treasure and a Pilot"
                    : "while it has charge counters, no tokens");
    }
    find_permanent(f.b, bank)->tapped = false;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(!f.activate(0, bank, 1), name, "no charge counter to remove");
    // Crew 3: the 1/1 Pilot crews as 3.
    const int pilot = f.first(0, "Pilot");
    report(f.power(pilot) == 1 && f.toughness(pilot) == 1 && find_permanent(f.b, pilot)->source->token, name,
           "a 1/1 Pilot token");
    report(f.activate(0, bank, 2, {}, {pilot}), name, "the Pilot crews Vehicles as though its power were 2 greater");
    resolve_pending(f.b);
    report(current_has_type(f.b, *find_permanent(f.b, bank), card_type::creature) && f.power(bank) == 4 &&
           f.toughness(bank) == 4, name, "crewed: a 4/4 artifact creature");
    fixture g(deck, all);
    g.main_phase();
    const int other = g.field(0, name);
    const int bear = g.field(0, "Grizzly Bear");
    report(!g.activate(0, other, 2, {}, {bear}), name, "crew 3: a 2-power creature isn't enough");
}

void test_smugglers_copter(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Smuggler's Copter";
    fixture f(deck, all);
    f.main_phase();
    const int copter = f.field(0, name);
    const int pilot = f.field(0, "Pilot");
    put_in_hand(f.b, 0, f.get("Forest"));
    report(f.activate(0, copter, 3, {}, {pilot}), name, "crew 1");
    resolve_pending(f.b);
    report(f.power(copter) == 3 && f.toughness(copter) == 3 && f.has(copter, keyword::flying), name,
           "a 3/3 flier");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, copter)}));
    resolve_pending(f.b);
    const auto ask = optional_choice_for(f.b, 0);
    report(ask.has_value(), name, "whenever it attacks, you may draw");
    if (ask) CHECK(choose_optional(f.b, 0, ask->request_id, true));
    resolve_pending(f.b);
    const auto discard = hand_choice_for(f.b, 0);
    report(discard && discard->min == 1, name, "if you do, discard a card");
    if (discard) CHECK(choose_hand_cards(f.b, 0, discard->request_id, {discard->cards.front().object_id}));
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 1 && f.b.players[0].graveyard.size() == 1, name, "draw then discard");
    // Blocks: the same, on the opponent's turn.
    fixture g(deck, all);
    const int theirs = g.field(1, "Grizzly Bear");
    const int blocker = g.field(0, name);
    const int crew = g.field(0, "Pilot");
    g.next_upkeep_of(1);
    advance_to(g.b, turn_step::main1);
    put_in_hand(g.b, 0, g.get("Forest"));
    report(g.activate(0, blocker, 3, {}, {crew}), name, "crew at instant speed");
    resolve_pending(g.b);
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(1, theirs)}));
    advance_to(g.b, turn_step::declare_blockers);
    CHECK(declare_blockers(g.b, {{g.index_of(0, blocker), theirs}}));
    resolve_pending(g.b);
    const auto loot = optional_choice_for(g.b, 0);
    report(loot.has_value(), name, "whenever it blocks, you may draw");
    if (loot) CHECK(choose_optional(g.b, 0, loot->request_id, false));
    resolve_pending(g.b);
    report(!hand_choice_for(g.b, 0) && g.b.players[0].hand.size() == 1, name, "declined: no draw, no discard");
}
}

void run_cube_stage6b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 6 part 2\n";
    test_stoneforge_mystic(deck, all);
    test_lavaspur_boots(deck, all);
    test_skullclamp(deck, all);
    test_lightning_greaves(deck, all);
    test_reckoner_bankbuster(deck, all);
    test_smugglers_copter(deck, all);
}
