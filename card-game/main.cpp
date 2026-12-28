#include "abilities.h"
#include "cards.h"
#include "battle.h"
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <exception>
#include <iostream>
#include <random>
#include <string>
#include <utility>

static std::string mana_text(const mana_cost& mana){
    std::string text;
    if (mana.generic_cost > 0) text += "{" + std::to_string(mana.generic_cost) + "}";
    const std::pair<int, char> symbols[] = {{mana.w_cost, 'W'}, {mana.u_cost, 'U'}, {mana.b_cost, 'B'},
                                            {mana.r_cost, 'R'}, {mana.g_cost, 'G'}, {mana.colorless_cost, 'C'}};
    for (const auto& [count, symbol] : symbols)
        for (int i = 0; i < count; ++i) text += std::string("{") + symbol + "}";
    return text;
}

// " (mana 0: {W} or {U}; 1: ...)" for the listed mana abilities.
static void show_mana_abilities(const std::vector<mana_ability>& abilities, const char* label){
    if (abilities.empty()) return;
    std::cout << " (" << label;
    for (std::size_t i = 0; i < abilities.size(); ++i) {
        std::cout << (i ? "; " : " ") << abilities[i].index << ":";
        for (std::size_t option = 0; option < abilities[i].options.size(); ++option)
            std::cout << (option ? " or " : " ") << '[' << option << "] " << mana_text(abilities[i].options[option]);
    }
    std::cout << ')';
}

static void show_hand(const Player& p){
    for(std::size_t i = 0; i < p.hand.size(); ++i){
        const card& definition = p.hand[i].source;
        std::cout << i << ": " << definition.card_name;
        if(!definition.rules_text.empty()) std::cout << " (" << definition.rules_text << ")";
        if (definition.face_card) {
            std::cout << (definition.face == face_kind::adventure ? " // Adventure "
                          : definition.face == face_kind::prepare ? " // Prepare "
                          : definition.face == face_kind::split ? " // Other half (cast with back-face) "
                          : definition.face == face_kind::modal ? " // Back face (cast with back-face) "
                                                                 : " // Transforms into ")
                      << definition.face_card->card_name << " " << mana_text(definition.face_card->cost);
            if (!definition.face_card->rules_text.empty()) std::cout << " (" << definition.face_card->rules_text << ")";
        }
        show_mana_abilities(hand_mana_abilities(definition), "mana-hand");
        std::cout << "\n";
    }
}


static const char* step_name(turn_step s){
    switch(s){
        case turn_step::opening_hand:      return "Opening hand";
        case turn_step::untap:             return "Untap";
        case turn_step::upkeep:            return "Upkeep";
        case turn_step::draw:              return "Draw";
        case turn_step::main1:             return "Main 1";
        case turn_step::begin_combat:      return "Beginning of combat";
        case turn_step::declare_attackers: return "Declare attackers";
        case turn_step::declare_blockers:  return "Declare blockers";
        case turn_step::combat_damage:     return "Combat damage";
        case turn_step::end_combat:        return "End of combat";
        case turn_step::main2:             return "Main 2";
        case turn_step::end:               return "End";
        case turn_step::cleanup:           return "Cleanup";
        case turn_step::game_over:         return "Game over";
    }
    return "?";
}

static bool read_int(int& out){
    while(!(std::cin >> out)){
        if (std::cin.eof()) return false;
        std::cin.clear();               // clear the error so cin works again
        std::cin.ignore(1000, '\n');    // throw away the bad line
        std::cout << "Please type a number" << std::endl;
    }
    return true;
}

static void show_battlefield(const Battle& b, const Player& p){
    if(p.battlefield.empty()){
        std::cout << "  (nothing)\n";
        return;
    }
    for(std::size_t i = 0; i < p.battlefield.size(); ++i){
        const permanent& perm = p.battlefield[i];
        std::cout << "  " << i << ": " << perm.source->card_name;
        if(current_has_type(b, perm, card_type::creature))
            std::cout << " " << current_power(b, perm) << "/" << current_toughness(b, perm);
        if(current_has_type(b, perm, card_type::planeswalker))
            std::cout << " [loyalty " << perm.counter_count("loyalty") << "]";
        if(perm.attached_to != 0)
            if(const permanent* equipped = find_permanent(b, perm.attached_to))
                std::cout << " (attached to " << equipped->source->card_name << ")";
        // Animate Dead before its trigger resolves: "enchant creature card in a graveyard".
        if(perm.enchanted_card != 0)
            if(const auto where = engine_detail::locate_card(b, perm.enchanted_card))
                std::cout << " (enchanting " << engine_detail::definition_at(b, *where).card_name << " in a graveyard)";
        if(perm.prepared && perm.source->face_card)
            std::cout << " (prepared: " << perm.source->face_card->card_name << " "
                      << mana_text(perm.source->face_card->cost) << ")";
        if(perm.transformed) std::cout << " (transformed)";
        if(perm.manifested) std::cout << " (face down)";   // lane Y
        // Lane V: what it chose as it entered.
        if(perm.chosen_player >= 0) std::cout << " (chose player " << perm.chosen_player << ")";
        if(!perm.chosen_name.empty()) std::cout << " (chose " << perm.chosen_name << ")";
        if(perm.tapped)    std::cout << " (tapped)";
        if(perm.attacking) std::cout << " (attacking)";
        show_mana_abilities(mana_abilities_of(b, perm), "mana");
        // Lane R: an ability gained from its own instruction ("This Saga gains ...") shows once gained.
        std::vector<int> shown;
        for (const auto& ability : perm.source->activated_abilities)
            if (has_ability_now(b, perm, ability.gained))
                shown.push_back(ability.index);
        for (const auto& lent : lent_abilities(b, perm)) shown.push_back(lent.index);   // MTGO cube
        if (!shown.empty()) {
            std::cout << " (abilities";
            for (int index : shown) std::cout << ' ' << index;
            std::cout << ')';
        }
        std::cout << "\n";
    }
}

static void show_mana(const mana_pool& m){
    std::cout << "Mana: W" << m.white << " U" << m.blue << " B" << m.black
              << " R" << m.red << " G" << m.green << " C" << m.colorless << "\n";
}

static void show_permission_ids(const Battle& b, int viewer, int object) {
    const auto options = temporary_cast_options(b, viewer, object);
    if (options.empty()) return;
    std::cout << " (temporary cast";
    for (const auto& permit : options) std::cout << ' ' << permit.id;
    std::cout << ')';
}

static void show_board(const Battle& b, int acting){
    std::cout << "\n=== Turn " << b.turn_number << " | Player " << b.active_player
              << "'s turn | " << step_name(b.step)
              << (b.time_of_day == Battle::day_night::day     ? " | day"     // lane V
                  : b.time_of_day == Battle::day_night::night ? " | night"
                                                              : "")
              << " ===\n";
    for(int i = 0; i < 2; ++i){
        std::cout << "Player " << i << " (life " << b.players[i].life << ", "
                  << (b.players[i].poison > 0 ? std::to_string(b.players[i].poison) + " poison, " : std::string{})
                  << (b.players[i].experience > 0 ? std::to_string(b.players[i].experience) + " experience, " : std::string{})
                  << (b.players[i].energy > 0 ? std::to_string(b.players[i].energy) + " energy, " : std::string{})
                  << (b.players[i].cant_gain_life ? "can't gain life, " : "")
                  << b.players[i].library.size() << " cards in library"
                  << (b.monarch == i ? ", the monarch" : "") << "):\n";
        show_battlefield(b, b.players[i]);
        if (b.players[i].companion) std::cout << "  Companion (outside the game): " << b.players[i].companion->source->card_name << "\n";
        if (!b.players[i].graveyard.empty()) {
            std::cout << "  Graveyard:\n";
            for (const auto& object : b.players[i].graveyard) {
                std::cout << "    ID " << object.id << ": " << object.source->card_name;
                if (object.source->cast_from_graveyard) {
                    std::cout << " (graveyard casting";
                    if (const int escape = object.source->cast_from_graveyard->escape_exiles; escape > 0)
                        std::cout << ": escape, exile " << escape << " other cards";
                    std::cout << ")";
                    if (!object.source->rules_text.empty()) std::cout << " " << object.source->rules_text;
                }
                // Lane Q: retrace or escape from another permanent (Six, Underworld Breach).
                if (object.identity.owner == i && has_granted_retrace(b, i, object.source))
                    std::cout << " (retrace)";
                if (const int escape = object.identity.owner == i ? granted_escape_exiles(b, i, object.source) : 0;
                    escape > 0)
                    std::cout << " (escape: its mana cost, exile " << escape << " other cards)";
                if (object.identity.owner == i &&
                    (graveyard_cast_source(b, i, object.source) || has_mayhem(b, i, object)))   // lane U (Lurrus)
                    std::cout << " (may be cast from the graveyard this turn)";
                show_permission_ids(b, acting, object.id);
                std::cout << '\n';
            }
        }
    }
    if (!b.exile.empty()) {
        std::cout << "Exile:\n";
        for (const auto& object : b.exile) {
            std::cout << "  ID " << object.id << ": " << (may_look_at_exiled(b, acting, object) ? object.source->card_name : "a face-down card");
            show_permission_ids(b, acting, object.id);
            std::cout << '\n';
        }
    }
    if (may_look_at_library_top(b, acting) && !b.players[acting].library.empty())   // lane Y (Bolas's Citadel)
        std::cout << "Top card of your library: " << b.players[acting].library.back().source->card_name << " (play-top)\n";
    std::cout << "Player " << acting << "'s hand:\n";
    show_hand(b.players[acting]);
    show_mana(b.players[acting].mana);
}

// Asks for one target per spec. The engine checks they're legal.
static bool read_target_specs(const std::vector<target_spec>& specs, std::vector<target>& targets) {
    for(const target_spec& spec : specs){
        const target_kind kind = spec.kind;
        if (kind == target_kind::spell_or_permanent) {   // MTGO cube
            std::cout << "Target spell ID (0: a permanent): ";
            int id;
            if (!read_int(id)) return false;
            if (id > 0) {
                targets.push_back({-1, -1, id});
                continue;
            }
        }
        if (kind == target_kind::spell || kind == target_kind::ability || kind == target_kind::spell_or_ability) {
            std::cout << (kind == target_kind::spell     ? "Target spell ID: "
                          : kind == target_kind::ability ? "Target ability ID: "
                                                         : "Target spell or ability ID: ");
            int id;
            if (!read_int(id)) return false;
            targets.push_back({-1, -1, id});
            continue;
        }
        if (is_graveyard_card_target(kind) || kind == target_kind::exile_card) {
            std::cout << (kind == target_kind::exile_card ? "Target exiled card ID: " : "Target graveyard card ID: ");
            int id;
            if (!read_int(id)) return false;
            if (kind == target_kind::exile_card) targets.push_back({-1, -1, 0, 0, id});
            else targets.push_back({-1, -1, 0, id});
            continue;
        }
        std::cout << "Target: player (0 or 1), then permanent index (-1 = the player): ";
        int target_player, target_permanent;
        if(!read_int(target_player) || !read_int(target_permanent)) return false;
        targets.push_back(target{target_player, target_permanent});
    }
    return true;
}

// Lane U: the ability has a targets_x instruction ("each of up to X targets").
static bool has_x_targets(const card& c, effect_event event, int ability_index) {
    return std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
        return e.targets_x && e.event == event && e.ability_index == ability_index;
    });
}

// Asks for one target per entry in targets_needed. play_card checks they're legal. A divided
// amount ("4 damage divided as you choose") asks for each target's share first, into `division`.
static bool read_targets(const card& c, effect_event event, std::vector<target>& targets, int ability_index = 1,
                         const std::vector<int>& modes = {}, std::vector<int>* division = nullptr,
                         int* x = nullptr, bool ask_x = false){
    if (division && divided_instruction(c, event, ability_index, modes)) {
        std::cout << "Divide it among how many targets (0 = one target, which gets all of it)? ";
        int count;
        if (!read_int(count)) return false;
        for (int i = 0; i < count && i < 100; ++i) {
            std::cout << "Share of target " << i + 1 << ": ";
            int share;
            if (!read_int(share)) return false;
            division->push_back(share);
        }
    }
    // Lane U: "each of up to X targets": X slots, each of which may be left unchosen. A spell's X is
    // asked first (ask_x); a trigger's is its source's.
    std::size_t slots = division ? division->size() : 0;
    if (x && has_x_targets(c, event, ability_index)) {
        if (ask_x) {
            std::cout << "X: ";
            if (!read_int(*x)) return false;
        }
        slots = static_cast<std::size_t>(std::clamp(*x, 0, 100));
    }
    return read_target_specs(targets_needed(c, event, ability_index, 0, modes, slots),
                             targets);
}

// A copy of a spell: keep its targets, or choose new ones (a target given as -1 -1 stays as it was).
static bool do_copy_targets(Battle& b, int player) {
    const auto view = copy_targets_for(b, player);
    if (!view) return false;
    std::cout << "Player " << player << ", a copy of " << view->spell_name << " (" << view->copies_left
              << " to make): keep its targets? (1 = yes, 0 = choose new ones): ";
    int keep;
    if (!read_int(keep)) return false;
    std::vector<target> targets;
    if (keep != 1 && !read_target_specs(view->specs, targets)) return false;
    if (keep == 1) targets.resize(view->specs.size());
    for (auto& each : targets)
        if (each.player_index == -1 && each.permanent_index == -1 && each.stack_id == 0 && each.graveyard_id == 0 &&
            each.exile_id == 0)
            each = target{};   // unchanged
    if (!choose_copy_targets(b, player, view->request_id, targets)) std::cout << "Invalid targets.\n";
    return true;
}

// A modal triggered or activated ability ("choose one —"): which modes, by number. Its targets
// then follow in printed mode order. False if input ended.
static bool read_ability_modes(const card::mode_rule* rule, std::vector<int>& modes) {
    if (!rule) return true;
    std::cout << "Choose " << rule->choose_min;
    if (rule->choose_max != rule->choose_min) std::cout << " to " << rule->choose_max;
    std::cout << " of modes 1-" << rule->count << ". How many > ";
    int count;
    if (!read_int(count)) return false;
    for (int i = 0; i < count && i < 100; ++i) {
        std::cout << "Mode > ";
        int mode;
        if (!read_int(mode)) return false;
        modes.push_back(mode);
    }
    return true;
}

static bool do_trigger_choice(Battle& b, int player) {
    show_board(b, player);
    const auto& pending = b.priority.pending;
    std::cout << "Player " << player << ", choose an ability to put on the stack.\n";
    for (std::size_t i = 0; i < pending.size(); ++i)
        if (pending[i].controller == player && can_be_placed_now(b, i))
            std::cout << i << ": " << pending[i].source->card_name
                      << " (ability " << pending[i].ability_index << ")\n";
    int index;
    if (!read_int(index)) return false;
    if (index < 0 || static_cast<std::size_t>(index) >= pending.size() || pending[index].controller != player) {
        std::cout << "Invalid choice.\n";
        return true;
    }
    const auto& entry = pending[index];
    std::vector<target> targets;
    std::vector<int> division;
    std::vector<int> modes;
    if (unrevealed_miracle(entry)) {
        std::cout << "Reveal it for its miracle cost? (1 yes, 0 no)\n";
        int reveal;
        if (!read_int(reveal)) return false;
        if (reveal == 0) modes = {0};
    }
    if (!read_ability_modes(mode_rule_of(entry.source, entry.event, entry.ability_index), modes)) return false;
    int x = entry.x;   // lane U: "each of up to X targets"
    if (!read_targets(entry.source, entry.event, targets, entry.ability_index, modes, &division, &x)) return false;
    if (!choose_trigger(b, player, index, targets, division, modes)) std::cout << "Invalid modes or targets.\n";
    return true;
}

// Asks for the battlefield index of each permanent to sacrifice. False if input ended; an index
// that names nothing is passed on as ID 0, which the engine refuses.
static bool read_sacrifices(const Battle& b, int player, std::size_t count, cost_choice& choice) {
    const auto& field = b.players[player].battlefield;
    for (std::size_t i = 0; i < count; ++i) {
        std::cout << "Battlefield index of the permanent to sacrifice > ";
        int index;
        if (!read_int(index)) return false;
        const bool exists = index >= 0 && static_cast<std::size_t>(index) < field.size();
        choice.sacrifice_ids.push_back(exists ? field[index].id : 0);
    }
    return true;
}

static bool read_card_picks(const std::vector<card_instance>& cards, int count, const char* prompt,
                            std::vector<int>& ids);

// A modal spell: which modes, by number (targets then follow in printed mode order), and the
// cards discarded for escalate. False if input ended.
static bool read_modes(const Battle& b, int player, const card& spell, cost_choice& choice) {
    if (!spell.modes || spell.is_permanent()) return true;   // a permanent's modes are its trigger's
    const auto& rule = *spell.modes;
    if (rule.kicker_picks) {   // lane Q: the kicker decides the mode (and its targets)
        std::cout << "Pay the kicker (mode 2)? 1 = yes, 0 = no > ";
        int kicked;
        if (!read_int(kicked)) return false;
        choice.kicked = kicked == 1;
        choice.modes = {choice.kicked ? 2 : 1};
        return true;
    }
    std::cout << "Choose " << rule.choose_min;
    if (rule.choose_max != rule.choose_min) std::cout << " to " << rule.choose_max;
    std::cout << " of modes 1-" << rule.count << (rule.repeatable ? " (repeats allowed)" : "")
              << ". How many > ";
    int count;
    if (!read_int(count)) return false;
    for (int i = 0; i < count; ++i) {
        std::cout << "Mode > ";
        int mode;
        if (!read_int(mode)) return false;
        choice.modes.push_back(mode);
    }
    const int discards = rule.escalate_discard * std::max(0, count - 1);
    return read_card_picks(b.players[player].hand, discards, "Hand index of a card to discard (escalate) > ",
                           choice.discard_ids);
}

// For a card with alternative costs, evoke or kicker: which one to use, and the cards and
// permanents it moves. False if input ended.
static bool read_cost_options(const Battle& b, int player, const card& spell, cost_choice& choice) {
    if (spell.cost_options.empty()) return true;
    std::cout << "Costs: 0 = its mana cost";
    for (const auto& option : spell.cost_options) {
        if (option.kind != cost_option_kind::alternative && option.kind != cost_option_kind::evoke &&
            option.kind != cost_option_kind::dash && option.kind != cost_option_kind::warp &&
            option.kind != cost_option_kind::impending)
            continue;
        std::cout << ", " << option.position << " = " << (option.kind == cost_option_kind::evoke ? "evoke"
                                                         : option.kind == cost_option_kind::dash ? "dash"
                                                         : option.kind == cost_option_kind::impending ? "impending"
                                                         : option.kind == cost_option_kind::warp ? "warp (from hand)" : "alternative");
        if (!option.mana.is_free()) std::cout << " (mana)";
        if (option.life > 0) std::cout << " (" << option.life << " life)";
        if (option.exile_from_hand > 0) std::cout << " (exile " << option.exile_from_hand << " from hand)";
        if (option.return_to_hand > 0) std::cout << " (return " << option.return_to_hand << " to hand)";
        if (option.sacrifice > 0) std::cout << " (sacrifice " << option.sacrifice << ")";
    }
    std::cout << " > ";
    if (!read_int(choice.option)) return false;
    if (const auto* option = spell.cost_option_at(choice.option)) {
        if (!read_card_picks(b.players[player].hand, option->exile_from_hand, "Hand index of a card to exile > ",
                             choice.pitch_ids))
            return false;
        const auto& field = b.players[player].battlefield;
        for (int i = 0; i < option->return_to_hand; ++i) {
            std::cout << "Battlefield index of a permanent to return > ";
            int index;
            if (!read_int(index)) return false;
            const bool exists = index >= 0 && static_cast<std::size_t>(index) < field.size();
            choice.return_ids.push_back(exists ? field[index].id : 0);
        }
        if (!read_sacrifices(b, player, static_cast<std::size_t>(option->sacrifice), choice)) return false;
    }
    if (std::any_of(spell.cost_options.begin(), spell.cost_options.end(),
                    [](const cost_option& option) { return is_counted_cost(option.kind); })) {
        std::cout << "Times to pay the replicate, multikicker or squad cost > ";
        if (!read_int(choice.replicate)) return false;
    }
    if (!(spell.modes && spell.modes->kicker_picks) &&   // lane Q: asked with the modes
        std::any_of(spell.cost_options.begin(), spell.cost_options.end(),
                    [](const cost_option& option) { return option.kind == cost_option_kind::kicker; })) {
        std::cout << "Pay the kicker? 1 = yes, 0 = no > ";
        int kicked;
        if (!read_int(kicked)) return false;
        choice.kicked = kicked == 1;
        for (const auto& option : spell.cost_options)   // MTGO cube: bargain
            if (choice.kicked && option.kind == cost_option_kind::kicker &&
                !read_sacrifices(b, player, static_cast<std::size_t>(option.sacrifice), choice))
                return false;
    }
    for (const auto& option : spell.cost_options) {
        if (option.kind == cost_option_kind::buyback) {
            std::cout << "Pay the buyback? 1 = yes, 0 = no > ";
            int paid;
            if (!read_int(paid)) return false;
            choice.buyback = paid == 1;
        } else if (option.kind == cost_option_kind::delve) {
            std::cout << "Delve: how many graveyard cards to exile? > ";
            int count;
            if (!read_int(count)) return false;
            if (!read_card_picks(b.players[player].graveyard, count, "Graveyard index of a card to exile (delve) > ",
                                 choice.delve_ids))
                return false;
        }
    }
    if (spell.has_keyword(keyword::improvise)) {   // lane U
        std::cout << "Improvise: how many untapped artifacts to tap? > ";
        int count;
        if (!read_int(count)) return false;
        const auto& field = b.players[player].battlefield;
        for (int i = 0; i < count; ++i) {
            std::cout << "Battlefield index of an artifact to tap > ";
            int index;
            if (!read_int(index)) return false;
            choice.tap_ids.push_back(index >= 0 && static_cast<std::size_t>(index) < field.size() ? field[index].id : 0);
        }
    }
    return true;
}

// A spell's discard, graveyard exile and life additional costs, and a choice between additional
// costs ("sacrifice a creature or discard a card"). False if input ended.
static bool read_additional_costs(const Battle& b, int player, const card& spell, cost_choice& choice) {
    std::vector<additional_cost> paid = spell.additional_costs;
    if (!spell.additional_choices.empty()) {
        std::cout << "Additional cost:";
        for (const auto& each : spell.additional_choices) {
            static const char* const names[] = {"sacrifice", "discard", "exile from graveyard", "pay life"};
            std::cout << ' ' << each.position << " = " << names[static_cast<int>(each.kind)] << ' ' << each.amount;
        }
        std::cout << " > ";
        if (!read_int(choice.additional_choice)) return false;
        for (const auto& each : spell.additional_choices)
            if (each.position == choice.additional_choice) paid.push_back(each);
    }
    for (const auto& each : paid) {
        if (each.kind == additional_cost_kind::sacrifice && !read_sacrifices(b, player, 1, choice)) return false;
        if (each.kind == additional_cost_kind::discard &&
            !read_card_picks(b.players[player].hand, each.amount, "Hand index of a card to discard > ", choice.discard_ids))
            return false;
        if (each.kind == additional_cost_kind::exile_graveyard &&
            !read_card_picks(b.players[player].graveyard, each.amount, "Graveyard index of a card to exile > ",
                             choice.exile_ids))
            return false;
    }
    return true;
}

// Asks for `count` card indexes in a hand or graveyard. False if input ended; an index that names
// nothing is passed on as ID 0, which the engine refuses.
static bool read_card_picks(const std::vector<card_instance>& cards, int count, const char* prompt,
                            std::vector<int>& ids) {
    for (int i = 0; i < count; ++i) {
        std::cout << prompt;
        int index;
        if (!read_int(index)) return false;
        const bool exists = index >= 0 && static_cast<std::size_t>(index) < cards.size();
        ids.push_back(exists ? cards[index].id : 0);
    }
    return true;
}

static bool do_activation(Battle& b, int player) {
    int index, ability_index;
    if (!read_int(index) || !read_int(ability_index)) return false;
    const auto& field = b.players[player].battlefield;
    if (index < 0 || static_cast<std::size_t>(index) >= field.size()) {
        std::cout << "No permanent at that index.\n";
        return true;
    }
    const auto& source = field[index];
    const auto lent_ones = lent_abilities(b, source);   // MTGO cube
    const auto lent = std::find_if(lent_ones.begin(), lent_ones.end(), [&](const lent_ability& each) { return each.index == ability_index; });
    if (lent == lent_ones.end() && !has_printed_abilities(b, source) && source.gained_abilities.empty()) {
        std::cout << "That permanent has lost its printed abilities.\n";
        return true;
    }
    const card_ref ability_card = lent == lent_ones.end() ? source.source : lent->source;
    const int own_index = lent == lent_ones.end() ? ability_index : lent->own_index;
    const auto& abilities = ability_card->activated_abilities;
    const auto ability = std::find_if(abilities.begin(), abilities.end(), [own_index](const auto& definition) {
        return definition.index == own_index;
    });
    if (ability == abilities.end()) {
        std::cout << "No ability at that index.\n";
        return true;
    }
    std::vector<target> targets;
    activation_payment payment;
    if (ability->mana.x_count > 0) {
        std::cout << "X > ";
        if (!read_int(payment.choice.x)) return false;
    }
    if (!read_ability_modes(mode_rule_of(source.source, effect_event::activated, ability_index), payment.choice.modes))
        return false;
    const auto& rows = source.source->effects;
    if (std::any_of(rows.begin(), rows.end(), [&](const effect& row) {
            return row.targets_x && row.event == effect_event::activated && row.ability_index == ability_index;
        })) {   // "X target lands": one target for each
        if (!read_target_specs(targets_needed(source.source, effect_event::activated, ability_index, 0,
                                              payment.choice.modes,
                                              static_cast<std::size_t>(std::max(payment.choice.x, 0))), targets))
            return false;
    } else if (!read_targets(source.source, effect_event::activated, targets, ability_index, payment.choice.modes)) {
        return false;
    }
    if (ability->loyalty_x) {
        std::cout << "X (loyalty to remove) > ";
        if (!read_int(payment.choice.x)) return false;
    }
    if (ability->waterbend) {   // lane Y
        std::cout << "Waterbend: how many untapped artifacts and creatures to tap? > ";
        int count;
        if (!read_int(count)) return false;
        for (int i = 0; i < count; ++i) {
            std::cout << "Battlefield index of a permanent to tap > ";
            int tapped;
            if (!read_int(tapped)) return false;
            payment.choice.tap_ids.push_back(tapped >= 0 && static_cast<std::size_t>(tapped) < field.size() ? field[tapped].id : 0);
        }
    }
    if (ability->tap_filter) {   // lane Y
        std::cout << "Battlefield index of the permanent to tap > ";
        int tapped;
        if (!read_int(tapped)) return false;
        if (tapped >= 0 && static_cast<std::size_t>(tapped) < field.size()) payment.choice.tap_ids.push_back(field[tapped].id);
    }
    if (ability->crew > 0) {
        std::cout << (ability->saddle ? "Saddle " : "Crew ") << ability->crew << ": how many creatures tap? ";
        int count;
        if (!read_int(count)) return false;
        for (int i = 0; i < count; ++i) {
            std::cout << "Battlefield index of a creature to tap > ";
            int crew;
            if (!read_int(crew)) return false;
            if (crew >= 0 && static_cast<std::size_t>(crew) < field.size()) payment.choice.tap_ids.push_back(field[crew].id);
        }
    }
    if (!read_sacrifices(b, player, ability->sacrifices.size(), payment.choice)) return false;
    const auto& state = b.players[player];
    if (!read_card_picks(state.hand, ability->discard_cost, "Hand index of the card to discard > ",
                         payment.choice.discard_ids) ||
        !read_card_picks(state.graveyard, ability->exile_graveyard_cost, "Graveyard index of the card to exile > ",
                         payment.choice.exile_ids))
        return false;
    if (!activate_ability(b, player, source.id, ability_index, targets, payment))
        std::cout << "Can't activate that ability.\n";
    return true;
}

static bool do_library_search(Battle& b, int player) {
    const auto search = library_search_for(b, player);
    if (!search) return false;
    std::cout << "Player " << player << ", choose a card from your library (-1 to find nothing).\n";
    for (std::size_t i = 0; i < search->options.size(); ++i)
        std::cout << i << ": " << search->options[i].name << '\n';
    int index;
    if (!read_int(index)) return false;
    std::optional<int> object;
    if (index >= 0 && static_cast<std::size_t>(index) < search->options.size())
        object = search->options[index].object_id;
    if ((index != -1 && !object) || !choose_library_card(b, player, search->request_id, object))
        std::cout << "Invalid library choice.\n";
    return true;
}

// Reads the new order of `group` as card numbers from `cards`, top first.
static bool read_order(const library_look_view& look, std::vector<int>& group, const char* label) {
    if (group.size() < 2) return true;
    std::cout << "Order for " << label << " (card numbers, top first):";
    for (int id : group)
        for (std::size_t i = 0; i < look.cards.size(); ++i)
            if (look.cards[i].object_id == id) std::cout << ' ' << i;
    std::cout << '\n';
    std::vector<int> ordered;
    for (std::size_t n = 0; n < group.size(); ++n) {
        int index;
        if (!read_int(index)) return false;
        if (index >= 0 && static_cast<std::size_t>(index) < look.cards.size())
            ordered.push_back(look.cards[index].object_id);
    }
    group = ordered;   // an invalid order is rejected by choose_library_look
    return true;
}

static bool do_permitted_cast(Battle& b, int player);
static std::optional<bool> do_mana_command(Battle& b, int player, const std::string& cmd);

static bool do_optional_choice(Battle& b, int player) {
    const auto choice = optional_choice_for(b, player);
    if (!choice) return false;
    if (choice->cast_object_id != 0) {   // "You may cast that card": now, as the ability resolves
        show_board(b, player);
        std::cout << "Player " << player << ", " << choice->source_name << ": you may " << choice->action
                  << " (card ID " << choice->cast_object_id << ") now.\n"
                  << "Commands: cast-permitted <card ID>, decline, tap <battlefield index>, "
                     "mana <battlefield index> <ability> <option>, mana-hand <hand index> <ability> <option>\n> ";
        std::string cmd;
        if (!(std::cin >> cmd)) return false;
        if (cmd == "decline") {
            choose_optional(b, player, choice->request_id, false);
            return true;
        }
        if (cmd == "cast-permitted") return do_permitted_cast(b, player);
        if (const auto result = do_mana_command(b, player, cmd)) return *result;
        std::cout << "Unknown command.\n";
        return true;
    }
    std::cout << "Player " << player << ", " << choice->source_name << ": do you want to " << choice->action
              << "? (1 = yes, 0 = no): ";
    int answer;
    if (!read_int(answer)) return false;
    if ((answer != 0 && answer != 1) || !choose_optional(b, player, choice->request_id, answer == 1))
        std::cout << "Invalid choice.\n";
    return true;
}

static bool do_color_choice(Battle& b, int player) {
    const auto choice = color_choice_for(b, player);
    if (!choice) return false;
    std::cout << "Player " << player << ", " << choice->source_name << ": choose a color (1 = white, 2 = blue, "
              << "3 = black, 4 = red, 5 = green" << (choice->allow_colorless ? ", 0 = colorless" : "") << "): ";
    int answer;
    if (!read_int(answer)) return false;
    const color_mask color = answer >= 1 && answer <= 5 ? color_mask{1} << (answer - 1) : 0;
    if ((answer < 0 || answer > 5) || !choose_color(b, player, choice->request_id, color))
        std::cout << "Invalid choice.\n";
    return true;
}

// Reads up to `count` indexes into a list of `size` (at least `min`; -1 stops early).
static std::optional<std::vector<int>> read_picks(int count, int min, std::size_t size) {
    std::vector<int> picks;
    for (int n = 0; n < count; ++n) {
        int index;
        if (!read_int(index)) return std::nullopt;
        if (index == -1 && n >= min) break;
        if (index >= 0 && static_cast<std::size_t>(index) < size) picks.push_back(index);
    }
    return picks;
}

static bool do_hand_choice(Battle& b, int player) {
    const auto choice = hand_choice_for(b, player);
    if (!choice) return false;
    if (choice->put_onto_battlefield)
        std::cout << "Player " << player << ", choose up to " << choice->count
                  << " marked card(s) from your hand to put onto the battlefield (-1 to stop).\n";
    else if (choice->to_library_top)
        std::cout << "Player " << player << ", choose exactly " << choice->count
                  << " card(s) from your hand to put on top of your library, the new top card first.\n";
    else
        std::cout << "Player " << player << ", choose exactly " << choice->count << " marked card(s) from "
                  << (choice->owner == player ? "your hand" : "player " + std::to_string(choice->owner) + "'s hand")
                  << " to discard.\n";
    for (std::size_t i = 0; i < choice->cards.size(); ++i)
        std::cout << i << ": " << choice->cards[i].name << (choice->cards[i].eligible ? " *" : "") << '\n';
    const auto indexes = read_picks(choice->count, choice->min, choice->cards.size());
    if (!indexes) return false;
    std::vector<int> picks;
    for (int index : *indexes) picks.push_back(choice->cards[index].object_id);
    if (!choose_hand_cards(b, player, choice->request_id, picks)) std::cout << "Invalid choice.\n";
    return true;
}

static bool do_permanent_choice(Battle& b, int player) {
    const auto choice = permanent_choice_for(b, player);
    if (!choice) return false;
    if (choice->purpose == permanent_choice_purpose::sacrifice) {
        std::cout << "Player " << player << ", choose exactly " << choice->count << " permanent(s) to sacrifice.\n";
    } else if (choice->purpose == permanent_choice_purpose::keep) {
        std::cout << "Player " << player << ", keep one each of:";
        for (const auto& category : choice->categories) std::cout << ' ' << category;
        std::cout << " (" << choice->min << " in all, each for a different one). The rest are sacrificed.\n";
    } else if (choice->purpose == permanent_choice_purpose::pile) {
        std::cout << "Player " << player << ", choose the permanents of the first pile (-1 to stop). The rest "
                     "are the second pile.\n";
    } else if (choice->purpose == permanent_choice_purpose::vote) {   // lane O: will of the council
        std::cout << "Player " << player << ", vote for one permanent. Each with the most votes is exiled.\n";
    } else if (choice->purpose == permanent_choice_purpose::proliferate) {   // lane V
        std::cout << "Player " << player << ", proliferate: choose any number of permanents (-1 to stop). Each "
                     "gets another counter of each kind already there.\n";
    } else if (choice->purpose == permanent_choice_purpose::opponent_permanent) {   // lane X: Chaos Defiler
        std::cout << "Player " << player << ", choose " << choice->count << " of that player's permanent(s).\n";
    } else if (choice->purpose == permanent_choice_purpose::counters) {   // lane Q: amass
        std::cout << "Player " << player << ", choose " << choice->count << " permanent(s) to put the counters on.\n";
    } else
        std::cout << "Player " << player << ", choose up to " << choice->count << " permanent(s) to "
                  << (choice->purpose == permanent_choice_purpose::tap ? "tap" : "untap") << " (-1 to stop).\n";
    for (std::size_t i = 0; i < choice->options.size(); ++i) std::cout << i << ": " << choice->options[i].name << '\n';
    const auto indexes = read_picks(choice->count, choice->min, choice->options.size());
    if (!indexes) return false;
    std::vector<int> picks;
    for (int index : *indexes) picks.push_back(choice->options[index].object_id);
    if (!choose_permanents(b, player, choice->request_id, picks)) std::cout << "Invalid choice.\n";
    return true;
}

static bool do_library_look(Battle& b, int player) {
    const auto look = library_look_for(b, player);
    if (!look) return false;
    const char* allowed = "";
    switch (look->spec.mode) {
        case look_mode::scry: allowed = "0 = top, 1 = bottom"; break;
        case look_mode::surveil: allowed = "0 = top, 2 = graveyard"; break;
        case look_mode::arrange: allowed = "0 = top"; break;
        case look_mode::take:
            allowed = look->spec.take_to_top ? "0 = top, 1 = bottom"   // lane Q: keep_top
                      : look->spec.rest_to_graveyard ? "2 = graveyard, 3 = hand" : "1 = bottom, 3 = hand";
            break;
    }
    std::cout << "Player " << player << ", you look at the top of your library (top card first).\n";
    if (look->spec.hideaway)   // lane V
        std::cout << "Hideaway: the card you mark 3 is exiled face down; the rest go on the bottom in a random order.\n";
    else if (look->spec.take_to_battlefield)   // lane V: "3 = hand" picks go onto the battlefield
        std::cout << "All of them are milled; the cards you mark 3 go from the graveyard onto the battlefield.\n";
    else if (look->spec.mill_first)   // lane O: all of them are milled, then the hand picks come back
        std::cout << "All of them are milled; the cards you put into your hand return from the graveyard.\n";
    if (look->spec.mode == look_mode::take)
        std::cout << (look->spec.take_optional ? "Put up to " : "Put exactly ") << look->must_take
                  << " marked card(s) " << (look->spec.take_to_top ? "on top of your library" : "into your hand")
                  << (look->spec.one_per_card_type ? ", each for a different card type" : "")   // lane Q (Atraxa)
                  << (look->spec.bottom_random ? "; the rest go on the bottom in a random order" : "") << ".\n";
    for (std::size_t i = 0; i < look->cards.size(); ++i)
        std::cout << i << ": " << look->cards[i].name << (look->cards[i].can_take ? " *" : "") << '\n';
    std::cout << "Destination for each card in turn (" << allowed << "):\n";
    library_look_choice choice;
    for (const auto& each : look->cards) {
        int where;
        if (!read_int(where)) return false;
        auto* group = where == 0 ? &choice.top : where == 1 ? &choice.bottom :
                      where == 2 ? &choice.graveyard : where == 3 ? &choice.hand : nullptr;
        if (group) group->push_back(each.object_id);
    }
    if (!read_order(*look, choice.top, "the top")) return false;
    if (!look->spec.bottom_random && !read_order(*look, choice.bottom, "the bottom")) return false;
    if (look->spec.may_shuffle) {
        std::cout << "Shuffle your library afterwards? (1 = yes, 0 = no): ";
        int shuffle;
        if (!read_int(shuffle)) return false;
        choice.shuffle = shuffle == 1;
    }
    if (!choose_library_look(b, player, look->request_id, choice)) std::cout << "Invalid choice.\n";
    return true;
}

static bool do_graveyard_cast(Battle& b, int player) {
    int id;
    if (!read_int(id)) return false;
    const auto location = engine_detail::locate_card(b, id);
    if (!location || location->area != zone::graveyard || location->player != player) {
        std::cout << "No card with that ID in your graveyard.\n";
        return true;
    }
    const card& definition = b.players[player].graveyard[location->index].source;
    if (definition.has_type(card_type::land)) {   // with Crucible of Worlds or Yawgmoth's Will
        if (!cast_from_graveyard(b, player, id, {}, std::nullopt, {}))
            std::cout << "Can't play that land from the graveyard.\n";
        return true;
    }
    const bool any_card = may_play_from_graveyard(b, player);   // "you may cast spells from your graveyard"
    // Retrace from an emblem (Wrenn and Six) or a static ability (Six): a land card is discarded as
    // well. Lane Q: escape from a static ability (Underworld Breach): other cards are exiled.
    // Lane U (Lurrus): once each turn, for its mana cost; used ahead of a granted retrace or escape.
    const bool lurrus = !definition.cast_from_graveyard && !any_card &&
        (graveyard_cast_source(b, player, definition) != 0 ||
         has_mayhem(b, player, b.players[player].graveyard[location->index]));   // lane Y: or mayhem
    bool retrace = !lurrus && !definition.cast_from_graveyard && !any_card && has_granted_retrace(b, player, definition);
    const int granted_escape = !lurrus && !definition.cast_from_graveyard && !any_card
        ? granted_escape_exiles(b, player, definition) : 0;
    if (retrace && granted_escape > 0) {
        std::cout << "Cast it with: 0 = retrace (discard a land card), 1 = escape (exile " << granted_escape
                  << " other cards) > ";
        int pick;
        if (!read_int(pick)) return false;
        retrace = pick == 0;
    }
    if (!definition.cast_from_graveyard && !any_card && !retrace && granted_escape == 0 && !lurrus) {
        std::cout << "That card has no graveyard casting permission.\n";
        return true;
    }
    std::vector<target> targets;
    cost_choice choice;
    if (definition.cast_from_graveyard && any_card) {
        std::cout << "Cast it for: 0 = its graveyard cost (flashback or escape), 1 = its mana cost > ";
        int printed;
        if (!read_int(printed)) return false;
        choice.graveyard_play = printed == 1;
    }
    const bool printed_cost = !definition.cast_from_graveyard || choice.graveyard_play;
    if (!read_modes(b, player, definition, choice)) return false;
    if (!read_targets(definition, effect_event::cast, targets, 1, choice.modes, &choice.division, &choice.x, true))
        return false;
    if (retrace) {
        if (!read_card_picks(b.players[player].hand, 1, "Hand index of a land card to discard (retrace) > ",
                             choice.discard_ids))
            return false;
    } else if (granted_escape > 0) {
        if (!read_card_picks(b.players[player].graveyard, granted_escape,
                             "Graveyard index of another card to exile (escape) > ", choice.exile_ids))
            return false;
    } else if (printed_cost) {   // the card as printed, as if from hand
        if ((definition.cost.x_count > 0 || definition.x_life_cost) && !has_x_targets(definition, effect_event::cast, 1)) {
            std::cout << (definition.x_life_cost ? "X (life to pay): " : "X: ");
            if (!read_int(choice.x)) return false;
        }
        if (!read_sacrifices(b, player, definition.additional_sacrifices.size(), choice)) return false;
        if (!read_additional_costs(b, player, definition, choice)) return false;
        if (!read_cost_options(b, player, definition, choice)) return false;
    } else if (definition.cast_from_graveyard->escape_types > 0) {   // MTGO cube (Nethergoyf)
        std::cout << "How many other cards to exile (" << definition.cast_from_graveyard->escape_types << " card types among them) > ";
        int count;
        if (!read_int(count) || !read_card_picks(b.players[player].graveyard, std::max(count, 0),
                                                 "Graveyard index of another card to exile (escape) > ", choice.exile_ids))
            return false;
    } else if (definition.cast_from_graveyard->escape_exiles > 0 &&
               !read_card_picks(b.players[player].graveyard, definition.cast_from_graveyard->escape_exiles,
                                "Graveyard index of another card to exile (escape) > ", choice.exile_ids)) {
        return false;
    }
    if (!cast_from_graveyard(b, player, id, targets, std::nullopt, choice))
        std::cout << "Can't cast that card from the graveyard.\n";
    return true;
}

// "play-top": play or cast the top card of your library (lane Y, Bolas's Citadel); a card with an
// adventure or a second castable face is asked about.
static bool do_play_top(Battle& b, int player) {
    if (!may_look_at_library_top(b, player) || b.players[player].library.empty()) {
        std::cout << "You can't play cards from the top of your library.\n";
        return true;
    }
    const auto& top = b.players[player].library.back();
    const int id = top.id;
    const card_ref whole = top.source;
    cost_choice choice;
    if (whole->face_card && (whole->face == face_kind::adventure || castable_back(whole->face))) {
        std::cout << "Cast it as: 0 = " << whole->card_name << ", 1 = " << whole->face_card->card_name << " > ";
        int face;
        if (!read_int(face)) return false;
        choice.adventure = face == 1 && whole->face == face_kind::adventure;
        choice.back_face = face == 1 && castable_back(whole->face);
    }
    const card& definition = choice.adventure || choice.back_face ? *whole->face_card : whole.get();
    std::vector<target> targets;
    if (!definition.has_type(card_type::land)) {
        if (!read_modes(b, player, definition, choice)) return false;
        if (!read_targets(definition, effect_event::cast, targets, 1, choice.modes, &choice.division, &choice.x, true))
            return false;
        if (!read_sacrifices(b, player, definition.additional_sacrifices.size(), choice)) return false;
        if (!read_additional_costs(b, player, definition, choice)) return false;
        if (!read_cost_options(b, player, definition, choice)) return false;
    }
    if (!cast_from_graveyard(b, player, id, targets, std::nullopt, choice))
        std::cout << "Can't play that card now.\n";
    return true;
}

// "activate-graveyard <card ID> <ability index>": an ability that exiles its card from your graveyard.
static bool do_graveyard_activation(Battle& b, int player) {
    int id, ability_index;
    if (!read_int(id) || !read_int(ability_index)) return false;
    const auto location = engine_detail::locate_card(b, id);
    if (!location || location->area != zone::graveyard || location->player != player) {
        std::cout << "No card with that ID in your graveyard.\n";
        return true;
    }
    const card& definition = b.players[player].graveyard[location->index].source;
    const auto& abilities = definition.activated_abilities;
    const auto ability = std::find_if(abilities.begin(), abilities.end(), [ability_index](const auto& each) {
        return each.index == ability_index && each.from_graveyard;
    });
    if (ability == abilities.end()) {
        std::cout << "No graveyard ability at that index.\n";
        return true;
    }
    std::vector<target> targets;
    if (!read_targets(definition, effect_event::activated, targets, ability_index)) return false;
    if (!activate_ability(b, player, id, ability_index, targets, {}))
        std::cout << "Can't activate that ability.\n";
    return true;
}

// "ninjutsu <hand index> <battlefield index>" (lane Y): return that unblocked attacker to put the hand card
// onto the battlefield tapped and attacking.
static bool do_ninjutsu(Battle& b, int player) {
    int index, attacker;
    if (!read_int(index) || !read_int(attacker)) return false;
    const auto& state = b.players[player];
    bool done = false;
    if (index >= 0 && static_cast<std::size_t>(index) < state.hand.size() && attacker >= 0 &&
        static_cast<std::size_t>(attacker) < state.battlefield.size()) {
        const card_ref definition = state.hand[index].source;
        const int id = state.hand[index].id;
        activation_payment payment;
        payment.choice.return_ids = {state.battlefield[attacker].id};
        for (const auto& ability : definition->activated_abilities)
            if (ability.ninjutsu && !done) done = activate_ability(b, player, id, ability.index, {}, payment);
    }
    if (!done) std::cout << "Can't use ninjutsu that way now.\n";
    return true;
}

// "adventure <hand index>": cast an adventurer card as its adventure.
static bool do_adventure(Battle& b, int player) {
    int i;
    if (!read_int(i)) return false;
    const Player& p = b.players[player];
    if (i < 0 || static_cast<std::size_t>(i) >= p.hand.size() || p.hand[i].source->face != face_kind::adventure) {
        std::cout << "No adventurer card at " << i << ".\n";
        return true;
    }
    std::vector<target> targets;
    cost_choice choice;
    choice.adventure = true;
    if (!read_targets(*p.hand[i].source->face_card, effect_event::cast, targets)) return false;
    if (!play_card(b, player, i, targets, choice)) std::cout << "Can't cast that adventure.\n";
    return true;
}

// "back-face <hand index>": cast a modal double-faced card as its back face.
static bool do_back_face(Battle& b, int player) {
    int i;
    if (!read_int(i)) return false;
    const Player& p = b.players[player];
    if (i < 0 || static_cast<std::size_t>(i) >= p.hand.size() || !castable_back(p.hand[i].source->face)) {
        std::cout << "No modal double-faced card at " << i << ".\n";
        return true;
    }
    std::vector<target> targets;
    cost_choice choice;
    choice.back_face = true;
    if (!read_targets(*p.hand[i].source->face_card, effect_event::cast, targets)) return false;
    if (!play_card(b, player, i, targets, choice)) std::cout << "Can't cast that face.\n";
    return true;
}

// "cast-prepared <battlefield index>": cast a copy of a prepared permanent's spell.
static bool do_prepared_cast(Battle& b, int player) {
    int i;
    if (!read_int(i)) return false;
    const Player& p = b.players[player];
    if (i < 0 || static_cast<std::size_t>(i) >= p.battlefield.size() || !p.battlefield[i].prepared) {
        std::cout << "No prepared permanent at " << i << ".\n";
        return true;
    }
    std::vector<target> targets;
    if (!read_targets(*p.battlefield[i].source->face_card, effect_event::cast, targets)) return false;
    if (!cast_prepared(b, player, p.battlefield[i].id, targets)) std::cout << "Can't cast that spell now.\n";
    return true;
}

static bool do_permitted_cast(Battle& b, int player) {
    int id;
    if (!read_int(id)) return false;
    const auto options = temporary_cast_options(b, player, id);
    const auto location = engine_detail::locate_card(b, id);
    const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
    if (options.empty() || !object) {
        std::cout << "You have no temporary permission to cast that card.\n";
        return true;
    }
    int permission = options.front().id;
    if (options.size() > 1) {
        std::cout << "Choose a permission ID";
        for (const auto& option : options) std::cout << ' ' << option.id;
        std::cout << " > ";
        if (!read_int(permission)) return false;
    }
    std::vector<target> targets;
    cost_choice choice;
    if (!read_modes(b, player, object->source, choice)) return false;
    if (!read_targets(object->source, effect_event::cast, targets, 1, choice.modes)) return false;
    // While an ability resolves ("You may cast that card"), it is cast as part of that.
    const auto asked = optional_choice_for(b, player);
    if (asked && asked->cast_object_id != 0
            ? !cast_during_resolution(b, player, id, targets, std::nullopt, permission, choice)
            : !cast_with_permission(b, player, id, targets, std::nullopt, permission, choice))
        std::cout << "Can't cast that card with this permission.\n";
    return true;
}

// The mana commands, shared by priority and payments. Nothing if `cmd` isn't one of them;
// otherwise whether input can continue.
static std::optional<bool> do_mana_command(Battle& b, int player, const std::string& cmd) {
    const Player& p = b.players[player];
    if(cmd == "mana" || cmd == "mana-hand"){
        int index, ability, option;
        if(!read_int(index) || !read_int(ability) || !read_int(option)) return false;
        const bool from_hand = cmd == "mana-hand";
        const std::size_t size = from_hand ? p.hand.size() : p.battlefield.size();
        if (index < 0 || static_cast<std::size_t>(index) >= size) {
            std::cout << "Nothing at " << index << ".\n";
            return true;
        }
        const int id = from_hand ? p.hand[index].id : p.battlefield[index].id;
        cost_choice choice;
        if (!from_hand)   // lane W: "Tap an untapped artifact you control"
            for (const auto& each : mana_abilities_of(b, p.battlefield[index]))
                if (each.index == ability && each.tap_cost) {
                    std::cout << "Battlefield index of the permanent to tap > ";
                    int tapped;
                    if (!read_int(tapped)) return false;
                    const bool exists = tapped >= 0 && static_cast<std::size_t>(tapped) < p.battlefield.size();
                    choice.tap_ids.push_back(exists ? p.battlefield[tapped].id : 0);
                }
        if (!activate_mana_ability(b, player, id, ability, option, std::nullopt, choice))
            std::cout << "Can't activate that.\n";
        return true;
    }
    if(cmd == "tap"){
        int i;
        if(!read_int(i)) return false;
        if(!tap_for_mana(b, player, i)) std::cout << "Can't tap that.\n";
        return true;
    }
    return std::nullopt;
}

static bool do_mana_payment(Battle& b, int player) {
    const auto request = mana_payment_for(b, player);
    if (!request) return false;
    show_board(b, player);
    if (request->spell_name.empty())   // "you may pay {4}"
        std::cout << "Player " << player << ", " << request->source_name << ": you may pay " << mana_text(request->cost)
                  << ".\n";
    else
        std::cout << "Player " << player << ", " << request->source_name << " counters " << request->spell_name
                  << " unless you pay " << mana_text(request->cost) << ".\n";
    std::cout << "Commands: pay, decline, tap <battlefield index>, mana <battlefield index> <ability> <option>, "
                 "mana-hand <hand index> <ability> <option>\n> ";
    std::string cmd;
    if (!(std::cin >> cmd)) return false;
    if (cmd == "pay" || cmd == "decline") {
        if (!choose_mana_payment(b, player, request->request_id, cmd == "pay")) std::cout << "You can't pay that.\n";
        return true;
    }
    if (const auto result = do_mana_command(b, player, cmd)) return *result;
    std::cout << "Unknown command.\n";
    return true;
}

static bool do_priority(Battle& b, int player){
    const Player& p = b.players[player];
    show_board(b, player);
    for (const auto& entry : b.priority.stack)
        std::cout << "Stack " << entry.id << ": " << entry.source->card_name
                  << (entry.kind != stack_entry_kind::spell ? " (ability)" : "") << '\n';

    std::cout << "Player " << player << " has priority.\n"
              << "Commands: play <hand index>, tap <battlefield index>, "
                 "mana <battlefield index> <ability> <option>, mana-hand <hand index> <ability> <option>, "
                 "activate <battlefield index> <ability index>, cast-graveyard <card ID> (or play a land from it), play-top, ninjutsu <hand index> <battlefield index>, "
                 "activate-graveyard <card ID> <ability index>, "
                 "cast-permitted <card ID>, adventure <hand index>, back-face <hand index>, cast-prepared <battlefield index>, "
                 "plot <hand index>, companion, pass\n> ";
    std::string cmd;
    if(!(std::cin >> cmd)) return false;

    if(cmd == "pass" || cmd == "next"){
        pass_priority(b, player);
    } else if(cmd == "activate"){
        return do_activation(b, player);
    } else if (cmd == "cast-graveyard") {
        return do_graveyard_cast(b, player);
    } else if (cmd == "ninjutsu") {   // lane Y
        return do_ninjutsu(b, player);
    } else if (cmd == "play-top") {   // lane Y
        return do_play_top(b, player);
    } else if (cmd == "activate-graveyard") {
        return do_graveyard_activation(b, player);
    } else if (cmd == "cast-permitted") {
        return do_permitted_cast(b, player);
    } else if (cmd == "adventure") {
        return do_adventure(b, player);
    } else if (cmd == "back-face") {
        return do_back_face(b, player);
    } else if (cmd == "face-up") {   // lane Y: face-up <object ID>: turn a manifested creature card face up
        int id;
        if (!read_int(id)) return false;
        const permanent* object = find_permanent(b, id);
        if (object && object->manifested && object->controller == player) {
            const card& real = object->whole_card;
            cost_choice choice;
            choice.hybrid.assign(real.cost.hybrid.size(), 0);
            choice.phyrexian_life.assign(static_cast<std::size_t>(real.cost.phyrexian_count()), false);
            const std::string name = real.card_name, cost = mana_text(real.cost);
            if (!turn_face_up(b, player, id, std::nullopt, choice))
                std::cout << name << " can't be turned face up now (a creature card, for " << cost << ").\n";
        } else {
            std::cout << "That isn't a face-down permanent of yours.\n";
        }
        return true;
    } else if (cmd == "plot") {   // lane U: plot <hand index>
        int i;
        if (!read_int(i)) return false;
        if (i < 0 || static_cast<std::size_t>(i) >= p.hand.size() || !plot_card(b, player, p.hand[i].id))
            std::cout << "Can't plot that card now.\n";
        return true;
    } else if (cmd == "companion") {   // pay {3}: your companion goes to your hand
        if (!companion_to_hand(b, player)) std::cout << "You have no companion to take, or can't pay {3} for it now.\n";
        return true;
    } else if (cmd == "cast-prepared") {
        return do_prepared_cast(b, player);
    } else if (const auto result = do_mana_command(b, player, cmd)) {
        return *result;
    } else if(cmd == "play"){
        int i;
        if(!read_int(i)) return false;
        // check the index BEFORE using p.hand[i], or a bad number crashes
        if(i < 0 || static_cast<std::size_t>(i) >= p.hand.size()){
            std::cout << "No card at " << i << ".\n";
            return true;
        }
        std::vector<target> targets;
        cost_choice choice;
        // Lane Y: splice onto Arcane: the added effects' targets are asked with the spell's own.
        card spell = p.hand[i].source;
        if (spell.has_subtype("Arcane"))
            for (const auto& each : p.hand) {
                mana_cost cost;
                const auto merged = spliced_definition(b, player, p.hand[i].id, spell, {each.id}, cost);
                if (!merged) continue;
                std::cout << "Splice " << each.source->card_name << " onto it? 1 = yes, 0 = no > ";
                int splice;
                if (!read_int(splice)) return false;
                if (splice != 1) continue;
                choice.splice_ids.push_back(each.id);
                spell = *merged;
            }
        for (const auto& option : std::vector<cost_option>(spell.cost_options))
            if (option.kind == cost_option_kind::bestow) {   // lane Y
                std::cout << "Bestow it (cast it as an Aura for " << mana_text(option.mana) << ")? 1 = yes, 0 = no > ";
                int bestow;
                if (!read_int(bestow)) return false;
                if (bestow == 1) {
                    choice.option = option.position;
                    if (option.collect_evidence > 0) {   // MTGO cube
                        std::cout << "Collect evidence " << option.collect_evidence << ": how many cards from your graveyard? > ";
                        int cards;
                        if (!read_int(cards)) return false;
                        for (int n = 0; n < cards; ++n) {
                            int id;
                            std::cout << "Card ID: ";
                            if (!read_int(id)) return false;
                            choice.exile_ids.push_back(id);
                        }
                    }
                    spell = bestowed_definition(spell);
                }
            }
        if (!spell.overload_effects.empty()) {   // lane Y
            std::cout << "Overload it? 1 = yes, 0 = no > ";
            int overload;
            if (!read_int(overload)) return false;
            if (overload == 1) {
                for (const auto& option : spell.cost_options)
                    if (option.kind == cost_option_kind::overload) choice.option = option.position;
                spell = overloaded_definition(spell);
            }
        }
        if (!read_modes(b, player, *p.hand[i].source, choice)) return false;
        if (!read_targets(spell, effect_event::cast, targets, 1, choice.modes, &choice.division, &choice.x, true))
            return false;
        // Hybrid and Phyrexian symbols are paid with mana when possible, otherwise with life.
        if ((p.hand[i].source->cost.x_count > 0 || p.hand[i].source->x_life_cost) &&
            !has_x_targets(p.hand[i].source, effect_event::cast, 1)) {   // lane U: asked with the targets
            std::cout << (p.hand[i].source->x_life_cost ? "X (life to pay): " : "X: ");
            if (!read_int(choice.x)) return false;
        }
        if (!read_sacrifices(b, player, p.hand[i].source->additional_sacrifices.size(), choice)) return false;
        if (!read_additional_costs(b, player, *p.hand[i].source, choice)) return false;
        if (!spell.overloaded && !read_cost_options(b, player, *p.hand[i].source, choice)) return false;
        if(!play_card(b, player, i, targets, choice)) std::cout << "Can't play that.\n";
    } else {
        std::cout << "Unknown command.\n";
    }
    return true;
}

static bool anyone_can_attack(const Battle& b){
    for(const permanent& perm : b.players[b.active_player].battlefield)
        if(can_attack(b, perm)) return true;
    return false;
}

static bool do_attacks(Battle& b){
    if(!anyone_can_attack(b)) return declare_attackers(b, {});
    show_board(b, b.active_player);
    std::cout << "How many attackers? (0 = no attack) ";
    int count;
    if(!read_int(count)) return false;

    // A planeswalker the defender controls may be attacked instead of the player.
    const auto& defending = b.players[1 - b.active_player].battlefield;
    std::vector<int> walkers;
    for(std::size_t i = 0; i < defending.size(); ++i)
        if(current_has_type(b, defending[i], card_type::planeswalker)) walkers.push_back(defending[i].id);

    std::vector<int> attackers, attacked;
    for(int i = 0; i < count; ++i){
        std::cout << "Attacker's battlefield index: ";
        int index;
        if(!read_int(index)) return false;
        attackers.push_back(index);
        int walker = -1;
        if(!walkers.empty()){
            std::cout << "Attack the player (-1) or the defender's planeswalker at battlefield index: ";
            if(!read_int(walker)) return false;
        }
        attacked.push_back(walker >= 0 && static_cast<std::size_t>(walker) < defending.size()
                               ? defending[walker].id : 0);
    }

    // only move on if it worked; otherwise the loop asks again
    if(!declare_attackers(b, attackers, attacked)) std::cout << "Can't attack with those.\n";
    return true;
}

// Cleanup: if the active player has too many cards, they choose what to discard.
static bool do_discard(Battle& b){
    const Player& p = b.players[b.active_player];
    if(p.hand.size() <= hand_size_limit(b, b.active_player)){
        advance_step(b);             // nothing to discard
        return true;
    }
    const std::size_t extra = p.hand.size() - hand_size_limit(b, b.active_player);
    std::cout << "\nPlayer " << b.active_player << ", you have " << p.hand.size()
              << " cards. Discard " << extra << ":\n";
    show_hand(p);

    std::vector<int> picks;
    for(std::size_t i = 0; i < extra; ++i){
        int index;
        if(!read_int(index)) return false;
        picks.push_back(index);
    }
    // on success the hand is now small enough, and the next pass of the loop advances
    if(!discard_to_hand_size(b, picks)) std::cout << "Invalid choice, try again.\n";
    return true;
}

static bool anyone_attacking(const Battle& b){
    for(const permanent& perm : b.players[b.active_player].battlefield)
        if(perm.attacking) return true;
    return false;
}

static bool do_blocks(Battle& b){
    if(!anyone_attacking(b)) return declare_blockers(b, {});
    const int defender = 1 - b.active_player;
    const Player& attacking_player = b.players[b.active_player];
    show_board(b, defender);

    std::cout << "Player " << defender << ", how many blockers? (0 = no blocks) ";
    int count;
    if(!read_int(count)) return false;

    std::vector<block> blocks;
    for(int i = 0; i < count; ++i){
        std::cout << "Your blocker's index, then the attacker's index: ";
        int blocker_index, attacker_index;
        if(!read_int(blocker_index) || !read_int(attacker_index)) return false;
        // it came from the keyboard, so check it before using it
        if(attacker_index < 0 ||
           static_cast<std::size_t>(attacker_index) >= attacking_player.battlefield.size()){
            std::cout << "No attacker at " << attacker_index << ".\n";
            return true;   // asked again next time round
        }
        // block wants the attacker's id, not its index
        blocks.push_back(block{blocker_index, attacking_player.battlefield[attacker_index].id});
    }

    if(!declare_blockers(b, blocks)) std::cout << "Can't block like that.\n";
    return true;
}

static const char* replacement_name(zone_replacement_kind kind) {
    switch (kind) {
        case zone_replacement_kind::enter_tapped:
        case zone_replacement_kind::enter_tapped_unless_one_or_fewer_other_lands:
        case zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands:
        case zone_replacement_kind::enter_tapped_unless_first_three_turns:
        case zone_replacement_kind::enter_tapped_unless_control_basic: return "enter tapped";
        case zone_replacement_kind::pay_life_or_enter_tapped: return "pay life or enter tapped";
        case zone_replacement_kind::discard_land_or_graveyard: return "discard a land card or go to the graveyard";
        case zone_replacement_kind::permanents_enter_tapped: return "permanents enter tapped";
        case zone_replacement_kind::opponents_creatures_enter_tapped: return "enter tapped";
        case zone_replacement_kind::exile_uncast_creature: return "exile a creature that wasn't cast";
        case zone_replacement_kind::exile_opponents_graveyard_cards: return "exile a card headed to an opponent's graveyard";
        case zone_replacement_kind::exile_spell_on_exit: return "exile the spell as it leaves the stack";
        case zone_replacement_kind::exile_if_dies: return "exile the creature instead of it dying";
        case zone_replacement_kind::shuffle_into_library_instead: return "shuffle it into its owner's library instead";
        case zone_replacement_kind::exile_instead_of_graveyard: return "exile it instead of putting it into the graveyard";
        case zone_replacement_kind::enter_as_copy: return "enter as a copy";
        case zone_replacement_kind::enter_tapped_unless_control_subtype: return "enter tapped";
        case zone_replacement_kind::entry_choice: return "choose as it enters";   // lane V
    }
    return "";
}

static bool do_zone_choice(Battle& b, int player) {
    const auto choice = zone_choice_for(b, player);
    if (!choice) return false;
    std::cout << "Player " << player << ", choose for " << choice->moving_card_name << ".\n";
    if (choice->kind == zone_choice_kind::pay_life) {
        std::cout << "0. Enter tapped\n1. Pay " << choice->life_cost << " life\n";
    } else if (choice->kind == zone_choice_kind::discard_land) {
        std::cout << "0. Discard nothing (it goes to the graveyard)\n";
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            std::cout << i + 1 << ". Discard " << choice->options[i].source_name << " [" << choice->options[i].source_id
                      << "]\n";
    } else if (choice->kind == zone_choice_kind::copy) {   // lane S
        std::cout << "0. Enter as itself\n";
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            std::cout << i + 1 << ". Enter as a copy of " << choice->options[i].source_name << " ["
                      << choice->options[i].source_id << "]\n";
    } else if (choice->kind == zone_choice_kind::attack_target || choice->kind == zone_choice_kind::enchant) {
        std::cout << (choice->kind == zone_choice_kind::enchant ? "Choose what it enchants:\n" : "Choose what it attacks:\n");
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            std::cout << i << ". " << choice->options[i].source_name << " [" << choice->options[i].source_id << "]\n";
    } else if (choice->kind == zone_choice_kind::entry_choice) {   // lane V: "as this enters, choose ..."
        const char* what = choice->entry_kind == entry_choice_kind::player      ? "a player"
                           : choice->entry_kind == entry_choice_kind::card_name ? "a card name"
                           : choice->entry_kind == entry_choice_kind::color     ? "a color"
                                                                                 : "a basic land type";
        std::cout << "Choose " << what << ":\n";
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            std::cout << i << ". " << choice->options[i].source_name << "\n";
    } else {
        for (std::size_t i = 0; i < choice->options.size(); ++i) {
            const auto& option = choice->options[i];
            std::cout << i << ". " << option.source_name << " [" << option.source_id << "] "
                      << replacement_name(option.kind) << "\n";
        }
    }
    int selection;
    if (!read_int(selection)) return false;
    if (!choose_zone_replacement(b, player, choice->id, selection))
        std::cout << "Invalid choice, try again.\n";
    return true;
}

static bool do_game_event_choice(Battle& b, int player) {
    const auto choice = event_choice_for(b, player);
    if (!choice) return false;
    int selection = 0;
    std::vector<int> distribution;
    std::cout << "Player " << player << '\n';
    if (choice->kind == event_choice_kind::damage_distribution) {
        std::cout << "Distribute " << choice->amount_to_distribute << " points of prevention.\n";
        for (const auto& option : choice->options) {
            std::cout << option.description << " [" << option.source_id << "] (up to " << option.limit << ")\n";
            int amount;
            if (!read_int(amount)) return false;
            distribution.push_back(amount);
        }
    } else {
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            std::cout << i << ". " << choice->options[i].description << '\n';
        if (!read_int(selection)) return false;
    }
    if (!choose_game_event(b, player, choice->id, selection, distribution))
        std::cout << "Invalid choice, try again.\n";
    return true;
}

static bool do_combat_damage(Battle& b) {
    const auto choices = pending_combat_damage(b);
    if (choices.empty()) return assign_combat_damage(b, b.active_player, {});

    show_board(b, b.active_player);
    std::vector<combat_damage_assignment> assignments;
    for (const auto& choice : choices) {
        const permanent* attacker = find_permanent(b, choice.attacker_id);
        std::cout << "Assign " << choice.damage << " damage from " << attacker->source->card_name << ".\n";
        combat_damage_assignment assignment{choice.attacker_id, {}};
        for (const auto& option : choice.blockers) {
            const permanent* blocker = find_permanent(b, option.id);
            std::cout << "Damage to " << blocker->source->card_name << " (ID " << option.id;
            if (choice.can_damage_defender) std::cout << ", " << option.lethal_damage << " to trample over";
            std::cout << ") > ";
            int amount;
            if (!read_int(amount)) return false;
            assignment.blockers.push_back({option.id, amount});
        }
        if (choice.can_damage_defender) {
            std::cout << "Damage to Player " << 1 - b.active_player << " > ";
            if (!read_int(assignment.to_defender)) return false;
        }
        assignments.push_back(std::move(assignment));
    }
    if (!assign_combat_damage(b, b.active_player, assignments))
        std::cout << "Illegal damage assignment. Choose again.\n";
    return true;
}

int main(int argc, char* argv[]){
    Battle b;
    try {
        if (argc > 3) {
            std::cerr << "Usage: card-game [deck name [companion]]\n";
            return 1;
        }
        const auto deck = load_deck("cards.db", argc >= 2 ? argv[1] : "Red Green Starter");
        companion_choices companions;
        if (argc == 3) companions = {load_card("cards.db", argv[2]), load_card("cards.db", argv[2])};
        start_battle(b, deck, deck, std::random_device{}(), 0, companions);
    } catch (const std::exception& e){
        std::cout << "Could not load deck: " <<e.what() << "\n";
        return 1;
    }
    while(b.step ==turn_step::opening_hand){
        if (b.begin_choice) {   // lane Y (Gemstone Caverns)
            const int player = 1 - b.active_player;
            const auto& hand = b.players[player].hand;
            const auto card = std::find_if(hand.begin(), hand.end(), [](const auto& each) { return can_begin_with(each.source); });
            std::cout << "Player " << player << ": begin the game with " << card->source->card_name
                      << " on the battlefield, exiling another card from your hand? Its hand number, or -1 for no:\n";
            show_hand(b.players[player]);
            int index;
            if (!read_int(index)) return 1;
            if (index < 0) keep_hand(b, player);
            else if (static_cast<std::size_t>(index) >= hand.size() ||
                     !begin_with_card(b, player, card->id, hand.size() == 1 ? 0 : hand[index].id))
                std::cout << "Invalid choice, try again.\n";
            continue;
        }
        for(int player = 0; player < 2; ++player){
            if(b.players[player].kept_hand) continue;
            std::cout << "Player " << player << ":\n";
            show_hand(b.players[player]);
            std::cout << "(k)eep or (m)ull" <<std::endl;
            char choice;
            if(!(std::cin >> choice)) return 1;     // input ended: stop instead of looping forever
            if(choice == 'm'){
                mulligan(b, player);
            }
            else if (choice == 'k'){
                if(b.players[player].mulligans > 0){
                    show_hand(b.players[player]);
                    std::vector<int> picks;
                    std::cout << "Choose " << b.players[player].mulligans << " card(s) to put on the bottom:\n";
                    for(int i = 0; i < b.players[player].mulligans; ++i){
                        int index;
                        if(!read_int(index)) return 1;   // asks again if they type a letter
                        picks.push_back(index);
                    }
                    if(!put_on_bottom(b, player, picks)){
                        std::cout << "Invalid choice, try again.\n";
                        continue;   // skip keep_hand; they get asked again next round
                    }
                }
                keep_hand(b, player);
            }
        }   
    }
    // current_decision is the single source of truth for who acts next and how.
    for (game_decision decision = current_decision(b); decision.kind != decision_kind::finished;
         decision = current_decision(b)) {
        bool ok = true;
        switch (decision.kind) {
            case decision_kind::replacement: ok = do_zone_choice(b, decision.player); break;
            case decision_kind::game_event: ok = do_game_event_choice(b, decision.player); break;
            case decision_kind::library_search: ok = do_library_search(b, decision.player); break;
            case decision_kind::library_look: ok = do_library_look(b, decision.player); break;
            case decision_kind::hand_choice: ok = do_hand_choice(b, decision.player); break;
            case decision_kind::permanent_choice: ok = do_permanent_choice(b, decision.player); break;
            case decision_kind::optional_choice: ok = do_optional_choice(b, decision.player); break;
            case decision_kind::color_choice: ok = do_color_choice(b, decision.player); break;
            case decision_kind::mana_payment: ok = do_mana_payment(b, decision.player); break;
            case decision_kind::copy_targets: ok = do_copy_targets(b, decision.player); break;
            case decision_kind::trigger: ok = do_trigger_choice(b, decision.player); break;
            case decision_kind::priority: ok = do_priority(b, decision.player); break;
            case decision_kind::attackers: ok = do_attacks(b); break;   // shows the board itself
            case decision_kind::blockers: ok = do_blocks(b); break;     // shows the board to the defender
            case decision_kind::combat_damage: ok = do_combat_damage(b); break;
            case decision_kind::discard: ok = do_discard(b); break;     // down to the maximum hand size
            case decision_kind::advance: advance_step(b); break;        // no decision needed in this step
            case decision_kind::opening_hand:                           // handled before the loop
            case decision_kind::finished: break;
        }
        if (!ok) return 1;   // input ended
    }

    if(b.winner == draw_result) std::cout << "Draw!\n";
    else std::cout << "Player " << b.winner << " wins!\n";
}
