// Behaviour tests for the Stage 7 part 6 (lane W) cube cards: replacement effects, cards exiled with
// a permanent, and the library and graveyard.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7z_cards_with_tests = {
    "Hullbreacher", "Quantum Riddler", "Leader, Super-Genius", "Wolverine, Fierce Fighter",
    "Keen-Eyed Curator", "Currency Converter", "Ghost Vacuum", "Dauthi Voidwalker",
    "Once Upon a Time", "Occult Epiphany", "Urza, Lord High Artificer", "Moonshadow"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    permanent* find(int id) { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
    void hurt(int id, int amount) {
        engine_detail::deal_damage(b, {damage_hit{damage_recipient{object(id)->controller, id}, amount, 0, "test"}});
        engine_detail::grant_priority(b, b.active_player);
    }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Casts `name` for player 0 with this cost choice and lets it resolve.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}}))
            return false;
        return true;
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
    std::optional<hand_choice_view> until_hand_choice(int player) {
        for (int i = 0; i < 6; ++i) {
            if (auto view = hand_choice_for(b, player)) return view;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
};

void test_hullbreacher(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hullbreacher";
    fixture f(deck, all);
    f.next_upkeep_of(1);
    engine_detail::grant_priority(f.b, 0);
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 2)) > 0, name, "flash: cast on the opponent's turn");
    resolve_pending(f.b);
    const int breacher = f.first(0, name);
    report(breacher != 0, name, "it resolves");
    // The opponent's first draw in their draw step is theirs.
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.hand(1) == 1 && f.count(0, "Treasure") == 0, name, "the first draw of their draw step is drawn");
    engine_detail::draw_cards(f.b, 1, 2);
    report(f.hand(1) == 1 && f.count(0, "Treasure") == 2, name, "another draw is a Treasure for you instead");
    engine_detail::draw_cards(f.b, 0, 1);
    report(f.count(0, "Treasure") == 2, name, "your own draws are draws");
}

void test_quantum_riddler(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Quantum Riddler";
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {});
        report(f.cast(name, pool_of(0, 2, 0, 0, 0, 3)), name, "cast for {3}{U}{U}");
        const int riddler = f.first(0, name);
        report(riddler && current_has_keyword(f.b, *f.object(riddler), keyword::flying), name, "flying");
        report(f.hand(0) == 2, name, "with one or fewer cards in hand, its draw is two cards");
        engine_detail::draw_cards(f.b, 0, 1);
        report(f.hand(0) == 3, name, "two cards in hand: one card");
        set_hand(f.b, 0, {f.get("Forest")});
        advance_to(f.b, turn_step::cleanup);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(f.hand(0) == 2, name, "the draw step's draw is two cards too");
    }
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {f.get("Forest"), f.get("Forest")});
        cost_choice warp;
        warp.option = 1;
        report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 1), warp), name, "warp {1}{U}");
        resolve_pending(f.b);
        report(f.first(0, name) != 0 && f.hand(0) == 3, name, "two cards in hand: its draw is one card");
    }
}

void test_leader(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Leader, Super-Genius";
    fixture f(deck, all);
    advance_to(f.b, turn_step::upkeep);
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    const int leader = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    set_hand(f.b, 0, {});
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    for (int i = 0; i < 4 && f.b.step != turn_step::begin_combat; ++i) pass_pair(f.b);
    report(f.until_trigger(0), name, "at the beginning of combat on your turn");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "target creature you control");
    const auto discard = f.until_hand_choice(0);
    report(discard && discard->count == 1 && discard->cards.size() == 2, name,
           "it connives, and you draw a card first: two cards, one discarded");
    if (!discard) return;
    int bolt = 0;
    for (const auto& each : discard->cards)
        if (each.name == "Lightning Bolt") bolt = each.object_id;
    CHECK(choose_hand_cards(f.b, 0, discard->request_id, {bolt}));
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1 && f.counters(leader, "+1/+1") == 0 && f.hand(0) == 1, name,
           "a nonland card discarded: a +1/+1 counter on that creature");
}

void test_wolverine(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Wolverine, Fierce Fighter";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0, name, "cast for {2}{R}{G}");
    report(f.until_trigger(0), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "up to one other target creature");
    resolve_pending(f.b);
    const int wolverine = f.first(0, name);
    report(wolverine && !f.object(bear) && f.object(wolverine)->damage_marked == 2, name, "he fights the Bear");
    report(current_has_keyword(f.b, *f.object(wolverine), keyword::haste), name, "haste");
    f.hurt(wolverine, 1);
    report(f.object(wolverine) && f.object(wolverine)->damage_marked == 1, name,
           "new damage is dealt, and the damage already dealt to him is healed");
    f.hurt(wolverine, 3);
    resolve_pending(f.b);
    report(f.object(wolverine) && f.object(wolverine)->damage_marked == 3, name, "3 and then 1 don't add up");
    // With no other creature, the trigger may target nothing.
    fixture g(deck, all);
    report(g.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0, name, "cast again");
    if (g.until_trigger(0)) CHECK(apply_game_action(g.b, {0, trigger_action{0, {target{}}}}));
    resolve_pending(g.b);
    report(g.first(0, name) != 0 && g.object(g.first(0, name))->damage_marked == 0, name, "no fight");
}

target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

int exiled(const Battle& b, const std::string& name) {
    for (const auto& each : b.exile)
        if (each.source->card_name == name) return each.id;
    return 0;
}

// Answers the triggers, "you may" questions (with `yes`) and passes until the stack is empty.
void settle(Battle& b, bool yes) {
    for (int step = 0; step < 12; ++step) {
        if (const int chooser = trigger_choice_player(b); chooser >= 0) CHECK(choose_trigger(b, chooser, 0));
        else if (const auto ask = optional_choice_for(b, optional_choice_player(b))) {
            CHECK(choose_optional(b, optional_choice_player(b), ask->request_id, yes));
        } else if (b.priority.stack.empty() || !pass_pair(b)) {
            break;
        }
    }
}

void test_keen_eyed_curator(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Keen-Eyed Curator";
    fixture f(deck, all);
    const int curator = f.field(0, name);
    report(f.power(curator) == 3 && f.toughness(curator) == 3, name, "a 3/3");
    const char* cards[] = {"Lightning Bolt", "Grizzly Bear", "Forest", "Sol Ring"};
    for (int i = 0; i < 4; ++i) {
        const int card = add_to_graveyard(f.b, i % 2, f.get(cards[i]));
        report(f.activate(0, curator, 1, {in_graveyard(card)}, pool_of(0, 0, 0, 0, 0, 1)), name,
               "{1}: exile target card from a graveyard");
        resolve_pending(f.b);
        if (i < 3)
            report(f.power(curator) == 3 && !current_has_keyword(f.b, *f.object(curator), keyword::trample), name,
                   "fewer than four card types exiled with it: no bonus");
    }
    report(f.power(curator) == 7 && f.toughness(curator) == 7 &&
               current_has_keyword(f.b, *f.object(curator), keyword::trample),
           name, "instant, creature, land and artifact: +4/+4 and trample");
    // Cards exiled by another Curator aren't "exiled with this creature".
    fixture g(deck, all);
    const int mine = g.field(0, name);
    const int other = g.field(0, name);
    for (int i = 0; i < 4; ++i) {
        const int card = add_to_graveyard(g.b, 1, g.get(cards[i]));
        CHECK(g.activate(0, i < 3 ? mine : other, 1, {in_graveyard(card)}, pool_of(0, 0, 0, 0, 0, 1)));
        resolve_pending(g.b);
    }
    report(g.power(mine) == 3 && g.power(other) == 3, name, "each counts only its own exiled cards");
}

void test_currency_converter(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Currency Converter";
    fixture f(deck, all);
    const int converter = f.field(0, name);
    set_hand(f.b, 0, {f.get("Forest")});
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    // {2}, {T}: draw a card, then discard a card.
    report(f.activate(0, converter, 2, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "{2}, {T}: loot");
    const auto discard = f.until_hand_choice(0);
    report(discard && discard->cards.size() == 2, name, "drew the Bolt; discard a card");
    if (!discard) return;
    int bolt = 0;
    for (const auto& each : discard->cards)
        if (each.name == "Lightning Bolt") bolt = each.object_id;
    CHECK(choose_hand_cards(f.b, 0, discard->request_id, {bolt}));
    settle(f.b, true);
    report(exiled(f.b, "Lightning Bolt") != 0 && f.b.players[0].graveyard.empty(), name,
           "whenever you discard a card, you may exile it from your graveyard");
    // {T}: put it into its owner's graveyard; a nonland card makes a 2/2 black Rogue.
    f.find(converter)->tapped = false;
    report(f.activate(0, converter, 3, {}), name, "{T}: put a card exiled with it into a graveyard");
    resolve_pending(f.b);
    const int rogue = f.first(0, "Rogue");
    report(f.b.players[0].graveyard.size() == 1 && rogue != 0 && f.power(rogue) == 2 && f.toughness(rogue) == 2 &&
               (printed_colors(*f.object(rogue)->source) & color_bit(card_color::black)) != 0 &&
               f.count(0, "Treasure") == 0,
           name, "a nonland card: a 2/2 black Rogue");
    // A land card makes a Treasure.
    engine_detail::discard_cards(f.b, {f.b.players[0].hand.front().id});
    engine_detail::grant_priority(f.b, 0);
    settle(f.b, true);
    f.find(converter)->tapped = false;
    CHECK(f.activate(0, converter, 3, {}));
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 1 && f.count(0, "Rogue") == 1, name, "a land card: a Treasure");
    // With nothing exiled with it, nothing happens.
    f.find(converter)->tapped = false;
    CHECK(f.activate(0, converter, 3, {}));
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 1 && f.count(0, "Rogue") == 1, name, "nothing exiled with it: nothing");
    // The opponent's discards don't trigger it.
    set_hand(f.b, 1, {f.get("Forest")});
    engine_detail::discard_cards(f.b, {f.b.players[1].hand.front().id});
    engine_detail::grant_priority(f.b, 0);
    report(trigger_choice_player(f.b) < 0 && optional_choice_player(f.b) < 0, name, "only your discards");
}

void test_ghost_vacuum(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ghost Vacuum";
    fixture f(deck, all);
    const int vacuum = f.field(0, name);
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    report(f.activate(0, vacuum, 1, {in_graveyard(bear)}), name, "{T}: exile target card from a graveyard");
    resolve_pending(f.b);
    f.find(vacuum)->tapped = false;
    CHECK(f.activate(0, vacuum, 1, {in_graveyard(bolt)}));
    resolve_pending(f.b);
    f.find(vacuum)->tapped = false;
    // Activate only as a sorcery.
    advance_to(f.b, turn_step::upkeep);
    f.next_upkeep_of(0);
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 6);
    engine_detail::grant_priority(f.b, 0);
    report(!apply_game_action(f.b, {0, activate_action{vacuum, 2, {}, {}}}), name, "not during the upkeep");
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.activate(0, vacuum, 2, {}, pool_of(0, 0, 0, 0, 0, 6)), name, "{6}, {T}, sacrifice it, in a main phase");
    resolve_pending(f.b);
    const int spirit = f.first(0, "Grizzly Bear");
    report(spirit != 0 && !f.object(vacuum), name, "the creature card enters under your control");
    if (!spirit) return;
    report(f.power(spirit) == 1 && f.toughness(spirit) == 1 && f.counters(spirit, "flying") == 1 &&
               current_has_keyword(f.b, *f.object(spirit), keyword::flying) &&
               current_has_subtype(f.b, *f.object(spirit), "Spirit"),
           name, "a 1/1 Spirit with a flying counter");
    report(exiled(f.b, "Lightning Bolt") != 0, name, "noncreature cards stay in exile");
}

void test_dauthi_voidwalker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Dauthi Voidwalker";
    fixture f(deck, all);
    const int dauthi = f.field(0, name);
    report(current_has_keyword(f.b, *f.object(dauthi), keyword::shadow), name, "shadow");
    // The opponent's Bolt goes to exile with a void counter instead of their graveyard.
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
    resolve_pending(f.b);
    const int bolt = exiled(f.b, "Lightning Bolt");
    report(bolt != 0 && f.b.players[1].graveyard.empty() && f.b.exile_counters[bolt]["void"] == 1, name,
           "an opponent's card is exiled with a void counter instead");
    set_hand(f.b, 0, {f.get("Forest")});
    engine_detail::discard_cards(f.b, {f.b.players[0].hand.front().id});
    report(f.b.players[0].graveyard.size() == 1, name, "your own cards go to your graveyard");
    // {T}, Sacrifice: you may play it this turn without paying its mana cost.
    report(f.activate(0, dauthi, 1, {}), name, "{T}, sacrifice it");
    resolve_pending(f.b);
    const auto options = temporary_cast_options(f.b, 0, bolt);
    report(options.size() == 1, name, "you may play the Bolt");
    if (options.empty()) return;
    f.b.players[0].mana = {};
    engine_detail::grant_priority(f.b, 0);
    report(apply_game_action(f.b, {0, permitted_cast_action{bolt, options.front().id, {player(1)}, std::nullopt, {}}}),
           name, "without paying its mana cost");
    resolve_pending(f.b);
    report(f.b.players[1].life == 17 && f.b.players[1].graveyard.size() == 1, name,
           "it deals 3; with the Voidwalker gone, it goes to its owner's graveyard");
}

void test_once_upon_a_time(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Once Upon a Time";
    cost_choice free;
    free.option = 1;
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    // The top five: Mountain, Bolt, Sol Ring, Bear, Bolt; then the Forest.
    for (const char* each : {"Forest", "Lightning Bolt", "Grizzly Bear", "Sol Ring", "Lightning Bolt", "Mountain"})
        put_on_library_top(f.b, 0, f.get(each));
    report(f.cast_with(name, {}, free), name, "the first spell you've cast this game: free");
    resolve_pending(f.b);
    const auto view = library_look_for(f.b, 0);
    report(view && view->cards.size() == 5, name, "look at the top five cards");
    if (!view) return;
    int bear = 0;
    for (const auto& each : view->cards) {
        if (each.name == "Grizzly Bear") bear = each.object_id;
        if (each.name == "Lightning Bolt" || each.name == "Sol Ring") CHECK(!each.can_take);
    }
    library_look_choice choice;
    choice.hand = {bear};
    for (const auto& each : view->cards)
        if (each.object_id != bear) choice.bottom.push_back(each.object_id);
    report(choose_library_look(f.b, 0, view->request_id, choice), name, "a creature or land card into your hand");
    resolve_pending(f.b);
    const auto& library = f.b.players[0].library;
    report(f.b.players[0].hand.size() == 1 && f.b.players[0].hand.front().source->card_name == "Grizzly Bear" &&
               library.size() >= 5 && library.back().source->card_name == "Forest",
           name, "the rest on the bottom");
    // The second spell this game costs {1}{G}.
    report(!f.cast_with(name, {}, free), name, "not free as your second spell");
    f.b.players[0].hand.pop_back();
    report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 1), {}), name, "{1}{G}");
}

void test_urza(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Urza, Lord High Artificer";
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring");
    report(f.cast(name, pool_of(0, 2, 0, 0, 0, 2)), name, "cast for {2}{U}{U}");
    for (int i = 0; i < 4 && f.first(0, "Artifact Construct") == 0; ++i) {
        if (trigger_choice_player(f.b) == 0) CHECK(choose_trigger(f.b, 0, 0));
        else if (!pass_pair(f.b)) break;
    }
    resolve_pending(f.b);
    const int urza = f.first(0, name);
    const int construct = f.first(0, "Artifact Construct");
    report(construct != 0 && f.power(construct) == 2 && f.toughness(construct) == 2, name,
           "a 0/0 Construct with +1/+1 for each artifact you control (it and Sol Ring)");
    // Tap an untapped artifact you control: Add {U}. Even the new Construct (no {T} in the cost).
    f.b.players[0].mana = {};
    engine_detail::grant_priority(f.b, 0);
    cost_choice tap;
    tap.tap_ids = {construct};
    report(activate_mana_ability(f.b, 0, urza, 1, 0, std::nullopt, tap) && f.b.players[0].mana.blue == 1 &&
               f.find(construct)->tapped && !f.find(urza)->tapped,
           name, "tap the Construct: add {U}");
    tap.tap_ids = {ring};
    report(activate_mana_ability(f.b, 0, urza, 1, 0, std::nullopt, tap) && f.b.players[0].mana.blue == 2, name,
           "tap Sol Ring: add {U}");
    report(!activate_mana_ability(f.b, 0, urza, 1, 0, std::nullopt, tap), name, "only untapped artifacts");
    // {5}: shuffle, exile the top card; you may play it this turn without paying its mana cost.
    const int shuffles = f.b.players[0].times_shuffled;
    for (auto& card_in_library : f.b.players[0].library) card_in_library = engine_detail::make_card_instance(f.b, 0, f.get("Grizzly Bear"));
    report(f.activate(0, urza, 2, {}, pool_of(0, 0, 0, 0, 0, 5)), name, "{5}");
    resolve_pending(f.b);
    const int bear = exiled(f.b, "Grizzly Bear");
    report(f.b.players[0].times_shuffled == shuffles + 1 && bear != 0, name, "shuffle, then exile the top card");
    const auto options = temporary_cast_options(f.b, 0, bear);
    report(options.size() == 1, name, "you may play it this turn");
    if (options.empty()) return;
    f.b.players[0].mana = {};
    engine_detail::grant_priority(f.b, 0);
    report(apply_game_action(f.b, {0, permitted_cast_action{bear, options.front().id, {}, std::nullopt, {}}}), name,
           "without paying its mana cost");
    resolve_pending(f.b);
    report(f.first(0, "Grizzly Bear") != 0, name, "it resolves");
}

void test_moonshadow(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Moonshadow";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 1, 0, 0, 0)), name, "cast for {B}");
    resolve_pending(f.b);
    const int shadow = f.first(0, name);
    report(shadow != 0 && f.find(shadow)->counter_count("-1/-1") == 6 && f.power(shadow) == 1 &&
               f.toughness(shadow) == 1,
           name, "a 7/7 that enters with six -1/-1 counters");
    report(shadow != 0 && current_has_keyword(f.b, *f.object(shadow), keyword::menace), name, "menace");
    if (shadow == 0) return;
    const auto triggers = [&] {
        return std::count_if(f.b.priority.pending.begin(), f.b.priority.pending.end(),
                             [&](const stack_entry& each) { return each.source_object_id == shadow; });
    };
    // Two permanent cards discarded together: one counter removed.
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Forest")});
    engine_detail::move_cards_simultaneously(f.b, {{hand[0], {zone::graveyard}, true}, {hand[1], {zone::graveyard}, true}});
    report(triggers() == 1, name, "one or more permanent cards put into your graveyard: one trigger");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.find(shadow)->counter_count("-1/-1") == 5, name, "remove a -1/-1 counter");
    // From the battlefield too; not an instant card, nor the opponent's graveyard.
    const int bear = f.field(0, "Grizzly Bear");
    engine_detail::move_cards_simultaneously(f.b, {{bear, {zone::graveyard}}});
    report(triggers() == 1, name, "from anywhere: the battlefield");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const int bolt = set_hand(f.b, 0, {f.get("Lightning Bolt")}).front();
    const int theirs = f.field(1, "Grizzly Bear");
    engine_detail::move_cards_simultaneously(f.b, {{bolt, {zone::graveyard}}, {theirs, {zone::graveyard}}});
    report(triggers() == 0 && f.find(shadow)->counter_count("-1/-1") == 4, name,
           "not an instant card or another player's graveyard");
    // Without a -1/-1 counter on it, nothing happens.
    f.find(shadow)->counters.erase("-1/-1");
    const int forest = set_hand(f.b, 0, {f.get("Forest")}).front();
    engine_detail::move_cards_simultaneously(f.b, {{forest, {zone::graveyard}}});
    report(triggers() == 0 && f.power(shadow) == 7, name, "only while it has a -1/-1 counter");
}

void test_occult_epiphany(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Occult Epiphany";
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    for (const char* each : {"Grizzly Bear", "Forest", "Lightning Bolt"}) put_on_library_top(f.b, 0, f.get(each));
    cost_choice x;
    x.x = 3;
    report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 3), x), name, "cast for X = 3");
    resolve_pending(f.b);
    report(f.b.players[0].hand.empty() && f.b.players[0].graveyard.size() == 4, name,
           "draw three, then discard three");
    report(f.count(0, "Spirit") == 3, name, "a creature, a land and an instant: three Spirits");
    const int spirit = f.first(0, "Spirit");
    report(spirit && current_has_keyword(f.b, *f.object(spirit), keyword::flying) && f.power(spirit) == 1, name,
           "1/1 white Spirits with flying");
}
}

void run_cube_stage7z_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_hullbreacher(deck, all);
    test_quantum_riddler(deck, all);
    test_leader(deck, all);
    test_wolverine(deck, all);
    test_keen_eyed_curator(deck, all);
    test_currency_converter(deck, all);
    test_ghost_vacuum(deck, all);
    test_dauthi_voidwalker(deck, all);
    test_once_upon_a_time(deck, all);
    test_occult_epiphany(deck, all);
    test_urza(deck, all);
    test_moonshadow(deck, all);
}
