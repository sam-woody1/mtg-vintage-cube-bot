#include "draws.h"
#include "triggers.h"
#include "battle.h"
#include "continuous_effects.h"
#include "static_abilities.h"

#include <algorithm>
#include <utility>

namespace {
using namespace engine_detail;

bool valid_player(int player) {
    return player >= 0 && player < 2;
}

bool optional(const draw_candidate& candidate) {
    return candidate.rule.kind == draw_rule_kind::mill_and_return;
}

std::vector<draw_candidate> candidates(const Battle& b, const draw_batch& batch) {
    const int player = batch.player;
    const auto& drawing = b.players[player];
    const auto already_applied = [&](const draw_rule_id& key) {
        if (batch.derived_draws.empty()) return false;
        const auto& history = batch.derived_draws.back();
        return std::find(history.begin(), history.end(), key) != history.end();
    };
    std::vector<draw_candidate> result;
    const auto add = [&](draw_rule_id key, draw_rule rule, const std::string& name) {
        if (rule.kind == draw_rule_kind::win_with_empty_library && !drawing.library.empty()) return;
        if ((!rule.only_empty_hand || drawing.hand.empty()) && !already_applied(key))
            result.push_back({key, rule, name});
    };
    for (const auto& timed : b.timed_draw_rules)
        if (timed.player == player) add({draw_rule_location::timed, timed.id}, timed.rule, timed.source);
    // Lane W: this draw would be the first card the player draws in their own draw step.
    const bool first_draw_step_draw = b.step == turn_step::draw && b.active_player == player &&
                                      drawing.draw_step_draw_turn != b.turn_number;
    for (int controller : {0, 1}) {
        for (const auto& object : b.players[controller].battlefield) {
            const auto& rules = object.source->draw_replacements;
            if (rules.empty() || !has_printed_abilities(b, object)) continue;
            for (std::size_t i = 0; i < rules.size(); ++i) {
                const auto& rule = rules[i];
                if (rule.except_first_draw_step && first_draw_step_draw) continue;
                if (rule.kind != draw_rule_kind::mill_and_return && (player != controller) == rule.opponent)
                    add({draw_rule_location::battlefield, object.id, i}, rule, object.source->card_name);
            }
        }
    }
    for (const auto& object : drawing.graveyard) {
        const auto& rules = object.source->draw_replacements;
        for (std::size_t i = 0; i < rules.size(); ++i) {
            const auto rule = rules[i];
            if (rule.kind == draw_rule_kind::mill_and_return && rule.amount > 0 &&
                static_cast<std::size_t>(rule.amount) <= drawing.library.size())
                add({draw_rule_location::graveyard, object.id, i}, rule, object.source->card_name);
        }
    }
    return result;
}

std::vector<draw_rule_id> take_draw(draw_batch& batch) {
    if (batch.derived_draws.empty()) {
        --batch.remaining;
        return {};
    }
    auto used = std::move(batch.derived_draws.back());
    batch.derived_draws.pop_back();
    return used;
}

void take_ordinary_draw(Battle& b) {
    auto& batch = *b.pending_draws;
    const bool root = batch.derived_draws.empty();
    take_draw(batch);
    if (!draw_card(b, batch.player) && root && batch.options.empty()) {
        // Another identical draw from the same empty library cannot change
        // the outcome or expose any newly applicable replacement.
        batch.remaining = 0;
    }
}

void apply_replacement(Battle& b, const draw_candidate& candidate) {
    auto& batch = *b.pending_draws;
    auto history = take_draw(batch);
    const int player = batch.player;
    if (candidate.key.location == draw_rule_location::timed) {
        auto& rules = b.timed_draw_rules;
        rules.erase(std::remove_if(rules.begin(), rules.end(), [&](const auto& timed) {
            return timed.id == candidate.key.source_id;
        }), rules.end());
    }
    switch (candidate.rule.kind) {
        case draw_rule_kind::skip: break;
        case draw_rule_kind::gain_life:
            engine_detail::player_gains_life(b, player, candidate.rule.amount);
            break;
        case draw_rule_kind::win_with_empty_library:
            finish_game(b, player);
            break;
        case draw_rule_kind::create_token:   // lane W: the source's controller creates the tokens
            if (const permanent* source = find_permanent(b, candidate.key.source_id))
                create_tokens(b, source->controller, candidate.rule.token, candidate.rule.amount, false, false, true);
            break;
        case draw_rule_kind::draw_two:
            // Keep the history on each child. Sibling draws resolve in order
            // and may see changes from the first draw.
            history.push_back(candidate.key);
            batch.derived_draws.push_back(history);
            batch.derived_draws.push_back(std::move(history));
            break;
        case draw_rule_kind::mill_and_return: {
            const auto& library = b.players[player].library;
            std::vector<zone_move> moves;
            for (int i = 0; i < candidate.rule.amount; ++i)
                moves.push_back({library[library.size() - 1 - i].id, {zone::graveyard}});
            batch.return_after_mill = candidate.key.source_id;
            move_cards_simultaneously(b, moves);
            break;
        }
    }
}

std::string description(const draw_candidate& candidate) {
    switch (candidate.rule.kind) {
        case draw_rule_kind::skip: return candidate.source + " (skip the draw)";
        case draw_rule_kind::gain_life:
            return candidate.source + " (gain " + std::to_string(candidate.rule.amount) + " life instead)";
        case draw_rule_kind::draw_two: return candidate.source + " (draw two instead)";
        case draw_rule_kind::win_with_empty_library: return candidate.source + " (win the game instead)";
        case draw_rule_kind::create_token:
            return candidate.source + " (its controller creates " + std::to_string(candidate.rule.amount) + " " +
                   (candidate.rule.token ? candidate.rule.token->card_name : std::string("token")) + " instead)";
        case draw_rule_kind::mill_and_return:
            return candidate.source + " (mill " + std::to_string(candidate.rule.amount) + " and return it to hand)";
    }
    return {};
}
}

bool replace_next_draw(Battle& b, int player, draw_rule rule, std::string source) {
    const bool valid = (rule.kind == draw_rule_kind::skip && rule.amount == 0) ||
        (rule.kind == draw_rule_kind::gain_life && rule.amount > 0) ||
        (rule.kind == draw_rule_kind::draw_two && rule.amount == 0);
    if (!valid_player(player) || !valid || rule.opponent ||
        engine_detail::pending_game_event(b) || b.step == turn_step::game_over) return false;
    b.timed_draw_rules.push_back({b.next_rules_effect_id++, player, rule, std::move(source)});
    return true;
}

void engine_detail::draw_cards(Battle& b, int player, int count) {
    if (!valid_player(player) || count <= 0 || pending_game_event(b) || b.step == turn_step::game_over) return;
    // Lane W (Quantum Riddler): "if you would draw one or more cards, you draw that many cards plus
    // one instead", judged as the draw begins.
    count += extra_draws(b, player);
    b.pending_draws = draw_batch{player, count};
    resume_draws(b);
}

void engine_detail::resume_draws(Battle& b) {
    if (!b.pending_draws || b.zone_moves || b.pending_event_choice) return;
    auto& batch = *b.pending_draws;
    while (true) {
        if (batch.return_after_mill != 0)
            move_card(b, std::exchange(batch.return_after_mill, 0), {zone::hand});
        if (batch.remaining <= 0 && batch.derived_draws.empty()) {
            b.pending_draws.reset();
            return;
        }
        if (b.players[batch.player].cards_drawn_this_turn >= draws_allowed_per_turn(b, batch.player)) {
            // "Can't draw more than one card each turn": the draw doesn't happen, so nothing can
            // replace it either (rule 101.2).
            take_draw(batch);
            continue;
        }
        auto options = candidates(b, batch);
        if (options.empty()) {
            take_ordinary_draw(b);
        } else if (options.size() == 1 && !optional(options.front())) {
            apply_replacement(b, options.front());
        } else {
            event_choice choice{b.next_event_choice_id++, batch.player, event_choice_kind::draw_replacement, {}};
            for (const auto& option : options)
                choice.options.push_back({option.key.source_id, description(option)});
            if (std::all_of(options.begin(), options.end(), optional))
                choice.options.push_back({0, "Draw normally"});
            batch.options = std::move(options);
            b.pending_event_choice = std::move(choice);
            return;
        }
        if (b.zone_moves || !b.pending_draws) return;
    }
}

bool engine_detail::answer_draw_choice(Battle& b, int selection) {
    auto& batch = *b.pending_draws;
    if (static_cast<std::size_t>(selection) >= b.pending_event_choice->options.size()) return false;
    b.pending_event_choice.reset();
    const auto options = std::exchange(batch.options, {});
    if (static_cast<std::size_t>(selection) == options.size()) {
        // A later draw may still use the optional replacement that was declined.
        take_draw(batch);
        draw_card(b, batch.player);
    } else {
        apply_replacement(b, options[selection]);
    }
    return true;
}
