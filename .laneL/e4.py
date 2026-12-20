FILES = {
'optional_choice.cpp': [
("""    return optional_choice_view{request->id, request->source_name, request->action};""",
"""    return optional_choice_view{request->id, request->source_name, request->action, request->cast_object_id};"""),
("""    if (!request || request->player != player || request->id != request_id) return false;
    b.priority.resolving->optional_answer = accept;""",
"""    if (!request || request->player != player || request->id != request_id) return false;
    // "You may cast that card": yes is casting it (cast_during_resolution), not an answer here.
    if (accept && request->cast_object_id != 0) return false;
    b.priority.resolving->optional_answer = accept;"""),
],
'abilities.cpp': [
("""    if (ability->sorcery_speed && !engine_detail::sorcery_timing(b, player)) return false;
""","""    if (ability->sorcery_speed && !engine_detail::sorcery_timing(b, player)) return false;
    // "Level N" (rule 716.2a): only while the Class is level N-1.
    if (ability->level_up > 0 && (!source || source->class_level != ability->level_up - 1)) return false;
"""),
],
'resolution.cpp': [
("""#include "spell_copies.h"
""","""#include "spell_copies.h"
#include "triggers.h"
"""),
],
'game_actions.cpp': [
("""    bool paying_or_priority() const {
        return decision == decision_kind::priority || decision == decision_kind::mana_payment;
    }
    bool operator()(const trigger_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::trigger && targets &&
            choose_trigger(b, player, action.pending_index, *targets, action.division);
    }""","""    // "You may cast that card" while an ability resolves: the card it asks about, or 0.
    int resolution_cast() const {
        if (decision != decision_kind::optional_choice) return 0;
        const auto view = optional_choice_for(b, player);
        return view ? view->cast_object_id : 0;
    }
    // Mana abilities may be activated while paying a cost (rule 605.3a).
    bool paying_or_priority() const {
        return decision == decision_kind::priority || decision == decision_kind::mana_payment ||
               resolution_cast() != 0;
    }
    bool operator()(const trigger_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::trigger && targets &&
            choose_trigger(b, player, action.pending_index, *targets, action.division, action.modes);
    }"""),
("""        const auto targets = located(b, action.targets);
        return decision == decision_kind::priority && targets && cast_with_permission(b, player, action.object_id,
            *targets, action.allocation, action.permission_id, action.choice);""",
"""        const auto targets = located(b, action.targets);
        if (targets && resolution_cast() != 0)
            return cast_during_resolution(b, player, action.object_id, *targets, action.allocation,
                                          action.permission_id, action.choice);
        return decision == decision_kind::priority && targets && cast_with_permission(b, player, action.object_id,
            *targets, action.allocation, action.permission_id, action.choice);"""),
],
'action_text.cpp': [
("""template <class A> bool io(A& a, trigger_action& x) { return all(a, x.pending_index, x.targets, x.division); }""",
"""template <class A> bool io(A& a, trigger_action& x) {
    return all(a, x.pending_index, x.targets, x.division, x.modes);
}"""),
],
}
