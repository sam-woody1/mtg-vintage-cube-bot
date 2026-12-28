// Game actions as one line of text: the player, the action's name, then its fields as integers
// in declaration order (a list is its length followed by its items; an optional is 0, or 1
// followed by the value). Used for replays and fuzzer logs.
#include "game_actions.h"

#include <sstream>

namespace {
const char* const action_names[] = {
    "keep", "mulligan", "bottom", "advance", "replacement", "search", "trigger", "pass", "play", "tap",
    "graveyard_cast", "permitted_cast", "activate", "attack", "block", "damage", "discard", "game_event",
    "mana", "look", "hand_choice", "optional", "color", "payment", "permanent_choice", "prepared_cast",
    "copy_targets", "plot", "begin", "turn_up", "companion"};
static_assert(std::size(action_names) == std::variant_size_v<action_payload>, "a name for each action");

struct writer {
    std::ostringstream out;
    static constexpr bool reading = false;
    bool number(int& value) {
        out << ' ' << value;
        return true;
    }
};

struct reader {
    std::istringstream in;
    static constexpr bool reading = true;
    bool number(int& value) { return static_cast<bool>(in >> value); }
};

template <class A> bool io(A& a, int& value) { return a.number(value); }
template <class A> bool io(A& a, unsigned& value) {
    int raw = static_cast<int>(value);
    if (!a.number(raw) || raw < 0) return false;
    value = static_cast<unsigned>(raw);
    return true;
}
template <class A> bool io(A& a, bool& value) {
    int raw = value ? 1 : 0;
    if (!a.number(raw) || (raw != 0 && raw != 1)) return false;
    value = raw == 1;
    return true;
}
template <class A> bool io(A& a, std::size_t& value) {
    int raw = static_cast<int>(value);
    if (!a.number(raw) || raw < 0) return false;
    value = static_cast<std::size_t>(raw);
    return true;
}
template <class A, class T> bool io(A& a, std::vector<T>& items) {
    int count = static_cast<int>(items.size());
    if (!a.number(count) || count < 0 || count > 10000) return false;
    items.resize(static_cast<std::size_t>(count));
    for (auto& item : items)
        if (!io(a, item)) return false;
    return true;
}
template <class A> bool io(A& a, std::vector<bool>& items) {
    int count = static_cast<int>(items.size());
    if (!a.number(count) || count < 0 || count > 10000) return false;
    items.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < items.size(); ++i) {
        bool item = items[i];
        if (!io(a, item)) return false;
        items[i] = item;
    }
    return true;
}
template <class A, class T> bool io(A& a, std::optional<T>& value) {
    bool present = value.has_value();
    if (!io(a, present)) return false;
    if (!present) {
        value.reset();
        return true;
    }
    if (!value) value.emplace();
    return io(a, *value);
}
template <class A, class... T> bool all(A& a, T&... fields) { return (io(a, fields) && ...); }

template <class A> bool io(A& a, target& t) {
    return all(a, t.player_index, t.permanent_index, t.stack_id, t.graveyard_id, t.exile_id, t.permanent_id);
}
template <class A> bool io(A& a, mana_pool& p) { return all(a, p.white, p.blue, p.black, p.red, p.green, p.colorless); }
template <class A> bool io(A& a, cost_choice& c);
template <class A> bool io(A& a, mana_step& s) {
    return all(a, s.object_id, s.ability_index, s.option, s.choice, s.allocation, s.answers);
}
template <class A> bool io(A& a, cost_choice& c) {
    // One number for all: 0, 1 (graveyard_play), 1 more than graveyard_source, or minus counter_kind.
    int from_graveyard = c.counter_kind > 0 ? -c.counter_kind : c.graveyard_source > 0 ? c.graveyard_source + 1 : c.graveyard_play ? 1 : 0;
    // Likewise kicked, and 2 more if the mana abilities used while paying follow.
    int kicked = (c.kicked ? 1 : 0) + (c.mana.empty() ? 0 : 2);
    const bool good = all(a, c.x, c.hybrid, c.phyrexian_life, c.sacrifice_ids, c.discard_ids, c.exile_ids, c.option, kicked,
               c.pitch_ids, c.return_ids, c.modes, c.tap_ids, c.adventure, c.back_face, c.additional_choice,
               c.delve_ids, c.buyback, c.division, c.replicate, from_graveyard, c.splice_ids);
    if (!good || kicked < 0 || kicked > 3) return false;
    c.kicked = (kicked & 1) != 0;
    if ((kicked & 2) != 0 && !io(a, c.mana)) return false;
    c.counter_kind = from_graveyard < 0 ? -from_graveyard : 0;
    c.graveyard_play = from_graveyard == 1;
    c.graveyard_source = from_graveyard > 1 ? from_graveyard - 1 : 0;
    return true;
}
template <class A> bool io(A& a, activation_payment& p) { return all(a, p.mana, p.choice); }
template <class A> bool io(A& a, library_look_choice& c) { return all(a, c.top, c.bottom, c.graveyard, c.hand, c.shuffle); }
template <class A> bool io(A& a, block_choice& c) { return all(a, c.blocker_id, c.attacker_id); }
template <class A> bool io(A& a, blocker_damage& d) { return all(a, d.blocker_id, d.damage); }
template <class A> bool io(A& a, combat_damage_assignment& d) { return all(a, d.attacker_id, d.blockers, d.to_defender); }

template <class A> bool io(A&, keep_action&) { return true; }
template <class A> bool io(A&, mulligan_action&) { return true; }
template <class A> bool io(A& a, bottom_action& x) { return all(a, x.object_ids); }
template <class A> bool io(A& a, turn_up_action& x) { return all(a, x.object_id, x.allocation, x.choice); }
template <class A> bool io(A& a, begin_action& x) { return all(a, x.object_id, x.exile_id); }
template <class A> bool io(A&, advance_action&) { return true; }
template <class A> bool io(A& a, replacement_action& x) { return all(a, x.request_id, x.choice); }
template <class A> bool io(A& a, search_action& x) { return all(a, x.request_id, x.object_id); }
template <class A> bool io(A& a, trigger_action& x) {
    return all(a, x.pending_index, x.targets, x.division, x.modes);
}
template <class A> bool io(A&, pass_action&) { return true; }
template <class A> bool io(A& a, play_action& x) { return all(a, x.object_id, x.targets, x.choice, x.allocation); }
template <class A> bool io(A& a, tap_action& x) { return all(a, x.object_id); }
template <class A> bool io(A& a, graveyard_cast_action& x) { return all(a, x.object_id, x.targets, x.allocation, x.choice); }
template <class A> bool io(A& a, permitted_cast_action& x) {
    return all(a, x.object_id, x.permission_id, x.targets, x.allocation, x.choice);
}
template <class A> bool io(A& a, activate_action& x) { return all(a, x.object_id, x.ability_index, x.targets, x.payment); }
template <class A> bool io(A& a, attack_action& x) { return all(a, x.attacker_ids, x.planeswalker_ids); }
template <class A> bool io(A& a, block_action& x) { return all(a, x.blocks); }
template <class A> bool io(A& a, damage_action& x) { return all(a, x.assignments); }
template <class A> bool io(A& a, discard_action& x) { return all(a, x.object_ids); }
template <class A> bool io(A& a, game_event_action& x) { return all(a, x.request_id, x.choice, x.distribution); }
template <class A> bool io(A& a, mana_action& x) {
    return all(a, x.object_id, x.ability_index, x.option, x.allocation, x.choice);
}
template <class A> bool io(A& a, look_action& x) { return all(a, x.request_id, x.choice); }
template <class A> bool io(A& a, hand_choice_action& x) { return all(a, x.request_id, x.object_ids); }
template <class A> bool io(A& a, optional_action& x) { return all(a, x.request_id, x.accept); }
template <class A> bool io(A& a, color_action& x) { return all(a, x.request_id, x.color); }
template <class A> bool io(A& a, payment_action& x) { return all(a, x.request_id, x.pay); }
template <class A> bool io(A& a, permanent_choice_action& x) { return all(a, x.request_id, x.object_ids); }
template <class A> bool io(A& a, prepared_cast_action& x) { return all(a, x.object_id, x.targets, x.allocation, x.choice); }
template <class A> bool io(A& a, copy_action& x) { return all(a, x.request_id, x.targets); }
template <class A> bool io(A& a, plot_action& x) { return all(a, x.object_id, x.allocation); }
template <class A> bool io(A& a, companion_action& x) { return all(a, x.allocation); }

// Default-constructs the alternative with this index.
template <std::size_t... I>
action_payload payload_at(std::size_t index, std::index_sequence<I...>) {
    action_payload result;
    ((index == I ? (result.emplace<I>(), true) : false) || ...);
    return result;
}
}

std::string format_game_action(const game_action& action) {
    writer w;
    w.out << action.player << ' ' << action_names[action.payload.index()];
    auto payload = action.payload;
    std::visit([&](auto& each) { io(w, each); }, payload);
    return w.out.str();
}

std::optional<game_action> parse_game_action(const std::string& text) {
    reader r{std::istringstream{text}};
    game_action action{};
    std::string name;
    if (!(r.in >> action.player >> name)) return std::nullopt;
    const auto found = std::find(std::begin(action_names), std::end(action_names), name);
    if (found == std::end(action_names)) return std::nullopt;
    action.payload = payload_at(static_cast<std::size_t>(found - std::begin(action_names)),
                                std::make_index_sequence<std::variant_size_v<action_payload>>{});
    if (!std::visit([&](auto& each) { return io(r, each); }, action.payload)) return std::nullopt;
    std::string rest;
    if (r.in >> rest) return std::nullopt;   // trailing text
    return action;
}
