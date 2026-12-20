FILES = {
'resolution.cpp': [
("""        const int decider = for_target_controller ? progress.target_controller : entry.controller;""",
"""        // ("You may put that card on the bottom of that player's library" is still your choice.)
        const int decider = for_target_controller && instruction.action != effect_action::top_to_bottom
                                ? progress.target_controller : entry.controller;"""),
],
'effects.cpp': [
("""        case target_kind::created_token:      // resolution finds the token""",
"""        case target_kind::created_token:      // resolution finds the token
        case target_kind::event_targets:      // resolution finds the permanents"""),
],
'cards.cpp': [
("""    {"copy_spell", effect_action::copy_spell},
""","""    {"copy_spell", effect_action::copy_spell},
    {"change_control", effect_action::change_control},
    {"cast_exiled", effect_action::cast_exiled},
    {"graveyard_retrace", effect_action::graveyard_retrace},
    {"top_to_bottom", effect_action::top_to_bottom},
    {"exile_library", effect_action::exile_library},
    {"shuffle_hand_into_library", effect_action::shuffle_hand_into_library},
    {"separate_piles", effect_action::separate_piles},
    {"gain_level", effect_action::gain_level},
"""),
("""        case effect_action::exile_return: return "exile_return";
        case effect_action::change_control: return "change_control";
        default: return "unknown";""","""        case effect_action::exile_return: return "exile_return";
        default: return "unknown";"""),
("""    if (text == "previous_target") return target_kind::previous_target;
""","""    if (text == "previous_target") return target_kind::previous_target;
    if (text == "created_token") return target_kind::created_token;
    if (text == "event_targets") return target_kind::event_targets;
"""),
("""            else if (condition == "source_matches") e.condition = effect_condition::source_matches;
            else throw""","""            else if (condition == "source_matches") e.condition = effect_condition::source_matches;
            else if (condition == "if_you_didnt") e.condition = effect_condition::if_you_didnt;
            else throw"""),
("""            if (e.mode < 1 || e.event != effect_event::cast)
                throw std::runtime_error("mode belongs to a spell's own effects");
            if (e.condition == effect_condition::if_you_did || e.target""",
"""            if (e.mode < 1 || (e.event != effect_event::cast && e.event != effect_event::triggered))
                throw std::runtime_error("mode belongs to a spell's own effects or a permanent's triggered ability");
            if (e.condition == effect_condition::if_you_did || e.condition == effect_condition::if_you_didnt ||
                e.target"""),
("""    if (e.condition == effect_condition::if_you_did &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e && earlier.optional && earlier.event == e.event && earlier.ability_index == e.ability_index;
        }))
        fail("if_you_did needs an earlier 'you may' instruction in the same ability");""",
"""    if ((e.condition == effect_condition::if_you_did || e.condition == effect_condition::if_you_didnt) &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e && earlier.optional && earlier.event == e.event && earlier.ability_index == e.ability_index;
        }))
        fail("if_you_did and if_you_didnt need an earlier 'you may' instruction in the same ability");
    if (t == target_kind::created_token) {
        // "Attach this Equipment to it": the token an earlier instruction of the ability created.
        if (e.action != effect_action::attach ||
            std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.action == effect_action::create_token && earlier.event == e.event &&
                       earlier.ability_index == e.ability_index;
            }))
            fail("target 'created_token' is for attach after a create_token in the same ability");
    }
    if (t == target_kind::event_targets) {
        // "Gain control of those permanents": the ones the trigger's spell targeted.
        const bool from_targets = e.event == effect_event::triggered &&
            std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.ability_index == e.ability_index && ability.targets_permanent;
            });
        if (!from_targets || e.action != effect_action::change_control)
            fail("target 'event_targets' is for change_control in a trigger with targets_permanent");
    }"""),
("""        if (e.event != effect_event::triggered || trigger == c.triggers.end() ||
            trigger->condition.event != trigger_event::deals_combat_damage || e.action != effect_action::damage)
            fail("amount_from 'event_amount' is damage in a deals_combat_damage trigger");""",
"""        // Or "that much" life a gains_life event gained, or a cast spell's mana value.
        const bool amount_event = trigger != c.triggers.end() &&
            (trigger->condition.event == trigger_event::deals_combat_damage ||
             trigger->condition.event == trigger_event::cast || trigger->condition.event == trigger_event::gains_life);
        if (e.event != effect_event::triggered || !amount_event || e.amount != 0 ||
            (e.action != effect_action::damage &&
             (e.action != effect_action::lose_life || trigger->condition.event == trigger_event::deals_combat_damage)))
            fail("amount_from 'event_amount' is damage in a deals_combat_damage trigger, or damage or lose_life in a "
                 "cast or gains_life trigger, with amount 0");"""),
("""                !e.amount_is_target_mana_value && !e.amount_is_target_power &&
                !e.amount_is_moved_mana_value && !e.amount_is_colors_spent)
                fail("effect needs an amount greater than 0");
            if (!reaches_players(t)) fail("draw and life effects require a player recipient");""",
"""                !e.amount_is_target_mana_value && !e.amount_is_target_power &&
                !e.amount_is_moved_mana_value && !e.amount_is_colors_spent && !e.amount_is_event_amount)
                fail("effect needs an amount greater than 0");
            if (!reaches_players(t)) fail("draw and life effects require a player recipient");"""),
("""    const bool amount_no_target = e.action == effect_action::grant_trigger || e.action == effect_action::reflexive_trigger ||
                                  e.action == effect_action::remove_counter_or_sacrifice;""",
"""    const bool amount_no_target = e.action == effect_action::grant_trigger || e.action == effect_action::reflexive_trigger ||
                                  e.action == effect_action::remove_counter_or_sacrifice ||
                                  e.action == effect_action::gain_level;"""),
("""        e.action != effect_action::return_to_hand && e.action != effect_action::tap &&
        e.action != effect_action::untap && e.action != effect_action::tap_or_untap)
        fail("target 'permanent' is for apply_continuous, destroy, exile, counters, into_library, damage, "
             "return_to_hand, tap, untap and tap_or_untap");""",
"""        e.action != effect_action::return_to_hand && e.action != effect_action::tap &&
        e.action != effect_action::untap && e.action != effect_action::tap_or_untap &&
        e.action != effect_action::change_control)
        fail("target 'permanent' is for apply_continuous, destroy, exile, counters, into_library, damage, "
             "return_to_hand, tap, untap, tap_or_untap and change_control");"""),
("""        case effect_action::attach:
            // "Attach to target creature you control": an Equipment's own ability.
            if (t != target_kind::creature || e.amount != 0 || e.event != effect_event::activated)
                fail("attach is an activated ability's instruction with target 'creature' and amount 0");""",
"""        case effect_action::attach:
            // "Attach to target creature you control": an Equipment's own ability. Or "you may attach
            // this Equipment to it": the token its triggered ability just created.
            if (e.amount != 0 || (t == target_kind::creature ? e.event != effect_event::activated
                                                             : t != target_kind::created_token ||
                                                                   e.event != effect_event::triggered))
                fail("attach is an activated ability's instruction with target 'creature', or a triggered "
                     "ability's with target 'created_token', and amount 0");"""),
("""        case effect_action::exile_return:
        case effect_action::change_control:
            fail("this action can't be loaded from card data");
            break;""","""        case effect_action::exile_return:
            fail("this action can't be loaded from card data");
            break;
        case effect_action::change_control:
            // "Gain control of target artifact", for good; or of the permanents a spell targeted.
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::event_targets) ||
                e.amount != 0)
                fail("change_control needs a chosen creature or permanent target, or 'event_targets', and amount 0");
            break;
        case effect_action::cast_exiled:
            // "Exile the top card of your library. You may cast that card."
            if (t != target_kind::you || e.amount != 0 || !e.optional ||
                (e.event != effect_event::activated && e.event != effect_event::triggered) ||
                std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                    return &earlier < &e && earlier.action == effect_action::exile_library_top &&
                           earlier.target == target_kind::you && earlier.amount == 1 && earlier.event == e.event &&
                           earlier.ability_index == e.ability_index;
                }))
                fail("cast_exiled is an ability's 'you may' (optional 1, target 'you', amount 0) after its "
                     "exile_library_top of one card of yours");
            break;
        case effect_action::graveyard_retrace:   // an emblem: instants and sorceries in your graveyard have retrace
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::activated ||
                !c.has_type(card_type::planeswalker))
                fail("graveyard_retrace is a planeswalker's emblem with target 'you' and amount 0");
            break;
        case effect_action::top_to_bottom:
        case effect_action::exile_library:
        case effect_action::shuffle_hand_into_library:
            if (!one_player(t) || e.amount != 0)
                fail("top_to_bottom, exile_library and shuffle_hand_into_library need one player and amount 0");
            break;
        case effect_action::separate_piles:
            if (t != target_kind::player || e.amount != 0) fail("separate_piles needs target 'player' and amount 0");
            break;
        case effect_action::gain_level:
            // A Class's "{cost}: Level N" (rule 716.2a): the only instruction of that ability.
            if (t != target_kind::none || e.event != effect_event::activated ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(),
                             [&](const activated_ability& ability) {
                                 return ability.index == e.ability_index && ability.level_up == e.amount;
                             }))
                fail("gain_level is the instruction of an activated ability with the same level_up, target 'none'");
            break;"""),
("""            if ((t != target_kind::you && t != target_kind::target_controller) ||
                !(c.has_type(card_type::instant) || c.has_type(card_type::sorcery)) ||
                (e.event != effect_event::cast && !own_cast_trigger) ||""",
"""            // (A permanent spell's copy becomes a token as it resolves; only its own cast trigger copies it.)
            const bool spell_card = c.has_type(card_type::instant) || c.has_type(card_type::sorcery);
            if ((t != target_kind::you && t != target_kind::target_controller) ||
                !(spell_card || (c.is_permanent() && own_cast_trigger && !counted_copy(e))) ||
                (e.event != effect_event::cast && !own_cast_trigger) ||"""),
("""                fail("copy_spell copies an instant or sorcery (its own instruction or its own cast trigger) for you "
                     "or target_controller, a positive amount or amount_from 'storm'/'replicate'");""",
"""                fail("copy_spell copies an instant or sorcery (its own instruction or its own cast trigger) or a "
                     "permanent spell (its own cast trigger) for you "
                     "or target_controller, a positive amount or amount_from 'storm'/'replicate'");"""),
("""static bool positive_or_x(const effect& e) { return e.amount_is_x ? e.amount == 0 : e.amount > 0; }""",
"""static bool positive_or_x(const effect& e) { return e.amount_is_x ? e.amount == 0 : e.amount > 0; }
static bool counted_copy(const effect& e) { return e.amount_is_storm || e.amount_is_replicate; }"""),
("""        {"put_into_exile", trigger_event::put_into_exile}};""",
"""        {"put_into_exile", trigger_event::put_into_exile}, {"gains_life", trigger_event::gains_life},
        {"becomes_level", trigger_event::becomes_level}};"""),
("""    if (row.supplied("or_copy")) condition.or_copy = row.flag("or_copy");
""","""    if (row.supplied("or_copy")) condition.or_copy = row.flag("or_copy");
    ability.targets_permanent = row.flag("targets_permanent");
    ability.class_level = row.integer("class_level");
    if (ability.targets_permanent && (condition.event != trigger_event::cast || condition.subject == trigger_subject::self))
        throw std::runtime_error("targets_permanent is for cast triggers about other spells");
    if (ability.class_level != 0 && (ability.class_level < 2 || ability.granted))
        throw std::runtime_error("class_level is 2 or more, on a Class's own trigger");
    if ((condition.event == trigger_event::becomes_level) &&
        (ability.class_level == 0 || condition.subject != trigger_subject::self))
        throw std::runtime_error("becomes_level is about the Class itself and needs its class_level");
    if (condition.event == trigger_event::gains_life && condition.subject != trigger_subject::any)
        throw std::runtime_error("gains_life has subject 'any': it is about a player");
"""),
("""                                  event == trigger_event::you_become_target ||
                                  event == trigger_event::player_attacks || event == trigger_event::attackers_unblocked;""",
"""                                  event == trigger_event::you_become_target ||
                                  event == trigger_event::player_attacks || event == trigger_event::attackers_unblocked ||
                                  event == trigger_event::gains_life;
        if (ability.class_level > 0 && !c.has_subtype("Class")) fail("class_level belongs to a Class");"""),
("""        {"power_equals_count", static_effect::power_equals_count}};""",
"""        {"power_equals_count", static_effect::power_equals_count},
        {"double_tokens", static_effect::double_tokens}};"""),
("""        ability.crew = row.integer("crew");
""","""        ability.crew = row.integer("crew");
        ability.level_up = row.integer("level_up");
        // "{cost}: Level N" (rule 716.2a): mana only, as a sorcery.
        if (ability.level_up != 0 && (ability.level_up < 2 || !ability.sorcery_speed || ability.tap_source ||
                                      ability.sacrifice_source || !ability.sacrifices.empty() || ability.loyalty ||
                                      ability.from_hand || ability.crew > 0 || ability.life > 0 ||
                                      ability.condition.kind != activation_condition_kind::none))
            throw std::runtime_error("level_up is 2 or more, on a sorcery-speed ability that costs only mana");
"""),
("""    for (const auto& ability : c.activated_abilities)
        if (ability.loyalty && !c.has_type(card_type::planeswalker))
            throw std::runtime_error(c.card_name + ": loyalty abilities belong to planeswalkers");""",
"""    for (const auto& ability : c.activated_abilities)
        if (ability.loyalty && !c.has_type(card_type::planeswalker))
            throw std::runtime_error(c.card_name + ": loyalty abilities belong to planeswalkers");
    for (const auto& ability : c.activated_abilities)
        if (ability.level_up > 0 &&
            (!c.has_subtype("Class") || std::count_if(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                 return e.event == effect_event::activated && e.ability_index == ability.index;
             }) != 1 || std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                 return e.event == effect_event::activated && e.ability_index == ability.index &&
                        e.action == effect_action::gain_level && e.amount == ability.level_up;
             })))
            throw std::runtime_error(c.card_name + ": level_up is a Class's ability with one gain_level row of that level");"""),
("""    const auto& rule = *c.modes;
    if (rule.count < 2) fail("a modal spell has two or more modes");""",
"""    const auto& rule = *c.modes;
    // A permanent's modes are those of one triggered ability ("choose one —", rule 603.3c).
    const bool of_trigger = c.is_permanent();
    int modal_ability = 0;
    for (const effect& e : c.effects) {
        if (e.mode == 0) continue;
        if ((e.event == effect_event::triggered) != of_trigger)
            fail("a spell's modes are on its 'cast' rows, a permanent's on one triggered ability's rows");
        if (!of_trigger) continue;
        if (modal_ability != 0 && modal_ability != e.ability_index) fail("one modal triggered ability per card");
        modal_ability = e.ability_index;
        if (is_chosen_target_kind(e.target) || e.divided) fail("a modal trigger's instructions choose no targets");
    }
    if (of_trigger) {
        for (const effect& e : c.effects)
            if (e.event == effect_event::triggered && e.ability_index == modal_ability && e.mode == 0)
                fail("every instruction of a modal ability belongs to a mode");
        if (std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.ability_index == modal_ability && ability.granted;
            }) || rule.repeatable || rule.escalate_discard > 0)
            fail("a modal trigger is the permanent's own, with different modes and no escalate");
    }
    if (rule.count < 2) fail("a modal spell has two or more modes");"""),
],
'cards.sql': [
("""    crew INTEGER NOT NULL DEFAULT 0 CHECK (crew >= 0),
    PRIMARY KEY (card_id, ability_index)
);""","""    crew INTEGER NOT NULL DEFAULT 0 CHECK (crew >= 0),
    -- A Class's "{cost}: Level N" (rule 716.2a): N here, sorcery_speed 1, a mana cost only, and one
    -- 'gain_level' effect row with amount N. It can be activated only while the Class is level N-1.
    level_up INTEGER NOT NULL DEFAULT 0 CHECK (level_up = 0 OR level_up >= 2),
    PRIMARY KEY (card_id, ability_index)
);"""),
("""        'add_subtype', 'min_blockers', 'cant_be_blocked_by', 'combat_damage_unpreventable',
        'power_equals_count')),""","""        'add_subtype', 'min_blockers', 'cant_be_blocked_by', 'combat_damage_unpreventable',
        'power_equals_count', 'double_tokens')),"""),
("""        'player_attacks', 'attackers_unblocked', 'put_into_exile')),""",
"""        'player_attacks', 'attackers_unblocked', 'put_into_exile', 'gains_life', 'becomes_level')),"""),
("""    or_copy INTEGER NOT NULL DEFAULT 0 CHECK (or_copy IN (0, 1)),
    PRIMARY KEY (card_id, ability_index)
);""","""    or_copy INTEGER NOT NULL DEFAULT 0 CHECK (or_copy IN (0, 1)),
    -- 1: a cast trigger about other spells triggers only for "a spell that targets one or more
    -- permanents" as it is cast; change_control with target 'event_targets' then reaches "those
    -- permanents".
    targets_permanent INTEGER NOT NULL DEFAULT 0 CHECK (targets_permanent IN (0, 1)),
    -- A Class's ability from "Level N" on (rule 716): the trigger works only while the Class is
    -- level N or higher. With event 'becomes_level': "When this Class becomes level N".
    class_level INTEGER NOT NULL DEFAULT 0 CHECK (class_level = 0 OR class_level >= 2),
    PRIMARY KEY (card_id, ability_index)
);"""),
("""--   storm keyword and a replicate cost option add their trigger by themselves.
CREATE TABLE card_effects (""","""--   storm keyword and a replicate cost option add their trigger by themselves. A permanent card's
--   own cast trigger may copy it too (amount 1 or more): the copy becomes a token as it resolves
--   (rule 608.3f), which is not "created".
--   mode on 'triggered' rows: a permanent's modal triggered ability ("choose one —", with a
--   card_modes row). Every row of that one ability has a mode and none chooses targets; the modes
--   are chosen as the trigger is put on the stack (trigger_action::modes).
--   condition 'if_you_didnt': the opposite of 'if_you_did' ("If you don't, ...").
--   cast_exiled (target 'you', amount 0, optional 1, after the ability's exile_library_top of one
--   card of yours): "You may cast that card", now, as the ability resolves (rule 608.2g). The
--   player is asked with an optional choice that names the card (cast_object_id): they decline,
--   or cast it (permitted_cast_action; cast_during_resolution) paying its costs, for which they
--   may activate mana abilities. A land can't be cast. Sets if_you_did / if_you_didnt.
--   change_control (a chosen 'creature' or 'permanent', amount 0): "gain control of target
--   artifact", for as long as it stays on the battlefield. With target 'event_targets' in a
--   trigger with targets_permanent: "gain control of those permanents".
--   attach with target 'created_token' in a triggered ability, after its create_token: "attach
--   this Equipment to it" (optional 1: "you may"; not asked if no token was created).
--   amount_from 'event_amount' (damage or lose_life, amount 0) in a cast trigger is the spell's
--   mana value; in a gains_life trigger, the life gained.
--   top_to_bottom (one player, amount 0): that player's top library card is put on the bottom;
--   with target 'target_controller' and optional 1 the ability's controller decides.
--   exile_library / shuffle_hand_into_library (one player, amount 0): exile all cards from that
--   player's library / that player shuffles their hand into their library.
--   graveyard_retrace (a planeswalker's row, target 'you', amount 0): an emblem with "Instant and
--   sorcery cards in your graveyard have retrace": graveyard_cast_action with a land card among
--   cost_choice::discard_ids, for the card's mana cost.
--   separate_piles (target 'player', amount 0): you separate all permanents that player controls
--   into two piles (a permanent choice of the first pile, purpose 'pile'); that player then
--   sacrifices all permanents in the pile of their choice (an optional choice: yes is the first).
--   gain_level (target 'none', amount N): see card_activated_abilities.level_up.
CREATE TABLE card_effects ("""),
("""                                        'not_nth_resolution', 'target_mv_at_most_colors_spent', 'source_matches')),""",
"""                                        'not_nth_resolution', 'target_mv_at_most_colors_spent', 'source_matches',
                                        'if_you_didnt')),"""),
],
}
