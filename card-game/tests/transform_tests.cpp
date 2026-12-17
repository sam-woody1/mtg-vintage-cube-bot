// Engine tests for transform: transforming double-faced cards and modal double-faced cards, the
// transforms trigger, rule 701.28f and prevent_damage_to_self. Fixture cards 182-185.
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

cost_choice back_face() {
    cost_choice choice;
    choice.back_face = true;
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int player, int source, int index, const mana_pool& pool) {
        b.players[player].mana = pool;
        engine_detail::grant_priority(b, player);
        return apply_game_action(b, {player, activate_action{source, index, {}, {}}});
    }
    // Each is safe on a permanent that isn't there (a broken engine must fail a check, not crash).
    std::string name(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->source->card_name : "";
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const {
        return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100;
    }
    bool transformed(int id) const { return find_permanent(b, id) && find_permanent(b, id)->transformed; }
    int mana_value(int id) const {
        return find_permanent(b, id) ? permanent_filter_subject(b, *find_permanent(b, id)).mana_value : -100;
    }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    int cast_back(int player, const std::string& card_name, const mana_pool& pool) {
        const int index = put_in_hand(b, player, get(card_name));
        b.players[player].mana = pool;
        const int id = b.players[player].hand[index].id;
        if (!apply_game_action(b, {player, play_action{id, {}, back_face()}}) || b.priority.stack.empty()) return 0;
        return b.priority.stack.back().id;
    }
};

void test_transform(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int squire = f.field(0, "Moonlit Squire");
    auto& object = *find_permanent(f.b, squire);
    object.counters["+1/+1"] = 1;
    object.damage_marked = 1;
    CHECK(f.power(squire) == 3 && !object.transformed);
    const int life = f.b.players[0].life;
    // {2}: transform, as a sorcery.
    CHECK(!f.activate(0, squire, 1, pool_of(0, 0, 0, 0, 0, 1)));
    CHECK(f.activate(0, squire, 1, pool_of(0, 0, 0, 0, 0, 2)));
    resolve_pending(f.b);
    // The same object, now its back face: counters and damage stay.
    const auto* howler = find_permanent(f.b, squire);
    CHECK(howler && howler->transformed && f.name(squire) == "Silver Howler");
    CHECK(f.power(squire) == 5 && f.toughness(squire) == 5 && howler->damage_marked == 1);
    CHECK(current_has_keyword(f.b, *howler, keyword::trample));
    // Its color indicator, and its front face's mana value (rule 712.8e).
    const auto characteristics = current_characteristics(f.b, *howler);
    CHECK(characteristics.colors == static_cast<color_mask>(card_color::green));
    CHECK(permanent_filter_subject(f.b, *howler).mana_value == 2);
    // "When this creature transforms into Silver Howler": it triggered.
    CHECK(f.b.players[0].life == life + 3);
    // The back face's own ability transforms it back; the trigger doesn't fire for that.
    CHECK(f.activate(0, squire, 2, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.name(squire) == "Moonlit Squire" && !f.transformed(squire));
    CHECK(f.power(squire) == 3 && f.b.players[0].life == life + 3);
    // Not a double-faced card: nothing happens (rule 701.28c).
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(!engine_detail::transform_permanent(f.b, bear) && f.name(bear) == "Grizzly Bear");
}

void test_transform_once(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int squire = f.field(0, "Moonlit Squire");
    CHECK(engine_detail::transform_permanent(f.b, squire));
    resolve_pending(f.b);
    // Two "transform this" on the stack: the first turns it back; the second, from a face no
    // longer up, does nothing (rule 701.28f).
    CHECK(f.activate(0, squire, 2, pool_of(0, 0, 0, 0, 0, 1)));
    CHECK(f.activate(0, squire, 2, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.name(squire) == "Moonlit Squire");
}

void test_transformed_leaves(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int squire = f.field(0, "Moonlit Squire");
    CHECK(engine_detail::transform_permanent(f.b, squire));
    resolve_pending(f.b);
    // Off the battlefield it is the whole card, front face up (rule 712.8a).
    CHECK(f.cast("Driftback", pool_of(0, 1, 0, 0, 0, 1), {at(squire)}));
    const auto& hand = f.b.players[0].hand;
    const auto found = std::find_if(hand.begin(), hand.end(),
                                    [](const auto& each) { return each.source->card_name == "Moonlit Squire"; });
    CHECK(found != hand.end());
    // Cast again, it enters front face up.
    if (found != hand.end()) {
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {0, play_action{found->id}}));
        resolve_pending(f.b);
        const int again = f.first(0, "Moonlit Squire");
        CHECK(again > 0 && !f.transformed(again));
    }
    // Dying transformed: the card in the graveyard is the front.
    const int other = f.field(0, "Moonlit Squire");
    CHECK(engine_detail::transform_permanent(f.b, other));
    resolve_pending(f.b);
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(other)}));
    CHECK(f.power(other) == 4);   // 4/4: it survives 3
    if (auto* object = find_permanent(f.b, other)) object->damage_marked = 4;
    check_state_based_actions(f.b);
    const auto& graveyard = f.b.players[0].graveyard;
    CHECK(std::any_of(graveyard.begin(), graveyard.end(),
                      [](const auto& each) { return each.source->card_name == "Moonlit Squire"; }));
    CHECK(std::none_of(graveyard.begin(), graveyard.end(),
                       [](const auto& each) { return each.source->card_name == "Silver Howler"; }));
}

void test_modal_double_faced(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    // Only a modal double-faced card is cast as its back face.
    CHECK(f.cast_back(0, "Moonlit Squire", pool_of(5, 0, 0, 0, 0, 0)) == 0);
    CHECK(f.cast_back(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 5, 0)) == 0);
    f.b.players[0].hand.clear();
    // The back face's cost: {3}{U}{U}, not {1}{U}.
    CHECK(f.cast_back(0, "Twinned Envoy", pool_of(0, 1, 0, 0, 0, 1)) == 0);
    f.b.players[0].hand.clear();
    const int spell = f.cast_back(0, "Twinned Envoy", pool_of(0, 2, 0, 0, 0, 3));
    CHECK(spell > 0);
    if (spell > 0) {
        const auto& entry = f.b.priority.stack.back();
        CHECK(entry.back_face && entry.source->card_name == "Envoy Ascendant");
        CHECK(card_filter_subject(entry.source, 0).mana_value == 5);
    }
    resolve_pending(f.b);
    const int envoy = f.first(0, "Envoy Ascendant");
    CHECK(envoy > 0 && f.transformed(envoy));
    CHECK(f.mana_value(envoy) == 5);
    CHECK(f.has(envoy, keyword::flying));
    // "Prevent all damage that would be dealt to this creature."
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(envoy)}));
    CHECK(find_permanent(f.b, envoy) && find_permanent(f.b, envoy)->damage_marked == 0);
    // Its front can transform into it too, and it can turn back (the release notes' rule change).
    CHECK(engine_detail::transform_permanent(f.b, envoy) && f.name(envoy) == "Twinned Envoy");
    CHECK(f.mana_value(envoy) == 2);
    // Cast normally, it is its front.
    CHECK(f.cast("Twinned Envoy", pool_of(0, 1, 0, 0, 0, 1)));
    const auto& field = f.b.players[0].battlefield;
    CHECK(std::count_if(field.begin(), field.end(),
                        [](const auto& each) { return each.source->card_name == "Twinned Envoy"; }) == 2);
    const int front = field.back().id;
    CHECK(f.activate(0, front, 1, pool_of(0, 0, 0, 0, 0, 3)));
    resolve_pending(f.b);
    CHECK(f.name(front) == "Envoy Ascendant");
    // Adventure and back face together: refused.
    const int index = put_in_hand(f.b, 0, f.get("Twinned Envoy"));
    cost_choice both = back_face();
    both.adventure = true;
    f.b.players[0].mana = pool_of(0, 2, 0, 0, 0, 3);
    CHECK(!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, both}}));
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_faces SET face_colors = NULL WHERE card_id = 182", "a transforming back face without colors"},
        {"UPDATE card_faces SET face_colors = 'U' WHERE card_id = 184", "an MDFC back face with a color indicator"},
        {"UPDATE cards SET mana_cost = '{3}' WHERE id = 183", "a transforming back face with a mana cost"},
        {"UPDATE cards SET mana_cost = '' WHERE id = 185", "an MDFC back face without a mana cost"},
        {"UPDATE card_types SET type = 'Instant' WHERE card_id = 183", "a back face that isn't a permanent"},
        {"UPDATE card_types SET type = 'Sorcery' WHERE card_id = 182", "a front that isn't a permanent"},
        {"UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 182", "enters_prepared on a transforming card"},
        {"INSERT INTO card_subtypes VALUES (183, 'Adventure')", "a back face with the subtype Adventure"},
        {"UPDATE card_effects SET action = 'transform', amount = 0, counter_kind = NULL WHERE card_id = 143",
         "transform on a single-faced card"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 182", "transform with a chosen target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 182", "transform with an amount"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 183", "transforms about another"},
        {"UPDATE card_triggers SET event = 'transforms' WHERE card_id = 143",
         "transforms on a single-faced card"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 185",
         "prevent_damage_to_self on others"},
    };
    expect_rejected_rows(cases, "transform rows");
}
}

void run_transform_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Transform\n";
    test_transform(deck, all);
    test_transform_once(deck, all);
    test_transformed_leaves(deck, all);
    test_modal_double_faced(deck, all);
    test_rejected_rows();
}
