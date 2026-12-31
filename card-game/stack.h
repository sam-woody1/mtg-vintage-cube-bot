#pragma once

#include "card_instance.h"
#include "library_search.h"
#include "library_look.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "color_choice.h"

#include <variant>

struct Battle;

struct target {
    int player_index = -1;
    int permanent_index = -1;
    int stack_id = 0;
    int graveyard_id = 0;
    int exile_id = 0;
    int permanent_id = 0;
};

struct stack_target {
    int player_index = -1;
    int permanent_id = 0;
    int stack_id = 0;
    int graveyard_id = 0;
    int exile_id = 0;
};

enum class stack_entry_kind { spell, trigger, activated_ability };

struct sacrificed_snapshot {
    std::vector<card_type> types;
    color_mask colors = 0;
    int mana_value = 0;
    int power = 0;
    int toughness = 0;
    int controller = -1;
    std::vector<std::string> subtypes;
    std::vector<keyword> keywords;
};

struct stack_entry {
    stack_entry_kind kind;
    int controller;
    card_ref source;
    effect_event event;
    std::vector<stack_target> targets;
    int ability_index = 1;
    int id = 0;
    std::optional<card_identity> physical_card = std::nullopt;
    bool exile_on_leave_stack = false;
    bool exile_only_from_graveyard = false;
    int x = 0;
    int source_object_id = 0;
    int ability_object_id = 0;
    int event_object_id = 0;
    int event_stack_id = 0;
    int event_batch = 0;
    bool uncounterable = false;
    bool kicked = false;
    bool evoked = false;
    bool dashed = false;
    bool gains_haste = false;
    bool warped = false;
    int time_counters = 0;
    bool cast_from_exile = false;
    bool escaped = false;
    bool alternative = false;
    std::vector<int> modes{};
    bool adventure = false;
    bool back_face = false;
    card_ref whole_card{};
    bool spliced = false;
    bool uses_whole_card() const { return adventure || back_face || spliced; }
    int hand_card_id = 0;
    int ninja_planeswalker = 0;
    int times_opponent_monarch = 0;
    bool copy = false;
    bool bought_back = false;
    int colors_spent = 0;
    int mana_spent = 0;
    int spent_type = 0;
    int delved_spells = 0;
    int event_player = -1;
    int event_amount = 0;
    int event_moved_id = 0;
    int source_owner = -1;
    std::vector<int> division{};
    bool without_sorcery_timing = false;
    int returned_creature = 0;
    int replicate = 0;
    int storm_count = 0;
    std::shared_ptr<const stack_entry> cast_spell{};
    std::vector<int> event_permanents{};
    std::optional<sacrificed_snapshot> sacrificed{};
    int cost_sacrificed_mana_value = 0;
    int placing_round = 0;
};

struct copy_target_request {
    int id;
    int player;
    stack_entry copy;
};

struct resolution_progress {
    std::vector<std::size_t> order;
    std::size_t next_effect = 0;
    std::size_t next_target = 0;
    std::vector<bool> legal_targets;
    std::optional<std::variant<library_search_request, library_look_request, hand_choice_request,
                               optional_choice_request, mana_payment_request, permanent_choice_request,
                               color_choice_request, copy_target_request>> choice;
    std::optional<bool> optional_answer;
    std::optional<bool> payment_answer;
    std::optional<color_mask> chosen_color;
    int target_controller = -1;
    std::optional<stack_target> previous_target;
    target_kind previous_kind = target_kind::none;
    bool did_optional = false;
    std::vector<int> players_left;
    std::vector<int> held_objects;
    std::vector<int> target_mana_values;
    bool spell_to_library = false;
    bool spell_to_exile = false;
    std::vector<int> target_powers;
    int exiled_count = 0;
    int discarded = 0;
    std::vector<int> discarded_cards{};
    int discarded_nonland = 0;
    unsigned discarded_types = 0;
    int moved_mana_value = 0;
    std::optional<card_ref> target_card;
    std::vector<int> follow_up_cards;
    std::size_t follow_up_effect = 0;
    int resolution_number = 0;
    std::size_t counter_offer = 0;
    int countered_source = 0;
    std::shared_ptr<const stack_entry> copy_of{};
    int copies_left = -1;
    bool copy_paid = false;
    std::vector<int> created_tokens;
    std::vector<int> exiled_cards;
    int pile_stage = 0;
    int proliferate_player = 0;
    int pile_player = -1;
    std::vector<int> pile;
    std::optional<bool> flip_won;
    std::optional<int> exiled_choice;
    int searched_card = 0;
    bool ward_discard = false;
    int exiled_creatures = 0;
    int returned_to_hand = 0;
    int times_paid = 0;
    bool picking = false;
    std::vector<int> picked{};
    int returned_card = 0;
    std::optional<int> exchange_first;
    std::optional<int> copy_first;
    std::optional<sacrificed_snapshot> sacrificed;
    std::optional<bool> endure_counters;
    int looked_amount = -1;
    std::optional<bool> spell_to_top;
    int put_card = 0;
    std::optional<bool> put_paid;
    int energy_paid = 0;
};

struct priority_state {
    int holder = -1;
    bool one_pass = false;
    int recipient = -1;
    std::vector<stack_entry> stack;
    std::vector<stack_entry> pending;
    std::optional<resolution_progress> resolving;
    int next_search_id = 1;
};

bool can_be_placed_now(const Battle& b, std::size_t index);
int priority_player(const Battle& b);
bool pass_priority(Battle& b, int player);

int trigger_choice_player(const Battle& b);
bool unrevealed_miracle(const stack_entry& entry);
bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets = {}, const std::vector<int>& division = {},
                    const std::vector<int>& modes = {});

namespace engine_detail {
void push_stack(Battle& b, stack_entry entry);
void raise_spell_cast(Battle& b, int spell_id);
void raise_targeting_events(Battle& b, const stack_entry& entry);
const stack_entry* find_spell(const Battle& b, int id);
const stack_entry* find_stack_entry(const Battle& b, int id);
void counter_spell(Battle& b, int id, spell_destination destination = spell_destination::graveyard);
void grant_priority(Battle& b, int player);
void next_step(Battle& b);
void resolve_top(Battle& b);
void resume_resolution(Battle& b);
}
