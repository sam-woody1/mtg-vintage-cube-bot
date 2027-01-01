#include "endless_loops.h"
#include "graveyard_order.h"
#include "game_actions.h"
#include "move_builder.h"
#include "mtgo_support.h"
#include "player_view.h"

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
    {
        fixture f(deck, all);
        const int petal = f.field(0, "Lotus Petal");
        f.field(0, "Lotus Petal");
        const int emry = f.hold(0, "Emry, Lurker of the Loch");
        cost_choice paying;
        paying.mana = {step(petal, 1, 0)};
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
    {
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
    {
        fixture f(deck, all);
        const int bombardment = f.field(0, "Goblin Bombardment"), spawn = f.field(0, "Eldrazi Spawn");
        activation_payment paying;
        paying.choice.sacrifice_ids = {spawn};
        paying.choice.mana = {step(spawn, 1)};
        report(!apply_game_action(f.b, {0, activate_action{bombardment, 1, {on_player(1)}, paying}}) && f.find(spawn), name,
               "one creature can't be sacrificed for the cost and for mana");
    }
    {
        fixture f(deck, all);
        const int diamond = f.field(0, "Lion's Eye Diamond"), bolt = f.hold(0, "Lightning Bolt");
        cost_choice paying;
        paying.mana = {step(diamond, 1, 3)};
        report(!apply_game_action(f.b, {0, play_action{bolt, {on_player(1)}, paying}}) && f.find(diamond), name, "not Lion's Eye Diamond");
    }
    {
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
    {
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
    {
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
    {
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
        fixture g(deck, all);
        g.field(0, "Mountain");
        const int bolt = g.hold(0, "Lightning Bolt");
        g.me.mana = {};
        report(!offers(move_builder(g.b, false), move_part::cast, bolt) && offers(move_builder(g.b), move_part::cast, bolt), name, "with and without making mana");
    }
    {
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
    {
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
    {
        fixture f(deck, all);
        auto spell = f.get("Grizzly Bear");
        spell.cost.generic_cost = 200;
        spell.cost.hybrid = {{mana_color::blue, mana_color::black}};
        const int id = set_hand(f.b, 0, {spell}).front();
        f.me.mana = pool_of(0, 240, 240, 240, 240, 240);
        f.me.restricted_mana.push_back({pool_of(240, 0, 0, 0, 0, 0), mana_restriction::artifact_spells});
        move_builder build(f.b, false);
        report(choose(build, move_part::cast, id), name, "cast with a large pool");
        const int wanted[] = {0, 0, 1, 0, 1, 200};
        int steps = 0;
        while (!build.finished() && ++steps <= 12) {
            report(build.options().size() <= 65, name, "bounded number of payment options");
            if (!choose(build, [&](const move_option& option) {
                const auto& range = option.numbers;
                if (option.part != move_part::spend || range.size() != 3 || range[0] < 1 || range[0] > 5) return false;
                return range[1] <= wanted[range[0]] && wanted[range[0]] <= range[2];
            })) break;
        }
        report(build.finished() && apply_game_action(f.b, build.action()) && f.me.mana.blue == 240 &&
               f.me.mana.black == 239 && f.me.mana.red == 240 && f.me.mana.green == 239 && f.me.mana.colorless == 40 &&
               f.me.restricted_mana.size() == 1 && f.me.restricted_mana.front().mana.white == 240,
               name, "pay the hybrid in black and all generic in colorless");
    }
    for (const bool repeat : {false, true}) {
        fixture f(deck, all);
        auto spell = f.get("Grizzly Bear");
        spell.modes = card::mode_rule{repeat ? 11 : 20, 10, 10, repeat};
        const int id = set_hand(f.b, 0, {spell}).front();
        f.me.mana = pool_of(0, 0, 0, 0, 2, 0);
        move_builder build(f.b, false);
        report(choose(build, move_part::cast, id), name, "cast with 184756 mode combinations");
        std::vector<int> wanted;
        for (int i = 0; i < 10; ++i) wanted.push_back(repeat ? 11 : i + 11);
        for (int mode : wanted) {
            if (build.finished()) break;
            if (!choose(build, [&](const move_option& option) {
                return option.part == move_part::modes && option.numbers == std::vector<int>{mode};
            })) break;
        }
        report(build.finished() && apply_game_action(f.b, build.action()) && !f.b.priority.stack.empty() &&
               f.b.priority.stack.back().modes == wanted,
               name, "last legal combination of modes");
    }
    for (const bool repeat : {false, true}) {
        fixture f(deck, all);
        auto source = f.get("Grizzly Bear");
        source.ability_modes.push_back({effect_event::triggered, 1, {10, 3, 3, repeat}});
        for (int mode = 1; mode <= 10; ++mode) {
            const auto target = mode < (repeat ? 10 : 8) ? target_kind::creature : target_kind::target_opponent;
            source.effects.push_back({effect_event::triggered, effect_action::damage, 1, target});
            source.effects.back().mode = mode;
        }
        const stack_entry trigger{stack_entry_kind::trigger, 0, source, effect_event::triggered, {}};
        f.you.protection_from_everything = true;
        f.b.priority.pending.push_back(trigger);
        engine_detail::grant_priority(f.b, 0);
        report(f.b.priority.pending.empty() && f.b.priority.stack.empty(), name, "no legal trigger modes");

        f.you.protection_from_everything = false;
        f.b.priority.pending.push_back(trigger);
        engine_detail::grant_priority(f.b, 0);
        const auto wanted = repeat ? std::vector<int>{10, 10, 10} : std::vector<int>{8, 9, 10};
        const auto actions = legal_game_actions(f.b);
        const auto* flat = actions.size() == 1 ? std::get_if<trigger_action>(&actions.front().payload) : nullptr;
        report(flat && flat->modes == wanted, name, "the flat action list includes the only legal trigger");
        move_builder build(f.b);
        report(trigger_choice_player(f.b) == 0 && build.finished() && apply_game_action(f.b, build.action()) &&
               !f.b.priority.stack.empty() && f.b.priority.stack.back().modes == wanted,
               name, "only the last combination of trigger modes has legal targets");
    }
}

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
            const game_action* chosen = &choices.front();
            for (const auto& each : choices)
                if (const auto* trigger = std::get_if<trigger_action>(&each.payload))
                    for (const auto& aimed : trigger->targets)
                        if (const auto* object = f.find(aimed.permanent_id); object && object->source->card_name == "Animate Dead") chosen = &each;
            if (!apply_game_action(f.b, *chosen)) break;
            most_mandatory = std::max(most_mandatory, f.b.actions_since_choice);
        }
        if (way_out) report(f.b.winner != draw_result && f.you.battlefield.empty() && fixture::in(f.b.exile, "Goblin Bombardment"), name,
                            "whoever could choose another target has to, in the end");
        else report(f.b.step == turn_step::game_over && f.b.winner == draw_result && actions < 400, name,
                    "a loop of mandatory actions is a draw");
        report(most_mandatory > 100, name, "the loop went on");
    }
    {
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
        effect gain;
        gain.event = effect_event::triggered;
        gain.action = effect_action::gain_life;
        gain.amount = 1;
        gain.target = target_kind::you;
        gain.ability_index = dragon.effects.front().ability_index;
        dragon.effects.push_back(gain);
        const int id = add_to_graveyard(f.b, 0, dragon);
        report(f.put(0, "Animate Dead", pool_of(0, 0, 1, 0, 0, 1), {on_card(id)}) != 0, name, "Animate Dead");
        int actions = 0;
        for (; actions < 5000 && f.b.step != turn_step::game_over; ++actions)
            if (!apply_game_action(f.b, legal_game_actions(f.b).front())) break;
        report(f.b.winner == draw_result && f.me.life > 60 && actions > 300, name, "a loop that only gains life is a draw");
    }
    {
        fixture f(deck, all);
        for (auto& player : f.b.players) player.hand.clear(), player.graveyard.clear();
        const int monolith = f.field(0, "Basalt Monolith");
        engine_detail::grant_priority(f.b, 0);
        int actions = 0, mana = 0;
        const int turn = f.b.turn_number;
        bool stopped = false;
        for (; actions < 3000 && f.b.turn_number == turn && !stopped; ++actions) {
            const auto choices = legal_game_actions(f.b);
            if (choices.empty()) break;
            const game_action* chosen = nullptr;
            for (const auto& each : choices) {
                if (f.me.mana.total() == 0 && std::holds_alternative<mana_action>(each.payload)) chosen = &each;
                if (f.b.priority.stack.empty() && std::holds_alternative<activate_action>(each.payload)) chosen = &each;
            }
            if (!chosen && f.b.priority.stack.empty()) { stopped = true; break; }
            if (!chosen) chosen = &choices.front();
            if (std::holds_alternative<mana_action>(chosen->payload)) ++mana;
            const auto taken = *chosen;
            report(is_legal_game_action(f.b, taken), name, "what is listed is legal");
            if (!apply_game_action(f.b, taken)) break;
        }
        report(stopped && mana > 50 && actions < 600 && f.b.winner == -1, name, "a loop of a player's own choices has to end");
        report(f.find(monolith) && !legal_game_actions(f.b).empty(), name, "they can go on in another way");
        move_builder build(f.b);
        while (!build.finished()) build.choose(0);
        report(is_legal_game_action(f.b, build.action()), name, "building a move leaves the loop out too");
        f.next_turn_of(0);
        report(apply_game_action(f.b, legal_game_actions(f.b).front()), name, "the game goes on");
        report(f.b.loop_bans == nullptr && f.b.barred_results == nullptr, name, "a new turn: nothing is barred");
    }
}

void test_graveyard_order(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "graveyard order";
    enum class where { nowhere, mine, theirs_unseen, theirs_seen, theirs_buried };
    const auto killed = [&](where dance, bool same = false) {
        auto f = std::make_unique<fixture>(deck, all);
        for (auto& player : f->b.players) player.hand.clear(), player.graveyard.clear();
        f->stock(0, dance == where::mine ? "Corpse Dance" : "Swamp");
        const bool theirs = dance == where::theirs_unseen || dance == where::theirs_seen;
        const int held = f->hold(1, theirs ? "Shallow Grave" : "Swamp");
        if (dance == where::theirs_seen) f->you.hand_seen_by_opponent.push_back(held);
        if (dance == where::theirs_buried) f->bury(1, "Shallow Grave");
        f->field(0, "Grizzly Bear");
        f->field(0, same ? "Grizzly Bear" : "Myr Battlesphere");
        f->field(1, "Grizzly Bear");
        f->field(1, "Myr Battlesphere");
        report(f->put(0, "Damnation", pool_of(0, 0, 2, 0, 0, 2)) != 0 && pass_pair(f->b), name, "Damnation");
        return f;
    };
    for (const where dance : {where::nowhere, where::theirs_unseen})
        report(graveyard_order_player(killed(dance)->b) != 0, name, "nobody is asked, nor told that the opponent has such a card");
    for (const where dance : {where::theirs_seen, where::theirs_buried})
        report(graveyard_order_player(killed(dance)->b) == 0 || graveyard_order_player(killed(dance)->b) == 1, name, "a card both know of");
    report(graveyard_order_player(killed(where::mine, true)->b) == -1, name, "two of the same card: no choice");

    const auto f = killed(where::mine);
    const auto without = killed(where::nowhere);
    const auto view = event_choice_for(f->b, 0);
    report(view && view->kind == event_choice_kind::graveyard_order && view->options.size() == 3 && !event_choice_for(f->b, 1), name,
           "the owner of Corpse Dance is asked");
    report(format_player_view(view_for(f->b, 1)) == format_player_view(view_for(without->b, 1)), name, "the opponent sees nothing of it");
    report(view_for(f->b, 0).event.has_value() && view_for(f->b, 0).deciding == 0, name, "its owner does");
    report(current_decision(f->b).kind == decision_kind::game_event && legal_game_actions(f->b).size() == 3, name, "three answers");
    if (!view) return;
    const auto on_top = [&] {
        const auto& cards = f->me.graveyard;
        return std::find_if(cards.rbegin(), cards.rend(), [](const card_instance& each) { return each.source->has_type(card_type::creature); });
    };
    const int second = view->options[1].source_id;
    report(on_top()->id == view->options[0].source_id, name, "the first is on top now");
    report(!choose_game_event(f->b, 0, view->id, 3) && !choose_game_event(f->b, 1, view->id, 0), name, "refused");
    report(apply_game_action(f->b, {0, game_event_action{view->id, 1}}), name, "the other one on top");
    report(on_top()->id == second && graveyard_order_player(f->b) == -1 && f->me.graveyard.size() == 3, name, "it is on top");
    const std::string top = on_top()->source->card_name;
    report(f->b.next_event_choice_id == without->b.next_event_choice_id, name, "nothing the opponent could count has gone up");
    f->next_turn_of(0);
    report(f->put(0, "Shallow Grave", pool_of(0, 0, 1, 0, 0, 1)) != 0 && pass_pair(f->b), name, "Shallow Grave");
    report(std::any_of(f->me.battlefield.begin(), f->me.battlefield.end(), [&](const permanent& each) { return each.source->card_name == top; }),
           name, "the one put on top returns");

    for (const bool leave : {false, true}) {
        fixture g(deck, all);
        for (auto& player : g.b.players) player.hand.clear(), player.graveyard.clear();
        g.stock(0, "Shallow Grave");
        std::vector<int> ids;
        for (const char* each : {"Grizzly Bear", "Myr Battlesphere", "Walking Ballista"}) ids.push_back(g.hold(0, each));
        g.hold(0, "Swamp");
        std::vector<zone_move> moves;
        for (const auto& each : g.me.hand) moves.push_back({each.id, {zone::graveyard}, true});
        engine_detail::move_cards_simultaneously(g.b, moves);
        const auto pick = [&](const std::string& what) {
            const auto now = event_choice_for(g.b, 0);
            if (!now) return false;
            for (std::size_t i = 0; i < now->options.size(); ++i)
                if (now->options[i].description.find(what) == 0) return choose_game_event(g.b, 0, now->id, static_cast<int>(i));
            return false;
        };
        report(pick("Grizzly Bear") && pick(leave ? "leave" : "Myr Battlesphere") && graveyard_order_player(g.b) == -1, name, "put in order");
        std::vector<std::string> order;
        for (const auto& each : g.me.graveyard) if (each.source->has_type(card_type::creature)) order.push_back(each.source->card_name);
        report(order == (leave ? std::vector<std::string>{"Myr Battlesphere", "Walking Ballista", "Grizzly Bear"}
                               : std::vector<std::string>{"Walking Ballista", "Myr Battlesphere", "Grizzly Bear"}), name, "the order chosen");
        report(g.me.graveyard.size() == 4, name, "nothing is lost");
    }
}

void test_random_orders(const std::vector<card>& all) {
    const std::string name = "graveyard order in random games";
    std::map<std::string, card> by_name;
    for (const auto& each : all) if (!each.is_face && !each.token) by_name.emplace(each.card_name, each);
    const char* const sweepers[] = {"Damnation", "Toxic Deluge", "Balance"};
    const char* const creatures[] = {"Grizzly Bear", "Myr Battlesphere", "Walking Ballista", "Snapcaster Mage", "Emrakul, the Aeons Torn",
                                     "Griselbrand", "Dark Confidant", "Blightsteel Colossus"};
    int asked = 0, shown = 0, wrong = 0, reordered = 0;
    for (unsigned seed = 1; seed <= 24; ++seed) {
        std::mt19937 rng(seed);
        std::vector<card> decks[2];
        for (int player = 0; player < 2; ++player) {
            const bool has = seed % 3 != 0 || player == 0;
            for (int i = 0; i < 40; ++i) {
                const auto found = by_name.find(i % 8 == 0 ? (has ? (i % 16 ? "Corpse Dance" : "Shallow Grave") : "Swamp")
                                                : i % 4 == 1 ? sweepers[rng() % 3] : i % 4 == 3 ? "Swamp" : creatures[rng() % 8]);
                if (found != by_name.end()) decks[player].push_back(found->second);
            }
        }
        Battle b;
        start_battle(b, decks[0], decks[1], seed, static_cast<int>(seed % 2));
        for (int n = 0; n < 500 && b.step != turn_step::game_over; ++n) {
            const auto decision = current_decision(b);
            if (decision.kind == decision_kind::priority && b.step >= turn_step::main1) b.players[decision.player].mana = {6, 6, 6, 6, 6, 6};
            const int player = graveyard_order_player(b);
            if (player >= 0) {
                ++asked;
                Battle without = b;
                auto& orders = without.graveyard_orders;
                orders.erase(std::remove_if(orders.begin(), orders.end(), [&](const auto& each) { return each.player == player; }), orders.end());
                if (format_player_view(view_for(b, 1 - player)) != format_player_view(view_for(without, 1 - player))) ++shown;
                if (seed % 3 == 0 && player == 1 && fixture::in(b.players[0].graveyard, "Corpse Dance") == 0 &&
                    fixture::in(b.players[0].graveyard, "Shallow Grave") == 0 && b.priority.stack.empty() && b.exile.empty() &&
                    b.players[0].hand_seen_by_opponent.empty() && b.players[0].library_seen_by[1].empty()) ++wrong;
                move_builder build(b);
                while (!build.finished()) build.choose(rng() % build.options().size());
                const auto before = b.players[player].graveyard;
                const auto more = b.graveyard_orders.size();
                if (!apply_game_action(b, build.action())) { ++wrong; break; }
                const auto& after = b.players[player].graveyard;
                if (after.size() != before.size() || b.graveyard_orders.size() > more) ++wrong;
                for (std::size_t i = 0; i < before.size() && i < after.size(); ++i) if (before[i].id != after[i].id) { ++reordered; break; }
                continue;
            }
            const auto actions = legal_game_actions(b);
            if (actions.empty()) { ++wrong; break; }
            std::size_t at = rng() % actions.size();
            if (decision.kind == decision_kind::opening_hand) at = 0;
            if (!apply_game_action(b, actions[at])) { ++wrong; break; }
        }
    }
    report(asked > 30 && reordered > 10, name, "it comes up often enough");
    if (asked <= 30 || reordered <= 10) std::cout << "asked " << asked << ", reordered " << reordered << "\n";
    report(shown == 0, name, "the opponent sees nothing of it");
    report(wrong == 0, name, "nothing goes wrong");
}

void test_entering_together(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "entering together";
    for (const bool mine_first : {false, true}) {
        fixture f(deck, all);
        const int mine = f.bury(0, "Grizzly Bear"), theirs = f.bury(1, "Grizzly Bear");
        std::vector<zone_move> moves{{theirs, {zone::battlefield}}, {mine, {zone::battlefield}}};
        if (mine_first) std::swap(moves[0], moves[1]);
        const int active = f.b.active_player;
        engine_detail::move_cards_simultaneously(f.b, moves);
        report(f.b.players[active].battlefield.back().timestamp < f.b.players[1 - active].battlefield.back().timestamp, name,
               "in turn order, however they were listed");
    }
}

void test_any_name(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tamiyo, Collector of Tales";
    fixture f(deck, all);
    const int tamiyo = f.field(0, name);
    for (int i = 0; i < 4; ++i) f.stock(0, "Lightning Bolt");
    report(f.activate(0, tamiyo, 1) && pass_pair(f.b), name, "+1");
    const auto view = event_choice_for(f.b, 0);
    report(view && view->options.back().source_id == 0 && view->options.back().description == "any other name", name, "offered");
    const auto before = f.me.graveyard.size();
    report(view && choose_game_event(f.b, 0, view->id, static_cast<int>(view->options.size()) - 1), name, "chosen");
    report(f.me.graveyard.size() == before + 4, name, "all four into the graveyard");
}
}

void run_exact_rules_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Rules without simplifications\n";
    test_proliferate(deck, all);
    test_mana_while_casting(deck, all);
    test_building_moves(deck, all);
    test_loops(deck, all);
    test_graveyard_order(deck, all);
    test_random_orders(all);
    test_entering_together(deck, all);
    test_any_name(deck, all);
}
