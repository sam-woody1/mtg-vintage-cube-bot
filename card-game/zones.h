#pragma once

#include "card_instance.h"

#include <cstddef>
#include <string>
#include <vector>

struct Battle;
struct stack_target;

enum class zone { library, hand, stack, battlefield, graveyard, exile, nowhere };

namespace engine_detail {
struct permanent_spell;
}

struct zone_location {
    zone area;
    int player;
    std::size_t index;
};

struct zone_destination {
    zone area;
    int controller = -1;
    bool library_bottom = false;
    bool enters_tapped = false;
    int library_depth = 0;
    int x = 0;
    bool face_down = false;
    bool bestowed = false;
    bool evoked = false;
    bool sacrificed = false;
    bool transformed = false;
    int colors_spent = 0;
    bool dashed = false;
    bool warped = false;
    int time_counters = 0;
    bool unearthed = false;
    bool kicked = false;
    int mana_spent = 0;
    int delved_spells = 0;
    bool was_cast = false;
    bool escaped = false;
    std::string counter_kind{};
    int counters = 0;
    bool revealed = false;
    bool library_random = false;
    bool shuffle = false;
    std::shared_ptr<const card> copy_of{};
    int exile_copied_card = 0;
    bool entry_chosen = false;
    int chosen_player = -1;
    std::string chosen_name{};
    int copy_depth = 0;
    bool attacking = false;
    bool attack_chosen = false;
    int attack_target = 0;
    bool aura_chosen = false;
    int enchants_card = 0;
    std::vector<continuous_change> as_enters{};
    std::shared_ptr<const engine_detail::permanent_spell> spell{};
    bool exile_whole_hand = false;
};

struct zone_move {
    int object_id;
    zone_destination destination;
    bool discard = false;
};

namespace engine_detail {
void finish_permanent_spell(Battle& b, int object_id, const permanent_spell& spell);
}

namespace engine_detail {
const card_ref& face_down_creature();
card_instance make_card_instance(Battle& b, int owner, card source);
std::optional<zone_location> locate_card(const Battle& b, int object_id);
void return_linked_exiles(Battle& b, const std::vector<int>& source_object_ids, bool leaving);
inline zone_destination sacrifice_destination() {
    zone_destination to{zone::graveyard};
    to.sacrificed = true;
    return to;
}
std::optional<int> move_card(Battle& b, int object_id, zone_destination destination);
bool request_card_move(Battle& b, int object_id, zone_destination destination);
bool transform_permanent(Battle& b, int object_id);
void move_cards_simultaneously(Battle& b, const std::vector<zone_move>& moves);
void phase_out(Battle& b, int object_id);
void phase_in(Battle& b, int player);
bool still_exists(const Battle& b, int object_id);
void become_prepared(permanent& object);
void run_waiting_moves(Battle& b);
void move_battlefield_to_graveyard(Battle& b, const std::vector<int>& object_ids);
const card& definition_at(const Battle& b, zone_location location);
const card_ref& source_at(const Battle& b, zone_location location);
card_identity identity_at(const Battle& b, zone_location location);
const card_instance* spell_cast_card_at(const Battle& b, zone_location from);
bool move_spell_to_stack(Battle& b, zone_location from, int caster, std::vector<stack_target> targets,
                         bool exile_on_leave_stack = false);
bool draw_card(Battle& b, int player);
void shuffle_library(Battle& b, int player);
bool change_control(Battle& b, int permanent_id, int controller, bool lasting = true);
struct token_copy;
void create_tokens_together(Battle& b, int controller, std::vector<token_copy> copies);
std::vector<int> create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                               bool tapped = false, bool attacking = false, bool created = true,
                               bool transformed = false);
struct token_copy {
    card definition;
    bool transformed = false;
    template<class Change> void modify(const Change& change) {
        change(definition);
        if (definition.transforms()) {
            card back = *definition.face_card;
            change(back);
            definition.face_card = std::make_shared<const card>(std::move(back));
        }
    }
};
token_copy token_copy_of(const permanent& original);
token_copy token_copy_of(const card& up, const card& whole, bool transformed);
void set_copied_stats(card& copy, int power, int toughness);
card copiable_values(const card& values, bool token);
bool become_copy(Battle& b, int object_id, const card_ref& values, bool until_end_of_turn);
void end_turn_copies(Battle& b);
}
