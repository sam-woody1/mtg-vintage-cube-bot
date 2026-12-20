// Engine tests for Stage 7 part 4 (lane L): modal triggered abilities, "attach it to the token",
// amounts read from the event (a spell's mana value, life gained), casting a card as an ability
// resolves, the retrace and "gain control of those permanents" emblems, a library's top card and
// a whole library, two piles, doubled tokens, a copy of a permanent spell, and Classes.
// Fixture cards 420-428.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "optional_choice.h"
#include "permanent_choice.h"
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
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

const mana_pool white = pool_of(1, 0, 0, 0, 0, 0);

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int who) const { return b.players[who].life; }
    // A planeswalker put straight onto the battlefield with this much loyalty.
    int walker(const std::string& name, int loyalty) {
        const int id = field(0, name);
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        return id;
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    bool activate(int source, int index, std::vector<target> targets = {}, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, 0);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{source, index, std::move(targets), {}}});
    }
    // Player 0 puts the first pending trigger on the stack.
    bool place(std::vector<target> targets, std::vector<int> modes = {}) {
        return apply_game_action(b, {0, trigger_action{0, std::move(targets), {}, std::move(modes)}});
    }
    bool answer(int who, bool yes) {
        const auto view = optional_choice_for(b, who);
        return view && apply_game_action(b, {who, optional_action{view->request_id, yes}});
    }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int tokens(int who) const {
        const auto& field = b.players[who].battlefield;
        return static_cast<int>(std::count_if(field.begin(), field.end(),
                                              [](const permanent& each) { return each.source->token; }));
    }
    template <class T> int listed() const {
        int found = 0;
        for (const auto& action : legal_game_actions(b))
            if (std::holds_alternative<T>(action.payload)) ++found;
        return found;
    }
    // Every listed action is legal and survives being written as text.
    bool listing_sound() const {
        const auto actions = legal_game_actions(b);
        for (const auto& action : actions) {
            if (!is_legal_game_action(b, action)) return false;
            const auto line = format_game_action(action);
            const auto parsed = parse_game_action(line);
            if (!parsed || format_game_action(*parsed) != line) return false;
        }
        return !actions.empty();
    }
};

void test_modal_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: a modal triggered ability\n";
    {
        fixture f(deck, all);
        f.field(0, "Drill Marshal");
        CHECK(f.cast("Healing Salve", white));   // the first spell: no trigger
        CHECK(f.life(0) == 23 && f.b.priority.pending.empty());
        CHECK(f.start(0, "Healing Salve", white) > 0);
        CHECK(trigger_choice_player(f.b) == 0 && f.b.priority.stack.size() == 1);   // it waits for its mode
        CHECK(!f.place({}) && !f.place({}, {3}) && !f.place({}, {0}) && !f.place({}, {1, 2}));
        CHECK(f.listed<trigger_action>() == 2 && f.listing_sound());
        const auto parsed = parse_game_action(format_game_action({0, trigger_action{0, {}, {}, {2}}}));
        CHECK(parsed && std::get<trigger_action>(parsed->payload).modes == std::vector<int>{2});
        CHECK(f.place({}, {2}));
        resolve_pending(f.b);
        CHECK(f.life(0) == 29 && f.count(0, "Squire") == 0);   // "you gain 3 life", and the Salve
        CHECK(f.cast("Healing Salve", white));   // the third spell: no trigger
        CHECK(f.life(0) == 32 && f.b.priority.pending.empty());
    }
    {
        fixture f(deck, all);
        f.field(0, "Drill Marshal");
        CHECK(f.cast("Healing Salve", white));
        CHECK(f.start(0, "Healing Salve", white) > 0 && f.place({}, {1}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Squire") == 1 && f.life(0) == 26);   // the token, and no life from the ability
    }
    {   // The modes belong to the trigger: the creature spell itself is cast with none.
        fixture f(deck, all);
        const int id = f.b.players[0].hand[put_in_hand(f.b, 0, f.get("Drill Marshal"))].id;
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        cost_choice modal;
        modal.modes = {1};
        CHECK(!apply_game_action(f.b, {0, play_action{id, {}, modal}}));
        CHECK(f.listed<play_action>() >= 1 && f.listing_sound());
        CHECK(apply_game_action(f.b, {0, play_action{id, {}, {}}}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Drill Marshal") == 1);
    }
    {   // An opponent's spells don't count.
        fixture f(deck, all);
        f.field(1, "Drill Marshal");
        CHECK(f.cast("Healing Salve", white) && f.cast("Healing Salve", white));
        CHECK(f.b.priority.pending.empty() && f.life(1) == 20 && f.count(1, "Squire") == 0);
    }
}

void test_attach_to_token(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: attach to the created token\n";
    for (const bool attach : {true, false}) {
        fixture f(deck, all);
        const int glaive = f.field(0, "Hooked Glaive");
        CHECK(f.cast("Healing Salve", white));
        CHECK(f.count(0, "Squire") == 0);
        CHECK(f.cast("Healing Salve", white));   // stops at "you may attach"
        const auto view = optional_choice_for(f.b, 0);
        CHECK(view && view->cast_object_id == 0 && f.count(0, "Squire") == 1);
        CHECK(f.listed<optional_action>() == 2 && f.listing_sound());
        CHECK(f.answer(0, attach));
        resolve_pending(f.b);
        const int squire = f.first(0, "Squire");
        CHECK(squire != 0 && find_permanent(f.b, glaive)->attached_to == (attach ? squire : 0));
        CHECK(current_power(f.b, *find_permanent(f.b, squire)) == (attach ? 3 : 1));
    }
    {   // Doubled: it goes onto one of the two tokens.
        fixture f(deck, all);
        const int glaive = f.field(0, "Hooked Glaive");
        f.field(0, "Token Foundry");
        CHECK(f.cast("Healing Salve", white) && f.cast("Healing Salve", white));
        CHECK(f.count(0, "Squire") == 2 && f.answer(0, true));
        const int holder = find_permanent(f.b, glaive)->attached_to;
        CHECK(holder != 0 && find_permanent(f.b, holder)->source->card_name == "Squire");
    }
}

void test_event_amounts(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: that spell's mana value, that much life\n";
    {
        fixture f(deck, all);
        f.field(0, "Tally Giant");
        CHECK(f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) > 0);
        CHECK(trigger_choice_player(f.b) == 0 && f.place({player(1)}));
        resolve_pending(f.b);
        CHECK(f.life(1) == 17);   // mana value 3
        CHECK(f.start(0, "Healing Salve", white) > 0 && f.place({player(1)}));
        resolve_pending(f.b);
        CHECK(f.life(1) == 16);   // mana value 1
        CHECK(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)));   // a creature spell
        CHECK(f.life(1) == 16 && f.b.priority.pending.empty() && f.count(0, "Grizzly Bear") == 1);
    }
    {
        fixture f(deck, all);
        f.field(0, "Tithe Collector");
        CHECK(f.cast("Healing Salve", white));
        CHECK(f.life(0) == 23 && trigger_choice_player(f.b) == 0 && f.place({player(1)}));
        resolve_pending(f.b);
        CHECK(f.life(1) == 17);   // "that much"
        engine_detail::player_gains_life(f.b, 1, 2);   // an opponent's gain
        CHECK(f.life(1) == 19 && f.b.priority.pending.empty());
        engine_detail::player_gains_life(f.b, 0, 0);   // no life gained
        CHECK(f.life(0) == 23 && f.b.priority.pending.empty());
        engine_detail::player_gains_life(f.b, 0, 4);
        CHECK(f.life(0) == 27 && f.b.priority.pending.size() == 1);
    }
}

void test_cast_exiled(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: you may cast that card\n";
    {   // Cast as the ability resolves, paying with mana abilities; no damage.
        fixture f(deck, all);
        f.b.players[0].battlefield.clear();
        const int walker = f.walker("Wild Archivist", 4);
        const int forest = f.field(0, "Forest");
        const int other = f.field(0, "Forest");
        put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        CHECK(f.activate(walker, 1) && f.loyalty(walker) == 5);
        CHECK(pass_pair(f.b));
        const int bear = f.in_zone(f.b.exile, "Grizzly Bear");
        const auto view = optional_choice_for(f.b, 0);
        CHECK(bear != 0 && view && view->cast_object_id == bear);
        CHECK(!choose_optional(f.b, 0, view->request_id, true));   // "yes" is casting it
        CHECK(f.listed<optional_action>() == 1 && f.listed<permitted_cast_action>() == 0 && f.listing_sound());
        CHECK(!apply_game_action(f.b, {0, permitted_cast_action{bear, 0, {}, std::nullopt, {}}}));   // no mana yet
        CHECK(optional_choice_player(f.b) == 0);
        CHECK(apply_game_action(f.b, {0, tap_action{forest}}) && apply_game_action(f.b, {0, tap_action{other}}));
        CHECK(f.listed<permitted_cast_action>() == 1 && f.listing_sound());
        CHECK(!apply_game_action(f.b, {0, permitted_cast_action{forest, 0, {}, std::nullopt, {}}}));   // not that card
        CHECK(apply_game_action(f.b, {0, permitted_cast_action{bear, 0, {}, std::nullopt, {}}}));
        CHECK(optional_choice_player(f.b) == -1 && f.life(1) == 20);
        CHECK(f.b.priority.stack.size() == 1 && f.b.priority.stack.back().kind == stack_entry_kind::spell);
        CHECK(priority_player(f.b) == 0 && f.b.cast_permissions.empty());
        resolve_pending(f.b);
        CHECK(f.count(0, "Grizzly Bear") == 1 && f.life(1) == 20);
    }
    {   // Declined: 2 damage to each opponent, and the card stays exiled with no permission left.
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        put_on_library_top(f.b, 0, f.get("Healing Salve"));
        CHECK(f.activate(walker, 1, {}, white) && pass_pair(f.b));
        CHECK(f.listed<permitted_cast_action>() == 1);
        CHECK(f.answer(0, false));
        const int salve = f.in_zone(f.b.exile, "Healing Salve");
        CHECK(f.life(1) == 18 && f.life(0) == 20 && salve != 0 && f.b.cast_permissions.empty());
        CHECK(priority_player(f.b) == 0 && !cast_with_permission(f.b, 0, salve));
        CHECK(!cast_during_resolution(f.b, 0, salve));   // nothing is asking any more
    }
    {   // A land can't be cast: nothing is asked.
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        put_on_library_top(f.b, 0, f.get("Forest"));
        CHECK(f.activate(walker, 1) && pass_pair(f.b));
        CHECK(optional_choice_player(f.b) == -1 && f.life(1) == 18 && f.in_zone(f.b.exile, "Forest") != 0);
    }
    {   // No card to exile: "if you don't" still happens.
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        f.b.players[0].library.clear();
        CHECK(f.activate(walker, 1) && pass_pair(f.b));
        CHECK(optional_choice_player(f.b) == -1 && f.life(1) == 18);
    }
    {   // The spell is cast: a cast trigger sees it and goes on the stack above it afterwards.
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        f.field(0, "Tally Giant");
        put_on_library_top(f.b, 0, f.get("Healing Salve"));
        CHECK(f.activate(walker, 1, {}, white) && pass_pair(f.b));
        const int salve = f.in_zone(f.b.exile, "Healing Salve");
        CHECK(!apply_game_action(f.b, {1, permitted_cast_action{salve, 0, {}, std::nullopt, {}}}));   // not theirs
        CHECK(apply_game_action(f.b, {0, permitted_cast_action{salve, 0, {}, std::nullopt, {}}}));
        CHECK(f.life(1) == 20 && trigger_choice_player(f.b) == 0 && f.place({player(1)}));
        CHECK(f.b.priority.stack.size() == 2 && pass_pair(f.b));
        CHECK(f.life(1) == 19 && f.life(0) == 20);   // the trigger first
        resolve_pending(f.b);
        CHECK(f.life(0) == 23 && f.in_zone(f.b.players[0].graveyard, "Healing Salve") != 0);
    }
}

void test_control_and_emblems(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: control, retrace and targeted permanents\n";
    {   // "Gain control of target artifact."
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        const int ledger = f.field(1, "Ruin Ledger");
        const int forest = f.field(1, "Forest");
        CHECK(!f.activate(walker, 2, {at(forest)}));
        CHECK(f.activate(walker, 2, {at(ledger)}));
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, ledger)->controller == 0 && f.index_of(0, ledger) >= 0 && f.index_of(1, ledger) < 0);
        CHECK(f.loyalty(walker) == 4);
    }
    {   // Retrace: the mana cost, and a land card discarded as well.
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        const int salve = add_to_graveyard(f.b, 0, f.get("Healing Salve"));
        const int dead_bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int theirs = add_to_graveyard(f.b, 1, f.get("Healing Salve"));
        const auto hand = set_hand(f.b, 0, {f.get("Forest"), f.get("Grizzly Bear")});
        cost_choice land, creature;
        land.discard_ids = {hand[0]};
        creature.discard_ids = {hand[1]};
        f.b.players[0].mana = white;
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{salve, {}, std::nullopt, land}}));   // no emblem yet
        CHECK(f.activate(walker, 3));
        resolve_pending(f.b);
        CHECK(f.b.players[0].graveyard_retrace && !f.b.players[1].graveyard_retrace && f.loyalty(walker) == 3);
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 1, 1);
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{salve, {}, std::nullopt, {}}}));         // no land
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{salve, {}, std::nullopt, creature}}));   // not a land
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{dead_bear, {}, std::nullopt, land}}));   // a creature card
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{theirs, {}, std::nullopt, land}}));      // not your graveyard
        CHECK(f.listed<graveyard_cast_action>() == 1 && f.listing_sound());
        CHECK(apply_game_action(f.b, {0, graveyard_cast_action{salve, {}, std::nullopt, land}}));
        CHECK(f.b.players[0].hand.size() == 1 && f.in_zone(f.b.players[0].graveyard, "Forest") != 0);
        CHECK(f.b.players[0].mana.total() == 2);   // its mana cost, {W}
        resolve_pending(f.b);
        CHECK(f.life(0) == 23 && f.in_zone(f.b.players[0].graveyard, "Healing Salve") != 0);   // back in the graveyard
    }
    {   // "Whenever you cast a spell that targets one or more permanents, gain control of those permanents."
        fixture f(deck, all);
        const int walker = f.walker("Wild Archivist", 4);
        CHECK(f.activate(walker, 4));
        resolve_pending(f.b);
        CHECK(f.b.emblems.size() == 1 && f.loyalty(walker) == 2);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.start(0, "Infernal Grasp", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}) > 0);
        CHECK(f.b.priority.stack.size() == 2 && pass_pair(f.b));
        CHECK(find_permanent(f.b, bear) && find_permanent(f.b, bear)->controller == 0);   // the trigger first
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear) && f.in_zone(f.b.players[1].graveyard, "Grizzly Bear") != 0);
        CHECK(f.start(0, "Healing Salve", white) > 0 && f.b.priority.stack.size() == 1);   // no targets
        resolve_pending(f.b);
        CHECK(f.start(0, "Emberline Echo", pool_of(0, 0, 0, 1, 0, 2), {player(1)}) > 0);   // a player
        CHECK(f.b.priority.stack.size() == 1);
        resolve_pending(f.b);
        // An opponent's spell isn't yours.
        const int mine = f.field(0, "Grizzly Bear");
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Infernal Grasp", pool_of(0, 0, 1, 0, 0, 1), {at(mine)}) > 0);
        CHECK(f.b.priority.stack.size() == 1);
    }
}

void test_library_and_piles(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: a library's top card, a whole library, two piles\n";
    for (const bool bottom : {true, false}) {
        fixture f(deck, all);
        const int walker = f.walker("Tide Reader", 3);
        auto& library = f.b.players[1].library;
        const int top = library.back().id;
        const std::size_t size = library.size();
        CHECK(f.activate(walker, 1, {player(1)}) && pass_pair(f.b));
        CHECK(optional_choice_player(f.b) == 0);   // you decide, not that player
        CHECK(library.back().id == top && f.answer(0, bottom));
        CHECK(library.size() == size && (bottom ? library.front().id : library.back().id) == top);
        CHECK((library.back().id == top) != bottom && f.loyalty(walker) == 4);
    }
    {   // "Exile all cards from target player's library, then that player shuffles their hand into their library."
        fixture f(deck, all);
        const int walker = f.walker("Tide Reader", 3);
        set_hand(f.b, 1, {f.get("Forest"), f.get("Grizzly Bear")});
        const std::size_t size = f.b.players[1].library.size(), exiled = f.b.exile.size();
        const std::size_t mine = f.b.players[0].library.size();
        const int shuffles = f.b.players[1].times_shuffled;
        CHECK(size > 2 && f.activate(walker, 3, {player(1)}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].library.size() == 2 && f.b.players[1].hand.empty());
        CHECK(f.b.exile.size() == exiled + size && f.b.players[0].library.size() == mine);
        CHECK(f.b.players[1].times_shuffled == shuffles + 1);
        CHECK(f.in_zone(f.b.players[1].library, "Forest") != 0 && f.in_zone(f.b.players[1].library, "Grizzly Bear") != 0);
    }
    for (const bool first_pile : {true, false}) {
        fixture f(deck, all);
        f.b.players[1].battlefield.clear();
        const int walker = f.walker("Tide Reader", 3);
        const int bear = f.field(1, "Grizzly Bear");
        const int forest = f.field(1, "Forest");
        const int ledger = f.field(1, "Ruin Ledger");
        CHECK(f.activate(walker, 2, {player(1)}) && pass_pair(f.b));
        const auto view = permanent_choice_for(f.b, 0);   // you separate them
        CHECK(view && view->purpose == permanent_choice_purpose::pile && view->options.size() == 3 && view->min == 0);
        CHECK(permanent_choice_player(f.b) == 0 && f.listed<permanent_choice_action>() == 8 && f.listing_sound());
        CHECK(!apply_game_action(f.b, {0, permanent_choice_action{view->request_id, {walker}}}));   // not theirs
        CHECK(apply_game_action(f.b, {0, permanent_choice_action{view->request_id, {bear}}}));
        CHECK(optional_choice_player(f.b) == 1 && find_permanent(f.b, bear));   // they choose a pile
        CHECK(f.listed<optional_action>() == 2 && f.answer(1, first_pile));
        CHECK(!!find_permanent(f.b, bear) != first_pile);
        CHECK(!!find_permanent(f.b, forest) == first_pile && !!find_permanent(f.b, ledger) == first_pile);
        CHECK(find_permanent(f.b, walker) && priority_player(f.b) == 0);
        CHECK(f.b.players[1].graveyard.size() >= (first_pile ? 1u : 2u));
    }
    {   // An empty pile may be chosen: nothing is sacrificed.
        fixture f(deck, all);
        f.b.players[1].battlefield.clear();
        const int walker = f.walker("Tide Reader", 3);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.activate(walker, 2, {player(1)}) && pass_pair(f.b));
        const auto view = permanent_choice_for(f.b, 0);
        CHECK(view && apply_game_action(f.b, {0, permanent_choice_action{view->request_id, {}}}));
        CHECK(f.answer(1, true) && find_permanent(f.b, bear) && priority_player(f.b) == 0);
    }
    {   // A player with no permanents: nothing to separate.
        fixture f(deck, all);
        f.b.players[1].battlefield.clear();
        const int walker = f.walker("Tide Reader", 3);
        CHECK(f.activate(walker, 2, {player(1)}) && pass_pair(f.b));
        CHECK(permanent_choice_player(f.b) == -1 && optional_choice_player(f.b) == -1 && priority_player(f.b) == 0);
    }
}

void test_tokens(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: doubled tokens, a copy of a permanent spell\n";
    {
        fixture f(deck, all);
        const int foundry = f.field(0, "Token Foundry");
        CHECK(f.activate(foundry, 1));
        resolve_pending(f.b);
        CHECK(f.count(0, "Squire") == 2);
        const int second = f.field(0, "Token Foundry");
        CHECK(f.activate(second, 1));
        resolve_pending(f.b);
        CHECK(f.count(0, "Squire") == 6);   // doubled twice
        const card_ref squire{f.get("Squire")};
        CHECK(engine_detail::create_tokens(f.b, 1, squire, 1).size() == 1);   // not the opponent's tokens
        CHECK(engine_detail::create_tokens(f.b, 0, squire, 0).empty());
        CHECK(engine_detail::create_tokens(f.b, 0, squire, 1, false, false, false).size() == 1);   // not "created"
        CHECK(f.b.last_created_tokens.size() == 1);
    }
    {   // The first spell of the turn: no copy.
        fixture f(deck, all);
        CHECK(f.cast("Sky Echo", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.count(0, "Sky Echo") == 1 && f.tokens(0) == 0);
    }
    {   // "If you've cast another spell this turn, copy this spell": the copy becomes a token.
        fixture f(deck, all);
        f.field(0, "Token Foundry");   // the token isn't created, so it isn't doubled
        CHECK(f.cast("Healing Salve", white));
        CHECK(f.cast("Sky Echo", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.count(0, "Sky Echo") == 2 && f.tokens(0) == 1);
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Sky Echo")
                CHECK(current_has_keyword(f.b, each, keyword::flying) && current_power(f.b, each) == 1);
        CHECK(f.b.players[0].graveyard.size() == 1);   // only the Salve: no card for the copy
    }
}

void test_class(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "emblems and spell counts: a Class\n";
    fixture f(deck, all);
    CHECK(f.cast("Apprentice Path", pool_of(0, 1, 0, 0, 0, 0)));
    const int path = f.first(0, "Apprentice Path");
    CHECK(path != 0 && f.life(0) == 21 && find_permanent(f.b, path)->class_level == 1);
    const mana_pool two = pool_of(0, 0, 0, 0, 0, 2), one = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(!f.activate(path, 3, {}, two));   // level 3 only from level 2
    const std::size_t hand = f.b.players[0].hand.size();
    CHECK(f.activate(path, 2, {}, one) && find_permanent(f.b, path)->class_level == 1);   // it uses the stack
    resolve_pending(f.b);
    CHECK(find_permanent(f.b, path)->class_level == 2 && f.b.players[0].hand.size() == hand + 1);   // "becomes level 2"
    CHECK(!f.activate(path, 2, {}, one));   // not twice
    CHECK(f.cast("Healing Salve", white));
    CHECK(f.life(0) == 24);   // the level 3 ability isn't there yet
    CHECK(f.start(0, "Healing Salve", white) > 0);
    CHECK(!f.activate(path, 3, {}, two));   // only as a sorcery
    resolve_pending(f.b);
    CHECK(f.life(0) == 27 && f.activate(path, 3, {}, two));
    resolve_pending(f.b);
    CHECK(find_permanent(f.b, path)->class_level == 3 && f.b.players[0].hand.size() == hand + 1);   // no second draw
    CHECK(f.cast("Healing Salve", white));
    CHECK(f.life(0) == 32);   // 3, and 2 from level 3
    CHECK(!f.activate(path, 3, {}, two) && !f.activate(path, 2, {}, one));
}

void test_rejected_rows() {
    std::cout << "emblems and spell counts: rows the loader refuses\n";
    const bad_row rows[] = {
        {"UPDATE card_effects SET mode = NULL WHERE card_id = 420 AND position = 2",
         "a modal ability's instruction without a mode"},
        {"UPDATE card_effects SET target = 'creature', target_filter = 'you_control' WHERE card_id = 420 AND position = 2",
         "a modal trigger that chooses a target"},
        {"UPDATE card_triggers SET granted = 1 WHERE card_id = 420", "a granted modal trigger"},
        {"UPDATE card_effects SET event = 'activated' WHERE card_id = 421 AND action = 'attach' AND event = 'triggered'",
         "created_token in an activated ability"},
        {"UPDATE card_effects SET action = 'draw', amount = 1, token_card_id = NULL WHERE card_id = 421 AND action = 'create_token'",
         "created_token with no create_token before it"},
        {"UPDATE card_effects SET action = 'gain_life' WHERE card_id = 422", "event_amount on gain_life"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 423", "event_amount with an amount"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 423", "gains_life about an object"},
        {"UPDATE card_effects SET optional = NULL WHERE card_id = 424 AND action = 'cast_exiled'",
         "cast_exiled that isn't a 'may'"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 424 AND action = 'exile_library_top'",
         "cast_exiled after two exiled cards"},
        {"UPDATE card_effects SET target = 'each_opponent' WHERE card_id = 424 AND action = 'graveyard_retrace'",
         "graveyard_retrace for an opponent"},
        {"UPDATE card_triggers SET targets_permanent = 0 WHERE card_id = 424", "event_targets without targets_permanent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 424 AND action = 'change_control' AND event = 'activated'",
         "change_control with an amount"},
        {"UPDATE card_triggers SET targets_permanent = 1 WHERE card_id = 427", "targets_permanent about the spell itself"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 425 AND action = 'top_to_bottom'", "top_to_bottom with an amount"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 425 AND action = 'exile_library'",
         "exile_library for each player"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 425 AND action = 'separate_piles'",
         "separate_piles without a target player"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 426", "double_tokens affecting a permanent"},
        {"UPDATE card_effects SET amount_from = 'storm', amount = 0 WHERE card_id = 427", "a storm copy of a permanent spell"},
        {"UPDATE card_triggers SET class_level = 0 WHERE card_id = 428 AND event = 'becomes_level'",
         "becomes_level without its level"},
        {"UPDATE card_triggers SET class_level = 2 WHERE card_id = 420", "class_level off a Class"},
        {"UPDATE card_activated_abilities SET sorcery_speed = 0 WHERE card_id = 428 AND ability_index = 2",
         "a level ability at instant speed"},
        {"UPDATE card_activated_abilities SET level_up = 2 WHERE card_id = 421", "level_up off a Class"},
        {"UPDATE card_effects SET amount = 3 WHERE card_id = 428 AND action = 'gain_level' AND ability_index = 2",
         "gain_level for another level"},
        {"UPDATE card_effects SET condition = 'if_you_didnt' WHERE card_id = 425 AND action = 'look_library_top'",
         "if_you_didnt with no 'may' before it"},
    };
    expect_rejected_rows(rows, "lane L row");
}
}

void run_emblem_spellcount_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_modal_trigger(deck, all);
    test_attach_to_token(deck, all);
    test_event_amounts(deck, all);
    test_cast_exiled(deck, all);
    test_control_and_emblems(deck, all);
    test_library_and_piles(deck, all);
    test_tokens(deck, all);
    test_class(deck, all);
    test_rejected_rows();
}
