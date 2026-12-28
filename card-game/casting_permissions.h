#pragma once

#include "mana.h"
#include "stack.h"
#include "zones.h"

struct Battle;

// An impulse permission's terms ("You may play that card until the end of your next turn").
struct play_permission_terms {
    bool lands = false;          // "play": a land may be played with it (using a land play), not only cast
    int cost_increase = 0;       // "A spell cast this way costs {N} more to cast"
    bool alternatives = false;   // an alternative cost (evoke, dash, ...) may be paid instead of the mana cost
    int until_end_of_turn_of = -1;   // "until the end of your next turn": this player's (-1: this turn)
    int until_end_step_of = -1;      // lane T: "until your next end step": this player's
    bool later_turn = false;         // lane U (warp, plot): only on a turn after the one it was granted in
    bool plotted = false;            // as a sorcery only (rule 702.170d)
    bool front_only = false;         // a card on an adventure: not as an Adventure again (rule 715.3d)
    bool only_graveyard_exiled = false;   // exile_on_leave_stack: only instead of the graveyard
    int most_mana_value = -1;        // cascade: the spell's mana value may be this at most (-1: any)
    std::vector<card_type> types{};  // MTGO cube: the spell cast has one of these types (empty: any)
    bool any_mana = false;           // lane Y (Black Widow): mana of any type can be spent to cast it
};

struct temporary_cast_permission {
    int id;
    int player;
    int object_id;
    zone source_zone;
    int turn;
    std::optional<mana_cost> alternate_cost;
    bool exile_on_leave_stack;
    bool lasting = false;   // for as long as the card stays in that zone (an adventure, rule 715.4), not this turn
    play_permission_terms terms{};
    int turns_started = 0;  // terms.until_end_of_turn_of's Player::turns_started when it was granted
    // Lane T: granted during terms.until_end_step_of's own turn, before its end step began: that
    // turn's end step is the next one.
    bool before_end_step = false;
};

bool grant_temporary_cast_permission(Battle& b, int player, int object_id,
                                     const std::optional<mana_cost>& alternate_cost = std::nullopt,
                                     bool exile_on_leave_stack = false, bool lasting = false,
                                     const play_permission_terms& terms = {});

// Reports the player's active grants, independently of current timing or mana.
std::vector<temporary_cast_permission> temporary_cast_options(const Battle& b, int player, int object_id);

// Permission ID 0 tries the grants in order. A land is played with a grant whose terms allow it
// (no targets or cost choices). Use a specific ID to choose a
// cost and stack-exit treatment when several grants apply to the same card.
bool cast_with_permission(Battle& b, int player, int object_id,
                          const std::vector<target>& targets = {},
                          const std::optional<mana_pool>& allocation = std::nullopt,
                          int permission_id = 0, const cost_choice& choice = {});

// Whether `viewer` may look at a card in exile: any face-up one, and a face-down one they may play or that
// their own permanent's hideaway hid (rules 406.3, 702.75a).
bool may_look_at_exiled(const Battle& b, int viewer, const card_instance& object);
// Answers a "you may cast that card" (optional_choice_request::cast_object_id) by casting it as
// part of the resolving ability (rule 608.2g): no timing restriction applies, the spell goes on
// the stack and the ability carries on. While it is asked the player may activate mana abilities.
bool cast_during_resolution(Battle& b, int player, int object_id, const std::vector<target>& targets = {},
                            const std::optional<mana_pool>& allocation = std::nullopt, int permission_id = 0,
                            const cost_choice& choice = {});

namespace engine_detail {
void revoke_cast_permissions(Battle& b, int object_id);
void expire_cast_permissions(Battle& b, bool end_step_begins = false);
}
