#pragma once

#include "card_instance.h"
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "mana.h"
#include "stats.h"


struct permanent : card_instance {
    int controller = -1;
    int damage_marked = 0;
    bool hit_by_deathtouch = false;   // dealt deathtouch damage since state-based actions were last checked
    bool tapped = false;
    bool escaped = false;   // its spell was cast with escape (rule 702.138c)
    bool summoning_sick = true;
    int entered_turn = 0;   // Battle::turn_number when it entered the battlefield
    // Rule 613.7: taken as it enters, becomes attached or changes its face; its static abilities have it.
    int timestamp = 0;
    std::map<std::string, int> counter_timestamps{};   // keyword counters: when the last of that kind was put on it
    bool attacking = false;
    int blocking_id = -1;   
    bool blocked = false;   
    std::vector<stat_modifier> stat_modifiers{};
    int x = 0;   // the value of X its spell was cast with (rule 107.3m); 0 otherwise
    bool evoked = false;   // its spell was cast for its evoke cost (rule 702.74)
    bool dashed = false;   // its spell was cast for its dash cost: it has haste (rule 702.109a)
    bool warped = false;   // lane U: its spell was cast for its warp cost (rule 702.185)
    bool impending = false;   // MTGO cube: its spell was cast for its impending cost: no creature while it has a time counter
    bool unearthed = false;   // MTGO cube: unearth returned it: it is exiled if it would leave the battlefield (702.84a)
    bool kicked = false;   // lane T: its spell was cast with its kicker paid (offspring)
    int mana_spent = 0;    // MTGO cube: how much mana was spent to cast its spell
    int noted_mana = 0;    // MTGO cube: the last mana type it noted (1-6: W U B R G C; 0: none)
    bool was_cast = false; // lane U: it entered as its own resolving spell, which was cast ("if you cast it")
    bool monstrous = false;   // lane T: monstrosity made it monstrous (rule 701.37b)
    int attacked_turn = 0;    // lane T: Battle::turn_number when it was last declared as an attacker (boast)
    int attack_count = 0;     // lane Y: how many times it was declared as an attacker in that turn
    int saddled_turn = 0;     // lane T: Battle::turn_number when it became saddled (until end of turn)
    int graveyard_cast_turn = 0;   // lane U: the turn its grant_graveyard_cast was used (Lurrus)
    // Lane T: "Activate only once each turn" for an activated ability: its index and the turn it was
    // last activated in.
    std::map<int, int> ability_turns{};
    // Lane Y ("Creatures you control have '... This ability triggers only twice each turn'"): by the granting
    // permanent's ID and ability index, the last turn the ability triggered for this one and how many times.
    std::map<std::pair<int, int>, std::pair<int, int>> limited_triggers{};
    int plus_counters_seen = 0;   // lane Y: its +1/+1 counters when state-based actions were last checked
    // Lane Y (rule 708): face down: `source` is a 2/2 creature with nothing else and `whole_card` the card, which is
    // what leaves the battlefield. Only its controller may look at it.
    bool manifested = false;
    bool bestowed = false;   // lane Y: `source` is the bestowed_definition of `whole_card`, until it is unattached
    int exerted_by = -1;   // lane Y: it won't untap during this player's next untap step (exert)
    int loyalty_turn = 0;  // Battle::turn_number when one of its loyalty abilities was last activated
    int attacking_planeswalker = 0;   // while attacking: the planeswalker it attacks (0: the player)
    bool prepared = false;
    // The prepare spell it became prepared with: still castable if it becomes a copy of something else (rule 723.3c).
    std::shared_ptr<const card> prepare_spell{};
    // Transformed: its back face is up (`source` is that face) and `whole_card` is the card, which
    // is what leaves the battlefield (rule 712.8).
    bool transformed = false;
    bool creature_elsewhere = false;   // MTGO cube (Grist): `source` is the battlefield_form of `whole_card`
    card_ref whole_card{};  // its controller may cast a copy of its prepare spell (card::face_card)
    int class_level = 1;   // a Class: its level (rule 716); a permanent that changes zones starts at 1 again
    std::vector<int> exhausted_abilities{};        // exhaust: activated abilities (by index) already used
    std::vector<int> exhausted_mana_abilities{};   // ... and mana abilities
    // "Activate only once each turn": a mana ability's index and the turn it was last activated in.
    std::map<int, int> mana_ability_turns{};
    int attached_to = 0;   // an Equipment or Aura: the object ID of the permanent it is attached to (0: none)
    // An Aura enchanting a card in a graveyard ("enchant creature card in a graveyard"): that card's
    // object ID (0: none). Rule 303.4.
    int enchanted_card = 0;
    bool became_aura = false;   // it became an Aura on the battlefield (Necromancy)
    // The creature its return_and_attach put onto the battlefield ("that creature"), for
    // sacrifice_returned when it leaves (0: none).
    int returned_creature = 0;
    // Counters by kind: "+1/+1", "-1/-1" or a name such as "wish" (rule 122). A permanent that
    // changes zones is a new object without them.
    std::map<std::string, int> counters{};
    // Lane R: the keys of the gain_ability instructions of its own that have resolved ("This Saga
    // gains ..."); its abilities with that `gained` key work from then on.
    std::vector<int> gained_abilities{};
    std::map<int, int> gained_at{};   // by key: when (a timestamp), for effects that remove abilities (rule 613.7)
    // Lane S, copy effects (rule 707.2, layer 1): while `copied`, `source` holds a copy effect's
    // copiable values and `uncopied` what it would be without them (its card, or the face up). It
    // leaves the battlefield as that. "Until end of turn" copies keep what `source` and `copied`
    // were before the first of them this turn, restored at cleanup.
    bool copied = false;
    card_ref uncopied{};
    bool copy_until_end_of_turn = false;
    card_ref copy_turn_base{};
    bool copy_turn_base_copied = false;
    // What belongs to its own abilities, set aside while it is a copy until end of turn (rule 607.5): gained keys,
    // and the choices made as it entered. (Its links in Battle::linked_exiles carry its ID negated meanwhile.)
    struct own_choices {
        std::vector<int> gained_abilities{};
        std::map<int, int> gained_at{};
        int chosen_player = -1;
        std::string chosen_name{};
    } set_aside{};
    // Lane V: what "as this enters, choose ..." chose (rule 614.12): a player (-1: none), or a card
    // name or basic land type ("": none). A new object starts without a choice.
    // Lane V, hideaway: card_identity::id of the cards this permanent's hideaway exiled.
    std::vector<int> hidden_cards{};
    int chosen_player = -1;
    std::string chosen_name{};
    int counter_count(const std::string& kind) const {
        const auto found = counters.find(kind);
        return found == counters.end() ? 0 : found->second;
    }
};

struct Player {
    std::string name;

    int life = 20;
    int poison = 0;   // poison counters (rule 122.1f): ten or more lose the game (704.5c)
    // Lane Y: whether the player lost or gained life this turn (reset as a turn begins).
    bool lost_life_this_turn = false;
    bool gained_life_this_turn = false;
    bool city_blessing = false;   // lane Y, ascend: for the rest of the game
    int experience = 0;   // lane Y: experience counters (rule 122.1); they only grow
    int energy = 0;   // lane T: energy counters, {E} (rule 122.1g); paid as a cost, they never run out otherwise
    bool cant_gain_life = false;   // lane T: "they can't gain life for the rest of the game"
    // Battle::turn_number of the turn in which this player may play lands and cast spells from their
    // graveyard (Yawgmoth's Will), and of the turn in which a card that would be put into their
    // graveyard is exiled instead; -1: neither.
    int graveyard_play_turn = -1;
    int graveyard_exile_turn = -1;
    bool drew_from_empty = false;

    mana_pool mana;
    std::vector<::restricted_mana> restricted_mana{};   // empties with the main pool
    // Mana in the main pool that lasts until end of combat (firebending): as a combat step ends,
    // up to this much of each type stays in the pool.
    mana_pool combat_mana{};   // never more than `mana` has: see spend_combat_mana
    int lands_played_this_turn = 0;
    int spells_cast_this_turn = 0;    // for "your second spell each turn"
    int noncreature_spells_cast_this_turn = 0;   // lane R: "your fourth noncreature spell each turn"
    int spells_cast_this_game = 0;    // lane W: "if this spell is the first spell you've cast this game"
    int cards_drawn_this_turn = 0;    // for "their second card each turn"
    // Lane Q: Battle::turn_number of the turn in whose draw step this player last drew a card (-1: never).
    int draw_step_draw_turn = -1;
    int turns_started = 0;   // turns this player has begun, counting the current one
    bool no_max_hand_size = false;    // an emblem's "You have no maximum hand size"
    // An emblem's "Instant and sorcery cards in your graveyard have retrace" (rule 702.81).
    bool graveyard_retrace = false;
    // Battle::turn_number when a permanent last left the battlefield under this player's control
    // (revolt); -1 if none has.
    int permanent_left_turn = -1;
    int card_left_graveyard_turn = -1;   // MTGO cube: the last turn a card left this player's graveyard
    int extra_lands_this_turn = 0;       // MTGO cube: "you may play an additional land this turn"
    int mulligans = 0;
    bool mulligan_bottomed = false;
    bool kept_hand = false;     // true once this player keeps their opening hand

    std::vector<card_instance> library;
    std::vector<card_instance> hand;
    std::vector<permanent> battlefield;
    // MTGO cube: permanents that phased out under this player's control (rule 702.26). They are treated as though
    // they don't exist, so nothing else looks here; they phase in as this player's next untap step begins.
    std::vector<permanent> phased_out;
    std::vector<card_instance> graveyard;
    // The chosen companion (rule 702.139), revealed as the game began: outside the game until it is put into the hand.
    std::optional<card_instance> companion{};
    std::vector<int> hand_seen_by_opponent{};   // object IDs of hand cards the opponent has seen
    // Object IDs of library cards each player has looked at (indexed by viewer); a shuffle forgets them.
    std::vector<int> library_seen_by[2]{};
    int times_shuffled = 0;   // how many times this player's library has been shuffled
    // "Until your next turn, you may cast sorcery spells as though they had flash": ends as this
    // player's next turn begins (expire_until_turn_of).
    bool sorceries_as_flash = false;
    // "You gain protection from everything until your next turn" (rule 702.16): no spell or ability
    // can target this player and all damage to them is prevented. Ends with expire_until_turn_of.
    bool protection_from_everything = false;
};

void lose_life (Player& player, int amount);
void gain_life(Player& player, int amount);
// After a payment: mana that lasts until end of combat was spent last, so no more of it is left than the pool has.
void spend_combat_mana(Player& player);
struct Battle;
bool can_tap_as_cost(const Battle& b, const permanent& object);
