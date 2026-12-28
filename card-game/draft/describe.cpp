#include "describe.h"

#include <algorithm>
#include <set>
#include <sstream>

namespace draft {
namespace {
const char* const colors = "WUBRG";
const char* const type_names[] = {"Creature", "Instant", "Sorcery", "Land", "Artifact", "Enchantment", "Planeswalker", "Kindred"};
const char* const supertype_names[] = {"Basic", "Legendary", "Snow", "World", "Ongoing"};
const char* const keyword_names[] = {
    "flying", "haste", "trample", "vigilance", "deathtouch", "reach", "defender", "menace", "lifelink", "indestructible",
    "hexproof", "shroud", "flash", "first strike", "double strike", "battle cry", "prowess", "exalted", "ravenous",
    "can't be blocked", "shadow", "storm", "persist", "infect", "can't be countered", "flash (sacrificed later)",
    "reconfigure", "devoid", "cascade", "ascend", "improvise", "daybound", "nightbound"};
static_assert(std::size(keyword_names) == static_cast<std::size_t>(keyword::nightbound) + 1, "a name for each keyword");
static_assert(std::size(type_names) == static_cast<std::size_t>(card_type::kindred) + 1, "a name for each type");

std::string join(const std::vector<std::string>& parts, const char* between = ", ") {
    std::string out;
    for (const auto& each : parts) out += (out.empty() ? "" : between) + each;
    return out;
}
std::string spaced(std::string text) { std::replace(text.begin(), text.end(), '_', ' '); return text; }
std::string who(const player_view& view, int player) { return player == view.viewer ? "you" : "opponent"; }
std::string whose(const player_view& view, int player) { return player == view.viewer ? "your" : "the opponent's"; }

std::string target_text(const player_view& view, const object_index& objects, int player, int permanent, int stack, int graveyard, int exile) {
    if (permanent > 0) return objects.name(permanent);
    if (stack > 0) return objects.name(stack);
    if (graveyard > 0) return objects.name(graveyard) + " in a graveyard";
    if (exile > 0) return objects.name(exile) + " in exile";
    if (player >= 0) return who(view, player);
    return "nothing";
}
std::string target_text(const player_view& view, const object_index& objects, const target& t) {
    return target_text(view, objects, t.player_index, t.permanent_id, t.stack_id, t.graveyard_id, t.exile_id);
}
std::string target_text(const player_view& view, const object_index& objects, const stack_target& t) {
    return target_text(view, objects, t.player_index, t.permanent_id, t.stack_id, t.graveyard_id, t.exile_id);
}
template <class Target>
std::string targets_text(const player_view& view, const object_index& objects, const std::vector<Target>& targets, const std::vector<int>& division) {
    std::vector<std::string> parts;
    for (std::size_t i = 0; i < targets.size(); ++i)
        parts.push_back((i < division.size() ? std::to_string(division[i]) + " to " : "") + target_text(view, objects, targets[i]));
    return parts.empty() ? "" : " targeting " + join(parts, " and ");
}
std::string names(const object_index& objects, const std::vector<int>& ids) {
    std::vector<std::string> parts;
    for (int id : ids) parts.push_back(objects.name(id));
    return parts.empty() ? "nothing" : join(parts);
}
std::string numbers(const std::vector<int>& values) {
    std::vector<std::string> parts;
    for (int each : values) parts.push_back(std::to_string(each));
    return join(parts);
}

// The parts of a cost that were chosen.
std::string cost_text(const object_index& objects, const cost_choice& c, const card* definition) {
    std::string out;
    const auto add = [&](const std::string& text) { out += ", " + text; };
    if (c.adventure && definition && definition->face_card) add("as " + definition->face_card->card_name);
    if (c.back_face && definition && definition->face_card) add("as its other face, " + definition->face_card->card_name);
    if (c.x > 0) add("X=" + std::to_string(c.x));
    if (!c.modes.empty()) add(std::string(c.modes.size() > 1 ? "modes " : "mode ") + numbers(c.modes));
    if (c.option > 0) {
        const auto* option = definition ? definition->cost_option_at(c.option) : nullptr;
        const auto mana = option ? mana_text(option->mana) : std::string();
        add("for alternative cost " + std::to_string(c.option) + (mana.empty() ? "" : " (" + mana + ")"));
    }
    if (c.kicked) add("kicked");
    if (c.buyback) add("with buyback");
    if (c.replicate > 0) add("replicated " + std::to_string(c.replicate) + " times");
    int life = 0;
    for (const bool paid : c.phyrexian_life) life += paid ? 2 : 0;
    if (life > 0) add("paying " + std::to_string(life) + " life");
    if (c.additional_choice > 0) add("additional cost " + std::to_string(c.additional_choice));
    if (!c.sacrifice_ids.empty()) add("sacrificing " + names(objects, c.sacrifice_ids));
    if (!c.discard_ids.empty()) add("discarding " + names(objects, c.discard_ids));
    if (!c.pitch_ids.empty()) add("exiling " + names(objects, c.pitch_ids) + " from hand");
    if (!c.exile_ids.empty()) add("exiling " + names(objects, c.exile_ids) + " from the graveyard");
    if (!c.delve_ids.empty()) add("delving " + names(objects, c.delve_ids));
    if (!c.return_ids.empty()) add("returning " + names(objects, c.return_ids) + " to hand");
    if (!c.tap_ids.empty()) add("tapping " + names(objects, c.tap_ids));
    if (!c.mana.empty()) {
        std::vector<int> used;
        for (const auto& each : c.mana) used.push_back(each.object_id);
        add("making mana with " + names(objects, used) + " while paying");
    }
    if (!c.splice_ids.empty()) add("splicing " + names(objects, c.splice_ids));
    if (c.counter_kind > 0) add("removing a counter of its kind number " + std::to_string(c.counter_kind) + " by name");
    return out;
}

std::string ability_cost(const activated_ability& a) {
    std::vector<std::string> parts;
    if (a.loyalty) parts.push_back("loyalty " + std::string(*a.loyalty > 0 ? "+" : "") + std::to_string(*a.loyalty));
    if (a.loyalty_x) parts.push_back("loyalty -X");
    if (const auto mana = mana_text(a.mana); !mana.empty()) parts.push_back(mana);
    if (a.tap_source) parts.push_back("{T}");
    if (a.life > 0) parts.push_back("pay " + std::to_string(a.life) + " life");
    if (a.sacrifice_source) parts.push_back("sacrifice it");
    if (a.return_source_to_hand) parts.push_back("return it to hand");
    if (a.exile_source) parts.push_back("exile it");
    if (a.return_filter) parts.push_back("return a permanent you control to hand");
    if (a.remove_counter_count > 0) parts.push_back("remove " + std::to_string(a.remove_counter_count) + " " + a.remove_counter_kind + " counters");
    if (a.discard_cost > 0) parts.push_back("discard " + std::to_string(a.discard_cost));
    if (a.crew > 0) parts.push_back((a.saddle ? "saddle " : "crew ") + std::to_string(a.crew));
    if (a.level_up > 0) parts.push_back("level " + std::to_string(a.level_up));
    if (a.from_hand) parts.push_back(a.ninjutsu ? "ninjutsu from hand" : a.stays_in_graveyard ? "from your hand" : "discard it from hand");
    if (a.from_graveyard) parts.push_back("from your graveyard");
    if (a.exile_hand_cost > 0) parts.push_back("exile " + std::to_string(a.exile_hand_cost) + " from your hand");
    return join(parts);
}

std::string counters_text(const std::map<std::string, int>& counters) {
    std::vector<std::string> parts;
    for (const auto& [kind, count] : counters) if (count > 0) parts.push_back(std::to_string(count) + " " + kind);
    return parts.empty() ? "" : join(parts) + " counters";
}

// "has the abilities of ...": those a card gained from other cards, by the numbers actions name them with.
std::string lent_text(const std::vector<lent_ability>& lent) {
    std::vector<std::string> parts;
    for (const auto& each : lent) parts.push_back("ability " + std::to_string(each.index) + " from " + each.source->card_name);
    return parts.empty() ? "" : "has " + join(parts);
}

std::string permanent_line(const player_view& view, const object_index& objects, const visible_permanent& p) {
    std::vector<std::string> notes;
    if (p.now.has_type(card_type::creature)) notes.push_back(std::to_string(p.now.stats.power) + "/" + std::to_string(p.now.stats.toughness));
    std::vector<std::string> types;
    for (const auto type : p.now.types) types.push_back(type_names[static_cast<int>(type)]);
    notes.push_back(join(types, " "));
    for (const auto word : p.now.keywords) notes.push_back(keyword_names[static_cast<int>(word)]);
    if (p.token) notes.push_back("token");
    if (p.tapped) notes.push_back("TAPPED");
    if (p.summoning_sick && p.now.has_type(card_type::creature)) notes.push_back("summoning sick");
    if (p.damage > 0) notes.push_back(std::to_string(p.damage) + " damage");
    if (const auto counters = counters_text(p.counters); !counters.empty()) notes.push_back(counters);
    if (p.attached_to > 0) notes.push_back("attached to " + objects.name(p.attached_to));
    if (p.enchanted_card > 0) notes.push_back("enchanting " + objects.name(p.enchanted_card));
    if (p.attacking) notes.push_back("ATTACKING " + (p.attacking_planeswalker > 0 ? objects.name(p.attacking_planeswalker) : who(view, 1 - p.controller)) + (p.blocked ? ", blocked" : ""));
    if (p.blocking > 0) notes.push_back("BLOCKING " + objects.name(p.blocking));
    if (p.manifested) notes.push_back("face down" + (p.real_name.empty() ? std::string() : ", really " + p.real_name));
    if (p.copied) notes.push_back("a copy; the card is " + p.real_name);
    if (p.loyalty_used) notes.push_back("loyalty ability used this turn");
    if (p.class_level > 1) notes.push_back("level " + std::to_string(p.class_level));
    if (p.x > 0) notes.push_back("X=" + std::to_string(p.x));
    if (!p.lent.empty()) notes.push_back(lent_text(p.lent));
    if (p.monstrous) notes.push_back("monstrous");
    if (p.prepared) notes.push_back("prepared");
    if (p.saddled) notes.push_back("saddled");
    if (!p.chosen_name.empty()) notes.push_back("chosen: " + p.chosen_name);
    if (p.chosen_player >= 0) notes.push_back("chosen player: " + who(view, p.chosen_player));
    return (p.name.empty() ? "Face-down card" : p.name) + " #" + std::to_string(p.id) + " (" + join(notes) + ")";
}

std::string entry_line(const player_view& view, const object_index& objects, const visible_stack_entry& e) {
    std::string out = e.name + " #" + std::to_string(e.id);
    out += e.kind == stack_entry_kind::spell ? (e.copy ? " (copy of a spell" : " (spell") : e.kind == stack_entry_kind::trigger ? " (triggered ability" : " (activated ability";
    out += " by " + who(view, e.controller) + ")";
    if (e.x > 0) out += " X=" + std::to_string(e.x);
    if (!e.modes.empty()) out += " mode " + numbers(e.modes);
    if (e.kicked) out += " kicked";
    return out + targets_text(view, objects, e.targets, e.division);
}

std::string duration_text(const continuous_effect& effect, const object_index& objects) {
    std::string out = effect.target_id > 0 ? objects.name(effect.target_id) : std::string("a group of permanents");
    if (effect.change.stats.power != 0 || effect.change.stats.toughness != 0)
        out += " gets " + std::to_string(effect.change.stats.power) + "/" + std::to_string(effect.change.stats.toughness) ;
    return out;
}
}

std::string mana_text(const mana_cost& cost) {
    std::string text;
    for (int i = 0; i < cost.x_count; ++i) text += "{X}";
    if (cost.generic_cost > 0) text += "{" + std::to_string(cost.generic_cost) + "}";
    const std::pair<int, char> symbols[] = {{cost.w_cost, 'W'}, {cost.u_cost, 'U'}, {cost.b_cost, 'B'}, {cost.r_cost, 'R'}, {cost.g_cost, 'G'}, {cost.colorless_cost, 'C'}};
    for (const auto& [count, symbol] : symbols) for (int i = 0; i < count; ++i) text += std::string("{") + symbol + "}";
    for (const auto& each : cost.hybrid) text += std::string("{") + colors[static_cast<int>(each.first)] + "/" + colors[static_cast<int>(each.second)] + "}";
    for (std::size_t i = 0; i < cost.phyrexian.size(); ++i) for (int n = 0; n < cost.phyrexian[i]; ++n) text += std::string("{") + colors[i] + "/P}";
    return text;
}

std::string mana_text(const mana_pool& pool) {
    std::string text;
    const std::pair<int, char> symbols[] = {{pool.white, 'W'}, {pool.blue, 'U'}, {pool.black, 'B'}, {pool.red, 'R'}, {pool.green, 'G'}, {pool.colorless, 'C'}};
    for (const auto& [count, symbol] : symbols) for (int i = 0; i < count; ++i) text += std::string("{") + symbol + "}";
    return text;
}

std::string type_line(const card& definition) {
    std::vector<std::string> parts;
    for (const auto each : definition.supertypes) parts.push_back(supertype_names[static_cast<int>(each)]);
    for (const auto each : definition.types) parts.push_back(type_names[static_cast<int>(each)]);
    auto out = join(parts, " ");
    if (!definition.subtypes.empty()) out += " - " + join(definition.subtypes, " ");
    return out;
}

std::string card_text(const card& definition) {
    const auto one = [](const card& face) {
        std::string out = face.card_name;
        if (const auto mana = mana_text(face.cost); !mana.empty()) out += " " + mana;
        out += ": " + type_line(face);
        if (face.power && face.toughness) out += " " + std::to_string(*face.power) + "/" + std::to_string(*face.toughness);
        if (face.loyalty > 0) out += ", loyalty " + std::to_string(face.loyalty);
        std::string rules = face.rules_text;
        std::replace(rules.begin(), rules.end(), '\n', ' ');
        if (!rules.empty()) out += ". " + rules;
        else if (const auto made = mana_text(face.produces); !made.empty()) out += ". {T}: Add " + made + ".";
        return out;
    };
    auto out = one(definition);
    if (definition.face_card) out += " // " + one(*definition.face_card);
    return out;
}

const char* step_name(turn_step step) {
    static const char* const text[] = {"opening hand", "untap", "upkeep", "draw", "first main phase", "beginning of combat", "declare attackers",
        "declare blockers", "combat damage", "end of combat", "second main phase", "end step", "cleanup", "game over"};
    return text[static_cast<int>(step)];
}

const char* decision_name(decision_kind kind) {
    static const char* const text[] = {"finished", "opening hand", "advance", "how a card enters", "library search", "library look", "trigger", "priority",
        "attackers", "blockers", "combat damage", "discard", "game event", "cards from a hand", "yes or no", "color", "pay mana", "permanents", "copy targets"};
    return text[static_cast<int>(kind)];
}

object_index::object_index(const player_view& view) {
    const auto add = [&](const visible_card& each, int controller) -> known_object& {
        auto& object = objects_[each.id];
        object = {each.name, each.definition, controller, nullptr, nullptr};
        return object;
    };
    for (const auto& player : view.players) {
        for (const auto& each : player.hand) if (each.id > 0) add(each, each.owner);
        for (const auto& each : player.known_library) add(each, each.owner);
        for (const auto& each : player.graveyard) add(each, each.owner);
        for (const auto& each : player.battlefield) add(each, each.controller).permanent = &each;
        for (const auto& each : player.phased_out) add(each, each.controller).permanent = &each;
    }
    for (const auto& each : view.exile) add(each, each.owner);
    for (const auto* list : {&view.stack, &view.waiting})
        for (const auto& each : *list) if (each.id > 0) objects_[each.id] = {each.name, each.definition, each.controller, nullptr, &each};
    // Cards the viewer is choosing among may be in a place they can't otherwise see.
    const auto offer = [&](int id, const std::string& name, int owner) { if (!name.empty() && !objects_.count(id)) objects_[id] = {name, card_ref(), owner, nullptr, nullptr}; };
    if (view.look) for (const auto& each : view.look->cards) offer(each.object_id, each.name, view.viewer);
    if (view.search) for (const auto& each : view.search->options) offer(each.object_id, each.name, view.viewer);
    if (view.hand_choice) for (const auto& each : view.hand_choice->cards) offer(each.object_id, each.name, view.hand_choice->owner);
    if (view.permanents) for (const auto& each : view.permanents->options) offer(each.object_id, each.name, view.viewer);
}
const known_object* object_index::find(int id) const {
    const auto found = objects_.find(id);
    return found == objects_.end() ? nullptr : &found->second;
}
std::string object_index::name(int id) const {
    const auto* object = find(id);
    return !object ? "a hidden card" : (object->name.empty() ? "face-down card" : object->name) + " #" + std::to_string(id);
}

std::string state_text(const player_view& view) {
    const object_index objects(view);
    std::ostringstream out;
    std::map<std::string, card_ref> cards;   // whose text is worth giving
    const auto note = [&](const visible_card& each) { if (!each.name.empty()) cards.emplace(each.name, each.definition); };
    out << "Turn " << view.turn_number << " (" << (view.active_player == view.viewer ? "your turn" : "the opponent's turn") << "), " << step_name(view.step) << ".\n";
    if (view.time_of_day != Battle::day_night::neither) out << "It is " << (view.time_of_day == Battle::day_night::day ? "day" : "night") << ".\n";
    for (const int player : {view.viewer, 1 - view.viewer}) {
        const auto& p = view.players[static_cast<std::size_t>(player)];
        const bool mine = player == view.viewer;
        out << "\n" << (mine ? "YOU" : "OPPONENT") << ": " << p.life << " life, " << p.hand_size << " cards in hand, " << p.library_size << " in library";
        if (p.poison) out << ", " << p.poison << " poison";
        if (p.energy) out << ", " << p.energy << " energy";
        if (p.experience) out << ", " << p.experience << " experience";
        if (p.monarch) out << ", the monarch";
        if (p.city_blessing) out << ", the city's blessing";
        if (p.mulligans) out << ", " << p.mulligans << " mulligans";
        if (const auto mana = mana_text(p.mana); !mana.empty()) out << ", mana floating: " << mana;
        for (const auto& each : p.restricted) out << ", restricted mana: " << mana_text(each.mana);
        if (player == view.active_player) out << ", lands played this turn: " << p.lands_played;
        if (p.spells_cast) out << ", spells cast this turn: " << p.spells_cast;
        if (p.cant_gain_life) out << ", can't gain life";
        if (p.protection_from_everything) out << ", protection from everything";
        if (p.plays_from_graveyard) out << ", may play cards from the graveyard";
        if (p.graveyard_is_exiled) out << ", cards going to the graveyard are exiled";
        out << "\n";
        if (!p.hand.empty()) {
            std::vector<std::string> parts;
            for (const auto& each : p.hand) {
                note(each);
                parts.push_back(each.name + (each.id > 0 ? " #" + std::to_string(each.id) : "") + (each.seen_by_opponent ? " (the opponent knows)" : ""));
            }
            out << (mine ? "  Hand: " : "  Known cards in hand: ") << join(parts) << "\n";
        }
        if (p.companion) {
            note(*p.companion);
            out << "  Companion, outside the game: " << p.companion->name << (mine ? " (once, any time you could cast a sorcery, you may pay {3} to put it into your hand)" : "") << "\n";
        }
        out << "  Battlefield:" << (p.battlefield.empty() ? " empty\n" : "\n");
        for (const auto& each : p.battlefield) {
            note(each);
            if (!each.real_name.empty() && each.real_name != each.name) cards.emplace(each.real_name, each.real_definition);
            out << "    " << permanent_line(view, objects, each) << "\n";
        }
        if (!p.phased_out.empty()) {
            out << "  Phased out (they don't exist until " << (mine ? "your" : "their") << " next untap step):\n";
            for (const auto& each : p.phased_out) { note(each); out << "    " << permanent_line(view, objects, each) << "\n"; }
        }
        if (!p.graveyard.empty()) {
            std::vector<std::string> parts;
            for (const auto& each : p.graveyard) { note(each); parts.push_back(objects.name(each.id)); }
            out << "  Graveyard (last on top): " << join(parts) << "\n";
        }
        if (!p.known_library.empty()) {
            std::vector<std::string> parts;
            for (const auto& each : p.known_library) { note(each); parts.push_back(each.name + " (" + std::to_string(each.from_top + 1) + " from the top)"); }
            out << "  Known cards in library: " << join(parts) << "\n";
        }
    }
    if (!view.exile.empty()) {
        std::vector<std::string> parts;
        for (const auto& each : view.exile) {
            note(each);
            auto text = objects.name(each.id) + " (" + whose(view, each.owner);
            if (each.exiled_by > 0) text += ", exiled by " + objects.name(each.exiled_by);
            if (!each.lent.empty()) text += ", " + lent_text(each.lent);
            if (const auto counters = counters_text(each.counters); !counters.empty()) text += ", " + counters;
            parts.push_back(text + ")");
        }
        out << "\nExile: " << join(parts) << "\n";
    }
    if (!view.stack.empty()) {
        out << "\nStack, next to resolve first:\n";
        for (auto each = view.stack.rbegin(); each != view.stack.rend(); ++each) {
            if (!each->name.empty()) cards.emplace(each->name, each->definition);
            out << "  " << entry_line(view, objects, *each) << "\n";
        }
    }
    if (!view.waiting.empty()) {
        out << "\nTriggered abilities about to go on the stack:\n";
        for (const auto& each : view.waiting) {
            if (!each.name.empty()) cards.emplace(each.name, each.definition);
            out << "  " << each.name << " (" << whose(view, each.controller) << ")\n";
        }
    }
    std::vector<std::string> also;
    for (const auto& each : view.cast_permissions) also.push_back(who(view, each.player) + " may cast " + objects.name(each.object_id));
    for (const auto& each : view.continuous_effects) also.push_back(duration_text(each, objects));
    for (const auto& each : view.emblems) also.push_back("an emblem of " + who(view, each.controller));
    for (const int each : view.extra_turns) also.push_back("an extra turn for " + who(view, each));
    if (!also.empty()) out << "\nLasting effects: " << join(also, "; ") << "\n";
    if (!view.unplaced.empty()) {
        std::map<std::string, int> counts;
        for (const auto& each : view.unplaced) ++counts[each];
        std::vector<std::string> parts;
        for (const auto& [name, count] : counts) parts.push_back((count > 1 ? std::to_string(count) + " " : "") + name);
        out << "\nYour cards still in the library, order unknown: " << join(parts) << "\n";
    }
    if (view.decision && *view.decision != decision_kind::finished) {
        out << "\nYOU ARE DECIDING: " << decision_name(*view.decision);
        if (view.look) {
            static const char* const modes[] = {": keep each card on top or put it on the bottom", ": keep each card on top or put it into the graveyard", ": put the cards back in any order", ": take cards from among these"};
            out << modes[static_cast<int>(view.look->spec.mode)];
            for (const auto& each : view.look->cards) out << "\n  " << objects.name(each.object_id);
        } else if (view.search) out << ": choose a card to find";
        else if (view.hand_choice) {
            out << ": choose from " << whose(view, view.hand_choice->owner) << " hand" << (view.hand_choice->put_onto_battlefield ? ", to put onto the battlefield" : "") << (view.hand_choice->to_library_top ? ", to put on top of the library" : "");
            for (const auto& each : view.hand_choice->cards) out << "\n  " << objects.name(each.object_id) << (each.eligible ? "" : " (can't be chosen)");
        } else if (view.permanents) {
            static const char* const purposes[] = {"to sacrifice", "to untap", "to keep; the rest are sacrificed"};
            const auto purpose = static_cast<std::size_t>(view.permanents->purpose);
            out << ": permanents " << (purpose < std::size(purposes) ? purposes[purpose] : "for this effect");
        } else if (view.optional) out << ": " << view.optional->source_name << ": " << spaced(view.optional->action) << "?";
        else if (view.payment) out << ": pay " << mana_text(view.payment->cost) << " for " << view.payment->source_name << " (" << view.payment->spell_name << ")?";
        else if (view.color) out << " for " << view.color->source_name;
        else if (view.copy) out << " for a copy of " << view.copy->spell_name;
        else if (view.zone_choice) out << ": " << view.zone_choice->moving_card_name;
        out << "\n";
    }
    static const std::set<std::string> basics{"Plains", "Island", "Swamp", "Mountain", "Forest"};
    out << "\nCards in sight:\n";
    for (const auto& [name, definition] : cards) if (!basics.count(name)) out << "- " << card_text(definition) << "\n";
    return out.str();
}

json state_json(const player_view& view) {
    const auto card_json = [](const visible_card& each) {
        const card& c = each.definition;
        json out = json::object();
        out.set("id", each.id).set("name", each.name).set("owner", each.owner).set("cost", mana_text(c.cost)).set("mana_value", c.mana_value()).set("type", type_line(c));
        if (c.power && c.toughness) out.set("power", *c.power).set("toughness", *c.toughness);
        return out;
    };
    const auto mana_json = [](const mana_pool& m) { return json(std::vector<int>{m.white, m.blue, m.black, m.red, m.green, m.colorless}); };
    json out = json::object();
    out.set("you", view.viewer).set("turn", view.turn_number).set("active_player", view.active_player).set("step", step_name(view.step));
    out.set("deciding", view.deciding).set("decision", view.decision ? json(decision_name(*view.decision)) : json());
    json players = json::array();
    for (const auto& p : view.players) {
        json player = json::object();
        player.set("life", p.life).set("poison", p.poison).set("energy", p.energy).set("mana", mana_json(p.mana)).set("hand_size", p.hand_size).set("library_size", p.library_size);
        player.set("lands_played", p.lands_played).set("spells_cast", p.spells_cast).set("monarch", p.monarch);
        json hand = json::array(), library = json::array(), graveyard = json::array(), battlefield = json::array();
        for (const auto& each : p.hand) hand.push(card_json(each).set("seen_by_opponent", each.seen_by_opponent));
        for (const auto& each : p.known_library) library.push(card_json(each).set("from_top", each.from_top));
        for (const auto& each : p.graveyard) graveyard.push(card_json(each));
        for (const auto& each : p.battlefield) {
            auto object = card_json(each);
            std::vector<std::string> types, keywords;
            for (const auto type : each.now.types) types.emplace_back(type_names[static_cast<int>(type)]);
            for (const auto word : each.now.keywords) keywords.emplace_back(keyword_names[static_cast<int>(word)]);
            object.set("controller", each.controller).set("types", types).set("keywords", keywords).set("tapped", each.tapped).set("damage", each.damage).set("token", each.token);
            object.set("summoning_sick", each.summoning_sick).set("attached_to", each.attached_to).set("attacking", each.attacking).set("blocking", each.blocking).set("blocked", each.blocked);
            if (each.now.has_type(card_type::creature)) object.set("power", each.now.stats.power).set("toughness", each.now.stats.toughness);
            json counters = json::object();
            for (const auto& [kind, count] : each.counters) if (count > 0) counters.set(kind, count);
            object.set("counters", counters);
            battlefield.push(object);
        }
        if (!p.phased_out.empty()) {
            json away = json::array();
            for (const auto& each : p.phased_out) away.push(card_json(each));
            player.set("phased_out", away);
        }
        if (p.companion) player.set("companion", card_json(*p.companion));
        player.set("hand", hand).set("known_library", library).set("graveyard", graveyard).set("battlefield", battlefield);
        players.push(player);
    }
    json exile = json::array(), stack = json::array();
    for (const auto& each : view.exile) exile.push(card_json(each).set("face_down", each.face_down).set("exiled_by", each.exiled_by));
    for (const auto& each : view.stack) {
        json entry = json::object(), targets = json::array();
        for (const auto& t : each.targets)
            targets.push(json::object().set("player", t.player_index).set("permanent", t.permanent_id).set("stack", t.stack_id).set("graveyard", t.graveyard_id).set("exile", t.exile_id));
        const char* const kinds[] = {"spell", "trigger", "ability"};
        stack.push(entry.set("id", each.id).set("name", each.name).set("controller", each.controller).set("kind", kinds[static_cast<int>(each.kind)]).set("x", each.x).set("source", each.source_object_id).set("targets", targets));
    }
    return out.set("players", players).set("exile", exile).set("stack", stack).set("library_names", view.unplaced);
}

namespace {
struct action_writer {
    const player_view& view;
    const object_index& objects;

    const card* definition(int id) const {
        const auto* object = objects.find(id);
        return object ? &object->definition.get() : nullptr;
    }
    std::string cast(const char* verb, int id, const std::vector<target>& targets, const cost_choice& choice) const {
        return verb + objects.name(id) + targets_text(view, objects, targets, choice.division) + cost_text(objects, choice, definition(id));
    }
    std::string operator()(const keep_action&) const { return "Keep this hand"; }
    std::string operator()(const mulligan_action&) const { return "Mulligan"; }
    std::string operator()(const bottom_action& a) const { return "Put on the bottom of your library: " + names(objects, a.object_ids); }
    std::string operator()(const advance_action&) const { return "Continue"; }
    std::string operator()(const replacement_action& a) const {
        if (!view.zone_choice) return "Choice " + std::to_string(a.choice);
        const auto& c = *view.zone_choice;
        const auto at = [&](int i) { return i >= 0 && i < static_cast<int>(c.options.size()) ? c.options[static_cast<std::size_t>(i)].source_name : std::string("nothing"); };
        switch (c.kind) {
            case zone_choice_kind::pay_life: return a.choice == 1 ? "Pay " + std::to_string(c.life_cost) + " life, so " + c.moving_card_name + " enters untapped" : "Don't pay: " + c.moving_card_name + " enters tapped";
            case zone_choice_kind::discard_land: return a.choice == 0 ? "Don't discard a land: " + c.moving_card_name + " goes to the graveyard" : "Discard " + at(a.choice - 1);
            case zone_choice_kind::copy: return a.choice == 0 ? c.moving_card_name + " enters as itself" : c.moving_card_name + " enters as a copy of " + at(a.choice - 1);
            case zone_choice_kind::entry_choice: return "Choose " + (c.entry_kind == entry_choice_kind::player && a.choice < static_cast<int>(c.options.size()) ? who(view, c.options[static_cast<std::size_t>(a.choice)].source_id) : at(a.choice));
            case zone_choice_kind::attack_target: return "It attacks " + at(a.choice);
            case zone_choice_kind::enchant: return "It enchants " + at(a.choice);
            case zone_choice_kind::order: return "Apply the effect of " + at(a.choice) + " first";
        }
        return "Choice " + std::to_string(a.choice);
    }
    std::string operator()(const search_action& a) const { return a.object_id ? "Find " + objects.name(*a.object_id) : "Find nothing"; }
    std::string operator()(const trigger_action& a) const {
        const auto name = a.pending_index < view.waiting.size() ? view.waiting[a.pending_index].name : std::string("a triggered ability");
        if (a.modes == std::vector<int>{0}) return "Don't reveal " + name + " (no miracle; the opponent isn't told)";
        return "Put the triggered ability of " + name + " on the stack" + (a.modes.empty() ? "" : ", mode " + numbers(a.modes)) + targets_text(view, objects, a.targets, a.division);
    }
    std::string operator()(const pass_action&) const { return view.stack.empty() ? "Pass priority (move on)" : "Pass priority (let the top of the stack resolve)"; }
    std::string operator()(const play_action& a) const {
        const auto* c = definition(a.object_id);
        return cast(c && (c->has_type(card_type::land) || (a.choice.back_face && c->has_land_back())) ? "Play land " : "Cast ", a.object_id, a.targets, a.choice);
    }
    std::string operator()(const tap_action& a) const { return "Tap " + objects.name(a.object_id) + " for mana"; }
    std::string operator()(const graveyard_cast_action& a) const { return cast("From your graveyard, play ", a.object_id, a.targets, a.choice); }
    std::string operator()(const permitted_cast_action& a) const { return cast("Play (allowed by an effect) ", a.object_id, a.targets, a.choice); }
    std::string operator()(const activate_action& a) const {
        std::string cost;
        if (const auto* c = definition(a.object_id))
            for (const auto& each : c->activated_abilities) if (each.index == a.ability_index) cost = ability_cost(each);
        const auto borrowed = [&](const auto& objects_seen) {   // MTGO cube: another card's ability
            for (const auto& object : objects_seen)
                if (object.id == a.object_id)
                    for (const auto& lent : object.lent)
                        if (lent.index == a.ability_index)
                            for (const auto& each : lent.source->activated_abilities)
                                if (each.index == lent.own_index) cost = ability_cost(each) + "; the ability is from " + lent.source->card_name;
        };
        borrowed(view.players[0].battlefield);
        borrowed(view.players[1].battlefield);
        borrowed(view.exile);
        return "Activate ability " + std::to_string(a.ability_index) + " of " + objects.name(a.object_id) + (cost.empty() ? "" : " [cost: " + cost + "]") +
               targets_text(view, objects, a.targets, a.payment.choice.division) + cost_text(objects, a.payment.choice, nullptr);
    }
    std::string operator()(const attack_action& a) const {
        if (a.attacker_ids.empty()) return "Don't attack";
        std::vector<std::string> parts;
        for (std::size_t i = 0; i < a.attacker_ids.size(); ++i) {
            const int at = i < a.planeswalker_ids.size() ? a.planeswalker_ids[i] : 0;
            parts.push_back(objects.name(a.attacker_ids[i]) + (at > 0 ? " at " + objects.name(at) : ""));
        }
        return "Attack with " + join(parts);
    }
    std::string operator()(const block_action& a) const {
        if (a.blocks.empty()) return "Don't block";
        std::vector<std::string> parts;
        for (const auto& each : a.blocks) parts.push_back(objects.name(each.blocker_id) + " blocks " + objects.name(each.attacker_id));
        return join(parts);
    }
    std::string operator()(const damage_action& a) const {
        std::vector<std::string> parts;
        for (const auto& each : a.assignments) {
            std::vector<std::string> split;
            for (const auto& to : each.blockers) split.push_back(std::to_string(to.damage) + " to " + objects.name(to.blocker_id));
            if (each.to_defender > 0) split.push_back(std::to_string(each.to_defender) + " to what it attacks");
            parts.push_back(objects.name(each.attacker_id) + " deals " + (split.empty() ? "nothing" : join(split)));
        }
        return "Assign damage: " + join(parts, "; ");
    }
    std::string operator()(const discard_action& a) const { return "Discard " + names(objects, a.object_ids); }
    std::string operator()(const game_event_action& a) const {
        if (!view.event) return "Choice " + std::to_string(a.choice);
        if (!a.distribution.empty()) {
            std::vector<std::string> parts;
            for (std::size_t i = 0; i < a.distribution.size() && i < view.event->options.size(); ++i)
                parts.push_back(std::to_string(a.distribution[i]) + " from " + view.event->options[i].description);
            return "Prevent " + join(parts);
        }
        const auto i = static_cast<std::size_t>(a.choice);
        return i < view.event->options.size() ? "Choose " + view.event->options[i].description + (objects.find(view.event->options[i].source_id) ? " (" + objects.name(view.event->options[i].source_id) + ")" : "") : "Choice " + std::to_string(a.choice);
    }
    std::string operator()(const mana_action& a) const { return "Make mana with " + objects.name(a.object_id) + " (ability " + std::to_string(a.ability_index) + ", option " + std::to_string(a.option) + ")" + cost_text(objects, a.choice, nullptr); }
    std::string operator()(const look_action& a) const {
        std::vector<std::string> parts;
        if (!a.choice.hand.empty()) parts.push_back("into your hand: " + names(objects, a.choice.hand));
        if (!a.choice.top.empty()) parts.push_back("on top (first is the top card): " + names(objects, a.choice.top));
        if (!a.choice.bottom.empty()) parts.push_back("on the bottom: " + names(objects, a.choice.bottom));
        if (!a.choice.graveyard.empty()) parts.push_back("into the graveyard: " + names(objects, a.choice.graveyard));
        if (a.choice.shuffle) parts.push_back("then shuffle");
        return "Put " + (parts.empty() ? "nothing anywhere" : join(parts, "; "));
    }
    std::string operator()(const hand_choice_action& a) const { return "Choose " + names(objects, a.object_ids); }
    std::string operator()(const optional_action& a) const { return a.accept ? "Yes" : "No"; }
    std::string operator()(const color_action& a) const {
        static const std::pair<color_mask, const char*> all[] = {{1, "white"}, {2, "blue"}, {4, "black"}, {8, "red"}, {16, "green"}};
        for (const auto& [bit, name] : all) if (a.color == bit) return std::string("Choose ") + name;
        return "Choose colorless";
    }
    std::string operator()(const payment_action& a) const { return a.pay ? "Pay" : "Don't pay"; }
    std::string operator()(const permanent_choice_action& a) const { return "Choose " + names(objects, a.object_ids); }
    std::string operator()(const prepared_cast_action& a) const { return cast("Cast the prepared spell of ", a.object_id, a.targets, a.choice); }
    std::string operator()(const copy_action& a) const {
        const bool same = std::all_of(a.targets.begin(), a.targets.end(), [&](const target& t) { return target_text(view, objects, t) == "nothing"; });
        return same ? "Keep the copy's targets" : "New targets for the copy:" + targets_text(view, objects, a.targets, {});
    }
    std::string operator()(const plot_action& a) const {
        const auto* card = definition(a.object_id);
        const bool foretell = card && std::any_of(card->cost_options.begin(), card->cost_options.end(),
                                                  [](const cost_option& option) { return option.kind == cost_option_kind::foretell; });
        return foretell ? "Foretell " + objects.name(a.object_id) + " (pay {2} and exile it face down)" : "Plot " + objects.name(a.object_id);
    }
    std::string operator()(const companion_action&) const {
        const auto& mine = view.players[static_cast<std::size_t>(view.viewer)].companion;
        return "Pay {3} to put your companion " + (mine ? mine->name : std::string()) + " into your hand";
    }
    std::string operator()(const begin_action& a) const { return "Begin the game with " + objects.name(a.object_id) + " on the battlefield" + (a.exile_id > 0 ? ", exiling " + objects.name(a.exile_id) : ""); }
    std::string operator()(const turn_up_action& a) const { return "Turn " + objects.name(a.object_id) + " face up" + cost_text(objects, a.choice, nullptr); }
};
}

std::string action_text(const player_view& view, const object_index& objects, const game_action& action) {
    return std::visit(action_writer{view, objects}, action.payload);
}

std::string ability_cost_text(const activated_ability& ability) { return ability_cost(ability); }
std::string cost_choice_text(const object_index& objects, const cost_choice& choice) { return cost_text(objects, choice, nullptr); }

json action_json(const game_action& action) {
    const auto text = format_game_action(action);
    const auto start = text.find(' ') + 1;
    json out = json::object();
    out.set("kind", text.substr(start, text.find(' ', start) - start));
    std::vector<int> ids;
    std::vector<target> targets;
    std::visit([&](const auto& a) {
        using T = std::decay_t<decltype(a)>;
        if constexpr (std::is_same_v<T, search_action>) { if (a.object_id) ids = {*a.object_id}; }
        else if constexpr (std::is_same_v<T, attack_action>) ids = a.attacker_ids;
        else if constexpr (std::is_same_v<T, block_action>) { for (const auto& each : a.blocks) { ids.push_back(each.blocker_id); ids.push_back(each.attacker_id); } }
        else if constexpr (std::is_same_v<T, discard_action> || std::is_same_v<T, bottom_action> || std::is_same_v<T, hand_choice_action> || std::is_same_v<T, permanent_choice_action>) ids = a.object_ids;
        else if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> || std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, prepared_cast_action> || std::is_same_v<T, activate_action>) { ids = {a.object_id}; targets = a.targets; }
        else if constexpr (std::is_same_v<T, trigger_action> || std::is_same_v<T, copy_action>) targets = a.targets;
        else if constexpr (std::is_same_v<T, mana_action> || std::is_same_v<T, plot_action> || std::is_same_v<T, turn_up_action> || std::is_same_v<T, tap_action> || std::is_same_v<T, begin_action>) ids = {a.object_id};
    }, action.payload);
    json aimed = json::array();
    for (const auto& t : targets) aimed.push(json::object().set("player", t.player_index).set("permanent", t.permanent_id).set("stack", t.stack_id).set("graveyard", t.graveyard_id).set("exile", t.exile_id));
    return out.set("ids", ids).set("targets", aimed);
}

std::vector<std::string> events_between(const player_view& before, const player_view& after) {
    std::vector<std::string> events;
    const object_index was(before), is(after);
    const auto say = [&](const std::string& text) { events.push_back(text); };
    if (after.turn_number != before.turn_number) say("--- Turn " + std::to_string(after.turn_number) + " (" + (after.active_player == after.viewer ? "yours" : "the opponent's") + ") ---");
    std::set<int> old_stack, new_stack;
    for (const auto& each : before.stack) old_stack.insert(each.id);
    for (const auto& each : after.stack) {
        new_stack.insert(each.id);
        if (!old_stack.count(each.id)) say("On the stack: " + entry_line(after, is, each));
    }
    for (const auto& each : before.stack) if (!new_stack.count(each.id)) say(each.name + " #" + std::to_string(each.id) + " left the stack");
    std::map<int, const visible_permanent*> old_board, new_board;
    for (const auto& p : before.players) for (const auto& each : p.battlefield) old_board[each.id] = &each;
    for (const auto& p : after.players) for (const auto& each : p.battlefield) new_board[each.id] = &each;
    std::set<int> away, was_away;
    for (const auto& p : before.players) for (const auto& each : p.phased_out) was_away.insert(each.id);
    for (const auto& p : after.players) for (const auto& each : p.phased_out) away.insert(each.id);
    for (const auto& [id, p] : new_board) {
        const auto found = old_board.find(id);
        if (found == old_board.end() && was_away.count(id)) { say(is.name(id) + " phased in"); continue; }
        if (found == old_board.end()) { say(permanent_line(after, is, *p) + " entered the battlefield under " + whose(after, p->controller) + " control"); continue; }
        const auto& old = *found->second;
        const auto name = is.name(id);
        if (p->controller != old.controller) say(who(after, p->controller) + " gained control of " + name);
        if (p->tapped != old.tapped && !(after.turn_number != before.turn_number && !p->tapped)) say(name + (p->tapped ? " was tapped" : " untapped"));
        if (p->damage > old.damage) say(name + " took " + std::to_string(p->damage - old.damage) + " damage");
        if (p->attacking && !old.attacking) say(name + " attacks " + (p->attacking_planeswalker > 0 ? is.name(p->attacking_planeswalker) : who(after, 1 - p->controller)));
        if (p->blocking > 0 && p->blocking != old.blocking) say(name + " blocks " + is.name(p->blocking));
        if (p->counters != old.counters) { const auto text = counters_text(p->counters); say(name + " now has " + (text.empty() ? "no counters" : text)); }
        if (p->attached_to != old.attached_to) say(name + (p->attached_to > 0 ? " is attached to " + is.name(p->attached_to) : " came off"));
        if (p->name != old.name) say(was.name(id) + " became " + name);
    }
    for (const auto& [id, p] : old_board) if (!new_board.count(id)) say(was.name(id) + " (" + whose(before, p->controller) + ") " + (away.count(id) ? "phased out" : "left the battlefield"));
    std::set<int> old_exile;
    for (const auto& each : before.exile) old_exile.insert(each.id);
    for (const auto& each : after.exile) if (!old_exile.count(each.id)) say((each.name.empty() ? "a face-down card" : each.name) + " (" + whose(after, each.owner) + ") was exiled");
    for (const int player : {after.viewer, 1 - after.viewer}) {
        const auto& old = before.players[static_cast<std::size_t>(player)];
        const auto& now = after.players[static_cast<std::size_t>(player)];
        const auto them = who(after, player);
        if (old.companion && !now.companion) say(them + " put the companion " + old.companion->name + " into hand");
        std::set<int> old_graveyard;
        for (const auto& each : old.graveyard) old_graveyard.insert(each.id);
        for (const auto& each : now.graveyard) if (!old_graveyard.count(each.id)) say(each.name + " went to " + whose(after, player) + " graveyard");
        if (now.life != old.life) say(them + ": life " + std::to_string(old.life) + " -> " + std::to_string(now.life));
        if (now.poison != old.poison) say(them + ": poison " + std::to_string(old.poison) + " -> " + std::to_string(now.poison));
        if (now.mulligans != old.mulligans) say(them + " took a mulligan");
        if (now.kept_hand && !old.kept_hand) say(them + " kept a hand of " + std::to_string(now.hand_size));
        if (player != after.viewer && now.hand_size != old.hand_size) say("opponent's hand: " + std::to_string(old.hand_size) + " -> " + std::to_string(now.hand_size) + " cards");
        if (player == after.viewer && now.kept_hand) {
            std::set<int> held;
            for (const auto& each : old.hand) held.insert(each.id);
            for (const auto& each : now.hand) if (!held.count(each.id)) say("you got " + each.name + " #" + std::to_string(each.id) + " in hand");
        }
        if (now.monarch && !old.monarch) say(them + (player == after.viewer ? " are" : " is") + " now the monarch");
    }
    if (after.winner != before.winner) say(after.winner == draw_result ? "The game is a draw" : after.winner == after.viewer ? "You won the game" : "You lost the game");
    return events;
}
}
