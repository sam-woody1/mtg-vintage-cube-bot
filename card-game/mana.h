#pragma once
#include "cards.h"

struct mana_pool {
    int white = 0;
    int blue = 0;
    int black = 0;
    int red = 0;
    int green = 0;
    int colorless = 0;
    int total() const {return white + blue + black + red + green + colorless; }
};

#include <optional>
#include <vector>

void add_mana(mana_pool& pool, const mana_cost& produced);
mana_pool to_pool(const mana_cost& mana);   // only the fixed colored and {C} symbols

// These pay only plain costs (no hybrid, Phyrexian or X symbols); see choose_payment.
bool pay(mana_pool& pool, const mana_cost& cost);
bool pay(mana_pool& pool, const mana_cost& cost, const mana_pool& allocation);

bool can_pay(const mana_pool& pool, const mana_cost& cost);

// Mana that can be spent only on some spells (rule 106.6), kept apart from the main pool.
struct restricted_mana {
    mana_pool mana;
    mana_restriction restriction = mana_restriction::none;
};

// A player's choices for a cost with hybrid, Phyrexian or X symbols (rule 601.2f).
struct mana_step;   // a mana ability used while the spell or ability is being paid for (below)

struct cost_choice {
    int x = 0;
    std::vector<int> hybrid{};             // per hybrid symbol, in order: 0 = first color, 1 = second
    std::vector<bool> phyrexian_life{};    // per Phyrexian symbol, WUBRG order: true = pay 2 life
    std::vector<int> sacrifice_ids{};      // per "sacrifice a ..." cost, in order: the permanent's ID
    std::vector<int> discard_ids{};        // the hand cards discarded for a "discard" cost
    std::vector<int> exile_ids{};          // the graveyard cards exiled for an "exile from your graveyard" cost
    // Spells only (card_cost_options): the alternative or evoke cost used (0: the mana cost),
    // whether the kicker is paid, and the cards and permanents those costs move.
    int option = 0;
    bool kicked = false;
    std::vector<int> pitch_ids{};          // hand cards exiled ("exile a blue card from your hand")
    std::vector<int> return_ids{};         // permanents returned to hand ("return an Island you control")
    // A modal spell: the modes chosen, by number (repeats allowed only where the card says so).
    // Escalate's discards go in discard_ids.
    std::vector<int> modes{};
    // Activated abilities with crew: the creatures tapped to pay it.
    std::vector<int> tap_ids{};
    // play_card: cast an adventurer card from hand as its adventure (rule 715.3).
    bool adventure = false;
    // play_card: cast a modal double-faced card from hand as its back face.
    bool back_face = false;
    // A spell with a choice of additional costs (card::additional_choices): the position of the
    // one paid (0: none). Its discards go in discard_ids, its graveyard exiles in exile_ids, its
    // sacrifice in sacrifice_ids.
    int additional_choice = 0;
    std::vector<int> delve_ids{};          // delve: graveyard cards exiled, each paying for {1}
    bool buyback = false;                  // the buyback cost is paid
    // A divided instruction (effect::divided): the amount each of its targets gets, in order. Empty:
    // it has one target, which may be left unchosen, and that target gets all of it.
    std::vector<int> division{};
    int replicate = 0;   // how many times the replicate cost is paid
    // A spell cast from the graveyard: for its own mana cost by an effect that lets you cast spells
    // from your graveyard (Yawgmoth's Will), rather than by the card's own flashback or escape. Only
    // matters to a card with both; one with neither is always cast this way.
    bool graveyard_play = false;
    // Of several permanents whose permission allows it (Lurrus, Serra Paragon), the ID of the one used; 0: the first.
    int graveyard_source = 0;
    // Lane Y: splice onto Arcane (rule 702.47): the hand cards whose effects an Arcane spell gets, in
    // order, each for its splice cost. They stay in the hand; their targets follow the spell's own.
    std::vector<int> splice_ids{};
    // "Remove a counter from this creature": which of the kinds on it, 1 for the first by name. 0: -1/-1 if it has
    // one, or else the first.
    int counter_kind = 0;
    // Spells and activated abilities: the mana abilities activated, in order, once it is on the stack with its targets
    // chosen and its total cost fixed, and before any cost is paid (rules 601.2g, 602.2b).
    std::vector<mana_step> mana{};
};

struct mana_step {
    int object_id = 0;
    int ability_index = 0;
    int option = 0;            // which of the ability's outputs
    cost_choice choice{};      // the ability's own costs
    std::optional<mana_pool> allocation = std::nullopt;
    std::vector<int> answers{};   // the player's answers to choices that come up at once (which replacement effect applies)
};

// A cost after its choices: plain mana plus life.
struct payable_cost {
    mana_cost mana;
    int life = 0;
};

// Applies explicit choices. Fails if they don't match the cost's symbols, or X is
// negative or set for a cost without {X}.
std::optional<payable_cost> apply_cost_choice(const mana_cost& cost, const cost_choice& choice);

// Picks how to pay `cost` from `pool` with `life` available. An empty `hybrid` or
// `phyrexian_life` list means "any": the first payable combination is used, preferring
// mana to life. Supplied lists are used as given. The result is payable from the pool
// (exactly by `allocation`, when supplied) and needs no more life than the player has.
std::optional<payable_cost> choose_payment(const mana_pool& pool, int life, const mana_cost& cost,
                                           const cost_choice& choice,
                                           const std::optional<mana_pool>& allocation = std::nullopt);

