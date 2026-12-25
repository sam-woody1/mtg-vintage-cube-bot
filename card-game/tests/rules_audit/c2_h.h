#include "abilities.h"
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"
#include <algorithm>
#include <deque>
#include <functional>
inline target pl(int p) { target t; t.player_index = p; return t; }
inline target at(int id) { target t; t.permanent_id = id; return t; }
inline target gy(int id) { target t; t.graveyard_id = id; return t; }
inline target onstack(int id) { target t; t.stack_id = id; return t; }
inline mana_pool lots() { return pool_of(20, 20, 20, 20, 20, 20); }
struct G : game_fixture {
    using game_fixture::game_fixture;
    std::deque<target> want;      // wanted trigger targets, in order
    bool accept = true, pay = false;
    std::function<bool(const game_action&)> prefer;   // first matching legal action is taken
    bool trace = false;
    bool same(const target& a, const target& w) {
        if (w.graveyard_id) return a.graveyard_id == w.graveyard_id;
        if (w.stack_id) return a.stack_id == w.stack_id;
        if (w.permanent_id) {
            if (a.permanent_id) return a.permanent_id == w.permanent_id;
            return a.player_index >= 0 && a.permanent_index >= 0 && b.players[a.player_index].battlefield[a.permanent_index].id == w.permanent_id;
        }
        return a.player_index == w.player_index && a.permanent_index < 0 && !a.permanent_id && !a.graveyard_id && !a.stack_id;
    }
    // One automatic step. False if at a priority decision with an empty stack or other non-resolution decision.
    bool tick() {
        const auto d = current_decision(b);
        if (d.kind == decision_kind::finished) return false;
        if (d.kind == decision_kind::priority) {
            if (b.priority.stack.empty()) return false;
            return apply_game_action(b, {d.player, pass_action{}});
        }
        if (d.kind == decision_kind::attackers || d.kind == decision_kind::blockers || d.kind == decision_kind::discard ||
            d.kind == decision_kind::advance || d.kind == decision_kind::opening_hand) return false;
        const auto acts = legal_game_actions(b);
        if (acts.empty()) { std::cout << "   (no legal actions, kind " << int(d.kind) << ")\n"; return false; }
        const game_action* pick = nullptr;
        if (prefer) for (const auto& a : acts) if (prefer(a)) { pick = &a; break; }
        if (!pick) for (const auto& a : acts) {
            if (auto* o = std::get_if<optional_action>(&a.payload)) { if (o->accept == accept) { pick = &a; break; } }
            else if (auto* o = std::get_if<payment_action>(&a.payload)) { if (o->pay == pay) { pick = &a; break; } }
            else if (auto* o = std::get_if<search_action>(&a.payload)) { if (o->object_id) { pick = &a; break; } }
            else if (auto* o = std::get_if<trigger_action>(&a.payload)) {
                if (!want.empty() && !o->targets.empty() && same(o->targets[0], want.front())) { pick = &a; want.pop_front(); break; }
            }
        }
        if (!pick) {   // most picks
            pick = &acts.front();
            for (const auto& a : acts)
                if (auto* o = std::get_if<hand_choice_action>(&a.payload))
                    if (o->object_ids.size() > std::get<hand_choice_action>(pick->payload).object_ids.size()) pick = &a;
        }
        if (trace) std::cout << "   [" << d.player << "] " << format_game_action(*pick) << "\n";
        const game_action chosen = *pick;
        return apply_game_action(b, chosen);
    }
    void drive() { for (int i = 0; i < 300 && tick(); ++i) {} }
    bool play(int player, const std::string& name, std::vector<target> t = {}, cost_choice c = {}) {
        const int i = put_in_hand(b, player, get(name));
        return cast_id(player, b.players[player].hand[i].id, t, c);
    }
    bool cast_id(int player, int id, std::vector<target> t = {}, cost_choice c = {}) {
        b.players[player].mana = lots();
        if (priority_player(b) == 1 - player) pass_priority(b, 1 - player);
        const bool ok = apply_game_action(b, {player, play_action{id, t, c}});
        return ok;
    }
    bool act(int player, int source, int index, std::vector<target> t = {}, activation_payment p = {}) {
        b.players[player].mana = lots();
        if (priority_player(b) == 1 - player) pass_priority(b, 1 - player);
        return apply_game_action(b, {player, activate_action{source, index, t, p}});
    }
    int life(int p) const { return b.players[p].life; }
    int hand(int p) const { return int(b.players[p].hand.size()); }
    void empty_hands() { b.players[0].hand.clear(); b.players[1].hand.clear(); }
    int lib(int p, const std::string& n) { return put_on_library_top(b, p, get(n)); }
    int grave(int p, const std::string& n) { return add_to_graveyard(b, p, get(n)); }
    bool in_hand(int p, const std::string& n) const { for (auto& c : b.players[p].hand) if (c.source->card_name == n) return true; return false; }
    int in_grave(int p, const std::string& n) const { int k = 0; for (auto& c : b.players[p].graveyard) k += c.source->card_name == n; return k; }
    int in_exile(const std::string& n) const { for (auto& c : b.exile) if (c.source->card_name == n) return c.id; return 0; }
    int power(int id) const { auto* o = find_permanent(b, id); return o ? current_power(b, *o) : -100; }
    int tough(int id) const { auto* o = find_permanent(b, id); return o ? current_toughness(b, *o) : -100; }
    // Goes on (passing, no attacks unless given) to a step.
    void to(turn_step s) { for (int i = 0; i < 200 && b.step != s && b.step != turn_step::game_over; ++i) {
        if (!tick()) advance_one_plain(); } }
    void advance_one_plain() {
        if (b.step == turn_step::declare_attackers && !b.combat_declared) { declare_attackers(b, required_attackers(b, b.active_player)); return; }
        if (b.step == turn_step::declare_blockers && !b.combat_declared) { declare_blockers(b, {}); return; }
        const auto d = current_decision(b);
        if (d.kind == decision_kind::discard) { const auto acts = legal_game_actions(b); apply_game_action(b, acts.front()); return; }
        if (!pass_pair(b)) advance_step(b);
    }
    bool attack(std::vector<int> ids) { to(turn_step::declare_attackers); return apply_game_action(b, {b.active_player, attack_action{ids}}); }
    void combat_done() { drive(); to(turn_step::declare_blockers); if (!b.combat_declared) declare_blockers(b, {}); drive(); to(turn_step::combat_damage); drive(); }
};
#define EXPECT(what, expr, want_) do { const auto got_ = (expr); const bool ok_ = got_ == (want_); (ok_ ? passed : failed)++; \
    std::cout << (ok_ ? "ok   " : "DIFF ") << what << ": expected " << (want_) << ", got " << got_ << "\n"; } while (0)
#define PROBE_MAIN void probe() { const auto all = load_all_cards("cards.db"); const auto deck = load_deck("cards.db", "Red Green Starter"); std::cout << std::boolalpha; run(deck, all); std::cout << passed << " ok, " << failed << " differ\n"; }
