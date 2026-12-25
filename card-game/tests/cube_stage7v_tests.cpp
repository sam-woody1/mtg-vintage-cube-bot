// Behaviour tests for the Stage 7 part 6 (lane S) cube cards: copy effects and token makers.
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "test_support.h"
#include "triggers.h"
#include "zone_replacements.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7v_cards_with_tests = {
    "Phyrexian Metamorph", "Superior Spider-Man", "Fractured Identity", "Saheeli, Sublime Artificer",
    "Vaultborn Tyrant", "Ultron, Artificial Malevolence", "Shifting Woodland"};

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
    bool is(int id, card_type type) const { return object(id) && current_has_type(b, *object(id), type); }
    std::string name_of(int id) const { return object(id) ? object(id)->source->card_name : std::string{}; }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    bool activate(int source, int index, std::vector<target> targets = {}, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, 0);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{source, index, std::move(targets), {}}});
    }
    // Passes priority until a copy choice is asked of player 0 (or nothing is left to do).
    std::optional<zone_replacement_choice> copy_choice() {
        for (int i = 0; i < 20; ++i) {
            if (auto choice = zone_choice_for(b, 0)) return choice;
            const int chooser = trigger_choice_player(b);
            if (chooser >= 0) {
                if (!choose_trigger(b, chooser, 0)) break;
            } else if (b.priority.stack.empty() || !pass_pair(b)) {
                break;
            }
        }
        return zone_choice_for(b, 0);
    }
    // Answers a copy choice with the listed object `id` (0: enter as itself).
    bool copy(const zone_replacement_choice& choice, int id) {
        int selection = 0;
        for (std::size_t i = 0; i < choice.options.size(); ++i)
            if (choice.options[i].source_id == id) selection = static_cast<int>(i) + 1;
        return choose_zone_replacement(b, 0, choice.id, selection);
    }
    bool lists(const zone_replacement_choice& choice, int id) const {
        return std::any_of(choice.options.begin(), choice.options.end(),
                           [&](const zone_replacement_option& option) { return option.source_id == id; });
    }
};

void test_phyrexian_metamorph(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Phyrexian Metamorph";
    {   // A copy of a creature, and an artifact too; it leaves as Phyrexian Metamorph.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int ring = f.field(1, "Sol Ring");
        const int forest = f.field(0, "Forest");
        report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 3)) > 0, name, "casts for {3}{U}");
        const auto choice = f.copy_choice();
        report(choice && choice->kind == zone_choice_kind::copy && f.lists(*choice, bear) && f.lists(*choice, ring) &&
                   !f.lists(*choice, forest),
               name, "asks: any artifact or creature on the battlefield, not a land");
        if (!choice) return;
        report(f.copy(*choice, bear), name, "copies the opponent's Grizzly Bear");
        resolve_pending(f.b);
        const int copy = f.first(0, "Grizzly Bear");
        report(copy && f.power(copy) == 2 && f.toughness(copy) == 2 && f.is(copy, card_type::artifact) &&
                   f.is(copy, card_type::creature) && !f.object(copy)->source->token,
               name, "it is a 2/2 Grizzly Bear, an artifact in addition");
        engine_detail::move_battlefield_to_graveyard(f.b, {copy});
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].graveyard, name) != 0, name, "in the graveyard it is Phyrexian Metamorph");
    }
    {   // A copy of an artifact: Sol Ring's mana ability.
        fixture f(deck, all);
        f.field(1, "Sol Ring");
        f.b.players[0].life = 20;
        cost_choice life;
        life.phyrexian_life.push_back(true);
        const int index = put_in_hand(f.b, 0, f.get(name));
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
        report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, life}}), name,
               "casts for {3} and 2 life");
        const auto choice = f.copy_choice();
        if (!choice) return report(false, name, "asks what to copy");
        report(f.copy(*choice, choice->options.front().source_id), name, "copies Sol Ring");
        resolve_pending(f.b);
        const int ring = f.first(0, "Sol Ring");
        report(ring && !f.is(ring, card_type::creature) && f.b.players[0].life == 18, name,
               "a Sol Ring (not a creature); 2 life paid");
        report(tap_for_mana(f.b, 0, f.index_of(0, ring)) && f.b.players[0].mana.colorless == 2, name,
               "taps for {C}{C}");
    }
    {   // Entering as itself: a 0/0 that dies. With nothing to copy, nothing is asked.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        f.start(0, name, pool_of(0, 1, 0, 0, 0, 3));
        const auto choice = f.copy_choice();
        report(choice && f.copy(*choice, 0), name, "may enter as itself");
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].graveyard, name) != 0 && f.object(bear), name, "a 0/0: it dies");
        fixture g(deck, all);
        g.start(0, name, pool_of(0, 1, 0, 0, 0, 3));
        report(!g.copy_choice(), name, "nothing on the battlefield to copy: no choice");
    }
}

void test_superior_spider_man(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Superior Spider-Man";
    fixture f(deck, all);
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    report(f.start(0, name, pool_of(0, 1, 1, 0, 0, 2)) > 0, name, "casts for {2}{U}{B}");
    const auto choice = f.copy_choice();
    report(choice && f.lists(*choice, bear) && !f.lists(*choice, bolt), name,
           "asks: a creature card in any graveyard");
    if (!choice) return;
    report(f.copy(*choice, bear), name, "copies the Grizzly Bear card");
    resolve_pending(f.b);
    const int spider = f.first(0, name);
    const auto now = spider ? current_characteristics(f.b, *f.object(spider)) : permanent_characteristics{};
    const auto has = [&](const char* subtype) {
        return std::find(now.subtypes.begin(), now.subtypes.end(), subtype) != now.subtypes.end();
    };
    report(spider && f.power(spider) == 4 && f.toughness(spider) == 4 && has("Spider") &&
               has("Human") && has("Hero"),
           name, "named Superior Spider-Man, a 4/4 Spider Human Hero");
    report(f.in_zone(f.b.exile, "Grizzly Bear") != 0 && f.b.players[1].graveyard.empty(), name,
           "when he does, the copied card is exiled");
}

void test_fractured_identity(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fractured Identity";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int forest = f.field(1, "Forest");
        report(!f.start(0, name, pool_of(1, 1, 0, 0, 0, 3), {at(forest)}), name, "not a land");
        f.b.players[0].hand.clear();
        report(f.cast(name, pool_of(1, 1, 0, 0, 0, 3), {at(bear)}), name, "casts at the opponent's creature");
        const int token = f.first(0, "Grizzly Bear");
        report(!f.object(bear) && f.in_zone(f.b.exile, "Grizzly Bear") && token && f.object(token)->source->token &&
                   f.count(1, "Grizzly Bear") == 0,
               name, "exiled; you (not its controller) get a token copy");
    }
    {   // Your own permanent: the opponent gets the copy.
        fixture f(deck, all);
        const int ring = f.field(0, "Sol Ring");
        report(f.cast(name, pool_of(1, 1, 0, 0, 0, 3), {at(ring)}), name, "casts at your own artifact");
        report(!f.object(ring) && f.count(1, "Sol Ring") == 1 && f.count(0, "Sol Ring") == 0, name,
               "the opponent gets the token");
    }
}

void test_saheeli(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Saheeli, Sublime Artificer";
    fixture f(deck, all);
    const int saheeli = f.field(0, name);

    find_permanent(f.b, saheeli)->counters["loyalty"] = 5;
    report(f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1)) && f.count(0, "Servo") == 1, name,
           "a noncreature spell: a Servo");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.count(0, "Servo") == 1, name,
           "a creature spell: none");
    const int servo = f.first(0, "Servo");
    const int bear = f.first(0, "Grizzly Bear");
    const int ring = f.first(0, "Sol Ring");
    report(!f.activate(saheeli, 2, {at(bear), at(servo)}), name, "the first target is an artifact");
    report(!f.activate(saheeli, 2, {at(servo), at(servo)}), name, "another target");
    report(f.activate(saheeli, 2, {at(servo), at(bear)}), name, "-2");
    resolve_pending(f.b);
    report(f.name_of(servo) == "Grizzly Bear" && f.power(servo) == 2 && f.is(servo, card_type::artifact) &&
               f.object(servo)->source->token && f.counters(saheeli, "loyalty") == 3,
           name, "the Servo is a Grizzly Bear (an artifact too) until end of turn");
    report(f.object(ring) && f.name_of(ring) == "Sol Ring", name, "the other artifact is unchanged");
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::upkeep);
    report(f.name_of(servo) == "Servo" && f.power(servo) == 1, name, "at end of turn it is a Servo again");
}

void test_vaultborn_tyrant(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Vaultborn Tyrant";
    fixture f(deck, all);
    const auto hand = f.b.players[0].hand.size();
    report(f.cast(name, pool_of(0, 0, 0, 0, 2, 5)) && f.b.players[0].life == 23 &&
               f.b.players[0].hand.size() == hand + 1,
           name, "it enters: gain 3 life and draw a card");
    const int tyrant = f.first(0, name);
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.b.players[0].life == 23, name,
           "a creature with power 2: nothing");

    report(f.object(tyrant) && f.object(tyrant)->source->has_keyword(keyword::trample), name, "trample");
    engine_detail::move_battlefield_to_graveyard(f.b, {tyrant});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const int token = f.first(0, name);
    report(token && f.object(token)->source->token && f.is(token, card_type::artifact) &&
               f.is(token, card_type::creature) && f.power(token) == 6,
           name, "it dies: a token copy, an artifact in addition");
    report(f.b.players[0].life == 26, name, "the token entering triggers its own ability");
    engine_detail::move_battlefield_to_graveyard(f.b, {token});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, name) == 0, name, "the token dying makes no copy");
}

void test_ultron(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ultron, Artificial Malevolence";
    for (const bool pay : {true, false}) {
        fixture f(deck, all);
        f.field(0, name);
        f.start(0, "Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        for (int i = 0; i < 8 && !mana_payment_for(f.b, 0); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
        }
        const auto ask = mana_payment_for(f.b, 0);
        report(static_cast<bool>(ask), name, "another nontoken artifact enters: you may pay {2}");
        if (!ask) continue;
        CHECK(choose_mana_payment(f.b, 0, ask->request_id, pay));
        resolve_pending(f.b);
        if (!pay) {
            report(f.count(0, "Sol Ring") == 1, name, "not paid: no copy");
            continue;
        }
        int token = 0;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Sol Ring" && each.source->token) token = each.id;
        const auto now = token ? current_characteristics(f.b, *f.object(token)) : permanent_characteristics{};
        report(token && f.is(token, card_type::creature) && f.is(token, card_type::artifact) && f.power(token) == 2 &&
                   f.toughness(token) == 2 &&
                   std::count(now.subtypes.begin(), now.subtypes.end(), "Robot") == 1 &&
                   std::count(now.subtypes.begin(), now.subtypes.end(), "Villain") == 1,
               name, "paid: a Sol Ring token that is a 2/2 Robot Villain artifact creature");
        report(f.count(0, "Sol Ring") == 2, name, "the token entering doesn't trigger it (a token)");
    }
}

void test_shifting_woodland(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Shifting Woodland";
    {
        fixture f(deck, all);
        f.start(0, name, {});
        const int land = f.first(0, name);
        report(f.object(land) && f.object(land)->tapped, name, "no Forest: enters tapped");
        fixture g(deck, all);
        g.field(0, "Forest");
        g.start(0, name, {});
        const int other = g.first(0, name);
        report(g.object(other) && !g.object(other)->tapped, name, "with a Forest: untapped");
        report(activate_mana_ability(g.b, 0, other, 1, 0) && g.b.players[0].mana.green == 1, name, "taps for {G}");
    }
    fixture f(deck, all);
    const int woodland = f.field(0, name);
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 0, f.get("Forest"));
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    report(!f.activate(woodland, 2, {in_graveyard(bear)}, pool_of(0, 0, 0, 0, 2, 2)), name,
           "three card types: no delirium");
    add_to_graveyard(f.b, 0, f.get("Sol Ring"));
    report(f.activate(woodland, 2, {in_graveyard(bear)}, pool_of(0, 0, 0, 0, 2, 2)), name,
           "delirium: {2}{G}{G}");
    resolve_pending(f.b);
    report(f.name_of(woodland) == "Grizzly Bear" && f.is(woodland, card_type::creature) &&
               !f.is(woodland, card_type::land) && f.power(woodland) == 2,
           name, "it becomes a copy of the Grizzly Bear card");
    report(f.in_zone(f.b.players[0].graveyard, "Grizzly Bear") == bear, name, "the card stays in the graveyard");
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::upkeep);
    report(f.name_of(woodland) == name && f.is(woodland, card_type::land), name, "at end of turn it is a land again");
}
}   // namespace

void run_cube_stage7v_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_phyrexian_metamorph(deck, all);
    test_superior_spider_man(deck, all);
    test_fractured_identity(deck, all);
    test_saheeli(deck, all);
    test_vaultborn_tyrant(deck, all);
    test_ultron(deck, all);
    test_shifting_woodland(deck, all);
}
