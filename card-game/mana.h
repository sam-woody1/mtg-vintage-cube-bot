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
mana_pool to_pool(const mana_cost& mana);

bool pay(mana_pool& pool, const mana_cost& cost);
bool pay(mana_pool& pool, const mana_cost& cost, const mana_pool& allocation);

bool can_pay(const mana_pool& pool, const mana_cost& cost);

struct restricted_mana {
    mana_pool mana;
    mana_restriction restriction = mana_restriction::none;
};

struct mana_step;

struct cost_choice {
    int x = 0;
    std::vector<int> hybrid{};
    std::vector<bool> phyrexian_life{};
    std::vector<int> sacrifice_ids{};
    std::vector<int> discard_ids{};
    std::vector<int> exile_ids{};
    int option = 0;
    bool kicked = false;
    std::vector<int> pitch_ids{};
    std::vector<int> return_ids{};
    std::vector<int> modes{};
    std::vector<int> tap_ids{};
    bool adventure = false;
    bool back_face = false;
    int additional_choice = 0;
    std::vector<int> delve_ids{};
    bool buyback = false;
    std::vector<int> division{};
    int replicate = 0;
    bool graveyard_play = false;
    int graveyard_source = 0;
    std::vector<int> splice_ids{};
    int counter_kind = 0;
    std::vector<mana_step> mana{};
};

struct mana_step {
    int object_id = 0;
    int ability_index = 0;
    int option = 0;
    cost_choice choice{};
    std::optional<mana_pool> allocation = std::nullopt;
    std::vector<int> answers{};
};

struct payable_cost {
    mana_cost mana;
    int life = 0;
};

std::optional<payable_cost> apply_cost_choice(const mana_cost& cost, const cost_choice& choice);

std::optional<payable_cost> choose_payment(const mana_pool& pool, int life, const mana_cost& cost,
                                           const cost_choice& choice,
                                           const std::optional<mana_pool>& allocation = std::nullopt);

