// Behaviour tests for the Stage 7 part 6 (lane Q) cube cards: classic spells and creatures.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7t_cards_with_tests = {
    "Six", "Underworld Breach"};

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
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return current_power(b, *object(id)); }
    int toughness(int id) const { return current_toughness(b, *object(id)); }
    void empty_graveyards() { b.players[0].graveyard.clear(); b.players[1].graveyard.clear(); }
    bool graveyard_cast(int who, int id, std::vector<target> targets, const cost_choice& choice, const mana_pool& pool) {
        engine_detail::grant_priority(b, who);
        b.players[who].mana = pool;
        return apply_game_action(b, {who, graveyard_cast_action{id, std::move(targets), std::nullopt, choice}});
    }
    // Attacks the opponent with these creatures and stops at the first decision of player 0, or
    // after combat.
    void attack(const std::vector<int>& attackers) {
        advance_to(b, turn_step::declare_attackers);
        std::vector<int> indexes;
        for (int id : attackers) indexes.push_back(index_of(0, id));
        CHECK(declare_attackers(b, indexes, {}));
    }
};

void test_six(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Six";
    {   // The attack trigger mills three; a land card may go to hand.
        fixture f(deck, all);
        const int six = f.field(0, name);
        report(current_has_keyword(f.b, *f.object(six), keyword::reach), name, "reach");
        f.empty_graveyards();
        advance_to(f.b, turn_step::declare_attackers);
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        put_on_library_top(f.b, 0, f.get("Forest"));
        put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        f.attack({six});
        resolve_pending(f.b);
        const auto look = library_look_for(f.b, 0);
        report(look && look->cards.size() == 3 && !look->cards[0].can_take && look->cards[1].can_take &&
                   !look->cards[2].can_take,
               name, "three cards milled; only the land card may go to hand");
        if (!look) return;
        library_look_choice choice;
        choice.hand = {look->cards[1].object_id};
        choice.graveyard = {look->cards[0].object_id, look->cards[2].object_id};
        CHECK(apply_game_action(f.b, {0, look_action{look->request_id, choice}}));
        report(f.in_zone(f.b.players[0].hand, "Forest") && f.in_zone(f.b.players[0].graveyard, "Grizzly Bear") &&
                   f.in_zone(f.b.players[0].graveyard, "Lightning Bolt") && f.b.players[0].graveyard.size() == 2,
               name, "the Forest to hand, the rest stay milled");
    }
    {   // Retrace for nonland permanent cards, during your turn only.
        fixture f(deck, all);
        f.field(0, name);
        f.empty_graveyards();
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const auto hand = set_hand(f.b, 0, {f.get("Forest"), f.get("Lightning Bolt")});
        cost_choice land, spell;
        land.discard_ids = {hand[0]};
        spell.discard_ids = {hand[1]};
        report(has_granted_retrace(f.b, 0, f.b.players[0].graveyard[0].source) &&
                   !has_granted_retrace(f.b, 0, f.b.players[0].graveyard[1].source),
               name, "a creature card has retrace; an instant card doesn't");
        report(!f.graveyard_cast(0, bolt, {player(1)}, land, pool_of(0, 0, 0, 1, 0, 0)), name,
               "an instant can't be retraced");
        report(!f.graveyard_cast(0, bear, {}, spell, pool_of(0, 0, 0, 0, 2, 0)) &&
                   !f.graveyard_cast(0, bear, {}, {}, pool_of(0, 0, 0, 0, 2, 0)),
               name, "retrace needs a land card discarded");
        report(f.graveyard_cast(0, bear, {}, land, pool_of(0, 0, 0, 0, 2, 0)), name, "cast for {1}{G} and a land");
        resolve_pending(f.b);
        report(f.first(0, "Grizzly Bear") != 0 && f.in_zone(f.b.players[0].graveyard, "Forest") &&
                   f.b.players[0].hand.size() == 1,
               name, "the creature is on the battlefield and the land card is discarded");
        // On the opponent's turn the creature card has no retrace.
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        f.next_upkeep_of(1);
        report(!has_granted_retrace(f.b, 0, f.b.players[0].graveyard.back().source), name,
               "not during an opponent's turn");
    }
}

void test_underworld_breach(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Underworld Breach";
    {
        fixture f(deck, all);
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 1)) > 0, name, "cast for {1}{R}");
        resolve_pending(f.b);
        const int breach = f.first(0, name);
        report(breach != 0, name, "it resolves");
        f.empty_graveyards();
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
        const int a = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int c = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        report(granted_escape_exiles(f.b, 0, f.b.players[0].graveyard[0].source) == 3 &&
                   granted_escape_exiles(f.b, 0, f.b.players[0].graveyard[1].source) == 0,
               name, "a nonland card has escape, exiling three others; a land card doesn't");
        cost_choice two, self, three;
        two.exile_ids = {forest, a};
        self.exile_ids = {bolt, forest, a};
        three.exile_ids = {forest, a, c};
        report(!f.graveyard_cast(0, bolt, {player(1)}, two, pool_of(0, 0, 0, 1, 0, 0)) &&
                   !f.graveyard_cast(0, bolt, {player(1)}, self, pool_of(0, 0, 0, 1, 0, 0)) &&
                   !f.graveyard_cast(0, bolt, {player(1)}, three, {}),
               name, "three other cards and the mana cost");
        report(f.graveyard_cast(0, bolt, {player(1)}, three, pool_of(0, 0, 0, 1, 0, 0)), name, "escape");
        resolve_pending(f.b);
        report(f.life(1) == 17 && f.in_zone(f.b.players[0].graveyard, "Lightning Bolt") &&
                   f.b.players[0].graveyard.size() == 1 && f.in_zone(f.b.exile, "Forest"),
               name, "3 damage; the other three are exiled and the Bolt returns to the graveyard");
        report(!f.graveyard_cast(0, bolt, {player(1)}, three, pool_of(0, 0, 0, 1, 0, 0)), name,
               "not without three other cards");
        // The opponent's graveyard cards have no escape.
        add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
        report(granted_escape_exiles(f.b, 1, f.b.players[1].graveyard.back().source) == 0, name,
               "only its controller's cards");
        // At the beginning of the end step, it is sacrificed.
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(!f.object(breach) && f.in_zone(f.b.players[0].graveyard, name), name, "sacrificed at the end step");
    }
}
}

void run_cube_stage7t_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_six(deck, all);
    test_underworld_breach(deck, all);
}
