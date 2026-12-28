#include "player_view.h"

#include "hand_choice.h"
#include "zones.h"

#include <algorithm>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
bool has_id(const std::vector<int>& ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

template <class Card>
Card shown(const card_instance& object) {
    Card result;
    result.id = object.id;
    result.owner = object.identity.owner;
    result.name = object.source->card_name;
    result.definition = object.source;
    return result;
}

visible_permanent show_permanent(const Battle& b, const permanent& object, int viewer) {
    auto result = shown<visible_permanent>(object);
    result.controller = object.controller;
    result.lent = lent_abilities(b, object);
    result.token = object.source->token;
    result.copied = object.copied;
    result.transformed = object.transformed;
    result.manifested = object.manifested;
    if (object.manifested) {
        if (object.controller == viewer) result.real_definition = object.whole_card;
    } else if (object.copied) {
        result.real_definition = object.uncopied;
    } else if (object.transformed || object.bestowed) {
        result.real_definition = object.whole_card;
    } else {
        result.real_definition = object.source;
    }
    result.real_name = result.real_definition->card_name;
    result.now = current_characteristics(b, object);
    result.now.stats = {current_power(b, object), current_toughness(b, object)};
    result.damage = object.damage_marked;
    result.tapped = object.tapped;
    result.summoning_sick = object.summoning_sick;
    result.counters = object.counters;
    result.attached_to = object.attached_to;
    result.enchanted_card = object.enchanted_card;
    result.attacking = object.attacking;
    result.attacking_planeswalker = object.attacking ? object.attacking_planeswalker : 0;
    result.blocking = std::max(object.blocking_id, 0);
    result.blocked = object.blocked;
    result.x = object.x;
    result.kicked = object.kicked;
    result.evoked = object.evoked;
    result.dashed = object.dashed;
    result.warped = object.warped;
    result.escaped = object.escaped;
    result.impending = object.impending;
    result.unearthed = object.unearthed;
    result.monstrous = object.monstrous;
    result.prepared = object.prepared;
    result.bestowed = object.bestowed;
    const auto this_turn = [&](int turn) { return turn > 0 && turn == b.turn_number; };
    result.saddled = this_turn(object.saddled_turn);
    result.attacked_this_turn = this_turn(object.attacked_turn);
    result.loyalty_used = this_turn(object.loyalty_turn);
    result.class_level = object.class_level;
    result.exerted_by = object.exerted_by;
    result.used_abilities = object.exhausted_abilities;
    for (const auto& [index, turn] : object.ability_turns)
        if (this_turn(turn)) result.used_abilities.push_back(index);
    result.used_mana_abilities = object.exhausted_mana_abilities;
    for (const auto& [index, turn] : object.mana_ability_turns)
        if (this_turn(turn)) result.used_mana_abilities.push_back(index);
    result.chosen_player = object.chosen_player;
    result.chosen_name = object.chosen_name;
    result.noted_mana = object.noted_mana;
    result.entered_turn = object.entered_turn;
    return result;
}

visible_stack_entry show_entry(const stack_entry& entry) {
    visible_stack_entry result;
    result.id = entry.id;
    result.kind = entry.kind;
    result.controller = entry.controller;
    result.name = entry.source->card_name;
    result.definition = entry.source;
    result.event = entry.event;
    result.ability_index = entry.ability_index;
    result.source_object_id = entry.source_object_id;
    result.targets = entry.targets;
    result.division = entry.division;
    result.modes = entry.modes;
    result.x = entry.x;
    result.kicked = entry.kicked;
    result.evoked = entry.evoked;
    result.dashed = entry.dashed;
    result.warped = entry.warped;
    result.escaped = entry.escaped;
    result.cast_from_exile = entry.cast_from_exile;
    result.impending = entry.time_counters > 0;
    result.copy = entry.copy;
    result.bought_back = entry.bought_back;
    result.uncounterable = entry.uncounterable;
    result.amount = entry.event_amount;
    result.storm_count = entry.storm_count;
    result.replicate = entry.replicate;
    return result;
}

visible_player show_player(const Battle& b, int player, int viewer) {
    const Player& from = b.players[player];
    visible_player result;
    result.life = from.life;
    result.poison = from.poison;
    result.energy = from.energy;
    result.experience = from.experience;
    result.city_blessing = from.city_blessing;
    result.monarch = b.monarch == player;
    result.mana = from.mana;
    result.combat_mana = from.combat_mana;
    result.restricted = from.restricted_mana;
    result.hand_size = static_cast<int>(from.hand.size());
    result.library_size = static_cast<int>(from.library.size());
    const auto known = player == viewer ? std::vector<int>{} : known_hand_cards(b, viewer);
    for (const auto& object : from.hand) {
        if (player != viewer && !has_id(known, object.id)) continue;
        result.hand.push_back(shown<visible_hand_card>(object));
        if (player == viewer) result.hand.back().seen_by_opponent = has_id(from.hand_seen_by_opponent, object.id);
        else result.hand.back().id = 0;   // it would tell which of two equal cards was played
    }
    // Where a card is in the opponent's hand says nothing the viewer may know.
    if (player != viewer)
        std::sort(result.hand.begin(), result.hand.end(), [](const auto& one, const auto& other) {
            return one.name < other.name;
        });
    if (from.companion) result.companion = shown<visible_card>(*from.companion);
    const auto placed = known_library_cards(b, viewer, player);
    for (std::size_t i = 0; i < from.library.size(); ++i) {
        const auto& object = from.library[from.library.size() - 1 - i];
        if (!has_id(placed, object.id)) continue;
        result.known_library.push_back(shown<visible_library_card>(object));
        result.known_library.back().from_top = static_cast<int>(i);
    }
    for (const auto& object : from.graveyard) result.graveyard.push_back(shown<visible_card>(object));
    for (const auto& object : from.battlefield) result.battlefield.push_back(show_permanent(b, object, viewer));
    for (const auto& object : from.phased_out) result.phased_out.push_back(show_permanent(b, object, viewer));
    result.lands_played = from.lands_played_this_turn;
    result.spells_cast = from.spells_cast_this_turn;
    result.noncreature_spells_cast = from.noncreature_spells_cast_this_turn;
    result.cards_drawn = from.cards_drawn_this_turn;
    result.spells_cast_this_game = from.spells_cast_this_game;
    result.turns_started = from.turns_started;
    result.mulligans = from.mulligans;
    result.kept_hand = from.kept_hand;
    result.gained_life_this_turn = from.gained_life_this_turn;
    result.lost_life_this_turn = from.lost_life_this_turn;
    result.permanent_left_this_turn = from.permanent_left_turn == b.turn_number;
    result.cant_gain_life = from.cant_gain_life;
    result.no_max_hand_size = no_maximum_hand_size(b, static_cast<int>(&from - b.players));
    result.protection_from_everything = from.protection_from_everything;
    result.plays_from_graveyard = from.graveyard_play_turn == b.turn_number;
    result.graveyard_is_exiled = from.graveyard_exile_turn == b.turn_number;
    result.graveyard_retrace = from.graveyard_retrace;
    result.sorceries_as_flash = from.sorceries_as_flash;
    return result;
}

// The permanent an exiled card is linked to, or 0.
int linked_to(const Battle& b, const card_instance& object) {
    for (const auto& link : b.linked_exiles)
        if (link.card == object.identity.id) return std::abs(link.source_object_id);
    for (const auto& player : b.players)
        for (const auto& each : player.battlefield)
            if (has_id(each.hidden_cards, object.identity.id)) return each.id;
    return 0;
}

template <class View>
std::optional<View> without_id(std::optional<View> view) {
    if (view) view->request_id = 0;
    return view;
}

void show_choice(const Battle& b, player_view& view) {
    const auto decision = current_decision(b);
    // Being asked for the order of a graveyard says something about a player's cards: the opponent sees the game as if
    // it were answered (graveyard_order.h).
    if (const int asked = graveyard_order_player(b); asked >= 0 && asked == decision.player && asked != view.viewer) {
        Battle answered = b;
        auto& orders = answered.graveyard_orders;
        orders.erase(std::remove_if(orders.begin(), orders.end(), [&](const auto& each) { return each.player == asked; }), orders.end());
        show_choice(answered, view);
        return;
    }
    view.deciding = decision.player;
    if (const auto& resolving = b.priority.resolving) {
        // The permanents and graveyard cards picked are announced; a card in a hand or library only its owner picked.
        const auto& own = b.players[view.viewer].hand;
        for (int id : resolving->held_objects) {
            const auto location = engine_detail::locate_card(b, id);
            const bool open = find_permanent(b, id) || (location && location->area == zone::graveyard);
            const bool mine = std::any_of(own.begin(), own.end(), [&](const card_instance& each) { return each.id == id; });
            if (open || mine) view.picked.push_back(id);
        }
        if (resolving->pile_stage == 2) view.pile = resolving->pile;
    }
    if (decision.player != view.viewer) return;
    view.decision = decision.kind;
    if ((view.zone_choice = zone_choice_for(b, view.viewer))) view.zone_choice->id = 0;
    if ((view.event = event_choice_for(b, view.viewer))) view.event->id = 0;
    view.look = without_id(library_look_for(b, view.viewer));
    view.search = without_id(library_search_for(b, view.viewer));
    view.hand_choice = without_id(hand_choice_for(b, view.viewer));
    view.permanents = without_id(permanent_choice_for(b, view.viewer));
    view.optional = without_id(optional_choice_for(b, view.viewer));
    view.payment = without_id(mana_payment_for(b, view.viewer));
    view.color = without_id(color_choice_for(b, view.viewer));
    view.copy = without_id(copy_targets_for(b, view.viewer));
}
}

player_view view_for(const Battle& b, int viewer) {
    if (viewer != 0 && viewer != 1) throw std::out_of_range("view_for: the viewer must be player 0 or 1");
    player_view view;
    view.viewer = viewer;
    view.turn_number = b.turn_number;
    view.active_player = b.active_player;
    view.step = b.step;
    view.winner = b.winner;
    view.time_of_day = b.time_of_day;
    for (int player = 0; player < 2; ++player) view.players[player] = show_player(b, player, viewer);

    const auto unplaced = [&](const card_instance& object) {
        if (object.identity.owner == viewer && !object.source->token) view.unplaced.push_back(object.source->card_name);
    };
    const auto placed = known_library_cards(b, viewer, viewer);
    for (const auto& object : b.players[viewer].library)
        if (!has_id(placed, object.id)) unplaced(object);
    for (const auto& object : b.exile) {
        visible_exile_card card;
        if (may_look_at_exiled(b, viewer, object) || object.remembered_by[viewer]) {
            card = shown<visible_exile_card>(object);
        } else {
            card.id = object.id;
            card.owner = object.identity.owner;
            unplaced(object);
        }
        card.face_down = object.face_down;
        if (const auto counters = b.exile_counters.find(object.id); counters != b.exile_counters.end())
            card.counters = counters->second;
        card.exiled_by = linked_to(b, object);
        for (const auto& gained : b.exile_abilities)
            if (gained.object_id == object.id) card.lent.push_back({gained.ability_index, gained.source, gained.ability_index});
        view.exile.push_back(std::move(card));
    }
    for (const auto& object : b.players[1 - viewer].battlefield)
        if (object.manifested && object.identity.owner == viewer) view.unplaced.push_back(object.whole_card->card_name);
    std::sort(view.unplaced.begin(), view.unplaced.end());

    for (const auto& entry : b.priority.stack) view.stack.push_back(show_entry(entry));
    for (const auto& entry : b.priority.pending)
        if (entry.controller == viewer || !unrevealed_miracle(entry)) view.waiting.push_back(show_entry(entry));

    view.cast_permissions = b.cast_permissions;
    view.continuous_effects = b.continuous_effects;
    view.delayed_triggers = b.delayed_triggers;
    view.turn_triggers = b.turn_triggers;
    view.emblems = b.emblems;
    view.extra_turns = b.extra_turns;
    view.extra_combats = b.extra_combats;
    view.combat_restrictions = b.combat_restrictions;
    view.exile_if_dies = b.exile_if_dies;
    view.damage_by_toughness = b.damage_by_toughness;
    view.must_attack_player = b.must_attack_player;
    view.damage_prevention = b.damage_prevention;
    view.timed_draw_rules = b.timed_draw_rules;
    view.damage_unpreventable = b.damage_unpreventable_turn > 0 && b.damage_unpreventable_turn == b.turn_number;
    view.combat_damage_step = b.combat_damage_step;
    show_choice(b, view);
    return view;
}

namespace {
struct writer {
    std::ostringstream out;

    template <class T>
    writer& field(const char* name, const T& value) {   // nothing for the usual value, to keep lines short
        if (!(value == T{})) out << ' ' << name << '=' << value;
        return *this;
    }
    template <class T>
    writer& number(const char* name, T value) { return field(name, static_cast<int>(value)); }
    template <class List>
    writer& list(const char* name, const List& values) {
        if (values.empty()) return *this;
        out << ' ' << name << "=[";
        const char* gap = "";
        for (const auto& each : values) {
            out << gap;
            if constexpr (std::is_enum_v<std::decay_t<decltype(each)>>) out << static_cast<int>(each);
            else out << each;
            gap = ",";
        }
        out << ']';
        return *this;
    }
    writer& counters(const std::map<std::string, int>& values) {
        for (const auto& [kind, count] : values)
            if (count != 0) out << ' ' << kind << " counters=" << count;
        return *this;
    }
    writer& mana(const char* name, const mana_pool& pool) {
        if (pool.total() == 0) return *this;
        out << ' ' << name << '=' << pool.white << '/' << pool.blue << '/' << pool.black << '/' << pool.red << '/'
            << pool.green << '/' << pool.colorless;
        return *this;
    }
    writer& cost(const char* name, const mana_cost& value) {
        const mana_pool fixed = to_pool(value);
        out << ' ' << name << '=' << value.generic_cost;
        return mana("of", fixed);
    }
    void card(const char* indent, const visible_card& each) {
        out << indent << '#' << each.id << ' ' << (each.name.empty() ? "(face down)" : each.name);
        out << " owner=" << each.owner;
    }
    void targets(const std::vector<stack_target>& values) {
        for (const auto& each : values) {
            out << " target(";
            field("player", each.player_index + 1).field("permanent", each.permanent_id).field("stack", each.stack_id)
                .field("graveyard", each.graveyard_id).field("exile", each.exile_id);
            out << " )";
        }
    }
};

void write_permanent(writer& w, const visible_permanent& each) {
    w.card("    ", each);
    if (each.real_name != each.name) w.field("really", each.real_name);
    const auto& now = each.now;
    w.out << ' ' << now.stats.power << '/' << now.stats.toughness;
    w.list("types", now.types).list("subtypes", now.subtypes).field("colors", now.colors).list("keywords", now.keywords);
    for (const auto& shield : now.protections)
        w.out << " protection(" << shield.colors << shield.colorless << shield.everything << shield.player
              << shield.colored_spells << shield.instants << ')';
    w.field("no_printed_abilities", !now.printed_abilities);
    w.field("token", each.token).field("copy", each.copied).field("transformed", each.transformed)
        .field("manifested", each.manifested).field("damage", each.damage).field("tapped", each.tapped)
        .field("sick", each.summoning_sick).counters(each.counters).field("attached_to", each.attached_to)
        .field("enchants", each.enchanted_card).field("attacking", each.attacking)
        .field("planeswalker", each.attacking_planeswalker).field("blocking", each.blocking)
        .field("blocked", each.blocked).field("x", each.x).field("kicked", each.kicked).field("evoked", each.evoked)
        .field("dashed", each.dashed).field("warped", each.warped).field("escaped", each.escaped)
        .field("impending", each.impending).field("unearthed", each.unearthed)
        .field("monstrous", each.monstrous).field("prepared", each.prepared).field("bestowed", each.bestowed)
        .field("saddled", each.saddled).field("attacked", each.attacked_this_turn)
        .field("loyalty_used", each.loyalty_used).field("level", each.class_level - 1)
        .field("exerted_by", each.exerted_by + 1).list("used", each.used_abilities)
        .list("used_mana", each.used_mana_abilities).field("chose_player", each.chosen_player + 1)
        .field("chose", each.chosen_name).field("noted_mana", each.noted_mana).field("entered", each.entered_turn);
    for (const auto& lent : each.lent) w.field("lent", lent.index).field("from", lent.source->card_name);
    w.out << '\n';
}

void write_entry(writer& w, const visible_stack_entry& each) {
    w.out << "    #" << each.id << ' ' << each.name << " by=" << each.controller;
    w.number("kind", each.kind).number("event", each.event).field("ability", each.ability_index)
        .field("source", each.source_object_id).list("division", each.division).list("modes", each.modes)
        .field("x", each.x).field("kicked", each.kicked).field("evoked", each.evoked).field("dashed", each.dashed)
        .field("warped", each.warped).field("escaped", each.escaped).field("from_exile", each.cast_from_exile)
        .field("impending", each.impending).field("copy", each.copy)
        .field("buyback", each.bought_back).field("uncounterable", each.uncounterable).field("amount", each.amount)
        .field("storm", each.storm_count).field("replicate", each.replicate);
    w.targets(each.targets);
    w.out << '\n';
}

void write_player(writer& w, int player, const visible_player& each, bool own) {
    w.out << "player " << player << (own ? " (you)" : " (opponent)") << " life=" << each.life << " hand=" << each.hand_size
          << " library=" << each.library_size;
    w.field("poison", each.poison).field("energy", each.energy).field("experience", each.experience)
        .field("blessing", each.city_blessing).field("monarch", each.monarch).mana("mana", each.mana)
        .mana("combat_mana", each.combat_mana);
    for (const auto& some : each.restricted) w.number("restricted", some.restriction).mana("to", some.mana);
    w.field("lands_played", each.lands_played).field("spells", each.spells_cast)
        .field("noncreature_spells", each.noncreature_spells_cast).field("drawn", each.cards_drawn)
        .field("game_spells", each.spells_cast_this_game).field("turns", each.turns_started)
        .field("mulligans", each.mulligans).field("kept", each.kept_hand).field("gained_life", each.gained_life_this_turn)
        .field("lost_life", each.lost_life_this_turn).field("permanent_left", each.permanent_left_this_turn)
        .field("cant_gain_life", each.cant_gain_life).field("no_max_hand", each.no_max_hand_size)
        .field("protected", each.protection_from_everything).field("plays_graveyard", each.plays_from_graveyard)
        .field("graveyard_exiled", each.graveyard_is_exiled).field("retrace", each.graveyard_retrace)
        .field("flash_sorceries", each.sorceries_as_flash);
    w.out << '\n';
    for (const auto& card : each.hand) {
        w.card(own ? "  hand " : "  known in hand ", card);
        w.field("seen", card.seen_by_opponent);
        w.out << '\n';
    }
    if (each.companion) {
        w.card("  companion ", *each.companion);
        w.out << '\n';
    }
    for (const auto& card : each.known_library) {
        w.card("  library ", card);
        w.out << " from_top=" << card.from_top << '\n';
    }
    for (const auto& card : each.graveyard) {
        w.card("  graveyard ", card);
        w.out << '\n';
    }
    if (!each.battlefield.empty()) w.out << "  battlefield\n";
    for (const auto& object : each.battlefield) write_permanent(w, object);
    if (!each.phased_out.empty()) w.out << "  phased out\n";
    for (const auto& object : each.phased_out) write_permanent(w, object);
}

void write_effects(writer& w, const player_view& view) {
    for (const auto& each : view.cast_permissions) {
        w.out << "may cast #" << each.object_id << " player=" << each.player;
        w.field("permission", each.id).field("lasting", each.lasting).field("turn", each.turn)
            .field("lands", each.terms.lands).field("more", each.terms.cost_increase)
            .field("until_turn_of", each.terms.until_end_of_turn_of + 1)
            .field("until_end_step_of", each.terms.until_end_step_of + 1).field("later_turn", each.terms.later_turn)
            .field("plotted", each.terms.plotted).field("any_mana", each.terms.any_mana);
        if (each.alternate_cost) w.cost("for", *each.alternate_cost);
        w.out << '\n';
    }
    for (const auto& each : view.continuous_effects) {
        w.out << "effect on #" << each.target_id;
        w.number("does", each.change.operation).number("type", each.change.type).number("keyword", each.change.ability)
            .field("colors", each.change.colors).field("power", each.change.stats.power)
            .field("toughness", each.change.stats.toughness).list("subtypes", each.change.subtypes)
            .field("this_turn", each.expires_at_cleanup).field("until_turn_of", each.until_turn_of + 1)
            .field("while", each.while_source_id);
        w.out << '\n';
    }
    for (const auto& each : view.delayed_triggers) {
        w.out << "later: " << each.source->card_name << " by=" << each.controller;
        w.field("ability", each.ability_index).field("object", each.object_id).number("step", each.step)
            .field("main", each.your_main).field("amount", each.amount);
        w.out << '\n';
    }
    const auto triggers = [&](const char* title, const std::vector<turn_trigger>& list) {
        for (const auto& each : list) {
            w.out << title << each.source->card_name << " by=" << each.controller;
            w.field("ability", each.ability_index).field("until_turn_of", each.until_turn_of + 1).field("object", each.object_id);
            w.out << '\n';
        }
    };
    triggers("this turn: ", view.turn_triggers);
    triggers("emblem: ", view.emblems);
    for (const auto& each : view.damage_prevention) {
        w.out << "prevents damage: " << each.source << " left=" << each.remaining;
        if (each.recipient) w.field("player", each.recipient->player + 1).field("permanent", each.recipient->permanent_id);
        w.out << '\n';
    }
    for (const auto& each : view.timed_draw_rules)
        w.out << "draw rule: " << each.source << " player=" << each.player << " kind=" << static_cast<int>(each.rule.kind)
              << " amount=" << each.rule.amount << '\n';
    for (const auto& each : view.combat_restrictions)
        w.out << (each.cant_block ? "can't block #" : "can't be blocked #") << each.object_id << " player="
              << each.controller << '\n';
    w.out << "also";
    w.list("extra_turns", view.extra_turns).field("extra_combats", view.extra_combats)
        .list("exile_if_dies", view.exile_if_dies).list("damage_by_toughness", view.damage_by_toughness)
        .list("must_attack_player", view.must_attack_player).field("unpreventable", view.damage_unpreventable)
        .number("damage_step", view.combat_damage_step);
    w.out << '\n';
}

void write_choice(writer& w, const player_view& view) {
    w.out << "deciding=" << view.deciding;
    if (view.decision) w.out << " kind=" << static_cast<int>(*view.decision);
    w.list("picked", view.picked).list("pile", view.pile);
    w.out << '\n';
    if (const auto& each = view.zone_choice) {
        w.out << "  choose for " << each->moving_card_name << " kind=" << static_cast<int>(each->kind);
        w.field("life", each->life_cost);
        for (const auto& option : each->options)
            w.out << " | " << option.source_id << ' ' << option.source_name << ' ' << static_cast<int>(option.kind);
        w.out << '\n';
    }
    if (const auto& each = view.event) {
        w.out << "  event kind=" << static_cast<int>(each->kind) << " amount=" << each->amount_to_distribute;
        for (const auto& option : each->options)
            w.out << " | " << option.source_id << ' ' << option.description << ' ' << option.limit;
        w.out << '\n';
    }
    if (const auto& each = view.look) {
        w.out << "  look mode=" << static_cast<int>(each->spec.mode) << " take=" << each->must_take;
        for (const auto& card : each->cards) w.out << " | " << card.object_id << ' ' << card.name << ' ' << card.can_take;
        w.out << '\n';
    }
    if (const auto& each = view.search) {
        w.out << "  search";
        for (const auto& option : each->options) w.out << " | " << option.object_id << ' ' << option.name;
        w.out << '\n';
    }
    if (const auto& each = view.hand_choice) {
        w.out << "  pick from hand of " << each->owner << ' ' << each->min << '-' << each->count;
        w.field("onto_battlefield", each->put_onto_battlefield).field("to_library", each->to_library_top);
        for (const auto& card : each->cards) w.out << " | " << card.object_id << ' ' << card.name << ' ' << card.eligible;
        w.out << '\n';
    }
    if (const auto& each = view.permanents) {
        w.out << "  pick permanents " << each->min << '-' << each->count << " purpose=" << static_cast<int>(each->purpose);
        for (const auto& option : each->options) w.out << " | " << option.object_id << ' ' << option.name;
        w.out << '\n';
    }
    if (const auto& each = view.optional) {
        w.out << "  may " << each->action << " (" << each->source_name << ')';
        w.field("cast", each->cast_object_id);
        w.out << '\n';
    }
    if (const auto& each = view.payment) {
        w.out << "  pay for " << each->source_name << ' ' << each->spell_name;
        w.cost("cost", each->cost);
        w.out << '\n';
    }
    if (const auto& each = view.color) w.out << "  color for " << each->source_name << ' ' << each->allow_colorless << '\n';
    if (const auto& each = view.copy) {
        w.out << "  copy of " << each->spell_name << " left=" << each->copies_left;
        w.targets(each->targets);
        w.out << '\n';
    }
}
}

std::string format_player_view(const player_view& view) {
    writer w;
    w.out << "turn " << view.turn_number << " of player " << view.active_player << " step=" << static_cast<int>(view.step);
    w.field("winner", view.winner + 1).number("time", view.time_of_day);
    w.out << '\n';
    for (int player : {view.viewer, 1 - view.viewer}) write_player(w, player, view.players[player], player == view.viewer);
    for (const auto& each : view.exile) {
        w.card("exile ", each);
        w.field("face_down", each.face_down).counters(each.counters).field("by", each.exiled_by);
        for (const auto& lent : each.lent) w.field("lent", lent.index).field("from", lent.source->card_name);
        w.out << '\n';
    }
    if (!view.stack.empty()) w.out << "stack\n";
    for (const auto& each : view.stack) write_entry(w, each);
    if (!view.waiting.empty()) w.out << "waiting\n";
    for (const auto& each : view.waiting) write_entry(w, each);
    write_effects(w, view);
    write_choice(w, view);
    w.out << "unplaced";
    for (const auto& name : view.unplaced) w.out << " | " << name;
    w.out << '\n';
    return w.out.str();
}
