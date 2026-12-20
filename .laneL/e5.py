FILES = {
'mana_abilities.cpp': [
("""    return player >= 0 && player <= 1 && (priority_player(b) == player || mana_payment_player(b) == player);""",
"""    if (player < 0 || player > 1) return false;
    // Also while casting a card as an ability resolves ("You may cast that card").
    const auto casting = optional_choice_for(b, player);
    return priority_player(b) == player || mana_payment_player(b) == player ||
           (casting && casting->cast_object_id != 0);"""),
],
'tools/replay_policy.cpp': [
("""        case decision_kind::optional_choice:   // "you may": always yes
            action.payload = optional_action{optional_choice_for(b, player)->request_id, true};
            break;""","""        case decision_kind::optional_choice: {   // "you may": always yes (but "you may cast that card": no)
            const auto view = optional_choice_for(b, player);
            action.payload = optional_action{view->request_id, view->cast_object_id == 0};
            break;
        }"""),
("""            if (!picks) return std::nullopt;
            action.payload = trigger_action{0, std::move(*picks)};
            break;""","""            if (!picks) return std::nullopt;
            trigger_action placed{0, std::move(*picks)};
            // A modal ability: its first modes, as few as it allows.
            if (engine_detail::is_modal_trigger(entry))
                for (int mode = 1; mode <= entry.source->modes->choose_min; ++mode) placed.modes.push_back(mode);
            action.payload = std::move(placed);
            break;"""),
],
'legal_actions.cpp': [
("""// A modal spell's mode choices, in printed order: every allowed count, repeats where allowed.
std::vector<std::vector<int>> mode_choices(const card& definition) {
    if (!definition.modes) return {{}};""","""// A modal spell's mode choices, in printed order: every allowed count, repeats where allowed.
// A permanent's modes belong to its triggered ability (`of_trigger`), not to casting it.
std::vector<std::vector<int>> mode_choices(const card& definition, bool of_trigger = false) {
    if (!definition.modes || definition.is_permanent() != of_trigger) return {{}};"""),
("""    std::vector<cost_choice> spell_costs(const card& definition, int spell_id, bool alternatives,
                                         const mana_cost* paid) const {""",
"""    // `retrace`: a land card is discarded as well (rule 702.81a).
    std::vector<cost_choice> spell_costs(const card& definition, int spell_id, bool alternatives,
                                         const mana_cost* paid, bool retrace = false) const {"""),
("""            int discard_cost = 0, exile_cost = 0;
            const auto add = [&](const additional_cost& cost) {""",
"""            int discard_cost = retrace ? 1 : 0, exile_cost = 0;
            const auto add = [&](const additional_cost& cost) {"""),
("""                                        for (const auto& discarded :
                                             id_subsets(others, discards, discards, cost_card_sets))
                                        for (const auto& exiled : exiles)""",
"""                                        for (const auto& discarded :
                                             id_subsets(others, discards, discards, retrace ? card_sets : cost_card_sets))
                                        for (const auto& exiled : exiles)"""),
("""                                            cost_choice choice;
                                            choice.additional_choice = extra ? extra->position : 0;""",
"""                                            if (retrace && std::none_of(discarded.begin(), discarded.end(), [&](int id) {
                                                    return std::any_of(state.hand.begin(), state.hand.end(),
                                                        [id](const card_instance& each) {
                                                            return each.id == id &&
                                                                   each.source->has_type(card_type::land);
                                                        });
                                                }))
                                                continue;
                                            cost_choice choice;
                                            choice.additional_choice = extra ? extra->position : 0;"""),
("""    void spells(const card& definition, int spell_id, bool alternatives, cost_choice base, Make make,
                const mana_cost* paid = nullptr) const {
        for (auto choice : spell_costs(definition, spell_id, alternatives, paid)) {""",
"""    void spells(const card& definition, int spell_id, bool alternatives, cost_choice base, Make make,
                const mana_cost* paid = nullptr, bool retrace = false) const {
        for (auto choice : spell_costs(definition, spell_id, alternatives, paid, retrace)) {"""),
("""            if (!object.source->cast_from_graveyard) continue;
            spells(object.source, object.id, false, {}, [&](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{object.id, targets, std::nullopt, choice};
            }, &object.source->cast_from_graveyard->cost);
        }
        for (const auto& permission : b.cast_permissions) {
            if (permission.player != player) continue;
            const auto location = engine_detail::locate_card(b, permission.object_id);
            const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
            if (!object) continue;
            if (object->source->has_type(card_type::land)) {   // "you may play that card": a land play
                probe(permitted_cast_action{object->id, permission.id, {}, std::nullopt, {}});
                continue;
            }
            spells(object->source, object->id, permission.terms.alternatives && !permission.alternate_cost, {},
                   [&](const std::vector<target>& targets, const cost_choice& choice) {
                return permitted_cast_action{object->id, permission.id, targets, std::nullopt, choice};
            }, permission.alternate_cost ? &*permission.alternate_cost : nullptr);
        }""","""            const auto cast = [&](const std::vector<target>& targets, const cost_choice& choice) {
                return graveyard_cast_action{object.id, targets, std::nullopt, choice};
            };
            if (object.source->cast_from_graveyard)
                spells(object.source, object.id, false, {}, cast, &object.source->cast_from_graveyard->cost);
            // Retrace from an emblem: its mana cost, and a land card discarded as well.
            if (state.graveyard_retrace && object.identity.owner == player &&
                (object.source->has_type(card_type::instant) || object.source->has_type(card_type::sorcery)))
                spells(object.source, object.id, false, {}, cast, nullptr, true);
        }
        for (const auto& permission : b.cast_permissions) permitted(permission);"""),
("""    void priority() const {
        probe(pass_action{});""","""    // The ways to use one permission to play or cast a card (permission_id 0: any of them).
    void permitted(const temporary_cast_permission& permission, int only_object = 0) const {
        if (permission.player != player || (only_object != 0 && permission.object_id != only_object)) return;
        const auto location = engine_detail::locate_card(b, permission.object_id);
        const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
        if (!object) return;
        if (object->source->has_type(card_type::land)) {   // "you may play that card": a land play
            probe(permitted_cast_action{object->id, permission.id, {}, std::nullopt, {}});
            return;
        }
        spells(object->source, object->id, permission.terms.alternatives && !permission.alternate_cost, {},
               [&](const std::vector<target>& targets, const cost_choice& choice) {
            return permitted_cast_action{object->id, permission.id, targets, std::nullopt, choice};
        }, permission.alternate_cost ? &*permission.alternate_cost : nullptr);
    }

    void priority() const {
        probe(pass_action{});"""),
("""            if (entry.controller != player) continue;
            const auto sets = target_choices(b, player, targets_needed(entry.source, entry.event, entry.ability_index,
                                                                    entry.source_object_id), 0);""",
"""            if (entry.controller != player) continue;
            if (engine_detail::is_modal_trigger(entry)) {   // "choose one —": each mode choice, then its targets
                for (const auto& modes : mode_choices(entry.source, true))
                    for (const auto& targets : target_choices(b, player,
                             targets_needed(entry.source, entry.event, entry.ability_index, entry.source_object_id, modes), 0))
                        probe(trigger_action{i, targets, {}, modes});
                continue;
            }
            const auto sets = target_choices(b, player, targets_needed(entry.source, entry.event, entry.ability_index,
                                                                    entry.source_object_id), 0);"""),
("""        probe(optional_action{view->request_id, true});
        probe(optional_action{view->request_id, false});
    }""","""        probe(optional_action{view->request_id, true});
        probe(optional_action{view->request_id, false});
        if (view->cast_object_id == 0) return;
        // "You may cast that card": no, or each way of casting it now; mana abilities to pay for it.
        for (const auto& permission : b.cast_permissions) permitted(permission, view->cast_object_id);
        all_mana_abilities();
    }"""),
],
'main.cpp': [
("""    if (!definition.cast_from_graveyard) {
        std::cout << "That card has no graveyard casting permission.\\n";
        return true;
    }
    std::vector<target> targets;
    cost_choice choice;
    if (!read_modes(b, player, definition, choice)) return false;
    if (!read_targets(definition, effect_event::cast, targets, 1, choice.modes)) return false;""",
"""    // Retrace from an emblem (Wrenn and Six): a land card is discarded as well.
    const bool retrace = !definition.cast_from_graveyard && b.players[player].graveyard_retrace &&
                         (definition.has_type(card_type::instant) || definition.has_type(card_type::sorcery));
    if (!definition.cast_from_graveyard && !retrace) {
        std::cout << "That card has no graveyard casting permission.\\n";
        return true;
    }
    std::vector<target> targets;
    cost_choice choice;
    if (!read_modes(b, player, definition, choice)) return false;
    if (!read_targets(definition, effect_event::cast, targets, 1, choice.modes)) return false;
    if (retrace && !read_card_picks(b.players[player].hand, 1, "Hand index of a land card to discard (retrace) > ",
                                    choice.discard_ids))
        return false;"""),
("""    std::vector<target> targets;
    cost_choice choice;
    if (!read_modes(b, player, object->source, choice)) return false;
    if (!read_targets(object->source, effect_event::cast, targets, 1, choice.modes)) return false;
    if (!cast_with_permission(b, player, id, targets, std::nullopt, permission, choice))
        std::cout << "Can't cast that card with this permission.\\n";
    return true;
}""","""    std::vector<target> targets;
    cost_choice choice;
    if (!read_modes(b, player, object->source, choice)) return false;
    if (!read_targets(object->source, effect_event::cast, targets, 1, choice.modes)) return false;
    // While an ability resolves ("You may cast that card"), it is cast as part of that.
    const auto asked = optional_choice_for(b, player);
    if (asked && asked->cast_object_id != 0
            ? !cast_during_resolution(b, player, id, targets, std::nullopt, permission, choice)
            : !cast_with_permission(b, player, id, targets, std::nullopt, permission, choice))
        std::cout << "Can't cast that card with this permission.\\n";
    return true;
}"""),
("""static bool read_modes(const Battle& b, int player, const card& spell, cost_choice& choice) {
    if (!spell.modes) return true;""","""static bool read_modes(const Battle& b, int player, const card& spell, cost_choice& choice) {
    if (!spell.modes || spell.is_permanent()) return true;   // a permanent's modes are its trigger's"""),
("""    const auto& entry = pending[index];
    std::vector<target> targets;
    std::vector<int> division;
    if (!read_targets(entry.source, entry.event, targets, entry.ability_index, {}, &division)) return false;
    if (!choose_trigger(b, player, index, targets, division)) std::cout << "Invalid targets.\\n";
    return true;
}""","""    const auto& entry = pending[index];
    std::vector<target> targets;
    std::vector<int> division;
    std::vector<int> modes;
    if (engine_detail::is_modal_trigger(entry)) {   // "choose one —"
        const auto& rule = *entry.source->modes;
        std::cout << "Choose " << rule.choose_min;
        if (rule.choose_max != rule.choose_min) std::cout << " to " << rule.choose_max;
        std::cout << " of modes 1-" << rule.count << ". How many > ";
        int count;
        if (!read_int(count)) return false;
        for (int i = 0; i < count; ++i) {
            std::cout << "Mode > ";
            int mode;
            if (!read_int(mode)) return false;
            modes.push_back(mode);
        }
    }
    if (!read_targets(entry.source, entry.event, targets, entry.ability_index, modes, &division)) return false;
    if (!choose_trigger(b, player, index, targets, division, modes)) std::cout << "Invalid choice.\\n";
    return true;
}"""),
("""static bool do_optional_choice(Battle& b, int player) {
    const auto choice = optional_choice_for(b, player);
    if (!choice) return false;
""","""static bool do_permitted_cast(Battle& b, int player);
static std::optional<bool> do_mana_command(Battle& b, int player, const std::string& cmd);

static bool do_optional_choice(Battle& b, int player) {
    const auto choice = optional_choice_for(b, player);
    if (!choice) return false;
    if (choice->cast_object_id != 0) {   // "You may cast that card": now, as the ability resolves
        show_board(b, player);
        std::cout << "Player " << player << ", " << choice->source_name << ": you may " << choice->action
                  << " (card ID " << choice->cast_object_id << ") now.\\n"
                  << "Commands: cast-permitted <card ID>, decline, tap <battlefield index>, "
                     "mana <battlefield index> <ability> <option>, mana-hand <hand index> <ability> <option>\\n> ";
        std::string cmd;
        if (!(std::cin >> cmd)) return false;
        if (cmd == "decline") {
            choose_optional(b, player, choice->request_id, false);
            return true;
        }
        if (cmd == "cast-permitted") return do_permitted_cast(b, player);
        if (const auto result = do_mana_command(b, player, cmd)) return *result;
        std::cout << "Unknown command.\\n";
        return true;
    }
"""),
],
}
