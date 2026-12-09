#include "mana.h"
#include <algorithm>

static bool take(int& have, int need){
    if(need < 0 || have < need) return false;
    have -= need;
    return true;
}

bool pay(mana_pool& pool, const mana_cost& cost){
    if (cost.generic_cost < 0) return false;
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

