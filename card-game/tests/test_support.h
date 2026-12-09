#pragma once

#include "battle.h"
#include "combat.h"

#include <iostream>
#include <stdexcept>

extern int passed;
extern int failed;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (condition) { ++passed; }                                        \
        else { ++failed; std::cout << "  FAIL  line " << __LINE__ << ": " #condition "\n"; } \
    } while (0)

inline card find_card(const std::vector<card>& cards, const std::string& name) {
    for (const card& c : cards)
        if (c.card_name == name) return c;
    throw std::runtime_error("test setup: no card named " + name);
}

// A battle that has started turn 1, with both players' opening hands kept.
inline Battle started_battle(const std::vector<card>& deck, unsigned seed = 42) {
    Battle b;
    start_battle(b, deck, deck, seed);
    keep_hand(b, 0);
    keep_hand(b, 1);
    return b;
}

inline bool pass_pair(Battle& b) {
    const int first = priority_player(b);
    return first >= 0 && pass_priority(b, first) && pass_priority(b, 1 - first);
}

inline void resolve_pending(Battle& b) {
    for (int i = 0; i < 100; ++i) {
        const int chooser = trigger_choice_player(b);
        if (chooser >= 0) {
            if (!choose_trigger(b, chooser, 0)) break;
        } else if (b.priority.stack.empty() || !pass_pair(b)) {
            break;
        }
    }
}

inline void advance_one(Battle& b) {
    if (b.step == turn_step::declare_attackers && !b.combat_declared) declare_attackers(b, {});
    if (b.step == turn_step::declare_blockers && !b.combat_declared) declare_blockers(b, {});
    resolve_pending(b);
    if (!pass_pair(b)) advance_step(b);
}

inline void advance_to(Battle& b, turn_step step) {
    for (int i = 0; i < 100 && b.step != step && b.step != turn_step::game_over; ++i)
        advance_one(b);
}

inline bool cast_and_resolve(Battle& b, int player, int index, const std::vector<target>& targets = {}) {
    if (priority_player(b) == 1 - player && !pass_priority(b, 1 - player)) return false;
    if (!play_card(b, player, index, targets)) return false;
    resolve_pending(b);
    return true;
}
// Puts a card straight onto the battlefield, ready to use (no summoning sickness).
// Returns its battlefield index.
inline int put_on_battlefield(Battle& b, int player, const card& c) {
    permanent perm{c};
    perm.id = b.next_permanent_id++;
    perm.summoning_sick = false;
    b.players[player].battlefield.push_back(perm);
    return static_cast<int>(b.players[player].battlefield.size()) - 1;
}

// Puts a card in a player's hand. Returns its hand index.
inline int put_in_hand(Battle& b, int player, const card& c) {
    b.players[player].hand.push_back(c);
    return static_cast<int>(b.players[player].hand.size()) - 1;
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

void run_stack_tests(const std::vector<card>& deck, const std::vector<card>& all);
