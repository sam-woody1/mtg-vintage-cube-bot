#pragma once
#include "battle.h"


// `source_object_id` is the ability's source on the battlefield, which an "another" target
// can't be.
// `divided_targets`: how many targets a divided instruction (effect::divided) has, the size of
// the division; 0 gives it one target that may be left unchosen and gets everything. For an
// activated ability with a targets_x instruction ("untap X target lands") it is X instead.
std::vector<target_spec> targets_needed(const card& c, effect_event event = effect_event::cast,
                                        int ability_index = 1, int source_object_id = 0,
                                        const std::vector<int>& modes = {}, std::size_t divided_targets = 0);
// What targets_needed takes as `divided_targets` for this ability: X if it has a targets_x
// instruction ("untap X target lands"; lane U: "each of up to X targets" of a spell or a
// permanent's triggered ability), otherwise `division`, the size of its division.
std::size_t counted_target_slots(const card& c, effect_event event, int ability_index, int x, std::size_t division);
// The target group of a divided instruction's targets: they must be different objects.
constexpr int divided_target_group = -1;
// The ability's divided instruction, if it has one.
const effect* divided_instruction(const card& c, effect_event event, int ability_index,
                                  const std::vector<int>& modes = {});
// Whether `division` divides the ability's divided amount (X: `x`) among its captured targets
// (rule 601.2d): each gets at least 1 and they get all of it. Without a divided instruction the
// division must be empty.
bool division_fits(const card& c, effect_event event, int ability_index, const std::vector<int>& modes, int x,
                   const std::vector<int>& division, const std::vector<stack_target>& captured);
// The indexes of c's effects an ability or spell carries out, in order. A modal spell's chosen
// modes (in printed order, a repeated mode once each time) replace its modal effects.
std::vector<std::size_t> instruction_order(const card& c, effect_event event, int ability_index,
                                           const std::vector<int>& modes = {});
// A modal spell's mode rule (event 'cast'), or a modal triggered or activated ability's
// (card_ability_modes); null if it isn't modal.
const card::mode_rule* mode_rule_of(const card& c, effect_event event, int ability_index);
// The chosen modes in printed order (rule 700.2), or nothing if the rule doesn't allow them. With
// no rule, only choosing no modes is allowed.
// Lane U: `x` is the X of a "choose up to X" rule (max_is_x): the source permanent's.
std::optional<std::vector<int>> sorted_modes(const card::mode_rule* rule, std::vector<int> modes, int x = 0);
// Every allowed choice of modes, in printed order: each count from choose_min to choose_max,
// repeats where allowed, at most `limit` choices. With no rule: one choice of no modes.
std::vector<std::vector<int>> mode_choices(const card::mode_rule* rule, std::size_t limit = 96, int x = 0);
bool is_valid_target(const Battle& b, const target_spec& spec, const target& t, int controller = -1);
inline bool is_valid_target(const Battle& b, target_kind kind, const target& t, int controller = -1) {
    return is_valid_target(b, target_spec{kind}, t, controller);
}
std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_spec>& specs, const std::vector<target>& selections,
    int controller = -1);
bool has_legal_targets(const Battle& b, const std::vector<target_spec>& specs, int controller = -1);

// What a target filter looks at. Permanents use their current characteristics; cards in other
// zones use their printed ones.
struct filter_subject {
    std::vector<card_type> types;
    const card* printed = nullptr;   // supertypes
    color_mask colors = 0;
    int mana_value = 0;
    std::optional<int> power;        // creatures only
    std::optional<int> toughness;
    int controller = -1;
    std::optional<bool> tapped;      // permanents only
    std::optional<bool> attacking;   // permanents only
    // A permanent's current subtypes (after continuous effects); otherwise the printed ones.
    std::optional<std::vector<std::string>> subtypes;
    // A permanent's current keywords (after continuous effects); otherwise the printed ones.
    std::optional<std::vector<keyword>> keywords;
    int plus_one_counters = 0;   // lane X: a permanent's +1/+1 counters
};
filter_subject card_filter_subject(const card& source, int controller, int x = 0);
// The same with the power and toughness its characteristic-defining abilities give it, which work in
// every zone (rule 604.3).
filter_subject card_filter_subject(const Battle& b, const card& source, int controller, int x = 0);
// MTGO cube: the printed card with the colors Painter's Servant gives it (for cards that aren't permanents).
filter_subject painted_subject(const Battle& b, const card& source, int controller, int x = 0);
// A permanent's current characteristics (after continuous effects), controller and tapped state.
filter_subject permanent_filter_subject(const Battle& b, const permanent& object);
// How many permanents `player` controls that match `filter` ("eight or more lands").
// `source_id`: the object a filter's 'another' leaves out.
int controlled_matching(const Battle& b, int player, const target_filter& filter, int source_id = 0);
// `chooser` is the player choosing the target ("you" in "a creature you control").
bool matches_filter(const target_filter& filter, const filter_subject& subject, int chooser);

namespace engine_detail {
bool is_chosen_target(target_kind kind);

// An "up to" target left unchosen: no player and no object.
bool no_target(const target& selection);
bool no_target(const stack_target& stored);
// What targets_needed takes as `divided_targets` for this entry: the size of its division, or X
// for an activated ability with a targets_x instruction.
std::size_t counted_targets(const stack_entry& entry);
// Untaps a permanent, unless a stun counter is removed instead (rule 122.1d). True if it untapped.
bool untap_permanent(permanent& object);
target locate_target(const Battle& b, const stack_target& stored);
void apply_effect(Battle& b, int controller, const effect& e, const target& t,
                  int source_id = 0, const std::string& source_name = {});
}
