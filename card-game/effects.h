#pragma once
#include "battle.h"

std::vector<target_spec> targets_needed(const card& c, effect_event event = effect_event::cast,
                                        int ability_index = 1, int source_object_id = 0,
                                        const std::vector<int>& modes = {}, std::size_t divided_targets = 0);
std::size_t counted_target_slots(const card& c, effect_event event, int ability_index, int x, std::size_t division);
constexpr int divided_target_group = -1;
const effect* divided_instruction(const card& c, effect_event event, int ability_index,
                                  const std::vector<int>& modes = {});
bool division_fits(const card& c, effect_event event, int ability_index, const std::vector<int>& modes, int x,
                   const std::vector<int>& division, const std::vector<stack_target>& captured);
std::vector<std::size_t> instruction_order(const card& c, effect_event event, int ability_index,
                                           const std::vector<int>& modes = {});
const card::mode_rule* mode_rule_of(const card& c, effect_event event, int ability_index);
std::optional<std::vector<int>> sorted_modes(const card::mode_rule* rule, std::vector<int> modes, int x = 0);
std::vector<std::vector<int>> mode_choices(const card::mode_rule* rule, std::size_t limit = 96, int x = 0);
bool is_valid_target(const Battle& b, const target_spec& spec, const target& t, int controller = -1);
inline bool is_valid_target(const Battle& b, target_kind kind, const target& t, int controller = -1) {
    return is_valid_target(b, target_spec{kind}, t, controller);
}
std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_spec>& specs, const std::vector<target>& selections,
    int controller = -1);
bool has_legal_targets(const Battle& b, const std::vector<target_spec>& specs, int controller = -1);

struct filter_subject {
    std::vector<card_type> types;
    const card* printed = nullptr;
    color_mask colors = 0;
    int mana_value = 0;
    std::optional<int> power;
    std::optional<int> toughness;
    int controller = -1;
    std::optional<bool> tapped;
    std::optional<bool> attacking;
    std::optional<std::vector<std::string>> subtypes;
    std::optional<std::vector<keyword>> keywords;
    int plus_one_counters = 0;
};
filter_subject card_filter_subject(const card& source, int controller, int x = 0);
filter_subject card_filter_subject(const Battle& b, const card& source, int controller, int x = 0);
filter_subject painted_subject(const Battle& b, const card& source, int controller, int x = 0);
filter_subject permanent_filter_subject(const Battle& b, const permanent& object);
int controlled_matching(const Battle& b, int player, const target_filter& filter, int source_id = 0);
bool matches_filter(const target_filter& filter, const filter_subject& subject, int chooser);
bool matches_filter(const target_filter& filter, const Battle& b, const permanent& object, int chooser);

namespace engine_detail {
bool is_chosen_target(target_kind kind);

bool no_target(const target& selection);
bool no_target(const stack_target& stored);
std::size_t counted_targets(const stack_entry& entry);
bool untap_permanent(permanent& object);
target locate_target(const Battle& b, const stack_target& stored);
void apply_effect(Battle& b, int controller, const effect& e, const target& t,
                  int source_id = 0, const std::string& source_name = {});
}
