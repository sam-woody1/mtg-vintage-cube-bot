// Simplifications that are gone: proliferating players is a choice, mana can be made while a spell or ability is being
// paid for, and a loop of mandatory actions is a draw.
#include "endless_loops.h"
#include "game_actions.h"
#include "move_builder.h"
#include "mtgo_support.h"

#include <functional>
#include <set>

using namespace mtgo;

namespace {
mana_step step(int object, int index, int option = 0) {
    mana_step result;
    result.object_id = object;
    result.ability_index = index;
    result.option = option;
    return result;
}

void test_proliferate(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "proliferate";
    for (const bool mine : {false, true})
        for (const bool theirs : {false, true}) {
            fixture f(deck, all);
            f.me.energy = 2;
            f.you.poison = 3;
            f.you.energy = 1;
            report(f.put(0, "Spread the Growth", pool_of(0, 0, 0, 0, 1, 1)) != 0, name, "cast");
            pass_pair(f.b);
            const auto first = optional_choice_for(f.b, 0);
            report(first && first->action.find("yourself") != std::string::npos, name, "asked about yourself");
            report(first && choose_optional(f.b, 0, first->request_id, mine), name, "answered");
            const auto second = optional_choice_for(f.b, 0);
            report(second && second->action.find("opponent") != std::string::npos, name, "asked about the opponent");
            report(second && choose_optional(f.b, 0, second->request_id, theirs), name, "answered");
            report(f.me.energy == (mine ? 3 : 2) && f.you.poison == (theirs ? 4 : 3) && f.you.energy == (theirs ? 2 : 1),
                   name, "only the chosen players get counters");
        }
}

void test_mana_while_casting(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "mana while casting";
    {   // Emry with two Lotus Petals: its cost is fixed at {U} while both are there.
        fixture f(deck, all);
        const int petal = f.field(0, "Lotus Petal");
        f.field(0, "Lotus Petal");
        const int emry = f.hold(0, "Emry, Lurker of the Loch");
        cost_choice paying;
        paying.mana = {step(petal, 1, 0)};   // white
        const std::string before = engine_detail::loop_state(f.b);
        report(!apply_game_action(f.b, {0, play_action{emry, {}, paying}}) && engine_detail::loop_state(f.b) == before && f.find(petal),
               name, "the wrong mana: nothing has happened");
        paying.mana = {step(petal, 1, 1)};
        const game_action action{0, play_action{emry, {}, paying}};
        const auto copy = parse_game_action(format_game_action(action));
        report(copy && format_game_action(*copy) == format_game_action(action), name, "written and read back");
        report(copy && apply_game_action(f.b, *copy), name, "cast for {U} made while casting");
        report(!f.find(petal) && f.b.priority.stack.size() == 1 && f.me.mana.total() == 0, name, "the Petal is gone");
        report(f.b.paying_player == -1, name, "done paying");
    }
    {   // A spell can target the creature that is then sacrificed for the mana to cast it.
        fixture f(deck, all);
        const int spawn = f.field(0, "Eldrazi Spawn"), other = f.field(1, "Grizzly Bear");
        const int bolt = f.hold(0, "Lightning Bolt"), ring = f.hold(0, "Sol Ring");
        cost_choice paying;
        paying.mana = {step(spawn, 1)};
        f.me.mana = pool_of(0, 0, 0, 1, 0, 0);
        Battle early = f.b;
        report(apply_game_action(early, {0, mana_action{spawn, 1}}) &&
                   !apply_game_action(early, {0, play_action{ring, {on(spawn)}}}), name, "not a target once it is gone");
        report(apply_game_action(f.b, {0, play_action{bolt, {on(spawn)}, paying}}), name, "targeted, then sacrificed");
        report(!f.find(spawn) && f.b.priority.stack.size() == 1 && f.me.mana.colorless == 1, name, "the spell is on the stack");
        f.resolve();
        report(f.b.priority.stack.empty() && f.find(other), name, "it does nothing: its target is gone");
    }
    {   // An ability of the permanent sacrificed for mana: it stays on the stack.
        fixture f(deck, all);
        const int bombardment = f.field(0, "Goblin Bombardment"), spawn = f.field(0, "Eldrazi Spawn");
        activation_payment paying;
        paying.choice.sacrifice_ids = {spawn};
        paying.choice.mana = {step(spawn, 1)};
        report(!apply_game_action(f.b, {0, activate_action{bombardment, 1, {on_player(1)}, paying}}) && f.find(spawn), name,
               "one creature can't be sacrificed for the cost and for mana");
    }
    {   // Lion's Eye Diamond: only as an instant, so never while casting.
        fixture f(deck, all);
        const int diamond = f.field(0, "Lion's Eye Diamond"), bolt = f.hold(0, "Lightning Bolt");
        cost_choice paying;
        paying.mana = {step(diamond, 1, 3)};
        report(!apply_game_action(f.b, {0, play_action{bolt, {on_player(1)}, paying}}) && f.find(diamond), name, "not Lion's Eye Diamond");
    }
    {   // Chromatic Star: the card is drawn only once the sorcery is on the stack.
        fixture f(deck, all);
        const int star = f.field(0, "Chromatic Star"), ritual = f.hold(0, "Dark Ritual");
        const auto hand = f.me.hand.size();
        cost_choice paying;
        paying.mana = {step(star, 1, 2)};
        f.me.mana = pool_of(0, 0, 0, 0, 0, 1);
        report(apply_game_action(f.b, {0, play_action{ritual, {}, paying}}), name, "Chromatic Star");
        report(f.b.priority.stack.size() == 2 && f.me.hand.size() == hand - 1, name, "its trigger is above the spell");
        f.resolve();
        report(f.me.hand.size() == hand && f.me.mana.black == 3, name, "both resolve");
    }
}

// Chooses the option that fits, if there is one.
bool choose(move_builder& build, const std::function<bool(const move_option&)>& fits) {
    if (build.finished()) return false;
    const auto& options = build.options();
    const auto found = std::find_if(options.begin(), options.end(), fits);
    if (found == options.end()) return false;
    build.choose(static_cast<std::size_t>(found - options.begin()));
    return true;
}
bool choose(move_builder& build, move_part part, int id, int number = 0) {
    return choose(build, [&](const move_option& each) { return each.part == part && each.id == id && each.number == number; });
}
bool offers(const move_builder& build, move_part part, int id) {
    return !build.finished() && std::any_of(build.options().begin(), build.options().end(), [&](const move_option& each) { return each.part == part && each.id == id; });
}

void test_building_moves(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "building moves";
    {   // Ten creatures attack and ten can block: 11^10 declarations, and any one of them can be built.
        fixture f(deck, all);
        std::vector<int> attackers, blockers;
        for (int i = 0; i < 10; ++i) { attackers.push_back(f.field(0, "Grizzly Bear")); blockers.push_back(f.field(1, "Grizzly Bear")); }
        report(f.attack(attackers), name, "ten attack");
        advance_to(f.b, turn_step::declare_blockers);
        move_builder build(f.b);
        std::vector<int> wanted;
        for (int i = 0; i < 10; ++i) wanted.push_back(i % 4 == 3 ? 0 : attackers[static_cast<std::size_t>((i * 7 + 3) % 10)]);
        for (std::size_t i = 0; i < 10; ++i) {
            report(!build.finished() && build.options().size() == 11, name, "each creature may block any attacker or nothing");
            report(choose(build, move_part::block, blockers[i], wanted[i]), name, "a block");
        }
        const auto* made = build.finished() ? std::get_if<block_action>(&build.action().payload) : nullptr;
        bool same = made && made->blocks.size() == 8;
        std::size_t at = 0;
        for (std::size_t i = 0; same && i < 10; ++i)
            if (wanted[i]) same = made->blocks[at].blocker_id == blockers[i] && made->blocks[at++].attacker_id == wanted[i];
        report(same && apply_game_action(f.b, build.action()), name, "the blocks chosen are declared");
    }
    {   // Three against three: 4^3 declarations, each once.
        fixture f(deck, all);
        std::vector<int> attackers;
        for (int i = 0; i < 3; ++i) { attackers.push_back(f.field(0, "Grizzly Bear")); f.field(1, "Grizzly Bear"); }
        f.attack(attackers);
        advance_to(f.b, turn_step::declare_blockers);
        const auto built = engine_detail::every_built_move(f.b, true, 100);
        std::set<std::string> different;
        if (built) for (const auto& each : *built) different.insert(format_game_action(each));
        report(built && built->size() == 64 && different.size() == 64 && legal_game_actions(f.b).size() == 64, name, "every declaration once");
    }
    {   // The target is chosen first, then sacrificed for the mana.
        fixture f(deck, all);
        const int spawn = f.field(0, "Eldrazi Spawn"), mountain = f.field(0, "Mountain"), sprite = f.hold(0, "Lightning Bolt");
        f.me.mana = {};
        move_builder build(f.b);
        report(choose(build, move_part::cast, sprite), name, "a spell can be chosen before its mana is made");
        report(choose(build, [&](const move_option& each) { return each.part == move_part::aim && each.aimed.permanent_id == spawn; }), name, "then its target");
        report(offers(build, move_part::make_mana, mountain) && offers(build, move_part::make_mana, spawn) && offers(build, move_part::pay_automatically, 0), name,
               "then the mana");
        report(choose(build, move_part::make_mana, spawn), name, "by sacrificing the target");
        while (!build.finished() && choose(build, [&](const move_option& each) { return each.part == move_part::make_mana || each.part == move_part::pay || each.part == move_part::spend; })) {}
        report(build.finished() && apply_game_action(f.b, build.action()) && !f.find(spawn) && f.find(mountain)->tapped && f.b.priority.stack.size() == 1, name, "cast");
        fixture g(deck, all);   // only with what is in the pool
        g.field(0, "Mountain");
        const int bolt = g.hold(0, "Lightning Bolt");
        g.me.mana = {};
        report(!offers(move_builder(g.b, false), move_part::cast, bolt) && offers(move_builder(g.b), move_part::cast, bolt), name, "with and without making mana");
    }
    {   // An ability that costs mana to make mana: white becomes blue.
        fixture f(deck, all);
        f.field(0, "Plains");
        f.field(0, "Chromatic Star");
        const int recall = f.hold(0, "Ancestral Recall"), bolt = f.hold(0, "Lightning Bolt"), bear = f.hold(0, "Grizzly Bear");
        f.me.mana = {};
        move_builder build(f.b);
        report(offers(build, move_part::cast, recall) && offers(build, move_part::cast, bolt) && !offers(build, move_part::cast, bear), name, "Chromatic Star turns white mana into blue");
        choose(build, move_part::cast, recall);
        while (!build.finished()) build.choose(0);
        report(apply_game_action(f.b, build.action()) && f.b.priority.stack.size() == 2, name, "and pays for the spell");
    }
    {   // X, a sacrifice and a division: nothing is offered that can't be finished.
        fixture f(deck, all);
        for (int i = 0; i < 5; ++i) f.field(0, "Mountain");
        const int fireball = f.hold(0, "Walking Ballista");
        f.me.mana = {};
        move_builder build(f.b);
        report(choose(build, move_part::cast, fireball), name, "a spell with X");
        std::vector<int> xs;
        for (const auto& each : build.options()) if (each.part == move_part::x) xs.push_back(each.number);
        report(xs == std::vector<int>({0, 1, 2}), name, "only an X that can be paid for");
    }
}

// A creature that exiles an enchantment until it leaves, returned by Animate Dead, which it exiles.
void test_loops(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "endless loops";
    for (const bool way_out : {false, true}) {
        fixture f(deck, all);
        for (auto& player : f.b.players) player.hand.clear(), player.graveyard.clear();
        card dragon = f.get("Grizzly Bear");
        const card binding = f.get("Leyline Binding");
        dragon.card_name = "Loop Dragon";
        dragon.effects = binding.effects;
        dragon.triggers = binding.triggers;
        for (auto& each : dragon.effects) {
            target_alternative enchantment;
            enchantment.types = {card_type::enchantment};
            each.filter.alternatives = {enchantment};
        }
        const int id = add_to_graveyard(f.b, 0, dragon);
        if (way_out) f.field(1, "Goblin Bombardment");
        report(f.put(0, "Animate Dead", pool_of(0, 0, 1, 0, 0, 1), {on_card(id)}) != 0, name, "Animate Dead");
        int actions = 0, most_mandatory = 0;
        for (; actions < 3000 && f.b.step != turn_step::game_over; ++actions) {
            const auto choices = legal_game_actions(f.b);
            if (choices.empty()) break;
            // Passes, and keeps the loop going.
            const game_action* chosen = &choices.front();
            for (const auto& each : choices)
                if (const auto* trigger = std::get_if<trigger_action>(&each.payload))
                    for (const auto& aimed : trigger->targets)
                        if (const auto* object = f.find(aimed.permanent_id); object && object->source->card_name == "Animate Dead") chosen = &each;
            if (!apply_game_action(f.b, *chosen)) break;
            most_mandatory = std::max(most_mandatory, f.b.actions_since_choice);
        }
        if (way_out) report(f.b.winner == -1 && actions == 3000, name, "not a draw while a player could choose another target");
        else report(f.b.step == turn_step::game_over && f.b.winner == draw_result && actions < 400, name,
                    "a loop of mandatory actions is a draw");
        report(most_mandatory > 100, name, "the loop went on");
    }
}
}

void run_exact_rules_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Rules without simplifications\n";
    test_proliferate(deck, all);
    test_mana_while_casting(deck, all);
    test_building_moves(deck, all);
    test_loops(deck, all);
}
