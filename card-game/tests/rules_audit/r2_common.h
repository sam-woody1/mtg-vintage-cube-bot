#include "test_support.h"
#include "abilities.h"
#include "color_choice.h"
#include "combat_damage.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "monarch.h"
#include "optional_choice.h"
#include "static_abilities.h"
#include "triggers.h"
#include "sagas.h"
struct G {
    static const std::vector<card>& all() { static const auto a = load_all_cards("cards.db"); return a; }
    static const std::vector<card>& deck() { static const auto d = load_deck("cards.db", "Red Green Starter"); return d; }
    Battle b = started_battle(deck());
    G() { for (auto& p : b.players) p.hand.clear(); advance_to(b, turn_step::main1); }
    static card get(const std::string& n) {
        for (const auto& c : all()) if (c.card_name == n && !c.token && !c.is_face) return c;
        for (const auto& c : all()) if (c.card_name == n) return c;
        throw std::runtime_error("no card " + n);
    }
    int field(int p, const std::string& n) {
        const int i = put_on_battlefield(b, p, get(n));
        auto& o = b.players[p].battlefield[i];
        for (auto& [k, a] : o.source->entering_counters) o.counters[k] += a;
        return o.id;
    }
    permanent* o(int id) { return find_permanent(b, id); }
    int idx(int id) { for (auto& p : b.players) for (size_t i = 0; i < p.battlefield.size(); ++i) if (p.battlefield[i].id == id) return (int)i; return -1; }
    target at(int id) { return o(id) ? target{o(id)->controller, idx(id)} : target{}; }
    int first(int p, const std::string& n) { for (auto& e : b.players[p].battlefield) if (e.source->card_name == n) return e.id; return 0; }
    int count(int p, const std::string& n) { int c = 0; for (auto& e : b.players[p].battlefield) c += e.source->card_name == n; return c; }
    void prio(int p) { if (priority_player(b) == 1 - p) pass_priority(b, 1 - p); }
    bool act(int p, int id, int ab, std::vector<target> t = {}, mana_pool m = {}, activation_payment pay = {}) {
        prio(p); if (m.total()) b.players[p].mana = m; return activate_ability(b, p, id, ab, t, pay);
    }
    bool cast(int p, const std::string& n, mana_pool m, std::vector<target> t = {}, cost_choice c = {}) {
        prio(p); const int i = put_in_hand(b, p, get(n)); b.players[p].mana = m; return play_card(b, p, i, t, c);
    }
    bool attack(std::vector<int> ids, std::vector<int> walkers = {}) {
        advance_to(b, turn_step::declare_attackers); std::vector<int> v; for (int i : ids) v.push_back(idx(i));
        return declare_attackers(b, v, walkers);
    }
    bool to_blocks() { for (int i = 0; i < 40 && b.step == turn_step::declare_attackers; ++i) { resolve_pending(b); if (!pass_pair(b)) break; } return b.step == turn_step::declare_blockers; }
    bool block_(std::vector<std::pair<int,int>> v) { std::vector<block> bl; for (auto& [x, y] : v) bl.push_back({idx(x), y}); return declare_blockers(b, bl); }
    int power(int id) { return o(id) ? current_power(b, *o(id)) : -99; }
    int tough(int id) { return o(id) ? current_toughness(b, *o(id)) : -99; }
    int cnt(int id, const char* k) { return o(id) ? o(id)->counter_count(k) : -99; }
    bool kw(int id, keyword k) { return o(id) && current_has_keyword(b, *o(id), k); }
    int life(int p) { return b.players[p].life; }
    bool in_grave(int p, const std::string& n) { for (auto& c : b.players[p].graveyard) if (c.source->card_name == n) return true; return false; }
};
template <class A, class B> void show(const std::string& what, const A& expected, const B& actual) {
    const bool ok = expected == actual; (ok ? passed : failed)++;
    std::cout << (ok ? "ok   " : "BUG  ") << what << ": expected " << expected << ", actual " << actual << "\n";
}
