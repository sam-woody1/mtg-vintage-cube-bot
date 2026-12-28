#pragma once

#include "game_actions.h"

#include <functional>
#include <memory>

// Every legal move, one part at a time.
//
// legal_game_actions lists whole moves, and some spots have far too many: twelve creatures can block twelve attackers in
// billions of ways. A move_builder leaves none out. It asks for one part after another (which card, which targets,
// which creature blocks what, which mana abilities, ...) with every choice that can still end in a legal move.
//
//     move_builder build(battle);
//     while (!build.finished()) build.choose(pick_one_of(build.options()));
//     apply_game_action(battle, build.action());
//
// Parts with one choice are filled in without asking. Mana for a spell or ability is made while paying for it
// (cost_choice::mana), after its targets are chosen; mana abilities can also be used on their own.
enum class move_part {
    whole,             // `whole`: a move with nothing more to ask
    cast,              // cast the card `id` (`number`: which of the ways to, from 0)
    activate,          // use an ability of `id` (`number`: which)
    form,              // `number` 0: as printed, 1: for its overload cost, 2: for its bestow cost
    splice,            // splice the hand card `id` onto it
    additional_cost,   // the choice of additional costs at position `number`
    alternative_cost,  // the cost option at position `number` (0: its usual cost)
    kicker, buyback,   // `number` 1: paid
    replicate,         // paid `number` times (also multikicker and squad)
    modes,             // `numbers`: the modes chosen
    x,                 // X is `number`
    counter_kind,      // remove a counter of the `number`th kind
    life_for_mana,     // `number` 1: 2 life rather than mana for the next Phyrexian symbol
    sacrifice, exile_from_hand, return_to_hand, discard, exile_from_graveyard, delve, tap,   // the object `id`, for a cost
    target_count,      // `number` targets share a divided amount
    aim,               // `aimed` (a target that names nothing: none, or for a copy the target it has)
    share,             // the next target gets `number` of the divided amount
    pay_automatically, // make the mana that is missing in some way that works
    make_mana,         // use the mana ability `mana`
    pay,               // enough mana has been made
    spend,             // pay with exactly `pool`; the default if it is empty
    trigger,           // put the waiting trigger `number` on the stack next (its source: `id`)
    leave_unrevealed,  // don't reveal the miracle card
    attack,            // the creature `id` attacks `number`: 0 the player, a planeswalker, or -1 stays back
    block,             // the creature `id` blocks `number` (0: nothing)
    damage,            // `number` damage to `id` (0: the player or planeswalker attacked)
    prevent,           // `number` of the damage from the `id`th source is prevented
    pick,              // the object `id`, as one of those chosen
    on_top, away,      // the looked-at card `id` stays on top; or goes to the bottom (surveil: the graveyard)
    next,              // the card `id` is the next from the top
    shuffle,           // `number` 1: shuffle afterwards
    done               // no more of these
};

struct move_option {
    move_part part = move_part::done;
    int id = 0;
    int number = 0;
    std::vector<int> numbers{};
    target aimed{};
    mana_step mana{};
    mana_pool pool{};                 // also: what `mana` adds
    std::optional<card_ref> card{};   // cast, activate and the choices of costs: the card or face with that cost or ability
    int ability = 0;                  // activate: the index of the ability on `card`
    std::optional<game_action> whole{};
};

namespace engine_detail {
std::optional<std::vector<game_action>> every_built_move(const Battle& b, bool mana_while_paying, std::size_t limit);
}

class move_builder {
public:
    // The current decision of `b`, which must not be over. `mana_while_paying` false: spells and abilities are paid
    // for only with mana already in the pool, as in legal_game_actions.
    explicit move_builder(const Battle& b, bool mana_while_paying = true);
    ~move_builder();
    move_builder(move_builder&&) noexcept;
    move_builder& operator=(move_builder&&) noexcept;

    bool finished() const;
    const game_action& action() const;                  // once finished; is_legal_game_action accepts it
    const std::vector<move_option>& options() const;    // two or more until finished
    void choose(std::size_t option);

private:
    friend std::optional<std::vector<game_action>> engine_detail::every_built_move(const Battle&, bool, std::size_t);
    struct state;
    std::unique_ptr<state> state_;
};

namespace engine_detail {
// Every move the builder can end in, each once per way of building it; for checking it against other lists. Nothing if
// there are more than `limit` or it takes more than 20 * `limit` steps to find them.
std::optional<std::vector<game_action>> every_built_move(const Battle& b, bool mana_while_paying, std::size_t limit);
}

// One option as text. `name` names an object, `whole` a whole move.
std::string move_option_text(const move_option& option, const std::function<std::string(int)>& name,
                             const std::function<std::string(const game_action&)>& whole);
// The same with the engine's own card names.
std::string move_option_text(const Battle& b, const move_option& option);
