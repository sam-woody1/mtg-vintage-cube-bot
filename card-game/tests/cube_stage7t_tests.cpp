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
    "Six", "Underworld Breach", "Voice of Victory", "Descendant of Storms", "Raffine, Scheming Seer",
    "Orcish Bowmasters", "Balance", "Tear Asunder",
    "Thassa's Oracle", "Subtlety", "Flash", "Atraxa, Grand Unifier"};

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
void test_voice_of_victory(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Voice of Victory";
    {   // Mobilize 2: two tapped and attacking Warriors, sacrificed at the next end step.
        fixture f(deck, all);
        const int voice = f.field(0, name);
        f.attack({voice});
        resolve_pending(f.b);
        int warriors = 0;
        bool tapped_attacking = true;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Warrior") {
                ++warriors;
                tapped_attacking = tapped_attacking && each.tapped && each.attacking &&
                                   current_power(f.b, each) == 1 && current_toughness(f.b, each) == 1;
            }
        report(warriors == 2 && tapped_attacking, name, "two tapped and attacking 1/1 Warriors");
        advance_to(f.b, turn_step::main2);
        report(f.life(1) == 17, name, "the Warriors deal damage with it");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Warrior") == 0 && f.object(voice), name, "the Warriors are sacrificed at the end step");
    }
    {   // Opponents can't cast spells during your turn.
        fixture f(deck, all);
        f.field(0, name);
        report(cant_cast_spells(f.b, 1) && !cant_cast_spells(f.b, 0), name, "opponents can't cast on your turn");
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) == 0, name, "the Bolt is refused");
        f.next_upkeep_of(1);
        report(!cant_cast_spells(f.b, 1), name, "on their own turn they can");
    }
}

void test_descendant_of_storms(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Descendant of Storms";
    for (const int answer : {0, 1, 2}) {   // 0: don't pay; 1: pay, counters; 2: pay, token
        fixture f(deck, all);
        const int descendant = f.field(0, name);
        f.attack({descendant});
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        for (int i = 0; i < 6 && !mana_payment_for(f.b, 0); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (!pass_pair(f.b)) break;
        }
        const auto pay = mana_payment_for(f.b, 0);
        report(static_cast<bool>(pay), name, "the attack trigger asks for {1}{W}");
        if (!pay) continue;
        CHECK(choose_mana_payment(f.b, 0, pay->request_id, answer != 0));
        const auto ask = optional_choice_for(f.b, 0);
        report(static_cast<bool>(ask) == (answer != 0), name, "endure asks counters or a token only if paid");
        if (ask) CHECK(choose_optional(f.b, 0, ask->request_id, answer == 1));
        resolve_pending(f.b);
        const int spirit = f.first(0, "Spirit (endure)");
        if (answer == 0)
            report(f.counters(descendant, "+1/+1") == 0 && spirit == 0, name, "not paid: nothing");
        else if (answer == 1)
            report(f.counters(descendant, "+1/+1") == 1 && spirit == 0, name, "a +1/+1 counter");
        else
            report(f.counters(descendant, "+1/+1") == 0 && spirit != 0 && f.power(spirit) == 1 &&
                       f.toughness(spirit) == 1 && !f.object(spirit)->attacking,
                   name, "a 1/1 Spirit token, not attacking");
    }
}

void test_raffine(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Raffine, Scheming Seer";
    {   // Whenever you attack, target attacking creature connives X (the number of attackers).
        fixture f(deck, all);
        const int raffine = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        report(current_has_keyword(f.b, *f.object(raffine), keyword::flying), name, "flying");
        set_hand(f.b, 0, {f.get("Forest")});
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        put_on_library_top(f.b, 0, f.get("Mountain"));
        f.attack({raffine, bear});
        report(trigger_choice_player(f.b) == 0, name, "the attack trigger");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "it targets the attacking Bear");
        std::optional<hand_choice_view> discard;
        for (int i = 0; i < 4 && !(discard = hand_choice_for(f.b, 0)); ++i)
            if (!pass_pair(f.b)) break;
        report(discard && discard->count == 2 && discard->cards.size() == 3, name, "drew two, discards two");
        if (!discard) return;
        std::vector<int> picks;
        for (const auto& each : discard->cards)
            if (each.name != "Forest") picks.push_back(each.object_id);   // the Mountain and the Bolt
        CHECK(choose_hand_cards(f.b, 0, discard->request_id, picks));
        resolve_pending(f.b);
        report(f.counters(bear, "+1/+1") == 1 && f.counters(raffine, "+1/+1") == 0 &&
                   f.b.players[0].hand.size() == 1,
               name, "one nonland card discarded: one +1/+1 counter on the target");
    }
    {   // Ward {1}.
        fixture f(deck, all);
        const int raffine = f.field(0, name);
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(raffine)}) > 0);
        std::optional<mana_payment_view> ask;
        for (int i = 0; i < 6 && !(ask = mana_payment_for(f.b, 1)); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (!pass_pair(f.b)) break;
        }
        report(static_cast<bool>(ask), name, "ward: the opponent may pay {1}");
        if (ask) CHECK(choose_mana_payment(f.b, 1, ask->request_id, false));
        resolve_pending(f.b);
        report(f.object(raffine) != nullptr, name, "not paid: the Bolt is countered");
    }
}

void test_orcish_bowmasters(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Orcish Bowmasters";
    {   // Flash; it enters: 1 damage, then amass Orcs 1.
        fixture f(deck, all);
        advance_to(f.b, turn_step::upkeep);
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 0, 1, 0, 0, 1)) > 0, name, "cast with flash on the opponent's turn");
        for (int i = 0; i < 6 && trigger_choice_player(f.b) < 0; ++i)
            if (!pass_pair(f.b)) break;
        report(trigger_choice_player(f.b) == 0, name, "the enters trigger");
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        const int army = f.first(0, "Orc Army");
        report(f.life(1) == 19 && army != 0 && f.power(army) == 1 && f.toughness(army) == 1, name,
               "1 damage and a 0/0 Orc Army with a +1/+1 counter");
        // The opponent's first draw in their draw step doesn't trigger it; another draw does.
        const int life = f.life(1);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(f.life(1) == life, name, "not the first draw of the draw step");
        engine_detail::draw_cards(f.b, 1, 1);
        engine_detail::grant_priority(f.b, 1);
        report(trigger_choice_player(f.b) == 0, name, "an extra draw triggers it");
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        report(f.life(1) == life - 1 && f.count(0, "Orc Army") == 1 && f.power(army) == 2, name,
               "1 damage; the same Army gets the next counter");
        engine_detail::draw_cards(f.b, 0, 1);
        engine_detail::grant_priority(f.b, 1);
        report(trigger_choice_player(f.b) < 0, name, "your own draws don't trigger it");
    }
}
// Answers every permanent and hand choice with the first allowed picks.
void answer_choices(Battle& b) {
    for (int i = 0; i < 20; ++i) {
        bool answered = false;
        for (int who : {0, 1}) {
            if (const auto view = permanent_choice_for(b, who)) {
                CHECK(choose_permanents(b, who, view->request_id, default_permanent_choice(*view)));
                answered = true;
            } else if (const auto hand = hand_choice_for(b, who)) {
                std::vector<int> picks;
                for (const auto& each : hand->cards)
                    if (static_cast<int>(picks.size()) < hand->count) picks.push_back(each.object_id);
                CHECK(choose_hand_cards(b, who, hand->request_id, picks));
                answered = true;
            }
        }
        if (!answered) break;
    }
}

void test_balance(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Balance";
    fixture f(deck, all);
    for (auto& each : f.b.players) each.battlefield.clear();
    for (int i = 0; i < 3; ++i) f.field(0, "Forest");
    f.field(0, "Mountain");
    f.field(1, "Forest");
    f.field(1, "Mountain");
    for (int i = 0; i < 2; ++i) f.field(0, "Grizzly Bear");
    for (int i = 0; i < 3; ++i) f.field(1, "Grizzly Bear");
    set_hand(f.b, 0, {f.get("Forest"), f.get("Lightning Bolt"), f.get("Grizzly Bear")});
    set_hand(f.b, 1, {f.get("Lightning Bolt")});
    report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 1)) > 0, name, "cast for {1}{W}");
    for (int i = 0; i < 6 && !f.b.priority.stack.empty(); ++i) {
        answer_choices(f.b);
        if (!permanent_choice_for(f.b, 0) && !permanent_choice_for(f.b, 1) && !hand_choice_for(f.b, 0) &&
            !hand_choice_for(f.b, 1) && !pass_pair(f.b))
            break;
    }
    answer_choices(f.b);
    const auto lands = [&](int who) {
        return static_cast<int>(std::count_if(f.b.players[who].battlefield.begin(), f.b.players[who].battlefield.end(),
                                              [&](const permanent& each) { return each.source->has_type(card_type::land); }));
    };
    report(lands(0) == 2 && lands(1) == 2, name, "lands: down to the fewest (two each)");
    report(f.b.players[0].hand.size() == 1 && f.b.players[1].hand.size() == 1, name,
           "hands: down to the smallest (one card)");
    report(f.count(0, "Grizzly Bear") == 2 && f.count(1, "Grizzly Bear") == 2, name,
           "creatures: down to the fewest (two)");
}

void test_tear_asunder(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Tear Asunder";
    const auto cast = [&](fixture& f, bool kicked, std::vector<int> modes, int target_id, const mana_pool& pool) {
        const int index = put_in_hand(f.b, 0, f.get(name));
        f.b.players[0].mana = pool;
        cost_choice choice;
        choice.kicked = kicked;
        choice.modes = std::move(modes);
        return apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {at(target_id)}, choice}});
    };
    {
        fixture f(deck, all);
        const int ring = f.field(1, "Sol Ring");
        const int bear = f.field(1, "Grizzly Bear");
        report(!cast(f, false, {1}, bear, pool_of(0, 0, 0, 0, 1, 1)), name, "unkicked: not a creature");
        report(!cast(f, false, {2}, bear, pool_of(0, 0, 0, 0, 1, 1)), name, "unkicked: not the kicked mode");
        f.b.players[0].hand.clear();
        report(cast(f, false, {1}, ring, pool_of(0, 0, 0, 0, 1, 1)), name, "unkicked: an artifact for {1}{G}");
        resolve_pending(f.b);
        report(!f.object(ring) && f.in_zone(f.b.exile, "Sol Ring"), name, "the artifact is exiled");
        f.b.players[0].hand.clear();
        report(!cast(f, true, {1}, bear, pool_of(0, 0, 1, 0, 1, 2)), name, "kicked: not the unkicked mode");
        report(!cast(f, true, {2}, bear, pool_of(0, 0, 0, 0, 1, 1)), name, "kicked: {1}{B} more");
        f.b.players[0].hand.clear();
        report(cast(f, true, {2}, bear, pool_of(0, 0, 1, 0, 1, 2)), name, "kicked: a creature for {2}{B}{G}");
        resolve_pending(f.b);
        report(!f.object(bear) && f.in_zone(f.b.exile, "Grizzly Bear"), name, "the creature is exiled");
        bool listed = false;
        put_in_hand(f.b, 0, f.get(name));
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 1, 2);
        const int forest = f.field(1, "Forest");
        const int other = f.field(1, "Grizzly Bear");
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* play = std::get_if<play_action>(&action.payload))
                if (f.b.players[0].hand.back().id == play->object_id) {
                    report(play->choice.modes == std::vector<int>{play->choice.kicked ? 2 : 1}, name,
                           "listed casts follow the kicker");
                    for (const auto& each : play->targets)
                        if (each.permanent_id == other) listed = listed || play->choice.kicked;
                    for (const auto& each : play->targets) CHECK(each.permanent_id != forest);
                }
        report(listed, name, "the kicked cast can target a creature");
    }
}
void test_thassas_oracle(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Thassa's Oracle";
    {   // Devotion 4 (with another Oracle): look at four, keep one on top, the rest on the bottom.
        fixture f(deck, all);
        f.field(0, name);
        auto& library = f.b.players[0].library;
        library.clear();
        for (int i = 0; i < 3; ++i) put_on_library_top(f.b, 0, f.get("Forest"));
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        for (int i = 0; i < 2; ++i) put_on_library_top(f.b, 0, f.get("Mountain"));
        report(f.start(0, name, pool_of(0, 2, 0, 0, 0, 0)) > 0, name, "cast for {U}{U}");
        std::optional<library_look_view> look;
        for (int i = 0; i < 6 && !(look = library_look_for(f.b, 0)); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (!pass_pair(f.b)) break;
        }
        report(look && look->cards.size() == 4 && look->spec.take_to_top && look->must_take == 1, name,
               "devotion to blue 4: the top four, up to one kept on top");
        if (!look) return;
        library_look_choice two_on_top;
        two_on_top.top = {look->cards[0].object_id, look->cards[2].object_id};
        two_on_top.bottom = {look->cards[1].object_id, look->cards[3].object_id};
        report(!choose_library_look(f.b, 0, look->request_id, two_on_top), name, "not two on top");
        library_look_choice to_hand;
        to_hand.hand = {look->cards[2].object_id};
        to_hand.bottom = {look->cards[0].object_id, look->cards[1].object_id, look->cards[3].object_id};
        report(!choose_library_look(f.b, 0, look->request_id, to_hand), name, "not into the hand");
        library_look_choice keep;
        keep.top = {look->cards[2].object_id};   // the Grizzly Bear
        keep.bottom = {look->cards[0].object_id, look->cards[1].object_id, look->cards[3].object_id};
        report(choose_library_look(f.b, 0, look->request_id, keep), name, "keep one on top");
        resolve_pending(f.b);
        report(library.size() == 7 && library.back().source->card_name == "Grizzly Bear" &&
                   library[library.size() - 2].source->card_name == "Forest" && f.b.step != turn_step::game_over,
               name, "the Bear on top, three on the bottom; 4 is fewer than 7 cards: no win");
    }
    {   // X at least the library's size: you win.
        fixture f(deck, all);
        auto& library = f.b.players[0].library;
        library.clear();
        put_on_library_top(f.b, 0, f.get("Forest"));
        put_on_library_top(f.b, 0, f.get("Forest"));
        report(f.start(0, name, pool_of(0, 2, 0, 0, 0, 0)) > 0, name, "cast with two cards in the library");
        for (int i = 0; i < 8 && f.b.step != turn_step::game_over; ++i) {
            if (const auto look = library_look_for(f.b, 0)) {
                CHECK(choose_library_look(f.b, 0, look->request_id, default_library_look(*look)));
                continue;
            }
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
            else if (!pass_pair(f.b)) break;
        }
        report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "devotion 2, two cards: you win");
    }
}
void test_subtlety(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Subtlety";
    for (const bool top : {true, false}) {
        fixture f(deck, all);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        engine_detail::grant_priority(f.b, 1);
        const int bear_spell = f.start(1, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0));
        report(bear_spell > 0, name, "the opponent casts a creature spell");
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 2, 0, 0, 0, 2)) > 0, name, "cast with flash for {2}{U}{U}");
        target spell;
        spell.stack_id = bear_spell;
        std::optional<optional_choice_view> ask;
        for (int i = 0; i < 6 && !(ask = optional_choice_for(f.b, 1)); ++i) {
            const int chooser = trigger_choice_player(f.b);
            if (chooser >= 0) CHECK(apply_game_action(f.b, {chooser, trigger_action{0, {spell}}}));
            else if (!pass_pair(f.b)) break;
        }
        report(static_cast<bool>(ask) && !optional_choice_for(f.b, 0), name, "the spell's owner chooses");
        if (!ask) continue;
        CHECK(choose_optional(f.b, 1, ask->request_id, top));
        resolve_pending(f.b);
        const auto& library = f.b.players[1].library;
        const int subtlety = f.first(0, name);
        report(subtlety != 0 && current_has_keyword(f.b, *f.object(subtlety), keyword::flying), name,
               "a flier on the battlefield");
        report(f.first(1, "Grizzly Bear") == 0 && f.b.priority.stack.empty() &&
                   (top ? library.back() : library.front()).source->card_name == "Grizzly Bear",
               name, top ? "the Bear goes on top of its owner's library" : "the Bear goes on the bottom");
    }
}
void test_flash(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Flash";
    for (const int answer : {0, 1, 2}) {   // 0: put nothing; 1: put the Bear and pay {G}; 2: don't pay
        fixture f(deck, all);
        set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt")});
        report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "cast for {1}{U}");
        std::optional<hand_choice_view> put;
        for (int i = 0; i < 4 && !(put = hand_choice_for(f.b, 0)); ++i)
            if (!pass_pair(f.b)) break;
        report(put && put->put_onto_battlefield && put->min == 0 && put->count == 1, name,
               "you may put a creature card onto the battlefield");
        if (!put) continue;
        std::vector<int> picks;
        for (const auto& each : put->cards)
            if (each.name == "Grizzly Bear" && answer != 0) picks.push_back(each.object_id);
            else if (each.name == "Lightning Bolt") report(!each.eligible, name, "not a noncreature card");
        CHECK(choose_hand_cards(f.b, 0, put->request_id, picks));
        const auto pay = mana_payment_for(f.b, 0);
        report(static_cast<bool>(pay) == (answer != 0), name, "asked to pay only if a creature was put");
        if (pay) {
            report(pay->cost.g_cost == 1 && pay->cost.generic_cost == 0 && pay->cost.mana_value() == 1, name,
                   "its mana cost reduced by {2}: {G}");
            f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
            CHECK(choose_mana_payment(f.b, 0, pay->request_id, answer == 1));
        }
        resolve_pending(f.b);
        const bool bear = f.first(0, "Grizzly Bear") != 0;
        if (answer == 0) report(!bear && f.in_zone(f.b.players[0].hand, "Grizzly Bear"), name, "nothing put");
        else if (answer == 1)
            report(bear && f.b.players[0].mana.total() == 0, name, "paid {G}: the Bear stays");
        else
            report(!bear && f.in_zone(f.b.players[0].graveyard, "Grizzly Bear"), name, "not paid: sacrificed");
    }
}
void test_atraxa(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Atraxa, Grand Unifier";
    fixture f(deck, all);
    const char* bottom_up[] = {"Forest", "Forest", "Mountain", "Balance", "Underworld Breach", "Sol Ring", "Forest",
                               "Lightning Bolt", "Grizzly Bear", "Grizzly Bear"};
    for (const char* each : bottom_up) put_on_library_top(f.b, 0, f.get(each));
    const auto library_before = f.b.players[0].library.size();
    f.b.players[0].hand.clear();
    report(f.start(0, name, pool_of(1, 1, 1, 0, 1, 3)) > 0, name, "cast for {3}{G}{W}{U}{B}");
    std::optional<library_look_view> look;
    for (int i = 0; i < 6 && !(look = library_look_for(f.b, 0)); ++i) {
        const int chooser = trigger_choice_player(f.b);
        if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
        else if (!pass_pair(f.b)) break;
    }
    report(look && look->cards.size() == 10 && look->must_take == 6, name,
           "the top ten; up to six cards, one of each type among them");
    if (!look) return;
    const auto id_of = [&](const std::string& card_name, int skip = 0) {
        for (const auto& each : look->cards)
            if (each.name == card_name && skip-- == 0) return each.object_id;
        return 0;
    };
    const auto choose = [&](const std::vector<int>& hand) {
        library_look_choice choice;
        choice.hand = hand;
        for (const auto& each : look->cards)
            if (std::find(hand.begin(), hand.end(), each.object_id) == hand.end()) choice.bottom.push_back(each.object_id);
        return choice;
    };
    report(!choose_library_look(f.b, 0, look->request_id, choose({id_of("Grizzly Bear"), id_of("Grizzly Bear", 1)})),
           name, "not two creature cards");
    report(!choose_library_look(f.b, 0, look->request_id, choose({id_of("Forest"), id_of("Forest", 1)})), name,
           "not two land cards");
    const auto picked = default_library_look(*look);
    report(picked.hand.size() == 6, name, "the default takes one of each type");
    report(choose_library_look(f.b, 0, look->request_id,
                               choose({id_of("Grizzly Bear"), id_of("Lightning Bolt"), id_of("Forest"), id_of("Sol Ring"),
                                       id_of("Underworld Breach"), id_of("Balance")})),
           name, "a creature, an instant, a land, an artifact, an enchantment and a sorcery");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 6 && f.b.players[0].library.size() == library_before - 6 &&
               f.first(0, name) != 0,
           name, "six cards to hand, the other four on the bottom");
    const int atraxa = f.first(0, name);
    if (atraxa)
        report(current_has_keyword(f.b, *f.object(atraxa), keyword::flying) &&
                   current_has_keyword(f.b, *f.object(atraxa), keyword::vigilance) &&
                   current_has_keyword(f.b, *f.object(atraxa), keyword::deathtouch) &&
                   current_has_keyword(f.b, *f.object(atraxa), keyword::lifelink),
               name, "flying, vigilance, deathtouch and lifelink");
}
}

void run_cube_stage7t_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_six(deck, all);
    test_underworld_breach(deck, all);
    test_voice_of_victory(deck, all);
    test_descendant_of_storms(deck, all);
    test_raffine(deck, all);
    test_orcish_bowmasters(deck, all);
    test_balance(deck, all);
    test_tear_asunder(deck, all);
    test_thassas_oracle(deck, all);
    test_subtlety(deck, all);
    test_flash(deck, all);
    test_atraxa(deck, all);
}
