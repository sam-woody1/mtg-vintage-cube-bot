#pragma once

#include "player.h"
#include "stack.h"
#include "casting_permissions.h"
#include "zone_replacements.h"
#include "damage.h"
#include "draws.h"
#include "graveyard_order.h"
#include "shared_value.h"
#include <array>
#include <optional>
#include <random>
#include <set>

constexpr int opening_hand_size = 7;
constexpr int max_hand_size = 7;
constexpr int poison_to_lose = 10;

enum class turn_step {
    opening_hand,
    untap, upkeep, draw, 
    main1, 
    begin_combat, declare_attackers, declare_blockers, combat_damage, end_combat,
    main2, 
    end, cleanup, 
    game_over
};

struct delayed_trigger {
    card_ref source;
    int controller;
    int ability_index;
    int source_object_id;
    int object_id;
    trigger_step step = trigger_step::end;
    bool your_main = false;
    int amount = 0;
};

struct turn_trigger {
    card_ref source;
    int controller;
    int ability_index;
    int source_object_id;
    int until_turn_of = -1;
    int object_id = 0;
    int gained_at = 0;
};

struct linked_exile {
    int source_object_id;
    int card;
    zone return_to;
    bool on_leave;
    int until_monarch_opponent_of = -1;
};

struct ability_resolution_count {
    int source_object_id;
    effect_event event;
    int ability_index;
    int count;
};

struct combat_restriction {
    bool cant_block = true;
    int object_id = 0;
    int controller = -1;
};

struct last_known {
    card_ref values;
    card_ref whole;
    bool transformed = false;
    int controller = -1;
    int power = 0;
    color_mask colors = 0;
    int x = 0;
    int attached_to = 0;
    bool tapped = false;
    bool saddled = false;
    std::vector<keyword> keywords;
    std::vector<int> hidden_cards;
    std::map<std::string, int> counters;
};

namespace engine_detail {
struct permanent_spell {
    card_ref source;
    int controller = -1;
    bool dashed = false;
    bool warped = false;
    bool gains_haste = false;
    bool cleanup_sacrifice = false;
    std::optional<stack_target> enchanted{};
};

struct zone_move_followup {
    enum class kind { shuffle_library, complete_cleanup, attach_returned, take_milled, spell_cast, lose_milled } what;
    int player = -1;
    int object_id = 0;
    int card = 0;
    std::vector<int> cards{};
    bool to_battlefield = false;
};
}

struct loop_watch;
struct loop_ban;

struct Battle {
    Player players [2];

    // The rules let a player make mana during a cast, after its total cost is fixed (rules 601.2f-g); here it is made
    // before. So that a Treasure sacrificed for an affinity spell still counts, this is the game as it was before the
    // first permanent sacrificed for mana since the player last did anything else (locked_battle).
    std::shared_ptr<const Battle> before_mana{};
    int before_mana_player = -1;
    int paying_player = -1;
    bool pause_to_pay = false;
    bool any_targets = false;
    int actions_since_choice = 0;
    int actions_this_turn = 0;
    int loop_turn = 0;
    std::shared_ptr<const loop_watch> loop{};
    std::shared_ptr<const std::vector<loop_ban>> loop_bans{};
    std::shared_ptr<const std::vector<std::string>> barred_results{};
    std::vector<graveyard_order_request> graveyard_orders{};
    int next_graveyard_order_id = 1;

    int active_player = 0;
    int turn_number = 0;
    turn_step step = turn_step::untap;
    int winner = -1;
    int next_object_id = 1;
    int next_event_batch = 1;
    int next_card_id = 1;
    std::vector<card_instance> exile;
    std::vector<temporary_cast_permission> cast_permissions;
    int next_cast_permission_id = 1;
    std::vector<continuous_effect> continuous_effects;
    std::vector<delayed_trigger> delayed_triggers;
    std::vector<linked_exile> linked_exiles;
    struct exile_ability { int object_id; card_ref source; int ability_index; };
    std::vector<exile_ability> exile_abilities{};
    std::map<int, std::map<std::string, int>> exile_counters;
    std::map<std::tuple<int, int, int>, int> optional_done_turn;
    std::vector<int> extra_turns;
    int extra_combats = 0;
    std::vector<turn_trigger> turn_triggers;
    struct borrowed_permanent { int permanent_id; int source_id; int borrower; int previous; };
    std::vector<borrowed_permanent> borrowed;
    std::vector<std::pair<int, turn_trigger>> gains_as_permanent;
    std::vector<int> graveyard_arrivals;
    std::vector<int> discarded_this_turn;
    bool library_grew = false;
    struct departed_watcher { card_ref source; int controller; int id; };
    std::vector<departed_watcher> departed_watchers;
    bool begin_choice = false;
    std::vector<turn_trigger> emblems;
    int resume_player = -1;
    std::optional<engine_detail::zone_move_batch> zone_moves;
    std::vector<engine_detail::waiting_zone_moves> waiting_moves;
    std::vector<card_instance> incoming_tokens;
    int next_zone_choice_id = 1;
    std::shared_ptr<const std::vector<card>> name_pool{};
    std::vector<engine_detail::zone_move_followup> after_zone_moves;
    std::vector<engine_detail::prevention_effect> damage_prevention;
    std::vector<engine_detail::timed_draw_rule> timed_draw_rules;
    std::optional<engine_detail::damage_batch> pending_damage;
    std::optional<engine_detail::draw_batch> pending_draws;
    std::optional<event_choice> pending_event_choice;
    std::optional<engine_detail::legend_rule_choice> pending_legend_rule;
    std::vector<int> legend_rule_losers;
    std::optional<engine_detail::mana_choice> pending_mana_choice;
    std::optional<engine_detail::exiled_card_choice> pending_exiled_choice;
    int next_event_choice_id = 1;
    int next_rules_effect_id = 1;
    priority_state priority;
    bool combat_declared = false;
    bool had_attackers = false;
    bool combat_damage_dealt = false;
    enum class damage_step { only, first_strike, regular } combat_damage_step = damage_step::only;
    std::vector<int> first_strikers;
    bool cleanup_priority = false;
    std::mt19937 rng;
    std::vector<ability_resolution_count> ability_resolutions;
    std::vector<int> exile_if_dies;
    std::vector<combat_restriction> combat_restrictions;
    std::vector<int> last_created_tokens;
    shared_value<std::map<int, std::shared_ptr<const last_known>>> departed;
    int monarch = -1;
    int times_monarch[2] = {0, 0};
    enum class day_night { neither, day, night };
    day_night time_of_day = day_night::neither;
    int last_turn_player = -1;
    int damage_unpreventable_turn = 0;
    int next_timestamp = 1;
    std::vector<int> damage_by_toughness;
    std::vector<int> must_attack_player;
    struct granted_mana { int object_id; mana_ability ability; int timestamp = 0; };
    std::vector<granted_mana> granted_mana_abilities;
    static constexpr int granted_mana_index = 900;
};
bool no_maximum_hand_size(const Battle& b, int player);
inline std::size_t hand_size_limit(const Battle& b, int player) {
    return no_maximum_hand_size(b, player) ? static_cast<std::size_t>(-1) : static_cast<std::size_t>(max_hand_size);
}

constexpr int draw_result = -2;

void advance_step(Battle& b);
void lose_game(Battle& b, int loser);
bool check_state_based_actions(Battle& b);
bool play_card(Battle& b, int player_index, int hand_index,
               const std::vector<target>& targets = {}, const cost_choice& choice = {},
               const std::optional<mana_pool>& allocation = std::nullopt);
bool cast_from_graveyard(Battle& b, int player_index, int object_id,
                         const std::vector<target>& targets = {},
                         const std::optional<mana_pool>& allocation = std::nullopt,
                         const cost_choice& choice = {});
std::optional<card> spliced_definition(const Battle& b, int player, int spell_id, const card& definition,
                                       const std::vector<int>& ids, mana_cost& cost);
bool may_play_from_graveyard(const Battle& b, int player);
bool turn_face_up(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation = std::nullopt,
                  const cost_choice& choice = {});
bool plot_card(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation = std::nullopt);
bool cast_prepared(Battle& b, int player, int permanent_id, const std::vector<target>& targets = {},
                   const std::optional<mana_pool>& allocation = std::nullopt, const cost_choice& choice = {});
using companion_choices = std::array<std::optional<card>, 2>;
void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed,
                  int starting_player = 0, const companion_choices& companions = {});
std::string companion_problem(const card& companion, const std::vector<card>& deck);
bool companion_to_hand(Battle& b, int player, const std::optional<mana_pool>& allocation = std::nullopt);
bool keep_hand(Battle& b, int player_index);
bool mulligan(Battle& b, int player_index);
bool begin_with_card(Battle& b, int player_index, int card_id, int exile_id);
bool can_begin_with(const card& c);
bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes);
bool tap_for_mana (Battle& b, int player_index, int permanent_index);
permanent* find_permanent(Battle& b, int id);
const permanent* find_permanent(const Battle& b, int id);
const last_known* last_known_of(const Battle& b, int id);
void mark_damage(Battle& b, const target& t, int amount, bool deathtouch = false);
int current_power(const Battle& b, const permanent& p);
int current_toughness(const Battle& b, const permanent& p);
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes);

namespace engine_detail {
bool sorcery_timing(const Battle& b, int player);
void complete_cleanup(Battle& b);
void set_time_of_day(Battle& b, Battle::day_night time);
void turn_with_the_time(Battle& b);
void finish_game(Battle& b, int winner);

struct cost_payment {
    mana_pool mana;
    std::vector<restricted_mana> restricted;
    int life = 0;
};
void loosen_mana(mana_cost& total, cost_choice& paying, bool any_type);
std::optional<cost_payment> plan_cost_payment(const Player& p, int life, const mana_cost& cost,
                                              const cost_choice& choice,
                                              const std::optional<mana_pool>& allocation = std::nullopt);

template <class Request>
const Request* pending_resolution_choice(const Battle& b) {
    if (b.step == turn_step::game_over || b.zone_moves || !b.priority.resolving || !b.priority.resolving->choice)
        return nullptr;
    return std::get_if<Request>(&*b.priority.resolving->choice);
}
void finish_resolution_choice(Battle& b);
void after_zone_moves(Battle& b, zone_move_followup followup);
bool run_zone_move_followups(Battle& b);
}

