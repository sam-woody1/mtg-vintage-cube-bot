#pragma once

#include "stack.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

// Copies of spells (rule 707.10): storm, replicate and "that player may copy this spell". A copy
// has the original's characteristics and every choice made for it (modes, X, the division of an
// amount, costs paid), and its controller may choose new targets for it (707.10c). It isn't
// cast, so "whenever you cast" doesn't see it; "cast or copy" (magecraft) does.

// A copy waiting for its controller to keep or change its targets.
struct copy_targets_view {
    int request_id;
    std::string spell_name;
    std::vector<target_spec> specs;       // what each target may be changed to
    std::vector<stack_target> targets;    // the targets it has now (the original's)
    int copies_left = 0;                  // this one included
};

int copy_targets_player(const Battle& b);
std::optional<copy_targets_view> copy_targets_for(const Battle& b, int viewer);
// One entry per target of the copy: an unchosen one (engine_detail::no_target) leaves that target
// unchanged, even if it is now illegal; a changed target must be legal for the copy's controller.
// The copy is then put on the stack.
bool choose_copy_targets(Battle& b, int player, int request_id, const std::vector<target>& targets);

namespace engine_detail {
// Carries out a copy_spell instruction for the resolving entry, asking for any payment, "may" and
// new targets on the way. True if resolution must wait for a choice.
bool resolve_copy_spell(Battle& b, const stack_entry& entry, resolution_progress& progress, const effect& instruction);
}
