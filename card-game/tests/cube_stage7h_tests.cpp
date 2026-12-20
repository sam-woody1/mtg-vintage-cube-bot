// Behaviour tests for the Stage 7 part 3 (lane E) cube cards: Celestial Colonnade, Restless
// Vinestalk, Creeping Tar Pit, Urborg, Tomb of Yawgmoth, Yavimaya, Cradle of Growth, Figure of
// Destiny, Figure of Fable, Portal to Phyrexia and Tishana's Tidebinder.
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7h_cards_with_tests = {
    "Celestial Colonnade", "Restless Vinestalk", "Creeping Tar Pit", "Urborg, Tomb of Yawgmoth",
    "Yavimaya, Cradle of Growth", "Figure of Destiny", "Figure of Fable", "Portal to Phyrexia",
    "Tishana's Tidebinder"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, const mana_pool& pool, std::vector<target> targets = {}) {
        b.players[who].mana = pool;
        engine_detail::grant_priority(b, who);
        if (!apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}})) return false;
        resolve_pending(b);
        return true;
    }
    const permanent& object(int id) const {
        const permanent* found = find_permanent(b, id);
        if (!found) throw std::runtime_error("no permanent with ID " + std::to_string(id));
        return *found;
    }
    int power(int id) const { return current_power(b, object(id)); }
    int toughness(int id) const { return current_toughness(b, object(id)); }
    bool has(int id, keyword ability) const { return current_has_keyword(b, object(id), ability); }
    bool creature(int id) const { return current_has_type(b, object(id), card_type::creature); }
    bool land(int id) const { return current_has_type(b, object(id), card_type::land); }
    std::vector<std::string> subtypes(int id) const { return current_characteristics(b, object(id)).subtypes; }
    color_mask colors(int id) const { return current_characteristics(b, object(id)).colors; }
    // Every mana option of the permanent's abilities, as symbols ("WU").
    std::string mana(int id) const {
        std::string symbols;
        for (const auto& ability : mana_abilities_of(b, object(id)))
            for (const auto& option : ability.options)
                symbols += option.w_cost ? "W" : option.u_cost ? "U" : option.b_cost ? "B" : option.r_cost ? "R"
                         : option.g_cost ? "G" : "C";
        const std::string order = "WUBRGC";   // printed produces come first; compare as a set
        std::sort(symbols.begin(), symbols.end(), [&](char x, char y) { return order.find(x) < order.find(y); });
        return symbols;
    }
    // Plays a land from player 0's hand; returns its object ID.
    int play_land(const std::string& name) {
        const int index = put_in_hand(b, 0, get(name));
        const int id = b.players[0].hand[index].id;
        engine_detail::grant_priority(b, 0);
        CHECK(apply_game_action(b, {0, play_action{id, {}, {}}}));
        return first(0, name);
    }
};

color_mask both(card_color first, card_color second) { return color_bit(first) | color_bit(second); }

// Shared by the three creature lands: enters tapped, taps for either color, and the animation
// lasts until end of turn.
void check_creature_land_basics(const std::vector<card>& deck, const std::vector<card>& all, const std::string& name,
                                const char* mana) {
    fixture f(deck, all);
    const int played = f.play_land(name);
    report(played > 0 && f.object(played).tapped, name, "enters tapped");
    if (played == 0) return;
    report(!f.creature(played) && f.mana(played) == mana, name, "a land that taps for either color");
    report(activate_mana_ability(f.b, 0, f.field(0, name), 1, 1), name, "{T}: add the second color");
}

void test_celestial_colonnade(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Celestial Colonnade";
    check_creature_land_basics(deck, all, name, "WU");
    fixture f(deck, all);
    const int colonnade = f.field(0, name);
    report(!f.activate(0, colonnade, 1, pool_of(1, 0, 0, 0, 0, 3)), name, "{3}{W}{U} needs its blue");
    report(f.activate(0, colonnade, 1, pool_of(1, 1, 0, 0, 0, 3)), name, "activate for {3}{W}{U}");
    report(f.creature(colonnade) && f.land(colonnade), name, "a creature that's still a land");
    report(f.power(colonnade) == 4 && f.toughness(colonnade) == 4, name, "4/4");
    report(f.colors(colonnade) == both(card_color::white, card_color::blue), name, "white and blue");
    report(f.subtypes(colonnade) == std::vector<std::string>{"Elemental"}, name, "an Elemental");
    report(f.has(colonnade, keyword::flying) && f.has(colonnade, keyword::vigilance), name, "flying and vigilance");
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{colonnade}}}), name, "attacks");
    report(!f.object(colonnade).tapped, name, "vigilance: doesn't tap");
    f.next_upkeep_of(1);
    report(!f.creature(colonnade) && f.subtypes(colonnade).empty() && !f.has(colonnade, keyword::flying) &&
               f.colors(colonnade) == 0,
           name, "until end of turn");
}

void test_creeping_tar_pit(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Creeping Tar Pit";
    check_creature_land_basics(deck, all, name, "UB");
    fixture f(deck, all);
    const int pit = f.field(0, name);
    const int blocker = f.field(1, "Grizzly Bear");
    const int second = f.field(1, "Grizzly Bear");
    report(!f.activate(0, pit, 1, pool_of(0, 1, 0, 0, 0, 1)), name, "{1}{U}{B} needs its black");
    report(f.activate(0, pit, 1, pool_of(0, 1, 1, 0, 0, 1)), name, "activate for {1}{U}{B}");
    report(f.creature(pit) && f.land(pit) && f.power(pit) == 3 && f.toughness(pit) == 2, name,
           "a 3/2 creature that's still a land");
    report(f.colors(pit) == both(card_color::blue, card_color::black), name, "blue and black");
    report(f.subtypes(pit) == std::vector<std::string>{"Elemental"}, name, "an Elemental");
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{pit}}}), name, "attacks");
    advance_to(f.b, turn_step::declare_blockers);
    report(!declare_blockers(f.b, {{f.index_of(1, blocker), pit}}), name, "can't be blocked");
    report(!declare_blockers(f.b, {{f.index_of(1, blocker), pit}, {f.index_of(1, second), pit}}), name,
           "not even by two creatures");
    CHECK(declare_blockers(f.b, {}));
    f.next_upkeep_of(1);
    report(!f.creature(pit) && !f.has(pit, keyword::unblockable), name, "until end of turn");
}

void test_restless_vinestalk(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Restless Vinestalk";
    check_creature_land_basics(deck, all, name, "UG");
    {
        fixture f(deck, all);
        const int vinestalk = f.field(0, name);
        const int charger = f.field(1, "Tusked Charger");
        report(!f.activate(0, vinestalk, 1, pool_of(0, 0, 0, 0, 1, 4)), name, "{3}{G}{U} needs its blue");
        report(f.activate(0, vinestalk, 1, pool_of(0, 1, 0, 0, 1, 3)), name, "activate for {3}{G}{U}");
        report(f.creature(vinestalk) && f.land(vinestalk) && f.power(vinestalk) == 5 && f.toughness(vinestalk) == 5,
               name, "a 5/5 that's still a land");
        report(f.colors(vinestalk) == both(card_color::green, card_color::blue), name, "green and blue");
        report(f.subtypes(vinestalk) == std::vector<std::string>{"Plant"} && f.has(vinestalk, keyword::trample),
               name, "a Plant with trample");
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{vinestalk}}}), name, "attacks");
        engine_detail::grant_priority(f.b, 0);
        report(trigger_choice_player(f.b) == 0, name, "the attack trigger");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(vinestalk)}}}), name, "another creature");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(charger)}}}), name, "the opponent's creature");
        resolve_pending(f.b);
        report(f.power(charger) == 3 && f.toughness(charger) == 3, name, "base power and toughness 3/3");
        f.next_upkeep_of(1);
        report(f.power(charger) == 5 && f.toughness(charger) == 4 && !f.creature(vinestalk), name,
               "until end of turn");
    }
    {   // "up to one": no target.
        fixture f(deck, all);
        const int vinestalk = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(f.activate(0, vinestalk, 1, pool_of(0, 1, 0, 0, 1, 3)));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{vinestalk}}}));
        engine_detail::grant_priority(f.b, 0);
        report(apply_game_action(f.b, {0, trigger_action{0, {target{}}}}), name, "up to one: none");
        resolve_pending(f.b);
        report(f.power(bear) == 2 && f.power(vinestalk) == 5, name, "nothing changes");
    }
}

// "Each land is a <type> in addition to its other land types."
void check_land_type_land(const std::vector<card>& deck, const std::vector<card>& all, const std::string& name,
                          const char* subtype, const char* mountain_mana, const char* plains_mana) {
    fixture f(deck, all);
    const int mountain = f.field(0, "Mountain");
    const int theirs = f.field(1, "Tundra");
    const int bear = f.field(0, "Grizzly Bear");
    const int legend = f.field(0, name);
    report(f.mana(mountain) == mountain_mana && f.mana(theirs) == plains_mana, name,
           "your lands and the opponent's tap for the new color too");
    report(current_has_subtype(f.b, f.object(mountain), subtype) &&
               current_has_subtype(f.b, f.object(mountain), "Mountain"),
           name, "in addition to its other land types");
    report(current_has_subtype(f.b, f.object(legend), subtype), name, "itself too");
    report(!current_has_subtype(f.b, f.object(bear), subtype), name, "only lands");
    report(activate_mana_ability(f.b, 0, legend, 0, 0), name, "it taps for mana");
    engine_detail::move_card(f.b, legend, {zone::exile});
    report(f.mana(mountain) == "R" && f.mana(theirs) == "WU", name, "only while it's on the battlefield");
}

void test_urborg(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Urborg, Tomb of Yawgmoth";
    check_land_type_land(deck, all, name, "Swamp", "BR", "WUB");
    fixture f(deck, all);
    const int mountain = f.field(0, "Mountain");
    const int urborg = f.field(0, name);
    report(f.mana(urborg) == "B", name, "taps for {B}");
    engine_detail::move_card(f.b, urborg, {zone::graveyard});
    report(f.mana(mountain) == "R", name, "gone: back to its own types");
}

void test_yavimaya(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Yavimaya, Cradle of Growth";
    check_land_type_land(deck, all, name, "Forest", "RG", "WUG");
    fixture f(deck, all);
    const int mountain = f.field(0, "Mountain");
    const int yavimaya = f.field(0, name);
    report(f.mana(yavimaya) == "G", name, "taps for {G}");
    report(activate_mana_ability(f.b, 0, mountain, 0, 1) && f.b.players[0].mana.green == 1, name,
           "a Mountain taps for {G}");
    engine_detail::move_card(f.b, yavimaya, {zone::graveyard});
    report(f.mana(mountain) == "R", name, "gone: back to its own types");
}

void test_figure_of_destiny(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Figure of Destiny";
    using names = std::vector<std::string>;
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0)), name, "cast for {R/W} with red");
    const int figure = f.first(0, name);
    const auto unchanged = [&](const char* what) {
        report(f.power(figure) == 1 && f.subtypes(figure) == names{"Kithkin"} && !f.has(figure, keyword::flying) &&
                   !f.has(figure, keyword::first_strike),
               name, what);
    };
    unchanged("a 1/1 Kithkin");
    report(f.activate(0, figure, 2, pool_of(2, 0, 0, 1, 0, 0)), name, "the second ability before it's a Spirit");
    unchanged("does nothing");
    report(f.activate(0, figure, 3, pool_of(3, 0, 0, 3, 0, 0)), name, "the third before it's a Warrior");
    unchanged("does nothing");
    report(!f.activate(0, figure, 1, pool_of(0, 0, 0, 0, 1, 0)), name, "{R/W} needs red or white");
    report(f.activate(0, figure, 1, pool_of(1, 0, 0, 0, 0, 0)), name, "{R/W}: paid with white");
    report(f.power(figure) == 2 && f.toughness(figure) == 2 && f.subtypes(figure) == names{"Kithkin", "Spirit"}, name,
           "a 2/2 Kithkin Spirit");
    report(f.activate(0, figure, 3, pool_of(3, 0, 0, 3, 0, 0)), name, "the third while only a Spirit");
    report(f.power(figure) == 2 && f.subtypes(figure) == names{"Kithkin", "Spirit"} && !f.has(figure, keyword::flying),
           name, "does nothing");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    report(f.power(figure) == 2 && f.toughness(figure) == 2 && f.subtypes(figure) == names{"Kithkin", "Spirit"}, name,
           "it stays that way");
    report(!f.activate(0, figure, 2, pool_of(0, 0, 0, 2, 0, 0)), name, "the second needs three");
    report(f.activate(0, figure, 2, pool_of(0, 0, 0, 3, 0, 0)), name, "{R/W}{R/W}{R/W}");
    report(f.power(figure) == 4 && f.toughness(figure) == 4 && f.subtypes(figure) == names{"Kithkin", "Spirit", "Warrior"},
           name, "a 4/4 Kithkin Spirit Warrior");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    report(f.power(figure) == 4 && f.subtypes(figure) == names{"Kithkin", "Spirit", "Warrior"}, name,
           "it stays that way");
    report(!f.activate(0, figure, 3, pool_of(3, 0, 0, 2, 0, 0)), name, "the third needs six");
    report(f.activate(0, figure, 3, pool_of(3, 0, 0, 3, 0, 0)), name, "six hybrid symbols");
    const auto avatar = [&](const char* what) {
        report(f.power(figure) == 8 && f.toughness(figure) == 8 && f.has(figure, keyword::flying) &&
                   f.has(figure, keyword::first_strike) &&
                   f.subtypes(figure) == names{"Kithkin", "Spirit", "Warrior", "Avatar"},
               name, what);
    };
    avatar("an 8/8 Kithkin Spirit Warrior Avatar with flying and first strike");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    avatar("still an Avatar next turn");
    // The first ability again: a 2/2 Spirit, though the keywords stay (nothing removes them).
    report(f.activate(0, figure, 1, pool_of(0, 0, 0, 1, 0, 0)), name, "the first ability again");
    report(f.power(figure) == 2 && f.subtypes(figure) == names{"Kithkin", "Spirit"} && f.has(figure, keyword::flying),
           name, "the newest change wins");
    engine_detail::move_card(f.b, figure, {zone::hand});
    const int again = f.field(0, name);
    report(f.power(again) == 1 && f.subtypes(again) == names{"Kithkin"}, name, "a new object starts over");
}

void test_figure_of_fable(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Figure of Fable";
    using names = std::vector<std::string>;
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 1, 0)), name, "cast for {G/W} with green");
    const int figure = f.first(0, name);
    const int blocker = f.field(1, "Grizzly Bear");
    const auto protections = [&] { return current_characteristics(f.b, f.object(figure)).protections.size(); };
    report(f.power(figure) == 1 && f.toughness(figure) == 1 && f.subtypes(figure) == names{"Kithkin"}, name,
           "a 1/1 Kithkin");
    report(f.activate(0, figure, 2, pool_of(2, 0, 0, 0, 0, 1)), name, "the second ability before it's a Scout");
    report(f.power(figure) == 1 && f.subtypes(figure) == names{"Kithkin"}, name, "does nothing");
    report(!f.activate(0, figure, 1, pool_of(0, 0, 0, 1, 0, 0)), name, "{G/W} needs green or white");
    report(f.activate(0, figure, 1, pool_of(1, 0, 0, 0, 0, 0)), name, "{G/W}");
    const auto scout = [&](const char* what) {
        report(f.power(figure) == 2 && f.toughness(figure) == 3 && f.subtypes(figure) == names{"Kithkin", "Scout"},
               name, what);
    };
    scout("a 2/3 Kithkin Scout");
    report(f.activate(0, figure, 3, pool_of(3, 0, 0, 0, 0, 3)), name, "the third before it's a Soldier");
    scout("does nothing");
    report(protections() == 0, name, "no protection yet");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    scout("it stays a Scout");
    report(!f.activate(0, figure, 2, pool_of(2, 0, 0, 0, 0, 0)), name, "{1}{G/W}{G/W} needs three mana");
    report(f.activate(0, figure, 2, pool_of(0, 0, 0, 0, 2, 1)), name, "{1}{G/W}{G/W}");
    const auto soldier = [&](const char* what) {
        report(f.power(figure) == 4 && f.toughness(figure) == 5 && f.subtypes(figure) == names{"Kithkin", "Soldier"},
               name, what);
    };
    soldier("a 4/5 Kithkin Soldier (no longer a Scout)");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    soldier("it stays a Soldier");
    report(!f.activate(0, figure, 3, pool_of(3, 0, 0, 0, 0, 2)), name, "the third needs six mana");
    report(f.activate(0, figure, 3, pool_of(3, 0, 0, 0, 0, 3)), name, "{3}{G/W}{G/W}{G/W}");
    report(f.power(figure) == 7 && f.toughness(figure) == 8 && f.subtypes(figure) == names{"Kithkin", "Avatar"}, name,
           "a 7/8 Kithkin Avatar");
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    report(f.power(figure) == 7 && f.toughness(figure) == 8 && f.subtypes(figure) == names{"Kithkin", "Avatar"}, name,
           "it stays a 7/8 Avatar");
    // Protection from each of your opponents, which lasts too.
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(figure)}) == 0, name,
           "the opponent can't target it");
    f.b.players[1].mana = {};
    engine_detail::grant_priority(f.b, 0);
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(figure)}) > 0, name, "you can");
    resolve_pending(f.b);
    report(f.object(figure).damage_marked == 3, name, "and your damage isn't prevented");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{figure}}}));
    advance_to(f.b, turn_step::declare_blockers);
    report(!declare_blockers(f.b, {{f.index_of(1, blocker), figure}}), name,
           "the opponent's creatures can't block it");
}

void test_portal_to_phyrexia(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Portal to Phyrexia";
    fixture f(deck, all);
    const int bear1 = f.field(1, "Grizzly Bear");
    const int bear2 = f.field(1, "Grizzly Bear");
    const int charger = f.field(1, "Tusked Charger");
    const int courier = f.field(1, "Thornwick Courier");
    const int land = f.field(1, "Mountain");
    const int mine = f.field(0, "Grizzly Bear");
    report(!f.start(0, name, pool_of(0, 0, 0, 0, 0, 8)), name, "costs {9}");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 9)), name, "cast for {9}");
    const auto view = permanent_choice_for(f.b, 1);
    report(view && view->count == 3 && view->min == 3 && view->options.size() == 4, name,
           "the opponent sacrifices three of their four creatures");
    if (view) {
        report(!choose_permanents(f.b, 1, view->request_id, {bear1, bear2}), name, "exactly three");
        report(!choose_permanents(f.b, 1, view->request_id, {bear1, bear2, land}), name, "creatures only");
        report(choose_permanents(f.b, 1, view->request_id, {bear1, bear2, courier}), name, "their choice");
    }
    resolve_pending(f.b);
    report(f.count(1, "Grizzly Bear") == 0 && find_permanent(f.b, charger) && find_permanent(f.b, land) &&
               find_permanent(f.b, mine) && f.b.players[1].graveyard.size() == 3,
           name, "three sacrificed; the rest and your creatures stay");
    // Your upkeep: a creature card from any graveyard comes back under your control, a Phyrexian.
    f.next_upkeep_of(1);
    report(trigger_choice_player(f.b) < 0, name, "not on the opponent's upkeep");
    f.next_upkeep_of(0);
    report(trigger_choice_player(f.b) == 0, name, "your upkeep: the trigger needs a target");
    const int dead = f.b.players[1].graveyard.front().id;
    std::string returned = f.b.players[1].graveyard.front().source->card_name;
    target card;
    card.graveyard_id = dead;
    report(choose_trigger(f.b, 0, 0, {card}), name, "target a creature card in the opponent's graveyard");
    resolve_pending(f.b);
    int back = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == returned && each.id != mine) back = each.id;
    report(back > 0, name, "onto the battlefield under your control");
    if (back > 0) {
        report(current_has_subtype(f.b, f.object(back), "Phyrexian") && !f.object(back).tapped, name,
               "an untapped Phyrexian");
        f.next_upkeep_of(1);
        report(find_permanent(f.b, back) && current_has_subtype(f.b, f.object(back), "Phyrexian"), name,
               "for as long as it stays");
    }
}

void test_portal_without_targets(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Portal to Phyrexia";
    fixture f(deck, all);
    f.field(1, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 9)), name, "cast with one opposing creature");
    report(!permanent_choice_for(f.b, 1) && f.count(1, "Grizzly Bear") == 0, name,
           "fewer than three: all of them, no choice");
    f.b.players[1].graveyard.clear();
    f.b.players[0].graveyard.clear();
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    report(trigger_choice_player(f.b) < 0 && f.b.priority.stack.empty(), name,
           "no creature card in a graveyard: no trigger");
}

void test_tishanas_tidebinder(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tishana's Tidebinder";
    const auto on_stack = [](int id) {
        target t;
        t.stack_id = id;
        return t;
    };
    // Player 1 flashes it in with an ability of player 0's on the stack; returns its ID.
    const auto answer = [&](fixture& f, std::vector<target> targets) {
        const int ability = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, name, pool_of(0, 1, 0, 0, 0, 2)) > 0, name, "flash: cast with an ability on the stack");
        CHECK(pass_pair(f.b));
        report(trigger_choice_player(f.b) == 1, name, "its enters trigger");
        if (targets.empty()) targets.push_back(on_stack(ability));
        report(apply_game_action(f.b, {1, trigger_action{0, targets}}), name, "targets the ability");
        resolve_pending(f.b);
        return f.first(1, name);
    };
    {   // A creature's ability: countered, and the creature loses all abilities while it stays.
        fixture f(deck, all);
        const int figure = f.field(0, "Figure of Destiny");
        CHECK(f.activate(0, figure, 1, pool_of(0, 0, 0, 1, 0, 0)));   // a Spirit (resolved)
        // The second ability, left on the stack.
        f.b.players[0].mana = pool_of(0, 0, 0, 3, 0, 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, activate_action{figure, 2, {}, {}}}));
        const int binder = answer(f, {});
        report(binder > 0 && f.power(binder) == 3 && f.toughness(binder) == 2, name, "a 3/2");
        report(f.b.priority.stack.empty() && f.power(figure) == 2, name, "the ability is countered");
        report(!f.activate(0, figure, 1, pool_of(0, 0, 0, 1, 0, 0)), name, "that creature loses all abilities");
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        report(!f.activate(0, figure, 1, pool_of(0, 0, 0, 1, 0, 0)), name, "for as long as the Tidebinder stays");
        engine_detail::move_card(f.b, binder, {zone::graveyard});
        report(f.activate(0, figure, 2, pool_of(0, 0, 0, 3, 0, 0)) && f.power(figure) == 4, name,
               "the Tidebinder left: abilities back");
    }
    {   // A land's ability: countered, but the land keeps its abilities.
        fixture f(deck, all);
        const int colonnade = f.field(0, "Celestial Colonnade");
        f.b.players[0].mana = pool_of(1, 1, 0, 0, 0, 3);
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, activate_action{colonnade, 1, {}, {}}}));
        answer(f, {});
        report(f.b.priority.stack.empty() && !f.creature(colonnade), name, "a land's ability is countered");
        report(f.activate(0, colonnade, 1, pool_of(1, 1, 0, 0, 0, 3)) && f.creature(colonnade), name,
               "but a land keeps its abilities");
    }
    {   // A triggered ability.
        fixture f(deck, all);
        f.field(1, "Grizzly Bear");
        f.field(1, "Grizzly Bear");
        report(f.start(0, "Portal to Phyrexia", pool_of(0, 0, 0, 0, 0, 9)) > 0, name, "Portal to Phyrexia cast");
        CHECK(pass_pair(f.b));   // the Portal resolves; its trigger goes on the stack
        engine_detail::grant_priority(f.b, 0);
        report(!f.b.priority.stack.empty() && f.b.priority.stack.back().kind == stack_entry_kind::trigger, name,
               "its enters trigger on the stack");
        const int portal = f.first(0, "Portal to Phyrexia");
        answer(f, {});
        report(f.count(1, "Grizzly Bear") == 2 && !permanent_choice_for(f.b, 1), name, "a triggered ability countered");
        report(current_characteristics(f.b, f.object(portal)).printed_abilities == false, name,
               "an artifact loses all abilities");
    }
    {   // Up to one: none chosen, and it can't target a spell.
        fixture f(deck, all);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}});
        CHECK(bolt > 0);
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, name, pool_of(0, 1, 0, 0, 0, 2)) > 0);
        CHECK(pass_pair(f.b));
        report(!apply_game_action(f.b, {1, trigger_action{0, {on_stack(bolt)}}}), name, "not a spell");
        report(apply_game_action(f.b, {1, trigger_action{0, {target{}}}}), name, "up to one: none");
        resolve_pending(f.b);
        report(f.b.players[1].life == 17, name, "the spell resolves");
    }
}
}

void run_cube_stage7h_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 3 (lane E)\n";
    test_celestial_colonnade(deck, all);
    test_creeping_tar_pit(deck, all);
    test_restless_vinestalk(deck, all);
    test_urborg(deck, all);
    test_yavimaya(deck, all);
    test_figure_of_destiny(deck, all);
    test_figure_of_fable(deck, all);
    test_portal_to_phyrexia(deck, all);
    test_portal_without_targets(deck, all);
    test_tishanas_tidebinder(deck, all);
}
