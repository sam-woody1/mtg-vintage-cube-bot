#include "mana.h"
#include <algorithm>

static bool take(int& have, int need){
    if(have < need) return false; 
    have -= need;
    return true;
}

bool pay(mana_pool& pool, const mana_cost& cost){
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

