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
    };
    expect_rejected_rows(rows, "lane W replacement rows");
}
}

void run_replacement_exile_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_draw_token_replacement(deck, all);
    test_extra_draws(deck, all);
    test_connive_extra_draw(deck, all);
    test_damage_heals(deck, all);
    test_rejected_rows();
}
