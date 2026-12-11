#include "mana.h"
#include <algorithm>

static bool take(int& have, int need){
    if(need < 0 || have < need) return false;
    have -= need;
    return true;
}

bool pay(mana_pool& pool, const mana_cost& cost){
    if (cost.generic_cost < 0 || !cost.is_plain()) return false;
    mana_pool left = pool;
    if (!take(left.white, cost.w_cost) ||
        !take(left.blue, cost.u_cost) ||
        !take(left.black, cost.b_cost) ||
        !take(left.red, cost.r_cost) ||
        !take(left.green, cost.g_cost) ||
        !take(left.colorless, cost.colorless_cost)) return false;

    int generic = cost.generic_cost; 
    for (int*m : {&left.colorless, &left.white, &left.blue, &left.black, &left.red, &left.green}){
        const int used = std::min(*m, generic);
        *m -= used;
        generic -=used;
    }

    if (generic > 0) return false;

    pool = left;
    return true;
}

bool pay(mana_pool& pool, const mana_cost& cost, const mana_pool& allocation) {
    mana_pool unused = allocation;
    if (!pay(unused, cost) || unused.white || unused.blue || unused.black ||
        unused.red || unused.green || unused.colorless) return false;

    mana_pool remaining = pool;
    if (!take(remaining.white, allocation.white) || !take(remaining.blue, allocation.blue) ||
        !take(remaining.black, allocation.black) || !take(remaining.red, allocation.red) ||
        !take(remaining.green, allocation.green) || !take(remaining.colorless, allocation.colorless))
        return false;
    pool = remaining;
    return true;
}

bool can_pay(const mana_pool& pool, const mana_cost& cost){
    mana_pool copy = pool; 
    return pay(copy, cost);
}

void add_mana(mana_pool& pool, const mana_cost& produced) {
    pool.white += produced.w_cost;
    pool.blue += produced.u_cost;
    pool.black += produced.b_cost;
    pool.red += produced.r_cost;
    pool.green += produced.g_cost; 
    pool.colorless += produced.colorless_cost;
}


mana_pool to_pool(const mana_cost& mana) {
    mana_pool pool;
    add_mana(pool, mana);
    return pool;
}

namespace {
int& color_cost(mana_cost& cost, mana_color color) {
    switch (color) {
        case mana_color::white: return cost.w_cost;
        case mana_color::blue: return cost.u_cost;
        case mana_color::black: return cost.b_cost;
        case mana_color::red: return cost.r_cost;
        case mana_color::green: return cost.g_cost;
    }
    return cost.w_cost;
}

constexpr mana_color wubrg[] = {mana_color::white, mana_color::blue, mana_color::black, mana_color::red,
                                mana_color::green};

bool payable(const mana_pool& pool, int life, const payable_cost& candidate,
             const std::optional<mana_pool>& allocation) {
    if (candidate.life > life) return false;   // rule 119.4
    mana_pool copy = pool;
    return allocation ? pay(copy, candidate.mana, *allocation) : pay(copy, candidate.mana);
}
}

std::optional<payable_cost> apply_cost_choice(const mana_cost& cost, const cost_choice& choice) {
    if (choice.x < 0 || (cost.x_count == 0 && choice.x != 0)) return std::nullopt;
    if (choice.hybrid.size() != cost.hybrid.size() ||
        choice.phyrexian_life.size() != static_cast<std::size_t>(cost.phyrexian_count())) return std::nullopt;
    payable_cost result;
    result.mana.generic_cost = cost.generic_cost;
    result.mana.w_cost = cost.w_cost;
    result.mana.u_cost = cost.u_cost;
    result.mana.b_cost = cost.b_cost;
    result.mana.r_cost = cost.r_cost;
    result.mana.g_cost = cost.g_cost;
    result.mana.colorless_cost = cost.colorless_cost;
    if (choice.x > 0 && choice.x > (1 << 20) / cost.x_count) return std::nullopt;
    result.mana.generic_cost += choice.x * cost.x_count;
    for (std::size_t i = 0; i < cost.hybrid.size(); ++i) {
        if (choice.hybrid[i] != 0 && choice.hybrid[i] != 1) return std::nullopt;
        const auto& symbol = cost.hybrid[i];
        ++color_cost(result.mana, choice.hybrid[i] == 0 ? symbol.first : symbol.second);
    }
    std::size_t next = 0;
    for (int color = 0; color < 5; ++color) {
        for (int i = 0; i < cost.phyrexian[color]; ++i) {
            if (choice.phyrexian_life[next++]) result.life += 2;
            else ++color_cost(result.mana, wubrg[color]);
        }
    }
    return result;
}

std::optional<payable_cost> choose_payment(const mana_pool& pool, int life, const mana_cost& cost,
                                           const cost_choice& choice,
                                           const std::optional<mana_pool>& allocation) {
    const std::size_t hybrids = cost.hybrid.size();
    const std::size_t phyrexians = static_cast<std::size_t>(cost.phyrexian_count());
    const bool any_hybrid = choice.hybrid.empty() && hybrids > 0;
    const bool any_phyrexian = choice.phyrexian_life.empty() && phyrexians > 0;
    if (hybrids > 12 || phyrexians > 12) return std::nullopt;
    const unsigned hybrid_combinations = any_hybrid ? 1u << hybrids : 1u;
    const unsigned phyrexian_combinations = any_phyrexian ? 1u << phyrexians : 1u;
    // Fewest life payments first, so mana is preferred to life.
    for (std::size_t life_payments = 0; life_payments <= phyrexians; ++life_payments) {
        for (unsigned p = 0; p < phyrexian_combinations; ++p) {
            cost_choice candidate = choice;
            if (any_phyrexian) {
                candidate.phyrexian_life.assign(phyrexians, false);
                std::size_t count = 0;
                for (std::size_t i = 0; i < phyrexians; ++i)
                    if (p & (1u << i)) { candidate.phyrexian_life[i] = true; ++count; }
                if (count != life_payments) continue;
            } else if (life_payments != 0) {
                break;
            }
            for (unsigned h = 0; h < hybrid_combinations; ++h) {
                if (any_hybrid) {
                    candidate.hybrid.assign(hybrids, 0);
                    for (std::size_t i = 0; i < hybrids; ++i) candidate.hybrid[i] = (h >> i) & 1u;
                }
                const auto applied = apply_cost_choice(cost, candidate);
                if (!applied) return std::nullopt;
                if (payable(pool, life, *applied, allocation)) return applied;
            }
        }
        if (!any_phyrexian) break;
    }
    return std::nullopt;
}
