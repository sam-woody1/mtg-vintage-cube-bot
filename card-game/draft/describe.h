#pragma once
// A game in words, for agents and for reading later. Everything here is made from a player_view, never from the
// Battle, so no text can hold more than that player may know.
#include "json.h"
#include "player_view.h"

#include <map>

namespace draft {
std::string mana_text(const mana_cost& cost);
std::string mana_text(const mana_pool& pool);
std::string type_line(const card& definition);
// "Lightning Bolt {R}: Instant. Lightning Bolt deals 3 damage to any target."
std::string card_text(const card& definition);
const char* step_name(turn_step step);
const char* decision_name(decision_kind kind);

// What the viewer can see, by object ID.
struct known_object {
    std::string name;
    card_ref definition;
    int controller = -1;                      // or owner, off the battlefield
    const visible_permanent* permanent = nullptr;
    const visible_stack_entry* entry = nullptr;
};
class object_index {
public:
    explicit object_index(const player_view& view);   // `view` must outlive it
    const known_object* find(int id) const;
    std::string name(int id) const;           // "Grizzly Bear #23", or "a hidden card"
private:
    std::map<int, known_object> objects_;
};

// The table as the viewer sees it, with the text of every card in sight.
std::string state_text(const player_view& view);
// The same as data, for agents that are programs.
json state_json(const player_view& view);
std::string action_text(const player_view& view, const object_index& objects, const game_action& action);
// What was chosen to pay a cost: ", sacrificing Goblin #12".
std::string cost_choice_text(const object_index& objects, const cost_choice& choice);
std::string ability_cost_text(const activated_ability& ability);   // "{2}, {T}, sacrifice it"
json action_json(const game_action& action);
// What the viewer saw happen between two moments of a game.
std::vector<std::string> events_between(const player_view& before, const player_view& after);
}
