#pragma once

#include "player.h"
#include "stack.h"
#include "casting_permissions.h"
#include "zone_replacements.h"
#include "damage.h"
#include "draws.h"
#include "graveyard_order.h"
#include <array>
#include <optional>
#include <random>
#include <set>

constexpr int opening_hand_size = 7;
constexpr int max_hand_size = 7;
constexpr int poison_to_lose = 10;   // rule 704.5c


enum class turn_step {
    opening_hand,
    untap, upkeep, draw, 
    main1, 
    begin_combat, declare_attackers, declare_blockers, combat_damage, end_combat,
    main2, 
    end, cleanup, 
    game_over
};

// "At the beginning of the next end step, sacrifice it": set up as an instruction resolves
// (rule 603.7). It triggers once, at the beginning of the next end step after it was set up, and
// its ability is the source's 'delayed' rows with `ability_index`, about `object_id`.
struct delayed_trigger {
    card_ref source;
    int controller;
    int ability_index;
    int source_object_id;
    int object_id;                              // "it", or 0 when it isn't about an object
    trigger_step step = trigger_step::end;      // the next beginning of this step
    bool your_main = false;                     // instead: the controller's next main phase
    int amount = 0;                             // an amount fixed when it was set up (the trigger's X)
};

// A triggered ability a player has until end of turn (rule 603.7): the source's granted ability
// `ability_index`.
struct turn_trigger {
    card_ref source;
    int controller;
    int ability_index;
    int source_object_id;
    int until_turn_of = -1;   // "until your next turn": kept past cleanup, until this player's next turn
    int object_id = 0;        // "whenever that creature ...": only events about this permanent (0: any)
    int gained_at = 0;        // set: that permanent has the ability itself, since this timestamp
};

// A card exiled by a permanent's ability and linked to it (rule 610.3, 607).
struct linked_exile {
    int source_object_id;   // the permanent whose ability exiled it
    int card;               // card_identity::id of the exiled card
    zone return_to;         // where it returns: the battlefield or its owner's hand
    bool on_leave;          // returns as soon as the source leaves the battlefield
    // "Until an opponent becomes the monarch": it returns when an opponent of this player becomes
    // the monarch (-1: not that kind). The source leaving changes nothing.
    int until_monarch_opponent_of = -1;
};

// How many times an activated or triggered ability of one object has resolved this turn ("If this
// is the second time this ability has resolved this turn"). Cleared as each turn begins.
struct ability_resolution_count {
    int source_object_id;
    effect_event event;
    int ability_index;
    int count;
};

// "Target creature can't block this turn", "creatures target player controls can't block this
// turn", "it can't be blocked this turn" (rule 509.1b). Not abilities: they last until cleanup.
struct combat_restriction {
    bool cant_block = true;   // false: can't be blocked
    int object_id = 0;        // that permanent; 0: every creature `controller` controls
    int controller = -1;
};

namespace engine_detail {
// What a resolving permanent spell gives the permanent it becomes (rule 400.7a), applied as it
// enters: the entry may first wait for a choice.
struct permanent_spell {
    card_ref source;
    int controller = -1;
    bool dashed = false;
    bool warped = false;
    bool gains_haste = false;
    bool cleanup_sacrifice = false;
    std::optional<stack_target> enchanted{};   // an Aura spell's target
};

struct zone_move_followup {
    enum class kind { shuffle_library, complete_cleanup, attach_returned, take_milled, spell_cast, lose_milled } what;
    int player = -1;   // shuffle_library, take_milled: whose library; lose_milled: who loses their total mana value
    int object_id = 0;   // attach_returned (Animate Dead, Necromancy): the Aura; spell_cast: the spell, its costs paid
    int card = 0;        // ... and the physical card it put onto the battlefield
    std::vector<int> cards{};   // take_milled: the physical cards picked from those milled; lose_milled: all of them
    bool to_battlefield = false;   // take_milled: onto the battlefield rather than into the hand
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
    // Only within play_card and the like: the player making mana for the spell or ability just put on the stack
    // (cost_choice::mana). No player has priority, and state-based actions and triggers wait.
    int paying_player = -1;
    bool pause_to_pay = false;   // payment_due_for: stop there and throw the payment_due
    bool any_targets = false;    // payment_due_for: whatever its targets are
    // Endless loops (endless_loops.h): the actions in a row that started nothing, and once there are many, the position
    // the game is compared with.
    int actions_since_choice = 0;
    int actions_this_turn = 0;
    int loop_turn = 0;   // the turn those are of
    std::shared_ptr<const loop_watch> loop{};
    // Choices this turn that would go on with a loop its player must end, and what they lead to from this position.
    std::shared_ptr<const std::vector<loop_ban>> loop_bans{};
    std::shared_ptr<const std::vector<std::string>> barred_results{};
    std::vector<graveyard_order_request> graveyard_orders{};   // questions still to be answered
    int next_graveyard_order_id = 1;

    int active_player = 0;
    int turn_number = 0;      // incremented at the start of each turn
    turn_step step = turn_step::untap;
    int winner = -1;          // index of the winning player, -1 if none yet, draw_result (-2) for a draw
    int next_object_id = 1;
    int next_event_batch = 1;   // game_event::batch: objects leaving the battlefield together
    int next_card_id = 1;
    std::vector<card_instance> exile;
    std::vector<temporary_cast_permission> cast_permissions;
    int next_cast_permission_id = 1;
    std::vector<continuous_effect> continuous_effects;
    std::vector<delayed_trigger> delayed_triggers;
    std::vector<linked_exile> linked_exiles;
    // MTGO cube (Q): exiled cards that have gained an activated ability of another card (object ID, that card, index).
    struct exile_ability { int object_id; card_ref source; int ability_index; };
    std::vector<exile_ability> exile_abilities{};
    // Lane W: counters on cards in exile ("exile it with a void counter on it"), by the card's object ID
    // in exile. A card that leaves exile is a new object without them (rule 122.2).
    std::map<int, std::map<std::string, int>> exile_counters;
    // Each object's power as it last existed on the battlefield (rule 608.2h), by its ID there.
    std::map<int, int> last_known_power;
    std::map<int, color_mask> last_known_colors;
    // "You may ... Do this only once each turn" (rule 603.2h): the turn it was last done, by player, source and ability.
    std::map<std::tuple<int, int, int>, int> optional_done_turn;
    // Extra turns still to come; the last one added is taken first (rule 500.7).
    std::vector<int> extra_turns;
    int extra_combats = 0;   // lane Y: combat phases still to come right after this one (rule 500.8)
    std::vector<turn_trigger> turn_triggers;   // granted "this turn" triggers; they end at cleanup
    // Emblems' triggered abilities (rule 114): in the command zone for the rest of the game.
    // source_object_id is -1: an emblem is no permanent.
    // Lane Y: "gain control of ... for as long as <this permanent> remains on the battlefield": once the source has
    // left, state-based checks give each permanent back to the player who controlled it before.
    struct borrowed_permanent { int permanent_id; int source_id; int borrower; int previous; };
    std::vector<borrowed_permanent> borrowed;
    // Lane Y (Serra Paragon): a card played from the graveyard gains an ability as a permanent: kept here by card
    // identity while the spell is on the stack, and with the emblems once it has entered.
    std::vector<std::pair<int, turn_trigger>> gains_as_permanent;
    std::vector<int> graveyard_arrivals;    // MTGO cube: the cards put into a graveyard this turn, by their object ID there
    std::vector<int> discarded_this_turn;   // lane Y (mayhem): the graveyard cards discarded this turn, by object ID
    bool library_grew = false;   // lane Y: a card went into a library since state-based actions were last checked
    // Permanents with a cards_into_library ability that were themselves put into a library since then: they see
    // it happen (rule 603.10a).
    struct departed_watcher { card_ref source; int controller; int id; };
    std::vector<departed_watcher> departed_watchers;
    bool begin_choice = false;   // lane Y: opening_hand's last question (begin_with_card)
    std::vector<turn_trigger> emblems;
    int resume_player = -1;   // after the extra turns, the player whose turn comes next in the usual order
    std::optional<engine_detail::zone_move_batch> zone_moves;
    std::vector<engine_detail::waiting_zone_moves> waiting_moves;   // made in order once zone_moves is done
    std::vector<card_instance> incoming_tokens;   // zone::nowhere: the tokens zone_moves puts onto the battlefield
    int next_zone_choice_id = 1;
    // The cards whose names a player may choose ("choose a card name"): the whole cube or format. Set
    // it before the game starts. Empty: only the cards the choosing player knows (nameable_cards).
    std::shared_ptr<const std::vector<card>> name_pool{};
    // Steps that wait for a paused zone move to finish, run in order (see continue_after_game_event).
    std::vector<engine_detail::zone_move_followup> after_zone_moves;
    std::vector<engine_detail::prevention_effect> damage_prevention;
    std::vector<engine_detail::timed_draw_rule> timed_draw_rules;
    std::optional<engine_detail::damage_batch> pending_damage;
    std::optional<engine_detail::draw_batch> pending_draws;
    std::optional<event_choice> pending_event_choice;
    std::optional<engine_detail::legend_rule_choice> pending_legend_rule;
    // The legendary permanents their controllers didn't keep: they go with the other state-based actions.
    std::vector<int> legend_rule_losers;
    std::optional<engine_detail::mana_choice> pending_mana_choice;
    std::optional<engine_detail::exiled_card_choice> pending_exiled_choice;   // lane W
    int next_event_choice_id = 1;
    int next_rules_effect_id = 1;
    priority_state priority;
    bool combat_declared = false;  // mandatory declaration for the current combat step
    bool had_attackers = false;
    bool combat_damage_dealt = false;
    // Combat with first or double strike has two combat damage steps (rule 510.4).
    enum class damage_step { only, first_strike, regular } combat_damage_step = damage_step::only;
    std::vector<int> first_strikers;   // had first or double strike as the first-strike step began
    bool cleanup_priority = false;
    std::mt19937 rng;
    std::vector<ability_resolution_count> ability_resolutions;   // this turn's
    // "If that creature would die this turn, exile it instead": the creatures' object IDs. The
    // replacement ends at cleanup.
    std::vector<int> exile_if_dies;
    std::vector<combat_restriction> combat_restrictions;   // this turn's; cleared at cleanup
    // The tokens the last create_tokens call made ("attach this Equipment to it").
    std::vector<int> last_created_tokens;
    // The counters each permanent had as it left the battlefield (rule 608.2h), by its ID there.
    std::map<int, std::map<std::string, int>> last_known_counters;
    std::map<int, std::vector<int>> last_known_hidden;   // permanent::hidden_cards of a permanent that left
    // What each Equipment or Aura was attached to as it left the battlefield, by its ID there.
    std::map<int, int> last_known_attachment;
    // The keywords it had as it left that matter to damage its abilities deal (rules 702.2e, 702.15c, 702.90d).
    std::map<int, std::vector<keyword>> last_known_keywords;
    std::set<int> last_known_saddled;   // permanents that were saddled as they left
    std::set<int> last_known_tapped;    // and those that were tapped
    // Lane R: the X each permanent's spell was cast with, as it left the battlefield, by its ID there.
    std::map<int, int> last_known_x;
    // Lane S: each permanent's copiable values and controller as it left the battlefield, by its
    // ID there ("create a token that's a copy of it" after it has left, rule 707.4 / 608.2h).
    struct known_copiable {
        card_ref values;
        int controller = -1;
        card_ref whole{};          // transformed: the whole double-faced card
        bool transformed = false;
    };
    std::map<int, known_copiable> last_known_copiable;
    int monarch = -1;   // the player who is the monarch (rule 724), or -1 while there is none
    int times_monarch[2] = {0, 0};   // how often each player has become the monarch (rule 610.3b)
    // Lane V: day and night (rule 726). Neither until a daybound or nightbound permanent is on the
    // battlefield; then it changes as each untap step begins, by the spells the previous turn's
    // active player cast (last_turn_player).
    enum class day_night { neither, day, night };
    day_night time_of_day = day_night::neither;
    int last_turn_player = -1;
    // Lane X: the turn_number of the turn in which "damage can't be prevented" (Impractical Joke); 0: none.
    int damage_unpreventable_turn = 0;
    int next_timestamp = 1;   // rule 613.7: permanents, continuous effects and keyword counters take the next one
    // Lane X: creatures that assign combat damage equal to their toughness this turn (Plagon); cleared at cleanup.
    std::vector<int> damage_by_toughness;
    // Lane X: creatures that attack the defending player this combat if able (Ursine Monstrosity); cleared as
    // combat ends and at cleanup.
    std::vector<int> must_attack_player;
    // Lane X: mana abilities granted to permanents until end of turn (Rain of Filth), each with its permanent's
    // object ID; cleared at cleanup. Their indexes start at granted_mana_index.
    struct granted_mana { int object_id; mana_ability ability; int timestamp = 0; };
    std::vector<granted_mana> granted_mana_abilities;
    static constexpr int granted_mana_index = 900;
};
// "You have no maximum hand size": from an emblem or a permanent (Proft's Eidetic Memory).
bool no_maximum_hand_size(const Battle& b, int player);
// The most cards the player may keep at cleanup (rule 402.2): seven, or any number.
inline std::size_t hand_size_limit(const Battle& b, int player) {
    return no_maximum_hand_size(b, player) ? static_cast<std::size_t>(-1) : static_cast<std::size_t>(max_hand_size);
}


constexpr int draw_result = -2;

void advance_step(Battle& b);
// Also how a harness has a player concede (rule 104.3a), at any time: it is never among the listed actions.
void lose_game(Battle& b, int loser);
bool check_state_based_actions(Battle& b);
// `choice` settles hybrid, Phyrexian and X symbols; `allocation` pays the resulting mana exactly.
bool play_card(Battle& b, int player_index, int hand_index,
               const std::vector<target>& targets = {}, const cost_choice& choice = {},
               const std::optional<mana_pool>& allocation = std::nullopt);
// (Lane Y, Bolas's Citadel: also the top card of the player's own library, a spell there for life equal
// to its mana value rather than its mana cost; choice.adventure or back_face casts that face.)
bool cast_from_graveyard(Battle& b, int player_index, int object_id,
                         const std::vector<target>& targets = {},
                         const std::optional<mana_pool>& allocation = std::nullopt,
                         const cost_choice& choice = {});
// Lane Y: splice onto Arcane (rule 702.47): `definition`, the Arcane spell `spell_id` being cast, with the
// effects of the hand cards `ids` added in order. Each splice cost is added to `cost`. Empty if they
// can't be spliced onto it.
std::optional<card> spliced_definition(const Battle& b, int player, int spell_id, const card& definition,
                                       const std::vector<int>& ids, mana_cost& cost);
// "Until end of turn, you may play lands and cast spells from your graveyard" (Yawgmoth's Will):
// cast_from_graveyard then takes any card there, for its own cost (cost_choice::graveyard_play
// picks that over the card's own flashback or escape).
bool may_play_from_graveyard(const Battle& b, int player);
// Lane U: plot (rule 702.170a), a special action: pay a hand card's plot cost and exile it; on a
// later turn its owner may cast it from exile without paying its mana cost. False if not allowed.
// Lane Y (rule 708.7): a special action: the controller of a face-down creature card turns it face up for its mana cost
// any time they have priority ({X} is 0).
bool turn_face_up(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation = std::nullopt,
                  const cost_choice& choice = {});
bool plot_card(Battle& b, int player, int object_id, const std::optional<mana_pool>& allocation = std::nullopt);
// While a permanent `player` controls is prepared, cast a copy of its prepare spell (with that
// spell's mana cost and timing). Doing so makes the permanent unprepared.
bool cast_prepared(Battle& b, int player, int permanent_id, const std::vector<target>& targets = {},
                   const std::optional<mana_pool>& allocation = std::nullopt, const cost_choice& choice = {});
// `companions`: each player's chosen companion (rule 103.2b), a card that isn't in the deck. Throws
// std::invalid_argument if a deck doesn't meet its companion's condition.
using companion_choices = std::array<std::optional<card>, 2>;
void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed,
                  int starting_player = 0, const companion_choices& companions = {});
// Why this card can't be the companion of a player with this starting deck; empty if it can.
std::string companion_problem(const card& companion, const std::vector<card>& deck);
// Rule 116.2g, a special action: once a game, any time they could cast a sorcery, a player may pay {3} and put
// their companion from outside the game into their hand.
bool companion_to_hand(Battle& b, int player, const std::optional<mana_pool>& allocation = std::nullopt);
bool keep_hand(Battle& b, int player_index);
bool mulligan(Battle& b, int player_index);
// Lane Y (rule 103.6): once both hands are kept, the player who isn't the starting player may begin the game with a
// begins_on_battlefield card of their hand on the battlefield (Battle::begin_choice). `exile_id`: the other hand card
// exiled for it, 0 only with no other card. keep_hand declines.
bool begin_with_card(Battle& b, int player_index, int card_id, int exile_id);
bool can_begin_with(const card& c);
bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes);
bool tap_for_mana (Battle& b, int player_index, int permanent_index);
permanent* find_permanent(Battle& b, int id);   // nullptr if nothing has that id (it left the battlefield)
const permanent* find_permanent(const Battle& b, int id);
// deathtouch = the damage comes from a deathtouch source (any amount kills a creature)
void mark_damage(Battle& b, const target& t, int amount, bool deathtouch = false);
int current_power(const Battle& b, const permanent& p);
int current_toughness(const Battle& b, const permanent& p);
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes);

namespace engine_detail {
// Your main phase with an empty stack: when sorceries are cast (rule 307.1).
bool sorcery_timing(const Battle& b, int player);
void complete_cleanup(Battle& b);
// Lane V: it becomes day or night; daybound or nightbound permanents transform (rule 726.1).
void set_time_of_day(Battle& b, Battle::day_night time);
void turn_with_the_time(Battle& b);
void finish_game(Battle& b, int winner);

// How a cost that isn't a spell's (an ability's, "you may pay {4}") is paid: the player's pools
// after it and the life to pay. Restricted mana that may be spent on such a cost goes first.
struct cost_payment {
    mana_pool mana;
    std::vector<restricted_mana> restricted;
    int life = 0;
};
// `life`: the life the player has left for the cost's Phyrexian symbols.
// Every colored symbol not paid with life takes one mana of any color (with `any_type`, {C} too: mana of any type).
void loosen_mana(mana_cost& total, cost_choice& paying, bool any_type);
std::optional<cost_payment> plan_cost_payment(const Player& p, int life, const mana_cost& cost,
                                              const cost_choice& choice,
                                              const std::optional<mana_pool>& allocation = std::nullopt);

// The resolution choice of type Request that is waiting for an answer, if that is the one.
template <class Request>
const Request* pending_resolution_choice(const Battle& b) {
    if (b.step == turn_step::game_over || b.zone_moves || !b.priority.resolving || !b.priority.resolving->choice)
        return nullptr;
    return std::get_if<Request>(&*b.priority.resolving->choice);
}
// Clears the answered choice and carries on resolving, unless a game event is still pending.
void finish_resolution_choice(Battle& b);
// Runs `followup` now, or once the pending zone move finishes.
void after_zone_moves(Battle& b, zone_move_followup followup);
bool run_zone_move_followups(Battle& b);
}

