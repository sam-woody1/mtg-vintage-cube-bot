#include "auras.h"
#include "static_abilities.h"
#include "battle.h"
#include "continuous_effects.h"
#include "effects.h"
#include "protection.h"
#include "zones.h"

#include <algorithm>

const effect* enchant_row(const card& c) {
    const auto found = std::find_if(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.action == effect_action::enchant;
    });
    return found == c.effects.end() ? nullptr : &*found;
}

bool is_aura(const Battle& b, const permanent& object) {
    // Printed: nothing in the cube changes enchantment subtypes, and this runs with every check of
    // state-based actions.
    (void)b;
    return object.became_aura || object.source->has_subtype("Aura");
}

bool can_enchant(const Battle& b, const permanent& aura, const permanent& object) {
    if (object.id == aura.id || !current_has_type(b, object, card_type::creature)) return false;
    // "Enchant creature you control" and the like. Animate Dead's restriction is about a card in a
    // graveyard; once it has returned that card it enchants "the creature put onto the battlefield
    // with it", which is any creature as far as attaching goes.
    if (const effect* row = enchant_row(aura.source); row && row->target == target_kind::creature &&
                                                      !row->filter.empty() &&
                                                      !matches_filter(row->filter, permanent_filter_subject(b, object),
                                                                      aura.controller))
        return false;
    return !has_protection_from(b, object, permanent_qualities(b, aura));   // rule 702.16c
}

bool aura_legally_attached(const Battle& b, const permanent& aura) {
    if (aura.enchanted_card != 0) {   // "enchant creature card in a graveyard"
        const auto location = engine_detail::locate_card(b, aura.enchanted_card);
        return location && location->area == zone::graveyard &&
               engine_detail::definition_at(b, *location).has_type(card_type::creature);
    }
    const permanent* attached = aura.attached_to != 0 ? find_permanent(b, aura.attached_to) : nullptr;
    return attached && can_enchant(b, aura, *attached);
}

void engine_detail::attach(Battle& b, permanent& object, int host_id) {
    // Already attached to it: nothing happens (rule 701.3b).
    if (object.attached_to == host_id) return;
    object.attached_to = host_id;
    object.timestamp = b.next_timestamp++;   // rule 701.3c
}

void engine_detail::attach_resolved_aura(Battle& b, int aura_id, const stack_target& target) {
    permanent* aura = find_permanent(b, aura_id);
    if (!aura) return;
    if (target.permanent_id != 0 && find_permanent(b, target.permanent_id))
        attach(b, *aura, target.permanent_id);
    else if (target.graveyard_id != 0)
        aura->enchanted_card = target.graveyard_id;
}

void engine_detail::return_and_attach(Battle& b, const stack_entry& entry, int graveyard_id) {
    // "If it's on the battlefield": the same object (rule 603.4).
    permanent* source = find_permanent(b, entry.source_object_id);
    if (!source) return;
    const int card_id = graveyard_id != 0 ? graveyard_id : source->enchanted_card;
    // Necromancy "becomes an Aura with 'enchant creature put onto the battlefield with
    // Necromancy'"; Animate Dead loses "enchant creature card in a graveyard" for the same. Either
    // way it now enchants only what this puts onto the battlefield.
    if (!is_aura(b, *source)) source->became_aura = true;
    source->enchanted_card = 0;
    const auto location = card_id != 0 ? locate_card(b, card_id) : std::nullopt;
    if (!location || location->area != zone::graveyard ||
        !definition_at(b, *location).has_type(card_type::creature))
        return;
    const int source_id = source->id;
    const int card = identity_at(b, *location).id;
    move_card(b, card_id, {zone::battlefield, entry.controller});   // under your control
    // At once, or when the creature has made its choices as it enters ("choose a card name").
    after_zone_moves(b, {zone_move_followup::kind::attach_returned, -1, source_id, card});
}

void engine_detail::attach_returned(Battle& b, int aura_id, int card) {
    permanent* aura = find_permanent(b, aura_id);
    const permanent* creature = nullptr;
    for (const auto& player : b.players)
        for (const auto& each : player.battlefield)
            if (each.identity.id == card) creature = &each;
    if (!aura || !creature) return;
    aura->returned_creature = creature->id;
    // An Aura that can't legally enchant it isn't attached (rule 303.4d); state-based actions then
    // put the Aura into its owner's graveyard, and "that creature" is still sacrificed.
    if (can_enchant(b, *aura, *creature)) attach(b, *aura, creature->id);
}

void engine_detail::sacrifice_returned(Battle& b, const stack_entry& entry) {
    const permanent* creature = entry.returned_creature != 0 ? find_permanent(b, entry.returned_creature) : nullptr;
    if (creature && !cant_be_forced(b, creature->controller, entry.controller))   // Tamiyo
        move_card(b, entry.returned_creature, sacrifice_destination());
}

void engine_detail::create_token_attach(Battle& b, const stack_entry& entry, const effect& instruction, int host_id) {
    if (!instruction.token) return;
    if (instruction.token->has_subtype("Aura")) {   // MTGO cube: "create a Monster Role token attached to it"
        if (!find_permanent(b, host_id)) return;
        for (int id : create_tokens(b, entry.controller, card_ref(instruction.token), std::max(instruction.amount, 1))) {
            permanent* role = find_permanent(b, id);
            const permanent* host = find_permanent(b, host_id);
            if (role && host && can_enchant(b, *role, *host)) attach(b, *role, host_id);
        }
        return;
    }
    const auto made = create_tokens(b, entry.controller, card_ref(instruction.token), std::max(instruction.amount, 1));
    permanent* equipment = find_permanent(b, entry.source_object_id);
    // "Then attach this to it": only the same Equipment, onto a token still there as a creature. An
    // Equipment that is a creature is unattached by state-based actions straight after (301.5c).
    if (!equipment || made.empty()) return;
    const permanent* token = find_permanent(b, made.back());
    if (token && current_has_type(b, *token, card_type::creature)) attach(b, *equipment, token->id);
}
