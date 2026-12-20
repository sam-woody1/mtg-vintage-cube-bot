FILES = {
'casting_permissions.h': [
("""namespace engine_detail {
void revoke_cast_permissions(Battle& b, int object_id);""","""// Answers a "you may cast that card" (optional_choice_request::cast_object_id) by casting it as
// part of the resolving ability (rule 608.2g): no timing restriction applies, the spell goes on
// the stack and the ability carries on. While it is asked the player may activate mana abilities.
bool cast_during_resolution(Battle& b, int player, int object_id, const std::vector<target>& targets = {},
                            const std::optional<mana_pool>& allocation = std::nullopt, int permission_id = 0,
                            const cost_choice& choice = {});

namespace engine_detail {
void revoke_cast_permissions(Battle& b, int object_id);"""),
],
'triggers.cpp': [
("""    if (ability.condition.replicated && (!own_spell || own_spell->replicate == 0)) return;
""","""    if (ability.condition.replicated && (!own_spell || own_spell->replicate == 0)) return;
    // "A spell that targets one or more permanents": the ones it targets as it is cast.
    std::vector<int> targeted;
    if (ability.targets_permanent) {
        if (const stack_entry* spell = event.copy ? nullptr : engine_detail::find_spell(b, event.object_id))
            for (const auto& each : spell->targets)
                if (each.permanent_id > 0 &&
                    std::find(targeted.begin(), targeted.end(), each.permanent_id) == targeted.end())
                    targeted.push_back(each.permanent_id);
        if (targeted.empty()) return;
    }
    // A Class (rule 716): "when this Class becomes level N", or an ability it has from level N on.
    if (ability.class_level > 0) {
        const permanent* object = find_permanent(b, source_id);
        if (ability.condition.event == trigger_event::becomes_level ? event.amount != ability.class_level
                                                                    : !object || object->class_level < ability.class_level)
            return;
    }
"""),
("""    entry.event_amount = event.amount;
""","""    entry.event_amount = event.amount;
    entry.event_permanents = std::move(targeted);
"""),
("""trigger_zone engine_detail::trigger_zone_of(zone area) {""","""void engine_detail::player_gains_life(Battle& b, int player, int amount) {
    if (player < 0 || player > 1 || amount <= 0) return;
    gain_life(b.players[player], amount);
    game_event gained{trigger_event::gains_life, 0, player};
    gained.amount = amount;
    raise_event(b, gained);
}

trigger_zone engine_detail::trigger_zone_of(zone area) {"""),
],
'damage.cpp': [
("""            gain_life(b.players[gainer], hit.amount);""","""            engine_detail::player_gains_life(b, gainer, hit.amount);"""),
],
'draws.cpp': [
("""            gain_life(b.players[player], candidate.rule.amount);""","""            engine_detail::player_gains_life(b, player, candidate.rule.amount);"""),
],
'stack.cpp': [
("""        if (order_choice || !targets_needed(first.source, first.event, first.ability_index).empty()) return;
""","""        if (order_choice || !targets_needed(first.source, first.event, first.ability_index).empty() ||
            engine_detail::is_modal_trigger(first))
            return;
"""),
("""bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets, const std::vector<int>& division) {
    if (player < 0 || trigger_choice_player(b) != player) return false;
    auto& pending = b.priority.pending;
    if (pending_index >= pending.size() || pending[pending_index].controller != player) return false;
    auto& entry = pending[pending_index];
    auto captured = capture_targets(b, targets_needed(entry.source, entry.event, entry.ability_index,
                                                      entry.source_object_id, {}, division.size()),
                                    targets, entry.controller);
    // A divided amount is divided as the trigger is put on the stack (rule 603.3d).
    if (!captured || !division_fits(entry.source, entry.event, entry.ability_index, {}, entry.x, division, *captured))
        return false;
    entry.division = division;
""","""bool engine_detail::is_modal_trigger(const stack_entry& entry) {
    const auto& rows = entry.source->effects;
    return entry.kind == stack_entry_kind::trigger && entry.source->modes &&
           std::any_of(rows.begin(), rows.end(), [&](const effect& row) {
               return row.mode > 0 && row.event == entry.event && row.ability_index == entry.ability_index;
           });
}

bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets, const std::vector<int>& division,
                    const std::vector<int>& modes) {
    if (player < 0 || trigger_choice_player(b) != player) return false;
    auto& pending = b.priority.pending;
    if (pending_index >= pending.size() || pending[pending_index].controller != player) return false;
    auto& entry = pending[pending_index];
    // A modal ability's modes are chosen as it is put on the stack (rule 603.3c).
    std::optional<std::vector<int>> chosen = std::vector<int>{};
    if (engine_detail::is_modal_trigger(entry)) chosen = chosen_modes(entry.source, modes);
    else if (!modes.empty()) return false;
    if (!chosen) return false;
    auto captured = capture_targets(b, targets_needed(entry.source, entry.event, entry.ability_index,
                                                      entry.source_object_id, *chosen, division.size()),
                                    targets, entry.controller);
    // A divided amount is divided as the trigger is put on the stack (rule 603.3d).
    if (!captured ||
        !division_fits(entry.source, entry.event, entry.ability_index, *chosen, entry.x, division, *captured))
        return false;
    entry.division = division;
    entry.modes = *chosen;
"""),
],
'stack.h': [
("""namespace engine_detail {
// Puts an ability on the stack; each permanent it targets becomes a target (ward).""","""namespace engine_detail {
// A triggered ability with modes ("choose one —"): its controller chooses them (choose_trigger).
bool is_modal_trigger(const stack_entry& entry);
// Puts an ability on the stack; each permanent it targets becomes a target (ward)."""),
],
'effects.h': [
("""// The indexes of c's effects an ability or spell carries out, in order.""","""// A modal spell's or ability's chosen modes in printed order (rule 700.2), or nothing if the
// choice isn't allowed. A card that isn't modal chooses none.
std::optional<std::vector<int>> chosen_modes(const card& definition, const std::vector<int>& picked);
// The indexes of c's effects an ability or spell carries out, in order."""),
],
'targets.cpp': [
("""std::vector<std::size_t> instruction_order(const card& c, effect_event event, int ability_index,""",
"""std::optional<std::vector<int>> chosen_modes(const card& definition, const std::vector<int>& picked) {
    if (!definition.modes) {
        if (!picked.empty()) return std::nullopt;
        return std::vector<int>{};
    }
    const auto& rule = *definition.modes;
    auto modes = picked;
    const int chosen = static_cast<int>(modes.size());
    if (chosen < rule.choose_min || chosen > rule.choose_max) return std::nullopt;
    std::sort(modes.begin(), modes.end());
    for (std::size_t i = 0; i < modes.size(); ++i) {
        if (modes[i] < 1 || modes[i] > rule.count) return std::nullopt;
        if (!rule.repeatable && i > 0 && modes[i] == modes[i - 1]) return std::nullopt;
    }
    return modes;
}

std::vector<std::size_t> instruction_order(const card& c, effect_event event, int ability_index,"""),
],
'battle.cpp': [
("""// A modal spell's chosen modes in printed order (rule 700.2), or nothing if the choice isn't
// allowed. A spell that isn't modal chooses none.
static std::optional<std::vector<int>> chosen_modes(const card& definition, const cost_choice& choice) {
    if (!definition.modes) {
        if (!choice.modes.empty()) return std::nullopt;
        return std::vector<int>{};
    }
    const auto& rule = *definition.modes;
    auto modes = choice.modes;
    const int chosen = static_cast<int>(modes.size());
    if (chosen < rule.choose_min || chosen > rule.choose_max) return std::nullopt;
    std::sort(modes.begin(), modes.end());
    for (std::size_t i = 0; i < modes.size(); ++i) {
        if (modes[i] < 1 || modes[i] > rule.count) return std::nullopt;
        if (!rule.repeatable && i > 0 && modes[i] == modes[i - 1]) return std::nullopt;
    }
    return modes;
}
""","""// A modal spell's chosen modes (a permanent's modes belong to its triggered ability, not the spell).
static std::optional<std::vector<int>> chosen_modes(const card& definition, const cost_choice& choice) {
    if (definition.is_permanent()) return choice.modes.empty() ? std::optional{std::vector<int>{}} : std::nullopt;
    return chosen_modes(definition, choice.modes);
}
"""),
("""    int cost_increase = 0;    // a permission's "costs {N} more to cast"
};""","""    int cost_increase = 0;    // a permission's "costs {N} more to cast"
    // Cast while an ability resolves ("You may cast that card"): no timing restriction, and the
    // spell goes on the stack under the resolving ability, which then carries on (rule 608.2g).
    bool during_resolution = false;
    // Retrace (rule 702.81a): discarding a land card is an additional cost.
    bool retrace = false;
};"""),
("""    if (!modes ||
        !discards_fit(b, player_index, object.id, definition, static_cast<int>(modes->size()), extra->discard, choice))
        return false;
""","""    if (!modes || !discards_fit(b, player_index, object.id, definition, static_cast<int>(modes->size()),
                                extra->discard + (form.retrace ? 1 : 0), choice))
        return false;
    // Retrace: one of the discarded cards is a land card.
    if (form.retrace && std::none_of(choice.discard_ids.begin(), choice.discard_ids.end(), [&](int id) {
            return std::any_of(p.hand.begin(), p.hand.end(), [id](const card_instance& each) {
                return each.id == id && each.source->has_type(card_type::land);
            });
        }))
        return false;
"""),
("""    if(definition.has_type(card_type::land) || !can_cast_now(b, player_index, definition)) return false;
""","""    if (definition.has_type(card_type::land) ||
        (!form.during_resolution && !can_cast_now(b, player_index, definition)))
        return false;
"""),
("""    } else if (!engine_detail::move_spell_to_stack(b, from, player_index, std::move(*captured), exile_on_leave_stack)) {
        return false;
    }
    auto& entry = b.priority.stack.back();
""","""    } else if (!engine_detail::move_spell_to_stack(b, from, player_index, std::move(*captured), exile_on_leave_stack)) {
        return false;
    }
    // The resolving ability stays on top until it has finished.
    const bool beneath = form.during_resolution && b.priority.stack.size() >= 2;
    if (beneath) std::iter_swap(b.priority.stack.end() - 1, b.priority.stack.end() - 2);
    auto& entry = beneath ? b.priority.stack[b.priority.stack.size() - 2] : b.priority.stack.back();
"""),
("""    cast.nth_this_turn = ++p.spells_cast_this_turn;
    engine_detail::raise_event(b, cast);
    engine_detail::raise_targeting_events(b, entry);
    engine_detail::grant_priority(b, player_index);
    return true; 
}""","""    cast.nth_this_turn = ++p.spells_cast_this_turn;
    cast.amount = cast.object->mana_value;   // "that spell's mana value"
    engine_detail::raise_event(b, cast);
    // (A trigger may have been added to the stack's storage: look the spell up again.)
    if (const stack_entry* placed = engine_detail::find_spell(b, cast.object_id))
        engine_detail::raise_targeting_events(b, stack_entry{*placed});
    if (!form.during_resolution) engine_detail::grant_priority(b, player_index);
    return true; 
}"""),
("""    const auto& permission = object.source->cast_from_graveyard;
    if (!permission || object.identity.owner != player_index) return false;
    return cast_spell(b, player_index, *location, object, permission->cost, permission->exile_on_leave_stack,
                      targets, allocation, choice);
}""","""    const auto& permission = object.source->cast_from_graveyard;
    if (object.identity.owner != player_index) return false;
    // (Copies: the graveyard card is gone once the spell is on the stack.)
    const card_instance spell = object;
    if (permission && cast_spell(b, player_index, *location, spell, permission->cost,
                                 permission->exile_on_leave_stack, targets, allocation, choice))
        return true;
    // Retrace from an emblem (rule 702.81a): its mana cost, and a land card discarded as well.
    if (!b.players[player_index].graveyard_retrace ||
        (!spell.source->has_type(card_type::instant) && !spell.source->has_type(card_type::sorcery)))
        return false;
    cast_form form;
    form.retrace = true;
    return cast_spell(b, player_index, *location, spell, spell.source->cost, false, targets, allocation, choice,
                      false, form);
}

bool cast_during_resolution(Battle& b, int player, int object_id, const std::vector<target>& targets,
                            const std::optional<mana_pool>& allocation, int permission_id,
                            const cost_choice& choice) {
    const auto* request = engine_detail::pending_resolution_choice<optional_choice_request>(b);
    if (!request || request->player != player || request->cast_object_id == 0 ||
        request->cast_object_id != object_id || permission_id < 0)
        return false;
    const auto location = engine_detail::locate_card(b, object_id);
    const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
    if (!object || choice.adventure || choice.back_face) return false;
    const card_instance spell = *object;
    for (const auto& option : temporary_cast_options(b, player, object_id)) {
        if (permission_id != 0 && permission_id != option.id) continue;
        const mana_cost& cost = option.alternate_cost ? *option.alternate_cost : spell.source->cost;
        cast_form form;
        form.cost_increase = option.terms.cost_increase;
        form.during_resolution = true;
        if (!cast_spell(b, player, *location, spell, cost, option.exile_on_leave_stack, targets, allocation, choice,
                        option.terms.alternatives && !option.alternate_cost, form))
            continue;
        b.priority.resolving->optional_answer = true;   // it was cast
        engine_detail::finish_resolution_choice(b);
        return true;
    }
    return false;
}"""),
],
}
