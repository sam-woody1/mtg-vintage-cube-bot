// Behaviour tests for the Stage 7 part 2 (lane B) cube cards: Brainstorm, Dig Through Time, Bitter
// Triumph, Bone Shards, Mine Collapse, Corpse Dance, Malevolent Rumble, Consult the Star Charts and
// Brightglass Gearhulk.
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7e_cards_with_tests = {
    "Brainstorm", "Dig Through Time", "Bitter Triumph", "Bone Shards", "Mine Collapse", "Corpse Dance",
    "Malevolent Rumble", "Consult the Star Charts", "Brightglass Gearhulk"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    int in_hand(int player, const std::string& name) { return b.players[player].hand[put_in_hand(b, player, get(name))].id; }
    int in_graveyard(int player, const std::string& name) { return add_to_graveyard(b, player, get(name)); }
    int on_top(int player, const std::string& name) { return put_on_library_top(b, player, get(name)); }
    static int named(const std::vector<card_instance>& zone, const std::string& name) {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    std::string top_name(int player, std::size_t depth = 0) const {
        const auto& library = b.players[player].library;
        return depth < library.size() ? library[library.size() - 1 - depth].source->card_name : "";
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
};

cost_choice choose(int position, std::vector<int> discards = {}, std::vector<int> sacrifices = {}) {
    cost_choice choice;
    choice.additional_choice = position;
    choice.discard_ids = std::move(discards);
    choice.sacrifice_ids = std::move(sacrifices);
    return choice;
}

void test_brainstorm(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Brainstorm";
    fixture f(deck, all);
    const auto kept = set_hand(f.b, 0, {f.get("Grizzly Bear")});
    for (const char* each : {"Forest", "Mountain", "Healing Salve"}) f.on_top(0, each);
    const auto library = f.b.players[0].library.size();
    report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0, name, "casts for {U}");
    report(pass_pair(f.b), name, "resolves");
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->to_library_top && view->count == 2 && view->cards.size() == 4, name,
           "draws three, then asks for two cards to put back");
    if (!view) return;
    int salve = 0, forest = 0;
    for (const auto& each : view->cards) {
        if (each.name == "Healing Salve") salve = each.object_id;
        if (each.name == "Forest") forest = each.object_id;
    }
    report(!choose_hand_cards(f.b, 0, view->request_id, {salve}), name, "exactly two");
    report(choose_hand_cards(f.b, 0, view->request_id, {kept[0], salve}), name, "puts two back");
    report(f.top_name(0) == "Grizzly Bear" && f.top_name(0, 1) == "Healing Salve" &&
               f.b.players[0].library.size() == library - 1 && f.b.players[0].hand.size() == 2 &&
               fixture::named(f.b.players[0].hand, "Forest") == 1 && fixture::named(f.b.players[0].hand, "Mountain") == 1,
           name, "in the chosen order, the first on top");
    (void)forest;
}

void test_dig_through_time(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Dig Through Time";
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    std::vector<int> graveyard;
    for (int i = 0; i < 6; ++i) graveyard.push_back(f.in_graveyard(0, "Healing Salve"));
    const char* tops[] = {"Forest", "Mountain", "Grizzly Bear", "Divination", "Healing Salve", "Tusked Charger",
                          "Infernal Grasp"};
    for (const char* each : tops) f.on_top(0, each);
    cost_choice delve;
    delve.delve_ids = graveyard;
    report(!f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 0), {}, delve), name, "{U}{U} isn't paid by delve");
    report(f.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 0), {}, delve) > 0, name, "delve pays for {6}");
    report(f.b.exile.size() == 6 && f.b.players[0].graveyard.empty(), name, "exiling six cards");
    report(pass_pair(f.b), name, "resolves");
    const auto view = library_look_for(f.b, 0);
    report(view && view->cards.size() == 7 && view->must_take == 2 && !view->spec.bottom_random &&
               !view->spec.rest_to_graveyard,
           name, "looks at seven and takes two");
    if (!view) return;
    library_look_choice choice;
    choice.hand = {view->cards[0].object_id};
    for (int i = 1; i < 7; ++i) choice.bottom.push_back(view->cards[i].object_id);
    report(!choose_library_look(f.b, 0, view->request_id, choice), name, "two, not one");
    choice.hand.push_back(view->cards[6].object_id);
    choice.bottom.pop_back();
    report(choose_library_look(f.b, 0, view->request_id, choice), name, "the rest on the bottom in any order");
    report(fixture::named(f.b.players[0].hand, "Infernal Grasp") == 1 && fixture::named(f.b.players[0].hand, "Forest") == 1 &&
               f.b.players[0].library.front().source->card_name == "Mountain",
           name, "two in hand, the last listed at the very bottom");
    fixture g(deck, all);
    report(g.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 6), {}, {}) > 0, name, "or its full mana cost");
}

void test_bitter_triumph(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Bitter Triumph";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int spare = f.in_hand(0, "Divination");
        const int life = f.b.players[0].life;
        report(!f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 1), {at(bear)}, {}), name, "needs an additional cost");
        report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 1), {at(bear)}, choose(1, {spare})) > 0, name,
               "discarding a card");
        report(fixture::named(f.b.players[0].graveyard, "Divination") == 1 && f.b.players[0].life == life, name,
               "discards it and keeps the life");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && fixture::named(f.b.players[1].graveyard, "Grizzly Bear") == 1, name,
               "destroys the creature");
    }
    {
        fixture f(deck, all);
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        const int land = f.field(1, "Mountain");
        const int life = f.b.players[0].life;
        report(!f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 1), {at(land)}, choose(2)), name, "not a land");
        f.b.players[0].hand.pop_back();
        report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 1), {at(walker)}, choose(2)) > 0, name, "paying 3 life");
        report(f.b.players[0].life == life - 3, name, "loses 3 life");
        report(!f.b.priority.stack.empty() && f.b.priority.stack.back().source->has_type(card_type::instant), name,
               "an instant");
        resolve_pending(f.b);
        report(!find_permanent(f.b, walker) && fixture::named(f.b.players[1].graveyard, "Ashen Tactician") == 1, name,
               "destroys a planeswalker");
    }
}

void test_bone_shards(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Bone Shards";
    {
        fixture f(deck, all);
        const int mine = f.field(0, "Grizzly Bear");
        const int land = f.field(0, "Forest");
        const int theirs = f.field(1, "Tusked Charger");
        report(!f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 0), {at(theirs)}, choose(1, {}, {land})), name,
               "sacrifices a creature, not a land");
        report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 0), {at(theirs)}, choose(1, {}, {mine})) > 0, name,
               "sacrificing a creature");
        report(!find_permanent(f.b, mine) && fixture::named(f.b.players[0].graveyard, "Grizzly Bear") == 1, name,
               "the creature is sacrificed");
        resolve_pending(f.b);
        report(!find_permanent(f.b, theirs), name, "destroys the creature");
    }
    {
        fixture f(deck, all);
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        const int spare = f.in_hand(0, "Healing Salve");
        const int land = f.field(1, "Forest");
        report(!f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 0), {at(land)}, choose(2, {spare})), name, "not a land");
        f.b.players[0].hand.pop_back();
        report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 0), {at(walker)}, choose(2, {spare})) > 0, name,
               "discarding a card instead");
        resolve_pending(f.b);
        report(!find_permanent(f.b, walker) && fixture::named(f.b.players[0].graveyard, "Healing Salve") == 1 &&
                   fixture::named(f.b.players[1].graveyard, "Ashen Tactician") == 1,
               name, "destroys a planeswalker");
        // A sorcery: not on an opponent's turn.
        engine_detail::grant_priority(f.b, 1);
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.in_hand(1, "Healing Salve");
        report(!f.cast_with(1, name, pool_of(0, 0, 1, 0, 0, 0), {at(bear)}, choose(2, {other})), name,
               "only at sorcery speed");
    }
}

void test_mine_collapse(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mine Collapse";
    {
        fixture f(deck, all);
        const int charger = f.field(1, "Tusked Charger");
        const int mountain = f.field(0, "Mountain");
        const int forest = f.field(0, "Forest");
        cost_choice choice;
        choice.option = 1;
        choice.sacrifice_ids = {forest};
        report(!f.cast_with(0, name, {}, {at(charger)}, choice), name, "a Mountain, not a Forest");
        choice.sacrifice_ids = {mountain};
        f.b.players[0].hand.pop_back();
        report(!f.cast_with(0, name, {}, {at(forest)}, choice), name, "not a land");
        f.b.players[0].hand.pop_back();
        const int life = f.b.players[0].life;
        report(f.cast_with(0, name, {}, {at(charger)}, choice) > 0, name, "sacrificing a Mountain on your turn");
        report(!find_permanent(f.b, mountain) && f.b.players[0].life == life, name,
               "the Mountain is sacrificed, and nothing else paid");
        resolve_pending(f.b);
        report(!find_permanent(f.b, charger), name, "5 damage destroys a 5/4");
    }
    {
        fixture f(deck, all);
        const int walker = f.field(0, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 6;
        const int mountain = f.field(1, "Mountain");
        engine_detail::grant_priority(f.b, 1);
        cost_choice choice;
        choice.option = 1;
        choice.sacrifice_ids = {mountain};
        report(!f.cast_with(1, name, {}, {at(walker)}, choice), name, "not on an opponent's turn");
        report(f.cast_with(1, name, pool_of(0, 0, 0, 1, 0, 3), {at(walker)}, {}) > 0, name, "its mana cost, as an instant");
        resolve_pending(f.b);
        report(f.loyalty(walker) == 1, name, "5 damage to a planeswalker");
    }
}

void test_corpse_dance(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Corpse Dance";
    fixture f(deck, all);
    f.in_graveyard(0, "Tusked Charger");
    f.in_graveyard(0, "Grizzly Bear");   // the top creature card
    f.in_graveyard(0, "Healing Salve");
    cost_choice buyback;
    buyback.buyback = true;
    report(!f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 3), {}, buyback), name, "buyback costs {2} more");
    f.b.players[0].hand.pop_back();
    report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 4), {}, buyback) > 0, name, "casts with buyback");
    resolve_pending(f.b);
    const int bear = f.first(0, "Grizzly Bear");
    report(bear && !f.first(0, "Tusked Charger") && current_has_keyword(f.b, *find_permanent(f.b, bear), keyword::haste),
           name, "the top creature card returns with haste");
    report(fixture::named(f.b.players[0].hand, name) == 1 && fixture::named(f.b.players[0].graveyard, name) == 0, name,
           "returns to hand with buyback");
    report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 2), {}, {}) > 0, name, "casts without buyback");
    resolve_pending(f.b);
    report(f.first(0, "Tusked Charger") && fixture::named(f.b.players[0].graveyard, name) == 1, name,
           "to the graveyard without buyback");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!f.first(0, "Grizzly Bear") && !f.first(0, "Tusked Charger") && fixture::named(f.b.exile, "Grizzly Bear") == 1 &&
               fixture::named(f.b.exile, "Tusked Charger") == 1,
           name, "each is exiled at the beginning of the next end step");
}

void test_malevolent_rumble(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Malevolent Rumble";
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    f.on_top(0, "Healing Salve");   // fifth from the top: not looked at
    const int land = f.on_top(0, "Forest");
    const int instant = f.on_top(0, "Divination");
    const int creature = f.on_top(0, "Grizzly Bear");
    const int other = f.on_top(0, "Infernal Grasp");
    report(f.cast_with(0, name, pool_of(0, 0, 0, 0, 1, 1), {}, {}) > 0, name, "casts for {1}{G}");
    report(pass_pair(f.b), name, "resolves");
    const auto view = library_look_for(f.b, 0);
    report(view && view->cards.size() == 4 && view->spec.take_optional && view->spec.rest_to_graveyard, name,
           "looks at four");
    if (!view) return;
    report(!choose_library_look(f.b, 0, view->request_id, {{}, {}, {land, creature, other}, {instant}}), name,
           "an instant isn't a permanent card");
    report(!choose_library_look(f.b, 0, view->request_id, {{}, {}, {other, instant}, {land, creature}}), name, "one card");
    report(choose_library_look(f.b, 0, view->request_id, {{}, {}, {creature, other, instant}, {land}}), name,
           "a land is a permanent card");
    report(fixture::named(f.b.players[0].hand, "Forest") == 1 && fixture::named(f.b.players[0].graveyard, "Grizzly Bear") == 1 &&
               fixture::named(f.b.players[0].graveyard, "Divination") == 1 &&
               fixture::named(f.b.players[0].graveyard, "Infernal Grasp") == 1 && f.top_name(0) == "Healing Salve",
           name, "the rest into the graveyard");
    const int spawn = f.first(0, "Eldrazi Spawn");
    const permanent* token = find_permanent(f.b, spawn);
    report(token && token->source->token && token->source->has_type(card_type::creature) && current_power(f.b, *token) == 0 && current_toughness(f.b, *token) == 1 &&
               token->source->has_subtype("Eldrazi") && token->source->has_subtype("Spawn") &&
               printed_colors(*token->source) == 0,
           name, "a 0/1 colorless Eldrazi Spawn");
    f.b.players[0].mana = {};
    report(activate_mana_ability(f.b, 0, spawn, 1) && f.b.players[0].mana.colorless == 1 && !find_permanent(f.b, spawn),
           name, "sacrifice it: add {C}");
    // Taking nothing: all four go to the graveyard.
    fixture g(deck, all);
    for (const char* each : {"Forest", "Mountain", "Divination", "Healing Salve"}) g.on_top(0, each);
    g.cast_with(0, name, pool_of(0, 0, 0, 0, 1, 1), {}, {});
    pass_pair(g.b);
    const auto none = library_look_for(g.b, 0);
    report(none && choose_library_look(g.b, 0, none->request_id,
                                       {{}, {}, {none->cards[0].object_id, none->cards[1].object_id,
                                                 none->cards[2].object_id, none->cards[3].object_id}, {}}),
           name, "may take nothing");
    report(g.b.players[0].graveyard.size() == 5 && g.count(0, "Eldrazi Spawn") == 1, name,
           "four cards and the spell in the graveyard, and the token");
}

void test_consult_the_star_charts(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Consult the Star Charts";
    {
        fixture f(deck, all);
        for (int i = 0; i < 3; ++i) f.field(0, "Forest");
        f.field(1, "Forest");
        f.field(0, "Grizzly Bear");
        report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 1), {}, {}) > 0, name, "casts for {1}{U}");
        report(pass_pair(f.b), name, "resolves");
        const auto view = library_look_for(f.b, 0);
        report(view && view->cards.size() == 3 && view->must_take == 1 && view->spec.bottom_random, name,
               "looks at X = 3 lands you control, takes one");
        if (!view) return;
        const auto hand = f.b.players[0].hand.size();
        report(choose_library_look(f.b, 0, view->request_id, default_library_look(*view)), name, "chooses");
        report(f.b.players[0].hand.size() == hand + 1 && !library_look_for(f.b, 0) && f.b.priority.stack.empty(), name,
               "one card, and only one look unkicked");
    }
    {
        fixture f(deck, all);
        for (int i = 0; i < 4; ++i) f.field(0, "Forest");
        f.field(0, "Grizzly Bear");   // not a land
        cost_choice kicked;
        kicked.kicked = true;
        report(!f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 3), {}, kicked), name, "kicker {1}{U}");
        f.b.players[0].hand.pop_back();
        report(f.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 2), {}, kicked) > 0 && f.b.players[0].mana.total() == 0, name,
               "kicked");
        report(pass_pair(f.b), name, "resolves");
        const auto view = library_look_for(f.b, 0);
        report(view && view->cards.size() == 4 && view->must_take == 2 && view->spec.bottom_random, name,
               "takes two when kicked, the rest in a random order");
        if (!view) return;
        const auto hand = f.b.players[0].hand.size();
        report(choose_library_look(f.b, 0, view->request_id, default_library_look(*view)), name, "chooses");
        report(f.b.players[0].hand.size() == hand + 2 && !library_look_for(f.b, 0) && f.b.priority.stack.empty(), name,
               "and looks only once");
    }
    {
        fixture f(deck, all);
        report(f.cast_with(0, name, pool_of(0, 1, 0, 0, 0, 1), {}, {}) > 0 && pass_pair(f.b) &&
                   !library_look_for(f.b, 0) && f.b.priority.stack.empty(),
               name, "no lands: nothing to look at");
    }
}

void test_brightglass_gearhulk(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Brightglass Gearhulk";
    fixture f(deck, all);
    const auto definition = f.get(name);
    report(definition.has_keyword(keyword::first_strike) && definition.has_keyword(keyword::trample) &&
               definition.power == 4 && definition.toughness == 4,
           name, "a 4/4 with first strike and trample");
    std::vector<int> cheap;
    for (const char* each : {"Mox Pearl", "Mox Emerald", "Avacyn's Pilgrim", "Fastbond"}) cheap.push_back(f.on_top(0, each));
    const int wave = f.on_top(0, "Parallax Wave");   // an enchantment with mana value 4
    const int bear = f.on_top(0, "Grizzly Bear");   // mana value 2
    const int land = f.on_top(0, "Forest");         // a land, mana value 0
    report(f.cast_with(0, name, pool_of(2, 0, 0, 0, 2, 0), {}, {}) > 0, name, "casts for {G}{G}{W}{W}");
    resolve_pending(f.b);
    for (int i = 0; i < 4 && optional_choice_for(f.b, 0) == std::nullopt && !f.b.priority.stack.empty(); ++i)
        pass_pair(f.b);
    const auto ask = optional_choice_for(f.b, 0);
    report(ask.has_value(), name, "you may search");
    if (!ask) return;
    report(choose_optional(f.b, 0, ask->request_id, true), name, "searches");
    const auto view = library_search_for(f.b, 0);
    const auto offered = [&](int id) {
        return view && std::any_of(view->options.begin(), view->options.end(), [id](const auto& each) { return each.object_id == id; });
    };
    report(offered(cheap[0]) && offered(cheap[1]) && offered(cheap[2]) && offered(cheap[3]) && !offered(bear) &&
               !offered(land) && !offered(wave),
           name,
           "artifact, creature or enchantment cards with mana value 1 or less");
    if (!view) return;
    const auto hand = f.b.players[0].hand.size();
    report(choose_library_card(f.b, 0, view->request_id, cheap[0]) && choose_library_card(f.b, 0, view->request_id, cheap[2]),
           name, "picks two");
    report(!library_search_for(f.b, 0) && f.b.players[0].hand.size() == hand + 2 &&
               fixture::named(f.b.players[0].hand, "Mox Pearl") == 1 &&
               fixture::named(f.b.players[0].hand, "Avacyn's Pilgrim") == 1,
           name, "both go to hand");
}
}

void run_cube_stage7e_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 2 (lane B)\n";
    test_brainstorm(deck, all);
    test_dig_through_time(deck, all);
    test_bitter_triumph(deck, all);
    test_bone_shards(deck, all);
    test_mine_collapse(deck, all);
    test_corpse_dance(deck, all);
    test_malevolent_rumble(deck, all);
    test_consult_the_star_charts(deck, all);
    test_brightglass_gearhulk(deck, all);
}
