#pragma once

#include "continuous_effect_types.h"
#include "zone_replacement_rule.h"
#include "draw_rule.h"
#include "trigger_condition.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

enum class mana_color { white, blue, black, red, green };

// A two-color hybrid symbol such as {R/W}: paid with either color.
struct hybrid_symbol {
    mana_color first;
    mana_color second;
    bool operator==(const hybrid_symbol& other) const { return first == other.first && second == other.second; }
};

struct mana_cost {
    
    int generic_cost = 0; // anytype 

    int w_cost = 0;
    int u_cost = 0;
    int b_cost = 0;
    int r_cost = 0;
    int g_cost = 0;

    int colorless_cost = 0; //colorless mana only

    std::vector<hybrid_symbol> hybrid{};   // {R/W}: one mana of either color
    std::array<int, 5> phyrexian{};        // {B/P} by color (WUBRG): one mana of that color or 2 life
    int x_count = 0;                       // number of {X} symbols; X is 0 except on the stack
    
    int mana_value () const {
        int value = generic_cost + w_cost + u_cost + b_cost + r_cost + g_cost + colorless_cost +
                    static_cast<int>(hybrid.size());
        for (int count : phyrexian) value += count;
        return value;
    };

    int phyrexian_count() const {
        int count = 0;
        for (int each : phyrexian) count += each;
        return count;
    }

    // Only fixed symbols: payable from a pool with no choices.
    bool is_plain() const { return hybrid.empty() && phyrexian_count() == 0 && x_count == 0; }
    bool is_free() const { return mana_value() == 0 && x_count == 0; }   // "{0}" or no cost

    // This cost with X chosen: X is generic mana like any other, so what makes a spell cheaper covers it too.
    mana_cost with_x(int x) const {
        mana_cost result = *this;
        result.generic_cost += x * x_count;
        result.x_count = 0;
        return result;
    }

    // Another cost added to this one ("{2}{U} plus kicker {1}{U}").
    mana_cost& operator+=(const mana_cost& other) {
        generic_cost += other.generic_cost;
        w_cost += other.w_cost;
        u_cost += other.u_cost;
        b_cost += other.b_cost;
        r_cost += other.r_cost;
        g_cost += other.g_cost;
        colorless_cost += other.colorless_cost;
        hybrid.insert(hybrid.end(), other.hybrid.begin(), other.hybrid.end());
        for (std::size_t i = 0; i < phyrexian.size(); ++i) phyrexian[i] += other.phyrexian[i];
        x_count += other.x_count;
        return *this;
    }

    bool operator==(const mana_cost& other) const {
        return generic_cost == other.generic_cost && w_cost == other.w_cost && u_cost == other.u_cost &&
               b_cost == other.b_cost && r_cost == other.r_cost && g_cost == other.g_cost &&
               colorless_cost == other.colorless_cost && hybrid == other.hybrid &&
               phyrexian == other.phyrexian && x_count == other.x_count;
    }

};

enum class effect_event {
    cast, enters, enters_tapped, dies, upkeep, attacks, activated,
    put_into_graveyard_from_battlefield,   // this permanent, of any type (dies covers creatures)
    other_creature_dies, other_creature_you_control_enters, land_you_control_enters,
    triggered,  // a triggered ability defined in card_triggers (matched by ability_index)
    reflexive,  // "When you do, ...": triggered by a reflexive_trigger instruction (rule 603.12)
    delayed     // "at the beginning of the next end step": set up by a then_delayed instruction
};
// How many effect events there are. `delayed` must stay the last one.
constexpr std::size_t effect_event_count = static_cast<std::size_t>(effect_event::delayed) + 1;
enum class effect_action {
    damage, draw, gain_life, destroy, adjust_stats, counter, exile, exile_return, exile_return_transformed, create_emblem, no_maximum_hand_size, reflexive_trigger, sacrifice_unchosen, change_control, search_library,
    return_graveyard_to_battlefield, return_graveyard_to_owner_battlefield, return_graveyard_to_hand,
    exile_graveyard_card, graveyard_to_library_top, graveyard_to_library_bottom, exile_graveyard, mill,
    graveyard_to_bottom,     // each recipient puts their whole graveyard on the bottom of their library, in a random order
    grant_temporary_cast, apply_continuous, prevent_damage, prevent_combat_damage,
    damage_unpreventable, skip_next_draw, replace_next_draw_with_life, lose_life, add_mana,
    discard_random, untap_source,
    sacrifice_source,        // its controller sacrifices the ability's source permanent, if they still control it
    library_look,            // look at the top cards of your library (scry, surveil and so on)
    source_to_library_top,   // put the activated ability's source on top of its owner's library
    discard,                 // the player discards `amount` cards of their choice
    discard_chosen,          // the player reveals their hand; the controller picks cards to discard
    look_hand,               // the controller looks at the player's hand
    discard_hand,            // the player discards their hand
    return_to_hand,          // a spell or permanent goes to its owner's hand
    put_from_hand,           // the player may put up to `amount` matching cards from hand onto the battlefield
    sacrifice,               // the player sacrifices `amount` matching permanents of their choice
    // MTGO cube (Myr Battlesphere): "you may tap X untapped <choice_filter> you control. If you do, this creature gets
    // +X/+0 until end of turn and deals X damage to the player or planeswalker it's attacking."
    tap_chosen_for_damage,
    untap_chosen,            // the player untaps up to `amount` matching permanents they control
    return_top_graveyard_creature,   // the top creature card of your graveyard onto the battlefield
    attach,                  // attach the source Equipment to the target creature (rule 701.3)
    prepare,                 // the source permanent becomes prepared (if it has a prepare spell and isn't)
    transform,               // the source double-faced permanent turns to its other face (rule 701.28)
    // Delayed instructions, about the object the delayed trigger was set up for ("it"):
    sacrifice_it,            // its controller sacrifices it, if the trigger's controller still controls it
    exile_it,                // exile it, if it's still on the battlefield
    return_it,               // return it from exile to the battlefield under its owner's control
    put_counters,            // put `amount` counters of `counter_kind` on each recipient
    double_counters,         // each recipient gets as many more counters of `counter_kind` as it has
    create_token,            // each recipient player creates `amount` tokens of `token`
    remove_counters,         // remove up to `amount` counters of `counter_kind` from each recipient
    source_to_opponent,      // an opponent gains control of the ability's source
    top_to_hand,             // put the top `amount` cards of your library into your hand (revealed)
    into_library,            // put the target into its owner's library `amount`th from the top
    exile_chosen,            // the player reveals their hand; the controller picks cards to exile
    return_linked,           // return the cards exiled with this permanent to where they came from
    schedule,                // set up this ability's 'delayed' rows for the next `delay_step`
    look_library_top,        // the controller looks at the top card of each recipient's library
    look_random_hand,        // the controller looks at a card at random from each recipient's hand
    shuffle_self_into_library,  // the spell goes into its owner's library as it finishes, which is shuffled
    exile_self,              // the spell is exiled as it finishes ("Exile Time Spiral")
    shuffle_hand_graveyard,  // each recipient shuffles their hand and graveyard into their library
    exile_hand,              // each recipient exiles their hand face down
    extra_turn,              // the recipient takes an extra turn after this one
    grant_trigger,           // the controller gets the source's granted trigger `amount` until end of turn
    remove_counter_or_sacrifice,  // fading: remove a `counter_kind` counter from the source; if you can't, sacrifice it
    win_game,                // its controller wins the game (rule 104.2a)
    tap,                     // tap the target permanent
    untap,                   // untap the target permanent (a stun counter is removed instead, rule 122.1d)
    tap_or_untap,            // "you may tap or untap": the target's tapped state is switched (always 'optional')
    hand_to_library_top,     // the player puts `amount` cards from their hand on top of their library in any order
    explore,                 // the target creature explores (rule 701.44)
    fight,                   // the source creature and the target creature fight (rule 701.14)
    sorceries_as_flash,      // until your next turn, the controller may cast sorceries as though they had flash
    cant_block,              // the recipient creature, or creatures the recipient player controls, can't block this turn
    cant_be_blocked,         // ... can't be blocked this turn
    exile_library_top,       // each recipient exiles the top `amount` cards of their library (face up, together)
    exile_graveyard_random,  // the recipient exiles `amount` cards at random from their graveyard (together)
    return_it_to_hand,       // dash's delayed instruction: return it to its owner's hand (only the loader writes it)
    copy_spell,              // copy a spell (this spell, or the spell whose casting triggered this) `amount` times
    cast_exiled,             // "You may cast that card": the card this ability's earlier instruction exiled, now
    graveyard_retrace,       // an emblem: instant and sorcery cards in the controller's graveyard have retrace
    top_to_bottom,           // put the top card of the player's library on the bottom of it
    exile_library,           // exile all cards from the player's library
    shuffle_hand_into_library,   // the player shuffles their hand into their library
    separate_piles,          // the controller separates the player's permanents into two piles; the player
                             // sacrifices the pile of their choice
    gain_level,              // a Class becomes level `amount` (rule 716)
    flip_coin,               // the controller flips a coin (the game's seeded rng); 'won_flip' / 'lost_flip' rows read it
    pay_mana,                // "you may pay {N}": the controller pays `mana` or declines; "if you do" follows a payment
    remove_counters_for_mana,   // remove every `counter_kind` counter from the source; add one of `mana` for each
    player_protection,       // the controller gains protection from everything until their next turn
    become_monarch,          // its controller becomes the monarch (rule 724)
    create_linked_token,     // "the exiled card's owner creates an X/X token, where X is the mana value of
                             // the exiled card": for the cards still exiled with the source
    create_token_copy,       // the controller creates a token that's a copy of the target permanent
                             // (rule 707.2), with then_gains as part of the copy ("except it has haste")
    // About the card the trigger's event object became in its owner's graveyard ("it"):
    return_it_from_graveyard,   // return it to the battlefield under its owner's control, with `amount`
                                // counters of `counter_kind` if named (persist)
    shuffle_it_into_library,    // its owner shuffles it into their library (shuffled even if it has left)
    owner_shuffles_graveyard,   // the source card's owner shuffles their graveyard into their library
    play_from_graveyard,        // until end of turn, the controller may play lands and cast spells from their graveyard
    exile_instead_of_graveyard, // this turn, a card that would be put into the controller's graveyard is exiled instead
    // Lane O:
    event_object_damage,     // "that creature deals damage equal to its power to <target>": the trigger's
                             // event object is the source (last known power if it has left)
    vote_exile,              // will of the council: starting with you, each player votes for a permanent
                             // matching the choice filter that you don't control; exile each with the most votes
    // Auras (rule 303.4; docs/aura-design.md):
    enchant,                 // an Aura spell's 'cast' row: what it targets and enchants ("Enchant creature")
    return_and_attach,       // put the creature card (the target, or with no target the card this Aura
                             // enchants) onto the battlefield under your control and attach the source to it;
                             // a source that isn't an Aura becomes one (Animate Dead, Necromancy)
    sacrifice_returned,      // "that creature's controller sacrifices it": the creature the source's
                             // return_and_attach put onto the battlefield (its leaves-the-battlefield trigger)
    create_token_attach,     // create a token and attach the source Equipment to it (living weapon, For Mirrodin!)
    // Lane P (planeswalkers):
    exchange_control,        // two rows of one ability, each with a chosen target: their controllers
                             // exchange control of the two permanents (rule 701.12b)
    emblem_grant_keyword,    // an emblem with "<Type>s you control have <keyword>" (target 'you';
                             // target_filter one card type; grant_keyword): a lasting global effect
    // Lane Q (classic spells and creatures):
    endure,                  // "it endures N": N +1/+1 counters on the source, or an N/N Spirit token
    amass,                   // "amass <type> N": an 0/0 Army token if you have none, then N +1/+1
                             // counters on an Army you control (rule 701.47)
    spell_to_library,        // "Its owner puts it on their choice of the top or bottom of their library"
                             // (target 'spell'): the owner is asked as it resolves
    sacrifice_put_unless_pays,  // Flash: "sacrifice it unless you pay its mana cost reduced by {amount}",
                                // for the card an earlier put_from_hand of the ability put onto the battlefield
    // Lane R (Equipment and attachments):
    attach_to_source,        // "If it's an Equipment, attach it to this creature": the earlier target ('previous_target')
                             // or the card the ability's put_from_hand put onto the battlefield ('none')
    return_self_attach,      // "return this card from your graveyard to the battlefield, then attach it to that
                             // creature" (a graveyard trigger about a creature entering)
    gain_ability,            // "This Saga gains ...": the source has its abilities whose `gained` is `amount`
    unattach,                // reconfigure: the source becomes unattached (rule 702.151a)
    // Lane S (copies):
    become_copy,             // "becomes a copy of <target> until end of turn" (rule 707.2): one row (the
                             // source becomes a copy of the chosen permanent or graveyard card) or two
                             // rows of one ability (the first target becomes a copy of the second)
    // Lane T (energy, rule 122.1g):
    get_energy,              // "you get {E}{E}": the controller gets `amount` energy counters
    pay_energy,              // "you may pay {E}{E}{E}" (amount N), or "you may pay any amount of {E}" (amount 0)
    monstrosity,             // lane T: "Monstrosity N" (rule 701.37): N +1/+1 counters if it isn't monstrous
    no_life_gain,            // lane T: the player can't gain life for the rest of the game
    become_saddled,          // lane T: saddle's "This Mount becomes saddled until end of turn"
    warp_exile,              // lane U: warp's delayed instruction: exile it; its owner may cast it from exile on a later turn
    miracle,                 // lane U: the miracle trigger's instruction (only the loader writes it)
    // Lane U: cascade (rule 702.85a; the loader adds the cast trigger): exile cards from the top of
    // the controller's library until a nonland card with lesser mana value than the source; they
    // may cast it without paying its mana cost; the rest go on the bottom in a random order.
    cascade,
    // Lane V: proliferate (rule 701.34): the controller chooses any number of permanents with
    // counters, and each gets another counter of each kind already there. Of the players, each
    // opponent with poison counters and the controller with energy counters get one more too (the
    // only player counters in the engine; choosing them never hurts the controller).
    proliferate,
    // Lane V, hideaway: "you may play the exiled card without paying its mana cost": the card the
    // source's hideaway exiled, if still in exile, may be played now (cast_during_resolution); a land
    // only on its player's turn with a land play left.
    play_hidden,
    // Lane W: cards exiled with the source (link 'exiled_with_source') and marked exiled cards.
    exile_it_from_graveyard, // "you may exile that card from your graveyard": the card the trigger's event
                             // put into a graveyard (discards, put_into_graveyard), if it is still there
    linked_to_battlefield,   // put each card exiled with the source that matches choice_filter onto the
                             // battlefield under your control (with amount counter_kind counters, then_subtype
                             // and then_power/then_toughness)
    linked_to_graveyard,     // put a card exiled with the source (the controller chooses one) into its owner's
                             // graveyard; target_card_matches rows after it read that card
    play_marked_exiled,      // choose an exiled card an opponent owns with a counter_kind counter on it; you
                             // may play it this turn without paying its mana cost
    shuffle_library,         // the player shuffles their library (Urza: "Shuffle your library, then ...")
    // Lane X (one-off pieces):
    damage_cant_be_prevented, // "Damage can't be prevented this turn" (Battle::damage_unpreventable_turn)
    // "For each opponent, choose a <choice_filter> permanent that player controls. Destroy one of them
    // chosen at random" (Chaos Defiler; target 'each_opponent'): not targeted.
    destroy_chosen_random,
    // "Target creature you control assigns combat damage equal to its toughness rather than its power this
    // turn" (Plagon; Battle::damage_by_toughness).
    assigns_damage_by_toughness,
    // "This creature attacks that player this combat if able" (Ursine Monstrosity; target 'self'; the only
    // opponent; Battle::must_attack_player).
    attacks_player_this_combat,
    // "Until end of turn, lands you control gain 'Sacrifice this land: Add {B}.'" (Rain of Filth; target 'you',
    // choice_filter the permanents, mana what each adds; Battle::granted_mana_abilities).
    grant_sacrifice_mana,
    // Lane Y (rules-heavy cards):
    // Oath of Druids (a trigger with fewer_creatures; optional, target 'none'): the player whose upkeep it is
    // may reveal cards from the top of their library until a creature card, which goes onto the battlefield;
    // the other cards revealed go to their graveyard at the same time.
    oath_reveal,
    // Goblin Welder: two rows of one ability, target 'permanent' and then 'graveyard_card' in the graveyard of
    // that permanent's controller, who sacrifices the one and returns the other at the same time.
    weld,
    // Doomsday (target 'you', amount N): search your library and graveyard for N cards, exile the rest and put
    // the chosen cards on top of the library in the order chosen (the first on top).
    keep_cards_exile_rest,
    // Palantír of Orthanc: "target opponent may have you draw a card": the target is asked (target
    // 'target_opponent', optional, amount N) and on a yes the controller draws N. Then, if_you_didnt:
    // mill as many cards as this permanent's counter_kind counters, and that player (target 'opponent')
    // loses life equal to the milled cards' total mana value.
    let_controller_draw,
    mill_for_life_loss,
    // Ninjutsu's effect (target 'none'): the card from hand onto the battlefield tapped and attacking what the
    // returned creature was attacking.
    enter_attacking,
    // "You may cast the discarded card without paying its mana cost", now, as the ability resolves (optional;
    // after a discard of one card in the same ability).
    cast_discarded,
    // Incubate N (rule 701.53): an Incubator token (token_card_id, a transforming token) with N +1/+1 counters.
    incubate,
    additional_combat,   // "after this phase, there is an additional combat phase" (target 'none')
    get_experience,     // "you get an experience counter": `amount` of them
    // "Return this card from your graveyard to the battlefield tapped" (target 'none'; the effect of a
    // stays_in_graveyard ability).
    return_this_card,
    // Sin (target 'none'): exile a permanent card from your graveyard at random, then create a tapped token that's a
    // copy of it; if the exiled card is a land card, repeat.
    random_permanent_copy,
    // "You may exile eight cards from your graveyard" (target 'you', amount N, optional 1): the player picks them.
    exile_own_graveyard,
    // Ocelot Pride (target 'none'): for each token you control that entered this turn, create a token that's a copy of it.
    copy_new_tokens,
    // Nadu (target 'none'): reveal the top card of your library: a land card goes onto the battlefield, another card
    // into your hand.
    reveal_top_land,
    // Good King Mog (target 'none'): create a token that's a copy of a non-Saga token you control, which you choose.
    copy_chosen_token,
    // Earthbend: "when it dies or is exiled, return it to the battlefield tapped": the event's card, where it went.
    return_it_tapped,
    // Lane Y: as grant_trigger about an earlier target, for as long as that object exists (earthbend).
    grant_lasting_trigger,
    // "Name Sticker" Goblin: roll a 20-sided die: 1-6 adds {R}{R}{R}{R}, 7-14 five and 15-20 six {R}.
    roll_for_red_mana,
    // Etali: each player exiles cards from the top of their library until they exile a nonland card; you may cast any number of those nonland cards without paying their mana costs.
    exile_until_nonland_cast,
    // Etali, Primal Sickness: the opponent gets as many poison counters as the combat damage dealt.
    poison_event_amount,
    // Karn +1: reveal your top two cards; an opponent chooses one for your hand, and the other is exiled with a silver counter on it.
    reveal_two_opponent_chooses,
    // Karn -1: put a card you own with a silver counter on it from exile into your hand (you choose which).
    silver_to_hand,
    // Airbend (a chosen creature or spell): exile it; while it is exiled, its owner may cast it for {2} rather than its mana cost.
    airbend,
    // Life: all lands you control become 1/1 creatures until end of turn; they are still lands.
    animate_lands,
    // The Super Hero Civil War III: the creature that a later fighters_fight row of the ability has fight its target.
    choose_fighter,
    // The choose_fighter creature fights this target.
    fighters_fight,
    // Hawkeye: "you may pay {1} up to three times" (target you, amount: the most times); if_you_did rows follow, and a reflexive ability it sets up has X = the times paid.
    pay_one_repeatedly,
    // Wan Shi Tong: the target permanent's owner puts it into their library second from the top or on the bottom.
    permanent_to_library,
    // Lane Y, adapt N (rule 701.46): if the source creature has no +1/+1 counters on it, put N on it.
    adapt,
    // Cloak and Dagger: the opponent reveals their hand; you may exile a nonland card from it, or the creature a
    // choose_fighter row chose, until the source leaves the battlefield.
    exile_hand_or_chosen,
    // Black Widow: that player exiles from the top of their library until a nonland card; you may put a +1/+1 counter
    // on the source; if you don't, you may cast that card this turn, with mana of any type.
    widow_exile,
    // Tamiyo: choose a nonland card name, then reveal the top `amount` cards of your library: those with that name go
    // to your hand, the rest to your graveyard.
    name_card_reveal,
    // Mister Fantastic: copy target triggered ability you control `amount` times; you may choose new targets.
    copy_trigger,
    // Abhorrent Oculus: look at the top two cards of your library; one goes onto the battlefield face down as a 2/2
    // creature, the other into your graveyard (rule 701.60).
    manifest_dread,
    // Springheart Nantuko: if the source is attached to a creature you control, you may pay {1}{G}: a token copy of
    // that creature; if no token was made, the row's token (a 1/1 Insect).
    nantuko_landfall,
    // MTGO cube. Its controller may play `amount` more lands this turn (Escape to the Wilds).
    extra_land_play,
    // Each player puts a creature card from their graveyard onto the battlefield (Exhume).
    exhume,
    // Look at the top three cards of your library: one into your hand, one on the bottom, one exiled, which you may
    // play this turn (Expressive Iteration).
    split_top_three,
    // You may cast a spell matching count_filter from your graveyard, paying its costs; an instant or sorcery that
    // would go to your graveyard is exiled instead (Bilbo).
    cast_from_own_graveyard,
    // Untap the permanent this ability's search put onto the battlefield (Fabled Passage).
    untap_put,
    // Tap each target and put a stun counter on it (Seasoned Cryomancer).
    tap_stun,
    mill_repeat,    // the target player mills `amount` cards; if two cards that share a color were milled, again (Grindstone)
    unearth,        // return this card from your graveyard to the battlefield; exile it if it would leave (rule 702.84)
    graveyard_choice_to_hand,   // you may return a card matching count_filter from your graveyard to your hand (chosen now)
    // Beseech the Mirror: if the spell was kicked (bargained), you may cast the card the last search found, exiled, without
    // paying its mana cost if the spell's mana value is `amount` or less; if it wasn't cast, it goes to your hand.
    cast_or_take_searched,
    phase_out,      // the target phases out (Talon Gates of Madara)
    grist_mill,     // mill a card; if it's an Insect, a loyalty counter on the source and the process again (Grist)
    exile_three_cast_one,   // the target opponent exiles the top card of their library and a random card of their
                            // graveyard and of their hand; its controller may cast one of them free (Crabomination)
    exile_copyable,         // shuffle, exile from the top until a nonland card, which gains the source's from_exile
                            // ability with this index (Q)
    cast_copy_of_this,      // create a copy of this exiled card; its controller may cast the copy (Q)
    note_mana       // the source notes the type of mana spent on this activation (Jeweled Amulet)
};

// "You may play that card" (an impulse): what each card an exile instruction puts into exile may
// be played as, by whom and for how long.
enum class impulse_play { none, cast, play };   // play: a land may be played too (rule 305.1)
// Lane T: your_next_end_step: "until your next end step" (Inti).
enum class impulse_duration { end_of_turn, end_of_your_next_turn, while_exiled, your_next_end_step };

// How an exile is linked to the permanent whose ability exiled the card (rule 610.3).
enum class exile_link {
    none,
    until_source_leaves,   // "until this leaves the battlefield": it returns when the source leaves
    exiled_with_source,    // "the exiled card": a later return_linked instruction returns it
    until_opponent_monarch // "until an opponent becomes the monarch": it returns when an opponent of
                           // the ability's controller becomes the monarch, whatever happens to the source
};

// Lane S: the ability_index of the 'reflexive' exile_it row the loader adds for "enter as a copy of
// ... card in a graveyard ... When you do, exile that card".
constexpr int copy_exile_ability_index = 900;

struct card;
enum class target_kind {
    none, any, creature, player, you, opponent, each_creature, each_permanent, each_opponent, spell,
    graveyard_card, own_graveyard_card, graveyard_creature, own_graveyard_creature,
    graveyard_permanent, own_graveyard_permanent, exile_card, permanent,
    each_player,   // both players: draws and discards go in APNAP order, the rest at once
    targeting_object,  // the spell or ability whose targeting triggered this (ward: "counter it")
    self,              // the permanent whose ability this is ("this creature gets +1/+1")
    target_controller, // "its controller": who controlled the previous instruction's target
    target_opponent,   // "target opponent": a chosen player who is an opponent
    event_object,      // "that creature": the permanent the trigger's event was about
    previous_target,   // "it": what the previous instruction with a chosen target targeted
    ability,           // "target activated or triggered ability": an ability on the stack
    countered_source,  // "that permanent": the source of the ability an earlier counter instruction
                       // of this ability countered, if it is still on the battlefield
    created_token,     // "it": a token this ability's earlier create_token instruction created
    event_targets,     // "those permanents": the permanents the spell that triggered this targets
    attached,          // "equipped creature": the permanent the source Equipment is attached to as it resolves
    // Lane X: "target spell, activated ability, or triggered ability": anything on the stack (counter).
    spell_or_ability,
    // MTGO cube: the player the trigger's event was about ("that spell's controller": Bonecrusher Giant), and the
    // creatures attacking a player as a player_attacks ability triggered ("those creatures": Garruk).
    event_player,
    event_attackers,
    spell_or_permanent   // MTGO cube: "target spell or nonland permanent an opponent controls"
};

constexpr bool is_graveyard_card_target(target_kind kind) {
    return kind == target_kind::graveyard_card || kind == target_kind::own_graveyard_card ||
           kind == target_kind::graveyard_creature || kind == target_kind::own_graveyard_creature ||
           kind == target_kind::graveyard_permanent || kind == target_kind::own_graveyard_permanent;
}
enum class keyword {
    flying, haste, trample, vigilance, deathtouch,
    reach,           // can block creatures with flying
    defender,        // can't attack
    menace,          // can't be blocked except by two or more creatures
    lifelink,        // damage it deals also makes its controller gain that much life
    indestructible,  // not destroyed by lethal damage, deathtouch or "destroy"
    hexproof,        // can't be the target of spells or abilities opponents control
    shroud,          // can't be the target of spells or abilities
    flash,           // may be cast any time you could cast an instant
    first_strike,    // deals combat damage in the first-strike damage step
    double_strike,   // deals combat damage in both combat damage steps
    battle_cry,      // the loader adds its attack trigger
    prowess,         // whenever you cast a noncreature spell, it gets +1/+1 until end of turn
    exalted,         // whenever a creature you control attacks alone, it gets +1/+1 until end of turn
    ravenous,        // enters with X +1/+1 counters; if X is 5 or more, draw a card when it enters
    unblockable,     // "can't be blocked" (granted by effects, as in "It can't be blocked this turn")
    shadow,          // can block or be blocked by only creatures with shadow (rule 702.28)
    storm,           // the loader adds its cast trigger: copy it for each spell cast before it this turn
    persist,         // the loader adds its trigger: it returns with a -1/-1 counter if it had none (rule 702.79)
    infect,          // deals damage to players as poison counters and to creatures as -1/-1 counters (rule 702.90)
    cant_be_countered,  // "This spell can't be countered."
    // "You may cast this spell as though it had flash. If you cast it any time a sorcery couldn't have
    // been cast, the controller of the permanent it becomes sacrifices it at the beginning of the next
    // cleanup step." The loader adds the delayed sacrifice (Necromancy).
    flash_sacrifice,
    // Reconfigure (rule 702.151): an Equipment creature that may attach to another creature. While
    // attached it isn't a creature and has no creature types (702.151b); its abilities are rows.
    reconfigure,
    devoid,          // lane T: "This card has no color" (rule 702.114): its mana cost gives it no colors
    cascade,         // lane U: the loader adds its cast trigger (rule 702.85)
    // Lane Y, ascend (rule 702.131): its controller gets the city's blessing with ten or more permanents.
    ascend,
    improvise,       // lane U: tap artifacts you control to pay for generic mana (rule 702.126; cost_choice::tap_ids)
    // Lane V: daybound and nightbound (rule 702.145), on a transforming card's front and back face:
    // the permanent transforms as it becomes night (daybound) or day (nightbound), and a daybound
    // permanent enters transformed while it's night. See Battle::time_of_day.
    daybound,
    nightbound
};

enum class card_type {
    creature,
    instant,
    sorcery,
    land,
    artifact,
    enchantment,
    planeswalker,
    kindred      // rule 308: only with another card type; it counts as a card type of its own
};

enum class card_supertype { basic, legendary, snow, world, ongoing };

// Further restrictions on a chosen target, beyond what its target_kind allows ("target nonbasic
// land", "target creature spell with power or toughness 2 or less"). The target qualifies when it
// matches any one alternative, and an alternative matches when every one of its terms holds.
enum class filter_stat { mana_value, power, toughness, power_plus_toughness };
struct stat_bound {
    filter_stat stat = filter_stat::mana_value;
    bool at_most = true;   // value <= limit; false means value >= limit
    int limit = 0;
    bool of_x = false;     // the limit is X ("mv<=x"), filled in as the spell resolves
    bool operator==(const stat_bound& other) const {
        return stat == other.stat && at_most == other.at_most && limit == other.limit && of_x == other.of_x;
    }
};
enum class filter_controller { any, you, opponent };

struct target_alternative {
    std::vector<card_type> types{};              // has every one of these
    std::vector<card_type> excluded_types{};     // has none of these ("noncreature")
    std::vector<card_supertype> supertypes{};
    std::vector<card_supertype> excluded_supertypes{};   // "nonbasic"
    color_mask colors = 0;            // has every one of these colors
    color_mask excluded_colors = 0;   // has none of these ("nonblack")
    std::vector<stat_bound> bounds{}; // power and toughness bounds fail for noncreatures
    filter_controller controller = filter_controller::any;
    std::optional<bool> tapped = std::nullopt;
    std::optional<bool> token = std::nullopt;   // 'token' or 'nontoken'
    std::optional<bool> attacking = std::nullopt;   // 'attacking'
    std::vector<std::string> subtypes{};   // has every one of these printed subtypes ("Forest")
    // Lane P: 'colored' ("one or more colors") or 'colorless'; and keywords it must have, as it is
    // now for a permanent ("target creature with trample or haste": 'creature trample|creature haste').
    std::optional<bool> colored = std::nullopt;
    std::vector<keyword> keywords{};
    // Lane R: the printed mana cost is exactly this ('cost={1}': "with mana cost {0} or {1}" is
    // 'cost={0}|cost={1}'). No mana cost at all counts as {0}.
    std::optional<mana_cost> exact_cost{};
    // Lane X: '+1/+1_counter' ("with a +1/+1 counter on it", a permanent) and 'toughness>power' ("with
    // toughness greater than its power", a creature).
    bool plus_one_counter = false;
    bool toughness_over_power = false;
    std::vector<std::string> excluded_subtypes{};   // MTGO cube: 'non-Human'
    bool another = false;   // 'another' was written in this alternative (target_filter::another: in any of them)
};

struct target_filter {
    std::vector<target_alternative> alternatives{};   // empty: no further restriction
    bool another = false;   // "another target ...": not the ability's own source (term 'another')
    bool empty() const { return alternatives.empty(); }   // 'another' always comes with an alternative
    bool uses_x() const {
        for (const auto& alternative : alternatives)
            for (const auto& bound : alternative.bounds)
                if (bound.of_x) return true;
        return false;
    }
    // This filter with X filled in.
    target_filter with_x(int x) const {
        target_filter result = *this;
        for (auto& alternative : result.alternatives)
            for (auto& bound : alternative.bounds)
                if (bound.of_x) bound.limit = x;
        return result;
    }
};
// library_top: "then shuffle and put that card on top".
enum class search_destination { hand, battlefield, library_top, graveyard, exile };

constexpr bool is_battlefield_type(card_type type) {
    return type == card_type::land || type == card_type::creature || type == card_type::artifact ||
           type == card_type::enchantment || type == card_type::planeswalker;
}

struct library_search_spec {
    std::optional<card_type> type = std::nullopt;   // none: "search your library for a card"
    std::optional<card_supertype> supertype = std::nullopt;
    std::string subtype{};   // one subtype, or alternatives separated by '|' ("Mountain|Plains")
    search_destination destination = search_destination::hand;
    bool enters_tapped = false;
    bool face_down = false;  // MTGO cube: exile, face down
    int count = 1;           // "up to N cards": the searcher picks up to this many, which move together
    target_filter filter{};  // further restrictions, using the target filter terms
    // Lane Y (Doomsday): `count` cards from the library and the graveyard, as many as there are; the rest of
    // both are exiled and the chosen ones become the library, the first on top.
    bool keep_exile_rest = false;
    // Lane Y (Iron Man, Titan of Innovation): only cards with exactly this mana value, if set as it resolves.
    std::optional<int> mana_value{};

    // Only a card that is certainly a permanent can be put onto the battlefield.
    bool finds_only_permanents() const {
        if (type && is_battlefield_type(*type)) return true;
        return !filter.empty() && std::all_of(filter.alternatives.begin(), filter.alternatives.end(),
            [](const target_alternative& alternative) {
                return std::any_of(alternative.types.begin(), alternative.types.end(), is_battlefield_type);
            });
    }

    bool valid_destination() const {
        if (enters_tapped && destination != search_destination::battlefield) return false;
        return destination != search_destination::battlefield || finds_only_permanents();
    }
};

// What happens to the cards a library_look effect looks at. `amount` is how many.
enum class look_mode {
    scry,      // each goes on top or on the bottom, in any order
    surveil,   // each goes on top, in any order, or into the graveyard
    arrange,   // all go back on top in any order
    take,      // `take` of them go to hand; the rest go on the bottom
};

struct library_look_spec {
    look_mode mode = look_mode::scry;
    int take = 0;                 // take: how many go to hand
    target_filter filter{};       // take: which cards may go to hand
    bool take_optional = false;   // take: "you may" / "up to"
    bool bottom_random = false;   // take: the rest go on the bottom in a random order
    bool may_shuffle = false;     // arrange: "You may shuffle" afterwards (Ponder)
    bool rest_to_graveyard = false;   // take: the rest go into the graveyard instead of the bottom
    // take (look_rest 'mill', with rest_to_graveyard): "mill them, then you may put a <filter> card
    // from among them into your hand". Every card is milled first, together; the ones chosen for
    // hand then go there from the graveyard, if they are still there.
    bool mill_first = false;
    // Lane Q (look_rest 'keep_top', Thassa's Oracle): the chosen cards stay on top of the library
    // instead of going to hand, and the rest go on the bottom in a random order.
    bool take_to_top = false;
    // Lane Q (look_one_per_type, Atraxa): "for each card type, you may put a card of that type from
    // among them into your hand": the cards taken can each be matched to a different card type.
    bool one_per_card_type = false;
    // Lane V (look_rest 'mill_battlefield', with mill_first): "mill seven cards, then put a creature
    // card from among them onto the battlefield": the picks go onto the battlefield, not to hand.
    bool take_to_battlefield = false;
    bool take_tapped = false;   // MTGO cube: ... and they enter tapped (Hit It!)
    // Lane V, hideaway (look_rest 'hideaway', rule 702.75a): the card taken is exiled face down,
    // linked to the source permanent (permanent::hidden_cards); the rest go on the bottom in a
    // random order.
    bool hideaway = false;
};

struct temporary_cast_spec {
    std::optional<mana_cost> alternate_cost = std::nullopt;
    bool exile_on_leave_stack = false;
    // "You may cast it this turn. If it would be put into your graveyard, exile it instead": only the
    // graveyard is replaced and an alternative cost may be paid. False: flashback, itself one.
    bool plain_cast = false;
};

// Checked as the instruction resolves; a false condition skips it.
enum class effect_condition {
    none,
    threshold,      // its controller has seven or more cards in their graveyard
    no_threshold,
    if_you_did,     // the previous "you may" instruction of this ability was done ("When you do")
    kicked,         // the spell was cast with its kicker paid (rule 702.33d)
    not_kicked,
    target_matches, // its target still matches condition_filter as it resolves ("if it's blue")
    delirium,       // its controller has delirium as it resolves (four or more card types in their graveyard)
    no_delirium,
    alternative_paid,   // the spell was cast for its alternative cost ("If the {1}{B} cost was paid")
    city_blessing,              // lane Y: its controller has the city's blessing (ascend)
    opponent_lost_life,         // lane Y: an opponent lost life this turn
    source_counters_at_least,   // lane Y: the source has condition_count or more counter_kind counters
    no_source_counters, // the source has no counters of counter_kind ("if there are no charge counters on it")
    controls_at_least,  // its controller controls condition_count or more permanents matching condition_filter
                        // ('another': other than the source)
    graveyard_at_least, // its controller has condition_count or more cards in their graveyard
    target_card_matches,// the ability's targeted card, as resolution began, matches condition_filter
                        // ("Return target ... card to your hand. If it's a green card, ...")
    revolt,             // a permanent left the battlefield under its controller's control this turn
    library_empty,      // its controller's library has no cards in it
    nth_resolution,     // this is the condition_count-th time this ability has resolved this turn
    not_nth_resolution, // ... any other time
    target_mv_at_most_colors_spent, // converge: the target's mana value is at most the number of colors
                                    // of mana spent to cast the spell (Prismatic Ending)
    source_matches,     // the source permanent, as it is now, matches condition_filter ("If this
                        // creature is a Spirit"); nothing happens once it has left the battlefield
    if_you_didnt,       // the previous "you may" instruction of this ability wasn't done ("If you don't")
    lost_flip,          // the controller lost this ability's earlier coin flip ("If you lose the flip")
    won_flip,           // ... or won it
    no_target_chosen,   // every "up to" target of this ability was left unchosen: the other mode of
                        // "choose one - <this>; or <something with a target>"
    monarch,            // its controller is the monarch as it resolves ("If you're the monarch")
    it_returned_to_you, // a 'delayed' row after return_it: the card returned to the battlefield under
                        // the ability's controller's control ("If it entered under your control")
    not_escaped,        // the source permanent didn't escape ("sacrifice it unless it escaped", rule 702.138)
    // Lane P, a 'reflexive' row: the creature sacrificed by the ability that set up this reflexive
    // ability matched condition_filter as it was sacrificed ("If the sacrificed creature was a Hamster").
    sacrificed_matches,
    // Lane Q (Thassa's Oracle): the number of cards the ability's last library look was for (its X,
    // even if the library had fewer) is at least the number of cards in its controller's library.
    looked_at_library,
    // Lane T (backup): the chosen target isn't the ability's source ("If that's another creature").
    another_target,
    // Lane T (saddle, rule 702.171): the source is (or isn't) saddled as the instruction resolves.
    source_saddled,
    source_not_saddled,
    // Lane V (Shelldock Isle): a library has condition_count or fewer cards in it.
    library_at_most,
    // MTGO cube: the ability's controller controlled its last chosen target ("If you controlled that permanent").
    target_was_yours,
    // MTGO cube: its controller has drawn condition_count or more cards this turn.
    cards_drawn_at_least,
    // MTGO cube: its controller's life total is condition_count or less.
    life_at_most,
    // MTGO cube: one or more nonland cards were discarded by this ability's earlier discard.
    exiled_creature,   // MTGO cube: this ability exiled a creature card from a graveyard
    discarded_nonland,
    // MTGO cube: the spell was (or wasn't) cast from exile.
    cast_from_exile,
    not_cast_from_exile,
};

// MTGO cube: amounts found as the instruction is carried out (card_effects.amount_from).
enum class special_amount {
    none,
    graveyard_creatures,   // the creature cards in its controller's graveyard (Grist)
    exiled_creatures,   // the creature cards this ability exiled from graveyards (Graveyard Glutton)
    hand_size,    // the cards in its controller's hand
    half_x,       // half X, rounded down
    mana_spent,   // the mana spent to cast the source permanent's spell
    returned      // the cards this spell's earlier return_to_hand returned to its controller's hand
};

// How long an apply_continuous change lasts (until_your_next_turn aside).
enum class continuous_duration {
    end_of_turn,
    indefinite,     // as long as the object is on the battlefield ("becomes a Kithkin Spirit")
    while_source    // "for as long as <the source> remains on the battlefield"
};

// add_mana: the alternatives the effect can add. With several, the controller chooses one as the
// effect resolves ("two mana in any combination of colors").
struct mana_options { std::vector<mana_cost> options; };
// discard_chosen: which cards in the hand may be picked.
// Which cards or permanents a player may pick for discard_chosen, put_from_hand, sacrifice and
// untap_chosen. Empty: any.
struct card_choice_spec { target_filter filter; };

// Where a countered spell goes ("if that spell is countered this way, put it ... instead").
enum class spell_destination { graveyard, library_top, hand, exile };
// counter: "unless its controller pays {N}", and where the spell goes.
struct counter_spec {
    std::optional<mana_cost> unless_pays{};
    bool unless_discards = false;   // MTGO cube: "unless its controller discards a card" (ward)
    int unless_pays_life = 0;   // "unless that player pays N life" 
    spell_destination destination = spell_destination::graveyard;
};

// The settings that only some actions carry. Which alternative an action needs is fixed by the
// action, and the loader checks it.
using effect_details = std::variant<std::monostate, library_search_spec, temporary_cast_spec, continuous_change,
                                    library_look_spec, mana_options, card_choice_spec, counter_spec>;

struct effect {
    effect_event event = effect_event::cast;
    effect_action action = effect_action::damage;
    int amount = 0;
    target_kind target = target_kind::none;
    int ability_index = 1;
    bool amount_is_x = false;   // the amount is the spell's X
    // The amount is the mana value of the first target, as it last existed ("You lose life
    // equal to that card's mana value").
    bool amount_is_target_mana_value = false;
    // The amount is the number of artifacts the damaged player controls (amount_from
    // 'recipient_artifacts').
    bool amount_is_recipient_artifacts = false;
    // The amount is the first target's power as resolution began ("gains life equal to its power").
    bool amount_is_target_power = false;
    // The amount is the total mana value of the cards an earlier top_to_hand instruction of the
    // same ability moved ("You lose life equal to its mana value").
    bool amount_is_moved_mana_value = false;
    bool amount_is_source_power = false;   // the source's power (last known, if it has left)
    bool amount_is_half_library = false;   // half the cards in its controller's library, rounded up
    bool amount_is_count = false;          // permanents the controller controls matching count_filter
    bool amount_is_discarded = false;      // draw: the cards this ability's earlier instructions discarded
    // create_token: the nonland cards this ability's earlier instructions discarded ("for each
    // nonland card discarded this way").
    bool amount_is_discarded_nonland = false;
    // Lane W (amount_from 'discarded_card_types'; amount_is_discarded_nonland is set too, for the same
    // checks): the number of card types among the cards discarded so far, not the nonland ones.
    bool amount_is_discarded_card_types = false;
    // copy_spell: the number of spells cast before the copied spell this turn (storm), or the
    // number of times its replicate cost was paid.
    bool amount_is_storm = false;
    bool amount_is_replicate = false;
    // damage: the amount (or X) is divided as the controller chooses among any number of targets
    // of this instruction's kind, each getting at least 1 (rule 601.2d). The division is chosen
    // with the targets (cost_choice::division, trigger_action::division).
    bool divided = false;
    target_filter count_filter{};
    int amount_multiplier = 1;             // multiplies amount_x and amount_from amounts ("twice X", "-X")
    int amount_kicked = 0;                 // "if this spell was kicked, ... N instead" (0: no change)
    bool amount_is_event_amount = false;   // the trigger's event amount ("deals that much damage")
    bool amount_is_recipient_hand = false; // damage: the number of cards in the damaged player's hand
    // What happens to each object this instruction puts onto the battlefield or exiles:
    std::string counter_kind{};                 // put_counters, double_counters: "+1/+1", "wish", ...
    int token_card_id = 0;                      // create_token: the token's definition (a token card)
    std::shared_ptr<const card> token{};        // filled in once every card has loaded
    bool token_tapped = false;                  // create_token: the tokens enter tapped
    bool token_attacking = false;               // ... and attacking (rule 508.4), during combat
    // "up to N targets": a target may be left unchosen. Instructions with the same target_group
    // share one word "target", so they can't name the same object twice (rule 115.3).
    bool target_optional = false;
    int target_group = 0;
    std::optional<keyword> then_gains{};        // "That creature gains haste"
    bool then_gains_until_end_of_turn = false;  // ... "until end of turn"
    bool until_your_next_turn = false;  // apply_continuous, adjust_stats, grant_trigger: lasts until its
                                        // controller's next turn instead of until end of turn
    bool then_delayed = false;   // this ability's 'delayed' rows trigger for it at the next end step
    int delayed_index = 0;       // lane Y (a spliced instruction): those rows' ability index (0: this ability's)
    exile_link link = exile_link::none;            // exile, exile_chosen: linked to the source
    trigger_step delay_step = trigger_step::end;   // schedule: when the 'delayed' rows trigger
    bool delay_your_main = false;                  // schedule: at your next main phase instead
    effect_condition condition = effect_condition::none;
    target_filter condition_filter{};      // target_matches: what the target must be; controls_at_least: what to count
    int condition_count = 0;               // controls_at_least, graveyard_at_least: how many
    int mode = 0;                          // a modal spell's mode this instruction belongs to (0: not modal)
    target_filter filter{};   // further restricts a chosen target
    bool optional = false;    // "you may": the controller chooses whether to do it as it resolves
    // Impulse: each card this instruction exiles may then be cast (or played) by the controller, or
    // by the card's owner, until then_play_until; without paying its mana cost, or for N more.
    impulse_play then_play = impulse_play::none;
    impulse_duration then_play_until = impulse_duration::end_of_turn;
    bool then_play_free = false;
    int then_play_cost_increase = 0;
    bool then_play_by_owner = false;
    bool exiled_face_down = false;   // exile_library_top: only the player who may play the card may look at it
    effect_details details{};
    // Converge: the amount is the number of colors of mana spent to cast the spell (amount_from
    // 'colors_spent').
    bool amount_is_colors_spent = false;
    // "If that creature would die this turn, exile it instead": a replacement for the chosen
    // creature, set up as this instruction resolves (damage, fight).
    bool exile_if_dies = false;
    continuous_duration duration = continuous_duration::end_of_turn;   // apply_continuous
    int while_source_id = 0;   // while_source: the source permanent, filled in as it resolves
    // "It's a Phyrexian in addition to its other types": each object this instruction puts onto
    // the battlefield has these subtypes for as long as it stays there.
    std::vector<std::string> then_subtypes{};
    // The amount is the number of `counter_kind` counters on the source (as it last existed, if it
    // has left): "you lose 1 life for each burden counter on this" (amount_from 'source_counters').
    bool amount_is_source_counters = false;
    // Lane Q, Balance (amount_from 'over_fewest'; a sacrifice or a discard for each player, amount 0):
    // each player's amount is how many more matching permanents they control (cards in hand, for a
    // discard) than the player with the fewest.
    bool amount_is_over_fewest = false;
    // Lane Q (amount_from 'devotion', count_filter one color): the controller's devotion to that color,
    // the number of its mana symbols among the mana costs of permanents they control (rule 700.5).
    bool amount_is_devotion = false;
    // "Untap X target lands": this instruction has X targets, all different, X being the {X} paid
    // for the activated ability (cost_choice::x).
    bool targets_x = false;
    // add_mana: "This mana lasts until end of combat" (firebending): it stays in the pool through
    // the combat phase's steps instead of emptying as each one ends.
    bool mana_until_end_of_combat = false;
    // Lane S, copies (create_token_copy, become_copy): "except it's an artifact in addition to its
    // other types", part of the copiable values (rule 707.9b).
    std::optional<card_type> copy_add_type{};
    // MTGO cube (become_copy): for good, "except it has this ability" (Thespian's Stage).
    bool copy_keeps_ability = false;
    // Lane S (create_token_copy): "Each player other than its controller creates a token that's a
    // copy of it" instead of the ability's controller.
    bool copy_for_others = false;
    // Lane T (create_token_copy): "except it's 1/1" (offspring): the copy's printed power and toughness.
    std::optional<int> copy_power{};
    std::optional<int> copy_toughness{};
    // Lane T (eternalize, embalm): "except it's a 4/4 black Zombie ... with no mana cost": the copy
    // has no mana cost, these colors (with copy_no_mana_cost only) and these subtypes as well.
    bool copy_no_mana_cost = false;
    std::optional<color_mask> copy_colors{};
    std::vector<std::string> copy_subtypes{};
    // Lane T: the amount is the energy this ability's earlier pay_energy paid ("deals that much damage").
    bool amount_is_energy_paid = false;
    // Lane T (boast): the amount plus the mana value of what the activation cost sacrificed.
    bool amount_plus_sacrificed = false;
    // Lane W: this draw is a connive's (rule 701.50a); connive_extra_draw statics add to it.
    bool connive = false;
    // Lane W: "Each of them is a 1/1 ...": the objects this instruction puts onto the battlefield have
    // this base power and toughness (layer 7b) for as long as they stay there (then_power, then_toughness).
    std::optional<combat_stats> then_stats{};
    // Lane X (then_not_creature): "It's an enchantment. (It's not a creature.)": the object the instruction
    // returns loses the creature type for as long as it stays (Enduring Innocence).
    bool then_not_creature = false;
    // Lane X (amount_from 'event_counters', with counter_kind): the number of counter_kind counters on the
    // trigger's event object, as it last existed if it has left ("for each +1/+1 counter on it").
    bool amount_is_event_counters = false;
    // Lane X (amount_from 'graveyard_card_types'; apply_continuous adjust_stats): "+1/+1 for each card type among
    // cards in your graveyard", counted as it resolves.
    bool amount_is_graveyard_types = false;
    // Lane Y (amount_from 'half_life'; lose_life for you): half the controller's life, rounded up.
    bool amount_is_half_life = false;
    bool linked_one = false;     // lane Y (Emperor of Bones), linked_to_battlefield: one card, its controller's choice
    int group_mana_value = -1;   // lane Y: "up to two target creatures with total mana value 6 or less"
    // Lane Y (amount_from 'exiled_this_way'): the permanents the ability's earlier exile instruction exiled.
    bool amount_is_exiled = false;
    bool amount_is_experience = false;   // lane Y: "for each experience counter you have"
    // Lane Y (amount_from 'one_plus_sacrificed'; search_library after a sacrifice of the same ability): only
    // cards with mana value 1 plus the sacrificed permanent's.
    bool amount_is_one_plus_sacrificed = false;
    // MTGO cube (amount_from 'draws_minus_one'): the cards its controller has drawn this turn, minus one.
    bool amount_is_draws_minus_one = false;
    special_amount special = special_amount::none;
    // MTGO cube: any number of targets (targets_x, with X the number chosen as the spell is cast).
    bool any_targets = false;
    // MTGO cube: a graveyard card target that was put there this turn (Night Nurse).
    bool graveyard_this_turn = false;

    effect() = default;
    // The core of every instruction. Everything else is set by name, so a new field can go anywhere.
    effect(effect_event event, effect_action action, int amount = 0, target_kind target = target_kind::none,
           int ability_index = 1)
        : event(event), action(action), amount(amount), target(target), ability_index(ability_index) {}

    const library_search_spec* search() const { return std::get_if<library_search_spec>(&details); }
    const temporary_cast_spec* temporary_cast() const { return std::get_if<temporary_cast_spec>(&details); }
    const continuous_change* continuous() const { return std::get_if<continuous_change>(&details); }
    const library_look_spec* look() const { return std::get_if<library_look_spec>(&details); }
    library_search_spec* search() { return std::get_if<library_search_spec>(&details); }
    temporary_cast_spec* temporary_cast() { return std::get_if<temporary_cast_spec>(&details); }
    continuous_change* continuous() { return std::get_if<continuous_change>(&details); }
    library_look_spec* look() { return std::get_if<library_look_spec>(&details); }
    const std::vector<mana_cost>& mana() const {
        static const std::vector<mana_cost> none;
        const auto* found = std::get_if<mana_options>(&details);
        return found ? found->options : none;
    }
    const counter_spec& counter() const {
        static const counter_spec plain;
        const auto* found = std::get_if<counter_spec>(&details);
        return found ? *found : plain;
    }
    const target_filter& card_choice() const {
        static const target_filter any;
        const auto* found = std::get_if<card_choice_spec>(&details);
        return found ? found->filter : any;
    }
};

// "Sacrifice a <filter>" in a cost (rule 701.21). The player picks which permanent as they pay
// (cost_choice::sacrifice_ids, in the order the requirements are listed).
struct sacrifice_requirement {
    target_filter filter{};   // empty: any permanent; the controller is always the payer
    bool another = false;     // not the ability's source ("Sacrifice another creature")
    bool repeated = false;    // lane Y: the same requirement as the one before it ("Sacrifice ten nonland permanents")
};

// "Activate only if ..." restrictions shared by mana and other activated abilities.
enum class activation_condition_kind {
    none,
    control_subtype,                     // you control a permanent with one of `subtypes`
    entered_this_turn_or_control_basic,  // the source entered this turn, or you control a basic land
    exactly_seven_cards_in_hand,
    control_artifacts_at_least,          // you control `count` or more artifacts (metalcraft: 3)
    your_turn,                           // "Activate only during your turn"
    attached,                            // lane R: "Activate only if this permanent is attached to a creature"
    delirium,                            // lane S: four or more card types among cards in your graveyard
    attacked_this_turn,                  // lane T (boast): the source was declared as an attacker this turn
    control_matching,                    // lane T (ferocious): you control a permanent matching `filter`
    no_charge_counters                   // MTGO cube: there are no charge counters on the source
};

struct activation_condition {
    activation_condition_kind kind = activation_condition_kind::none;
    std::vector<std::string> subtypes{};
    int count = 0;
    target_filter filter{};   // lane T: control_matching
};

struct activated_ability {
    int index = 1;
    mana_cost mana;
    bool tap_source = false;
    bool sacrifice_source = false;
    std::vector<sacrifice_requirement> sacrifices{};
    bool return_source_to_hand = false;   // "Return this to its owner's hand" is part of the cost
    bool sorcery_speed = false;           // "Activate only as a sorcery"
    int life = 0;   // life paid as part of the cost
    activation_condition condition{};
    bool from_hand = false;   // activated from hand; discarding the card is part of the cost (cycling)
    // Lane Y (Otharri): tapping one untapped permanent you control that matches is part of the cost
    // (cost_choice::tap_ids); and, with from_graveyard, the card isn't exiled as a cost: its return_this_card
    // effect returns it.
    std::optional<target_filter> tap_filter{};
    // Lane Y, waterbend: untapped artifacts and creatures you control may be tapped (cost_choice::tap_ids), each
    // paying for {1} of the cost's generic mana.
    bool waterbend = false;
    bool stays_in_graveyard = false;
    // Lane Y: ninjutsu (rule 702.49; with from_hand): the cost returns an unblocked attacker you control to
    // its owner's hand (cost_choice::return_ids) and the card stays in hand, revealed.
    bool ninjutsu = false;
    // Activated from its owner's graveyard; exiling the card is part of the cost ("Exile this card
    // from your graveyard").
    bool from_graveyard = false;
    // "Remove N counters of a kind from this permanent" is part of the cost; "any" is any kind.
    std::string remove_counter_kind{};
    int remove_counter_count = 0;
    int discard_cost = 0;           // "Discard N cards" is part of the cost (cost_choice::discard_ids)
    int exile_graveyard_cost = 0;   // "Exile N cards from your graveyard" (cost_choice::exile_ids)
    // A loyalty ability (rule 606): "+N", "0" or "-N" loyalty counters as its only cost; with
    // loyalty_x, "-X" (X from cost_choice::x). Once per turn per permanent, at sorcery speed.
    std::optional<int> loyalty{};
    bool loyalty_x = false;
    // Crew N (rule 702.122): tap untapped creatures you control with total power N or more
    // (cost_choice::tap_ids).
    int crew = 0;
    // "{cost}: Level N" (rule 716.2a): this Class becomes level N. Only while it is level N-1,
    // and only as a sorcery. 0: not a level ability.
    int level_up = 0;
    // Exhaust (rule 702.177): it can be activated only once for as long as the permanent stays the
    // same object (permanent::exhausted_abilities).
    bool exhaust = false;
    // Lane T: "Activate only once each turn" (permanent::ability_turns).
    bool once_each_turn = false;
    // Lane T: Saddle N (rule 702.171): `crew` holds N; the tapped creatures are other than this one,
    // counted by their power, and it is activated only as a sorcery.
    bool saddle = false;
    // "This ability costs {1} less to activate for each <filter> you control" (Channel): generic
    // mana only, never below {0}. Empty: no reduction.
    target_filter cost_reduction_filter{};
    // Lane R: 0, or the key of a gain_ability instruction: the permanent has this ability only once
    // that instruction of its own has resolved ("This Saga gains '{2}, {T}: ...'").
    int gained = 0;
    bool exile_source = false;   // MTGO cube: "Exile this artifact" is part of the cost (The Echoverse Fulcrum)
    // MTGO cube: returning one permanent you control that matches to its owner's hand is part of the cost
    // (cost_choice::return_ids; Quirion Ranger).
    std::optional<target_filter> return_filter{};
    // MTGO cube: X is the number of counters of this kind on the source as the ability is activated, before
    // its costs are paid (Engineered Explosives). Empty: no such X.
    std::string x_from_counters{};
    // MTGO cube (Q): it isn't this permanent's: an exiled card gains it (Battle::exile_abilities).
    bool from_exile = false;
    int exile_hand_cost = 0;   // "Exile N cards from your hand" (cost_choice::pitch_ids)
};

// What a mana ability's output is multiplied by when it resolves.
enum class mana_multiplier { one, creatures_you_control, artifacts_you_control, charge_counters };

// Restrictions on how mana may be spent (rule 106.6).
enum class mana_restriction {
    none,
    artifact_spells,                  // spend only to cast artifact spells
    legendary_spells_uncounterable,   // only legendary spells, which then can't be countered
    not_nonartifact_spells,           // "can't be spent to cast nonartifact spells": artifact spells, and
                                      // anything that isn't casting a spell (ability costs, "unless you pay")
    creature_spells_haste,            // lane Y: spend on anything; a creature spell it's spent on gains haste
};

// A mana ability whose output isn't fixed by its `options` alone.
enum class mana_variable {
    none,
    imprinted_colors,   // "one mana of any of the exiled card's colors": the options that are a color of a
                        // card exiled with the source (link 'exiled_with_source'); no mana if there is none
    noted_mana,         // MTGO cube: the option of the type its source noted (permanent::noted_mana)
    luck_counter,       // lane Y: its first option, or one of the others instead while it has a luck counter
    source_power        // "X mana in any combination of {U} and/or {R}, where X is its power": its two
                        // options, X in all, option k being X-k of the first and k of the second
};

// A mana ability resolves immediately and adds exactly one of `options` to the pool.
// Index 0 is reserved for the engine's built-in ability: the `produces` shorthand and the
// intrinsic "{T}: Add ..." of each basic land type the permanent has.
struct mana_ability {
    int index = 1;
    mana_cost cost{};
    bool tap_source = true;
    int life = 0;
    bool sacrifice_source = false;
    std::vector<sacrifice_requirement> sacrifices{};
    bool exile_from_hand = false;   // activated from hand; exiling the card is the cost
    int self_damage = 0;            // the source deals this much damage to its controller
    bool discard_hand = false;      // discarding your hand is part of the cost
    std::vector<mana_cost> options;
    bool exert = false;   // lane Y (rule 701.39): "Exert this land": it won't untap during your next untap step
    mana_multiplier multiplier = mana_multiplier::one;
    mana_restriction restriction = mana_restriction::none;
    activation_condition condition{};
    // "Remove N counters of a kind from this permanent" is part of the cost (a named kind).
    std::string remove_counter_kind{};
    int remove_counter_count = 0;
    // "If there are no <kind> counters on this permanent, sacrifice it": after the mana is added.
    bool sacrifice_if_no_counters = false;
    mana_variable variable = mana_variable::none;
    bool exhaust = false;         // activated only once per permanent (permanent::exhausted_mana_abilities)
    bool once_per_turn = false;   // "Activate only once each turn" (permanent::mana_ability_turns)
    int gained = 0;               // lane R: as activated_ability::gained ("This Saga gains '{T}: Add {C}.'")
    // Lane W: "Tap an untapped artifact you control": tapping one untapped permanent its controller
    // controls that matches this is the cost (cost_choice::tap_ids, one ID). Not a {T} cost of that
    // permanent, so summoning sickness doesn't matter (rule 302.6) and it isn't tapped for mana (106.12).
    std::optional<target_filter> tap_cost{};
};

// A triggered ability: when its condition matches a game event, the effect rows with event
// `effects` and this ability_index go on the stack. card_triggers rows use effect_event::triggered;
// the older events (enters, dies, upkeep, ...) are presets, matched from the effect rows.
struct triggered_ability {
    trigger_condition condition;
    target_filter filter{};   // the event's object must match; "you" is this ability's controller
    effect_event effects = effect_event::triggered;
    int ability_index = 1;
    // An intervening "if you control N or more <filter>" (rule 603.4); 0: none.
    int if_controls_count = 0;
    target_filter if_controls_filter{};
    // Not the permanent's own: a grant_trigger instruction gives it to the controller for the rest
    // of the turn, whether or not the permanent stays ("this turn", rule 603.7).
    bool granted = false;
    // "Whenever one or more ...": triggers once for all the objects that leave the battlefield
    // together (rule 603.2c), not once for each.
    bool once_per_batch = false;
    // An intervening "if there are N or more cards in your graveyard" (rule 603.4); 0: none.
    int if_graveyard_count = 0;
    // cast: only a spell that targets one or more permanents ("a spell that targets one or more
    // permanents"); the ability remembers them (target 'event_targets').
    bool targets_permanent = false;
    // A Class's ability (rule 716): with event becomes_level, "when this Class becomes level N";
    // any other event: the Class has the ability only while its level is N or greater. 0: always.
    int class_level = 0;
    // An intervening "if this artifact is tapped" (rule 603.4): the source permanent must match as
    // the event happens; its rows check it again with 'source_matches'. Empty: none.
    target_filter if_source_filter{};
    // Lane W: "while this creature has a -1/-1 counter on it": the source permanent must have a counter of
    // this kind as the event happens (a trigger condition, not checked again). Empty: none.
    std::string if_source_counter{};
    // The monarch (rule 724) as the event happens. you_attacked (player_attacks): one or more of
    // the creatures attack the ability's controller, who is the monarch ("whenever an opponent
    // attacks you while you're the monarch"). attacked (attacks): the creature attacks a player
    // who is the monarch ("whenever that creature attacks the monarch").
    enum class monarch_rule { none, you_attacked, attacked } monarch = monarch_rule::none;
    // Lane R: the ability works only while its card is in its owner's graveyard ("Whenever a 1/1
    // creature you control enters, you may return this card from your graveyard ..."); its owner
    // controls it. Not while the card is anywhere else.
    bool from_graveyard = false;
    // Lane X: 0, or a key N: the permanent has this ability only once a gain_ability instruction of its own
    // with amount N has resolved (The Mind Stone: "Once harnessed, its ∞ ability is active").
    int gained = 0;
    // Lane Y (Oath of Druids, step_begins): only if the player whose step it is controls fewer creatures than
    // their opponent, who can be targeted (engine_detail::oath_applies).
    // Lane Y ("Name Sticker" Goblin): "from anywhere other than a graveyard or exile, if it's on the battlefield and
    // you control 9 or fewer creatures named" as it is.
    bool sticker_goblin = false;
    bool if_cast_noncreature = false;   // lane Y: "if you've cast a noncreature spell this turn"
    bool if_gained_life = false;   // lane Y: "if you gained life this turn"
    // MTGO cube: "Equipped creature has ...": the ability is the attached permanent's, so its controller is "you" and it
    // is the source ('self').
    bool equipped_has = false;
    bool if_card_left_graveyard = false;   // MTGO cube: "if a card left your graveyard this turn" (Gau)
    bool by_spell = false;                 // MTGO cube, becomes_target: "becomes the target of a spell"
    bool if_delirium = false;   // lane Y: "if there are four or more card types among cards in your graveyard"
    int if_cards_drawn = 0;   // MTGO cube: "if you've drawn more than one card this turn": 2 (0: none)
    bool fewer_creatures = false;
};

// What a static ability does (see docs/static-abilities-design.md). The first two change
// characteristics and feed the layer system; the rest change a rule, asked by a query in
// static_abilities.h.
enum class static_effect {
    adjust_stats,          // affected permanents get +power/+toughness
    grant_keyword,         // affected permanents have a keyword
    extra_land_plays,      // its controller may play `amount` more lands each turn (-1: any number)
    cost_increase,         // spells matching spell_filter cost `amount` more generic mana
    attacks_each_combat,   // affected creatures attack each combat if able
    doesnt_untap,          // this permanent doesn't untap during its controller's untap step
    instant_speed_loyalty, // its loyalty abilities may be activated any time its controller could cast an instant
    crew_bonus,            // it crews Vehicles as though its power were `amount` greater
    blocks_only_flying,    // this creature can block only creatures with flying
    prevent_damage_to_self, // prevent all damage that would be dealt to this permanent
    play_lands_from_graveyard, // its controller may play lands from their graveyard (Crucible of Worlds)
    draw_limit,            // the players `player` names can't draw more than `amount` cards each turn
    sorcery_speed_casting, // the players `player` names cast spells only any time they could cast a sorcery
    // Lane Y (Kaito): the source itself is a creature with these subtypes, power and toughness, and none of its
    // other card types or subtypes (rule 205.1a: no "in addition").
    become_creature,
    add_subtype,           // affected permanents have these subtypes in addition ("Each land is a Swamp")
    min_blockers,          // this creature can't be blocked except by `amount` or more creatures
    cant_be_blocked_by,    // this creature can't be blocked by creatures matching object_filter
    combat_damage_unpreventable,   // combat damage the affected creatures would deal can't be prevented
    power_equals_count,    // this creature's power is the number of permanents its controller controls
                           // matching object_filter (a characteristic-defining ability, rule 604.3)
    double_tokens,         // "If one or more tokens would be created under your control, twice that many
                           // of those tokens are created instead"
    domain_cost_reduction, // this spell costs {1} less to cast for each basic land type among lands its
                           // caster controls (works as it is cast, not on the battlefield)
    stats_equal_domain,    // this creature's power and toughness are each the number of basic land types
                           // among lands its controller controls (characteristic-defining, rule 604.3)
    // Lane O (Lhurgoyfs): power is the number of card types among cards in all graveyards, and
    // toughness that number plus `amount` (characteristic-defining, rule 604.3).
    stats_equal_graveyard_types,
    // MTGO cube (Kinnan; object_filter): whenever its controller taps a matching permanent for mana, they add one mana of
    // any type that permanent produced.
    extra_produced_mana_when_tapped,
    // Lane P: "Whenever you tap a Forest for mana, add an additional {G}" (a triggered mana ability,
    // rule 605.1b, which doesn't use the stack): when its controller taps a permanent matching
    // object_filter for mana, `mana` is added too.
    extra_mana_when_tapped,
    // Lane Q (graveyard grants and a casting ban; they affect no permanents):
    grant_retrace,         // cards matching spell_filter in its controller's graveyard have retrace (rule 702.81)
    grant_escape,          // ... have escape: their mana cost plus exiling `amount` other cards from that
                           // graveyard (rule 702.138)
    cant_cast_spells,      // the players `player` names can't cast spells
    // Lane T (Forensic Gadgeteer): activated abilities (not mana abilities) of permanents its
    // controller controls matching object_filter cost {amount} less, generic mana only, never below
    // one mana in all.
    ability_cost_reduction,
    // Lane U (Lurrus): once during each of its controller's turns (condition your_turn), they may
    // cast a card matching spell_filter from their graveyard, for its mana cost.
    grant_graveyard_cast,
    // Lane V (entry choices): "Activated abilities of sources with the chosen name can't be
    // activated" (Phyrexian Revoker; mana and loyalty abilities too, from any zone).
    cant_activate_named,
    // Lane V: "Activated abilities of sources with the chosen name cost {amount} more to activate
    // unless they're mana abilities" (Anointed Peacekeeper; chosen_name).
    ability_cost_increase,
    // Lane W (Quantum Riddler; condition hand_at_most): "if you would draw one or more cards, you draw
    // that many cards plus `amount` instead": each draw of its controller's, as a whole.
    extra_draws,
    // Lane W (Leader, Super-Genius): "If a creature you control would connive, instead you draw a
    // card, then that creature connives": a connive draw (card_effects.connive) of its controller's
    // draws one card more.
    connive_extra_draw,
    // Lane W (Wolverine; affects 'self'): "If damage would be dealt to it, instead that damage is
    // dealt, but all other damage already dealt to it is healed."
    damage_heals,
    // Lane X (Hexing Squelcher; player 'you'): "Spells you control can't be countered."
    spells_cant_be_countered,
    // Lane Y (Bolas's Citadel): its controller may look at the top card of their library any time, and may
    // play lands and cast spells from there; a spell cast this way costs life equal to its mana value
    // rather than its mana cost.
    play_from_library_top,
    // Lane Y (Tamiyo): spells and abilities its controller's opponents control can't cause that player to discard cards
    // or sacrifice permanents.
    no_forced_discard,
    blocks_with_spirits,   // lane Y: this creature can't block or be blocked by non-Spirit creatures
    graveyard_spell_reduction,   // lane Y (Green Goblin): spells its controller casts from their graveyard cost {amount} less
    // Lane Y (Green Goblin): each nonland card in its controller's graveyard has mayhem for its mana cost: castable
    // from there if it was discarded this turn.
    grant_mayhem,
    // Lane Y (Gemstone Caverns): "If this card is in your opening hand and you're not the starting player, you may
    // begin the game with it on the battlefield with a luck counter on it. If you do, exile a card from your hand."
    begins_on_battlefield,
    // MTGO cube: spells matching spell_filter (empty: every spell) cost their `player` {amount} less, generic mana
    // only; the second kind only spells cast from anywhere other than their hand (Bilbo).
    cost_reduction,
    cost_reduction_not_from_hand,
    affinity,                // this spell costs {1} less for each permanent matching object_filter you control
    no_legend_rule,          // the "legend rule" doesn't apply to the affected permanents
    no_max_hand_size,        // its controller has no maximum hand size
    // Its controller may look at the top card of their library any time, and may cast spells matching
    // spell_filter from there for their costs (Mystic Forge).
    cast_from_library_top,
    // "If a source you control would deal noncombat damage to a creature an opponent controls, put that many
    // -1/-1 counters on that creature instead" (Soul-Scar Mage).
    noncombat_damage_as_counters,
    // "You may spend mana as though it were mana of any color to activate abilities of creatures you control. Creatures
    // you control with +1/+1 counters on them have all activated abilities of all creature cards exiled with" the source
    // (Agatha's Soul Cauldron).
    lend_exiled_abilities,
    // "All cards that aren't on the battlefield, spells, and permanents are the chosen color in addition to their
    // other colors" (Painter's Servant; an entry choice of a color).
    paint_everything
};
// delirium: 4+ card types in its controller's graveyard; entered_this_turn: the source did;
// control: its controller controls a permanent matching condition_filter (printed characteristics);
// hand_at_most: its controller has condition_count or fewer cards in hand; your_turn (lane Q): it is
// its controller's turn.
// level (lane U, level up): its source has at least condition_count level counters, and at most
// condition_max if that is not -1.
// linked_card_types (lane W): condition_count or more card types among the cards exiled with the source.
enum class static_condition { none, delirium, entered_this_turn, control, hand_at_most, your_turn,
                              your_turn_with_loyalty,   // lane Y: ... and only while it has a loyalty counter
                              level, linked_card_types,
                              gained,   // MTGO cube: a gain_ability instruction with key condition_count gave it
                              // MTGO cube: condition_count or more cards matching condition_filter in its
                              // controller's graveyard.
                              graveyard_matching };

struct static_ability {
    static_effect effect = static_effect::adjust_stats;
    bool affects_self = false;          // "this creature"; otherwise `filter`, from the source's view
    bool affects_attached = false;      // "equipped creature": the permanent the source is attached to
    target_filter filter{};             // 'you_control' is the source's controller, 'another' leaves it out
    continuous_change change{};         // adjust_stats, grant_keyword, add_subtype
    int amount = 0;                     // extra_land_plays, cost_increase, crew_bonus, draw_limit
    target_filter spell_filter{};       // cost_increase: which spells (empty: every spell); grant_retrace
                                        // and grant_escape: which cards in the graveyard
    trigger_player player = trigger_player::any;   // cost_increase: whose spells (any = each player's);
                                                   // draw_limit, sorcery_speed_casting: who is restricted
    static_condition condition = static_condition::none;
    target_filter condition_filter{};   // control: what its controller must control
    int condition_count = 0;            // hand_at_most: the most cards in hand; level: the fewest counters
    int condition_max = -1;             // level (lane U): the most level counters (-1: no most)
    int position = 0;
    target_filter object_filter{};      // cant_be_blocked_by: the blockers; power_equals_count: what is counted
                                        // extra_mana_when_tapped: what is tapped for mana
    mana_cost mana{};                   // extra_mana_when_tapped: the additional mana
    // Lane V: only spells (cost_increase) or sources (ability_cost_increase) with the name its source
    // chose as it entered (permanent::chosen_name).
    bool chosen_name = false;
    // Lane X (ability_cost_reduction): the reduction may bring the cost to {0} (Mutagen Man has no "can't
    // reduce the mana in that cost to less than one mana").
    bool no_minimum = false;
    bool own_graveyard = false;   // MTGO cube, stats_equal_graveyard_types: only its controller's graveyard (Nethergoyf)
};

// The condition behind an older trigger event (enters, dies, upkeep, ...), or null for cast,
// activated and triggered. The engine matches these straight from a card's effect rows.
const triggered_ability* preset_trigger(effect_event event);

// Another way to pay for a spell (card_cost_options): an alternative cost that replaces its mana
// cost (rule 118.9), evoke (an alternative cost after which the permanent is sacrificed as it
// enters, rule 702.74), or kicker (an optional additional cost, rule 702.33).
// delve (rule 702.66): each card exiled from your graveyard while casting it pays for {1}
// (cost_choice::delve_ids). buyback (rule 702.27): an optional additional mana cost; a spell cast
// with it goes to its owner's hand as it resolves (cost_choice::buyback).
// dash (rule 702.109): an alternative cost; the permanent has haste and returns to its owner's hand
// at the beginning of the next end step. The loader adds that delayed instruction.
// replicate (rule 702.56): an additional cost that may be paid any number of times
// (cost_choice::replicate); the spell is copied once for each time.
// Lane U: multikicker (rule 702.33c) and squad (rule 702.157): an additional mana cost a permanent
// spell without {X} may pay any number of times (cost_choice::replicate counts them); the count is
// the spell's X, and so the permanent's ("enters with a +1/+1 counter for each time it was kicked",
// "create that many tokens"). Multikicked at least once, the spell is kicked.
// Lane U: warp (rule 702.185): an alternative cost, from the hand only; the permanent is exiled at
// the beginning of the next end step, and its owner may cast it from exile on a later turn. The
// loader adds that delayed instruction (warp_exile).
// Lane U: plot (rule 702.170): not a way to cast it: a special action (plot_card) any time its owner
// could cast a sorcery, paying this mana cost and exiling the card from their hand; on a later turn
// they may cast it from exile without paying its mana cost, as a sorcery.
enum class cost_option_kind { alternative, evoke, kicker, delve, buyback, dash, replicate, multikicker, squad, warp,
                              plot, miracle, splice, overload,
                              // Lane Y: bestow (rule 702.103): an alternative cost; the spell is then cast as
                              // bestowed_definition(card), an Aura with enchant creature.
                              bestow,
                              // MTGO cube. foretell (rule 702.143): not a way to cast it from hand: plot_card pays {2} during
                              // its owner's turn and exiles it face down; on a later turn they may cast it for this cost.
                              // impending (rule 702.176): an alternative cost; the permanent enters with time_counters time
                              // counters, isn't a creature while it has one, and loses one at its controller's end step.
                              foretell, impending };
// Lane Y: overload (rule 702.96): an alternative cost; the spell is then cast as overloaded_definition(card),
// whose instructions are the card's 'overloaded' effect rows ("each" for "target").
// Lane Y: splice onto Arcane (rule 702.47): the splice cost, paid while casting another Arcane spell
// with this card revealed in hand (cost_choice::splice_ids); never a way to cast this card.
// Lane U: miracle (rule 702.94): the loader adds "when you draw this card, if it's the first card you
// drew this turn, you may cast it by paying its miracle cost" (the miracle action).
// Lane U: the cost option paid any number of times (replicate, multikicker or squad), if any.
inline bool is_counted_cost(cost_option_kind kind) {
    return kind == cost_option_kind::replicate || kind == cost_option_kind::multikicker ||
           kind == cost_option_kind::squad;
}
// When an alternative cost may be used.
// first_spell_this_game (lane W): the player has cast no other spell this game (Once Upon a Time).
enum class cost_option_condition { none, not_your_turn, your_turn, control, first_spell_this_game };
struct cost_option {
    int position = 0;                      // cost_choice::option names it
    cost_option_kind kind = cost_option_kind::alternative;
    mana_cost mana{};                      // alternative, evoke: instead of the mana cost; kicker: added
    int life = 0;                          // pay N life
    int exile_from_hand = 0;               // exile N cards matching exile_filter from your hand
    target_filter exile_filter{};
    int return_to_hand = 0;                // return N permanents you control matching return_filter
    target_filter return_filter{};
    int collect_evidence = 0;              // MTGO cube: exile cards with total mana value N or more from your graveyard
    int sacrifice = 0;                     // sacrifice N permanents matching sacrifice_filter
    target_filter sacrifice_filter{};      // (cost_choice::sacrifice_ids, after the additional costs')
    cost_option_condition condition = cost_option_condition::none;
    target_filter condition_filter{};      // control: you control a permanent matching it
    bool emerge = false;                   // MTGO cube: {1} less for each mana value of what it sacrifices (rule 702.119)
    int time_counters = 0;                 // impending
};

// "As an additional cost to cast this spell, discard a card" and the like (card_additional_costs).
// Sacrifices that are always paid are card::additional_sacrifices; a sacrifice here is one choice
// of card::additional_choices.
enum class additional_cost_kind { sacrifice, discard, exile_graveyard, life };
struct additional_cost {
    int position = 0;         // cost_choice::additional_choice names a choice by it
    additional_cost_kind kind = additional_cost_kind::discard;
    int amount = 1;           // discard: cards (cost_choice::discard_ids); exile_graveyard: cards from
                              // your graveyard (cost_choice::exile_ids); life: life; sacrifice: 1
    target_filter filter{};   // sacrifice: which permanent
};

struct graveyard_casting {
    mana_cost cost;
    bool exile_on_leave_stack = false;
    // Escape (rule 702.138): exiling this many other cards from your graveyard is part of the cost
    // (cost_choice::exile_ids), and the spell and the permanent it becomes have "escaped".
    int escape_exiles = 0;
    // MTGO cube: "Flashback—Sacrifice a Mountain": sacrificing one permanent matching this is part of the cost.
    std::optional<target_filter> sacrifice_filter{};
    bool by_bestow = false;   // MTGO cube: "You may cast this card from your graveyard using its bestow ability"
    // MTGO cube: escape by exiling any number of other cards with this many card types among them (Nethergoyf).
    int escape_types = 0;
};

// A card's second face (card_faces): an adventure (rule 715) or a prepare spell.
// Lane Y: split: a split card (rule 709): `face` is its right half, cast with cost_choice::back_face; the card itself
// is its left half, with both halves' colors and mana value while it isn't a spell (split_left_half).
enum class face_kind { none, adventure, prepare, transform, modal, split };
// A second face castable for its own cost from hand (cost_choice::back_face).
inline bool castable_back(face_kind kind) { return kind == face_kind::modal || kind == face_kind::split; }

struct card{
    int id = 0;
    bool token = false;              // a token's definition (token_cards); never in a deck
    bool is_face = false;            // another card's second face (card_faces); never a card of its own
    // The second face: its kind and definition. A prepared permanent may cast a copy of a
    // prepare face; `enters_prepared`: "This creature enters prepared."
    face_kind face = face_kind::none;
    int face_card_id = 0;
    std::shared_ptr<const card> face_card{};
    bool enters_prepared = false;
    face_kind face_of = face_kind::none;   // a face: which kind of face it is
    // A transforming card's back face has its front face's mana value (rule 712.8e); -1 otherwise.
    int front_mana_value = -1;
    int mana_value() const { return front_mana_value >= 0 ? front_mana_value : cost.mana_value(); }
    // A double-faced card whose other face can be up on the battlefield.
    bool transforms() const {
        return (face == face_kind::transform || face == face_kind::modal) && face_card && face_card->is_permanent();
    }
    // MTGO cube: a card whose back face can be on the battlefield: one that transforms, or a modal one's land.
    bool has_battlefield_back() const { return transforms() || has_land_back(); }
    bool has_land_back() const { return face == face_kind::modal && face_card && face_card->has_type(card_type::land); }
    // MTGO cube (Grist): "As long as Grist isn't on the battlefield, it's a 1/1 Insect creature in addition to its
    // other types": the card is loaded as that, and enters the battlefield as battlefield_form.
    bool creature_elsewhere = false;
    std::vector<effect> overload_effects{};   // lane Y: its instructions when cast for its overload cost
    bool bestowed = false;     // lane Y: a bestowed_definition
    bool overloaded = false;                  // lane Y: this is the overloaded form of the card
    color_mask color_indicator = 0;  // colors it has besides its mana cost's (rule 204)

    mana_cost cost;
    std::string card_name;
    std::string rules_text;
    std::vector<card_type> types; // one or more types
    std::vector<card_supertype> supertypes{};
    std::vector<std::string> subtypes{};
    mana_cost produces;           // mana made when tapped (lands); all zero if none

    std::optional<int> power;
    std::optional<int> toughness;
    int loyalty = 0;   // a planeswalker's printed loyalty (rule 306.5b); it enters with that many counters

    bool has_type(card_type t) const {
        return std::find(types.begin(), types.end(), t) != types.end();
    }

    bool has_supertype(card_supertype t) const {
        return std::find(supertypes.begin(), supertypes.end(), t) != supertypes.end();
    }

    bool has_subtype(const std::string& t) const {
        return std::find(subtypes.begin(), subtypes.end(), t) != subtypes.end();
    }

    // Cast and then stays on the battlefield. Lands are left out on purpose:
    // they are played, not cast.
    bool is_permanent() const {
        return has_type(card_type::creature) || has_type(card_type::artifact) ||
               has_type(card_type::enchantment) || has_type(card_type::planeswalker);
    }

    std::vector<effect> effects;    // what the card does, in order (from card_effects)
    std::vector<activated_ability> activated_abilities{};
    std::vector<mana_ability> mana_abilities{};
    std::vector<triggered_ability> triggers{};
    std::vector<sacrifice_requirement> additional_sacrifices{};   // "As an additional cost to cast this spell"
    bool x_life_cost = false;   // "As an additional cost to cast this spell, pay X life": X is chosen without {X}
    std::vector<additional_cost> additional_costs{};     // discard, exile_graveyard and life: always paid
    std::vector<additional_cost> additional_choices{};   // "sacrifice a creature or discard a card": one is paid
    std::optional<graveyard_casting> cast_from_graveyard = std::nullopt;
    std::vector<protection> protections{};   // printed "protection from ..." (card_keywords 'protection_from_...')
    std::vector<cost_option> cost_options{};   // alternative costs, evoke and kicker
    // A modal spell (rule 700.2): how many modes are chosen as it is cast, whether a mode may be
    // chosen more than once, and escalate (rule 702.120): cards discarded for each mode after the first.
    struct mode_rule {
        int count = 0;           // the modes printed: effects carry 1..count
        int choose_min = 1;
        int choose_max = 1;
        bool repeatable = false;
        int escalate_discard = 0;
        // Lane Q (Tear Asunder): not a choice. Mode 1 if the spell isn't kicked, mode 2 if it is
        // ("If this spell was kicked, <mode 2> instead").
        bool kicker_picks = false;
        // Lane U (The Ruinous Wrecking Crew): "choose up to X", X being the source permanent's X:
        // no more than X modes (and choose_max, the mode count) may be chosen.
        bool max_is_x = false;
        // MTGO cube (Flame of Anor): more than choose_min modes only if the caster controls a permanent matching this
        // as they cast the spell (empty: no such condition).
        target_filter more_if_controls{};
    };
    std::optional<mode_rule> modes{};
    // Modal triggered and activated abilities (card_ability_modes): "When ..., choose one —". The
    // modes are chosen as the ability is put on the stack (rule 603.3c) or activated (602.2b).
    struct ability_mode_rule {
        effect_event event = effect_event::triggered;
        int ability_index = 1;
        mode_rule rule{};
    };
    std::vector<ability_mode_rule> ability_modes{};
    // A Saga (rule 714): its highest chapter number (0: no chapter abilities).
    int final_chapter = 0;
    const cost_option* cost_option_at(int position) const {
        for (const auto& option : cost_options)
            if (option.position == position) return &option;
        return nullptr;
    }
    std::vector<keyword> keywords;  // flying, haste... (from card_keywords)
    // "This creature enters with N counters on it" (card_entering_counters; rule 614.1c).
    std::vector<std::pair<std::string, int>> entering_counters{};
    std::vector<std::string> entering_counters_x{};   // "enters with X ... counters on it"
    // Sunburst (rule 702.44): a counter of this kind for each color of mana spent to cast it.
    std::vector<std::string> entering_counters_per_color{};
    std::vector<std::string> entering_counters_per_delved{};   // MTGO cube: each instant and sorcery card delved (Murktide Regent)
    std::vector<zone_replacement_rule> zone_replacements{};
    // Lane S (card_copy_entries; rule 707.2): "You may have this enter as a copy of <filter> on the
    // battlefield / card in a graveyard, except ...". The loader adds its enter_as_copy replacement.
    struct copy_entry_rule {
        bool from_graveyard = false;           // a card in a graveyard instead of a permanent
        target_filter filter{};                // what may be copied
        std::optional<card_type> add_type{};   // "except it's an artifact in addition to its other types"
        bool keep_name = false;                // "except his name is <this card's>"
        bool keep_stats = false;               // "... and he's a 4/4" (this card's printed power and toughness)
        bool add_own_subtypes = false;         // "... Spider Human Hero in addition to his other types"
        bool exile_copied = false;             // "When you do, exile that card" (a reflexive trigger)
        bool add_own_keywords = false;         // MTGO cube: "... and has menace": this card's printed keywords
    };
    std::optional<copy_entry_rule> enters_as_copy{};   // its exile_copied row: copy_exile_ability_index
    // Lane V (card_entry_choices; rule 614.12): "As this enters, choose ...". The loader adds its
    // entry_choice replacement.
    struct entry_choice_rule {
        entry_choice_kind kind = entry_choice_kind::player;
        target_filter name_filter{};        // card_name: what the named card must be ('nonland')
        bool look_opponent_hand = false;    // card_name: "look at an opponent's hand, then choose"
    };
    std::optional<entry_choice_rule> entry_choice{};
    // Companion (card_companions; rule 702.139): what the starting deck must be like. See companion_problem.
    enum class companion_condition { none, permanents_mv_at_most, nonland_names_differ, permanents_have_activated_abilities };
    companion_condition companion = companion_condition::none;
    int companion_amount = 0;
    std::vector<draw_rule> draw_replacements{};
    bool doesnt_untap = false;   // "doesn't untap during your untap step"
    // Static abilities (card_static_abilities; rule 604): active while it is on the battlefield.
    std::vector<static_ability> statics{};
    bool has_characteristic_statics() const {
        // Lane R: reconfigure changes its types while it is attached (rule 702.151b).
        if (has_keyword(keyword::reconfigure)) return true;
        return std::any_of(statics.begin(), statics.end(), [](const static_ability& each) {
            return each.effect == static_effect::adjust_stats || each.effect == static_effect::grant_keyword ||
                   each.effect == static_effect::add_subtype || each.effect == static_effect::become_creature ||
                   each.effect == static_effect::paint_everything ||
                   each.effect == static_effect::power_equals_count ||
                   each.effect == static_effect::stats_equal_domain ||
                   each.effect == static_effect::stats_equal_graveyard_types;
        });
    }

    bool has_keyword(keyword k) const {
        return std::find(keywords.begin(), keywords.end(), k) != keywords.end();
    }
};

// One target a spell or ability asks for, in the order its effects use them.
struct target_spec {
    target_kind kind = target_kind::none;
    target_filter filter{};
    int excluded_id = 0;   // "another": the source permanent's object ID, which can't be chosen
    // The spell or ability's source, for protection: a permanent's ability uses that permanent
    // as it is; otherwise the card's colors.
    int source_object_id = 0;
    color_mask source_colors = 0;
    bool source_is_spell = false;   // the targets are a spell's ("protection from spells that are ...")
    bool optional = false;   // "up to": may be left unchosen
    int group = 0;           // targets sharing a group must be different objects
    bool source_instant = false;   // lane U: the targets are an instant spell's (protection from instants)
    // Lane Y (weld): a card in the graveyard of the previous target's controller.
    bool owner_controls_previous = false;
    // Lane Y: "with total mana value N or less": the limit for the chosen targets of its group (-1: none).
    int group_mana_value = -1;
    bool own_trigger = false;   // lane Y (copy_trigger): only a triggered ability its controller controls
    bool graveyard_this_turn = false;   // MTGO cube: only a card put into its graveyard this turn
    // The target was legal as resolution began (rule 608.2b): shroud, hexproof and protection aren't asked again.
    bool settled = false;
};

// The colors a mana cost gives a card (rule 105.2): hybrid symbols count both colors.
color_mask cost_colors(const mana_cost& cost);
// A card's colors: its mana cost's and its color indicator's.
// Lane T: devoid (rule 702.114a): its mana cost gives it no colors.
inline color_mask printed_colors(const card& c) {
    return (c.has_keyword(keyword::devoid) ? color_mask{0} : cost_colors(c.cost)) | c.color_indicator;
}

// Load one card by its exact name. Throws std::runtime_error if the
// database can't be opened, the card isn't found, or any card's data is invalid.
// (Loads the whole database each call: to get many cards, use load_all_cards once.)
card load_card(const std::string& database_path,
               const std::string& card_name);

// Load every card in the database, ordered by id, using one connection.
// Lane Y: a card with overload as it is on the stack once its overload cost is paid.
card overloaded_definition(const card& definition);
// Lane Y: the card cast for its bestow cost: an Aura enchantment with enchant creature, and not a creature. While
// attached the permanent is this too; unattached, it is the card again (rule 702.103f).
card bestowed_definition(const card& definition);
// MTGO cube (Grist): what a creature_elsewhere card is on the battlefield.
card battlefield_form(const card& definition);
std::vector<card> load_all_cards(const std::string& database_path);
// Parses a cost such as "{2}{U/B}{G/P}"; throws on an unknown symbol.
mana_cost parse_mana_cost(std::string_view text);
// The card_effects action name for an instruction ("scry", "search_library", ...).
std::string describe_action(const effect& e);

std::vector<card> load_deck(const std::string& database_path, const std::string& deck_name);

struct cube_catalog_entry {
    int source_line;
    std::string list_name;
    std::string oracle_id;
    std::string canonical_name;
    std::string layout;
    std::string reference_url;
    std::optional<int> gameplay_card_id;
};

std::vector<cube_catalog_entry> load_cube_catalog(const std::string& database_path);
