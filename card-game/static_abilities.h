#pragma once

#include "cards.h"

#include <vector>

struct Battle;
struct permanent;

// Static abilities of permanents (rule 604; docs/static-abilities-design.md). Every rule they
// change is asked through one of these queries; nothing else reads card_static_abilities rows.

// A static ability that applies right now: its source is on the battlefield, hasn't lost its
// abilities to a timed effect, and its condition holds.
struct active_static {
    const permanent* source;
    const static_ability* ability;
};
std::vector<active_static> active_statics(const Battle& b);
// Whether any permanent has a characteristic static (cheap: one flag per permanent).
bool any_characteristic_statics(const Battle& b);
// Whether the ability affects this permanent ('self', or its filter from the source's view).
// Reads the permanent's current characteristics, so it is not for use inside them.
bool static_affects(const Battle& b, const active_static& active, const permanent& object);

// Four or more card types among the cards in the player's graveyard.
bool has_delirium(const Battle& b, int player);
// How many lands the player may play this turn (rule 305.2). INT_MAX for "any number".
int land_plays_allowed(const Battle& b, int player);
// The cost to cast this spell after increases (rule 601.2f).
mana_cost adjusted_spell_cost(const Battle& b, int caster, const card& spell, const mana_cost& cost);
// "attacks each combat if able" (rule 508.1d).
bool must_attack(const Battle& b, const permanent& object);
// "You may activate its loyalty abilities any time you could cast an instant" (The Wandering Emperor).
bool loyalty_at_instant_speed(const Battle& b, const permanent& object);
// The power it crews Vehicles with: its power plus any crew_bonus ("as though its power were 2
// greater", rule 702.122).
int crew_power(const Battle& b, const permanent& object);
// "This creature can block only creatures with flying."
bool blocks_only_flying(const Battle& b, const permanent& object);
// "Prevent all damage that would be dealt to this creature."
bool prevents_damage_to_self(const Battle& b, const permanent& object);
// Whether it untaps during its controller's untap step (rule 502.3).
bool untaps_during_untap(const Battle& b, const permanent& object);
