#pragma once

#include "card_instance.h"

#include <cstddef>
#include <string>
#include <vector>

struct Battle;
struct stack_target;

// nowhere: a token that is about to enter (Battle::incoming_tokens): tokens enter from no zone.
enum class zone { library, hand, stack, battlefield, graveyard, exile, nowhere };

namespace engine_detail {
struct permanent_spell;
}

struct zone_location {
    zone area;
    int player;  // -1 for shared zones
    std::size_t index;
};

struct zone_destination {
    zone area;
    int controller = -1;   // battlefield only, defaults to the owner
    bool library_bottom = false;
    bool enters_tapped = false;
    int library_depth = 0;   // library: how many cards stay above it (0: on top)
    int x = 0;               // battlefield: the value of X its spell was cast with
    bool face_down = false;  // exile: face down; battlefield (lane Y): as a face-down 2/2 creature
    bool bestowed = false;   // battlefield (lane Y): its spell was cast for its bestow cost
    bool evoked = false;     // battlefield: its spell was cast for its evoke cost
    bool sacrificed = false; // from the battlefield: it is being sacrificed (raises a sacrificed event)
    bool transformed = false; // battlefield: a double-faced card enters with its back face up
    int colors_spent = 0;     // battlefield: how many colors of mana its spell was cast with (sunburst)
    bool dashed = false;     // battlefield: its spell was cast for its dash cost
    bool warped = false;     // battlefield (lane U): its spell was cast for its warp cost
    int time_counters = 0;   // battlefield (MTGO cube): its spell was cast for its impending cost: its time counters
    bool unearthed = false;  // battlefield (MTGO cube): returned by its unearth ability
    bool kicked = false;     // battlefield (lane T): its spell was cast with its kicker paid
    int mana_spent = 0;      // battlefield (MTGO cube): how much mana was spent to cast its spell
    int delved_spells = 0;   // battlefield (MTGO cube): the instant and sorcery cards its spell's delve exiled
    bool was_cast = false;   // battlefield (lane U): it is a spell that was cast, resolving (not a copy)
    bool escaped = false;    // battlefield: its spell was cast with escape
    // battlefield: it enters with this many more counters of this kind (persist's -1/-1 counter).
    std::string counter_kind{};
    int counters = 0;
    bool revealed = false;   // hand: the opponent saw which card it is
    bool library_random = false;   // library: one of several put there in a random order, so nobody knows its place
    bool shuffle = false;    // library: its owner's library is shuffled once it is there
    // Lane S, battlefield: it enters as a copy with these copiable values (rule 707.2; "enter as a
    // copy of"), and then "when you do, exile that card": this graveyard card (object ID, 0: none).
    std::shared_ptr<const card> copy_of{};
    int exile_copied_card = 0;
    // Lane V, battlefield: "as this enters, choose ..." has been answered (rule 614.12), with this
    // player (-1: none) or card name / basic land type.
    bool entry_chosen = false;
    int chosen_player = -1;
    std::string chosen_name{};
    int copy_depth = 0;      // how many "enter as a copy" choices have been answered with a copy
    // Battlefield: a token that enters attacking (rule 508.4), and what its controller chose for it
    // to attack (0: the player, otherwise a planeswalker's object ID).
    bool attacking = false;
    bool attack_chosen = false;
    int attack_target = 0;
    // Battlefield: an Aura that wasn't cast enters attached to what its controller chose (303.4f):
    // the creature card in a graveyard an Animate Dead enchants (object ID).
    bool aura_chosen = false;
    int enchants_card = 0;
    // Battlefield: "it's a 1/1", "it isn't a creature": it enters that way (rule 611.2e), for as long
    // as it stays there.
    std::vector<continuous_change> as_enters{};
    std::shared_ptr<const engine_detail::permanent_spell> spell{};   // battlefield: it resolves as this spell
};

struct zone_move {
    int object_id;
    zone_destination destination;
    bool discard = false;   // a hand card discarded: raises a discards event once it moves
};

namespace engine_detail {
void finish_permanent_spell(Battle& b, int object_id, const permanent_spell& spell);
}

namespace engine_detail {
// Lane Y (rule 708.2a): what a face-down permanent is: a 2/2 creature with no name, cost, types or abilities.
const card_ref& face_down_creature();
card_instance make_card_instance(Battle& b, int owner, card source);
std::optional<zone_location> locate_card(const Battle& b, int object_id);
// Returns the cards exiled with this permanent (by its battlefield ID). `leaving`: only those
// exiled "until it leaves the battlefield".
void return_linked_exiles(Battle& b, const std::vector<int>& source_object_ids, bool leaving);
// Where a sacrificed permanent goes (rule 701.21a): its owner's graveyard, marked as sacrificed.
inline zone_destination sacrifice_destination() {
    zone_destination to{zone::graveyard};
    to.sacrificed = true;
    return to;
}
// Movement returns the new object ID. Hand, graveyard and library destinations
// always use the card's owner. The input handle expires on a successful move.
std::optional<int> move_card(Battle& b, int object_id, zone_destination destination);
// An accepted request may pause for a replacement choice before moving.
bool request_card_move(Battle& b, int object_id, zone_destination destination);
// Turns a double-faced permanent to its other face (rule 701.28) and raises its transforms event.
// False (and nothing happens) if it can't transform.
bool transform_permanent(Battle& b, int object_id);
void move_cards_simultaneously(Battle& b, const std::vector<zone_move>& moves);
// MTGO cube, phasing (rule 702.26): the permanent and all that is attached to it phase out; everything that phased
// out under `player`'s control phases in. Neither is a zone change, and nothing triggers.
void phase_out(Battle& b, int object_id);
void phase_in(Battle& b, int player);
// On the battlefield, or phased out.
bool still_exists(const Battle& b, int object_id);
// It becomes prepared if it has a prepare spell and isn't prepared yet.
void become_prepared(permanent& object);
void run_waiting_moves(Battle& b);   // after a paused move was made
void move_battlefield_to_graveyard(Battle& b, const std::vector<int>& object_ids);
const card& definition_at(const Battle& b, zone_location location);
const card_ref& source_at(const Battle& b, zone_location location);   // the same, shared
card_identity identity_at(const Battle& b, zone_location location);
const card_instance* spell_cast_card_at(const Battle& b, zone_location from);
bool move_spell_to_stack(Battle& b, zone_location from, int caster, std::vector<stack_target> targets,
                         bool exile_on_leave_stack = false);
bool draw_card(Battle& b, int player);
void shuffle_library(Battle& b, int player);
// `lasting`: the effect has no end, so earlier effects that end later no longer matter.
bool change_control(Battle& b, int permanent_id, int controller, bool lasting = true);
// `controller` creates `count` tokens of `definition` (rule 111.2): they enter from no zone, at
// once, and each raises an enters event. Returns their object IDs.
// `created` false: a copy of a permanent spell becoming a token as it resolves (rule 608.3f). It
// isn't "created": nothing doubles it and no creates_tokens event is raised.
// `transformed`: a double-faced token enters with its back face up (rule 707.8a).
// A token whose entry needs a choice ("as this enters, choose ...", which planeswalker it attacks)
// waits for it: the IDs are returned, but the tokens are on the battlefield only once it is made.
// Copies made at the same time ("for each token ..., create a token that's a copy of it").
struct token_copy;
void create_tokens_together(Battle& b, int controller, std::vector<token_copy> copies);
std::vector<int> create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                               bool tapped = false, bool attacking = false, bool created = true,
                               bool transformed = false);
// What a token that is a copy of this permanent or card is (rule 707.8a): both faces of a
// double-faced one, with the same face up.
struct token_copy {
    card definition;
    bool transformed = false;
    // An exception ("except it has haste") is part of the values of both faces.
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
// "Except it's N/N": an ability that would define its power or toughness isn't copied (707.9d).
void set_copied_stats(card& copy, int power, int toughness);
// Lane S, copies (rule 707): the copiable values of `values` (a permanent's source or a card) as a
// copy gets them: its face up only (707.8), with its prepare spell (723.2b), mana value from its own
// cost; `token` is the copy's own (707.2: being a token isn't copied).
card copiable_values(const card& values, bool token);
// `object_id` becomes a copy with `values` (rule 707.2); until end of turn, or for as long as it
// stays on the battlefield. Returns false if it isn't on the battlefield.
bool become_copy(Battle& b, int object_id, const card_ref& values, bool until_end_of_turn);
// At cleanup: "until end of turn" copy effects end (rule 514.2).
void end_turn_copies(Battle& b);
}
