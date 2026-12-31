#pragma once

#include "continuous_effect_types.h"
#include "zone_replacement_rule.h"
#include "draw_rule.h"
#include "trigger_condition.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

enum class mana_color { white, blue, black, red, green };

struct hybrid_symbol {
    mana_color first;
    mana_color second;
    bool operator==(const hybrid_symbol& other) const { return first == other.first && second == other.second; }
};

struct mana_cost {
    
    int generic_cost = 0;

    int w_cost = 0;
    int u_cost = 0;
    int b_cost = 0;
    int r_cost = 0;
    int g_cost = 0;

    int colorless_cost = 0;

    std::vector<hybrid_symbol> hybrid{};
    std::array<int, 5> phyrexian{};
    int x_count = 0;
    
    int mana_value () const {
        int value = generic_cost + w_cost + u_cost + b_cost + r_cost + g_cost + colorless_cost +
                    static_cast<int>(hybrid.size());
        for (int count : phyrexian) value += count;
        return value;
    };

    int phyrexian_count() const {
        int count = 0;
        for (int each : phyrexian) count += each;
        return count;
    }

    bool is_plain() const { return hybrid.empty() && phyrexian_count() == 0 && x_count == 0; }
    bool is_free() const { return mana_value() == 0 && x_count == 0; }

    mana_cost with_x(int x) const {
        mana_cost result = *this;
        result.generic_cost += x * x_count;
        result.x_count = 0;
        return result;
    }

    mana_cost& operator+=(const mana_cost& other) {
        generic_cost += other.generic_cost;
        w_cost += other.w_cost;
        u_cost += other.u_cost;
        b_cost += other.b_cost;
        r_cost += other.r_cost;
        g_cost += other.g_cost;
        colorless_cost += other.colorless_cost;
        hybrid.insert(hybrid.end(), other.hybrid.begin(), other.hybrid.end());
        for (std::size_t i = 0; i < phyrexian.size(); ++i) phyrexian[i] += other.phyrexian[i];
        x_count += other.x_count;
        return *this;
    }

    bool operator==(const mana_cost& other) const {
        return generic_cost == other.generic_cost && w_cost == other.w_cost && u_cost == other.u_cost &&
               b_cost == other.b_cost && r_cost == other.r_cost && g_cost == other.g_cost &&
               colorless_cost == other.colorless_cost && hybrid == other.hybrid &&
               phyrexian == other.phyrexian && x_count == other.x_count;
    }
};

enum class effect_event {
    cast, enters, enters_tapped, dies, upkeep, attacks, activated,
    put_into_graveyard_from_battlefield,
    other_creature_dies, other_creature_you_control_enters, land_you_control_enters,
    triggered,
    reflexive,
    delayed
};
constexpr std::size_t effect_event_count = static_cast<std::size_t>(effect_event::delayed) + 1;
enum class effect_action {
    damage, draw, gain_life, destroy, adjust_stats, counter, exile, exile_return, exile_return_transformed, create_emblem, no_maximum_hand_size, reflexive_trigger, sacrifice_unchosen, change_control, search_library,
    return_graveyard_to_battlefield, return_graveyard_to_owner_battlefield, return_graveyard_to_hand,
    exile_graveyard_card, graveyard_to_library_top, graveyard_to_library_bottom, exile_graveyard, mill,
    graveyard_to_bottom,
    grant_temporary_cast, apply_continuous, prevent_damage, prevent_combat_damage,
    damage_unpreventable, skip_next_draw, replace_next_draw_with_life, lose_life, add_mana,
    discard_random, untap_source,
    sacrifice_source,
    library_look,
    source_to_library_top,
    discard,
    discard_chosen,
    look_hand,
    discard_hand,
    return_to_hand,
    put_from_hand,
    sacrifice,
    tap_chosen_for_damage,
    untap_chosen,
    return_top_graveyard_creature,
    attach,
    prepare,
    transform,
    sacrifice_it,
    exile_it,
    return_it,
    put_counters,
    double_counters,
    create_token,
    remove_counters,
    source_to_opponent,
    top_to_hand,
    into_library,
    exile_chosen,
    return_linked,
    schedule,
    look_library_top,
    look_random_hand,
    shuffle_self_into_library,
    exile_self,
    shuffle_hand_graveyard,
    exile_hand,
    extra_turn,
    grant_trigger,
    remove_counter_or_sacrifice,
    win_game,
    tap,
    untap,
    tap_or_untap,
    hand_to_library_top,
    explore,
    fight,
    sorceries_as_flash,
    cant_block,
    cant_be_blocked,
    exile_library_top,
    exile_graveyard_random,
    return_it_to_hand,
    copy_spell,
    cast_exiled,
    graveyard_retrace,
    top_to_bottom,
    exile_library,
    shuffle_hand_into_library,
    separate_piles,
    gain_level,
    flip_coin,
    pay_mana,
    remove_counters_for_mana,
    player_protection,
    become_monarch,
    create_linked_token,
    create_token_copy,
    return_it_from_graveyard,
    shuffle_it_into_library,
    owner_shuffles_graveyard,
    play_from_graveyard,
    exile_instead_of_graveyard,
    event_object_damage,
    vote_exile,
    enchant,
    return_and_attach,
    sacrifice_returned,
    create_token_attach,
    exchange_control,
    emblem_grant_keyword,
    endure,
    amass,
    spell_to_library,
    sacrifice_put_unless_pays,
    attach_to_source,
    return_self_attach,
    gain_ability,
    unattach,
    become_copy,
    get_energy,
    pay_energy,
    monstrosity,
    no_life_gain,
    become_saddled,
    warp_exile,
    miracle,
    cascade,
    proliferate,
    play_hidden,
    exile_it_from_graveyard,
    linked_to_battlefield,
    linked_to_graveyard,
    play_marked_exiled,
    shuffle_library,
    damage_cant_be_prevented,
    destroy_chosen_random,
    assigns_damage_by_toughness,
    attacks_player_this_combat,
    grant_sacrifice_mana,
    oath_reveal,
    weld,
    keep_cards_exile_rest,
    let_controller_draw,
    mill_for_life_loss,
    enter_attacking,
    cast_discarded,
    incubate,
    additional_combat,
    get_experience,
    return_this_card,
    random_permanent_copy,
    exile_own_graveyard,
    copy_new_tokens,
    reveal_top_land,
    copy_chosen_token,
    return_it_tapped,
    grant_lasting_trigger,
    roll_for_red_mana,
    exile_until_nonland_cast,
    poison_event_amount,
    reveal_two_opponent_chooses,
    silver_to_hand,
    airbend,
    animate_lands,
    choose_fighter,
    fighters_fight,
    pay_one_repeatedly,
    permanent_to_library,
    adapt,
    exile_hand_or_chosen,
    widow_exile,
    name_card_reveal,
    copy_trigger,
    manifest_dread,
    nantuko_landfall,
    extra_land_play,
    exhume,
    split_top_three,
    cast_from_own_graveyard,
    untap_put,
    tap_stun,
    mill_repeat,
    unearth,
    graveyard_choice_to_hand,
    cast_or_take_searched,
    phase_out,
    grist_mill,
    exile_three_cast_one,
    exile_copyable,
    cast_copy_of_this,
    note_mana
};

enum class impulse_play { none, cast, play };
enum class impulse_duration { end_of_turn, end_of_your_next_turn, while_exiled, your_next_end_step };

enum class exile_link {
    none,
    until_source_leaves,
    exiled_with_source,
    until_opponent_monarch
};

constexpr int copy_exile_ability_index = 900;

struct card;
enum class target_kind {
    none, any, creature, player, you, opponent, each_creature, each_permanent, each_opponent, spell,
    graveyard_card, own_graveyard_card, graveyard_creature, own_graveyard_creature,
    graveyard_permanent, own_graveyard_permanent, exile_card, permanent,
    each_player,
    targeting_object,
    self,
    target_controller,
    target_opponent,
    event_object,
    previous_target,
    ability,
    countered_source,
    created_token,
    event_targets,
    attached,
    spell_or_ability,
    event_player,
    event_attackers,
    spell_or_permanent
};

constexpr bool is_graveyard_card_target(target_kind kind) {
    return kind == target_kind::graveyard_card || kind == target_kind::own_graveyard_card ||
           kind == target_kind::graveyard_creature || kind == target_kind::own_graveyard_creature ||
           kind == target_kind::graveyard_permanent || kind == target_kind::own_graveyard_permanent;
}
enum class keyword {
    flying, haste, trample, vigilance, deathtouch,
    reach,
    defender,
    menace,
    lifelink,
    indestructible,
    hexproof,
    shroud,
    flash,
    first_strike,
    double_strike,
    battle_cry,
    prowess,
    exalted,
    ravenous,
    unblockable,
    shadow,
    storm,
    persist,
    infect,
    cant_be_countered,
    flash_sacrifice,
    reconfigure,
    devoid,
    cascade,
    ascend,
    improvise,
    daybound,
    nightbound
};

enum class card_type {
    creature,
    instant,
    sorcery,
    land,
    artifact,
    enchantment,
    planeswalker,
    kindred
};

enum class card_supertype { basic, legendary, snow, world, ongoing };

enum class filter_stat { mana_value, power, toughness, power_plus_toughness };
struct stat_bound {
    filter_stat stat = filter_stat::mana_value;
    bool at_most = true;
    int limit = 0;
    bool of_x = false;
    bool operator==(const stat_bound& other) const {
        return stat == other.stat && at_most == other.at_most && limit == other.limit && of_x == other.of_x;
    }
};
enum class filter_controller { any, you, opponent };

struct target_alternative {
    std::vector<card_type> types{};
    std::vector<card_type> excluded_types{};
    std::vector<card_supertype> supertypes{};
    std::vector<card_supertype> excluded_supertypes{};
    color_mask colors = 0;
    color_mask excluded_colors = 0;
    std::vector<stat_bound> bounds{};
    filter_controller controller = filter_controller::any;
    std::optional<bool> tapped = std::nullopt;
    std::optional<bool> token = std::nullopt;
    std::optional<bool> attacking = std::nullopt;
    std::vector<std::string> subtypes{};
    std::optional<bool> colored = std::nullopt;
    std::vector<keyword> keywords{};
    std::optional<mana_cost> exact_cost{};
    bool plus_one_counter = false;
    bool toughness_over_power = false;
    std::vector<std::string> excluded_subtypes{};
    bool another = false;
};

struct target_filter {
    std::vector<target_alternative> alternatives{};
    bool another = false;
    bool empty() const { return alternatives.empty(); }
    bool uses_x() const {
        for (const auto& alternative : alternatives)
            for (const auto& bound : alternative.bounds)
                if (bound.of_x) return true;
        return false;
    }
    target_filter with_x(int x) const {
        target_filter result = *this;
        for (auto& alternative : result.alternatives)
            for (auto& bound : alternative.bounds)
                if (bound.of_x) bound.limit = x;
        return result;
    }
};
enum class search_destination { hand, battlefield, library_top, graveyard, exile };

constexpr bool is_battlefield_type(card_type type) {
    return type == card_type::land || type == card_type::creature || type == card_type::artifact ||
           type == card_type::enchantment || type == card_type::planeswalker;
}

struct library_search_spec {
    std::optional<card_type> type = std::nullopt;
    std::optional<card_supertype> supertype = std::nullopt;
    std::string subtype{};
    search_destination destination = search_destination::hand;
    bool enters_tapped = false;
    bool face_down = false;
    int count = 1;
    target_filter filter{};
    bool keep_exile_rest = false;
    std::optional<int> mana_value{};

    bool finds_only_permanents() const {
        if (type && is_battlefield_type(*type)) return true;
        return !filter.empty() && std::all_of(filter.alternatives.begin(), filter.alternatives.end(),
            [](const target_alternative& alternative) {
                return std::any_of(alternative.types.begin(), alternative.types.end(), is_battlefield_type);
            });
    }

    bool valid_destination() const {
        if (enters_tapped && destination != search_destination::battlefield) return false;
        return destination != search_destination::battlefield || finds_only_permanents();
    }
};

enum class look_mode {
    scry,
    surveil,
    arrange,
    take,
};

struct library_look_spec {
    look_mode mode = look_mode::scry;
    int take = 0;
    target_filter filter{};
    bool take_optional = false;
    bool bottom_random = false;
    bool may_shuffle = false;
    bool rest_to_graveyard = false;
    bool mill_first = false;
    bool take_to_top = false;
    bool one_per_card_type = false;
    bool take_to_battlefield = false;
    bool take_tapped = false;
    bool hideaway = false;
};

struct temporary_cast_spec {
    std::optional<mana_cost> alternate_cost = std::nullopt;
    bool exile_on_leave_stack = false;
    bool plain_cast = false;
};

enum class effect_condition {
    none,
    threshold,
    no_threshold,
    if_you_did,
    kicked,
    not_kicked,
    target_matches,
    delirium,
    no_delirium,
    alternative_paid,
    city_blessing,
    opponent_lost_life,
    source_counters_at_least,
    no_source_counters,
    controls_at_least,
    graveyard_at_least,
    target_card_matches,
    revolt,
    library_empty,
    nth_resolution,
    not_nth_resolution,
    target_mv_at_most_colors_spent,
    source_matches,
    if_you_didnt,
    lost_flip,
    won_flip,
    no_target_chosen,
    monarch,
    it_returned_to_you,
    not_escaped,
    sacrificed_matches,
    looked_at_library,
    another_target,
    source_saddled,
    source_not_saddled,
    library_at_most,
    target_was_yours,
    cards_drawn_at_least,
    life_at_most,
    exiled_creature,
    discarded_nonland,
    cast_from_exile,
    not_cast_from_exile,
};

enum class special_amount {
    none,
    graveyard_creatures,
    exiled_creatures,
    hand_size,
    half_x,
    mana_spent,
    returned
};

enum class continuous_duration {
    end_of_turn,
    indefinite,
    while_source
};

struct mana_options { std::vector<mana_cost> options; };
struct card_choice_spec { target_filter filter; };

enum class spell_destination { graveyard, library_top, hand, exile };
struct counter_spec {
    std::optional<mana_cost> unless_pays{};
    bool unless_discards = false;
    int unless_pays_life = 0;
    spell_destination destination = spell_destination::graveyard;
};

using effect_details = std::variant<std::monostate, library_search_spec, temporary_cast_spec, continuous_change,
                                    library_look_spec, mana_options, card_choice_spec, counter_spec>;

struct effect {
    effect_event event = effect_event::cast;
    effect_action action = effect_action::damage;
    int amount = 0;
    target_kind target = target_kind::none;
    int ability_index = 1;
    bool amount_is_x = false;
    bool amount_is_target_mana_value = false;
    bool amount_is_recipient_artifacts = false;
    bool amount_is_target_power = false;
    bool amount_is_moved_mana_value = false;
    bool amount_is_source_power = false;
    bool amount_is_half_library = false;
    bool amount_is_count = false;
    bool amount_is_discarded = false;
    bool amount_is_discarded_nonland = false;
    bool amount_is_discarded_card_types = false;
    bool amount_is_storm = false;
    bool amount_is_replicate = false;
    bool divided = false;
    target_filter count_filter{};
    int amount_multiplier = 1;
    int amount_kicked = 0;
    bool amount_is_event_amount = false;
    bool amount_is_recipient_hand = false;
    std::string counter_kind{};
    int token_card_id = 0;
    std::shared_ptr<const card> token{};
    bool token_tapped = false;
    bool token_attacking = false;
    bool target_optional = false;
    int target_group = 0;
    std::optional<keyword> then_gains{};
    bool then_gains_until_end_of_turn = false;
    bool until_your_next_turn = false;
    bool then_delayed = false;
    int delayed_index = 0;
    exile_link link = exile_link::none;
    trigger_step delay_step = trigger_step::end;
    bool delay_your_main = false;
    effect_condition condition = effect_condition::none;
    target_filter condition_filter{};
    int condition_count = 0;
    int mode = 0;
    target_filter filter{};
    bool optional = false;
    impulse_play then_play = impulse_play::none;
    impulse_duration then_play_until = impulse_duration::end_of_turn;
    bool then_play_free = false;
    int then_play_cost_increase = 0;
    bool then_play_by_owner = false;
    bool exiled_face_down = false;
    effect_details details{};
    bool amount_is_colors_spent = false;
    bool exile_if_dies = false;
    continuous_duration duration = continuous_duration::end_of_turn;
    int while_source_id = 0;
    std::vector<std::string> then_subtypes{};
    bool amount_is_source_counters = false;
    bool amount_is_over_fewest = false;
    bool amount_is_devotion = false;
    bool targets_x = false;
    bool mana_until_end_of_combat = false;
    std::optional<card_type> copy_add_type{};
    bool copy_keeps_ability = false;
    bool copy_for_others = false;
    std::optional<int> copy_power{};
    std::optional<int> copy_toughness{};
    bool copy_no_mana_cost = false;
    std::optional<color_mask> copy_colors{};
    std::vector<std::string> copy_subtypes{};
    bool amount_is_energy_paid = false;
    bool amount_plus_sacrificed = false;
    bool connive = false;
    std::optional<combat_stats> then_stats{};
    bool then_not_creature = false;
    bool amount_is_event_counters = false;
    bool amount_is_graveyard_types = false;
    bool amount_is_half_life = false;
    bool linked_one = false;
    int group_mana_value = -1;
    bool amount_is_exiled = false;
    bool amount_is_experience = false;
    bool amount_is_one_plus_sacrificed = false;
    bool amount_is_draws_minus_one = false;
    special_amount special = special_amount::none;
    bool any_targets = false;
    bool graveyard_this_turn = false;

    effect() = default;
    effect(effect_event event, effect_action action, int amount = 0, target_kind target = target_kind::none,
           int ability_index = 1)
        : event(event), action(action), amount(amount), target(target), ability_index(ability_index) {}

    const library_search_spec* search() const { return std::get_if<library_search_spec>(&details); }
    const temporary_cast_spec* temporary_cast() const { return std::get_if<temporary_cast_spec>(&details); }
    const continuous_change* continuous() const { return std::get_if<continuous_change>(&details); }
    const library_look_spec* look() const { return std::get_if<library_look_spec>(&details); }
    library_search_spec* search() { return std::get_if<library_search_spec>(&details); }
    temporary_cast_spec* temporary_cast() { return std::get_if<temporary_cast_spec>(&details); }
    continuous_change* continuous() { return std::get_if<continuous_change>(&details); }
    library_look_spec* look() { return std::get_if<library_look_spec>(&details); }
    const std::vector<mana_cost>& mana() const {
        static const std::vector<mana_cost> none;
        const auto* found = std::get_if<mana_options>(&details);
        return found ? found->options : none;
    }
    const counter_spec& counter() const {
        static const counter_spec plain;
        const auto* found = std::get_if<counter_spec>(&details);
        return found ? *found : plain;
    }
    const target_filter& card_choice() const {
        static const target_filter any;
        const auto* found = std::get_if<card_choice_spec>(&details);
        return found ? found->filter : any;
    }
};

struct sacrifice_requirement {
    target_filter filter{};
    bool another = false;
    bool repeated = false;
};

enum class activation_condition_kind {
    none,
    control_subtype,
    entered_this_turn_or_control_basic,
    exactly_seven_cards_in_hand,
    control_artifacts_at_least,
    your_turn,
    attached,
    delirium,
    attacked_this_turn,
    control_matching,
    no_charge_counters
};

struct activation_condition {
    activation_condition_kind kind = activation_condition_kind::none;
    std::vector<std::string> subtypes{};
    int count = 0;
    target_filter filter{};
};

struct activated_ability {
    int index = 1;
    mana_cost mana;
    bool tap_source = false;
    bool sacrifice_source = false;
    std::vector<sacrifice_requirement> sacrifices{};
    bool return_source_to_hand = false;
    bool sorcery_speed = false;
    int life = 0;
    activation_condition condition{};
    bool from_hand = false;
    std::optional<target_filter> tap_filter{};
    bool waterbend = false;
    bool stays_in_graveyard = false;
    bool ninjutsu = false;
    bool from_graveyard = false;
    std::string remove_counter_kind{};
    int remove_counter_count = 0;
    int discard_cost = 0;
    int exile_graveyard_cost = 0;
    std::optional<int> loyalty{};
    bool loyalty_x = false;
    int crew = 0;
    int level_up = 0;
    bool exhaust = false;
    bool once_each_turn = false;
    bool saddle = false;
    target_filter cost_reduction_filter{};
    int gained = 0;
    bool exile_source = false;
    std::optional<target_filter> return_filter{};
    std::string x_from_counters{};
    bool from_exile = false;
    int exile_hand_cost = 0;
};

enum class mana_multiplier { one, creatures_you_control, artifacts_you_control, charge_counters };

enum class mana_restriction {
    none,
    artifact_spells,
    legendary_spells_uncounterable,
    not_nonartifact_spells,
    creature_spells_haste,
};

enum class mana_variable {
    none,
    imprinted_colors,
    noted_mana,
    luck_counter,
    source_power
};

struct mana_ability {
    int index = 1;
    mana_cost cost{};
    bool tap_source = true;
    int life = 0;
    bool sacrifice_source = false;
    std::vector<sacrifice_requirement> sacrifices{};
    bool exile_from_hand = false;
    int self_damage = 0;
    bool discard_hand = false;
    std::vector<mana_cost> options;
    bool exert = false;
    mana_multiplier multiplier = mana_multiplier::one;
    mana_restriction restriction = mana_restriction::none;
    activation_condition condition{};
    std::string remove_counter_kind{};
    int remove_counter_count = 0;
    bool sacrifice_if_no_counters = false;
    mana_variable variable = mana_variable::none;
    bool exhaust = false;
    bool once_per_turn = false;
    int gained = 0;
    std::optional<target_filter> tap_cost{};
};

struct triggered_ability {
    trigger_condition condition;
    target_filter filter{};
    effect_event effects = effect_event::triggered;
    int ability_index = 1;
    int if_controls_count = 0;
    target_filter if_controls_filter{};
    bool granted = false;
    bool once_per_batch = false;
    int if_graveyard_count = 0;
    bool targets_permanent = false;
    int class_level = 0;
    target_filter if_source_filter{};
    std::string if_source_counter{};
    enum class monarch_rule { none, you_attacked, attacked } monarch = monarch_rule::none;
    bool from_graveyard = false;
    int gained = 0;
    bool sticker_goblin = false;
    bool if_cast_noncreature = false;
    bool if_gained_life = false;
    bool equipped_has = false;
    bool if_card_left_graveyard = false;
    bool by_spell = false;
    bool if_delirium = false;
    int if_cards_drawn = 0;
    bool fewer_creatures = false;
};

enum class static_effect {
    adjust_stats,
    grant_keyword,
    extra_land_plays,
    cost_increase,
    attacks_each_combat,
    doesnt_untap,
    instant_speed_loyalty,
    crew_bonus,
    blocks_only_flying,
    prevent_damage_to_self,
    play_lands_from_graveyard,
    draw_limit,
    sorcery_speed_casting,
    become_creature,
    add_subtype,
    min_blockers,
    cant_be_blocked_by,
    combat_damage_unpreventable,
    power_equals_count,
    double_tokens,
    domain_cost_reduction,
    stats_equal_domain,
    stats_equal_graveyard_types,
    extra_produced_mana_when_tapped,
    extra_mana_when_tapped,
    grant_retrace,
    grant_escape,
    cant_cast_spells,
    ability_cost_reduction,
    grant_graveyard_cast,
    cant_activate_named,
    ability_cost_increase,
    extra_draws,
    connive_extra_draw,
    damage_heals,
    spells_cant_be_countered,
    play_from_library_top,
    no_forced_discard,
    blocks_with_spirits,
    graveyard_spell_reduction,
    grant_mayhem,
    begins_on_battlefield,
    cost_reduction,
    cost_reduction_not_from_hand,
    affinity,
    no_legend_rule,
    no_max_hand_size,
    cast_from_library_top,
    noncombat_damage_as_counters,
    lend_exiled_abilities,
    paint_everything
};
enum class static_condition { none, delirium, entered_this_turn, control, hand_at_most, your_turn,
                              your_turn_with_loyalty,
                              level, linked_card_types,
                              gained,
                              graveyard_matching };

struct static_ability {
    static_effect effect = static_effect::adjust_stats;
    bool affects_self = false;
    bool affects_attached = false;
    target_filter filter{};
    continuous_change change{};
    int amount = 0;
    target_filter spell_filter{};
    trigger_player player = trigger_player::any;
    static_condition condition = static_condition::none;
    target_filter condition_filter{};
    int condition_count = 0;
    int condition_max = -1;
    int position = 0;
    target_filter object_filter{};
    mana_cost mana{};
    bool chosen_name = false;
    bool no_minimum = false;
    bool own_graveyard = false;
};

inline unsigned static_layers(const static_ability& ability) {
    switch (ability.effect) {
        case static_effect::adjust_stats:
        case static_effect::grant_keyword:
        case static_effect::add_subtype: return layer_bit(operation_layer(ability.change.operation));
        case static_effect::become_creature: return layer_bit(layer::type) | layer_bit(layer::base_stats);
        case static_effect::paint_everything: return layer_bit(layer::color);
        case static_effect::power_equals_count:
        case static_effect::stats_equal_domain:
        case static_effect::stats_equal_graveyard_types: return layer_bit(layer::base_stats);
        default: return 0;
    }
}

const triggered_ability* preset_trigger(effect_event event);

enum class cost_option_kind { alternative, evoke, kicker, delve, buyback, dash, replicate, multikicker, squad, warp,
                              plot, miracle, splice, overload,
                              bestow,
                              foretell, impending };
inline bool is_counted_cost(cost_option_kind kind) {
    return kind == cost_option_kind::replicate || kind == cost_option_kind::multikicker ||
           kind == cost_option_kind::squad;
}
enum class cost_option_condition { none, not_your_turn, your_turn, control, first_spell_this_game };
struct cost_option {
    int position = 0;
    cost_option_kind kind = cost_option_kind::alternative;
    mana_cost mana{};
    int life = 0;
    int exile_from_hand = 0;
    target_filter exile_filter{};
    int return_to_hand = 0;
    target_filter return_filter{};
    int collect_evidence = 0;
    int sacrifice = 0;
    target_filter sacrifice_filter{};
    cost_option_condition condition = cost_option_condition::none;
    target_filter condition_filter{};
    bool emerge = false;
    int time_counters = 0;
};

enum class additional_cost_kind { sacrifice, discard, exile_graveyard, life };
struct additional_cost {
    int position = 0;
    additional_cost_kind kind = additional_cost_kind::discard;
    int amount = 1;
    target_filter filter{};
};

struct graveyard_casting {
    mana_cost cost;
    bool exile_on_leave_stack = false;
    int escape_exiles = 0;
    std::optional<target_filter> sacrifice_filter{};
    bool by_bestow = false;
    int escape_types = 0;
};

enum class face_kind { none, adventure, prepare, transform, modal, split };
inline bool castable_back(face_kind kind) { return kind == face_kind::modal || kind == face_kind::split; }

struct card{
    int id = 0;
    bool token = false;
    bool is_face = false;
    face_kind face = face_kind::none;
    int face_card_id = 0;
    std::shared_ptr<const card> face_card{};
    bool enters_prepared = false;
    face_kind face_of = face_kind::none;
    int front_mana_value = -1;
    int mana_value() const { return front_mana_value >= 0 ? front_mana_value : cost.mana_value(); }
    bool transforms() const {
        return (face == face_kind::transform || face == face_kind::modal) && face_card && face_card->is_permanent();
    }
    bool has_battlefield_back() const { return transforms() || has_land_back(); }
    bool has_land_back() const { return face == face_kind::modal && face_card && face_card->has_type(card_type::land); }
    bool creature_elsewhere = false;
    std::vector<effect> overload_effects{};
    bool bestowed = false;
    bool overloaded = false;
    color_mask color_indicator = 0;

    mana_cost cost;
    std::string card_name;
    std::string rules_text;
    std::vector<card_type> types;
    std::vector<card_supertype> supertypes{};
    std::vector<std::string> subtypes{};
    mana_cost produces;

    std::optional<int> power;
    std::optional<int> toughness;
    int loyalty = 0;

    bool has_type(card_type t) const {
        return std::find(types.begin(), types.end(), t) != types.end();
    }

    bool has_supertype(card_supertype t) const {
        return std::find(supertypes.begin(), supertypes.end(), t) != supertypes.end();
    }

    bool has_subtype(const std::string& t) const {
        return std::find(subtypes.begin(), subtypes.end(), t) != subtypes.end();
    }

    bool is_permanent() const {
        return has_type(card_type::creature) || has_type(card_type::artifact) ||
               has_type(card_type::enchantment) || has_type(card_type::planeswalker);
    }

    std::vector<effect> effects;
    std::vector<activated_ability> activated_abilities{};
    std::vector<mana_ability> mana_abilities{};
    std::vector<triggered_ability> triggers{};
    std::vector<sacrifice_requirement> additional_sacrifices{};
    bool x_life_cost = false;
    std::vector<additional_cost> additional_costs{};
    std::vector<additional_cost> additional_choices{};
    std::optional<graveyard_casting> cast_from_graveyard = std::nullopt;
    std::vector<protection> protections{};
    std::vector<cost_option> cost_options{};
    struct mode_rule {
        int count = 0;
        int choose_min = 1;
        int choose_max = 1;
        bool repeatable = false;
        int escalate_discard = 0;
        bool kicker_picks = false;
        bool max_is_x = false;
        target_filter more_if_controls{};
    };
    std::optional<mode_rule> modes{};
    struct ability_mode_rule {
        effect_event event = effect_event::triggered;
        int ability_index = 1;
        mode_rule rule{};
    };
    std::vector<ability_mode_rule> ability_modes{};
    int final_chapter = 0;
    const cost_option* cost_option_at(int position) const {
        for (const auto& option : cost_options)
            if (option.position == position) return &option;
        return nullptr;
    }
    std::vector<keyword> keywords;
    std::vector<std::pair<std::string, int>> entering_counters{};
    std::vector<std::string> entering_counters_x{};
    std::vector<std::string> entering_counters_per_color{};
    std::vector<std::string> entering_counters_per_delved{};
    std::vector<zone_replacement_rule> zone_replacements{};
    struct copy_entry_rule {
        bool from_graveyard = false;
        target_filter filter{};
        std::optional<card_type> add_type{};
        bool keep_name = false;
        bool keep_stats = false;
        bool add_own_subtypes = false;
        bool exile_copied = false;
        bool add_own_keywords = false;
    };
    std::optional<copy_entry_rule> enters_as_copy{};
    struct entry_choice_rule {
        entry_choice_kind kind = entry_choice_kind::player;
        target_filter name_filter{};
        bool look_opponent_hand = false;
    };
    std::optional<entry_choice_rule> entry_choice{};
    enum class companion_condition { none, permanents_mv_at_most, nonland_names_differ, permanents_have_activated_abilities };
    companion_condition companion = companion_condition::none;
    int companion_amount = 0;
    std::vector<draw_rule> draw_replacements{};
    bool doesnt_untap = false;
    std::vector<static_ability> statics{};
    bool has_keyword(keyword k) const {
        return std::find(keywords.begin(), keywords.end(), k) != keywords.end();
    }
};

struct target_spec {
    target_kind kind = target_kind::none;
    target_filter filter{};
    int excluded_id = 0;
    int source_object_id = 0;
    color_mask source_colors = 0;
    bool source_is_spell = false;
    bool optional = false;
    int group = 0;
    bool source_instant = false;
    bool owner_controls_previous = false;
    int group_mana_value = -1;
    bool own_trigger = false;
    bool graveyard_this_turn = false;
    bool settled = false;
};

color_mask cost_colors(const mana_cost& cost);
inline color_mask printed_colors(const card& c) {
    return (c.has_keyword(keyword::devoid) ? color_mask{0} : cost_colors(c.cost)) | c.color_indicator;
}

card load_card(const std::string& database_path,
               const std::string& card_name);

card overloaded_definition(const card& definition);
card bestowed_definition(const card& definition);
card battlefield_form(const card& definition);
std::vector<card> load_all_cards(const std::string& database_path);
mana_cost parse_mana_cost(std::string_view text);
std::string describe_action(const effect& e);

std::vector<card> load_deck(const std::string& database_path, const std::string& deck_name);

struct cube_catalog_entry {
    int source_line;
    std::string list_name;
    std::string oracle_id;
    std::string canonical_name;
    std::string layout;
    std::string reference_url;
    std::optional<int> gameplay_card_id;
};

std::vector<cube_catalog_entry> load_cube_catalog(const std::string& database_path);
