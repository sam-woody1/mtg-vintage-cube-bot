#pragma once
#include "json.h"
#include "player_view.h"

#include <map>

namespace draft {
std::string mana_text(const mana_cost& cost);
std::string mana_text(const mana_pool& pool);
std::string type_line(const card& definition);
std::string card_text(const card& definition);
const char* step_name(turn_step step);
const char* decision_name(decision_kind kind);

struct known_object {
    std::string name;
    card_ref definition;
    int controller = -1;
    const visible_permanent* permanent = nullptr;
    const visible_stack_entry* entry = nullptr;
};
class object_index {
public:
    explicit object_index(const player_view& view);
    const known_object* find(int id) const;
    std::string name(int id) const;
private:
    std::map<int, known_object> objects_;
};

std::string state_text(const player_view& view);
json state_json(const player_view& view);
std::string action_text(const player_view& view, const object_index& objects, const game_action& action);
std::string cost_choice_text(const object_index& objects, const cost_choice& choice);
std::string ability_cost_text(const activated_ability& ability);
json action_json(const game_action& action);
std::vector<std::string> events_between(const player_view& before, const player_view& after);
}
