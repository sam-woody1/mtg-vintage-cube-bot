#pragma once

#include "card_instance.h"
#include "library_search.h"
#include "library_look.h"
#include "hand_choice.h"

struct Battle;

// A selection from the current board. Long-lived stack entries use object IDs.
struct target {
    int player_index = -1;
    int permanent_index = -1;  // -1 selects the player
    int stack_id = 0;          // selects a stack item when positive
    int graveyard_id = 0;      // selects a graveyard object when positive
    int exile_id = 0;         // selects an exile object when positive
};

struct stack_target {
    int player_index = -1;    // set for player targets
    int permanent_id = 0;     // set for permanent targets
    int stack_id = 0;
    int graveyard_id = 0;
    int exile_id = 0;
};

enum class stack_entry_kind { spell, trigger, activated_ability };

struct stack_entry {
    stack_entry_kind kind;
    int controller;
    card source;
    effect_event event;
    std::vector<stack_target> targets;
    int ability_index = 1;
    int id = 0;
    std::optional<card_identity> physical_card = std::nullopt;
    bool exile_on_leave_stack = false;
    int x = 0;                   // the value chosen for {X} as the spell was cast
    int source_object_id = 0;    // an activated ability's source permanent
    bool uncounterable = false;  // "that spell can't be countered"
};

struct resolution_progress {
    std::size_t next_effect = 0;
    std::size_t next_target = 0;
    std::vector<bool> legal_targets;
    std::optional<library_search_request> search;
    std::optional<library_look_request> look;
    std::optional<hand_choice_request> hand_choice;
};

struct priority_state {
    int holder = -1;
    bool one_pass = false;
    int recipient = -1;       // receives priority once triggered abilities are placed
    std::vector<stack_entry> stack;
    std::vector<stack_entry> pending;
    std::optional<resolution_progress> resolving;
    int next_search_id = 1;
};

int priority_player(const Battle& b);
bool pass_priority(Battle& b, int player);

int trigger_choice_player(const Battle& b);
bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets = {});

namespace engine_detail {
void push_stack(Battle& b, stack_entry entry);
void counter_spell(Battle& b, int id);
void collect_trigger(Battle& b, int controller, const card& source, effect_event event);
void grant_priority(Battle& b, int player);
void next_step(Battle& b);
void resolve_top(Battle& b);
void resume_resolution(Battle& b);
}
