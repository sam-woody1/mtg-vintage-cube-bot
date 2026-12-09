#include "zones.h"
#include "battle.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

template<class Entries>
std::optional<zone_location> find_in(const Entries& entries, int id, zone area, int player = -1) {
    const auto found = std::find_if(entries.begin(), entries.end(),
                                   [id](const auto& entry) { return entry.id == id; });
    if (found == entries.end()) return std::nullopt;
    return zone_location{area, player, static_cast<std::size_t>(found - entries.begin())};
}

template<class Entries>
auto extract(Entries& entries, std::size_t index) {
    auto value = std::move(entries[index]);
    entries.erase(entries.begin() + index);
    return value;
}

card_instance remove_card(Battle& b, zone_location location) {
    const auto index = location.index;
    if (location.area == zone::exile) return extract(b.exile, index);
    if (location.area == zone::stack) {
        auto spell = extract(b.priority.stack, index);
        return {std::move(spell.source), spell.id, *spell.physical_card};
    }
    auto& player = b.players[location.player];
    switch (location.area) {
        case zone::library: return extract(player.library, index);
        case zone::hand: return extract(player.hand, index);
        case zone::battlefield: return extract(player.battlefield, index);
        case zone::graveyard: return extract(player.graveyard, index);
        default: break;
    }
    throw std::logic_error("Invalid source zone");
}

const card& definition_at(const Battle& b, zone_location location) {
    const auto index = location.index;
    if (location.area == zone::exile) return b.exile[index].source;
    if (location.area == zone::stack) return b.priority.stack[index].source;
    const auto& player = b.players[location.player];
    switch (location.area) {
        case zone::library: return player.library[index].source;
        case zone::hand: return player.hand[index].source;
        case zone::battlefield: return player.battlefield[index].source;
        case zone::graveyard: return player.graveyard[index].source;
        default: break;
    }
    throw std::logic_error("Invalid source zone");
}

int move(Battle& b, zone_location from, zone_destination to, std::vector<stack_target> targets = {},
         bool exile_on_leave_stack = false) {
    card_instance object = remove_card(b, from);
    const int new_id = b.next_object_id++;
    object.id = new_id;
    auto& owner = b.players[object.identity.owner];
    const int controller = to.controller == -1 ? object.identity.owner : to.controller;
    switch (to.area) {
        case zone::library:
            if (to.library_bottom) owner.library.insert(owner.library.begin(), std::move(object));
            else owner.library.push_back(std::move(object));
            break;
        case zone::hand: owner.hand.push_back(std::move(object)); break;
        case zone::graveyard:
            owner.graveyard.push_back(std::move(object));
            if (from.area == zone::battlefield && owner.graveyard.back().source.has_type(card_type::creature))
                engine_detail::collect_trigger(b, from.player, owner.graveyard.back().source, effect_event::dies);
            break;
        case zone::exile: b.exile.push_back(std::move(object)); break;
        case zone::battlefield: {
            permanent incoming{std::move(object), controller};
            incoming.tapped = to.enters_tapped;
            auto& field = b.players[controller].battlefield;
            field.push_back(std::move(incoming));
            const auto& entered = field.back();
            engine_detail::collect_trigger(b, controller, entered.source, effect_event::enters);
            if (entered.tapped)
                engine_detail::collect_trigger(b, controller, entered.source, effect_event::enters_tapped);
            break;
        }
        case zone::stack:
            b.priority.stack.push_back({stack_entry_kind::spell, controller, std::move(object.source),
                                        effect_event::cast, std::move(targets), 1, new_id,
                                        object.identity, exile_on_leave_stack});
            break;
    }
    return new_id;
}
}

card_instance engine_detail::make_card_instance(Battle& b, int owner, card source) {
    if (!valid_player(owner)) throw std::invalid_argument("Invalid card owner");
    return {std::move(source), b.next_object_id++, {b.next_card_id++, owner}};
}

std::optional<zone_location> engine_detail::locate_card(const Battle& b, int object_id) {
    if (object_id <= 0) return std::nullopt;
    const auto stack = find_in(b.priority.stack, object_id, zone::stack);
    if (stack && b.priority.stack[stack->index].physical_card) return stack;
    for (int player = 0; player < 2; ++player) {
        const auto& state = b.players[player];
        if (auto found = find_in(state.battlefield, object_id, zone::battlefield, player)) return found;
        if (auto found = find_in(state.hand, object_id, zone::hand, player)) return found;
        if (auto found = find_in(state.graveyard, object_id, zone::graveyard, player)) return found;
        if (auto found = find_in(state.library, object_id, zone::library, player)) return found;
    }
    return find_in(b.exile, object_id, zone::exile);
}

std::optional<int> engine_detail::move_card(Battle& b, int object_id, zone_destination destination) {
    if (b.step == turn_step::game_over || destination.area == zone::stack) return std::nullopt;
    if (destination.area != zone::battlefield &&
        (destination.controller != -1 || destination.enters_tapped)) return std::nullopt;
    if (destination.controller != -1 && !valid_player(destination.controller)) return std::nullopt;
    const auto from = locate_card(b, object_id);
    if (!from || from->area == destination.area) return std::nullopt;
    if (destination.area == zone::battlefield) {
        const auto& source = definition_at(b, *from);
        if (std::none_of(source.types.begin(), source.types.end(), is_battlefield_type)) return std::nullopt;
    }
    if (from->area == zone::stack && b.priority.stack[from->index].exile_on_leave_stack)
        destination = {zone::exile};
    return move(b, *from, destination);
}

bool engine_detail::move_spell_to_stack(Battle& b, zone_location from, std::vector<stack_target> targets,
                                        bool exile_on_leave_stack) {
    if (b.step == turn_step::game_over || !valid_player(from.player) ||
        (from.area != zone::hand && from.area != zone::graveyard)) return false;
    const auto& player = b.players[from.player];
    const auto& cards = from.area == zone::hand ? player.hand : player.graveyard;
    if (from.index >= cards.size()) return false;
    move(b, from, {zone::stack, from.player}, std::move(targets), exile_on_leave_stack);
    return true;
}

bool engine_detail::draw_card(Battle& b, int player) {
    if (!valid_player(player) || b.step == turn_step::game_over) return false;
    const auto& library = b.players[player].library;
    if (library.empty()) {
        b.players[player].drew_from_empty = true;
        return false;
    }
    move(b, {zone::library, player, library.size() - 1}, {zone::hand});
    return true;
}

void engine_detail::shuffle_library(Battle& b, int player) {
    auto& library = b.players[player].library;
    std::shuffle(library.begin(), library.end(), b.rng);
}

bool engine_detail::change_control(Battle& b, int permanent_id, int controller) {
    if (b.step == turn_step::game_over || !valid_player(controller)) return false;
    const auto from = locate_card(b, permanent_id);
    if (!from || from->area != zone::battlefield || from->player == controller) return false;
    auto object = extract(b.players[from->player].battlefield, from->index);
    object.controller = controller;
    object.summoning_sick = true;
    object.attacking = false;
    object.blocked = false;
    object.blocking_id = -1;
    b.players[controller].battlefield.push_back(std::move(object));
    return true;
}
