#include "test_support.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "effects.h"
#include "event_choice.h"
#include <deque>
inline int bugs = 0, oks = 0;
inline void expect(bool ok, const std::string& what, const std::string& actual = "") {
    (ok ? oks : bugs)++;
    std::cout << (ok ? "  ok    " : "  WRONG ") << what << (actual.empty() ? "" : "   [actual: " + actual + "]") << "\n";
}
inline mana_pool lots() { return pool_of(20, 20, 20, 20, 20, 20); }
inline target P(int id) { target t; t.permanent_id = id; return t; }
inline target PL(int p) { return target{p}; }
inline target G(int id) { target t; t.graveyard_id = id; return t; }
inline target S(int id) { target t; t.stack_id = id; return t; }
struct R : game_fixture {
    using game_fixture::game_fixture;
    std::deque<std::vector<target>> tq;   // targets for triggers put on the stack
    bool accept = true;
    bool verbose = false;
    int look_kind = 0;
    int repl = 0;
    void clear_hands() { b.players[0].hand.clear(); b.players[1].hand.clear(); }
    bool step1() {   // one decision. false when it's a priority with an empty stack / other stop
        const auto d = current_decision(b);
        if (d.kind == decision_kind::finished) return false;
        if (d.kind == decision_kind::trigger) {
            if (!tq.empty() && apply_game_action(b, {d.player, trigger_action{0, tq.front()}})) { tq.pop_front(); return true; }
        }
        if (d.kind == decision_kind::priority) {
            if (b.priority.stack.empty()) return false;
            return apply_game_action(b, {d.player, pass_action{}});
        }
        if (d.kind == decision_kind::advance || d.kind == decision_kind::attackers || d.kind == decision_kind::blockers ||
            d.kind == decision_kind::discard) return false;
        const auto all_actions = legal_game_actions(b);
        if (all_actions.empty()) return false;
        if (d.kind == decision_kind::optional_choice) {
            for (const auto& a : all_actions)
                if (auto* o = std::get_if<optional_action>(&a.payload); o && o->accept == accept) return apply_game_action(b, a);
        }
        if (verbose) for (const auto& a : all_actions) std::cout << "    ? " << format_game_action(a) << "\n";
        if (d.kind == decision_kind::replacement && repl < (int)all_actions.size()) return apply_game_action(b, all_actions[repl]);
        if (d.kind == decision_kind::hand_choice) return apply_game_action(b, all_actions.back());
        if (const auto event = event_choice_for(b, d.player); event && event->kind == event_choice_kind::exiled_card)
            for (const auto& a : all_actions)   // a card, not "no more" (0)
                if (auto* o = std::get_if<game_event_action>(&a.payload); o && event->options[static_cast<std::size_t>(o->choice)].source_id != 0)
                    return apply_game_action(b, a);
        // prefer an action that finds something for searches
        for (const auto& a : all_actions)
            if (auto* s = std::get_if<search_action>(&a.payload); s && s->object_id) return apply_game_action(b, a);
        return apply_game_action(b, all_actions.front());
    }
    void settle() { for (int i = 0; i < 300 && step1(); ++i) {} }
    // hand card cast by `player` (gives priority to them if needed)
    int put(int player, const std::string& name) { return b.players[player].hand[put_in_hand(b, player, get(name))].id; }
    bool play(int player, const std::string& name, std::vector<target> t = {}, cost_choice c = {}) {
        const int id = put(player, name);
        b.players[player].mana = lots();
        if (current_decision(b).player == 1 - player) apply_game_action(b, {1 - player, pass_action{}});
        const bool ok = apply_game_action(b, {player, play_action{id, std::move(t), c}});
        if (!ok) std::cout << "  !! could not play " << name << "\n";
        return ok;
    }
    bool cast_all(int player, const std::string& name, std::vector<target> t = {}, cost_choice c = {}) {
        if (!play(player, name, std::move(t), c)) return false;
        settle();
        return true;
    }
    bool activate(int player, int id, int index, std::vector<target> t = {}, cost_choice c = {}) {
        b.players[player].mana = lots();
        if (current_decision(b).player == 1 - player) apply_game_action(b, {1 - player, pass_action{}});
        activation_payment pay; pay.choice = c;
        const bool ok = apply_game_action(b, {player, activate_action{id, index, std::move(t), pay}});
        if (!ok) std::cout << "  !! could not activate " << id << " #" << index << "\n";
        return ok;
    }
    bool act(int player, int id, int index, std::vector<target> t = {}, cost_choice c = {}) {
        if (!activate(player, id, index, std::move(t), c)) return false;
        settle(); return true;
    }
    permanent_characteristics now(int id) { const auto* p = find_permanent(b, id); return p ? current_characteristics(b, *p) : permanent_characteristics{}; }
    std::string pt(int id) { if (!find_permanent(b, id)) return "gone"; auto s = now(id).stats; return std::to_string(s.power) + "/" + std::to_string(s.toughness); }
    bool kw(int id, keyword k) { return now(id).has_keyword(k); }
    int loyalty(int id, int n) { auto* p = find_permanent(b, id); if (p) p->counters["loyalty"] = n; return id; }
    int walker(int player, const std::string& name, int n = 6) { return loyalty(field(player, name), n); }
    int in_gy(int player, const std::string& name) { int c = 0; for (auto& x : b.players[player].graveyard) c += x.source->card_name == name; return c; }
    int in_ex(const std::string& name) { int c = 0; for (auto& x : b.exile) c += x.source->card_name == name; return c; }
    int in_hand(int player, const std::string& name) { int c = 0; for (auto& x : b.players[player].hand) c += x.source->card_name == name; return c; }
    void dump(int player) { std::cout << "    field" << player << ":"; for (auto& x : b.players[player].battlefield) std::cout << " " << x.source->card_name << "#" << x.id << "(" << pt(x.id) << (x.tapped ? ",T" : "") << ")"; std::cout << "\n"; }
    void to(turn_step s) { advance_to(b, s); }
};
#define DONE std::cout << oks << " ok, " << bugs << " wrong\n"
#define SETUP std::cout << std::unitbuf; const auto all = load_all_cards("cards.db"); const auto deck = load_deck("cards.db", "Red Green Starter");
// r3 extras
struct Q : R {
    using R::R;
    bool A(int p, action_payload x) { return apply_game_action(b, {p, std::move(x)}); }
    bool L(int p, action_payload x) const { return is_legal_game_action(b, {p, std::move(x)}); }
    std::string kind() const { static const char* n[] = {"finished","opening_hand","advance","replacement","library_search","library_look","trigger","priority","attackers","blockers","combat_damage","discard","game_event","hand_choice","optional_choice","color_choice","mana_payment","permanent_choice","copy_targets"}; const auto d = current_decision(b); return std::string(n[(int)d.kind]) + "/" + std::to_string(d.player); }
    void show(const std::string& what) { std::cout << "    [" << what << "] " << kind() << " stack=" << b.priority.stack.size() << " pending=" << b.priority.pending.size() << " life " << b.players[0].life << "/" << b.players[1].life << " hands " << b.players[0].hand.size() << "/" << b.players[1].hand.size() << "\n"; }
    void list() { for (const auto& a : legal_game_actions(b)) std::cout << "    ? " << format_game_action(a) << "\n"; }
    void stack() { for (auto& e : b.priority.stack) std::cout << "    stack: " << e.source->card_name << " #" << e.id << " by " << e.controller << "\n"; }
    int top() { return b.priority.stack.empty() ? 0 : b.priority.stack.back().id; }
    void prio(int p) { if (current_decision(b).player == 1 - p) A(1 - p, pass_action{}); }
    int hid(int p, const std::string& n) { for (auto& x : b.players[p].hand) if (x.source->card_name == n) return x.id; return 0; }
    int gid(int p, const std::string& n) { for (auto& x : b.players[p].graveyard) if (x.source->card_name == n) return x.id; return 0; }
    int eid(const std::string& n) { for (auto& x : b.exile) if (x.source->card_name == n) return x.id; return 0; }
    int find(int p, const std::string& n) { return first(p, n); }
};
inline std::string S_(int n) { return std::to_string(n); }
template <class F> void run(const char* name, F f) { std::cout << "== " << name << "\n"; try { f(); } catch (const std::exception& e) { std::cout << "  EXC " << e.what() << "\n"; } }
