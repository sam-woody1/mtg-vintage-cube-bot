#pragma once

#include "cards.h"
#include "card_instance.h"

#include <vector>

struct Battle;
struct card_instance;
struct permanent;

struct active_static {
    const permanent* source;
    const static_ability* ability;
};
std::vector<active_static> characteristic_statics(const Battle& b, unsigned layers);

bool static_condition_holds(const Battle& b, const static_ability& ability, const permanent& source);
class casting_card {
public:
    explicit casting_card(int object_id);
    ~casting_card();
    casting_card(const casting_card&) = delete;
    casting_card& operator=(const casting_card&) = delete;

private:
    int before;
};

bool has_city_blessing(const Battle& b, int player);
bool has_delirium(const Battle& b, int player);
int graveyard_card_types(const Battle& b);
bool noncombat_damage_as_counters(const Battle& b, int player);
int graveyard_card_types(const Battle& b, int player);
unsigned card_type_bits(const card& c);
int count_bits(unsigned bits);
int land_plays_allowed(const Battle& b, int player);
mana_cost adjusted_spell_cost(const Battle& b, int caster, const card& spell, const mana_cost& cost, bool from_hand = true);
const Battle* locked_battle(const Battle& b, int player);
int spell_cost_reduction(const Battle& b, int caster, const card& spell, bool from_hand);
int graveyard_matching(const Battle& b, int player, const target_filter& filter);
bool ignores_legend_rule(const Battle& b, const permanent& object);
bool may_look_at_library_top(const Battle& b, int player);
bool may_cast_from_library_top(const Battle& b, int player, const card& spell);
bool must_attack(const Battle& b, const permanent& object);
bool loyalty_at_instant_speed(const Battle& b, const permanent& object);
constexpr int lent_ability_base = 1000000;
struct lent_ability {
    int index = 0;
    card_ref source{};
    int own_index = 0;
};
inline int lent_index(const card& source, int own_index) { return lent_ability_base + source.id * 100 + own_index; }
std::vector<card_ref> lending_cards(const Battle& b, const permanent& object);
std::vector<lent_ability> lent_abilities(const Battle& b, const permanent& object);
bool any_color_activates(const Battle& b, const permanent& object);
color_mask painted_colors(const Battle& b);
color_mask color_named(const std::string& name);
int crew_power(const Battle& b, const permanent& object);
bool blocks_only_flying(const Battle& b, const permanent& object);
bool prevents_damage_to_self(const Battle& b, const permanent& object);
bool untaps_during_untap(const Battle& b, const permanent& object);
bool may_play_lands_from_graveyard(const Battle& b, int player);
bool may_play_from_library_top(const Battle& b, int player);
int draws_allowed_per_turn(const Battle& b, int player);
bool lost_abilities_since(const Battle& b, const permanent& object, int timestamp);
bool has_ability_now(const Battle& b, const permanent& object, int gained);
bool casts_only_at_sorcery_speed(const Battle& b, int player);
int min_blockers(const Battle& b, const permanent& attacker);
bool cant_be_blocked_by(const Battle& b, const permanent& attacker, const permanent& blocker);
bool combat_damage_unpreventable(const Battle& b, const permanent& source);
int token_doublings(const Battle& b, int player);
mana_cost extra_mana_when_tapped(const Battle& b, int player, const permanent& tapped);
int extra_produced_mana(const Battle& b, int player, const permanent& tapped);
bool has_granted_retrace(const Battle& b, int player, const card& c);
int granted_escape_exiles(const Battle& b, int player, const card& c);
bool cant_cast_spells(const Battle& b, int player);
bool spells_cant_be_countered(const Battle& b, int player);
int ability_cost_reduction(const Battle& b, int player, const permanent* source, bool no_minimum = false);
mana_cost reduced_ability_cost(const Battle& b, int player, const permanent* source, mana_cost cost);
bool activation_forbidden(const Battle& b, const std::string& source_name);
int ability_cost_increase(const Battle& b, const std::string& source_name);

int extra_draws(const Battle& b, int player);
int connive_extra_draws(const Battle& b, int player);
bool damage_heals(const Battle& b, const permanent& object);

int graveyard_cast_source(const Battle& b, int player, const card& c, int x = 0, int chosen = 0);
std::vector<int> graveyard_cast_sources(const Battle& b, int player, const card& c, int x = 0);
int graveyard_spell_reduction(const Battle& b, int player);
bool cant_be_forced(const Battle& b, int player, int controller);
bool has_mayhem(const Battle& b, int player, const card_instance& object);
