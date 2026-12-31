#pragma once

#include "game_actions.h"

#include <functional>
#include <memory>

enum class move_part {
    whole,
    cast,
    activate,
    form,
    splice,
    additional_cost,
    alternative_cost,
    kicker, buyback,
    replicate,
    modes,
    x,
    counter_kind,
    life_for_mana,
    sacrifice, exile_from_hand, return_to_hand, discard, exile_from_graveyard, delve, tap,
    target_count,
    aim,
    share,
    pay_automatically,
    make_mana,
    pay,
    spend,
    trigger,
    leave_unrevealed,
    attack,
    block,
    damage,
    prevent,
    pick,
    on_top, away,
    next,
    shuffle,
    done
};

struct move_option {
    move_part part = move_part::done;
    int id = 0;
    int number = 0;
    std::vector<int> numbers{};
    target aimed{};
    mana_step mana{};
    mana_pool pool{};
    std::optional<card_ref> card{};
    int ability = 0;
    std::optional<game_action> whole{};
};

namespace engine_detail {
std::optional<std::vector<game_action>> every_built_move(const Battle& b, bool mana_while_paying, std::size_t limit);
}

class move_builder {
public:
    explicit move_builder(const Battle& b, bool mana_while_paying = true);
    ~move_builder();
    move_builder(move_builder&&) noexcept;
    move_builder& operator=(move_builder&&) noexcept;

    bool finished() const;
    const game_action& action() const;
    const std::vector<move_option>& options() const;
    void choose(std::size_t option);

private:
    friend std::optional<std::vector<game_action>> engine_detail::every_built_move(const Battle&, bool, std::size_t);
    struct state;
    std::unique_ptr<state> state_;
};

namespace engine_detail {
std::optional<std::vector<game_action>> every_built_move(const Battle& b, bool mana_while_paying, std::size_t limit);
}

std::string move_option_text(const move_option& option, const std::function<std::string(int)>& name,
                             const std::function<std::string(const game_action&)>& whole);
std::string move_option_text(const Battle& b, const move_option& option);
