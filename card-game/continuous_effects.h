#pragma once

#include "continuous_effect_types.h"

#include <optional>
#include <vector>

struct Battle;
struct permanent;

struct permanent_characteristics {
    std::vector<card_type> types;
    std::vector<std::string> subtypes;
    color_mask colors = 0;
    std::vector<keyword> keywords;
    std::vector<protection> protections;
    bool printed_abilities = true;
    combat_stats stats{};

    bool has_type(card_type type) const;
    bool has_subtype(const std::string& subtype) const;
    bool has_keyword(keyword ability) const;
};

bool add_continuous_effect(Battle& b, const continuous_effect& effect);
namespace engine_detail {
void remove_noncreatures_from_combat(Battle& b);
}
void expire_continuous_effects(Battle& b);
void expire_until_turn_of(Battle& b, int player);
class current_view {
public:
    current_view(const Battle& b, const permanent& object);
    bool has_type(card_type type) const;
    bool has_subtype(const std::string& subtype) const;
    bool has_keyword(keyword ability) const;
    color_mask colors() const;
    const std::vector<protection>& protections() const;
    bool printed_abilities() const;
    combat_stats stats() const;
    const permanent& object() const { return object_; }

private:
    const permanent_characteristics& computed(layer last) const;

    const Battle& b_;
    const permanent& object_;
    unsigned touched_ = 0;
    mutable std::optional<permanent_characteristics> computed_;
    mutable layer computed_to_ = layer::type;
};

permanent_characteristics current_characteristics(const Battle& b, const permanent& object);
permanent_characteristics entering_characteristics(const Battle& b, const permanent& object);
bool current_has_type(const Battle& b, const permanent& object, card_type type);
bool current_has_subtype(const Battle& b, const permanent& object, const std::string& subtype);
bool current_has_keyword(const Battle& b, const permanent& object, keyword ability);
bool has_printed_abilities(const Battle& b, const permanent& object);
