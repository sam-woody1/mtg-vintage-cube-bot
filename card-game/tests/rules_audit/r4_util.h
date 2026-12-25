#include "test_support.h"
#include "zone_replacements.h"
#include "mana_abilities.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "effects.h"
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
    std::vector<std::string> want;   // replacement options to pick, by description, in order
    void clear_hands() { b.players[0].hand.clear(); b.players[1].hand.clear(); }
    bool step1() {   // one decision. false when it's a priority with an empty stack / other stop
        const auto d = current_decision(b);
        if (d.kind == decision_kind::finished) return false;
        if (d.kind == decision_kind::trigger) {
            if (!tq.empty() && apply_game_action(b, {d.player, trigger_action{0, tq.front()}})) { tq.pop_front(); return true; }
            if (!tq.empty() && !tq.front().empty()) {
                const target w = tq.front().front();
                for (const auto& a : legal_game_actions(b)) if (auto* t = std::get_if<trigger_action>(&a.payload)) for (const auto& x : t->targets)
                    if ((w.permanent_id && x.permanent_id == w.permanent_id) || (w.stack_id && x.stack_id == w.stack_id) || (w.graveyard_id && x.graveyard_id == w.graveyard_id)) { tq.pop_front(); return apply_game_action(b, a); }
            }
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
        if (d.kind == decision_kind::replacement) {
            const auto c = zone_choice_for(b, d.player);
            if (c) {
                const int off = c->kind == zone_choice_kind::copy || c->kind == zone_choice_kind::discard_land ? 1 : 0;
                if (verbose || !want.empty()) { std::cout << "    options for " << c->moving_card_name << " (kind " << int(c->kind) << "):"; for (auto& o : c->options) std::cout << " [" << o.source_name << "]"; std::cout << "\n"; }
                if (!want.empty()) for (std::size_t i = 0; i < c->options.size(); ++i) if (c->options[i].source_name.find(want.front()) != std::string::npos) {
                    want.erase(want.begin()); return choose_zone_replacement(b, d.player, c->id, int(i) + off); }
            }
        }
        if (accept && (d.kind == decision_kind::hand_choice || d.kind == decision_kind::permanent_choice)) {
            const game_action* best = &all_actions.front(); std::size_t size = 0;
            for (const auto& a : all_actions) {
                std::size_t n = 0;
                if (auto* h = std::get_if<hand_choice_action>(&a.payload)) n = h->object_ids.size();
                if (auto* h = std::get_if<permanent_choice_action>(&a.payload)) n = h->object_ids.size();
                if (n > size) { best = &a; size = n; }
            }
            return apply_game_action(b, *best);
        }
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
