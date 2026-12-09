#include "abilities.h"
#include "cards.h"
#include "battle.h"
#include "combat.h"
#include "effects.h"
#include "zones.h"

#include <algorithm>
#include <exception>
#include <iostream>
#include <random>
#include <string>
#include <utility>

static void show_hand(const Player& p){
    for(std::size_t i = 0; i < p.hand.size(); ++i){
        const card& definition = p.hand[i].source;
        std::cout << i << ": " << definition.card_name;
        if(!definition.rules_text.empty()) std::cout << " (" << definition.rules_text << ")";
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
        std::cout << "  " << i << ": " << perm.source.card_name;
        if(perm.source.has_type(card_type::creature))
            std::cout << " " << current_power(b, perm) << "/" << current_toughness(b, perm);
        if(perm.tapped)    std::cout << " (tapped)";
        if(perm.attacking) std::cout << " (attacking)";
        if (!perm.source.activated_abilities.empty()) {
            std::cout << " (abilities";
            for (const auto& ability : perm.source.activated_abilities) std::cout << ' ' << ability.index;
            std::cout << ')';
        }
        std::cout << "\n";
    }
}

static void show_mana(const mana_pool& m){
    std::cout << "Mana: W" << m.white << " U" << m.blue << " B" << m.black
              << " R" << m.red << " G" << m.green << " C" << m.colorless << "\n";
}

static void show_board(const Battle& b, int acting){
    std::cout << "\n=== Turn " << b.turn_number << " | Player " << b.active_player
              << "'s turn | " << step_name(b.step) << " ===\n";
    for(int i = 0; i < 2; ++i){
        std::cout << "Player " << i << " (life " << b.players[i].life << ", "
                  << b.players[i].library.size() << " cards in library):\n";
        show_battlefield(b, b.players[i]);
        if (!b.players[i].graveyard.empty()) {
            std::cout << "  Graveyard:\n";
            for (const auto& object : b.players[i].graveyard) {
                std::cout << "    ID " << object.id << ": " << object.source.card_name;
                if (object.source.cast_from_graveyard) {
                    std::cout << " (graveyard casting)";
                    if (!object.source.rules_text.empty()) std::cout << " " << object.source.rules_text;
                }
                std::cout << '\n';
            }
        }
    }
    std::cout << "Player " << acting << "'s hand:\n";
    show_hand(b.players[acting]);
    show_mana(b.players[acting].mana);
}

// Asks for one target per entry in targets_needed. play_card checks they're legal.
static bool read_targets(const card& c, effect_event event, std::vector<target>& targets, int ability_index = 1){
    for(target_kind kind : targets_needed(c, event, ability_index)){
        if (kind == target_kind::spell) {
            std::cout << "Target spell ID: ";
            int id;
            if (!read_int(id)) return false;
            targets.push_back({-1, -1, id});
            continue;
        }
        if (is_graveyard_card_target(kind)) {
            std::cout << "Target graveyard card ID: ";
            int id;
            if (!read_int(id)) return false;
            targets.push_back({-1, -1, 0, id});
            continue;
        }
        std::cout << "Target: player (0 or 1), then permanent index (-1 = the player): ";
        int target_player, target_permanent;
        if(!read_int(target_player) || !read_int(target_permanent)) return false;
        targets.push_back(target{target_player, target_permanent});
    }
    return true;
}

static bool do_trigger_choice(Battle& b, int player) {
    show_board(b, player);
    const auto& pending = b.priority.pending;
    std::cout << "Player " << player << ", choose an ability to put on the stack.\n";
    for (std::size_t i = 0; i < pending.size(); ++i)
        if (pending[i].controller == player)
            std::cout << i << ": " << pending[i].source.card_name
                      << " (ability " << pending[i].ability_index << ")\n";
    int index;
    if (!read_int(index)) return false;
    if (index < 0 || static_cast<std::size_t>(index) >= pending.size() || pending[index].controller != player) {
        std::cout << "Invalid choice.\n";
        return true;
    }
    const auto& entry = pending[index];
    std::vector<target> targets;
    if (!read_targets(entry.source, entry.event, targets, entry.ability_index)) return false;
    if (!choose_trigger(b, player, index, targets)) std::cout << "Invalid targets.\n";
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
    const auto& abilities = source.source.activated_abilities;
    const auto ability = std::find_if(abilities.begin(), abilities.end(), [ability_index](const auto& definition) {
        return definition.index == ability_index;
    });
    if (ability == abilities.end()) {
        std::cout << "No ability at that index.\n";
        return true;
    }
    std::vector<target> targets;
    if (!read_targets(source.source, effect_event::activated, targets, ability_index)) return false;
    activation_payment payment;
    if (ability->sacrifice == sacrifice_cost::creature || ability->sacrifice == sacrifice_cost::another_creature) {
        std::cout << "Battlefield index of the creature to sacrifice > ";
        int sacrifice;
        if (!read_int(sacrifice)) return false;
        if (sacrifice < 0 || static_cast<std::size_t>(sacrifice) >= field.size()) {
            std::cout << "No permanent at that index.\n";
            return true;
        }
        payment.sacrifice_id = field[sacrifice].id;
    }
    if (!activate_ability(b, player, source.id, ability_index, targets, payment))
        std::cout << "Can't activate that ability.\n";
    return true;
}

static bool do_library_search(Battle& b, int player) {
    const auto search = library_search_for(b, player);
    if (!search) return false;
    std::cout << "Player " << player << ", choose a card from your library (-1 to skip).\n";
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

static bool do_graveyard_cast(Battle& b, int player) {
    int id;
    if (!read_int(id)) return false;
    const auto location = engine_detail::locate_card(b, id);
    if (!location || location->area != zone::graveyard || location->player != player) {
        std::cout << "No card with that ID in your graveyard.\n";
        return true;
    }
    const auto& definition = b.players[player].graveyard[location->index].source;
    if (!definition.cast_from_graveyard) {
        std::cout << "That card has no graveyard casting permission.\n";
        return true;
    }
    std::vector<target> targets;
    if (!read_targets(definition, effect_event::cast, targets)) return false;
    if (!cast_from_graveyard(b, player, id, targets))
        std::cout << "Can't cast that card from the graveyard.\n";
    return true;
}

static bool do_priority(Battle& b, int player){
    const Player& p = b.players[player];
    show_board(b, player);
    for (const auto& entry : b.priority.stack)
        std::cout << "Stack " << entry.id << ": " << entry.source.card_name
                  << (entry.kind != stack_entry_kind::spell ? " (ability)" : "") << '\n';

    std::cout << "Player " << player << " has priority.\n"
              << "Commands: play <hand index>, tap <battlefield index>, "
                 "activate <battlefield index> <ability index>, cast-graveyard <card ID>, pass\n> ";
    std::string cmd;
    if(!(std::cin >> cmd)) return false;

    if(cmd == "pass" || cmd == "next"){
        pass_priority(b, player);
    } else if(cmd == "activate"){
        return do_activation(b, player);
    } else if (cmd == "cast-graveyard") {
        return do_graveyard_cast(b, player);
    } else if(cmd == "tap"){
        int i;
        if(!read_int(i)) return false;
        if(!tap_for_mana(b, player, i)) std::cout << "Can't tap that.\n";
    } else if(cmd == "play"){
        int i;
        if(!read_int(i)) return false;
        // check the index BEFORE using p.hand[i], or a bad number crashes
        if(i < 0 || static_cast<std::size_t>(i) >= p.hand.size()){
            std::cout << "No card at " << i << ".\n";
            return true;
        }
        std::vector<target> targets;
        if(!read_targets(p.hand[i].source, effect_event::cast, targets)) return false;
        if(!play_card(b, player, i, targets)) std::cout << "Can't play that.\n";
    } else {
        std::cout << "Unknown command.\n";
    }
    return true;
}

static bool anyone_can_attack(const Battle& b){
    for(const permanent& perm : b.players[b.active_player].battlefield)
        if(can_attack(perm)) return true;
    return false;
}

static bool do_attacks(Battle& b){
    if(!anyone_can_attack(b)) return declare_attackers(b, {});
    show_board(b, b.active_player);
    std::cout << "How many attackers? (0 = no attack) ";
    int count;
    if(!read_int(count)) return false;

    std::vector<int> attackers;
    for(int i = 0; i < count; ++i){
        std::cout << "Attacker's battlefield index: ";
        int index;
        if(!read_int(index)) return false;
        attackers.push_back(index);
    }

    // only move on if it worked; otherwise the loop asks again
    if(!declare_attackers(b, attackers)) std::cout << "Can't attack with those.\n";
    return true;
}

// Cleanup: if the active player has too many cards, they choose what to discard.
static bool do_discard(Battle& b){
    const Player& p = b.players[b.active_player];
    if(p.hand.size() <= static_cast<std::size_t>(max_hand_size)){
        advance_step(b);             // nothing to discard
        return true;
    }
    const std::size_t extra = p.hand.size() - static_cast<std::size_t>(max_hand_size);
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

static bool do_combat_damage(Battle& b) {
    const auto choices = pending_combat_damage(b);
    if (choices.empty()) return assign_combat_damage(b, b.active_player, {});

    show_board(b, b.active_player);
    std::vector<combat_damage_assignment> assignments;
    for (const auto& choice : choices) {
        const permanent* attacker = find_permanent(b, choice.attacker_id);
        std::cout << "Assign " << choice.damage << " damage from " << attacker->source.card_name << ".\n";
        combat_damage_assignment assignment{choice.attacker_id, {}};
        for (const auto& option : choice.blockers) {
            const permanent* blocker = find_permanent(b, option.id);
            std::cout << "Damage to " << blocker->source.card_name << " (ID " << option.id;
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
        if (argc > 2) {
            std::cerr << "Usage: card-game [deck name]\n";
            return 1;
        }
        const auto deck = load_deck("cards.db", argc == 2 ? argv[1] : "Red Green Starter");
        start_battle(b, deck, deck, std::random_device{}());
    } catch (const std::exception& e){
        std::cout << "Could not load deck: " <<e.what() << "\n";
        return 1;
    }
    while(b.step ==turn_step::opening_hand){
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
    while (b.step != turn_step::game_over){
        const int search_player = library_search_player(b);
        if (search_player >= 0) {
            if (!do_library_search(b, search_player)) return 1;
            continue;
        }
        const int trigger_player = trigger_choice_player(b);
        if (trigger_player >= 0) {
            if (!do_trigger_choice(b, trigger_player)) return 1;
            continue;
        }
        const int acting = priority_player(b);
        if (acting >= 0) {
            if (!do_priority(b, acting)) return 1;
            continue;
        }
        bool ok = true;
        switch(b.step){
            case turn_step::declare_attackers:
                ok = do_attacks(b);  // shows the board itself, if anything can attack
                break;
            case turn_step::declare_blockers:
                ok = do_blocks(b);   // shows the board itself, for the defender
                break;
            case turn_step::combat_damage:
                ok = do_combat_damage(b);
                break;
            case turn_step::cleanup:
                ok = do_discard(b);  // advance_step won't leave cleanup until the hand is small enough
                break;
            default:                 // no decision needed in this step
                advance_step(b);
                break;
        }
        if(!ok) return 1;            // input ended
    }

    if(b.winner == draw_result) std::cout << "Draw!\n";
    else std::cout << "Player " << b.winner << " wins!\n";
}
