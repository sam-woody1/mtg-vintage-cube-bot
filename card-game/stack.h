#pragma once

#include "card_instance.h"
#include "library_search.h"
#include "library_look.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "color_choice.h"

#include <variant>

struct Battle;

// A selection from the current board. Long-lived stack entries use object IDs.
struct target {
    int player_index = -1;
    int permanent_index = -1;  // -1 selects the player
    int stack_id = 0;          // selects a stack item when positive
    int graveyard_id = 0;      // selects a graveyard object when positive
    int exile_id = 0;         // selects an exile object when positive
    // Selects a permanent by object ID. Game actions must use this instead of permanent_index;
    // apply_game_action turns it into the permanent's current position.
    int permanent_id = 0;
};

struct stack_target {
    int player_index = -1;    // set for player targets
    int permanent_id = 0;     // set for permanent targets
    int stack_id = 0;
    int graveyard_id = 0;
    int exile_id = 0;
};

enum class stack_entry_kind { spell, trigger, activated_ability };

// Lane P: a sacrificed creature as it last existed on the battlefield (rule 608.2h), for "When you
// do, ... X is that creature's power. If the sacrificed creature was a Hamster, ...".
struct sacrificed_snapshot {
    std::vector<card_type> types;
    color_mask colors = 0;
    int mana_value = 0;
    int power = 0;
    int toughness = 0;
    int controller = -1;
    std::vector<std::string> subtypes;
    std::vector<keyword> keywords;
};


struct stack_entry {
    stack_entry_kind kind;
    int controller;
    card_ref source;
    effect_event event;
    std::vector<stack_target> targets;
    int ability_index = 1;
    int id = 0;
    std::optional<card_identity> physical_card = std::nullopt;
    bool exile_on_leave_stack = false;
    bool exile_only_from_graveyard = false;   // "if it would be put into your graveyard, exile it instead" only
    int x = 0;                   // the value chosen for {X} as the spell was cast
    int source_object_id = 0;    // the source object of an activated or triggered ability
    int ability_object_id = 0;   // the creature a granted triggered ability belongs to, if it isn't source_object_id
    int event_object_id = 0;     // a triggered ability: the object its event happened to
    int event_stack_id = 0;      // a becomes_target trigger: the spell or ability that targeted it
    int event_batch = 0;         // a once_per_batch trigger: the batch of objects that left together
    bool uncounterable = false;  // "that spell can't be countered"
    bool kicked = false;         // a spell cast with its kicker paid
    bool evoked = false;         // a spell cast for its evoke cost
    bool dashed = false;         // a spell cast for its dash cost (rule 702.109)
    bool gains_haste = false;    // lane Y: haste until end of turn, from the mana spent on it (Arena of Glory)
    bool warped = false;         // lane U: a spell cast for its warp cost (rule 702.185)
    int time_counters = 0;       // MTGO cube: a spell cast for its impending cost: the time counters it enters with
    bool cast_from_exile = false;   // MTGO cube: a spell cast from exile (not a copy of one)
    bool escaped = false;        // a spell cast with escape (rule 702.138); so is the permanent it becomes
    bool alternative = false;    // a spell cast for an alternative cost (card_cost_options kind 'alternative')
    std::vector<int> modes{};    // a modal spell's chosen modes, in printed order (rule 700.2)
    // An adventure (rule 715.3): `source` is the adventure; the card is `whole_card`, which is what
    // leaves the stack. Resolving, it is exiled and its caster may cast the creature from there.
    bool adventure = false;
    // A modal double-faced card cast as its back face: `source` is that face, `whole_card` the card.
    // It resolves onto the battlefield with that face up.
    bool back_face = false;
    card_ref whole_card{};
    // Lane Y: spliced onto (rule 702.47): `source` is the card with the spliced effects added, and the
    // card itself is `whole_card`.
    bool spliced = false;
    bool uses_whole_card() const { return adventure || back_face || spliced; }
    // Lane Y: the card in hand (ninjutsu) or graveyard (stays_in_graveyard) the ability came from, and what the returned creature was attacking (0: the player).
    int hand_card_id = 0;
    int ninja_planeswalker = 0;
    int times_opponent_monarch = 0;   // a trigger: Battle::times_monarch of its controller's opponent as it triggered
    // A copy of a spell (a prepared permanent's prepare spell): no physical card. It ceases to
    // exist when it leaves the stack (rule 707.10a).
    bool copy = false;
    bool bought_back = false;    // cast with its buyback cost paid: to its owner's hand as it resolves
    // How many colors of mana were spent to cast it (converge, sunburst; rules 702.44a, 702.140b).
    int colors_spent = 0;
    int mana_spent = 0;          // MTGO cube: how much mana was spent to cast it (a trigger: its source permanent's spell)
    int spent_type = 0;          // MTGO cube, an activated ability: a type of mana spent on it (1-6: W U B R G C; 0: none)
    int delved_spells = 0;       // MTGO cube: the instant and sorcery cards exiled with its delve
    int event_player = -1;       // MTGO cube, a triggered ability: the player its event was about
    int event_amount = 0;        // a triggered ability: its event's amount ("that much damage")
    // A triggered ability whose event moved its object: the object it became where it went (a
    // dying creature's card in the graveyard), for "return it" and "shuffle it into its owner's
    // library". 0: it didn't move, or the event's object is already that object.
    int event_moved_id = 0;
    int source_owner = -1;       // a triggered ability: the owner of its source as it triggered
    // A divided instruction's amount for each of its targets, in order (cost_choice::division).
    std::vector<int> division{};
    // A flash_sacrifice spell cast any time a sorcery couldn't have been (Necromancy): the permanent
    // it becomes is sacrificed at the beginning of the next cleanup step.
    bool without_sorcery_timing = false;
    // A triggered ability of a permanent: the creature that permanent's return_and_attach put onto
    // the battlefield, as the ability triggered (sacrifice_returned; rule 603.10 looks back).
    int returned_creature = 0;
    int replicate = 0;     // a spell: how many times its replicate cost was paid
    int storm_count = 0;   // a spell: how many spells were cast before it this turn (storm)
    // A "when you cast this spell" trigger: the spell as it was cast, for copying it after it has
    // left the stack (last known information).
    std::shared_ptr<const stack_entry> cast_spell{};
    // A cast trigger with targets_permanent: the permanents the spell targeted as it was cast
    // ("gain control of those permanents").
    std::vector<int> event_permanents{};
    // Lane P, a reflexive ability: the one creature the ability that set it up sacrificed (its
    // event_amount is that creature's power).
    std::optional<sacrificed_snapshot> sacrificed{};
    // Lane T: an activated ability: the total mana value of what its cost sacrificed.
    int cost_sacrificed_mana_value = 0;
    // A waiting trigger: 0, or 1 more than the round of the trigger whose placing on the stack set it off.
    int placing_round = 0;
};

// A copy of a spell being put on the stack (rule 707.10c): its controller may choose new targets.
struct copy_target_request {
    int id;
    int player;
    stack_entry copy;   // with the original's targets
};

struct resolution_progress {
    // The card's effects this entry carries out, by index, in order: its event and ability, and
    // for a modal spell each chosen mode's instructions (instruction_order). next_effect and
    // follow_up_effect count positions in it.
    std::vector<std::size_t> order;
    std::size_t next_effect = 0;
    std::size_t next_target = 0;
    std::vector<bool> legal_targets;
    // The choice resolution is waiting for, if any. Exactly one can be pending at a time.
    std::optional<std::variant<library_search_request, library_look_request, hand_choice_request,
                               optional_choice_request, mana_payment_request, permanent_choice_request,
                               color_choice_request, copy_target_request>> choice;
    std::optional<bool> optional_answer;   // the reply to the "you may" for the next instruction
    std::optional<bool> payment_answer;    // whether "unless its controller pays" was paid
    std::optional<color_mask> chosen_color;   // "the color of your choice" (0: colorless)
    int target_controller = -1;   // "its controller": the last chosen target's, as it was chosen
    std::optional<stack_target> previous_target;   // "it": the last chosen target, if it was legal
    target_kind previous_kind = target_kind::none;  // ... and the kind its instruction chose
    bool did_optional = false;    // the last "you may" instruction was done ("When you do")
    // A draw or discard instruction is carried out one player at a time in APNAP order (rule
    // 101.4): the players still to go, kept across pauses.
    std::vector<int> players_left;
    // The objects chosen so far for the current per-player instruction (discards, cards put onto
    // the battlefield, sacrifices, untaps). They are acted on together once every player has
    // chosen (rule 101.4).
    std::vector<int> held_objects;
    // Each target's mana value as resolution began, for amounts that read it after the target
    // has moved (last known information, rule 608.2h). -1 for a player.
    std::vector<int> target_mana_values;
    bool spell_to_library = false;   // shuffle_self_into_library: where the spell goes as it finishes
    bool spell_to_exile = false;     // exile_self
    std::vector<int> target_powers;   // each target's power as resolution began; -1 if not a permanent
    int exiled_count = 0;             // lane Y: how many permanents the last exile instruction exiled
    int discarded = 0;                // the cards this ability's discard instructions have discarded so far
    std::vector<int> discarded_cards{};   // lane Y: the identities of the cards the last discard instruction discarded
    int discarded_nonland = 0;        // ... and how many of them weren't land cards
    unsigned discarded_types = 0;     // lane W: the card types (bits by card_type) among them
    int moved_mana_value = 0;         // the total mana value of the cards the last top_to_hand moved
    // The first targeted graveyard card as resolution began, for "if it's a green card" after it
    // has moved (last known information, rule 608.2h).
    std::optional<card_ref> target_card;
    // Physical cards (card_identity::id) the current instruction moved, whose then_gains and
    // then_delayed are still to be applied once the move has finished, and that instruction.
    std::vector<int> follow_up_cards;
    std::size_t follow_up_effect = 0;
    // The how-manyth time this ability (or spell) of this object has resolved this turn, this one
    // included (nth_resolution).
    int resolution_number = 0;
    // "You may remove a counter from it": the kind of counter being offered next, by position
    // among the kinds it has (remove_counters with counter_kind 'any').
    std::size_t counter_offer = 0;
    // The source permanent of the ability the last counter instruction countered (0: none).
    int countered_source = 0;
    // copy_spell: the spell being copied, how many copies are still to be made (-1: not started),
    // and whether its cost was paid.
    std::shared_ptr<const stack_entry> copy_of{};
    int copies_left = -1;
    bool copy_paid = false;
    // The tokens this ability's last create_token instruction created ("attach this to it").
    std::vector<int> created_tokens;
    // The cards (their IDs in exile) this ability's last exile_library_top instruction exiled
    // ("You may cast that card").
    std::vector<int> exiled_cards;
    // separate_piles: 0 not started; 1 the controller is separating; 2 the player is choosing a
    // pile. `pile` is the first pile, `pile_player` whose permanents they are.
    int pile_stage = 0;
    int proliferate_player = 0;   // proliferate: the player whose counters are next
    int pile_player = -1;
    std::vector<int> pile;
    std::optional<bool> flip_won;   // this ability's last coin flip (flip_coin), if it has flipped
    // Lane W: the exiled card (object ID) the controller chose for the current instruction (linked_to_graveyard,
    // play_marked_exiled), once chosen.
    std::optional<int> exiled_choice;
    int searched_card = 0;      // MTGO cube: the physical card this ability's last search into exile found
    bool ward_discard = false;    // MTGO cube: a counter's "unless they discard a card" is being asked
    int exiled_creatures = 0;     // MTGO cube: the creature cards exile_graveyard_card exiled
    int returned_to_hand = 0;   // MTGO cube: the cards return_to_hand returned to the controller's own hand
    int times_paid = 0;   // lane Y, pay_one_repeatedly
    // Lane Y, exile_own_graveyard: whether the player is picking cards, and those picked so far (object IDs).
    bool picking = false;
    std::vector<int> picked{};
    // The physical card (card_identity::id) the last return_it instruction returned to the
    // battlefield ("If it entered under your control"); 0: none.
    int returned_card = 0;
    // Lane P: exchange_control's first permanent (0: its target was illegal), until the second row.
    std::optional<int> exchange_first;
    // Lane S: become_copy's first permanent (0: its target was illegal), until the second row.
    std::optional<int> copy_first;
    // Lane P: the one creature this ability's last sacrifice instruction sacrificed, for the
    // reflexive ability it then sets up ("When you do").
    std::optional<sacrificed_snapshot> sacrificed;
    // Lane Q, endure: the controller's answer to "put the counters on it" (no: create the Spirit token).
    std::optional<bool> endure_counters;
    // Lane Q: how many cards the last library look was for (its X; condition looked_at_library).
    int looked_amount = -1;
    // Lane Q, spell_to_library: the spell's owner's answer (true: the top of their library).
    std::optional<bool> spell_to_top;
    // Lane Q (Flash): the card the last put_from_hand of one card put onto the battlefield (its
    // physical card), and whether its controller paid for sacrifice_put_unless_pays.
    int put_card = 0;
    std::optional<bool> put_paid;
    // Lane T: the energy this ability's last pay_energy paid.
    int energy_paid = 0;
};

struct priority_state {
    int holder = -1;
    bool one_pass = false;
    int recipient = -1;       // receives priority once triggered abilities are placed
    std::vector<stack_entry> stack;
    std::vector<stack_entry> pending;
    std::optional<resolution_progress> resolving;
    int next_search_id = 1;
};

// Whether the waiting trigger at this position of priority.pending may be put on the stack next: its controller's
// turn to choose, and none that triggered before the placing began still waits (rule 603.3b).
bool can_be_placed_now(const Battle& b, std::size_t index);
int priority_player(const Battle& b);
bool pass_priority(Battle& b, int player);

int trigger_choice_player(const Battle& b);
// A waiting miracle trigger: the player who drew the card may reveal it (choose_trigger) or not (choose_trigger with
// modes {0}). The opponent isn't shown it (player_view).
bool unrevealed_miracle(const stack_entry& entry);
// `division`: a divided instruction's amount for each of its targets (cost_choice::division).
// `modes`: a modal ability's chosen modes (rule 603.3c), in any order; targets follow them in
// printed order.
bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets = {}, const std::vector<int>& division = {},
                    const std::vector<int>& modes = {});

namespace engine_detail {
// Puts an ability on the stack; each permanent it targets becomes a target (ward).
void push_stack(Battle& b, stack_entry entry);
// Each permanent a spell or ability on the stack targets becomes the target of it, once each
// (becomes_target). Raised as it is put on the stack, or as a spell becomes cast.
// The spell becomes cast, its costs paid (rule 601.2i): counts it and raises the event.
void raise_spell_cast(Battle& b, int spell_id);
void raise_targeting_events(Battle& b, const stack_entry& entry);
const stack_entry* find_spell(const Battle& b, int id);
// A spell or ability on the stack.
const stack_entry* find_stack_entry(const Battle& b, int id);
// Does nothing to an uncounterable spell. The spell goes to its owner's graveyard unless told otherwise.
void counter_spell(Battle& b, int id, spell_destination destination = spell_destination::graveyard);
void grant_priority(Battle& b, int player);
void next_step(Battle& b);
void resolve_top(Battle& b);
void resume_resolution(Battle& b);
}
