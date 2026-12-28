// Engine tests for Stage 7 part 6 (lane V): choices made as a permanent enters (rule 614.12), with
// original fixture cards 620-639 (cards.sql). A player (protection from the chosen player), a card
// name (abilities that can't be activated or cost more, spells that cost more) and a basic land
// type ("this land is the chosen type").
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "triggers.h"
#include "protection.h"
#include "static_abilities.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    // `player` casts `name` (it's their main phase) and it resolves.
    bool cast_for(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets) {
        engine_detail::grant_priority(b, player);
        if (!start(player, name, pool, std::move(targets))) return false;
        resolve_pending(b);
        return true;
    }
    // Passes priority until player 0 has an entry choice to make.
    std::optional<zone_replacement_choice> until_entry_choice() {
        for (int i = 0; i < 6; ++i) {
            if (auto choice = zone_choice_for(b, 0); choice && choice->kind == zone_choice_kind::entry_choice) return choice;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
    // The option index of this name (or player, as "Player N"); -1 if it isn't listed.
    static int option_named(const zone_replacement_choice& choice, const std::string& name) {
        for (std::size_t i = 0; i < choice.options.size(); ++i)
            if (choice.options[i].source_name == name) return static_cast<int>(i);
        return -1;
    }
    // Casts `name` for player 0 and chooses the option named `pick` as it enters; its object ID.
    int enter_choosing(const std::string& name, const mana_pool& pool, const std::string& pick) {
        if (!start(0, name, pool)) return 0;
        const auto choice = until_entry_choice();
        if (!choice) return 0;
        const int index = option_named(*choice, pick);
        if (index < 0 || !choose_zone_replacement(b, 0, choice->id, index)) return 0;
        resolve_pending(b);
        return first(0, name);
    }
};

void test_choose_player(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: as this enters, choose a player\n";
    fixture f(deck, all);
    const int theirs = f.field(1, "Grizzly Bear");
    const int mine = f.field(0, "Grizzly Bear");
    CHECK(f.start(0, "Chosen Warden", pool_of(1, 0, 0, 0, 0, 1)));
    const auto choice = f.until_entry_choice();
    CHECK(choice && choice->entry_kind == entry_choice_kind::player && choice->options.size() == 2);
    // A choice must be made: no "none", and no option past the list.
    CHECK(choice && !choose_zone_replacement(f.b, 0, choice->id, 2));
    CHECK(choice && !choose_zone_replacement(f.b, 1, choice->id, 1));
    // The legal actions list both players.
    int listed = 0;
    for (const auto& action : legal_game_actions(f.b, 0))
        if (std::holds_alternative<replacement_action>(action.payload)) ++listed;
    CHECK(listed == 2);
    CHECK(choice && choose_zone_replacement(f.b, 0, choice->id, fixture::option_named(*choice, "Player 1")));
    resolve_pending(f.b);
    const int warden = f.first(0, "Chosen Warden");
    CHECK(warden && f.object(warden)->chosen_player == 1);
    CHECK(has_protection_from(f.b, *f.object(warden), permanent_qualities(f.b, *f.object(theirs))));
    CHECK(!has_protection_from(f.b, *f.object(warden), permanent_qualities(f.b, *f.object(mine))));
    // A new object chooses again: put onto the battlefield from the graveyard, choosing yourself.
    CHECK(engine_detail::request_card_move(f.b, warden, {zone::graveyard}));
    const int card = f.b.players[0].graveyard.back().id;
    CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
    const auto again = zone_choice_for(f.b, 0);
    CHECK(again && again->kind == zone_choice_kind::entry_choice);
    CHECK(again && choose_zone_replacement(f.b, 0, again->id, fixture::option_named(*again, "Player 0")));
    const int back = f.first(0, "Chosen Warden");
    CHECK(back && f.object(back)->chosen_player == 0);
    CHECK(!has_protection_from(f.b, *f.object(back), permanent_qualities(f.b, *f.object(theirs))));
    CHECK(has_protection_from(f.b, *f.object(back), permanent_qualities(f.b, *f.object(mine))));
    // Put onto the battlefield by a test (no choice): protection from no one.
    fixture g(deck, all);
    const int bare = g.field(0, "Chosen Warden");
    const int bear = g.field(1, "Grizzly Bear");
    CHECK(!has_protection_from(g.b, *g.object(bare), permanent_qualities(g.b, *g.object(bear))));
}

void test_choose_card_name(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: as this enters, choose a card name\n";
    {   // Name Lock: "choose a nonland card name"; abilities of sources with it can't be activated.
        fixture f(deck, all);
        const int ring = f.field(1, "Sol Ring");
        const int my_ring = f.field(0, "Sol Ring");
        f.field(1, "Forest");
        CHECK(f.start(0, "Name Lock", pool_of(0, 0, 0, 0, 0, 1)));
        const auto choice = f.until_entry_choice();
        CHECK(choice && choice->entry_kind == entry_choice_kind::card_name);
        // Card names in the game: Sol Ring is one, a land (Forest) and a card not in the game aren't.
        CHECK(choice && fixture::option_named(*choice, "Sol Ring") >= 0);
        CHECK(choice && fixture::option_named(*choice, "Forest") < 0);
        CHECK(choice && fixture::option_named(*choice, "Toll Keeper") < 0);
        CHECK(choice && std::is_sorted(choice->options.begin(), choice->options.end(),
                                       [](const auto& x, const auto& y) { return x.source_name < y.source_name; }));
        CHECK(choice && choose_zone_replacement(f.b, 0, choice->id, fixture::option_named(*choice, "Sol Ring")));
        resolve_pending(f.b);
        const int lock = f.first(0, "Name Lock");
        CHECK(lock && f.object(lock)->chosen_name == "Sol Ring");
        CHECK(activation_forbidden(f.b, "Sol Ring") && !activation_forbidden(f.b, "Grizzly Bear"));
        CHECK(!tap_for_mana(f.b, 0, f.index_of(0, my_ring)));   // its controller's too: a mana ability
        engine_detail::grant_priority(f.b, 1);
        CHECK(!tap_for_mana(f.b, 1, f.index_of(1, ring)));
        // Once the lock leaves, it works again.
        CHECK(engine_detail::request_card_move(f.b, lock, {zone::graveyard}));
        engine_detail::grant_priority(f.b, 0);
        CHECK(tap_for_mana(f.b, 0, f.index_of(0, my_ring)) && f.b.players[0].mana.colorless == 2);
    }
    {   // Toll Keeper: looks at the opponent's hand, then names any card (a land too).
        fixture f(deck, all);
        set_hand(f.b, 1, {f.get("Lightning Bolt"), f.get("Forest")});
        const int ring = f.field(1, "Sol Ring");
        CHECK(f.start(0, "Toll Keeper", pool_of(1, 0, 0, 0, 0, 2)));
        const auto choice = f.until_entry_choice();
        CHECK(choice && fixture::option_named(*choice, "Forest") >= 0);
        CHECK(choice && choose_zone_replacement(f.b, 0, choice->id, fixture::option_named(*choice, "Lightning Bolt")));
        resolve_pending(f.b);
        CHECK(f.b.players[1].hand_seen_by_opponent.size() == 2);
        const auto& bolt = f.b.players[1].hand.front().source.get();
        CHECK(adjusted_spell_cost(f.b, 1, bolt, bolt.cost).mana_value() == 2);   // their Bolt costs {1} more
        CHECK(adjusted_spell_cost(f.b, 0, bolt, bolt.cost).mana_value() == 1);   // not yours
        // An ability of a source with another name costs the same.
        const auto& ring_ability = f.object(ring)->source->activated_abilities;
        CHECK(ring_ability.empty() || activation_mana_cost(f.b, 1, ring_ability.front(), f.object(ring)).mana_value() ==
                                          ring_ability.front().mana.mana_value());
    }
    {   // Toll Keeper naming a source with an activated ability: it costs {1} more; mana abilities don't.
        fixture f(deck, all);
        const int keeper = f.field(0, "Toll Keeper");
        f.b.players[0].battlefield[f.index_of(0, keeper)].chosen_name = "Name Lock";
        CHECK(ability_cost_increase(f.b, "Name Lock") == 1 && ability_cost_increase(f.b, "Sol Ring") == 0);
        activated_ability ability;
        ability.mana = parse_mana_cost("{2}");
        const card lock = f.get("Name Lock");
        CHECK(activation_mana_cost(f.b, 0, ability, nullptr, &lock).mana_value() == 3);
    }
}

void test_choose_land_type(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: as this land enters, choose a basic land type\n";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get("Shifting Ground"));
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
    const auto choice = zone_choice_for(f.b, 0);
    CHECK(choice && choice->kind == zone_choice_kind::entry_choice &&
          choice->entry_kind == entry_choice_kind::basic_land_type && choice->options.size() == 5);
    CHECK(choice && choose_zone_replacement(f.b, 0, choice->id, fixture::option_named(*choice, "Island")));
    const int land = f.first(0, "Shifting Ground");
    CHECK(land && current_has_subtype(f.b, *f.object(land), "Island"));
    CHECK(!current_has_subtype(f.b, *f.object(land), "Forest"));
    CHECK(tap_for_mana(f.b, 0, f.index_of(0, land)) && f.b.players[0].mana.blue == 1);   // rule 305.6
}

void test_mill_to_battlefield(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: mill, then put a creature card from among them onto the battlefield\n";
    fixture f(deck, all);
    f.b.players[0].library.clear();
    for (int i = 0; i < 3; ++i) put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    CHECK(f.start(0, "Grave Harvest", pool_of(0, 0, 0, 0, 1, 3)));
    for (int i = 0; i < 4 && !library_look_for(f.b, 0); ++i) pass_pair(f.b);
    const auto look = library_look_for(f.b, 0);
    CHECK(look && look->cards.size() == 4 && look->must_take == 1 && look->spec.take_to_battlefield);
    library_look_choice choice;
    if (look)
        for (const auto& each : look->cards)
            (each.name == "Grizzly Bear" ? choice.hand : choice.graveyard).push_back(each.object_id);
    // A Lightning Bolt can't be put onto the battlefield.
    library_look_choice wrong;
    if (look)
        for (const auto& each : look->cards)
            (each.name == "Grizzly Bear" ? wrong.graveyard : wrong.hand).push_back(each.object_id);
    wrong.hand.resize(1);
    CHECK(look && !choose_library_look(f.b, 0, look->request_id, wrong));
    CHECK(look && choose_library_look(f.b, 0, look->request_id, choice));
    resolve_pending(f.b);
    CHECK(f.first(0, "Grizzly Bear") != 0 && f.b.players[0].library.size() == 1);
    CHECK(std::count_if(f.b.players[0].graveyard.begin(), f.b.players[0].graveyard.end(), [](const card_instance& each) {
              return each.source->card_name == "Lightning Bolt";
          }) == 3);
}

void test_once_each_turn_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: a creature you control is dealt damage, only once each turn\n";
    fixture f(deck, all);
    const int sentry = f.field(0, "Watchful Sentry");
    const int bear = f.field(0, "Grizzly Bear");
    const auto bolt_at = [&](int id) {
        engine_detail::grant_priority(f.b, 1);
        const int bolt = f.b.players[1].hand[put_in_hand(f.b, 1, f.get("Lightning Bolt"))].id;
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
        target t;
        t.permanent_id = id;
        CHECK(apply_game_action(f.b, {1, play_action{bolt, {t}}}));
        CHECK(pass_pair(f.b));
    };
    bolt_at(sentry);
    CHECK(trigger_choice_player(f.b) == 0);
    target opponent;
    opponent.player_index = 1;
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {opponent}}}));
    for (int i = 0; i < 4 && !optional_choice_for(f.b, 0); ++i) pass_pair(f.b);
    const auto may = optional_choice_for(f.b, 0);
    CHECK(may && apply_game_action(f.b, {0, optional_action{may->request_id, true}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 17);
    // Another creature of yours is dealt damage the same turn: no trigger.
    bolt_at(bear);
    CHECK(trigger_choice_player(f.b) < 0 && !find_permanent(f.b, bear) && f.b.players[1].life == 17);
}

void test_proliferate(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: proliferate\n";
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    const int plain = f.field(0, "Sol Ring");
    find_permanent(f.b, mine)->counters["+1/+1"] = 1;
    find_permanent(f.b, mine)->counters["charge"] = 2;
    find_permanent(f.b, theirs)->counters["+1/+1"] = 1;
    f.b.players[1].poison = 2;
    f.b.players[0].poison = 1;
    f.b.players[0].energy = 3;
    CHECK(f.start(0, "Spread the Growth", pool_of(0, 0, 0, 0, 1, 1)));
    for (int i = 0; i < 4 && !optional_choice_for(f.b, 0); ++i) pass_pair(f.b);
    // You have both poison and energy counters: one of each, or none.
    const auto both = optional_choice_for(f.b, 0);
    CHECK(both && choose_optional(f.b, 0, both->request_id, true));
    // Then the opponent, who has poison counters.
    const auto other = optional_choice_for(f.b, 0);
    CHECK(other && choose_optional(f.b, 0, other->request_id, true));
    const auto choice = permanent_choice_for(f.b, 0);
    CHECK(choice && choice->purpose == permanent_choice_purpose::proliferate && choice->min == 0 &&
          choice->options.size() == 2);
    CHECK(choice && !choose_permanents(f.b, 0, choice->request_id, {plain}));   // no counters on it
    CHECK(choice && choose_permanents(f.b, 0, choice->request_id, {mine}));
    resolve_pending(f.b);
    const permanent* bear = find_permanent(f.b, mine);
    CHECK(bear && bear->counter_count("+1/+1") == 2 && bear->counter_count("charge") == 3);
    CHECK(find_permanent(f.b, theirs)->counter_count("+1/+1") == 1);
    CHECK(f.b.players[1].poison == 3 && f.b.players[0].poison == 2 && f.b.players[0].energy == 4);
    // With nothing to choose, it just resolves.
    fixture g(deck, all);
    CHECK(g.cast("Spread the Growth", pool_of(0, 0, 0, 0, 1, 1)) && !permanent_choice_for(g.b, 0));
}

void test_day_and_night(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: day and night\n";
    fixture f(deck, all);
    CHECK(f.b.time_of_day == Battle::day_night::neither);
    const int prowler = f.field(0, "Dusk Prowler");
    check_state_based_actions(f.b);
    CHECK(f.b.time_of_day == Battle::day_night::day);
    // Player 0 casts no spells this turn: it becomes night as player 1's turn begins.
    f.next_upkeep_of(1);
    const permanent* wolf = find_permanent(f.b, prowler);
    CHECK(f.b.time_of_day == Battle::day_night::night && wolf && wolf->transformed &&
          wolf->source->card_name == "Midnight Prowler" && current_power(f.b, *wolf) == 4);
    // A daybound permanent enters transformed while it's night.
    const int second = put_in_hand(f.b, 1, f.get("Dusk Prowler"));
    const int moved = f.b.players[1].hand[second].id;
    engine_detail::move_card(f.b, moved, zone_destination{zone::battlefield});
    const permanent* entered = f.b.players[1].battlefield.empty() ? nullptr : &f.b.players[1].battlefield.back();
    CHECK(entered && entered->transformed && entered->source->card_name == "Midnight Prowler");
    // Player 1 casts one spell: still night.
    advance_to(f.b, turn_step::main1);
    target face;
    face.player_index = 0;
    CHECK(f.cast_for(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {face}));
    f.next_upkeep_of(0);
    CHECK(f.b.time_of_day == Battle::day_night::night);
    // Player 0 casts two: it becomes day, and the nightbound permanents transform back.
    advance_to(f.b, turn_step::main1);
    target other;
    other.player_index = 1;
    CHECK(f.cast_for(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {other}) &&
          f.cast_for(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {other}));
    f.next_upkeep_of(1);
    wolf = find_permanent(f.b, prowler);
    CHECK(f.b.time_of_day == Battle::day_night::day && wolf && !wolf->transformed &&
          wolf->source->card_name == "Dusk Prowler");
}

void test_hideaway(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane V: hideaway\n";
    fixture f(deck, all);
    f.b.players[0].library.clear();
    for (int i = 0; i < 6; ++i) put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    const int index = put_in_hand(f.b, 0, f.get("Hidden Grotto"));
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
    const int grotto = f.b.players[0].battlefield.back().id;
    for (int i = 0; i < 4 && !library_look_for(f.b, 0); ++i) {
        if (trigger_choice_player(f.b) == 0) CHECK(choose_trigger(f.b, 0, 0));
        else pass_pair(f.b);
    }
    const auto look = library_look_for(f.b, 0);
    CHECK(look && look->cards.size() == 3 && look->spec.hideaway && look->must_take == 1);
    library_look_choice choice;
    if (look)
        for (const auto& each : look->cards)
            (each.name == "Grizzly Bear" ? choice.hand : choice.bottom).push_back(each.object_id);
    CHECK(look && choose_library_look(f.b, 0, look->request_id, choice));
    resolve_pending(f.b);
    const auto hidden = std::find_if(f.b.exile.begin(), f.b.exile.end(),
                                     [](const card_instance& each) { return each.source->card_name == "Grizzly Bear"; });
    CHECK(hidden != f.b.exile.end() && hidden->face_down && find_permanent(f.b, grotto)->hidden_cards.size() == 1);
    CHECK(f.b.players[0].library.size() == 8 && f.b.players[0].library.back().source->card_name == "Forest");
    // No library has five or fewer cards: nothing is cast.
    f.b.players[1].library.resize(6);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{grotto, 1, {}, {}}}));
    resolve_pending(f.b);
    CHECK(!optional_choice_for(f.b, 0) && f.first(0, "Grizzly Bear") == 0);
    // Five cards: it may be cast without paying its mana cost.
    find_permanent(f.b, grotto)->tapped = false;
    f.b.players[1].library.resize(5);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{grotto, 1, {}, {}}}));
    for (int i = 0; i < 4 && !optional_choice_for(f.b, 0); ++i) pass_pair(f.b);
    const auto may = optional_choice_for(f.b, 0);
    const auto options = may ? temporary_cast_options(f.b, 0, may->cast_object_id) : std::vector<temporary_cast_permission>{};
    CHECK(options.size() == 1 && options.front().alternate_cost && options.front().alternate_cost->mana_value() == 0);   // without paying its mana cost
    CHECK(!options.empty() &&
          apply_game_action(f.b, {0, permitted_cast_action{may->cast_object_id, options.front().id, {}, std::nullopt, {}}}));
    resolve_pending(f.b);
    CHECK(f.first(0, "Grizzly Bear") != 0);
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_entry_choices SET kind = 'card_name' WHERE card_id = 620", "protection from a chosen name"},
        {"UPDATE card_entry_choices SET kind = 'player' WHERE card_id = 623", "a chosen player's land type"},
        {"UPDATE card_entry_choices SET kind = 'basic_land_type' WHERE card_id = 621", "a land type to lock"},
        {"UPDATE card_entry_choices SET name_filter = 'nonland' WHERE card_id = 620", "a name filter on a player"},
        {"UPDATE card_entry_choices SET name_filter = 'creature you_control' WHERE card_id = 621", "a controller in a name"},
        {"UPDATE card_entry_choices SET look_opponent_hand = 1 WHERE card_id = 623", "looking at a hand for a land type"},
        {"UPDATE card_entry_choices SET card_id = 5 WHERE card_id = 620", "an instant that chooses as it enters"},
        {"DELETE FROM card_entry_choices WHERE card_id = 621", "a lock with no name"},
        {"UPDATE card_static_abilities SET chosen_name = 0 WHERE card_id = 622 AND position = 2", "a cost increase for any name"},
        {"UPDATE card_static_abilities SET chosen_name = 1 WHERE card_id = 620", "a chosen name on protection"},
        {"UPDATE card_static_abilities SET condition = 'your_turn' WHERE card_id = 621", "a lock only on your turn"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 620", "chosen protection for others"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'land' WHERE card_id = 623", "every land the chosen type"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 622 AND position = 2", "an increase of nothing"},
        {"UPDATE card_effects SET look_filter = 'instant' WHERE card_id = 624", "an instant onto the battlefield"},
        {"UPDATE card_effects SET look_filter = NULL WHERE card_id = 624", "any card onto the battlefield"},
        {"UPDATE card_triggers SET granted = 1 WHERE card_id = 625", "a granted once-each-turn trigger"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 626", "proliferate with an amount"},
        {"INSERT INTO card_keywords VALUES (625, 'daybound')", "daybound on a card that doesn't transform"},
        {"DELETE FROM card_keywords WHERE card_id = 628", "daybound with a back face that isn't nightbound"},
        {"UPDATE card_effects SET look_take = 2 WHERE card_id = 629 AND event = 'triggered'", "hideaway of two cards"},
        {"UPDATE card_effects SET look_rest = 'bottom' WHERE card_id = 629 AND event = 'triggered'", "play_hidden without hideaway"},
        {"UPDATE card_effects SET optional = 0 WHERE card_id = 629 AND event = 'activated'", "play_hidden that isn't a may"},
        {"UPDATE card_effects SET condition_count = 0 WHERE card_id = 629 AND event = 'activated'",
         "library_at_most without a count"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 626", "proliferate for a target player"},
    };
    expect_rejected_rows(rows, "lane V entry choice rows");
}
}

void run_entry_choice_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_choose_player(deck, all);
    test_choose_card_name(deck, all);
    test_choose_land_type(deck, all);
    test_mill_to_battlefield(deck, all);
    test_once_each_turn_trigger(deck, all);
    test_proliferate(deck, all);
    test_day_and_night(deck, all);
    test_hideaway(deck, all);
    test_rejected_rows();
}
