#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player_target(int player) {
    target t;
    t.player_index = player;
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
    static bool in_zone(const std::vector<card_instance>& zone, int id) {
        return std::any_of(zone.begin(), zone.end(), [id](const card_instance& each) { return each.id == id; });
    }
    static int named(const std::vector<card_instance>& zone, const std::string& name) {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    std::string top_name(int player, std::size_t depth = 0) const {
        const auto& library = b.players[player].library;
        return depth < library.size() ? library[library.size() - 1 - depth].source->card_name : "";
    }
};

cost_choice additional(int position, std::vector<int> discards = {}, std::vector<int> exiles = {},
                       std::vector<int> sacrifices = {}) {
    cost_choice choice;
    choice.additional_choice = position;
    choice.discard_ids = std::move(discards);
    choice.exile_ids = std::move(exiles);
    choice.sacrifice_ids = std::move(sacrifices);
    return choice;
}

void test_choice_discard_or_life(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int spare = f.in_hand(0, "Divination");
        const int life = f.b.players[0].life;
        const auto mana = pool_of(0, 0, 1, 0, 0, 1);
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, {}));
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(3, {spare})));
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(1)));
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(2, {spare})));
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(1, {spare, spare})));
        const int other = f.in_hand(0, "Healing Salve");
        CHECK(!f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(1, {spare, other})));
        {
            const int index = put_in_hand(f.b, 0, f.get("Bitter Levy"));
            const int self = f.b.players[0].hand[index].id;
            f.b.players[0].mana = mana;
            CHECK(!apply_game_action(f.b, {0, play_action{self, {at(bear)}, additional(1, {self})}}));
        }
        CHECK(f.b.players[0].life == life && f.b.priority.stack.empty());
        const auto graveyard = f.b.players[0].graveyard.size();
        CHECK(f.cast_with(0, "Bitter Levy", mana, {at(bear)}, additional(1, {spare})) > 0);
        CHECK(!fixture::in_zone(f.b.players[0].hand, spare) && f.b.players[0].graveyard.size() == graveyard + 1 &&
              fixture::named(f.b.players[0].graveyard, "Divination") == 1 && f.b.players[0].life == life);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear));
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const auto hand = f.b.players[0].hand.size();
        f.b.players[0].life = 2;
        CHECK(!f.cast_with(0, "Bitter Levy", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}, additional(2)));
        f.b.players[0].hand.pop_back();
        f.b.players[0].life = 3;
        CHECK(f.cast_with(0, "Bitter Levy", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}, additional(2)) > 0);
        CHECK(f.b.players[0].life == 0 && f.b.players[0].hand.size() == hand);
    }
    {
        fixture f(deck, all);
        CHECK(!f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, additional(1)));
        CHECK(f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, {}) > 0);
    }
}

void test_choice_sacrifice_or_exile(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int forest = f.field(0, "Forest");
        const int theirs = f.field(1, "Grizzly Bear");
        const int one = f.in_graveyard(0, "Divination");
        const auto mana = pool_of(0, 0, 1, 0, 0, 0);
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(1)));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(1, {}, {}, {forest})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(1, {}, {}, {theirs})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one}, {bear})));
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, "Marrow Toll", mana, {}, additional(1, {}, {}, {bear})) > 0);
        CHECK(!find_permanent(f.b, bear) && fixture::named(f.b.players[0].graveyard, "Grizzly Bear") == 1 &&
              fixture::in_zone(f.b.players[0].graveyard, one));
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 1);
    }
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int one = f.in_graveyard(0, "Divination");
        const int two = f.in_graveyard(0, "Healing Salve");
        const int theirs = f.in_graveyard(1, "Divination");
        const int held = f.in_hand(0, "Divination");
        const auto mana = pool_of(0, 0, 1, 0, 0, 0);
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one, one})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one, theirs})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one, held})));
        CHECK(!f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one, two}, {bear})));
        CHECK(f.cast_with(0, "Marrow Toll", mana, {}, additional(2, {}, {one, two})) > 0);
        CHECK(fixture::named(f.b.exile, "Divination") == 1 && fixture::named(f.b.exile, "Healing Salve") == 1 &&
              find_permanent(f.b, bear) && f.b.players[0].graveyard.empty());
    }
}

void test_fixed_additional_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {});
        const int one = f.in_hand(0, "Divination");
        const int two = f.in_hand(0, "Healing Salve");
        const int life = f.b.players[1].life;
        CHECK(!f.cast_with(0, "Reckless Offering", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, additional(0, {one})));
        CHECK(!f.cast_with(0, "Reckless Offering", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, additional(1, {one, two})));
        CHECK(f.cast_with(0, "Reckless Offering", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)},
                          additional(0, {one, two})) > 0);
        CHECK(f.b.players[0].hand.size() == 2 && fixture::named(f.b.players[0].graveyard, "Divination") == 1 &&
              fixture::named(f.b.players[0].graveyard, "Healing Salve") == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == life - 4);
    }
    {
        fixture f(deck, all);
        const int one = f.in_graveyard(0, "Divination");
        const int two = f.in_graveyard(0, "Healing Salve");
        const int life = f.b.players[0].life;
        CHECK(!f.cast_with(0, "Dust Offering", pool_of(0, 1, 0, 0, 0, 0), {}, additional(0, {}, {one})));
        CHECK(!f.cast_with(0, "Dust Offering", pool_of(0, 1, 0, 0, 0, 0), {}, additional(0, {}, {two, two})));
        f.b.players[0].life = 1;
        CHECK(!f.cast_with(0, "Dust Offering", pool_of(0, 1, 0, 0, 0, 0), {}, additional(0, {}, {one, two})));
        f.b.players[0].life = life;
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, "Dust Offering", pool_of(0, 1, 0, 0, 0, 0), {}, additional(0, {}, {one, two})) > 0);
        CHECK(f.b.players[0].life == life - 2 && f.b.exile.size() == 2 && f.b.players[0].graveyard.empty());
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 2);
    }
}

void test_sacrifice_alternative(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int mountain = f.field(0, "Mountain");
        const int forest = f.field(0, "Forest");
        const int theirs = f.field(1, "Mountain");
        cost_choice choice;
        choice.option = 1;
        CHECK(!f.cast_with(0, "Quarry Collapse", {}, {at(bear)}, choice));
        choice.sacrifice_ids = {forest};
        CHECK(!f.cast_with(0, "Quarry Collapse", {}, {at(bear)}, choice));
        choice.sacrifice_ids = {theirs};
        CHECK(!f.cast_with(0, "Quarry Collapse", {}, {at(bear)}, choice));
        choice.sacrifice_ids = {mountain, forest};
        CHECK(!f.cast_with(0, "Quarry Collapse", {}, {at(bear)}, choice));
        choice.sacrifice_ids = {mountain};
        cost_choice plain;
        plain.sacrifice_ids = {mountain};
        CHECK(!f.cast_with(0, "Quarry Collapse", pool_of(0, 0, 0, 1, 0, 3), {at(bear)}, plain));
        CHECK(f.cast_with(0, "Quarry Collapse", {}, {at(bear)}, choice) > 0);
        CHECK(!find_permanent(f.b, mountain) && fixture::named(f.b.players[0].graveyard, "Mountain") == 1 &&
              find_permanent(f.b, forest));
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear));
    }
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int mountain = f.field(1, "Mountain");
        engine_detail::grant_priority(f.b, 1);
        cost_choice choice;
        choice.option = 1;
        choice.sacrifice_ids = {mountain};
        CHECK(!f.cast_with(1, "Quarry Collapse", {}, {at(bear)}, choice));
        CHECK(f.cast_with(1, "Quarry Collapse", pool_of(0, 0, 0, 1, 0, 3), {at(bear)}, {}) > 0);
        CHECK(find_permanent(f.b, mountain));
    }
}

cost_choice delve(std::vector<int> ids) {
    cost_choice choice;
    choice.delve_ids = std::move(ids);
    return choice;
}

void test_delve(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        std::vector<int> cards;
        for (int i = 0; i < 6; ++i) cards.push_back(f.in_graveyard(0, i % 2 ? "Divination" : "Healing Salve"));
        const std::vector<int> five(cards.begin(), cards.begin() + 5);
        const int held = f.in_hand(0, "Divination");
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve(cards)));
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve({cards[0], cards[0], cards[1], cards[2], cards[3]})));
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve({held, cards[1], cards[2], cards[3], cards[4]})));
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve({cards[0], cards[1]})));
        CHECK(!f.cast_with(0, "Divination", pool_of(0, 1, 0, 0, 0, 0), {}, delve({cards[0], cards[1]})));
        cost_choice as_option;
        as_option.option = 1;
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, as_option));
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve(five)) > 0);
        CHECK(f.b.exile.size() == 5 && f.b.players[0].graveyard.size() == 1 && f.b.players[0].mana.total() == 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 3);
    }
    {
        fixture f(deck, all);
        const int recall = f.in_graveyard(0, "Ashen Recall");
        const int other = f.in_graveyard(0, "Divination");
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
        CHECK(!cast_from_graveyard(f.b, 0, recall, {}, std::nullopt, delve({recall, other})));
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
        CHECK(cast_from_graveyard(f.b, 0, recall, {}, std::nullopt, delve({other, f.in_graveyard(0, "Healing Salve")})));
        CHECK(f.b.priority.stack.size() == 1 && f.b.exile.size() == 2);
    }
    {
        fixture f(deck, all);
        const int one = f.in_graveyard(0, "Divination");
        const int two = f.in_graveyard(0, "Healing Salve");
        CHECK(!f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 2), {}, delve({one, two})));
        CHECK(f.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 3), {}, delve({one, two})) > 0);
        CHECK(f.b.players[0].mana.total() == 0 && f.b.exile.size() == 2);
        fixture g(deck, all);
        g.field(1, "Tax Warden");
        std::vector<int> six;
        for (int i = 0; i < 6; ++i) six.push_back(g.in_graveyard(0, "Divination"));
        CHECK(g.cast_with(0, "Tomb Scour", pool_of(0, 1, 0, 0, 0, 0), {}, delve(six)) > 0);
    }
}

cost_choice bought(bool paid = true) {
    cost_choice choice;
    choice.buyback = paid;
    return choice;
}

void test_buyback(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int life = f.b.players[1].life;
        set_hand(f.b, 0, {});
        CHECK(!f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)}, bought()));
        f.b.players[0].hand.clear();
        CHECK(f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 3), {player_target(1)}, bought()) > 0);
        CHECK(f.b.players[0].mana.total() == 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == life - 1 && fixture::named(f.b.players[0].hand, "Echoing Jolt") == 1 &&
              fixture::named(f.b.players[0].graveyard, "Echoing Jolt") == 0);
        CHECK(f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 3), {player_target(1)}, {}) > 0);
        resolve_pending(f.b);
        CHECK(fixture::named(f.b.players[0].graveyard, "Echoing Jolt") == 1 && f.b.players[0].mana.colorless == 3);
        CHECK(f.b.players[1].life == life - 2);
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 1, 0, 3), {at(bear)}, bought()) > 0);
        engine_detail::move_card(f.b, bear, {zone::graveyard});
        resolve_pending(f.b);
        CHECK(fixture::named(f.b.players[0].graveyard, "Echoing Jolt") == 1 &&
              fixture::named(f.b.players[0].hand, "Echoing Jolt") == 0);
    }
    {
        fixture f(deck, all);
        CHECK(!f.cast_with(0, "Healing Salve", pool_of(1, 0, 0, 0, 0, 3), {}, bought()));
        cost_choice as_option;
        as_option.option = 1;
        CHECK(!f.cast_with(0, "Echoing Jolt", pool_of(0, 0, 0, 0, 0, 0), {player_target(1)}, as_option));
        f.b.players[0].hand.clear();
        const int forest = f.in_hand(0, "Forest");
        for (const auto& choice : {bought(), additional(1), delve({f.in_graveyard(0, "Divination")})})
            CHECK(!apply_game_action(f.b, {0, play_action{forest, {}, choice}}));
        CHECK(apply_game_action(f.b, {0, play_action{forest, {}, {}}}));
    }
}

void test_hand_to_library_top(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {});
        const int life = f.b.players[0].life;
        const auto library = f.b.players[0].library.size();
        CHECK(f.cast_with(0, "Stash Away", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life + 2 && f.b.players[0].library.size() == library);
    }
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {f.get("Divination")});
        CHECK(f.cast_with(0, "Stash Away", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.empty() && f.top_name(0) == "Divination" && !hand_choice_for(f.b, 0));
    }
    {
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get("Divination"), f.get("Healing Salve")});
        CHECK(f.cast_with(0, "Stash Away", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        const auto view = hand_choice_for(f.b, 0);
        CHECK(view && view->to_library_top && view->count == 1 && view->min == 1 && !view->put_onto_battlefield);
        if (!view) return;
        CHECK(current_decision(f.b).kind == decision_kind::hand_choice);
        CHECK(!choose_hand_cards(f.b, 0, view->request_id, {}));
        CHECK(!choose_hand_cards(f.b, 0, view->request_id, ids));
        CHECK(choose_hand_cards(f.b, 0, view->request_id, {ids[1]}));
        CHECK(f.top_name(0) == "Healing Salve" && f.b.players[0].hand.size() == 1 &&
              f.b.players[0].hand[0].id == ids[0]);
    }
    {
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get("Divination")});
        f.on_top(0, "Grizzly Bear");
        f.on_top(0, "Forest");
        CHECK(f.cast_with(0, "Shuffle Thoughts", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        const auto view = hand_choice_for(f.b, 0);
        CHECK(view && view->to_library_top && view->count == 2 && view->min == 2 && view->cards.size() == 3);
        if (!view) return;
        const int bear = view->cards[2].object_id;
        CHECK(view->cards[2].name == "Grizzly Bear");
        CHECK(!choose_hand_cards(f.b, 0, view->request_id, {ids[0]}));
        CHECK(!choose_hand_cards(f.b, 0, view->request_id, {ids[0], ids[0]}));
        CHECK(apply_game_action(f.b, {0, hand_choice_action{view->request_id, {bear, ids[0]}}}));
        CHECK(f.top_name(0) == "Grizzly Bear" && f.top_name(0, 1) == "Divination" &&
              f.b.players[0].hand.size() == 1 && f.b.players[0].hand[0].source->card_name == "Forest");
    }
}

void test_look_rest_to_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    const int bear = f.on_top(0, "Grizzly Bear");
    const int salve = f.on_top(0, "Healing Salve");
    const int forest = f.on_top(0, "Forest");
    CHECK(f.cast_with(0, "Grave Sift", pool_of(0, 0, 0, 0, 1, 1), {}, {}) > 0);
    CHECK(pass_pair(f.b));
    const auto view = library_look_for(f.b, 0);
    CHECK(view && view->cards.size() == 3 && view->spec.rest_to_graveyard);
    if (!view) return;
    const auto suggested = default_library_look(*view);
    CHECK(suggested.bottom.empty() && suggested.graveyard.size() == 2 && suggested.hand == std::vector<int>{bear});
    CHECK(!choose_library_look(f.b, 0, view->request_id, {{}, {salve, forest}, {}, {bear}}));
    CHECK(!choose_library_look(f.b, 0, view->request_id, {{}, {}, {bear, forest}, {salve}}));
    CHECK(choose_library_look(f.b, 0, view->request_id, {{}, {}, {salve, forest}, {bear}}));
    CHECK(fixture::named(f.b.players[0].hand, "Grizzly Bear") == 1 &&
          fixture::named(f.b.players[0].graveyard, "Healing Salve") == 1 &&
          fixture::named(f.b.players[0].graveyard, "Forest") == 1);
    fixture g(deck, all);
    for (const char* name : {"Grizzly Bear", "Divination", "Forest"}) g.on_top(0, name);
    CHECK(g.cast_with(0, "Grave Sift", pool_of(0, 0, 0, 0, 1, 1), {}, {}) > 0);
    CHECK(pass_pair(g.b));
    const auto second = library_look_for(g.b, 0);
    CHECK(second && choose_library_look(g.b, 0, second->request_id, {{}, {}, {second->cards[0].object_id,
                                                                        second->cards[1].object_id,
                                                                        second->cards[2].object_id}, {}}));
    CHECK(g.b.players[0].graveyard.size() == 4);
}

void test_look_count(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        f.field(0, "Forest");
        f.field(0, "Mountain");
        f.field(0, "Grizzly Bear");
        f.field(1, "Forest");
        CHECK(f.cast_with(0, "Land Survey", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        const auto view = library_look_for(f.b, 0);
        CHECK(view && view->cards.size() == 2 && view->must_take == 1);
    }
    {
        fixture f(deck, all);
        CHECK(f.cast_with(0, "Land Survey", pool_of(0, 1, 0, 0, 0, 0), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        CHECK(!library_look_for(f.b, 0) && f.b.priority.stack.empty());
    }
}

void test_search_up_to(const std::vector<card>& deck, const std::vector<card>& all) {
    const auto start = [&](fixture& f, const std::string& name, const mana_pool& pool) {
        CHECK(f.cast_with(0, name, pool, {}, {}) > 0);
        CHECK(pass_pair(f.b));
        return library_search_for(f.b, 0);
    };
    const auto offered = [](const library_search_view& view, int id) {
        return std::any_of(view.options.begin(), view.options.end(), [id](const auto& each) { return each.object_id == id; });
    };
    {
        fixture f(deck, all);
        const int first = f.on_top(0, "Grizzly Bear");
        const int second = f.on_top(0, "Tusked Charger");
        const int salve = f.on_top(0, "Healing Salve");
        const auto hand = f.b.players[0].hand.size();
        std::vector<int> order;
        for (const auto& each : f.b.players[0].library)
            if (each.id != first && each.id != second) order.push_back(each.id);
        const auto view = start(f, "Twin Tutor", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(view && offered(*view, first) && offered(*view, second) && !offered(*view, salve));
        if (!view) return;
        CHECK(!choose_library_card(f.b, 0, view->request_id, salve));
        CHECK(choose_library_card(f.b, 0, view->request_id, first));
        const auto again = library_search_for(f.b, 0);
        CHECK(again && again->request_id == view->request_id && !offered(*again, first) && offered(*again, second));
        CHECK(fixture::in_zone(f.b.players[0].library, first) && f.b.players[0].hand.size() == hand);
        CHECK(!choose_library_card(f.b, 0, view->request_id, first));
        CHECK(apply_game_action(f.b, {0, search_action{view->request_id, second}}));
        CHECK(!library_search_for(f.b, 0) && f.b.players[0].hand.size() == hand + 2 &&
              fixture::named(f.b.players[0].hand, "Grizzly Bear") >= 1 &&
              fixture::named(f.b.players[0].hand, "Tusked Charger") >= 1 && f.b.priority.stack.empty());
        std::vector<int> after;
        for (const auto& each : f.b.players[0].library) after.push_back(each.id);
        CHECK(after.size() == order.size() && after != order);
    }
    {
        fixture f(deck, all);
        const int first = f.on_top(0, "Grizzly Bear");
        f.on_top(0, "Tusked Charger");
        const auto hand = f.b.players[0].hand.size();
        const auto view = start(f, "Twin Tutor", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(view && choose_library_card(f.b, 0, view->request_id, first));
        CHECK(choose_library_card(f.b, 0, view->request_id, std::nullopt));
        CHECK(!library_search_for(f.b, 0) && f.b.players[0].hand.size() == hand + 1);
        fixture g(deck, all);
        g.on_top(0, "Grizzly Bear");
        const auto ghand = g.b.players[0].hand.size();
        const auto none = start(g, "Twin Tutor", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(none && choose_library_card(g.b, 0, none->request_id, std::nullopt));
        CHECK(!library_search_for(g.b, 0) && g.b.players[0].hand.size() == ghand);
    }
    {
        fixture f(deck, all);
        const int forest = f.on_top(0, "Forest");
        const int mountain = f.on_top(0, "Mountain");
        const auto view = start(f, "Twin Planting", pool_of(0, 0, 0, 0, 1, 2));
        CHECK(view && choose_library_card(f.b, 0, view->request_id, forest));
        CHECK(f.count(0, "Forest") == 0);
        CHECK(choose_library_card(f.b, 0, view->request_id, mountain));
        CHECK(f.count(0, "Forest") == 1 && f.count(0, "Mountain") == 1);
        for (const auto& each : f.b.players[0].battlefield) CHECK(each.tapped);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_additional_costs SET amount = 0 WHERE card_id = 222", "discarding no cards"},
        {"UPDATE card_additional_costs SET amount = 2 WHERE card_id = 221 AND position = 1", "two sacrifices in a row"},
        {"UPDATE card_additional_costs SET amount = 2 WHERE card_id = 130", "an X life cost twice"},
        {"UPDATE card_additional_costs SET filter = 'creature' WHERE card_id = 222", "a filter on a discard"},
        {"UPDATE card_additional_costs SET filter = 'creature you_control' WHERE card_id = 221 AND position = 1",
         "a controller in a sacrifice filter"},
        {"DELETE FROM card_additional_costs WHERE card_id = 220 AND position = 2", "a choice of one cost"},
        {"UPDATE card_additional_costs SET choice = 1 WHERE card_id = 130", "X life as a choice"},
        {"INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1, 1, 'discard')",
         "a discard cost on a creature"},
        {"UPDATE card_cost_options SET sacrifice_filter = NULL WHERE card_id = 224", "sacrificing anything"},
        {"UPDATE card_cost_options SET sacrifice_filter = 'Mountain you_control' WHERE card_id = 224",
         "a controller in a sacrifice filter"},
        {"UPDATE card_cost_options SET sacrifice_filter = 'creature' WHERE card_id = 225", "a filter with no sacrifice"},
        {"UPDATE card_cost_options SET sacrifice = 1, sacrifice_filter = 'creature' WHERE card_id = 225",
         "delve with a sacrifice"},
        {"UPDATE card_cost_options SET mana_cost = '{1}' WHERE card_id = 225", "delve with mana"},
        {"UPDATE card_cost_options SET life = 1 WHERE card_id = 225", "delve paying life"},
        {"UPDATE card_cost_options SET condition = 'your_turn' WHERE card_id = 225", "delve with a condition"},
        {"INSERT INTO card_cost_options (card_id, position, kind) VALUES (225, 2, 'delve')", "two delves"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 226", "a free buyback"},
        {"UPDATE card_cost_options SET life = 2 WHERE card_id = 226", "a buyback paying life"},
        {"UPDATE card_cost_options SET sacrifice = 1, sacrifice_filter = 'creature' WHERE card_id = 226",
         "a buyback with a sacrifice"},
        {"UPDATE card_cost_options SET condition = 'your_turn' WHERE card_id = 226", "a buyback with a condition"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (226, 2, 'buyback', '{1}')",
         "two buybacks"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1, 1, 'buyback', '{2}')",
         "buyback on a creature"},
        {"UPDATE card_cost_options SET sacrifice = 1, sacrifice_filter = 'creature' WHERE card_id = 157",
         "a kicker with a sacrifice"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 227 AND position = 2",
         "hand_to_library_top for an opponent"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 232 AND position = 1", "hand_to_library_top of nothing"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 230", "search amount 1"},
        {"UPDATE card_effects SET amount = -2 WHERE card_id = 230", "a negative search amount"},
        {"UPDATE card_effects SET amount_x = 1 WHERE card_id = 131 AND position = 1", "a search for X cards"},
        {"UPDATE card_effects SET search_destination = 'library_top', search_enters_tapped = NULL WHERE card_id = 231",
         "two cards on top of the library"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 229", "a counted look with an amount"},
        {"UPDATE card_effects SET amount_from = NULL, count_filter = NULL WHERE card_id = 229", "a look of no cards"},
    };
    expect_rejected_rows(cases, "cost and library rows");
}
}

void run_cost_and_library_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Additional cost kinds, delve, buyback and library extensions\n";
    test_choice_discard_or_life(deck, all);
    test_choice_sacrifice_or_exile(deck, all);
    test_fixed_additional_costs(deck, all);
    test_sacrifice_alternative(deck, all);
    test_delve(deck, all);
    test_buyback(deck, all);
    test_hand_to_library_top(deck, all);
    test_look_rest_to_graveyard(deck, all);
    test_look_count(deck, all);
    test_search_up_to(deck, all);
    test_rejected_rows();
}
