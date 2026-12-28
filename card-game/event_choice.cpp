#include "event_choice.h"
#include "battle.h"
#include "graveyard_order.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <map>

int event_choice_player(const Battle& b) {
    if (const int player = graveyard_order_player(b); player >= 0) return player;
    return b.step != turn_step::game_over && !b.zone_moves && b.pending_event_choice ?
        b.pending_event_choice->player : -1;
}

std::optional<event_choice> event_choice_for(const Battle& b, int viewer) {
    if (viewer < 0 || event_choice_player(b) != viewer) return std::nullopt;
    return graveyard_order_player(b) >= 0 ? engine_detail::graveyard_order_choice(b) : b.pending_event_choice;
}

bool choose_game_event(Battle& b, int player, int request_id, int selection,
                       const std::vector<int>& distribution) {
    if (player >= 0 && graveyard_order_player(b) == player)
        return distribution.empty() && engine_detail::answer_graveyard_order(b, request_id, selection);
    if (player < 0 || event_choice_player(b) != player || selection < 0 ||
        b.pending_event_choice->id != request_id) return false;
    bool accepted = false;
    if (b.pending_mana_choice) {
        auto& options = b.pending_mana_choice->options;
        accepted = distribution.empty() && static_cast<std::size_t>(selection) < options.size();
        if (accepted) {
            const auto choice = *b.pending_mana_choice;
            add_mana(b.players[choice.player].mana, options[static_cast<std::size_t>(selection)]);
            b.pending_mana_choice.reset();
            b.pending_event_choice.reset();
            if (choice.more > 0) {   // the next mana is a choice of its own
                engine_detail::start_mana_choice(b, choice.player, choice.options, choice.more);
                return true;
            }
        }
    } else if (b.pending_exiled_choice) {   // lane W: the resolving instruction acts on it
        const auto ids = b.pending_exiled_choice->object_ids;
        accepted = distribution.empty() && static_cast<std::size_t>(selection) < ids.size() && b.priority.resolving;
        if (accepted) {
            b.priority.resolving->exiled_choice = ids[static_cast<std::size_t>(selection)];
            b.pending_exiled_choice.reset();
            b.pending_event_choice.reset();
        }
    } else if (b.pending_legend_rule) {
        const auto ids = b.pending_legend_rule->object_ids;
        accepted = distribution.empty() && static_cast<std::size_t>(selection) < ids.size();
        if (accepted) {
            // Not destroyed or sacrificed: the others are put into their owners' graveyards with whatever else the
            // state-based actions do now (rule 704.3).
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (i != static_cast<std::size_t>(selection)) b.legend_rule_losers.push_back(ids[i]);
            b.pending_legend_rule.reset();
            b.pending_event_choice.reset();
        }
    } else {
        accepted = b.pending_draws ?
            distribution.empty() && engine_detail::answer_draw_choice(b, selection) :
            engine_detail::answer_damage_choice(b, selection, distribution);
    }
    if (accepted) engine_detail::continue_after_game_event(b);
    return accepted;
}

bool engine_detail::pending_game_event(const Battle& b) {
    return b.zone_moves || b.pending_damage || b.pending_draws || b.pending_legend_rule || b.pending_mana_choice ||
           b.pending_exiled_choice;
}

bool engine_detail::start_legend_rule_choice(Battle& b) {
    for (int offset = 0; offset < 2; ++offset) {
        const int player = (b.active_player + offset) % 2;
        std::map<std::string, std::vector<int>> by_name;
        for (const auto& object : b.players[player].battlefield)
            if (object.source->has_supertype(card_supertype::legendary) && !ignores_legend_rule(b, object) &&
                std::find(b.legend_rule_losers.begin(), b.legend_rule_losers.end(), object.id) == b.legend_rule_losers.end())
                by_name[object.source->card_name].push_back(object.id);
        for (const auto& [name, ids] : by_name) {
            if (ids.size() < 2) continue;
            event_choice choice{b.next_event_choice_id++, player, event_choice_kind::legend_rule, {}};
            for (int id : ids) choice.options.push_back({id, "keep " + name + " (ID " + std::to_string(id) + ")"});
            b.pending_legend_rule = legend_rule_choice{player, ids};
            b.pending_event_choice = std::move(choice);
            return true;
        }
    }
    return false;
}

void engine_detail::start_mana_choice(Battle& b, int player, const std::vector<mana_cost>& options, int times) {
    event_choice choice{b.next_event_choice_id++, player, event_choice_kind::mana, {}};
    for (const auto& option : options) {
        std::string text = "add ";
        const std::pair<int, char> symbols[] = {{option.w_cost, 'W'}, {option.u_cost, 'U'}, {option.b_cost, 'B'},
                                                {option.r_cost, 'R'}, {option.g_cost, 'G'}, {option.colorless_cost, 'C'}};
        for (const auto& [count, symbol] : symbols)
            for (int i = 0; i < count; ++i) text += std::string("{") + symbol + "}";
        choice.options.push_back({0, text});
    }
    b.pending_mana_choice = mana_choice{player, options, times - 1};
    b.pending_event_choice = std::move(choice);
}

void engine_detail::start_exiled_card_choice(Battle& b, int player, const std::vector<int>& object_ids,
                                             const std::string& purpose) {
    event_choice choice{b.next_event_choice_id++, player, event_choice_kind::exiled_card, {}};
    for (int id : object_ids)
        if (id == 0) choice.options.push_back({0, "none"});   // lane Y: "you may"
        else if (const auto location = locate_card(b, id)) {
            const permanent* hidden = find_permanent(b, id);   // Tamiyo: a manifested card, named to its controller
            const card& shown = hidden && hidden->manifested && hidden->controller == player ? *hidden->whole_card
                                                                                          : definition_at(b, *location);
            choice.options.push_back({id, shown.card_name + " (ID " + std::to_string(id) + ")" +
                                              (purpose.empty() ? "" : ": " + purpose)});
        }
    b.pending_exiled_choice = exiled_card_choice{player, object_ids};
    b.pending_event_choice = std::move(choice);
}
