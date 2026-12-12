// Behaviour tests for the Stage 3 cube cards that make tokens.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage3c_cards_with_tests = {
    "Thraben Inspector", "Monastery Mentor", "Third Path Iconoclast", "Ravenous Robots", "Retrofitter Foundry",
    "Legion Extruder", "Thopter Foundry", "Lingering Souls", "Titania, Protector of Argoth", "Generous Ent"};

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    // Casts `name` from player 0's hand with exactly `pool`, without resolving it.
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}, int player = 0) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        return apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), {}}});
    }
    std::vector<const permanent*> named(int player, const std::string& name) const {
        std::vector<const permanent*> found;
        for (const auto& object : b.players[player].battlefield)
            if (object.source->card_name == name) found.push_back(&object);
        return found;
    }
    int count(int player, const std::string& name) const { return static_cast<int>(named(player, name).size()); }
    int first(int player, const std::string& name) const {
        const auto found = named(player, name);
        return found.empty() ? 0 : found.front()->id;
    }
    bool is_token(int player, const std::string& name, int power, int toughness, color_mask colors) {
        const auto found = named(player, name);
        if (found.empty()) return false;
        const permanent& object = *found.front();
        const auto view = current_characteristics(b, object);
        return object.source->token && view.colors == colors && current_power(b, object) == power &&
               current_toughness(b, object) == toughness;
    }
    bool has(int id, keyword k) {
        const permanent* object = find_permanent(b, id);
        return object && current_has_keyword(b, *object, k);
    }
    bool choose(int player, target at) { return apply_game_action(b, {player, trigger_action{0, {at}}}); }
    bool activate(int id, int index, const mana_pool& pool, std::vector<int> sacrifices = {}, int player = 0) {
        b.players[player].mana = pool;
        activation_payment payment;
        payment.choice.sacrifice_ids = std::move(sacrifices);
        return apply_game_action(b, {player, activate_action{id, index, {}, payment}});
    }
};

constexpr color_mask white = static_cast<color_mask>(card_color::white);
constexpr color_mask blue = static_cast<color_mask>(card_color::blue);
constexpr color_mask green = static_cast<color_mask>(card_color::green);

void test_thraben_inspector(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    report(f.cast("Thraben Inspector", pool_of(1, 0, 0, 0, 0, 0)), "Thraben Inspector", "costs {W}");
    resolve_pending(f.b);
    const int clue = f.first(0, "Clue");
    report(f.count(0, "Thraben Inspector") == 1 && f.count(0, "Clue") == 1 && f.is_token(0, "Clue", 0, 0, 0) &&
           current_has_type(f.b, *find_permanent(f.b, clue), card_type::artifact) &&
           !current_has_type(f.b, *find_permanent(f.b, clue), card_type::creature),
           "Thraben Inspector", "investigates: a colorless Clue artifact token");
    // Clue: {2}, Sacrifice this artifact: Draw a card.
    const auto hand = f.b.players[0].hand.size();
    report(!f.activate(clue, 1, pool_of(0, 0, 0, 0, 0, 1)), "Thraben Inspector", "the Clue costs {2}");
    report(f.activate(clue, 1, pool_of(0, 0, 0, 0, 0, 2)) && !find_permanent(f.b, clue), "Thraben Inspector",
           "sacrificing the Clue");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].graveyard.empty(), "Thraben Inspector",
           "draws a card; the Clue ceases to exist");
    // Only its own entering investigates.
    f.field(0, "Grizzly Bear");
    engine_detail::grant_priority(f.b, 0);
    report(f.b.priority.pending.empty() && f.count(0, "Clue") == 0, "Thraben Inspector", "when this creature enters");
}

void test_monastery_mentor(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int mentor = f.field(0, "Monastery Mentor");
    report(f.has(mentor, keyword::prowess), "Monastery Mentor", "prowess");
    report(f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1)), "Monastery Mentor", "casts a noncreature spell");
    resolve_pending(f.b);
    const int monk = f.first(0, "Monk");
    report(f.count(0, "Monk") == 1 && f.is_token(0, "Monk", 1, 1, white) && f.has(monk, keyword::prowess),
           "Monastery Mentor", "a 1/1 white Monk token with prowess");
    report(current_power(f.b, *find_permanent(f.b, mentor)) == 3, "Monastery Mentor", "its own prowess");
    // A second spell: another Monk, and the first Monk's prowess triggers.
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}}), "Monastery Mentor", "a second spell");
    resolve_pending(f.b);
    report(f.count(0, "Monk") == 2 && current_power(f.b, *find_permanent(f.b, monk)) == 2 &&
           current_power(f.b, *find_permanent(f.b, mentor)) == 4, "Monastery Mentor", "each Monk has prowess");
    // Creature spells and an opponent's spells don't count.
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), "Monastery Mentor", "casts a creature");
    resolve_pending(f.b);
    report(f.count(0, "Monk") == 2, "Monastery Mentor", "noncreature spells only");
    fixture g(deck, all);
    g.field(1, "Monastery Mentor");
    g.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    resolve_pending(g.b);
    report(g.count(1, "Monk") == 0 && g.count(0, "Monk") == 0, "Monastery Mentor", "whenever you cast");
}

void test_third_path_iconoclast(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Third Path Iconoclast");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}});
    resolve_pending(f.b);
    const int soldier = f.first(0, "Soldier");
    report(f.count(0, "Soldier") == 1 && f.is_token(0, "Soldier", 1, 1, 0) &&
           current_has_type(f.b, *find_permanent(f.b, soldier), card_type::artifact) &&
           current_has_type(f.b, *find_permanent(f.b, soldier), card_type::creature) && !f.has(soldier, keyword::prowess),
           "Third Path Iconoclast", "a 1/1 colorless Soldier artifact creature token");
    f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    resolve_pending(f.b);
    report(f.count(0, "Soldier") == 1, "Third Path Iconoclast", "noncreature spells only");
    f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1), {}, 0);
    resolve_pending(f.b);
    report(f.count(0, "Soldier") == 2, "Third Path Iconoclast", "each noncreature spell");
    fixture g(deck, all);
    g.field(1, "Third Path Iconoclast");
    g.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    resolve_pending(g.b);
    report(g.count(1, "Soldier") == 0, "Third Path Iconoclast", "whenever you cast");
}

void test_ravenous_robots(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int robots = f.field(0, "Ravenous Robots");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}});
    resolve_pending(f.b);
    report(f.count(0, "Robot") == 0, "Ravenous Robots", "artifact spells only");
    f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    resolve_pending(f.b);
    const int robot = f.first(0, "Robot");
    report(f.count(0, "Robot") == 1 && f.is_token(0, "Robot", 1, 1, 0) &&
           current_has_type(f.b, *find_permanent(f.b, robot), card_type::artifact),
           "Ravenous Robots", "a 1/1 colorless Robot artifact creature token");
    // {R}, {T}: Creature tokens you control gain haste until end of turn.
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = engine_detail::create_tokens(f.b, 1, card_ref(f.get("Robot")), 1).front();
    report(!f.activate(robots, 1, pool_of(0, 0, 0, 0, 1, 0)), "Ravenous Robots", "costs {R}");
    report(f.activate(robots, 1, pool_of(0, 0, 0, 1, 0, 0)) && find_permanent(f.b, robots)->tapped,
           "Ravenous Robots", "activates by tapping");
    resolve_pending(f.b);
    report(f.has(robot, keyword::haste) && !f.has(bear, keyword::haste) && !f.has(theirs, keyword::haste) &&
           !f.has(robots, keyword::haste), "Ravenous Robots", "creature tokens you control gain haste");
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::main1);
    report(!f.has(robot, keyword::haste), "Ravenous Robots", "until end of turn");
    fixture g(deck, all);
    g.field(1, "Ravenous Robots");
    g.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    resolve_pending(g.b);
    report(g.count(1, "Robot") == 0 && g.count(0, "Robot") == 0, "Ravenous Robots", "whenever you cast");
}

void test_retrofitter_foundry(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int foundry = f.field(0, "Retrofitter Foundry");
    report(!f.activate(foundry, 2, pool_of(0, 0, 0, 0, 0, 1)), "Retrofitter Foundry", "a Servo costs {2}");
    report(f.activate(foundry, 2, pool_of(0, 0, 0, 0, 0, 2)) && find_permanent(f.b, foundry)->tapped,
           "Retrofitter Foundry", "{2}, {T}");
    resolve_pending(f.b);
    const int servo = f.first(0, "Servo");
    report(f.count(0, "Servo") == 1 && f.is_token(0, "Servo", 1, 1, 0) &&
           current_has_type(f.b, *find_permanent(f.b, servo), card_type::artifact), "Retrofitter Foundry",
           "a 1/1 colorless Servo artifact creature token");
    // {3}: Untap this artifact.
    report(!f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 2)), "Retrofitter Foundry", "untapping costs {3}");
    report(f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 3)), "Retrofitter Foundry", "{3}: untap");
    resolve_pending(f.b);
    report(!find_permanent(f.b, foundry)->tapped, "Retrofitter Foundry", "untaps");
    // {1}, {T}, Sacrifice a Servo: a Thopter with flying.
    const int bear = f.field(0, "Grizzly Bear");
    report(!f.activate(foundry, 3, pool_of(0, 0, 0, 0, 0, 1), {bear}), "Retrofitter Foundry", "only a Servo");
    report(f.activate(foundry, 3, pool_of(0, 0, 0, 0, 0, 1), {servo}) && !find_permanent(f.b, servo),
           "Retrofitter Foundry", "sacrifices the Servo");
    resolve_pending(f.b);
    const int thopter = f.first(0, "Thopter");
    report(f.is_token(0, "Thopter", 1, 1, 0) && f.has(thopter, keyword::flying), "Retrofitter Foundry",
           "a 1/1 colorless Thopter with flying");
    // {T}, Sacrifice a Thopter: a 4/4 Construct.
    find_permanent(f.b, foundry)->tapped = false;
    const int ring = f.field(0, "Sol Ring");
    report(!f.activate(foundry, 4, {}, {bear}) && !f.activate(foundry, 4, {}, {ring}), "Retrofitter Foundry",
           "only a Thopter");
    report(f.activate(foundry, 4, {}, {thopter}), "Retrofitter Foundry", "sacrifices the Thopter");
    resolve_pending(f.b);
    report(f.is_token(0, "Construct", 4, 4, 0) && f.count(0, "Construct") == 1 && f.count(0, "Thopter") == 0,
           "Retrofitter Foundry", "a 4/4 Construct");
    report(!f.activate(foundry, 2, pool_of(0, 0, 0, 0, 0, 2)), "Retrofitter Foundry", "tapped: no more Servos");
}

void test_legion_extruder(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    report(f.cast("Legion Extruder", pool_of(0, 0, 0, 1, 0, 1)), "Legion Extruder", "costs {1}{R}");
    pass_pair(f.b);
    const int life = f.b.players[1].life;
    report(f.choose(0, {1, -1}), "Legion Extruder", "enters: any target");
    resolve_pending(f.b);
    report(f.b.players[1].life == life - 2, "Legion Extruder", "2 damage");
    const int extruder = f.first(0, "Legion Extruder");
    const int ring = f.field(0, "Sol Ring");
    const int bear = f.field(0, "Grizzly Bear");
    report(!f.activate(extruder, 1, pool_of(0, 0, 0, 0, 0, 2), {extruder}), "Legion Extruder", "another artifact");
    report(!f.activate(extruder, 1, pool_of(0, 0, 0, 0, 0, 2), {bear}), "Legion Extruder", "an artifact");
    report(!f.activate(extruder, 1, pool_of(0, 0, 0, 0, 0, 1), {ring}), "Legion Extruder", "costs {2}");
    report(f.activate(extruder, 1, pool_of(0, 0, 0, 0, 0, 2), {ring}) && !find_permanent(f.b, ring) &&
           find_permanent(f.b, extruder)->tapped, "Legion Extruder", "{2}, {T}, sacrifice");
    resolve_pending(f.b);
    report(f.is_token(0, "Golem", 3, 3, 0) && f.count(0, "Golem") == 1 &&
           current_has_type(f.b, *find_permanent(f.b, f.first(0, "Golem")), card_type::artifact),
           "Legion Extruder", "a 3/3 colorless Golem artifact creature token");
}

void test_thopter_foundry(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int foundry = f.field(0, "Thopter Foundry");
    const int ring = f.field(0, "Sol Ring");
    const int servo = engine_detail::create_tokens(f.b, 0, card_ref(f.get("Servo")), 1).front();
    const int bear = f.field(0, "Grizzly Bear");
    const int life = f.b.players[0].life;
    report(!f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 1), {servo}), "Thopter Foundry", "a nontoken artifact");
    report(!f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 1), {bear}), "Thopter Foundry", "an artifact");
    report(!f.activate(foundry, 1, {}, {ring}), "Thopter Foundry", "costs {1}");
    report(f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 1), {ring}) && !find_permanent(f.b, ring) &&
           !find_permanent(f.b, foundry)->tapped, "Thopter Foundry", "sacrifices an artifact without tapping");
    resolve_pending(f.b);
    const int thopter = f.first(0, "Blue Thopter");
    report(f.is_token(0, "Blue Thopter", 1, 1, blue) && f.has(thopter, keyword::flying) &&
           current_has_type(f.b, *find_permanent(f.b, thopter), card_type::artifact), "Thopter Foundry",
           "a 1/1 blue Thopter artifact creature token with flying");
    report(f.b.players[0].life == life + 1, "Thopter Foundry", "you gain 1 life");
    report(f.activate(foundry, 1, pool_of(0, 0, 0, 0, 0, 1), {foundry}), "Thopter Foundry", "can sacrifice itself");
    resolve_pending(f.b);
    report(f.count(0, "Blue Thopter") == 2 && f.b.players[0].life == life + 2, "Thopter Foundry", "again");
}

void test_lingering_souls(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    report(!f.cast("Lingering Souls", pool_of(1, 0, 0, 0, 0, 1)), "Lingering Souls", "costs {2}{W}");
    set_hand(f.b, 0, {});
    report(f.cast("Lingering Souls", pool_of(1, 0, 0, 0, 0, 2)), "Lingering Souls", "a sorcery");
    resolve_pending(f.b);
    const auto spirits = f.named(0, "Spirit");
    report(spirits.size() == 2 && f.is_token(0, "Spirit", 1, 1, white) && f.has(spirits[0]->id, keyword::flying) &&
           f.has(spirits[1]->id, keyword::flying), "Lingering Souls", "two 1/1 white Spirit tokens with flying");
    // Flashback {1}{B}.
    const int grave = f.b.players[0].graveyard.back().id;
    f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
    report(!cast_from_graveyard(f.b, 0, grave, {}), "Lingering Souls", "flashback costs {1}{B}");
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
    report(!cast_from_graveyard(f.b, 0, grave, {}), "Lingering Souls", "flashback needs the {1}");
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    report(cast_from_graveyard(f.b, 0, grave, {}), "Lingering Souls", "flashback");
    resolve_pending(f.b);
    report(f.count(0, "Spirit") == 4 && f.b.players[0].graveyard.empty() && f.b.exile.size() == 1,
           "Lingering Souls", "two more, then it's exiled");
}

void test_titania(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int land = add_to_graveyard(f.b, 0, f.get("Forest"));
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const int theirs = add_to_graveyard(f.b, 1, f.get("Forest"));
    report(f.cast("Titania, Protector of Argoth", pool_of(0, 0, 0, 0, 2, 3)), "Titania, Protector of Argoth",
           "costs {3}{G}{G}");
    pass_pair(f.b);
    target pick_bear, pick_theirs, pick_land;
    pick_bear.graveyard_id = bear;
    pick_theirs.graveyard_id = theirs;
    pick_land.graveyard_id = land;
    report(!f.choose(0, pick_bear) && !f.choose(0, pick_theirs), "Titania, Protector of Argoth",
           "target land card from your graveyard");
    report(f.choose(0, pick_land), "Titania, Protector of Argoth", "targets your land card");
    resolve_pending(f.b);
    report(f.count(0, "Forest") == 1 && f.b.players[0].graveyard.size() == 1, "Titania, Protector of Argoth",
           "returns it to the battlefield");
    // A land you control put into a graveyard from the battlefield: a 5/3 green Elemental.
    engine_detail::move_battlefield_to_graveyard(f.b, {f.first(0, "Forest")});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Elemental") == 1 && f.is_token(0, "Elemental", 5, 3, green), "Titania, Protector of Argoth",
           "a 5/3 green Elemental token");
    // Not an opponent's land, a nonland, or a land going elsewhere.
    engine_detail::move_battlefield_to_graveyard(f.b, {f.field(1, "Forest")});
    engine_detail::move_battlefield_to_graveyard(f.b, {f.field(0, "Sol Ring")});
    engine_detail::move_card(f.b, f.field(0, "Forest"), {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const int discarded = put_in_hand(f.b, 0, f.get("Forest"));
    engine_detail::move_card(f.b, f.b.players[0].hand[discarded].id, {zone::graveyard});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Elemental") == 1, "Titania, Protector of Argoth", "a land you control, into a graveyard");
    // Two at once: two tokens.
    const int one = f.field(0, "Forest");
    const int two = f.field(0, "Mountain");
    engine_detail::move_battlefield_to_graveyard(f.b, {one, two});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Elemental") == 3, "Titania, Protector of Argoth", "each land");
}

void test_generous_ent(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    report(f.cast("Generous Ent", pool_of(0, 0, 0, 0, 1, 5)), "Generous Ent", "costs {5}{G}");
    resolve_pending(f.b);
    const int ent = f.first(0, "Generous Ent");
    const int food = f.first(0, "Food");
    report(ent && f.has(ent, keyword::reach) && current_power(f.b, *find_permanent(f.b, ent)) == 5 &&
           current_toughness(f.b, *find_permanent(f.b, ent)) == 7, "Generous Ent", "a 5/7 with reach");
    report(f.is_token(0, "Food", 0, 0, 0) && f.count(0, "Food") == 1 && current_has_type(f.b, *find_permanent(f.b, food), card_type::artifact),
           "Generous Ent", "enters: a Food token");
    // Food: {2}, {T}, Sacrifice this artifact: You gain 3 life.
    const int life = f.b.players[0].life;
    report(!f.activate(food, 1, pool_of(0, 0, 0, 0, 0, 1)), "Generous Ent", "Food costs {2}");
    report(f.activate(food, 1, pool_of(0, 0, 0, 0, 0, 2)) && !find_permanent(f.b, food), "Generous Ent",
           "sacrificing the Food");
    resolve_pending(f.b);
    report(f.b.players[0].life == life + 3, "Generous Ent", "you gain 3 life");
    // Forestcycling {1}: discard it to search for a Forest card.
    fixture g(deck, all);
    const int index = put_in_hand(g.b, 0, g.get("Generous Ent"));
    const int card_id = g.b.players[0].hand[index].id;
    g.b.players[0].mana = {};
    report(!activate_ability(g.b, 0, card_id, 1), "Generous Ent", "forestcycling costs {1}");
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(activate_ability(g.b, 0, card_id, 1) && g.b.players[0].graveyard.size() == 1, "Generous Ent",
           "discards itself");
    engine_detail::grant_priority(g.b, 0);
    resolve_pending(g.b);
    const auto view = library_search_for(g.b, 0);
    bool only_forests = view && !view->options.empty();
    int forest = 0;
    if (view)
        for (const auto& option : view->options) {
            if (option.name != "Forest") only_forests = false;
            forest = option.object_id;
        }
    report(only_forests, "Generous Ent", "searches for a Forest card");
    const auto hand = g.b.players[0].hand.size();
    const auto field = g.b.players[0].battlefield.size();
    report(view && choose_library_card(g.b, 0, view->request_id, forest) && g.b.players[0].hand.size() == hand + 1 &&
           g.b.players[0].hand.back().source->card_name == "Forest" && g.b.players[0].battlefield.size() == field,
           "Generous Ent", "puts it into your hand");
}
}

void run_cube_stage3c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 tokens\n";
    test_thraben_inspector(deck, all);
    test_monastery_mentor(deck, all);
    test_third_path_iconoclast(deck, all);
    test_ravenous_robots(deck, all);
    test_retrofitter_foundry(deck, all);
    test_legion_extruder(deck, all);
    test_thopter_foundry(deck, all);
    test_lingering_souls(deck, all);
    test_titania(deck, all);
    test_generous_ent(deck, all);
}
