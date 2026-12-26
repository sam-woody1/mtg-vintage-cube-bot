#pragma once

#include <string>

struct Battle;

// The monarch (rule 724): a designation one player at a time has. Its two triggered abilities
// have no source: "At the beginning of the monarch's end step, that player draws a card" and
// "Whenever a creature deals combat damage to the monarch, its controller becomes the monarch."
// They go on the stack like any trigger, from a rules card of their own (monarch_rules_name).
namespace engine_detail {
extern const std::string monarch_rules_name;
// `player` becomes the monarch; the one who was stops being it. Nothing happens if they already
// are. Cards exiled "until an opponent becomes the monarch" return when their exiler's opponent does.
void become_monarch(Battle& b, int player);
// The monarch's end step has begun: their draw triggers.
void monarch_end_step(Battle& b);
// A creature `controller` controls dealt combat damage to `damaged`: if that player is the
// monarch, the creature's controller will become it.
void monarch_dealt_combat_damage(Battle& b, int damaged, int controller, int creature_id);
// The number of basic land types among lands the player controls (domain).
int domain_count(const Battle& b, int player);
}
