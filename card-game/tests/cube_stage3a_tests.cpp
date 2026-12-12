// Behaviour tests for the Stage 3 cube cards that needed keywords: Cathar Commando, Faerie
// Mastermind, Snapcaster Mage, Griselbrand and Sylvan Caryatid.
#include "casting_permissions.h"
#include "color_choice.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage3a_cards_with_tests = {"Cathar Commando", "Faerie Mastermind",
                                                                "Snapcaster Mage", "Griselbrand", "Sylvan Caryatid",
                                                                "Mother of Runes", "Giver of Runes"};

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
    permanent* named(int player, const std::string& name) {
        for (auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return &each;
        return nullptr;
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& each) { return each.source->card_name == name; });
    }
    // Player `who` casts the card from hand with this pool; it doesn't resolve yet.
    bool cast(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, who, get(name));
        b.players[who].mana = pool;
        return apply_game_action(b, {who, play_action{b.players[who].hand[index].id, std::move(targets), {}}});
    }
};

bool keywords(const Battle& b, const permanent* object, std::initializer_list<keyword> wanted) {
    return object && std::all_of(wanted.begin(), wanted.end(), [&](keyword k) { return current_has_keyword(b, *object, k); });
}

void test_cathar_commando(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    // Flash: cast during the opponent's turn, with a spell on the stack.
    report(f.cast(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}), "Cathar Commando", "setup");
    report(f.cast(0, "Cathar Commando", pool_of(1, 0, 0, 0, 0, 1)), "Cathar Commando", "flash");
    resolve_pending(f.b);
    permanent* commando = f.named(0, "Cathar Commando");
    report(commando && current_power(f.b, *commando) == 3 && current_toughness(f.b, *commando) == 1,
           "Cathar Commando", "is a 3/1");
    const int ring = f.field(1, "Sol Ring");
    const int bear = f.field(1, "Grizzly Bear");
    const int id = commando ? commando->id : 0;
    target creature_target;
    creature_target.permanent_id = bear;
    report(!apply_game_action(f.b, {0, activate_action{id, 1, {creature_target}}}), "Cathar Commando", "costs {1}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!apply_game_action(f.b, {0, activate_action{id, 1, {creature_target}}}), "Cathar Commando", "target artifact or enchantment");
    target ring_target;
    ring_target.permanent_id = ring;
    report(apply_game_action(f.b, {0, activate_action{id, 1, {ring_target}}}) && !f.named(0, "Cathar Commando") &&
           f.in_zone(f.b.players[0].graveyard, "Cathar Commando"), "Cathar Commando", "sacrificed as a cost");
    resolve_pending(f.b);
    report(!find_permanent(f.b, ring) && f.in_zone(f.b.players[1].graveyard, "Sol Ring"), "Cathar Commando",
           "destroys the artifact");
    // An enchantment.
    fixture g(deck, all);
    const int other = g.field(0, "Cathar Commando");
    const int attack = g.field(1, "Sneak Attack");
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    target enchantment;
    enchantment.permanent_id = attack;
    report(apply_game_action(g.b, {0, activate_action{other, 1, {enchantment}}}), "Cathar Commando", "targets an enchantment");
    resolve_pending(g.b);
    report(!find_permanent(g.b, attack), "Cathar Commando", "destroys the enchantment");
}

void test_faerie_mastermind(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int faerie = f.field(0, "Faerie Mastermind");
    permanent* object = find_permanent(f.b, faerie);
    report(keywords(f.b, object, {keyword::flash, keyword::flying}) && current_power(f.b, *object) == 2 &&
           current_toughness(f.b, *object) == 1, "Faerie Mastermind", "a 2/1 with flash and flying");
    const auto hand = f.b.players[0].hand.size();
    engine_detail::draw_card(f.b, 1);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand, "Faerie Mastermind", "not on the opponent's first card");
    engine_detail::draw_card(f.b, 1);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1, "Faerie Mastermind", "you draw on their second card");
    engine_detail::draw_card(f.b, 1);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1, "Faerie Mastermind", "only their second card");
    // Your own second card doesn't count.
    fixture g(deck, all);
    g.field(0, "Faerie Mastermind");
    const auto mine = g.b.players[0].hand.size();
    engine_detail::draw_card(g.b, 0);
    engine_detail::draw_card(g.b, 0);
    engine_detail::grant_priority(g.b, 0);
    resolve_pending(g.b);
    report(g.b.players[0].hand.size() == mine + 2, "Faerie Mastermind", "an opponent's draws only");
    // {3}{U}: each player draws a card.
    const int id = g.named(0, "Faerie Mastermind")->id;
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    report(!apply_game_action(g.b, {0, activate_action{id, 1, {}}}), "Faerie Mastermind", "costs {3}{U}");
    g.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 3);
    const auto theirs = g.b.players[1].hand.size();
    report(apply_game_action(g.b, {0, activate_action{id, 1, {}}}), "Faerie Mastermind", "activates");
    resolve_pending(g.b);
    report(g.b.players[0].hand.size() == mine + 3 && g.b.players[1].hand.size() == theirs + 1 &&
           find_permanent(g.b, id) && !find_permanent(g.b, id)->tapped, "Faerie Mastermind", "each player draws a card");
}

void test_snapcaster_mage(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const int ring = add_to_graveyard(f.b, 0, f.get("Sol Ring"));
    const int theirs = add_to_graveyard(f.b, 1, f.get("Night's Whisper"));
    report(f.cast(0, "Snapcaster Mage", pool_of(0, 1, 0, 0, 0, 1)) && pass_pair(f.b), "Snapcaster Mage", "casts");
    permanent* mage = f.named(0, "Snapcaster Mage");
    report(keywords(f.b, mage, {keyword::flash}), "Snapcaster Mage", "flash");
    report(trigger_choice_player(f.b) == 0, "Snapcaster Mage", "enters trigger");
    report(!apply_game_action(f.b, {0, trigger_action{0, {target{-1, -1, 0, ring}}}}), "Snapcaster Mage",
           "instant or sorcery card");
    report(!apply_game_action(f.b, {0, trigger_action{0, {target{-1, -1, 0, theirs}}}}), "Snapcaster Mage",
           "in your graveyard");
    report(apply_game_action(f.b, {0, trigger_action{0, {target{-1, -1, 0, bolt}}}}), "Snapcaster Mage",
           "targets Lightning Bolt");
    resolve_pending(f.b);
    const auto grants = temporary_cast_options(f.b, 0, bolt);
    report(grants.size() == 1 && !grants.front().alternate_cost, "Snapcaster Mage",
           "flashback for its mana cost");
    f.b.players[0].mana = {};
    report(!cast_with_permission(f.b, 0, bolt, {{1, -1}}), "Snapcaster Mage", "the cost is paid");
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(cast_with_permission(f.b, 0, bolt, {{1, -1}}) && pass_pair(f.b), "Snapcaster Mage", "casts it");
    report(f.b.players[1].life == 17 && f.in_zone(f.b.exile, "Lightning Bolt") &&
           !f.in_zone(f.b.players[0].graveyard, "Lightning Bolt"), "Snapcaster Mage", "then exiles it");
    // Only until end of turn.
    fixture g(deck, all);
    const int later = add_to_graveyard(g.b, 0, g.get("Lightning Bolt"));
    report(g.cast(0, "Snapcaster Mage", pool_of(0, 1, 0, 0, 0, 1)) && pass_pair(g.b) &&
           apply_game_action(g.b, {0, trigger_action{0, {target{-1, -1, 0, later}}}}), "Snapcaster Mage", "setup");
    resolve_pending(g.b);
    advance_to(g.b, turn_step::upkeep);
    report(temporary_cast_options(g.b, 0, later).empty(), "Snapcaster Mage", "until end of turn");
}

void test_griselbrand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int demon = f.field(0, "Griselbrand");
    permanent* object = find_permanent(f.b, demon);
    report(keywords(f.b, object, {keyword::flying, keyword::lifelink}) && current_power(f.b, *object) == 7,
           "Griselbrand", "a 7/7 with flying and lifelink");
    const auto hand = f.b.players[0].hand.size();
    f.b.players[0].life = 6;
    report(!apply_game_action(f.b, {0, activate_action{demon, 1, {}}}), "Griselbrand", "needs 7 life to pay");
    f.b.players[0].life = 20;
    report(apply_game_action(f.b, {0, activate_action{demon, 1, {}}}) && f.b.players[0].life == 13, "Griselbrand", "pay 7 life");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 7, "Griselbrand", "draw seven cards");
    // Lifelink in combat.
    object = find_permanent(f.b, demon);
    object->summoning_sick = false;
    advance_to(f.b, turn_step::declare_attackers);
    for (std::size_t i = 0; i < f.b.players[0].battlefield.size(); ++i)
        if (f.b.players[0].battlefield[i].id == demon) report(declare_attackers(f.b, {static_cast<int>(i)}), "Griselbrand", "attacks");
    advance_to(f.b, turn_step::end_combat);
    report(f.b.players[1].life == 13 && f.b.players[0].life == 20, "Griselbrand", "lifelink");
}

void test_sylvan_caryatid(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int plant = f.field(0, "Sylvan Caryatid");
    permanent* object = find_permanent(f.b, plant);
    report(keywords(f.b, object, {keyword::defender, keyword::hexproof}) && current_power(f.b, *object) == 0 &&
           current_toughness(f.b, *object) == 3, "Sylvan Caryatid", "a 0/3 with defender and hexproof");
    object->summoning_sick = true;
    report(!activate_mana_ability(f.b, 0, plant, 1, 0), "Sylvan Caryatid", "summoning sick");
    object->summoning_sick = false;
    report(activate_mana_ability(f.b, 0, plant, 1, 2) && f.b.players[0].mana.black == 1, "Sylvan Caryatid",
           "{T}: one mana of any color");
    find_permanent(f.b, plant)->tapped = false;
    f.b.players[0].mana = {};
    report(activate_mana_ability(f.b, 0, plant, 1, 4) && f.b.players[0].mana.green == 1, "Sylvan Caryatid", "green");
    find_permanent(f.b, plant)->tapped = false;
    f.b.players[0].mana = {};
    // Hexproof: the opponent can't target it, its controller can.
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    target at;
    at.permanent_id = plant;
    const int bolt = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    report(!play_card(f.b, 1, bolt, {at}), "Sylvan Caryatid", "hexproof");
    f.b.players[1].mana = {};
    report(f.cast(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at}), "Sylvan Caryatid", "you can target it");
    // Defender: it can't attack.
    fixture g(deck, all);
    const int wall = g.field(0, "Sylvan Caryatid");
    find_permanent(g.b, wall)->summoning_sick = false;
    advance_to(g.b, turn_step::declare_attackers);
    report(!declare_attackers(g.b, {static_cast<int>(g.b.players[0].battlefield.size()) - 1}), "Sylvan Caryatid",
           "defender");
}

// Player 1 tries to target this permanent with Lightning Bolt (red) or Pyrite Spellbomb (colorless).
bool opponent_targets(fixture& f, int id, bool with_bolt) {
    target at;
    at.permanent_id = id;
    if (priority_player(f.b) == 0 && !pass_priority(f.b, 0)) return false;
    bool ok;
    if (with_bolt) {
        const int index = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
        ok = apply_game_action(f.b, {1, play_action{f.b.players[1].hand[index].id, {at}, {}}});
    } else {
        const int bomb = f.field(1, "Pyrite Spellbomb");
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
        ok = apply_game_action(f.b, {1, activate_action{bomb, 1, {at}}});
    }
    f.b.players[1].mana = {};
    return ok;
}

void test_mother_of_runes(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int mother = f.field(0, "Mother of Runes");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    const auto activate = [&](int id) {
        target at;
        at.permanent_id = id;
        return apply_game_action(f.b, {0, activate_action{mother, 1, {at}}});
    };
    find_permanent(f.b, mother)->summoning_sick = true;
    report(!activate(bear), "Mother of Runes", "{T}: not while summoning sick");
    find_permanent(f.b, mother)->summoning_sick = false;
    report(!activate(theirs), "Mother of Runes", "target creature you control");
    report(activate(bear) && find_permanent(f.b, mother)->tapped && pass_pair(f.b), "Mother of Runes", "activates");
    const auto ask = color_choice_for(f.b, 0);
    report(ask && !ask->allow_colorless && !color_choice_for(f.b, 1), "Mother of Runes", "you choose a color");
    if (!ask) return;
    report(!choose_color(f.b, 0, ask->request_id, 0), "Mother of Runes", "not colorless");
    report(!choose_color(f.b, 0, ask->request_id, color_bit(card_color::red) | color_bit(card_color::blue)),
           "Mother of Runes", "one color");
    report(!choose_color(f.b, 1, ask->request_id, color_bit(card_color::red)), "Mother of Runes", "only you");
    report(choose_color(f.b, 0, ask->request_id, color_bit(card_color::red)), "Mother of Runes", "chooses red");
    resolve_pending(f.b);
    report(!opponent_targets(f, bear, true), "Mother of Runes", "protection from red");
    report(opponent_targets(f, bear, false), "Mother of Runes", "only from that color");
    resolve_pending(f.b);
    // It can protect itself. Until end of turn.
    fixture g(deck, all);
    const int self = g.field(0, "Mother of Runes");
    target at;
    at.permanent_id = self;
    report(apply_game_action(g.b, {0, activate_action{self, 1, {at}}}) && pass_pair(g.b), "Mother of Runes",
           "targets itself");
    const auto own = color_choice_for(g.b, 0);
    report(own && choose_color(g.b, 0, own->request_id, color_bit(card_color::red)), "Mother of Runes", "chooses");
    resolve_pending(g.b);
    report(!opponent_targets(g, self, true), "Mother of Runes", "protects itself");
    advance_to(g.b, turn_step::cleanup);
    advance_to(g.b, turn_step::main1);
    report(g.b.active_player == 1 && opponent_targets(g, self, true), "Mother of Runes", "until end of turn");
}

void test_giver_of_runes(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int giver = f.field(0, "Giver of Runes");
    const int bear = f.field(0, "Grizzly Bear");
    target self;
    self.permanent_id = giver;
    report(!apply_game_action(f.b, {0, activate_action{giver, 1, {self}}}), "Giver of Runes", "another target");
    target enemy;
    enemy.permanent_id = f.field(1, "Grizzly Bear");
    report(!apply_game_action(f.b, {0, activate_action{giver, 1, {enemy}}}), "Giver of Runes", "creature you control");
    target at;
    at.permanent_id = bear;
    report(apply_game_action(f.b, {0, activate_action{giver, 1, {at}}}) && pass_pair(f.b), "Giver of Runes",
           "activates");
    const auto ask = color_choice_for(f.b, 0);
    report(ask && ask->allow_colorless, "Giver of Runes", "colorless or a color");
    if (!ask) return;
    report(choose_color(f.b, 0, ask->request_id, 0), "Giver of Runes", "chooses colorless");
    resolve_pending(f.b);
    report(!opponent_targets(f, bear, false), "Giver of Runes", "protection from colorless");
    report(opponent_targets(f, bear, true), "Giver of Runes", "not from red");
    // A color works too.
    fixture g(deck, all);
    const int other_giver = g.field(0, "Giver of Runes");
    const int other_bear = g.field(0, "Grizzly Bear");
    target again;
    again.permanent_id = other_bear;
    report(apply_game_action(g.b, {0, activate_action{other_giver, 1, {again}}}) && pass_pair(g.b), "Giver of Runes",
           "activates again");
    const auto second = color_choice_for(g.b, 0);
    report(second && choose_color(g.b, 0, second->request_id, color_bit(card_color::red)), "Giver of Runes",
           "chooses red");
    resolve_pending(g.b);
    report(!opponent_targets(g, other_bear, true) && opponent_targets(g, other_bear, false), "Giver of Runes",
           "protection from red only");
}
}

void run_cube_stage3a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 keywords\n";
    test_cathar_commando(deck, all);
    test_faerie_mastermind(deck, all);
    test_snapcaster_mage(deck, all);
    test_griselbrand(deck, all);
    test_sylvan_caryatid(deck, all);
    test_mother_of_runes(deck, all);
    test_giver_of_runes(deck, all);
}
