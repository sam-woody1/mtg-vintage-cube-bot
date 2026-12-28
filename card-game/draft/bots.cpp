// The built-in agents: random, and a heuristic one that drafts two colors, curves out and attacks when it is safe.
#include "agent.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <regex>
#include <set>

namespace draft {
namespace {
std::map<std::string, agent_factory>& factories() {
    static std::map<std::string, agent_factory> all{
        {"random", [](const json&) { return make_random_agent(); }},
        {"heuristic", [](const json&) { return make_heuristic_agent(); }},
        {"claude-code", make_program_agent}, {"codex", make_program_agent}, {"api", make_program_agent},
        {"program", make_program_agent}, {"trained-model", make_program_agent}};
    return all;
}

int count_bits(color_mask mask) { int n = 0; for (; mask; mask &= mask - 1) ++n; return n; }
color_mask made_by(const card& c) {
    color_mask made = 0;
    const auto add = [&](const mana_cost& m) {
        const int each[] = {m.w_cost, m.u_cost, m.b_cost, m.r_cost, m.g_cost};
        for (unsigned i = 0; i < 5; ++i) if (each[i] > 0) made |= 1u << i;
    };
    add(c.produces);
    for (const auto& ability : c.mana_abilities) for (const auto& option : ability.options) add(option);
    return made;
}
bool is_land(const card& c) { return c.has_type(card_type::land); }
bool matches(const std::string& text, const std::regex& pattern) { return std::regex_search(text, pattern); }
const auto flags = std::regex::icase | std::regex::optimize;
// Bad for whatever it is aimed at.
bool hostile(const std::string& text) {
    static const std::regex pattern("destroy|damage|exile target|exile up to|counter target|gets? -|return (up to one )?target|return target|tap target|gain control|sacrifice|discard|loses?|can't|mill", flags);
    return matches(text, pattern);
}

class random_agent : public agent {
public:
    answer pick(const pick_question& q) override { std::mt19937 rng(q.seed); answer a; a.choice = static_cast<int>(rng() % q.cards.size()); return a; }
    answer build(const deck_question& q) override {
        std::mt19937 rng(q.seed);
        answer a;
        std::vector<int> spells;
        for (std::size_t i = 0; i < q.pool.size(); ++i) spells.push_back(static_cast<int>(i));
        std::shuffle(spells.begin(), spells.end(), rng);
        spells.resize(std::min<std::size_t>(spells.size(), static_cast<std::size_t>(q.rules.deck_size * 23 / 40)));
        a.main = spells;
        for (int i = static_cast<int>(spells.size()); i < q.rules.deck_size; ++i) ++a.basics[rng() % 5];
        return a;
    }
    // A kind of action first, then one of that kind, so that it casts spells as often as it taps lands.
    answer act(const game_question& q) override {
        std::mt19937 rng(q.seed);
        std::map<std::size_t, std::vector<int>> kinds;
        for (std::size_t i = 0; i < q.options->size(); ++i) kinds[(*q.options)[i].main().payload.index()].push_back(static_cast<int>(i));
        auto kind = kinds.begin();
        std::advance(kind, static_cast<std::ptrdiff_t>(rng() % kinds.size()));
        answer a;
        a.choice = kind->second[rng() % kind->second.size()];
        return a;
    }
};

class heuristic_agent : public agent {
public:
    answer pick(const pick_question& q) override {
        std::array<double, 5> lean{};
        for (const auto& each : q.pool)
            for (unsigned c = 0; c < 5; ++c) if (!is_land(each) && (printed_colors(each) >> c & 1u)) lean[c] += std::max(0.0, rate_card(each) - 2) / count_bits(printed_colors(each));
        double all = 0;
        for (double each : lean) all += each;
        const double commitment = std::min(1.0, static_cast<double>(q.pool.size()) / 15);
        answer a;
        double best = -1e9;
        for (std::size_t i = 0; i < q.cards.size(); ++i) {
            const card& c = q.cards[i];
            double score = rate_card(c);
            const auto colors = is_land(c) ? made_by(c) : printed_colors(c);
            if (colors && all > 0) {
                double share = 0;
                for (unsigned bit = 0; bit < 5; ++bit) if (colors >> bit & 1u) share += lean[bit] / all;
                if (!is_land(c)) share /= count_bits(colors);
                score += commitment * (is_land(c) ? 3 * share : 9 * std::min(share, .5) - 3);
            }
            if (score > best) { best = score; a.choice = static_cast<int>(i); }
        }
        a.thoughts = "Rated " + q.cards[static_cast<std::size_t>(a.choice)]->card_name + " highest here (" + std::to_string(best).substr(0, 4) + ").";
        return a;
    }

    answer build(const deck_question& q) override {
        const int lands = q.rules.deck_size * 17 / 40, spells = q.rules.deck_size - lands;
        double best = -1e9;
        std::vector<int> main;
        color_mask colors = 0;
        for (color_mask pair = 1; pair < 32; ++pair) {
            if (count_bits(pair) != 2) continue;
            std::vector<std::pair<double, int>> playable;
            for (std::size_t i = 0; i < q.pool.size(); ++i) {
                const card& c = q.pool[i];
                if (!is_land(c) && (printed_colors(c) & ~pair) == 0) playable.emplace_back(rate_card(c), static_cast<int>(i));
            }
            std::sort(playable.rbegin(), playable.rend());
            if (static_cast<int>(playable.size()) > spells) playable.resize(static_cast<std::size_t>(spells));
            double score = 0;
            for (const auto& each : playable) score += each.first + 1;
            if (score > best) {
                best = score;
                colors = pair;
                main.clear();
                for (const auto& each : playable) main.push_back(each.second);
            }
        }
        answer a;
        std::array<double, 5> wanted{};
        for (int i : main) {
            const card& c = q.pool[static_cast<std::size_t>(i)];
            const int symbols[] = {c.cost.w_cost, c.cost.u_cost, c.cost.b_cost, c.cost.r_cost, c.cost.g_cost};
            for (unsigned at = 0; at < 5; ++at) wanted[at] += symbols[at];
        }
        int nonbasic = 0;
        for (std::size_t i = 0; i < q.pool.size() && nonbasic < lands / 2; ++i)
            if (is_land(q.pool[i]) && (count_bits(made_by(q.pool[i]) & colors) == 2 || (made_by(q.pool[i]) == 0 && rate_card(q.pool[i]) >= 6))) { main.push_back(static_cast<int>(i)); ++nonbasic; }
        const int basics = q.rules.deck_size - static_cast<int>(main.size());
        double all = 0;
        for (unsigned at = 0; at < 5; ++at) if (colors >> at & 1u) all += wanted[at] += 1;
        int left = basics;
        int last = 0;
        for (unsigned at = 0; at < 5; ++at) if (colors >> at & 1u) { a.basics[at] = std::min(left, static_cast<int>(std::lround(basics * wanted[at] / all))); left -= a.basics[at]; last = static_cast<int>(at); }
        a.basics[static_cast<std::size_t>(last)] += left;
        a.main = main;
        a.thoughts = "The best two colors in the pool, with " + std::to_string(nonbasic) + " nonbasic lands.";
        std::vector<card> deck;
        for (int i : a.main) deck.push_back(q.pool[static_cast<std::size_t>(i)]);   // basic lands meet every companion's condition
        for (std::size_t i = 0; i < q.pool.size(); ++i)
            if (std::find(a.main.begin(), a.main.end(), static_cast<int>(i)) == a.main.end() && (printed_colors(q.pool[i]) & ~colors) == 0 && companion_problem(q.pool[i], deck).empty())
                a.companion = static_cast<int>(i);
        return a;
    }

    answer act(const game_question& q) override {
        const auto& view = *q.view;
        const object_index objects(view);
        std::mt19937 rng(q.seed);
        const auto game = q.key.substr(0, q.key.rfind(':'));
        if (turn_ != view.turn_number || game_ != game) { uses_.clear(); decisions_ = 0; turn_ = view.turn_number; game_ = game; }
        ++decisions_;
        answer a;
        double best = -1e9;
        for (std::size_t i = 0; i < q.options->size(); ++i) {
            const double score = rate((*q.options)[i], q, objects) + static_cast<double>(rng() % 1000) * 1e-6;
            if (score > best) { best = score; a.choice = static_cast<int>(i); }
        }
        if (const auto* used = std::get_if<activate_action>(&(*q.options)[static_cast<std::size_t>(a.choice)].main().payload)) ++uses_[{used->object_id, used->ability_index}];
        return a;
    }

private:
    int turn_ = -1;
    std::string game_;
    std::map<std::pair<int, int>, int> uses_;   // this turn: how often each ability was used
    int decisions_ = 0;                         // this turn: after enough of them it declines, so that no loop goes on forever
    bool tired() const { return decisions_ > 120; }

    static double worth(const visible_permanent& p) {
        if (p.now.has_type(card_type::creature)) return 1 + p.now.stats.power + .6 * p.now.stats.toughness + .4 * static_cast<double>(p.now.keywords.size()) + (p.token ? 0 : .3 * p.definition->mana_value());
        if (p.now.has_type(card_type::land)) return 2.5;
        return 2 + p.definition->mana_value();
    }
    static double named(const object_index& objects, int id) { const auto* o = objects.find(id); return o ? (is_land(o->definition) ? 2 : 1 + rate_card(o->definition)) : 1; }

    double aim(const std::string& text, const std::vector<target>& targets, const game_question& q, const object_index& objects) const {
        const bool bad = hostile(text);
        const int me = q.view->viewer;
        double score = 0;
        for (const auto& t : targets) {
            double value = 0;
            int whose = -1;
            if (t.permanent_id > 0) { if (const auto* o = objects.find(t.permanent_id); o && o->permanent) { value = worth(*o->permanent); whose = o->controller; } }
            else if (t.stack_id > 0) { if (const auto* o = objects.find(t.stack_id)) { value = 2 + o->definition->mana_value(); whose = o->controller; } }
            else if (t.graveyard_id > 0 || t.exile_id > 0) { const auto* o = objects.find(t.graveyard_id + t.exile_id); value = o ? o->definition->mana_value() : 1; whose = -1; }
            else if (t.player_index >= 0) { value = 2; whose = t.player_index; }
            score += whose < 0 ? .5 * value : (whose != me) == bad ? value : -1.5 * value;
        }
        return score;
    }

    double spend(const option& each, const cost_choice& c, const object_index& objects) const {
        double cost = .05 * static_cast<double>(each.steps.size());
        for (int id : c.sacrifice_ids) { const auto* o = objects.find(id); cost += o && o->permanent ? worth(*o->permanent) : 2; }
        for (int id : c.discard_ids) cost += .6 * named(objects, id);
        for (int id : c.pitch_ids) cost += .6 * named(objects, id);
        cost += 1.5 * static_cast<double>(c.return_ids.size());
        for (const bool life : c.phyrexian_life) cost += life ? .8 : 0;
        return cost;
    }

    double cast(const option& each, int id, const std::vector<target>& targets, const cost_choice& choice, const game_question& q, const object_index& objects) const {
        const auto* object = objects.find(id);
        if (!object) return .1;
        const card& c = choice.back_face || choice.adventure ? (object->definition->face_card ? *object->definition->face_card : object->definition.get()) : object->definition.get();
        const auto& view = *q.view;
        if (c.has_type(card_type::land)) return 100 + (made_by(c) ? 1 : 0);
        double score = 1.5 + .7 * rate_card(c) + .5 * c.mana_value() + .4 * choice.x + (choice.kicked ? 1 : 0) - (c.cost.x_count > 0 && choice.x == 0 ? 8 : 0);
        score += aim(c.rules_text, targets, q, objects) - spend(each, choice, objects);
        const bool instant = c.has_type(card_type::instant);
        static const std::regex sweeper("destroy all|deals \\d+ damage to each creature|exile all|all creatures get -", flags), counter("counter target", flags);
        if (matches(c.rules_text, sweeper)) {
            double mine = 0, theirs = 0;
            for (const auto& p : view.players) for (const auto& each_p : p.battlefield) if (each_p.now.has_type(card_type::creature)) (each_p.controller == view.viewer ? mine : theirs) += worth(each_p);
            score += theirs - mine - 4;
        }
        if (instant && matches(c.rules_text, counter) && targets.empty()) return -1;
        if (instant && targets.empty() && view.active_player == view.viewer && !view.stack.empty()) score -= 3;
        return score;
    }

    // What an attack gains: damage that gets through, less what dies for nothing.
    double attack(const attack_action& a, const player_view& view, const object_index& objects) const {
        const auto& them = view.players[static_cast<std::size_t>(1 - view.viewer)];
        const auto& me = view.players[static_cast<std::size_t>(view.viewer)];
        std::vector<const visible_permanent*> blockers;
        for (const auto& p : them.battlefield) if (p.now.has_type(card_type::creature) && !p.tapped) blockers.push_back(&p);
        double score = 0;
        int damage = 0, all = 0, power_back = 0;
        std::set<int> away;
        std::size_t free_blockers = blockers.size();
        for (std::size_t i = 0; i < a.attacker_ids.size(); ++i) {
            const auto* o = objects.find(a.attacker_ids[i]);
            if (!o || !o->permanent) continue;
            const auto& p = *o->permanent;
            const int power = std::max(0, p.now.stats.power), hits = power * (p.now.has_keyword(keyword::double_strike) ? 2 : 1);
            if (!p.now.has_keyword(keyword::vigilance)) away.insert(p.id);
            all += hits;
            double worst = 0;
            bool blockable = false;
            for (const auto* b : blockers) {
                if (p.now.has_keyword(keyword::unblockable) || (p.now.has_keyword(keyword::flying) && !b->now.has_keyword(keyword::flying) && !b->now.has_keyword(keyword::reach))) continue;
                blockable = true;
                const bool dies = (b->now.stats.power >= p.now.stats.toughness - p.damage || b->now.has_keyword(keyword::deathtouch)) && !p.now.has_keyword(keyword::indestructible) && !p.now.has_keyword(keyword::first_strike);
                const bool kills = power >= b->now.stats.toughness - b->damage || p.now.has_keyword(keyword::deathtouch);
                worst = std::max(worst, (dies ? worth(p) : 0) - (kills ? worth(*b) : 0));
            }
            const bool planeswalker = i < a.planeswalker_ids.size() && a.planeswalker_ids[i] > 0;
            if (blockable && free_blockers > 0) { score -= worst; score += .3 * hits; --free_blockers; }
            else { score += (planeswalker ? 1.3 : 1.0) * hits; if (!planeswalker) damage += hits; }
        }
        if (damage >= them.life) return 1000;
        if (all >= them.life && a.attacker_ids.size() > blockers.size()) score += 6;
        for (const auto& p : them.battlefield) if (p.now.has_type(card_type::creature)) power_back += std::max(0, p.now.stats.power);
        for (const auto& p : me.battlefield) if (p.now.has_type(card_type::creature) && !p.tapped && !away.count(p.id)) power_back -= std::max(1, p.now.stats.toughness);
        if (power_back >= me.life) score -= 8;
        return score;
    }

    double block(const block_action& a, const player_view& view, const object_index& objects) const {
        const auto& me = view.players[static_cast<std::size_t>(view.viewer)];
        std::map<int, std::vector<const visible_permanent*>> by_attacker;
        for (const auto& each : a.blocks) if (const auto* o = objects.find(each.blocker_id); o && o->permanent) by_attacker[each.attacker_id].push_back(o->permanent);
        double score = 0;
        int damage = 0;
        for (const auto& p : view.players[static_cast<std::size_t>(1 - view.viewer)].battlefield) {
            if (!p.attacking) continue;
            const int power = std::max(0, p.now.stats.power) * (p.now.has_keyword(keyword::double_strike) ? 2 : 1);
            const auto found = by_attacker.find(p.id);
            if (found == by_attacker.end()) { if (p.attacking_planeswalker == 0) damage += power; else score -= power; continue; }
            int against = 0, toughness = 0, left = power;
            for (const auto* b : found->second) { against += std::max(0, b->now.stats.power); toughness += std::max(0, b->now.stats.toughness - b->damage); if (b->now.has_keyword(keyword::deathtouch)) against += 99; }
            if (against >= p.now.stats.toughness - p.damage && !p.now.has_keyword(keyword::indestructible)) score += worth(p);
            for (const auto* b : found->second) {
                const int needed = p.now.has_keyword(keyword::deathtouch) ? 1 : b->now.stats.toughness - b->damage;
                if (left >= needed && !b->now.has_keyword(keyword::indestructible)) { score -= worth(*b); left -= needed; }
            }
            if (p.now.has_keyword(keyword::trample)) damage += std::max(0, power - toughness);
        }
        score -= damage * (me.life <= 8 ? 1.5 : .6);
        if (damage >= me.life) score -= 1000;
        return score;
    }

    double rate(const option& each, const game_question& q, const object_index& objects) const {
        const auto& view = *q.view;
        const auto& me = view.players[static_cast<std::size_t>(view.viewer)];
        const auto low_first = [&](const std::vector<int>& ids) { double sum = 0; for (int id : ids) sum -= named(objects, id); return sum; };
        return std::visit([&](const auto& a) -> double {
            using T = std::decay_t<decltype(a)>;
            if constexpr (std::is_same_v<T, keep_action> || std::is_same_v<T, mulligan_action>) {
                int lands = 0;
                for (const auto& c : me.hand) lands += is_land(c.definition);
                const bool keep = me.mulligans >= 2 || (lands >= 2 && lands <= 5);
                return std::is_same_v<T, keep_action> == keep ? 1 : 0;
            } else if constexpr (std::is_same_v<T, bottom_action> || std::is_same_v<T, discard_action>) {
                int lands = 0;
                for (const auto& c : me.hand) lands += is_land(c.definition);
                for (const auto& p : me.battlefield) if (std::is_same_v<T, discard_action>) lands += p.now.has_type(card_type::land);
                double score = 0;
                for (int id : a.object_ids) {
                    const auto* o = objects.find(id);
                    if (!o) continue;
                    if (is_land(o->definition)) { score += lands > 4 ? 3 : -6; --lands; }
                    else score += .8 * o->definition->mana_value() - .5 * rate_card(o->definition);
                }
                return score;
            } else if constexpr (std::is_same_v<T, pass_action> || std::is_same_v<T, advance_action>) return 0;
            else if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> || std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, prepared_cast_action>)
                return tired() ? -10 : cast(each, a.object_id, a.targets, a.choice, q, objects);
            else if constexpr (std::is_same_v<T, activate_action>) {
                const auto used = uses_.find({a.object_id, a.ability_index});
                const int times = used == uses_.end() ? 0 : used->second;
                if (times >= 3 || tired()) return -10;
                const auto* o = objects.find(a.object_id);
                if (!o) return -1;
                double score = 1 - .6 * times + aim(o->definition->rules_text, a.targets, q, objects) * .6 - spend(each, a.payment.choice, objects) + .3 * a.payment.choice.x;
                for (const auto& ability : o->definition->activated_abilities) {
                    if (ability.index != a.ability_index) continue;
                    if (ability.loyalty) score += 4 + .3 * *ability.loyalty;
                    if (ability.sacrifice_source && o->permanent) score -= .7 * worth(*o->permanent);
                    if (ability.from_hand) score -= .5 * rate_card(o->definition);
                    if (ability.crew > 0) score -= view.step == turn_step::main1 && o->permanent && !o->permanent->now.has_type(card_type::creature) ? 0 : 5;
                }
                if (o->permanent && o->definition->has_subtype("Equipment")) {   // move it only to something, and once
                    if (o->permanent->attached_to > 0 || times > 0) score -= 6;
                }
                return score;
            } else if constexpr (std::is_same_v<T, mana_action> || std::is_same_v<T, tap_action>) return -5;
            else if constexpr (std::is_same_v<T, attack_action>) return attack(a, view, objects);
            else if constexpr (std::is_same_v<T, block_action>) return block(a, view, objects);
            else if constexpr (std::is_same_v<T, trigger_action>) return a.pending_index < view.waiting.size() ? aim(view.waiting[a.pending_index].definition->rules_text, a.targets, q, objects) : 0;
            else if constexpr (std::is_same_v<T, copy_action>) return view.copy && !view.stack.empty() ? aim(view.stack.back().definition->rules_text, a.targets, q, objects) : 0;
            else if constexpr (std::is_same_v<T, search_action>) return a.object_id ? named(objects, *a.object_id) : 0;
            else if constexpr (std::is_same_v<T, look_action>) {
                int lands = 0;
                for (const auto& p : me.battlefield) lands += p.now.has_type(card_type::land);
                const auto want = [&](int id) { const auto* o = objects.find(id); return !o ? 0 : is_land(o->definition) ? (lands < 4 ? 5.0 : -1.0) : o->definition->card_name.empty() ? 1.0 : rate_card(o->definition) - 4 - (o->definition->mana_value() > lands + 2 ? 3 : 0); };
                double score = 0, weight = 1;
                for (int id : a.choice.hand) score += 6 + want(id);
                for (int id : a.choice.top) { score += weight * want(id); weight *= .7; }
                return score;
            } else if constexpr (std::is_same_v<T, hand_choice_action>) {
                const bool gain = view.hand_choice && (view.hand_choice->owner != view.viewer || view.hand_choice->put_onto_battlefield);
                return gain ? -low_first(a.object_ids) : low_first(a.object_ids);
            } else if constexpr (std::is_same_v<T, permanent_choice_action>) {
                double sum = 0;
                for (int id : a.object_ids) if (const auto* o = objects.find(id); o && o->permanent) sum += (o->controller == view.viewer ? 1 : -1) * worth(*o->permanent);
                return view.permanents && view.permanents->purpose == permanent_choice_purpose::sacrifice ? -sum : sum;
            } else if constexpr (std::is_same_v<T, optional_action>) return a.accept != tired() ? 1 : 0;
            else if constexpr (std::is_same_v<T, payment_action>) return a.pay ? 1 : 0;
            else if constexpr (std::is_same_v<T, replacement_action>) {
                if (view.zone_choice && view.zone_choice->kind == zone_choice_kind::pay_life) return a.choice == 1 ? (me.life > 6 ? 1 : -1) : 0;
                return a.choice > 0 ? .5 : 0;   // discard the land or copy something rather than decline
            } else if constexpr (std::is_same_v<T, color_action>) {
                double wanted = 0;
                for (const auto& c : me.hand) wanted += (printed_colors(c.definition) & a.color) != 0;
                return wanted;
            } else if constexpr (std::is_same_v<T, begin_action> || std::is_same_v<T, turn_up_action> || std::is_same_v<T, companion_action>) return 3;
            else return 0;
        }, each.main().payload);
    }
};
}

double rate_card(const card& c) {
    static const std::map<std::string, double> known{
        {"Black Lotus", 10}, {"Ancestral Recall", 10}, {"Time Walk", 10}, {"Sol Ring", 10}, {"Mox Sapphire", 9.8}, {"Mox Jet", 9.7}, {"Mox Ruby", 9.7}, {"Mox Emerald", 9.6},
        {"Mox Pearl", 9.6}, {"Mana Crypt", 9.8}, {"Mana Vault", 9}, {"Library of Alexandria", 8.5}, {"Tolarian Academy", 8}, {"Strip Mine", 7}, {"Time Vault", 7.5}, {"Tinker", 8.5},
        {"Demonic Tutor", 8.5}, {"Minsc & Boo, Timeless Heroes", 9}, {"Oko, Thief of Crowns", 9.2}, {"Ragavan, Nimble Pilferer", 8.5}, {"Orcish Bowmasters", 8.5}, {"The One Ring", 8.5},
        {"Umezawa's Jitte", 8.5}, {"Skullclamp", 8}, {"Gleemox", 10}, {"Mishra's Workshop", 5}, {"Wasteland", 6}};
    if (const auto found = known.find(c.card_name); found != known.end()) return found->second;
    if (is_land(c)) return 1.5 + 1.1 * std::min(count_bits(made_by(c)), 3) + (made_by(c) == 0 ? .8 : 0);
    static const std::regex draw("draw (a|two|three|four|that many) card", flags), removal("destroy target|exile target|damage to (any target|target creature)|counter target spell", flags), token("create", flags), mana("add \\{", flags);
    const double mv = c.mana_value();
    double score = 4.5 - .35 * std::max(0.0, mv - 2);
    if (c.has_type(card_type::creature) && c.power && c.toughness) score += .55 * (*c.power - mv * .8) + .25 * (*c.toughness - mv * .8) + .35 * static_cast<double>(std::min<std::size_t>(c.keywords.size(), 3)) + .5;
    if (c.has_type(card_type::planeswalker)) score += 2.2;
    if (matches(c.rules_text, removal)) score += 1.4;
    if (matches(c.rules_text, draw)) score += .9;
    if (matches(c.rules_text, token)) score += .6;
    if (matches(c.rules_text, mana) && mv <= 3) score += c.has_type(card_type::artifact) ? 1.8 : .8;
    return std::clamp(score, 0.0, 9.0);
}

std::unique_ptr<agent> make_random_agent() { return std::make_unique<random_agent>(); }
std::unique_ptr<agent> make_heuristic_agent() { return std::make_unique<heuristic_agent>(); }
void register_agent(const std::string& kind, agent_factory factory) { factories()[kind] = std::move(factory); }
std::unique_ptr<agent> make_agent(const json& settings) {
    const auto kind = settings["kind"].as_text();
    const auto found = factories().find(kind);
    if (found == factories().end()) throw std::runtime_error("unknown kind of agent: \"" + kind + "\"");
    return found->second(settings);
}
}
