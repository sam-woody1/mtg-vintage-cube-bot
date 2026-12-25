// Engine tests for impulse play and dash (Stage 7 part 3, lane G): exile_library_top, the
// then_play settings (cast or play, this turn / until the end of your next turn / while exiled,
// free, {N} more, by the owner), lands played from exile, the put_into_exile trigger and dash.
// Fixture cards 320-325.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int top(int who, const std::string& name) { return put_on_library_top(b, who, get(name)); }
    // The exiled card with this name, or 0.
    // The latest exiled card with this name, or 0.
    int exiled(const std::string& name) const {
        for (auto it = b.exile.rbegin(); it != b.exile.rend(); ++it)
            if (it->source->card_name == name) return it->id;
        return 0;
    }
    // Answers "you may" with `accept`.
    void may(int who, bool accept) {
        const auto ask = optional_choice_for(b, who);
        CHECK(ask.has_value());
        if (ask) CHECK(choose_optional(b, who, ask->request_id, accept));
    }
    std::size_t options(int who, int id) const { return temporary_cast_options(b, who, id).size(); }
    bool cast(int who, int id, std::vector<target> targets = {}, cost_choice choice = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, permitted_cast_action{id, 0, std::move(targets), std::nullopt, choice}});
    }
    bool in_graveyard(int who, const std::string& name) const {
        const auto& zone = b.players[who].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in_hand(int who, const std::string& name) const {
        const auto& zone = b.players[who].hand;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Player 0 attacks with `id` alone; nothing blocks, and combat damage and its triggers resolve.
    void attack(int id) {
        advance_to(b, turn_step::declare_attackers);
        CHECK(apply_game_action(b, {0, attack_action{{id}}}));
        resolve_pending(b);
        advance_to(b, turn_step::main2);
        resolve_pending(b);
    }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
};

// Gutter Prowler: combat damage exiles the damaged player's top card; its controller may cast it
// this turn (not play a land), for its mana cost; it goes to its owner's graveyard.
void test_exile_and_cast(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int prowler = f.field(0, "Gutter Prowler");
        f.top(1, "Healing Salve");
        f.attack(prowler);
        const int salve = f.exiled("Healing Salve");
        CHECK(salve > 0 && f.b.players[1].life == 19);
        CHECK(f.options(0, salve) == 1 && f.options(1, salve) == 0);
        CHECK(!f.cast(0, salve));   // its mana cost: {W}
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.cast(0, salve));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 23 && f.in_graveyard(1, "Healing Salve") && !f.in_graveyard(0, "Healing Salve"));
    }
    {   // A land isn't cast: no permission. An unused one ends with the turn; the card stays exiled.
        fixture f(deck, all);
        const int prowler = f.field(0, "Gutter Prowler");
        f.top(1, "Mountain");
        f.attack(prowler);
        const int mountain = f.exiled("Mountain");
        CHECK(mountain > 0 && f.options(0, mountain) == 0 && !f.cast(0, mountain));
        fixture g(deck, all);
        const int other = g.field(0, "Gutter Prowler");
        g.top(1, "Healing Salve");
        g.attack(other);
        const int salve = g.exiled("Healing Salve");
        g.next_upkeep_of(1);
        CHECK(g.exiled("Healing Salve") == salve && g.options(0, salve) == 0);
    }
}

// Ashfall Seer: two cards exiled together; a land among them is played with a land play, in a
// main phase with an empty stack; a sorcery keeps its timing. One counter for the batch.
void test_play_lands_and_batch(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int seer = f.field(0, "Ashfall Seer");
    f.top(0, "Divination");
    f.top(0, "Mountain");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{seer}}}));
    resolve_pending(f.b);
    const int mountain = f.exiled("Mountain"), divination = f.exiled("Divination");
    CHECK(mountain > 0 && divination > 0 && f.options(0, mountain) == 1 && f.options(0, divination) == 1);
    CHECK(f.counters(seer, "+1/+1") == 1);   // "one or more": once for both cards
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(!f.cast(0, divination));   // a sorcery: not during combat
    CHECK(f.b.players[0].mana.blue == 1);
    CHECK(!f.cast(0, mountain));     // nor a land
    advance_to(f.b, turn_step::main2);
    resolve_pending(f.b);
    f.b.players[0].lands_played_this_turn = 1;
    CHECK(!f.cast(0, mountain));     // no land play left
    f.b.players[0].lands_played_this_turn = 0;
    CHECK(!cast_with_permission(f.b, 0, mountain, {player(1)}));   // a land takes no targets
    cost_choice x;
    x.x = 1;
    CHECK(!f.cast(0, mountain, {}, x));
    mana_pool some;
    some.red = 1;
    CHECK(!cast_with_permission(f.b, 0, mountain, {}, some));
    CHECK(f.cast(0, mountain));
    CHECK(f.count(0, "Mountain") == 1 && f.b.players[0].lands_played_this_turn == 1 && f.exiled("Mountain") == 0);
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(f.cast(0, divination));
    const auto before = f.b.players[0].hand.size();
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == before + 2);
    // Cards exiled from the opponent's library or from a hand aren't "yours from library or graveyard".
    put_on_library_top(f.b, 1, f.get("Healing Salve"));
    const int before_counters = f.counters(seer, "+1/+1");
    engine_detail::move_card(f.b, f.b.players[1].library.back().id, {zone::exile});
    put_in_hand(f.b, 0, f.get("Healing Salve"));
    engine_detail::move_card(f.b, f.b.players[0].hand.back().id, {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    CHECK(f.counters(seer, "+1/+1") == before_counters);
    // ... but one from your graveyard is.
    const int grave = add_to_graveyard(f.b, 0, f.get("Healing Salve"));
    engine_detail::move_card(f.b, grave, {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    CHECK(f.counters(seer, "+1/+1") == before_counters + 1);
}

// Lingering Glimpse (your turn) and Cinder Recall (the opponent's turn): "until the end of your
// next turn" lasts through your next turn's cleanup, not longer.
void test_until_end_of_next_turn(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        f.top(0, "Healing Salve");
        CHECK(f.start(0, "Lingering Glimpse", pool_of(0, 1, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        const int salve = f.exiled("Healing Salve");
        CHECK(salve > 0 && f.options(0, salve) == 1);
        f.next_upkeep_of(1);
        CHECK(f.options(0, salve) == 1);
        f.next_upkeep_of(0);
        CHECK(f.options(0, salve) == 1);
        f.next_upkeep_of(1);
        CHECK(f.options(0, salve) == 0 && f.exiled("Healing Salve") == salve);
    }
    {
        fixture f(deck, all);
        const int seer = f.field(0, "Ashfall Seer");
        f.next_upkeep_of(1);
        const int grave = add_to_graveyard(f.b, 0, f.get("Healing Salve"));
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int index = put_in_hand(f.b, 0, f.get("Cinder Recall"));
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        target card;
        card.graveyard_id = grave;
        CHECK(play_card(f.b, 0, index, {card}));
        resolve_pending(f.b);
        const int salve = f.exiled("Healing Salve");
        CHECK(salve > 0 && f.options(0, salve) == 1);
        CHECK(f.counters(seer, "+1/+1") == 1);   // exiled from your graveyard
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        f.next_upkeep_of(0);
        CHECK(f.options(0, salve) == 1);
        f.next_upkeep_of(1);
        CHECK(f.options(0, salve) == 0);
    }
}

// Covetous Binder: the owner may play the card for as long as it stays exiled, for {2} more,
// and may use an alternative cost (plus the {2}).
void test_owner_plays_while_exiled(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        set_hand(f.b, 1, {f.get("Healing Salve"), f.get("Divination"), f.get("Mountain")});
        CHECK(f.start(0, "Covetous Binder", pool_of(1, 0, 0, 0, 0, 2)) > 0);
        resolve_pending(f.b, true);
        f.may(0, true);
        const auto ask = hand_choice_for(f.b, 0);
        CHECK(ask.has_value());
        if (!ask) return;
        const int salve_in_hand = f.b.players[1].hand[0].id;
        CHECK(!ask->cards[2].eligible);   // nonland
        CHECK(choose_hand_cards(f.b, 0, ask->request_id, {salve_in_hand}));
        resolve_pending(f.b, true);
        const int salve = f.exiled("Healing Salve");
        CHECK(salve > 0 && f.options(1, salve) == 1 && f.options(0, salve) == 0);
        f.b.players[1].mana = pool_of(1, 0, 0, 0, 0, 1);
        CHECK(!f.cast(1, salve));   // {W} plus {2}
        f.b.players[1].mana = pool_of(1, 0, 0, 0, 0, 2);
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        CHECK(f.options(1, salve) == 1);   // as long as it remains exiled
        f.b.players[1].mana = pool_of(1, 0, 0, 0, 0, 2);
        CHECK(f.cast(1, salve));
        resolve_pending(f.b, true);
        CHECK(f.b.players[1].life == 23 && f.in_graveyard(1, "Healing Salve") && f.b.cast_permissions.empty());
    }
    {   // Quick Ember's alternative cost (2 life on your turn) can be used, plus the {2}.
        fixture f(deck, all);
        set_hand(f.b, 1, {f.get("Quick Ember")});
        CHECK(f.start(0, "Covetous Binder", pool_of(1, 0, 0, 0, 0, 2)) > 0);
        resolve_pending(f.b, true);
        f.may(0, true);
        if (const auto ask = hand_choice_for(f.b, 0))
            CHECK(choose_hand_cards(f.b, 0, ask->request_id, {f.b.players[1].hand[0].id}));
        resolve_pending(f.b, true);
        const int ember = f.exiled("Quick Ember");
        CHECK(ember > 0);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        cost_choice alternative;
        alternative.option = 1;
        f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(!f.cast(1, ember, {player(0)}, alternative));
        f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 2);
        const int life = f.b.players[1].life;
        CHECK(f.cast(1, ember, {player(0)}, alternative));
        resolve_pending(f.b, true);
        CHECK(f.b.players[1].life == life - 2 && f.b.players[0].life == 18);
    }
}

// Unbound Archive: without paying its mana cost (so no alternative cost), lands too.
void test_free_play(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int archive = f.field(0, "Unbound Archive");
    f.top(0, "Divination");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{archive, 1, {}, {}}}));
    resolve_pending(f.b, true);
    const int divination = f.exiled("Divination");
    CHECK(divination > 0 && f.options(0, divination) == 1);
    const auto before = f.b.players[0].hand.size();
    CHECK(f.cast(0, divination));
    resolve_pending(f.b, true);
    CHECK(f.b.players[0].hand.size() == before + 2);
    // A land, played free.
    find_permanent(f.b, archive)->tapped = false;
    f.top(0, "Mountain");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{archive, 1, {}, {}}}));
    resolve_pending(f.b, true);
    CHECK(f.cast(0, f.exiled("Mountain")) && f.count(0, "Mountain") == 1);
    // No alternative cost with a free cast.
    find_permanent(f.b, archive)->tapped = false;
    f.top(0, "Quick Ember");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{archive, 1, {}, {}}}));
    resolve_pending(f.b, true);
    const int ember = f.exiled("Quick Ember");
    cost_choice alternative;
    alternative.option = 1;
    CHECK(!f.cast(0, ember, {player(1)}, alternative));
    CHECK(f.cast(0, ember, {player(1)}));
    resolve_pending(f.b, true);
    CHECK(f.b.players[0].life == 20 && f.b.players[1].life == 18);
}

// Dash: cast for {1}{R}, it has haste and returns to its owner's hand at the next end step.
void test_dash(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Gutter Prowler"));
        const int id = f.b.players[0].hand[index].id;
        cost_choice dash;
        dash.option = 1;
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
        CHECK(!apply_game_action(f.b, {0, play_action{id, {}, dash}}));   // {1}{R}
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
        CHECK(apply_game_action(f.b, {0, play_action{id, {}, dash}}));
        resolve_pending(f.b, true);
        const int prowler = f.first(0, "Gutter Prowler");
        CHECK(prowler > 0 && f.has(prowler, keyword::haste) && f.b.players[0].mana.red == 0);
        // With a continuous effect in play its characteristics are computed in full: still haste.
        continuous_effect pump;
        pump.target_id = prowler;
        pump.change.stats = {0, 1};   // +0/+1, so its combat damage below is unchanged
        CHECK(add_continuous_effect(f.b, pump));
        CHECK(f.has(prowler, keyword::haste));
        f.top(1, "Healing Salve");
        f.attack(prowler);   // haste: attacks the turn it arrives
        CHECK(f.b.players[1].life == 19);
        CHECK(find_permanent(f.b, prowler) != nullptr);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b, true);
        CHECK(f.first(0, "Gutter Prowler") == 0 && f.in_hand(0, "Gutter Prowler"));
    }
    {   // Cast for its mana cost: no haste, and it stays.
        fixture f(deck, all);
        CHECK(f.start(0, "Gutter Prowler", pool_of(0, 0, 0, 1, 0, 0)) > 0);
        resolve_pending(f.b, true);
        const int prowler = f.first(0, "Gutter Prowler");
        CHECK(prowler > 0 && !f.has(prowler, keyword::haste));
        f.next_upkeep_of(1);
        CHECK(find_permanent(f.b, prowler) != nullptr);
    }
    {   // A dashed creature that left and came back is a new object: it stays.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Gutter Prowler"));
        cost_choice dash;
        dash.option = 1;
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, dash}}));
        resolve_pending(f.b, true);
        const int prowler = f.first(0, "Gutter Prowler");
        const auto exiled = engine_detail::move_card(f.b, prowler, {zone::exile});
        CHECK(exiled.has_value());
        if (exiled) engine_detail::move_card(f.b, *exiled, {zone::battlefield, 0});
        const int back = f.first(0, "Gutter Prowler");
        CHECK(back > 0 && !f.has(back, keyword::haste));
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b, true);
        CHECK(f.first(0, "Gutter Prowler") == back);
    }
}

// Cinder Gambler: "discard up to two, then draw that many"; an intervening "if four or more cards
// in your graveyard" checked as it triggers and again as it resolves; a random graveyard card to play.
void test_discard_draw_and_random_exile(const std::vector<card>& deck, const std::vector<card>& all) {
    for (int picks = 0; picks <= 2; ++picks) {
        fixture f(deck, all);
        const auto hand = set_hand(f.b, 0, {f.get("Mountain"), f.get("Healing Salve"), f.get("Divination")});
        const auto library = f.b.players[0].library.size();
        CHECK(f.start(0, "Cinder Gambler", pool_of(0, 0, 0, 1, 0, 1)) > 0);
        resolve_pending(f.b, true);
        const auto ask = hand_choice_for(f.b, 0);
        CHECK(ask && ask->min == 0 && ask->count == 2);
        if (!ask) continue;
        std::vector<int> chosen(hand.begin(), hand.begin() + picks);
        CHECK(choose_hand_cards(f.b, 0, ask->request_id, chosen));
        resolve_pending(f.b, true);
        CHECK(f.b.players[0].graveyard.size() == static_cast<std::size_t>(picks));
        CHECK(f.b.players[0].hand.size() == 3 && f.b.players[0].library.size() == library - picks);
    }
    {   // An empty hand: nothing to discard, nothing drawn.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        CHECK(f.start(0, "Cinder Gambler", pool_of(0, 0, 0, 1, 0, 1)) > 0);
        f.b.players[0].hand.clear();
        resolve_pending(f.b, true);
        CHECK(!hand_choice_for(f.b, 0) && f.b.players[0].hand.empty());
    }
    for (int cards = 3; cards <= 4; ++cards) {   // the trigger needs four cards in the graveyard
        fixture f(deck, all);
        const int gambler = f.field(0, "Cinder Gambler");
        for (int i = 0; i < cards; ++i) add_to_graveyard(f.b, 0, f.get("Mountain"));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{gambler}}}));
        CHECK(f.b.priority.pending.size() + f.b.priority.stack.size() == static_cast<std::size_t>(cards - 3));
        resolve_pending(f.b, true);
        CHECK(f.b.exile.size() == static_cast<std::size_t>(cards - 3));
        CHECK(f.b.players[0].graveyard.size() == 3);
        if (cards == 4) {
            const int mountain = f.exiled("Mountain");
            CHECK(f.options(0, mountain) == 1);
            advance_to(f.b, turn_step::main2);
            CHECK(f.cast(0, mountain) && f.count(0, "Mountain") == 1);
        }
    }
    {   // Checked again as it resolves.
        fixture f(deck, all);
        const int gambler = f.field(0, "Cinder Gambler");
        for (int i = 0; i < 4; ++i) add_to_graveyard(f.b, 0, f.get("Mountain"));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{gambler}}}));
        CHECK(f.b.priority.pending.size() + f.b.priority.stack.size() == 1);
        f.b.players[0].graveyard.pop_back();
        resolve_pending(f.b, true);
        CHECK(f.b.exile.empty() && f.b.players[0].graveyard.size() == 3);
    }
    {   // A random card: different seeds pick different cards.
        bool varied = false;
        int first = -1;
        for (unsigned seed = 1; seed <= 8 && !varied; ++seed) {
            fixture f(deck, all);
            f.b.rng.seed(seed);
            const int gambler = f.field(0, "Cinder Gambler");
            std::vector<int> ids;
            for (const char* name : {"Mountain", "Forest", "Healing Salve", "Divination", "Grizzly Bear"})
                ids.push_back(add_to_graveyard(f.b, 0, f.get(name)));
            advance_to(f.b, turn_step::declare_attackers);
            CHECK(apply_game_action(f.b, {0, attack_action{{gambler}}}));
            resolve_pending(f.b, true);
            CHECK(f.b.exile.size() == 1);
            if (f.b.exile.empty()) break;
            const int picked = static_cast<int>(std::find_if(ids.begin(), ids.end(), [&](int id) {
                return std::none_of(f.b.players[0].graveyard.begin(), f.b.players[0].graveyard.end(),
                                    [id](const card_instance& each) { return each.id == id; });
            }) - ids.begin());
            if (first < 0) first = picked;
            else if (picked != first) varied = true;
        }
        CHECK(varied);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET then_play = 'cast' WHERE card_id = 321 AND ability_index = 2",
         "then_play on put_counters"},
        {"UPDATE card_effects SET then_play_until = 'while_exiled' WHERE card_id = 321 AND ability_index = 2",
         "then_play_until without then_play"},
        {"UPDATE card_effects SET then_play_free = 1 WHERE card_id = 321 AND ability_index = 2",
         "then_play_free without then_play"},
        {"UPDATE card_effects SET then_play_cost_increase = 1 WHERE card_id = 321 AND ability_index = 2",
         "then_play_cost_increase without then_play"},
        {"UPDATE card_effects SET then_play_by_owner = 1 WHERE card_id = 321 AND ability_index = 2",
         "then_play_by_owner without then_play"},
        {"UPDATE card_effects SET then_play_cost_increase = 2 WHERE card_id = 324", "a free play that costs more"},
        {"UPDATE card_effects SET link = 'until_source_leaves' WHERE card_id = 323 AND position = 2",
         "a linked impulse exile"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 322", "exile_library_top of no cards"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 322", "exile_library_top of a creature"},
        {"UPDATE card_triggers SET from_zone = NULL WHERE card_id = 321 AND ability_index = 2",
         "put_into_exile from anywhere"},
        {"UPDATE card_triggers SET from_zone = 'hand' WHERE card_id = 321 AND ability_index = 2",
         "put_into_exile from a hand"},
        {"UPDATE card_triggers SET to_zone = 'exile' WHERE card_id = 321 AND ability_index = 2",
         "put_into_exile with a to_zone"},
        {"UPDATE card_triggers SET event = 'put_into_graveyard', once_per_batch = 0 WHERE card_id = 321 AND "
         "ability_index = 2",
         "'library|graveyard' on put_into_graveyard"},
        {"UPDATE card_cost_options SET life = 1 WHERE card_id = 320", "dash with life"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 320", "a free dash"},
        {"UPDATE card_cost_options SET condition = 'your_turn' WHERE card_id = 320", "dash with a condition"},
        {"UPDATE card_cost_options SET exile_from_hand = 1, exile_filter = 'red' WHERE card_id = 320",
         "dash exiling a card"},
        {"UPDATE card_cost_options SET return_to_hand = 1, return_filter = 'land' WHERE card_id = 320",
         "dash returning a land"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (324, 1, 'dash', '{1}')",
         "dash on an artifact"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (320, 2, 'dash', '{2}')",
         "two dash costs"},
    };
    const bad_row gambler[] = {
        {"UPDATE card_triggers SET if_graveyard_count = 4 WHERE card_id = 326 AND ability_index = 1",
         "an intervening if whose rows don't check it"},
        {"UPDATE card_effects SET condition_count = 3 WHERE card_id = 326 AND ability_index = 2",
         "an intervening if checked again with another count"},
        {"UPDATE card_effects SET condition = 'threshold' WHERE card_id = 326 AND ability_index = 2",
         "an intervening if checked again with another condition"},
        {"UPDATE card_effects SET optional = NULL WHERE card_id = 326 AND ability_index = 1 AND position = 1",
         "discard_chosen for you, not up to"},
        {"UPDATE card_effects SET action = 'gain_life' WHERE card_id = 326 AND ability_index = 1 AND position = 2",
         "'discarded' on gain_life"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 326 AND ability_index = 1 AND position = 2",
         "'discarded' with an amount"},
        {"UPDATE card_effects SET position = 0 WHERE card_id = 326 AND ability_index = 1 AND position = 2",
         "'discarded' before the discard"},
        {"INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (326, 1, '{1}'); "
         "UPDATE card_effects SET event = 'activated' WHERE card_id = 326 AND ability_index = 1 AND position = 1",
         "'discarded' after an activated ability's discard", true},
        {"UPDATE card_triggers SET if_graveyard_count = 0 WHERE card_id = 326 AND ability_index = 2; "
         "UPDATE card_effects SET condition = NULL, condition_count = 0 WHERE card_id = 326 AND ability_index = 2; "
         "UPDATE card_effects SET ability_index = 2, position = 2 WHERE card_id = 326 AND ability_index = 1 AND "
         "position = 2",
         "'discarded' after another triggered ability's discard", true},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 326 AND ability_index = 2", "exile_graveyard_random of none"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 326 AND ability_index = 2",
         "exile_graveyard_random from another graveyard"},
    };
    expect_rejected_rows(cases, "impulse rows");
    expect_rejected_rows(gambler, "discard and graveyard rows");
}
}

void run_impulse_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Impulse play and dash\n";
    test_exile_and_cast(deck, all);
    test_play_lands_and_batch(deck, all);
    test_until_end_of_next_turn(deck, all);
    test_owner_plays_while_exiled(deck, all);
    test_free_play(deck, all);
    test_dash(deck, all);
    test_discard_draw_and_random_exile(deck, all);
    test_rejected_rows();
}
