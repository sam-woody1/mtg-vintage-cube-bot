// Behaviour tests for the Stage 7 part 1 (batch c) cube cards: Spectacular Spider-Man, Krang,
// Sedgemoor Witch, Witherbloom Apprentice, Eagles of the North and Oliphaunt.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7c_cards_with_tests = {
    "Spectacular Spider-Man", "Krang, Utrom Warlord", "Sedgemoor Witch", "Witherbloom Apprentice",
    "Eagles of the North", "Oliphaunt"};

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
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Triggers wait for priority; any with a choice of targets are answered with `targets`.
    void settle(std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, 0);
        for (int i = 0; i < 20; ++i) {
            const int chooser = trigger_choice_player(b);
            if (chooser >= 0 && !targets.empty()) {
                CHECK(choose_trigger(b, chooser, 0, targets));
                continue;
            }
            if (b.priority.stack.empty() && b.priority.pending.empty()) break;
            resolve_pending(b);
            engine_detail::grant_priority(b, 0);
        }
    }
    // Puts a card into the middle of the player's library; returns its object ID.
    int library(int who, const std::string& name) {
        auto& cards = b.players[who].library;
        auto object = engine_detail::make_card_instance(b, who, get(name));
        const int id = object.id;
        cards.insert(cards.begin() + static_cast<std::ptrdiff_t>(cards.size() / 2), std::move(object));
        return id;
    }
    bool offered(int id) const {
        const auto view = library_search_for(b, 0);
        return view && std::any_of(view->options.begin(), view->options.end(),
                                   [&](const auto& option) { return option.object_id == id; });
    }
    // Landcycling {1}: the card is discarded and its search offers only cards of `subtype`.
    void landcycle(const std::string& name, const std::string& wanted, const std::string& other1,
                   const std::string& other2) {
        const int good = library(0, wanted);
        const int bad1 = library(0, other1);
        const int bad2 = library(0, other2);
        const int index = put_in_hand(b, 0, get(name));
        const int id = b.players[0].hand[index].id;
        report(!activate_ability(b, 0, id, 1), name, "cycling costs {1}");
        b.players[0].mana.colorless = 1;
        report(activate_ability(b, 0, id, 1), name, "cycle for {1}");
        report(in_zone(b.players[0].graveyard, name), name, "discarded as a cost");
        resolve_pending(b);
        report(offered(good) && !offered(bad1) && !offered(bad2), name, "only a card of that land type");
        const auto view = library_search_for(b, 0);
        if (view) CHECK(choose_library_card(b, 0, view->request_id, good));
        report(in_zone(b.players[0].hand, wanted) && b.priority.stack.empty(), name, "into the hand");
    }
};

void test_spider_man(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Spectacular Spider-Man";
    {   // Flash: cast while a spell is on the stack.
        fixture f(deck, all);
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
        report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) == 0, name, "a non-flash creature can't follow");
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 1)) > 0, name, "flash: cast for {1}{W} at instant speed");
        resolve_pending(f.b);
        const int spidey = f.first(0, name);
        report(f.power(spidey) == 3 && f.toughness(spidey) == 2 && !f.has(spidey, keyword::flying), name,
               "a 3/2 without flying");
    }
    {   // {1}: flying until end of turn.
        fixture f(deck, all);
        const int spidey = f.field(0, name);
        report(!f.activate(0, spidey, 1), name, "{1} needs mana");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(f.activate(0, spidey, 1), name, "{1}: gains flying");
        resolve_pending(f.b);
        report(f.has(spidey, keyword::flying) && find_permanent(f.b, spidey), name, "flying, and he stays");
        f.next_upkeep_of(1);
        report(!f.has(spidey, keyword::flying), name, "until end of turn");
    }
    {   // {1}, sacrifice: creatures you control gain hexproof and indestructible until end of turn.
        fixture f(deck, all);
        const int spidey = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        report(!f.activate(0, spidey, 2), name, "the sacrifice ability needs {1}");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(f.activate(0, spidey, 2), name, "{1}, sacrifice him");
        report(!find_permanent(f.b, spidey) && f.in_zone(f.b.players[0].graveyard, name), name, "sacrificed");
        resolve_pending(f.b);
        report(f.has(bear, keyword::hexproof) && f.has(bear, keyword::indestructible), name,
               "your creatures gain hexproof and indestructible");
        report(!f.has(theirs, keyword::hexproof) && !f.has(theirs, keyword::indestructible), name,
               "the opponent's don't");
        f.next_upkeep_of(1);
        report(!f.has(bear, keyword::hexproof) && !f.has(bear, keyword::indestructible), name, "until end of turn");
    }
}

void test_krang(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Krang, Utrom Warlord";
    fixture f(deck, all);
    const int servo = f.field(0, "Servo");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Servo");
    report(!f.has(servo, keyword::flying), name, "a Servo has no flying before Krang");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 9)), name, "cast for {9}");
    const int krang = f.first(0, name);
    report(f.power(krang) == 9 && f.toughness(krang) == 9, name, "a 9/9");
    for (const keyword each : {keyword::flying, keyword::trample, keyword::indestructible, keyword::haste}) {
        report(f.has(krang, each), name, "Krang has flying, trample, indestructible and haste");
        report(f.has(servo, each), name, "other artifact creatures you control have it");
        report(!f.has(bear, each), name, "not a non-artifact creature");
        report(!f.has(theirs, each), name, "not the opponent's artifact creatures");
    }
    // Haste: Krang attacks the turn he arrives.
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{krang}}}), name, "haste: attacks at once");
    engine_detail::move_card(f.b, krang, {zone::exile});
    report(!f.has(servo, keyword::flying) && !f.has(servo, keyword::haste), name, "only while Krang is there");
}

void test_sedgemoor_witch(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sedgemoor Witch";
    {   // Magecraft: an instant or a sorcery you cast makes a Pest.
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 1, 0, 0, 2)), name, "cast for {2}{B}");
        const int witch = f.first(0, name);
        report(f.power(witch) == 3 && f.toughness(witch) == 2 && f.has(witch, keyword::menace), name,
               "a 3/2 with menace");
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), name, "cast a creature spell");
        report(f.cast("Ruin Ledger", pool_of(0, 0, 0, 0, 0, 1)), name, "cast an artifact spell");
        f.settle();
        report(f.count(0, "Pest") == 0, name, "creature and artifact spells make no Pest");
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast an instant");
        f.settle();
        report(f.count(0, "Pest") == 1, name, "an instant: a Pest");
        report(f.start(0, "Night's Whisper", pool_of(0, 0, 1, 0, 0, 1)) > 0, name, "cast a sorcery");
        f.settle();
        report(f.count(0, "Pest") == 2, name, "a sorcery: a Pest");
        const int pest = f.first(0, "Pest");
        const auto colors = pest > 0 ? current_characteristics(f.b, *find_permanent(f.b, pest)).colors : color_mask{0};
        report(f.power(pest) == 1 && f.toughness(pest) == 1 &&
               colors == (static_cast<color_mask>(card_color::black) | static_cast<color_mask>(card_color::green)),
               name, "a 1/1 black and green Pest");
        // The opponent's instant: no Pest.
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0, name, "opponent casts");
        engine_detail::grant_priority(f.b, 1);
        report(trigger_choice_player(f.b) < 0 && f.b.priority.pending.empty(), name, "not the opponent's spells");
        resolve_pending(f.b);
        report(f.count(0, "Pest") == 2, name, "still two Pests");
        // When the Pest dies, you gain 1 life. Not when it is exiled.
        const int life = f.b.players[0].life;
        engine_detail::move_card(f.b, pest, {zone::graveyard});
        f.settle();
        report(f.b.players[0].life == life + 1, name, "a Pest dies: gain 1 life");
        engine_detail::move_card(f.b, f.first(0, "Pest"), {zone::exile});
        f.settle();
        report(f.b.players[0].life == life + 1 && f.count(0, "Pest") == 0, name, "exiled: no life");
    }
    // Ward—Pay 3 life: the opponent's spell is countered unless they pay.
    for (const bool pay : {true, false}) {
        fixture f(deck, all);
        const int witch = f.field(0, name);
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(witch)}) > 0, name, "opponent targets her");
        std::optional<optional_choice_view> ask;
        for (int i = 0; i < 6 && !(ask = optional_choice_for(f.b, 1)); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (!pass_pair(f.b)) break;
        }
        report(static_cast<bool>(ask), name, "ward: the opponent may pay 3 life");
        if (ask) CHECK(choose_optional(f.b, 1, ask->request_id, pay));
        resolve_pending(f.b);
        report(f.b.players[1].life == (pay ? 17 : 20), name, pay ? "paid 3 life" : "declined");
        report((find_permanent(f.b, witch) == nullptr) == pay, name,
               pay ? "paid: the Bolt resolves" : "declined: the Bolt is countered");
    }
    {   // Your own spells aren't taxed.
        fixture f(deck, all);
        const int witch = f.field(0, name);
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(witch)}) > 0, name, "you target her");
        f.settle();
        report(!find_permanent(f.b, witch) && f.b.players[0].life == 20, name, "no ward for your own spell");
    }
}

void test_witherbloom_apprentice(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Witherbloom Apprentice";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 1, 0, 1, 0)), name, "cast for {B}{G}");
    const int apprentice = f.first(0, name);
    report(f.power(apprentice) == 2 && f.toughness(apprentice) == 2, name, "a 2/2");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), name, "cast a creature spell");
    report(f.cast("Ruin Ledger", pool_of(0, 0, 0, 0, 0, 1)), name, "cast an artifact spell");
    f.settle();
    report(f.b.players[0].life == 20 && f.b.players[1].life == 20, name, "creature and artifact spells: nothing");
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast an instant");
    f.settle();
    report(f.b.players[1].life == 16 && f.b.players[0].life == 21, name, "drain 1 (and the Bolt's 3)");
    report(f.start(0, "Night's Whisper", pool_of(0, 0, 1, 0, 0, 1)) > 0, name, "cast a sorcery");
    f.settle();
    report(f.b.players[1].life == 15 && f.b.players[0].life == 20, name, "drain 1 (Night's Whisper costs 2 life)");
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0, name, "opponent casts");
    engine_detail::grant_priority(f.b, 1);
    resolve_pending(f.b);
    report(f.b.players[1].life == 15 && f.b.players[0].life == 17, name, "not the opponent's spells");
}

void test_eagles(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Eagles of the North";
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 5)), name, "cast for {5}{W}");
        f.settle();
        const int eagles = f.first(0, name);
        report(f.has(eagles, keyword::flying), name, "flying");
        report(f.power(eagles) == 4 && f.toughness(eagles) == 3 && f.has(eagles, keyword::first_strike), name,
               "enters: itself +1/+0 and first strike");
        report(f.power(bear) == 3 && f.toughness(bear) == 2 && f.has(bear, keyword::first_strike), name,
               "your other creatures too");
        report(f.power(theirs) == 2 && !f.has(theirs, keyword::first_strike), name, "not the opponent's");
        f.next_upkeep_of(1);
        report(f.power(bear) == 2 && !f.has(bear, keyword::first_strike) && f.power(eagles) == 3, name,
               "until end of turn");
    }
    {
        fixture f(deck, all);
        f.landcycle(name, "Tundra", "Badlands", "Underground Sea");
    }
}

void test_oliphaunt(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Oliphaunt";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 0, 1, 0, 5)), name, "cast for {5}{R}");
        const int cast = f.first(0, name);
        report(f.power(cast) == 6 && f.toughness(cast) == 4 && f.has(cast, keyword::trample), name, "a 6/4 trampler");
    }
    {   // Whenever it attacks, another target creature you control gets +2/+0 and trample.
        fixture f(deck, all);
        const int oliphaunt = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{oliphaunt, bear}}}), name, "attacks");
        engine_detail::grant_priority(f.b, 0);
        report(trigger_choice_player(f.b) == 0, name, "the trigger needs a target");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(oliphaunt)}}}), name, "not itself");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(theirs)}}}), name, "not the opponent's creature");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "another creature you control");
        resolve_pending(f.b);
        report(f.power(bear) == 4 && f.toughness(bear) == 2 && f.has(bear, keyword::trample), name,
               "+2/+0 and trample");
        report(f.power(oliphaunt) == 6, name, "Oliphaunt itself unchanged");
        f.next_upkeep_of(1);
        report(f.power(bear) == 2 && !f.has(bear, keyword::trample), name, "until end of turn");
    }
    {
        fixture f(deck, all);
        f.landcycle(name, "Badlands", "Tundra", "Underground Sea");
    }
}
}

void run_cube_stage7c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 1 (batch c)\n";
    test_spider_man(deck, all);
    test_krang(deck, all);
    test_sedgemoor_witch(deck, all);
    test_witherbloom_apprentice(deck, all);
    test_eagles(deck, all);
    test_oliphaunt(deck, all);
}
