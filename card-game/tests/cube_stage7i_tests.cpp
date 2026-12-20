// Behaviour tests for the Stage 7 part 3 (lane F) cube cards: combat restrictions and attack
// triggers. Troll of Khazad-dûm, Questing Beast, Gut, True Soul Zealot, Adeline, Resplendent
// Cathar and Coveted Jewel.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7i_cards_with_tests = {
    "Troll of Khazad-dûm", "Questing Beast", "Gut, True Soul Zealot", "Adeline, Resplendent Cathar",
    "Coveted Jewel"};

namespace {
constexpr color_mask black = static_cast<color_mask>(card_color::black);
constexpr color_mask white = static_cast<color_mask>(card_color::white);


struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // On to `player`'s declare attackers step (this turn's if it is theirs and not past it).
    void to_attack(int player) {
        if (b.active_player != player || b.step > turn_step::declare_attackers) next_upkeep_of(player);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int player, const std::vector<int>& ids, const std::vector<int>& planeswalkers = {}) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(player, id));
        return declare_attackers(b, indexes, planeswalkers);
    }
    // Blocks by object IDs: {blocker, attacker} pairs.
    bool blocks(const std::vector<std::pair<int, int>>& pairs) {
        std::vector<block> chosen;
        for (const auto& [blocker, attacker] : pairs) chosen.push_back({index_of(1 - b.active_player, blocker), attacker});
        return declare_blockers(b, chosen);
    }
    bool answer(int player, bool yes) {
        const auto view = optional_choice_for(b, player);
        return view && choose_optional(b, player, view->request_id, yes);
    }
    std::vector<int> sacrifice_options(int player) const {
        std::vector<int> ids;
        if (const auto view = permanent_choice_for(b, player))
            for (const auto& option : view->options) ids.push_back(option.object_id);
        return ids;
    }
    bool pick(int player, const std::vector<int>& ids) {
        const auto view = permanent_choice_for(b, player);
        return view && choose_permanents(b, player, view->request_id, ids);
    }
    std::vector<const permanent*> named(int player, const std::string& name) const {
        std::vector<const permanent*> found;
        for (const auto& object : b.players[player].battlefield)
            if (object.source->card_name == name) found.push_back(&object);
        return found;
    }
    int planeswalker(int player, const std::string& name, int loyalty) {
        const int id = field(player, name);
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        return id;
    }
    // A permanent as a positional target (choose_trigger takes positions).
    target at(int id) const {
        for (int player = 0; player < 2; ++player) {
            const int index = index_of(player, id);
            if (index >= 0) return target{player, index};
        }
        return {};
    }
    // Triggered abilities waiting to be put on the stack, or already there.
    std::size_t waiting() const { return b.priority.pending.size() + b.priority.stack.size(); }
    int loyalty(int id) const { return find_permanent(b, id) ? find_permanent(b, id)->counter_count("loyalty") : -1; }
    void pump(int id, int power, int toughness) {
        continuous_effect effect;
        effect.target_id = id;
        effect.change.operation = continuous_operation::adjust_stats;
        effect.change.stats = {power, toughness};
        CHECK(add_continuous_effect(b, effect));
    }
};

void test_troll(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Troll of Khazad-dûm";
    {   // Can't be blocked except by three or more creatures.
        fixture f(deck, all);
        const int troll = f.field(0, name);
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        const int c = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        report(f.attack(0, {troll}), name, "attacks");
        pass_pair(f.b);
        report(!f.blocks({{a, troll}}), name, "one blocker isn't enough");
        report(!f.blocks({{a, troll}, {b2, troll}}), name, "two blockers aren't enough");
        report(f.blocks({{a, troll}, {b2, troll}, {c, troll}}), name, "three creatures can block it");
    }
    {   // Unblocked, it deals 6.
        fixture f(deck, all);
        const int troll = f.field(0, name);
        f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {troll}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].life == 14, name, "a 6/5");
    }
    {   // Swampcycling {1}.
        fixture f(deck, all);
        auto& library = f.b.players[0].library;
        const auto bury = [&](const std::string& card_name) {
            auto object = engine_detail::make_card_instance(f.b, 0, f.get(card_name));
            const int id = object.id;
            library.insert(library.begin() + static_cast<std::ptrdiff_t>(library.size() / 2), std::move(object));
            return id;
        };
        const int swamp = bury("Sablemere Hollow");
        const int forest = bury("Forest");
        const int index = put_in_hand(f.b, 0, f.get(name));
        const int id = f.b.players[0].hand[index].id;
        report(!activate_ability(f.b, 0, id, 1), name, "swampcycling costs {1}");
        f.b.players[0].mana.colorless = 1;
        report(activate_ability(f.b, 0, id, 1), name, "swampcycle for {1}");
        report(f.in_zone(f.b.players[0].graveyard, name), name, "discarded as a cost");
        resolve_pending(f.b);
        const auto view = library_search_for(f.b, 0);
        const auto offered = [&](int wanted) {
            return view && std::any_of(view->options.begin(), view->options.end(),
                                       [&](const auto& option) { return option.object_id == wanted; });
        };
        report(offered(swamp) && !offered(forest), name, "only a Swamp card");
        if (view) CHECK(choose_library_card(f.b, 0, view->request_id, swamp));
        report(f.in_zone(f.b.players[0].hand, "Sablemere Hollow"), name, "the Swamp goes to hand");
    }
}

void test_questing_beast(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Questing Beast";
    {   // Haste and vigilance; creatures with power 2 or less can't block it.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        find_permanent(f.b, beast)->summoning_sick = true;
        const int bear = f.field(1, "Grizzly Bear");
        const int boar = f.field(1, "Dawn Herald");
        f.to_attack(0);
        report(f.attack(0, {beast}), name, "haste: attacks the turn it arrives");
        report(!find_permanent(f.b, beast)->tapped, name, "vigilance: it doesn't tap");
        pass_pair(f.b);
        report(!f.blocks({{bear, beast}}), name, "a power-2 creature can't block it");
        report(f.blocks({{boar, beast}}), name, "a power-3 creature can");
    }
    {   // Deathtouch: a 3/7 blocker dies to 4 damage.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        const int boar = f.field(1, "Dawn Herald");
        f.pump(boar, 0, 5);
        f.to_attack(0);
        CHECK(f.attack(0, {beast}));
        pass_pair(f.b);
        CHECK(f.blocks({{boar, beast}}));
        advance_to(f.b, turn_step::end_combat);
        report(!find_permanent(f.b, boar) && find_permanent(f.b, beast), name, "deathtouch kills the blocker");
    }
    {   // Combat damage your creatures would deal can't be prevented; the opponent's still can.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        const int mine = f.field(0, "Dawn Herald");
        const int theirs = f.field(1, "Dawn Herald");
        report(f.cast("Cease the March", pool_of(0, 0, 0, 0, 1, 1)), name, "prevent all combat damage this turn");
        f.to_attack(0);
        CHECK(f.attack(0, {beast, mine}));
        pass_pair(f.b);
        CHECK(f.blocks({{theirs, mine}}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].life == 16, name, "its own damage can't be prevented");
        report(!find_permanent(f.b, theirs), name, "nor another creature's you control");
        report(find_permanent(f.b, mine) && find_permanent(f.b, mine)->damage_marked == 0, name,
               "the opponent's creature's damage is still prevented");
    }
    {   // Combat damage to an opponent: that much damage to target planeswalker that player controls.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        const int walker = f.planeswalker(1, "The Wandering Emperor", 10);
        const int own = f.planeswalker(0, "The Wandering Emperor", 10);
        f.to_attack(0);
        CHECK(f.attack(0, {beast}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        for (int i = 0; i < 10 && f.b.step != turn_step::end_combat && f.waiting() == 0; ++i) advance_one(f.b);
        report(f.b.players[1].life == 16 && f.b.priority.pending.size() == 1, name, "4 damage to the opponent triggers");
        f.pump(beast, 3, 0);   // "that much": the damage dealt, not its power now
        report(trigger_choice_player(f.b) == 0 && !choose_trigger(f.b, 0, 0, {f.at(own)}), name,
               "only a planeswalker that player controls");
        report(choose_trigger(f.b, 0, 0, {f.at(walker)}), name, "targets their planeswalker");
        resolve_pending(f.b);
        report(f.loyalty(walker) == 6 && f.loyalty(own) == 10, name, "it deals that much damage to it");
    }
    {   // A bigger hit: 6 combat damage, so 6 to the planeswalker.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        const int walker = f.planeswalker(1, "The Wandering Emperor", 10);
        f.to_attack(0);
        CHECK(f.attack(0, {beast}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        f.pump(beast, 2, 0);
        for (int i = 0; i < 10 && f.b.step != turn_step::end_combat && f.waiting() == 0; ++i) advance_one(f.b);
        CHECK(choose_trigger(f.b, 0, 0, {f.at(walker)}));
        resolve_pending(f.b);
        report(f.b.players[1].life == 14 && f.loyalty(walker) == 4, name, "the damage dealt, not a fixed 4");
    }
    {   // Damage to a planeswalker, or by another creature, doesn't trigger it.
        fixture f(deck, all);
        const int beast = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int walker = f.planeswalker(1, "The Wandering Emperor", 10);
        f.to_attack(0);
        CHECK(f.attack(0, {beast, bear}, {walker, 0}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.loyalty(walker) == 6 && f.b.players[1].life == 18 && f.waiting() == 0, name,
               "attacking the planeswalker, and another creature's damage, trigger nothing");
    }
}

void test_gut(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Gut, True Soul Zealot";
    {   // Whenever you attack: sacrifice another creature or an artifact for a 4/1 attacking Skeleton.
        fixture f(deck, all);
        const int gut = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int relic = f.field(0, "Ruin Ledger");
        f.field(0, "Sablemere Hollow");
        f.to_attack(0);
        CHECK(f.attack(0, {gut}));
        resolve_pending(f.b);
        report(f.answer(0, true), name, "you may sacrifice");
        const auto options = f.sacrifice_options(0);
        report(options.size() == 2 && std::count(options.begin(), options.end(), bear) == 1 &&
                   std::count(options.begin(), options.end(), relic) == 1,
               name, "another creature or an artifact: not Gut, not a land");
        CHECK(f.pick(0, {relic}));
        resolve_pending(f.b);
        const auto skeletons = f.named(0, "Skeleton");
        report(skeletons.size() == 1 && !find_permanent(f.b, relic) && find_permanent(f.b, bear), name,
               "the artifact is sacrificed for one Skeleton");
        if (skeletons.size() == 1) {
            const permanent& skeleton = *skeletons.front();
            report(skeleton.tapped && skeleton.attacking && current_power(f.b, skeleton) == 4 &&
                       current_toughness(f.b, skeleton) == 1 && current_has_keyword(f.b, skeleton, keyword::menace) &&
                       current_characteristics(f.b, skeleton).colors == black,
                   name, "a 4/1 black Skeleton with menace, tapped and attacking");
        }
        pass_pair(f.b);
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].life == 14, name, "Gut and the Skeleton deal 6");
    }
    {   // Gut needn't attack; declining sacrifices nothing.
        fixture f(deck, all);
        f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        resolve_pending(f.b);
        report(f.answer(0, false), name, "whenever you attack, even without Gut");
        resolve_pending(f.b);
        report(f.named(0, "Skeleton").empty() && find_permanent(f.b, bear), name, "declined: nothing happens");
    }
    {   // Nothing else to sacrifice: no Skeleton.
        fixture f(deck, all);
        const int gut = f.field(0, name);
        f.to_attack(0);
        CHECK(f.attack(0, {gut}));
        resolve_pending(f.b);
        CHECK(f.answer(0, true));
        resolve_pending(f.b);
        report(f.named(0, "Skeleton").empty() && find_permanent(f.b, gut), name,
               "\"if you do\": nothing sacrificed, no token");
    }
    {   // The opponent attacking doesn't trigger it.
        fixture f(deck, all);
        f.field(0, name);
        const int theirs = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {theirs}));
        report(f.waiting() == 0 && !optional_choice_for(f.b, 0), name, "only when you attack");
    }
}

void test_adeline(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Adeline, Resplendent Cathar";
    {   // Power: the number of creatures you control.
        fixture f(deck, all);
        const int adeline = f.field(0, name);
        report(f.power(adeline) == 1 && current_toughness(f.b, *find_permanent(f.b, adeline)) == 4, name,
               "alone: a 1/4");
        f.field(0, "Grizzly Bear");
        f.field(1, "Grizzly Bear");
        f.field(0, "Ruin Ledger");
        report(f.power(adeline) == 2, name, "counts only creatures you control");
    }
    {   // Whenever you attack: a 1/1 white Human, tapped and attacking; vigilance.
        fixture f(deck, all);
        const int adeline = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {adeline, bear}));
        report(!find_permanent(f.b, adeline)->tapped, name, "vigilance");
        resolve_pending(f.b);
        const auto humans = f.named(0, "White Human");
        report(humans.size() == 1 && humans.front()->tapped && humans.front()->attacking &&
                   current_power(f.b, *humans.front()) == 1 &&
                   current_characteristics(f.b, *humans.front()).colors == white,
               name, "one 1/1 white Human, tapped and attacking");
        report(f.power(adeline) == 3, name, "the token counts too");
        pass_pair(f.b);
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].life == 20 - 3 - 2 - 1, name, "all three deal damage");
    }
    {   // Only when you attack; Adeline herself needn't.
        fixture f(deck, all);
        f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        resolve_pending(f.b);
        report(f.named(0, "White Human").size() == 1, name, "another creature attacking is enough");
        f.to_attack(1);
        CHECK(f.attack(1, {theirs}));
        resolve_pending(f.b);
        report(f.named(0, "White Human").size() == 1 && f.named(1, "White Human").empty(), name,
               "the opponent attacking makes none");
    }
}

void test_coveted_jewel(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Coveted Jewel";
    {   // Enters: draw three. {T}: three mana of any one color.
        fixture f(deck, all);
        const auto before = f.b.players[0].hand.size();
        report(f.cast(name, pool_of(0, 0, 0, 0, 0, 6)), name, "cast for {6}");
        report(f.b.players[0].hand.size() == before + 3, name, "draws three as it enters");
        const int jewel = f.first(0, name);
        f.b.players[0].mana = {};
        report(activate_mana_ability(f.b, 0, jewel, 1, 2) && f.b.players[0].mana.black == 3 &&
                   f.b.players[0].mana.total() == 3,
               name, "three black mana");
        find_permanent(f.b, jewel)->tapped = false;
        f.b.players[0].mana = {};
        report(activate_mana_ability(f.b, 0, jewel, 1, 4) && f.b.players[0].mana.green == 3, name, "or three green");
    }
    {   // An opponent's unblocked attackers: they draw three and take it, untapped.
        fixture f(deck, all);
        const int jewel = f.field(0, name);
        const int bear = f.field(1, "Grizzly Bear");
        const int boar = f.field(1, "Dawn Herald");
        const int wall = f.field(0, "Tusked Charger");
        f.to_attack(1);
        find_permanent(f.b, jewel)->tapped = true;
        CHECK(f.attack(1, {bear, boar}));
        pass_pair(f.b);
        const auto before = f.b.players[1].hand.size();
        CHECK(f.blocks({{wall, boar}}));
        report(f.waiting() == 1, name, "one trigger for the attackers together");
        resolve_pending(f.b);
        const permanent* taken = find_permanent(f.b, jewel);
        report(f.b.players[1].hand.size() == before + 3, name, "that player draws three");
        report(taken && taken->controller == 1 && !taken->tapped, name, "and gains control of it, untapped");
    }
    {   // Every attacker blocked, attacking only a planeswalker, or its controller attacking: nothing.
        fixture f(deck, all);
        const int jewel = f.field(0, name);
        const int bear = f.field(1, "Grizzly Bear");
        const int wall = f.field(0, "Tusked Charger");
        f.to_attack(1);
        CHECK(f.attack(1, {bear}));
        pass_pair(f.b);
        CHECK(f.blocks({{wall, bear}}));
        report(f.waiting() == 0, name, "blocked: no trigger");
        const int walker = f.planeswalker(0, "The Wandering Emperor", 10);
        const int boar = f.field(1, "Dawn Herald");
        f.to_attack(1);
        CHECK(f.attack(1, {boar}, {walker}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        report(f.waiting() == 0, name, "attacking only a planeswalker: no trigger");
        advance_to(f.b, turn_step::end_combat);
        const int mine = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {mine}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        report(f.waiting() == 0 && find_permanent(f.b, jewel)->controller == 0, name,
               "its controller attacking: no trigger");
    }
}
}

void run_cube_stage7i_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 3 (lane F)\n";
    test_troll(deck, all);
    test_questing_beast(deck, all);
    test_gut(deck, all);
    test_adeline(deck, all);
    test_coveted_jewel(deck, all);
}
