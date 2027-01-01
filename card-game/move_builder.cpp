#include "move_builder.h"
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "effects.h"
#include "mana_abilities.h"
#include "move_starts.h"
#include "paying.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <tuple>

namespace {
constexpr int any_number = 1 << 20;
constexpr std::size_t direct_choices = 64;

struct question {};
struct dead_end {};
struct settled { bool possible; bool sure; };

struct script {
    const std::vector<std::size_t>& answers;
    bool searching;
    std::size_t at = 0;
    std::vector<move_option> asked{};
    bool verified = false;
    bool cost_fixed = false;

    const move_option& ask(std::vector<move_option> options) {
        if (options.empty()) throw dead_end{};
        asked = std::move(options);
        if (at == answers.size()) throw question{};
        if (answers[at] >= asked.size()) throw dead_end{};
        return asked[answers[at++]];
    }
    int number(move_part part, const std::vector<int>& values, int id = 0, const std::optional<card_ref>& about = std::nullopt) {
        if (values.size() == 1) return values.front();
        std::vector<move_option> options;
        for (int value : values) {
            options.push_back({part, id, value});
            options.back().card = about;
        }
        return ask(std::move(options)).number;
    }
    bool yes(move_part part) { return number(part, {0, 1}) == 1; }
    int object(move_part part, const std::vector<int>& ids) {
        if (ids.size() == 1) return ids.front();
        std::vector<move_option> options;
        for (int id : ids) options.push_back({part, id});
        return ask(std::move(options)).id;
    }
    std::vector<int> set(move_part part, const std::vector<int>& ids, int lo, int hi,
                         const std::function<bool(const std::vector<int>&)>& enough = nullptr) {
        std::vector<int> chosen;
        std::size_t from = 0;
        const int n = static_cast<int>(ids.size());
        hi = std::min(hi, n);
        while (true) {
            std::vector<move_option> options;
            const int have = static_cast<int>(chosen.size());
            if (have >= lo && (!enough || enough(chosen))) options.push_back({move_part::done});
            if (have < hi)
                for (std::size_t i = from; i < ids.size(); ++i) {
                    auto rest = chosen;
                    rest.insert(rest.end(), ids.begin() + static_cast<std::ptrdiff_t>(i), ids.end());
                    if (static_cast<int>(rest.size()) < lo || (enough && !enough(rest))) break;
                    options.push_back({part, ids[i]});
                }
            const bool only_done = options.size() == 1 && options.front().part == move_part::done;
            if (only_done) return chosen;
            const move_option pick = options.size() == 1 ? options.front() : ask(std::move(options));
            if (pick.part == move_part::done) return chosen;
            chosen.push_back(pick.id);
            from = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), pick.id) - ids.begin()) + 1;
        }
    }
    std::vector<int> ordered(move_part part, std::vector<int> ids, int count = any_number) {
        std::vector<int> result;
        for (count = std::min(count, static_cast<int>(ids.size())); count > 0; --count) {
            const int id = object(part, ids);
            result.push_back(id);
            ids.erase(std::find(ids.begin(), ids.end(), id));
        }
        return result;
    }
    std::vector<int> shares(move_part part, int total, const std::vector<int>& ids, int least, const std::vector<int>& limits = {}) {
        std::vector<int> result;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            int later_least = 0, later_most = 0;
            for (std::size_t j = i + 1; j < ids.size(); ++j) {
                later_least += least;
                later_most += limits.empty() ? any_number : limits[j];
            }
            std::vector<int> values;
            for (int value = std::min(total - later_least, limits.empty() ? any_number : limits[i]); value >= std::max(least, total - later_most); --value)
                values.push_back(value);
            if (values.empty()) throw dead_end{};
            result.push_back(number(part, values, ids[i]));
            total -= result.back();
        }
        if (total != 0) throw dead_end{};
        return result;
    }
};

bool has(const std::vector<int>& ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }
std::vector<int> without(std::vector<int> ids, const std::vector<int>& others) {
    ids.erase(std::remove_if(ids.begin(), ids.end(), [&](int id) { return has(others, id); }), ids.end());
    return ids;
}
std::vector<int> up_to(int most) {
    std::vector<int> result;
    for (int value = 0; value <= most; ++value) result.push_back(value);
    return result;
}
template <class List> std::vector<int> ids_of(const List& list) {
    std::vector<int> result;
    for (const auto& each : list) result.push_back(each.id);
    return result;
}
bool fits(const Battle& b, const permanent& object, const target_filter& filter, int player) {
    return filter.empty() || matches_filter(filter, b, object, player);
}
bool fits(const Battle& b, const card& source, const target_filter& filter, int player) {
    return filter.empty() || matches_filter(filter, painted_subject(b, source, player), player);
}
bool same(const target& x, const target& y) {
    return x.player_index == y.player_index && x.permanent_id == y.permanent_id && x.stack_id == y.stack_id &&
           x.graveyard_id == y.graveyard_id && x.exile_id == y.exile_id;
}
std::array<int, 6> amounts(const mana_pool& m) { return {m.white, m.blue, m.black, m.red, m.green, m.colorless}; }
mana_pool pool_with(const std::array<int, 6>& a) {
    mana_pool m;
    m.white = a[0]; m.blue = a[1]; m.black = a[2]; m.red = a[3]; m.green = a[4]; m.colorless = a[5];
    return m;
}
int all_mana(const Player& p) {
    int sum = p.mana.total();
    for (const auto& each : p.restricted_mana) sum += each.mana.total();
    return sum;
}

cost_choice* choice_of(action_payload& payload) {
    return std::visit([](auto& each) -> cost_choice* {
        using T = std::decay_t<decltype(each)>;
        if constexpr (std::is_same_v<T, activate_action>) return &each.payment.choice;
        else if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> ||
                           std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, prepared_cast_action>)
            return &each.choice;
        else return nullptr;
    }, payload);
}
void pay_exactly(action_payload& payload, const mana_pool& pool) {
    std::visit([&](auto& each) {
        using T = std::decay_t<decltype(each)>;
        if constexpr (std::is_same_v<T, activate_action>) each.payment.mana = pool;
        else if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> ||
                           std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, prepared_cast_action>)
            each.allocation = pool;
    }, payload);
}

class treasurer {
public:
    treasurer(const Battle& b, int player, bool may_make) : b_(b), player_(player), may_make_(may_make) {
        most_ = all_mana(b.players[player]);
        if (!may_make) return;
        Battle paying = b;
        paying.paying_player = player;
        std::map<int, int> best;
        for (const auto& each : uses(paying)) {
            const int gain = all_mana(each.after.players[player]) - all_mana(paying.players[player]);
            best[each.step.object_id] = std::max(best[each.step.object_id], gain);
        }
        for (const auto& each : best) most_ += each.second;
    }
    int most() const { return most_; }
    bool may_make() const { return may_make_; }

    struct use { mana_step step; Battle after; bool plain = false; };
    std::vector<use> uses(const Battle& game) const {
        std::vector<use> result;
        const int before = all_mana(game.players[player_]);
        const auto& state = game.players[player_];
        const auto each_ability = [&](int id, const std::vector<mana_ability>& abilities) {
            const permanent* source = find_permanent(game, id);
            for (const auto& ability : abilities) {
                if (ability.tap_source && source && source->tapped) continue;
                std::vector<std::vector<int>> gone{{}};
                for (const auto& requirement : ability.sacrifices) {
                    std::vector<std::vector<int>> longer;
                    for (const auto& so_far : gone)
                        for (const auto& object : state.battlefield)
                            if (!(requirement.another && object.id == id) && !has(so_far, object.id) &&
                                fits(game, object, requirement.filter, player_)) {
                                longer.push_back(so_far);
                                longer.back().push_back(object.id);
                            }
                    gone = std::move(longer);
                }
                std::vector<std::vector<int>> taps{{}};
                if (ability.tap_cost) {
                    taps.clear();
                    for (const auto& object : state.battlefield)
                        if (!object.tapped && fits(game, object, *ability.tap_cost, player_)) taps.push_back({object.id});
                }
                for (std::size_t option = 0; option < ability.options.size(); ++option)
                    for (const auto& sacrificed : gone)
                        for (const auto& tapped : taps) {
                            mana_step step;
                            step.object_id = id;
                            step.ability_index = ability.index;
                            step.option = static_cast<int>(option);
                            step.choice.sacrifice_ids = sacrificed;
                            step.choice.tap_ids = tapped;
                            Battle after = game;
                            if (!activate_mana_ability(after, player_, id, step.ability_index, step.option, std::nullopt, step.choice)) continue;
                            const auto first = result.size();
                            answered(std::move(step), std::move(after), result);
                            for (auto i = first; i < result.size(); ++i) {
                                const permanent* left = find_permanent(result[i].after, id);
                                result[i].plain = ability.cost.mana_value() == 0 && sacrificed.empty() && tapped.empty() &&
                                                  (!left || left->tapped) && all_mana(result[i].after.players[player_]) >= before;
                            }
                        }
            }
        };
        for (const auto& object : state.battlefield) each_ability(object.id, mana_abilities_of(game, object));
        for (const auto& object : state.hand) each_ability(object.id, hand_mana_abilities(object.source));
        return result;
    }

    mana_pool made(const Battle& before, const Battle& after) const {
        auto gain = gained(before.players[player_], after.players[player_]);
        for (int& each : gain) each = std::max(each, 0);
        return pool_with(gain);
    }

    enum class verdict { no, yes, unsure };
    verdict payable(const game_action& action, const payment_due& due, std::vector<mana_step>& plan) const {
        plan.clear();
        const auto works = [&](const std::vector<mana_step>& steps) {
            game_action whole = action;
            auto& mana = choice_of(whole.payload)->mana;
            mana.insert(mana.end(), steps.begin(), steps.end());
            return is_legal_game_action(b_, whole);
        };
        if (can_pay(due) && works({})) return verdict::yes;
        if (!may_make_) return verdict::no;
        const auto ways = kept(due.game, action);
        const auto& state = due.game.players[player_];
        std::map<int, std::pair<std::array<int, 6>, int>> best;
        for (const auto& each : ways) {
            const auto gain = gained(state, each.after.players[player_]);
            auto& [types, total] = best[each.step.object_id];
            int sum = 0;
            for (std::size_t i = 0; i < 6; ++i) { types[i] = std::max(types[i], gain[i]); sum += std::max(gain[i], 0); }
            total = std::max(total, sum);
        }
        const bool filters = converted(due.game, best);
        payment_due rich = due;
        auto& pool = rich.game.players[player_].mana;
        auto most = amounts(pool);
        int total = all_mana(state);
        for (const auto& each : best) {
            for (std::size_t i = 0; i < 6; ++i) most[i] += each.second.first[i];
            total += each.second.second;
        }
        if (filters) most.fill(total);
        pool = pool_with(most);
        rich.game.players[player_].life = any_number;
        const bool plain = !filters && std::all_of(ways.begin(), ways.end(), [](const use& each) { return each.plain; });
        if (!can_pay(rich) || (plain && due.cost.mana_value() > total + life_symbols(due))) return verdict::no;

        bool complete = true;
        if (simple(due, ways, plan, complete)) {
            if (works(plan)) return verdict::yes;
        } else if (plain && complete) {
            return verdict::no;
        }
        std::set<std::string> seen;
        int left = 150;
        std::vector<mana_step> steps;
        const auto search = [&](const auto& self, const payment_due& now) -> bool {
            if (can_pay(now) && works(steps)) return true;
            auto next = kept(now.game, action);
            const auto kinds = signatures(now.game, next);
            if (!seen.insert(position(now.game, kinds)).second) return false;
            bool whole = true;
            if (std::vector<mana_step> rest; simple(now, next, rest, whole)) {
                auto all = steps;
                all.insert(all.end(), rest.begin(), rest.end());
                if (works(all)) { steps = std::move(all); return true; }
            }
            std::set<std::string> tried;
            for (auto& each : next) {
                if ((each.plain && !filters) || !tried.insert(signature(each.step, kinds)).second) continue;
                if (--left <= 0) return false;
                steps.push_back(each.step);
                payment_due after = now;
                after.game = std::move(each.after);
                if (self(self, after)) return true;
                steps.pop_back();
            }
            return false;
        };
        if (search(search, due)) {
            plan = std::move(steps);
            return verdict::yes;
        }
        return left > 0 ? verdict::no : verdict::unsure;
    }

    std::map<int, std::string> signatures(const Battle& game, const std::vector<use>& ways) const {
        std::map<int, std::string> result;
        const auto& state = game.players[player_];
        for (const auto& each : state.battlefield) {
            auto& text = result[each.id];
            text = each.source->card_name + (each.tapped ? " t" : " u");
            for (const auto& kind : each.counters) text += ',' + kind.first + std::to_string(kind.second);
            for (int used : each.exhausted_mana_abilities) text += 'e' + std::to_string(used);
        }
        for (const auto& each : state.hand) result[each.id] = each.source->card_name + " h";
        for (const auto& each : ways) {
            auto& text = result[each.step.object_id];
            for (int amount : gained(state, each.after.players[player_])) text += ' ' + std::to_string(amount);
            text += '/' + std::to_string(each.after.players[player_].life);
        }
        return result;
    }
    static std::string signature(const mana_step& step, const std::map<int, std::string>& kinds) {
        const auto kind = [&](int id) { const auto at = kinds.find(id); return at == kinds.end() ? std::to_string(id) : at->second; };
        std::string text = kind(step.object_id) + '|' + std::to_string(step.ability_index) + ' ' + std::to_string(step.option);
        for (int id : step.choice.sacrifice_ids) text += "|s" + kind(id);
        for (int id : step.choice.tap_ids) text += "|t" + kind(id);
        for (int answer : step.answers) text += '|' + std::to_string(answer);
        return text;
    }

    std::vector<use> kept(const Battle& game, const game_action& action) const {
        auto payload = action.payload;
        const cost_choice& choice = *choice_of(payload);
        std::vector<int> stay, untapped = choice.tap_ids;
        for (const auto* ids : {&choice.sacrifice_ids, &choice.pitch_ids, &choice.return_ids, &choice.discard_ids, &choice.exile_ids, &choice.delve_ids})
            stay.insert(stay.end(), ids->begin(), ids->end());
        if (const auto* use = std::get_if<activate_action>(&action.payload))
            if (const permanent* source = find_permanent(b_, use->object_id))
                for (const auto& ability : source->source->activated_abilities)
                    if (ability.index == use->ability_index) {
                        if (ability.tap_source) untapped.push_back(source->id);
                        if (ability.sacrifice_source || ability.exile_source || ability.return_source_to_hand || ability.loyalty ||
                            ability.remove_counter_count > 0)
                            stay.push_back(source->id);
                    }
        auto result = uses(game);
        result.erase(std::remove_if(result.begin(), result.end(), [&](const use& each) {
            return std::any_of(stay.begin(), stay.end(), [&](int id) { return engine_detail::locate_card(game, id) && !engine_detail::locate_card(each.after, id); }) ||
                   std::any_of(untapped.begin(), untapped.end(), [&](int id) {
                       const permanent* object = find_permanent(each.after, id);
                       return find_permanent(game, id) && (!object || object->tapped);
                   });
        }), result.end());
        return result;
    }

private:
    const Battle& b_;
    int player_;
    bool may_make_;
    int most_ = 0;

    static int life_symbols(const payment_due& due) {
        const auto& life = due.choice.phyrexian_life;
        return life.empty() ? due.cost.phyrexian_count() : static_cast<int>(std::count(life.begin(), life.end(), true));
    }
    static std::array<int, 6> gained(const Player& before, const Player& after) {
        const auto all = [](const Player& p) {
            auto sum = amounts(p.mana);
            for (const auto& each : p.restricted_mana) {
                const auto more = amounts(each.mana);
                for (std::size_t i = 0; i < 6; ++i) sum[i] += more[i];
            }
            return sum;
        };
        auto result = all(after);
        const auto old = all(before);
        for (std::size_t i = 0; i < 6; ++i) result[i] -= old[i];
        return result;
    }
    bool converted(const Battle& game, std::map<int, std::pair<std::array<int, 6>, int>>& best) const {
        bool result = false;
        for (const auto& object : game.players[player_].battlefield)
            for (const auto& ability : mana_abilities_of(game, object)) {
                if (ability.cost.mana_value() == 0 || (ability.tap_source && object.tapped)) continue;
                result = true;
                for (const auto& option : ability.options) best[-object.id].second = std::max(best[-object.id].second, option.mana_value());
            }
        return result;
    }
    std::string position(const Battle& game, const std::map<int, std::string>& kinds) const {
        std::string text;
        const auto& state = game.players[player_];
        for (int each : amounts(state.mana)) text += std::to_string(each) + ' ';
        for (const auto& some : state.restricted_mana) {
            text += '|' + std::to_string(static_cast<int>(some.restriction));
            for (int each : amounts(some.mana)) text += ' ' + std::to_string(each);
        }
        std::vector<std::string> sorted;
        for (const auto& each : kinds) sorted.push_back(each.second);
        std::sort(sorted.begin(), sorted.end());
        for (const auto& each : sorted) text += each + ';';
        return text + ' ' + std::to_string(state.hand.size()) + ' ' + std::to_string(state.life);
    }
    void answered(mana_step step, Battle after, std::vector<use>& result) const {
        if (!engine_detail::pending_game_event(after)) {
            result.push_back({std::move(step), std::move(after)});
            return;
        }
        if (step.answers.size() >= 6) return;
        std::size_t ways = 0;
        if (zone_choice_player(after) == player_) ways = zone_choice_for(after, player_)->options.size() + 1;
        else if (event_choice_player(after) == player_) ways = event_choice_for(after, player_)->options.size();
        for (std::size_t i = 0; i < ways; ++i) {
            Battle next = after;
            const int answer = static_cast<int>(i);
            const bool good = zone_choice_player(next) == player_
                                  ? choose_zone_replacement(next, player_, zone_choice_for(next, player_)->id, answer)
                                  : choose_game_event(next, player_, event_choice_for(next, player_)->id, answer);
            if (!good) continue;
            mana_step longer = step;
            longer.answers.push_back(answer);
            answered(std::move(longer), std::move(next), result);
        }
    }
    bool simple(const payment_due& due, const std::vector<use>& ways, std::vector<mana_step>& plan, bool& complete) const {
        struct way { const use* used; std::array<int, 6> gain; int life; };
        struct source { std::vector<way> ways; bool gone = false; int id = 0; };
        const auto& state = due.game.players[player_];
        std::vector<source> sources;
        for (const auto& each : ways) {
            if (!each.plain) continue;
            const auto& after = each.after.players[player_];
            payment_due tried = due;
            tried.game = each.after;
            auto gain = gained(state, after);
            if (after.restricted_mana.size() > state.restricted_mana.size()) {
                payment_due only = due;
                auto& mine = only.game.players[player_];
                mine.mana = {};
                mine.restricted_mana = {after.restricted_mana.back()};
                only.cost = {};
                only.cost.generic_cost = after.restricted_mana.back().mana.total();
                only.choice = {};
                only.life = 0;
                if (!can_pay(only)) continue;
            }
            if (std::any_of(gain.begin(), gain.end(), [](int amount) { return amount < 0; })) continue;
            if (sources.empty() || sources.back().id != each.step.object_id) {
                sources.emplace_back();
                sources.back().id = each.step.object_id;
            }
            const permanent* left = find_permanent(each.after, each.step.object_id);
            sources.back().gone = sources.back().gone || !left;
            sources.back().ways.push_back({&each, gain, state.life - after.life});
        }
        sources.erase(std::remove_if(sources.begin(), sources.end(), [](const source& each) { return each.ways.empty(); }), sources.end());
        std::stable_sort(sources.begin(), sources.end(), [](const source& x, const source& y) {
            const auto rank = [](const source& s) { return std::make_tuple(s.gone, s.ways.front().life, s.ways.size()); };
            return rank(x) < rank(y);
        });
        const auto start = amounts(state.mana);
        payment_due trial = due;
        auto& pool = trial.game.players[player_].mana;
        const int cap = due.cost.mana_value() + 1;
        const auto pays = [&](const std::array<int, 6>& mana) {
            pool = pool_with(mana);
            return can_pay(trial);
        };
        std::set<std::pair<std::size_t, std::array<int, 6>>> dead;
        std::vector<const way*> chosen;
        const auto search = [&](const auto& self, std::size_t i, const std::array<int, 6>& mana) -> bool {
            if (pays(mana)) return true;
            if (dead.size() > 20000) complete = false;
            if (i == sources.size() || !complete) return false;
            auto capped = mana;
            for (int& each : capped) each = std::min(each, cap);
            if (!dead.insert({i, capped}).second) return false;
            auto most = mana;
            for (std::size_t j = i; j < sources.size(); ++j)
                for (std::size_t c = 0; c < 6; ++c) {
                    int one = 0;
                    for (const auto& each : sources[j].ways) one = std::max(one, each.gain[c]);
                    most[c] += one;
                }
            if (!pays(most)) return false;
            for (const auto& each : sources[i].ways) {
                auto next = mana;
                for (std::size_t c = 0; c < 6; ++c) next[c] += each.gain[c];
                chosen.push_back(&each);
                if (self(self, i + 1, next)) return true;
                chosen.pop_back();
            }
            return self(self, i + 1, mana);
        };
        if (!search(search, 0, start)) return false;
        for (std::size_t i = chosen.size(); i-- > 0;) {
            auto mana = start;
            for (std::size_t j = 0; j < chosen.size(); ++j)
                if (j != i) for (std::size_t c = 0; c < 6; ++c) mana[c] += chosen[j]->gain[c];
            if (pays(mana)) chosen.erase(chosen.begin() + static_cast<std::ptrdiff_t>(i));
        }
        plan.clear();
        for (const auto* each : chosen) plan.push_back(each->used->step);
        return true;
    }
};

struct programs {
    const Battle& b;
    int player;
    const treasurer& money;
    const move_starts& starts;
    std::vector<move_target> targets;

    int opponent() const { return 1 - player; }

    std::vector<target> legal_targets(const target_spec& spec, int casting_id) const {
        std::vector<target> result;
        for (const auto& each : targets) {
            if (casting_id != 0 && (each.chosen.graveyard_id == casting_id || each.chosen.exile_id == casting_id)) continue;
            if (is_valid_target(b, spec, each.probe, player)) result.push_back(each.chosen);
        }
        return result;
    }
    static target aim(script& s, const std::vector<target>& choices) {
        if (choices.size() == 1) return choices.front();
        std::vector<move_option> options;
        for (const auto& each : choices) { options.push_back({move_part::aim}); options.back().aimed = each; }
        return s.ask(std::move(options)).aimed;
    }
    static std::vector<target> aim_at_set(script& s, const std::vector<target>& choices, std::size_t lo, std::size_t hi) {
        std::vector<target> chosen;
        std::size_t from = 0;
        while (chosen.size() < hi) {
            std::vector<move_option> options;
            if (chosen.size() >= lo) options.push_back({move_part::done});
            for (std::size_t i = from; i < choices.size() && chosen.size() + choices.size() - i >= lo; ++i) {
                options.push_back({move_part::aim, 0, static_cast<int>(i)});
                options.back().aimed = choices[i];
            }
            const move_option pick = options.size() == 1 ? options.front() : s.ask(std::move(options));
            if (pick.part == move_part::done) break;
            chosen.push_back(pick.aimed);
            from = static_cast<std::size_t>(pick.number) + 1;
        }
        return chosen;
    }
    std::vector<target> aim_all(script& s, const std::vector<target_spec>& specs, int casting_id) const {
        const casting_card on_stack(casting_id);
        std::vector<target> result;
        for (std::size_t at = 0; at < specs.size();) {
            const auto& spec = specs[at];
            std::size_t run = 1;
            if (spec.group == divided_target_group)
                while (at + run < specs.size() && specs[at + run].group == divided_target_group) ++run;
            auto choices = legal_targets(spec, casting_id);
            if (run > 1) {
                auto chosen = aim_at_set(s, choices, spec.optional ? 0 : run, run);
                chosen.resize(run);
                result.insert(result.end(), chosen.begin(), chosen.end());
                at += run;
                continue;
            }
            choices.erase(std::remove_if(choices.begin(), choices.end(), [&](const target& each) {
                for (std::size_t j = 0; j < at; ++j)
                    if (spec.group != 0 && spec.group == specs[j].group && same(each, result[j])) return true;
                if (!spec.owner_controls_previous || at == 0) return false;
                const permanent* previous = find_permanent(b, result[at - 1].permanent_id);
                const auto location = engine_detail::locate_card(b, each.graveyard_id);
                return !previous || !location || location->player != previous->controller;
            }), choices.end());
            if (spec.optional) choices.push_back(target{});
            result.push_back(aim(s, choices));
            ++at;
        }
        return result;
    }
    struct aimed { std::vector<target> targets; std::vector<int> division; };
    aimed aim_for(script& s, const card& definition, effect_event event, int index, int source_id, const std::vector<int>& modes,
                  int x, std::size_t slots, int casting_id) const {
        const effect* divided = divided_instruction(definition, event, index, modes);
        if (!divided) return {aim_all(s, targets_needed(definition, event, index, source_id, modes, slots), casting_id), {}};
        const int total = divided->amount_is_x ? x : divided->amount;
        const int count = total > 1 ? s.number(move_part::target_count, [&] {
            std::vector<int> counts{1};
            for (int k = 2; k <= total && k <= static_cast<int>(targets.size()); ++k) counts.push_back(k);
            return counts;
        }()) : 1;
        if (count == 1) return {aim_all(s, targets_needed(definition, event, index, source_id, modes, 0), casting_id), {}};
        const auto at = aim_all(s, targets_needed(definition, event, index, source_id, modes, static_cast<std::size_t>(count)), casting_id);
        return {at, s.shares(move_part::share, total, std::vector<int>(static_cast<std::size_t>(count), 0), 1)};
    }

    std::vector<int> sacrifices(script& s, const std::vector<sacrifice_requirement>& requirements, int source_id) const {
        const auto fitting = [&](const sacrifice_requirement& requirement) {
            std::vector<int> ids;
            for (const auto& object : b.players[player].battlefield)
                if (!(requirement.another && object.id == source_id) && fits(b, object, requirement.filter, player)) ids.push_back(object.id);
            return ids;
        };
        if (requirements.size() > 1 && std::all_of(requirements.begin() + 1, requirements.end(), [](const auto& each) { return each.repeated; })) {
            const int count = static_cast<int>(requirements.size());
            return s.set(move_part::sacrifice, fitting(requirements.front()), count, count);
        }
        std::vector<int> result;
        for (const auto& each : requirements) result.push_back(pick(s, move_part::sacrifice, without(fitting(each), result)));
        return result;
    }
    static int pick(script& s, move_part part, const std::vector<int>& ids) {
        if (ids.empty()) throw dead_end{};
        return s.object(part, ids);
    }
    static std::vector<int> exactly(script& s, move_part part, const std::vector<int>& ids, int count) {
        if (count > static_cast<int>(ids.size())) throw dead_end{};
        return count <= 0 ? std::vector<int>{} : s.set(part, ids, count, count);
    }
    static std::vector<bool> life_or_mana(script& s, int symbols) {
        std::vector<bool> result;
        for (int i = 0; i < symbols; ++i) result.push_back(s.yes(move_part::life_for_mana));
        return result;
    }
    int value_of(int id) const {
        const auto at = engine_detail::locate_card(b, id);
        return at ? engine_detail::definition_at(b, *at).mana_value() : 0;
    }
    unsigned types_of(int id) const {
        const auto at = engine_detail::locate_card(b, id);
        return at ? card_type_bits(engine_detail::definition_at(b, *at)) : 0u;
    }

    void payable_somehow(action_payload payload) const {
        if (!payment_due_for(b, {player, std::move(payload)}, true)) throw dead_end{};
    }

    action_payload paid(script& s, action_payload payload) const {
        s.verified = true;
        while (true) {
            const game_action action{player, payload};
            if (s.searching && s.at == s.answers.size()) {
                const auto due = payment_due_for(b, action);
                if (!due) throw dead_end{};
                std::vector<mana_step> plan;
                const auto verdict = money.payable(action, *due, plan);
                throw settled{verdict == treasurer::verdict::yes, verdict != treasurer::verdict::unsure};
            }
            auto& mana = choice_of(payload)->mana;
            std::vector<std::size_t> key(s.answers.begin(), s.answers.begin() + static_cast<std::ptrdiff_t>(s.at));
            key.push_back(mana.size());
            auto& now = moments[key];
            if (!now) now = std::make_shared<const moment>(moment_of(action));
            const move_option pick = now->options.size() == 1 ? now->options.front() : s.ask(now->options);
            if (pick.part == move_part::make_mana) {
                mana.push_back(pick.mana);
                continue;
            }
            if (pick.part == move_part::pay_automatically) {
                mana.insert(mana.end(), now->plan.begin(), now->plan.end());
                return payload;
            }
            return spent(s, payload, *now->due);
        }
    }
    struct moment {
        std::optional<payment_due> due{};
        std::vector<mana_step> plan{};
        std::vector<move_option> options{};
    };
    mutable std::map<std::vector<std::size_t>, std::shared_ptr<const moment>> moments{};
    moment moment_of(const game_action& action) const {
            moment result;
            result.due = payment_due_for(b, action);
            const auto& due = result.due;
            if (!due) return result;
            const auto verdict = money.payable(action, *due, result.plan);
            auto& options = result.options;
            const bool enough = verdict == treasurer::verdict::yes && result.plan.empty();
            if (enough) options.push_back({move_part::pay});
            else if (verdict == treasurer::verdict::yes) options.push_back({move_part::pay_automatically});
            if (verdict == treasurer::verdict::no) return result;
            if (money.may_make()) {
                const auto ways = money.kept(due->game, action);
                const auto kinds = money.signatures(due->game, ways);
                std::map<std::string, bool> possible;
                for (const auto& each : ways) {
                    const auto [known, first] = possible.insert({treasurer::signature(each.step, kinds), true});
                    if (first) {
                        auto next = action;
                        choice_of(next.payload)->mana.push_back(each.step);
                        payment_due after = *due;
                        after.game = each.after;
                        std::vector<mana_step> rest;
                        known->second = money.payable(next, after, rest) != treasurer::verdict::no;
                    }
                    if (!known->second) continue;
                    options.push_back({move_part::make_mana, each.step.object_id});
                    options.back().mana = each.step;
                    options.back().pool = money.made(due->game, each.after);
                }
            }
            return result;
    }
    action_payload spent(script& s, action_payload payload, const payment_due& due) const {
        if (!due.cost.generic_cost && !due.cost.x_count && due.cost.hybrid.empty()) return payload;
        const auto available = spendable_mana(due);
        const auto have = amounts(available);
        if (std::count_if(have.begin(), have.end(), [](int n) { return n > 0; }) < 2) return payload;
        using counts = std::array<int, 6>;
        std::set<counts> minima;
        int needed = 0;
        auto choice = due.choice;
        if (due.spell && (*due.spell)->x_life_cost) choice.x = 0;
        const auto hybrids = choice.hybrid.empty() ? due.cost.hybrid.size() : 0;
        if (hybrids > 12) throw dead_end{};
        if (hybrids) choice.hybrid.resize(hybrids);
        for (unsigned mask = 0; mask < (1u << hybrids); ++mask) {
            for (std::size_t i = 0; i < hybrids; ++i) choice.hybrid[i] = (mask >> i) & 1u;
            const auto cost = apply_cost_choice(due.cost, choice);
            if (!cost || !can_pay(available, cost->mana)) continue;
            needed = cost->mana.mana_value();
            minima.insert(amounts(to_pool(cost->mana)));
        }
        if (minima.empty()) throw dead_end{};

        const auto tail = [](const counts& values, std::size_t at) {
            return std::accumulate(values.begin() + static_cast<std::ptrdiff_t>(at + 1), values.end(), 0);
        };
        std::set<counts, std::greater<counts>> payments;
        counts spent{};
        for (const auto& minimum : minima) {
            const auto fill = [&](const auto& self, std::size_t at, int left) -> void {
                if (at == have.size()) { payments.insert(spent); return; }
                const int lo = std::max(minimum[at], left - tail(have, at));
                const int hi = std::min(have[at], left - tail(minimum, at));
                for (int n = hi; n >= lo && payments.size() <= direct_choices; --n) {
                    spent[at] = n;
                    self(self, at + 1, left - n);
                }
            };
            fill(fill, 0, needed);
            if (payments.size() > direct_choices) break;
        }
        if (payments.size() == 1) return payload;
        if (payments.size() <= direct_choices) {
            std::vector<move_option> options{{move_part::spend}};
            for (const auto& allocation : payments) {
                options.push_back({move_part::spend});
                options.back().pool = pool_with(allocation);
            }
            const auto pool = s.ask(std::move(options)).pool;
            if (pool.total()) pay_exactly(payload, pool);
            return payload;
        }

        bool allow_default = true;
        int left = needed;
        for (std::size_t at = 0; at < have.size(); ++at) {
            int lo = std::max(0, left - tail(have, at)), hi = std::min(have[at], left);
            const auto fits = [&](const counts& minimum, int first, int last) {
                return minimum[at] <= last && tail(minimum, at) <= left - first;
            };
            while (lo < hi) {
                const int width = (hi - lo) / static_cast<int>(direct_choices) + 1;
                std::vector<move_option> options;
                for (int first = lo; first <= hi; first += width) {
                    const int last = std::min(hi, first + width - 1);
                    if (std::any_of(minima.begin(), minima.end(), [&](const counts& m) { return fits(m, first, last); }))
                        options.push_back({move_part::spend, 0, 0, {static_cast<int>(at), first, last}});
                }
                if (allow_default && options.size() > 1) options.insert(options.begin(), move_option{move_part::spend});
                if (options.size() > 1) allow_default = false;
                const auto& pick = options.size() == 1 ? options.front() : s.ask(std::move(options));
                if (pick.numbers.empty()) return payload;
                lo = pick.numbers[1];
                hi = pick.numbers[2];
            }
            for (auto it = minima.begin(); it != minima.end(); )
                if (fits(*it, lo, lo)) ++it;
                else it = minima.erase(it);
            spent[at] = lo;
            left -= lo;
        }
        const auto pool = pool_with(spent);
        if (pool.total() > 0) pay_exactly(payload, pool);
        return payload;
    }

    action_payload cast(script& s, const spell_start& start) const {
        const auto& state = b.players[player];
        card definition = start.definition;
        cost_choice choice = start.base;
        const bool in_hand = std::any_of(state.hand.begin(), state.hand.end(), [&](const auto& each) { return each.id == start.spell_id; });
        const bool in_graveyard = std::any_of(state.graveyard.begin(), state.graveyard.end(), [&](const auto& each) { return each.id == start.spell_id; });

        while (definition.has_subtype("Arcane")) {
            std::vector<move_option> options{{move_part::done}};
            for (const auto& object : state.hand) {
                auto ids = choice.splice_ids;
                ids.push_back(object.id);
                mana_cost cost;
                if (!has(choice.splice_ids, object.id) && spliced_definition(b, player, start.spell_id, start.definition, ids, cost))
                    options.push_back({move_part::splice, object.id});
            }
            if (options.size() == 1) break;
            const move_option pick = s.ask(std::move(options));
            if (pick.part == move_part::done) break;
            choice.splice_ids.push_back(pick.id);
            mana_cost cost;
            definition = *spliced_definition(b, player, start.spell_id, start.definition, choice.splice_ids, cost);
        }
        if (start.alternatives && !definition.bestowed) {
            std::vector<int> forms{0};
            if (!definition.overload_effects.empty()) forms.push_back(1);
            if (std::any_of(definition.cost_options.begin(), definition.cost_options.end(), [](const auto& each) { return each.kind == cost_option_kind::bestow; }))
                forms.push_back(2);
            const int form = s.number(move_part::form, forms);
            if (form == 1) definition = overloaded_definition(definition);
            else if (form == 2) definition = bestowed_definition(definition);
        }
        const additional_cost* extra = nullptr;
        if (!definition.additional_choices.empty()) {
            std::vector<int> positions;
            for (const auto& each : definition.additional_choices) positions.push_back(each.position);
            choice.additional_choice = s.number(move_part::additional_cost, positions, 0, start.definition);
            for (const auto& each : definition.additional_choices) if (each.position == choice.additional_choice) extra = &each;
        }
        const cost_option *option = nullptr, *kicker = nullptr, *buyback = nullptr, *counted = nullptr;
        bool delve = false;
        std::vector<int> positions;
        if (!definition.bestowed && !definition.overloaded) positions.push_back(0);
        for (const auto& each : definition.cost_options) {
            const auto kind = each.kind;
            if (kind == cost_option_kind::kicker) kicker = kicker ? kicker : &each;
            else if (kind == cost_option_kind::buyback) buyback = buyback ? buyback : &each;
            else if (kind == cost_option_kind::delve) delve = true;
            else if (is_counted_cost(kind)) counted = counted ? counted : &each;
            else if (kind == cost_option_kind::plot || kind == cost_option_kind::miracle || kind == cost_option_kind::foretell || kind == cost_option_kind::splice) continue;
            else if ((kind == cost_option_kind::overload) != definition.overloaded || (kind == cost_option_kind::bestow) != definition.bestowed) continue;
            else if (start.alternatives && !(kind == cost_option_kind::warp && !in_hand)) positions.push_back(each.position);
        }
        if (positions.empty()) throw dead_end{};
        choice.option = s.number(move_part::alternative_cost, positions, 0, start.definition);
        if (choice.option != 0) option = definition.cost_option_at(choice.option);
        const bool set_mode = definition.modes && definition.modes->kicker_picks;
        if (kicker) choice.kicked = s.yes(move_part::kicker);
        if (buyback) choice.buyback = s.yes(move_part::buyback);
        if (counted) choice.replicate = s.number(move_part::replicate, up_to(std::min(1000, money.most() / std::max(1, counted->mana.mana_value()))));

        mana_cost base = option ? option->mana : start.paid ? *start.paid : definition.cost;
        if (choice.kicked) base += kicker->mana;
        if (choice.buyback) base += buyback->mana;
        const int cheaper = (in_graveyard ? graveyard_spell_reduction(b, player) : 0) + spell_cost_reduction(b, player, definition, in_hand);
        const int helpers = (delve ? static_cast<int>(state.graveyard.size()) : 0) +
                            (definition.has_keyword(keyword::improvise) ? static_cast<int>(state.battlefield.size()) : 0);
        if (base.x_count > 0) choice.x = s.number(move_part::x, up_to((money.most() + cheaper + helpers) / base.x_count));
        else if (definition.x_life_cost) choice.x = s.number(move_part::x, up_to(std::max(state.life, 0)));
        if (definition.modes) {
            const auto& rule = *definition.modes;
            if (set_mode) choice.modes = {choice.kicked ? 2 : 1};
            else choice.modes = modes(s, &rule);
        }
        choice.phyrexian_life = life_or_mana(s, base.phyrexian_count());

        auto requirements = definition.additional_sacrifices;
        int discards = (start.retrace ? 1 : 0) + (definition.modes ? definition.modes->escalate_discard * std::max(0, static_cast<int>(choice.modes.size()) - 1) : 0);
        int exiles = start.escape;
        const auto add = [&](const additional_cost& cost) {
            if (cost.kind == additional_cost_kind::sacrifice) requirements.push_back({cost.filter, false});
            else if (cost.kind == additional_cost_kind::discard) discards += cost.amount;
            else if (cost.kind == additional_cost_kind::exile_graveyard) exiles += cost.amount;
        };
        for (const auto& cost : definition.additional_costs) add(cost);
        if (extra) add(*extra);
        if (start.own_graveyard_cost && definition.cast_from_graveyard && definition.cast_from_graveyard->sacrifice_filter)
            requirements.push_back({*definition.cast_from_graveyard->sacrifice_filter, false});
        for (int i = 0; option && i < option->sacrifice; ++i) requirements.push_back({option->sacrifice_filter, false});
        for (int i = 0; choice.kicked && i < kicker->sacrifice; ++i) requirements.push_back({kicker->sacrifice_filter, false});
        choice.sacrifice_ids = sacrifices(s, requirements, 0);
        const auto hand = without(ids_of(state.hand), {start.spell_id});
        if (option && option->exile_from_hand > 0) {
            std::vector<int> ids;
            for (const auto& each : state.hand)
                if (each.id != start.spell_id && fits(b, each.source, option->exile_filter, player)) ids.push_back(each.id);
            choice.pitch_ids = exactly(s, move_part::exile_from_hand, ids, option->exile_from_hand);
        }
        if (option && option->return_to_hand > 0) {
            std::vector<int> ids;
            for (const auto& each : state.battlefield)
                if (!has(choice.sacrifice_ids, each.id) && fits(b, each, option->return_filter, player)) ids.push_back(each.id);
            choice.return_ids = exactly(s, move_part::return_to_hand, ids, option->return_to_hand);
        }
        choice.discard_ids = exactly(s, move_part::discard, without(hand, choice.pitch_ids), discards);
        auto graveyard = without(ids_of(state.graveyard), {start.spell_id});
        const int types = start.own_graveyard_cost && definition.cast_from_graveyard ? definition.cast_from_graveyard->escape_types : 0;
        const int evidence = option ? option->collect_evidence : 0;
        if (evidence > 0) {
            choice.exile_ids = s.set(move_part::exile_from_graveyard, graveyard, 0, any_number, [&](const std::vector<int>& ids) {
                int sum = 0;
                for (int id : ids) sum += value_of(id);
                return sum >= evidence;
            });
        } else if (types > 0) {
            choice.exile_ids = s.set(move_part::exile_from_graveyard, graveyard, 0, any_number, [&](const std::vector<int>& ids) {
                unsigned all = 0;
                for (int id : ids) all |= types_of(id);
                return count_bits(all) >= types;
            });
        } else if (exiles > 0) {
            auto ids = graveyard;
            if (start.escape > 0) {
                for (int id : choice.sacrifice_ids)
                    if (const permanent* object = find_permanent(b, id); object && !object->source->token && object->identity.owner == player) ids.push_back(id);
                ids.insert(ids.end(), choice.discard_ids.begin(), choice.discard_ids.end());
            }
            choice.exile_ids = exactly(s, move_part::exile_from_graveyard, ids, exiles);
        }
        if (delve || definition.has_keyword(keyword::improvise)) {
            mana_cost raised = base;
            if (base.x_count > 0) raised = raised.with_x(choice.x);
            raised.generic_cost += start.increase;
            for (int i = 0; counted && i < choice.replicate; ++i) raised += counted->mana;
            int generic = std::max(0, adjusted_spell_cost(b, player, definition, raised, in_hand).generic_cost - (in_graveyard ? graveyard_spell_reduction(b, player) : 0));
            if (delve) {
                choice.delve_ids = s.set(move_part::delve, without(graveyard, choice.exile_ids), 0, generic);
                generic -= static_cast<int>(choice.delve_ids.size());
            }
            if (definition.has_keyword(keyword::improvise)) {
                std::vector<int> ids;
                for (const auto& each : state.battlefield)
                    if (!each.tapped && current_has_type(b, each, card_type::artifact)) ids.push_back(each.id);
                choice.tap_ids = s.set(move_part::tap, ids, 0, generic);
            }
        }
        s.cost_fixed = true;

        const bool counted_x = std::any_of(definition.cost_options.begin(), definition.cost_options.end(),
            [](const cost_option& each) { return each.kind == cost_option_kind::multikicker || each.kind == cost_option_kind::squad; });
        const bool any_targets = std::any_of(definition.effects.begin(), definition.effects.end(),
            [](const effect& each) { return each.any_targets && each.event == effect_event::cast; });
        const int x = counted_x ? choice.replicate : choice.x;
        payable_somehow(start.make({}, choice));
        aimed at;
        if (any_targets) {
            const auto specs = targets_needed(definition, effect_event::cast, 1, 0, choice.modes, 1);
            const casting_card on_stack(start.spell_id);
            const auto choices = legal_targets(specs.front(), start.spell_id);
            at.targets = aim_at_set(s, choices, 0, choices.size());
        } else {
            at = aim_for(s, definition, effect_event::cast, 1, 0, choice.modes, choice.x, counted_target_slots(definition, effect_event::cast, 1, x, 0), start.spell_id);
        }
        choice.division = at.division;
        return paid(s, start.make(at.targets, choice));
    }

    static std::vector<int> modes(script& s, const card::mode_rule* rule, int x = 0) {
        if (!rule) return {};
        const int most = rule->max_is_x ? std::min(rule->choose_max, std::max(x, 0)) : rule->choose_max;
        if (most < rule->choose_min) throw dead_end{};
        if (most <= static_cast<int>(direct_choices)) {
            const auto choices = mode_choices(rule, direct_choices + 1, x);
            if (choices.size() == 1) return choices.front();
            if (choices.size() <= direct_choices) {
                std::vector<move_option> options;
                for (const auto& each : choices) options.push_back({move_part::modes, 0, 0, each});
                return s.ask(std::move(options)).numbers;
            }
        }
        std::vector<int> chosen;
        int from = 1;
        while (static_cast<int>(chosen.size()) < most) {
            std::vector<move_option> options;
            const int shortfall = rule->choose_min - static_cast<int>(chosen.size());
            if (shortfall <= 0) options.push_back({move_part::done});
            const int last = rule->repeatable ? rule->count : rule->count - std::max(0, shortfall - 1);
            for (int mode = from; mode <= last; ++mode) options.push_back({move_part::modes, 0, 0, {mode}});
            const auto& pick = options.size() == 1 ? options.front() : s.ask(std::move(options));
            if (pick.part == move_part::done) break;
            chosen.push_back(pick.numbers.front());
            from = chosen.back() + (rule->repeatable ? 0 : 1);
        }
        return chosen;
    }

    action_payload activate(script& s, const activation_start& start) const {
        const auto& state = b.players[player];
        const auto& ability = start.ability;
        const permanent* source = start.permanent ? find_permanent(b, start.source_id) : nullptr;
        activation_payment payment;
        auto& choice = payment.choice;
        choice.modes = modes(s, mode_rule_of(start.definition, effect_event::activated, ability.index));
        if (ability.loyalty_x) choice.x = s.number(move_part::x, up_to(source ? source->counter_count("loyalty") : 0));
        else if (ability.mana.x_count > 0)
            choice.x = s.number(move_part::x, up_to((money.most() + ability_cost_reduction(b, player, source) + ability_cost_reduction(b, player, source, true)) / ability.mana.x_count));
        if (ability.remove_counter_kind == "any" && source && source->counters.size() > 1) {
            std::vector<int> kinds;
            for (std::size_t i = 1; i <= source->counters.size(); ++i) kinds.push_back(static_cast<int>(i));
            choice.counter_kind = s.number(move_part::counter_kind, kinds, start.source_id);
        }
        choice.phyrexian_life = life_or_mana(s, ability.mana.phyrexian_count());
        choice.sacrifice_ids = sacrifices(s, ability.sacrifices, start.source_id);
        choice.pitch_ids = exactly(s, move_part::exile_from_hand, ids_of(state.hand), ability.exile_hand_cost);
        choice.discard_ids = exactly(s, move_part::discard, without(ids_of(state.hand), choice.pitch_ids), ability.discard_cost);
        choice.exile_ids = exactly(s, move_part::exile_from_graveyard, ids_of(state.graveyard), ability.exile_graveyard_cost);
        if (ability.ninjutsu) choice.return_ids = {pick(s, move_part::return_to_hand, unblocked_attackers(b, player))};
        else if (ability.return_filter) {
            std::vector<int> ids;
            for (const auto& each : state.battlefield) if (fits(b, each, *ability.return_filter, player)) ids.push_back(each.id);
            choice.return_ids = {pick(s, move_part::return_to_hand, ids)};
        }
        if (ability.crew > 0) {
            std::vector<int> ids;
            std::map<int, int> power;
            for (const auto& each : state.battlefield)
                if (each.id != start.source_id && !each.tapped && current_has_type(b, each, card_type::creature)) {
                    ids.push_back(each.id);
                    power[each.id] = std::max(ability.saddle ? current_power(b, each) : crew_power(b, each), 0);
                }
            choice.tap_ids = s.set(move_part::tap, ids, 0, any_number, [&](const std::vector<int>& crew) {
                int sum = 0;
                for (int id : crew) sum += power[id];
                return sum >= ability.crew;
            });
        } else if (ability.waterbend) {
            const int generic = std::min(ability.mana.generic_cost, activation_mana_cost(b, player, ability, source, &start.definition.get()).generic_cost);
            choice.tap_ids = s.set(move_part::tap, waterbend_candidates(b, player, ability.tap_source ? start.source_id : 0), 0, generic);
        } else if (ability.tap_filter) {
            choice.tap_ids = {pick(s, move_part::tap, tap_cost_candidates(b, player, *ability.tap_filter))};
        }
        s.cost_fixed = true;
        payable_somehow(activate_action{start.source_id, start.named > 0 ? start.named : ability.index, {}, payment});
        const bool x_targets = std::any_of(start.definition->effects.begin(), start.definition->effects.end(), [&](const effect& each) {
            return each.targets_x && each.event == effect_event::activated && each.ability_index == ability.index;
        });
        const auto at = aim_for(s, start.definition, effect_event::activated, ability.index, start.source_id, choice.modes, choice.x,
                                x_targets ? static_cast<std::size_t>(choice.x) : 0, 0);
        choice.division = at.division;
        return paid(s, activate_action{start.source_id, start.named > 0 ? start.named : ability.index, at.targets, payment});
    }

    action_payload run(script& s, decision_kind kind) const {
        switch (kind) {
            case decision_kind::opening_hand: return opening_hand(s);
            case decision_kind::library_look: return library_look(s);
            case decision_kind::trigger: return trigger(s);
            case decision_kind::priority:
            case decision_kind::optional_choice: return start_something(s);
            case decision_kind::attackers: return attackers(s);
            case decision_kind::blockers: return blockers(s);
            case decision_kind::combat_damage: return combat_damage(s);
            case decision_kind::discard: {
                const auto& hand = b.players[player].hand;
                return discard_action{exactly(s, move_part::discard, ids_of(hand), static_cast<int>(hand.size() - std::min(hand.size(), hand_size_limit(b, player))))};
            }
            case decision_kind::game_event:
                if (const auto choice = event_choice_for(b, player); choice && choice->kind == event_choice_kind::damage_distribution) {
                    std::vector<int> limits, places;
                    for (const auto& each : choice->options) { limits.push_back(each.limit); places.push_back(static_cast<int>(places.size()) + 1); }
                    return game_event_action{choice->id, 0, s.shares(move_part::prevent, choice->amount_to_distribute, places, 0, limits)};
                }
                return one_of(s, starts.whole);
            case decision_kind::hand_choice: {
                const auto view = hand_choice_for(b, player);
                std::vector<int> ids;
                for (const auto& each : view->cards) if (each.eligible) ids.push_back(each.object_id);
                auto picked = s.set(move_part::pick, ids, view->min, view->count);
                if (view->to_library_top) picked = s.ordered(move_part::next, picked);
                return hand_choice_action{view->request_id, picked};
            }
            case decision_kind::permanent_choice: {
                const auto view = permanent_choice_for(b, player);
                std::vector<int> ids;
                for (const auto& each : view->options) ids.push_back(each.object_id);
                return permanent_choice_action{view->request_id, s.set(move_part::pick, ids, view->min, view->count)};
            }
            case decision_kind::copy_targets: return copy_targets(s);
            default: return one_of(s, starts.whole);
        }
    }
    static action_payload one_of(script& s, const std::vector<game_action>& whole) {
        if (whole.size() == 1) return whole.front().payload;
        std::vector<move_option> options;
        for (const auto& each : whole) { options.push_back({move_part::whole}); options.back().whole = each; }
        return s.ask(std::move(options)).whole->payload;
    }

    action_payload start_something(script& s) const {
        std::vector<move_option> options;
        for (const auto& each : starts.whole) { options.push_back({move_part::whole}); options.back().whole = each; }
        const auto spells = options.size(), abilities = spells + starts.spells.size();
        std::map<int, int> ways;
        for (const auto& each : starts.spells) {
            int id = each.spell_id;
            if (const auto made = each.make({}, {}); const auto* prepared = std::get_if<prepared_cast_action>(&made)) id = prepared->object_id;
            options.push_back({move_part::cast, id, ways[id]++});
            options.back().card = each.definition;
        }
        ways.clear();
        for (const auto& each : starts.activations) {
            options.push_back({move_part::activate, each.source_id, ways[each.source_id]++});
            options.back().card = each.definition;
            options.back().ability = each.named > 0 ? each.named : each.ability.index;
        }
        const auto only = options.size() == 1;
        const move_option pick = only ? options.front() : s.ask(std::move(options));
        if (pick.part == move_part::whole) return pick.whole->payload;
        const std::size_t at = only ? 0 : s.answers[s.at - 1];
        return pick.part == move_part::cast ? cast(s, starts.spells[at - spells]) : activate(s, starts.activations[at - abilities]);
    }

    action_payload opening_hand(script& s) const {
        const auto& state = b.players[player];
        std::vector<move_option> options;
        for (const auto& each : starts.whole)
            if (std::holds_alternative<keep_action>(each.payload) || std::holds_alternative<mulligan_action>(each.payload)) {
                options.push_back({move_part::whole});
                options.back().whole = each;
            }
        const auto hand = ids_of(state.hand);
        if (b.begin_choice) {
            for (const auto& each : state.hand) if (can_begin_with(each.source)) options.push_back({move_part::pick, each.id});
            const move_option first = options.size() == 1 ? options.front() : s.ask(std::move(options));
            if (first.part == move_part::whole) return first.whole->payload;
            const auto others = without(hand, {first.id});
            return begin_action{first.id, others.empty() ? 0 : s.object(move_part::exile_from_hand, others)};
        }
        if (state.mulligans > 0 && !state.mulligan_bottomed)
            for (int id : hand) options.push_back({move_part::next, id});
        const move_option first = options.size() == 1 ? options.front() : s.ask(std::move(options));
        if (first.part == move_part::whole) return first.whole->payload;
        std::vector<int> bottom{first.id};
        const auto rest = s.ordered(move_part::next, without(hand, bottom), state.mulligans - 1);
        bottom.insert(bottom.end(), rest.begin(), rest.end());
        return bottom_action{bottom};
    }

    action_payload library_look(script& s) const {
        const auto look = library_look_for(b, player);
        const auto& spec = look->spec;
        std::vector<int> ids;
        for (const auto& each : look->cards) ids.push_back(each.object_id);
        library_look_choice choice;
        if (spec.mode == look_mode::arrange) {
            choice.top = s.ordered(move_part::next, ids);
            if (spec.may_shuffle) choice.shuffle = s.yes(move_part::shuffle);
        } else if (spec.mode == look_mode::take) {
            std::vector<int> eligible;
            for (const auto& each : look->cards) if (each.can_take) eligible.push_back(each.object_id);
            auto taken = s.set(move_part::pick, eligible, spec.take_optional ? 0 : look->must_take, look->must_take);
            auto rest = without(ids, taken);
            if (spec.take_to_top) choice.top = s.ordered(move_part::next, taken);
            else choice.hand = taken;
            if (spec.rest_to_graveyard) choice.graveyard = rest;
            else choice.bottom = spec.bottom_random ? rest : s.ordered(move_part::next, rest);
        } else {
            std::vector<int> away;
            for (int id : ids) {
                const bool stays = s.ask({{move_part::on_top, id}, {move_part::away, id}}).part == move_part::on_top;
                (stays ? choice.top : away).push_back(id);
            }
            choice.top = s.ordered(move_part::next, choice.top);
            if (spec.mode == look_mode::scry) choice.bottom = s.ordered(move_part::next, away);
            else choice.graveyard = away;
        }
        return look_action{look->request_id, choice};
    }

    action_payload trigger(script& s) const {
        const auto& pending = b.priority.pending;
        std::vector<move_option> options;
        for (std::size_t i = 0; i < pending.size(); ++i) {
            if (pending[i].controller != player || !can_be_placed_now(b, i)) continue;
            options.push_back({move_part::trigger, pending[i].source_object_id, static_cast<int>(i)});
            if (unrevealed_miracle(pending[i])) options.push_back({move_part::leave_unrevealed, pending[i].source_object_id, static_cast<int>(i)});
        }
        const move_option pick = options.size() == 1 ? options.front() : s.ask(std::move(options));
        const auto index = static_cast<std::size_t>(pick.number);
        if (pick.part == move_part::leave_unrevealed) return trigger_action{index, {}, {}, {0}};
        const auto& entry = pending[index];
        const auto chosen = modes(s, mode_rule_of(entry.source, entry.event, entry.ability_index), entry.x);
        const auto at = aim_for(s, entry.source, entry.event, entry.ability_index, entry.source_object_id, chosen, entry.x,
                                engine_detail::counted_targets(entry), 0);
        return trigger_action{index, at.targets, at.division, chosen};
    }

    action_payload copy_targets(script& s) const {
        const auto view = copy_targets_for(b, player);
        std::vector<target> result;
        for (std::size_t i = 0; i < view->specs.size(); ++i) {
            std::vector<target> choices{target{}};
            if (i >= view->targets.size() || !engine_detail::no_target(view->targets[i]))
                for (const auto& each : legal_targets(view->specs[i], 0)) choices.push_back(each);
            result.push_back(aim(s, choices));
        }
        return copy_action{view->request_id, result};
    }

    action_payload attackers(script& s) const {
        const auto& field = b.players[player].battlefield;
        std::vector<int> able, required, walkers;
        for (int index : required_attackers(b, player)) required.push_back(field[static_cast<std::size_t>(index)].id);
        for (const auto& object : field) if (can_attack(b, object)) able.push_back(object.id);
        for (const auto& object : b.players[opponent()].battlefield)
            if (current_has_type(b, object, card_type::planeswalker)) walkers.push_back(object.id);
        attack_action action;
        for (int id : able) {
            std::vector<int> ways{0};
            ways.insert(ways.end(), walkers.begin(), walkers.end());
            if (!has(required, id)) ways.insert(ways.begin(), -1);
            const int way = s.number(move_part::attack, ways, id);
            if (way < 0) continue;
            action.attacker_ids.push_back(id);
            action.planeswalker_ids.push_back(way);
        }
        if (std::all_of(action.planeswalker_ids.begin(), action.planeswalker_ids.end(), [](int id) { return id == 0; })) action.planeswalker_ids.clear();
        return action;
    }

    action_payload blockers(script& s) const {
        std::vector<int> attacking;
        for (const auto& object : b.players[opponent()].battlefield) if (object.attacking) attacking.push_back(object.id);
        block_action action;
        std::vector<int> blocked;
        for (const auto& object : b.players[player].battlefield) {
            if (!current_has_type(b, object, card_type::creature) || object.tapped) continue;
            std::vector<int> ways;
            for (int id : attacking) if (has(blocked, id)) ways.push_back(id);
            ways.push_back(0);
            for (int id : attacking) if (!has(blocked, id)) ways.push_back(id);
            ways.erase(std::remove_if(ways.begin(), ways.end(), [&](int id) { return id != 0 && !engine_detail::may_block(b, object, *find_permanent(b, id)); }), ways.end());
            const int way = s.number(move_part::block, ways, object.id);
            if (way == 0) continue;
            action.blocks.push_back({object.id, way});
            blocked.push_back(way);
        }
        return action;
    }

    action_payload combat_damage(script& s) const {
        damage_action action;
        for (const auto& choice : pending_combat_damage(b)) {
            combat_damage_assignment assignment{choice.attacker_id, {}};
            int left = choice.damage;
            for (std::size_t i = 0; i < choice.blockers.size(); ++i) {
                const auto& blocker = choice.blockers[i];
                std::vector<int> values;
                if (i + 1 == choice.blockers.size() && !choice.can_damage_defender) values = {left};
                else for (int value = left; value >= 0; --value) values.push_back(value);
                const int amount = s.number(move_part::damage, values, blocker.id);
                assignment.blockers.push_back({blocker.id, amount});
                left -= amount;
            }
            assignment.to_defender = left;
            action.assignments.push_back(std::move(assignment));
        }
        return action;
    }
};

struct outcome {
    std::optional<action_payload> payload{};
    std::vector<move_option> options{};
    bool cost_fixed = false;
    bool verified = false;
    bool dead = false;
    std::optional<settled> known{};
};
}

struct move_builder::state {
    Battle b;
    game_decision decision;
    move_starts starts;
    treasurer money;
    programs program;
    std::vector<std::size_t> answers{};
    std::vector<move_option> selected{};
    std::vector<std::size_t> selection_depths{};
    std::vector<move_option> options{};
    std::vector<std::size_t> places{};
    std::set<std::vector<std::size_t>> stuck{};
    std::optional<game_action> finished{};

    state(const Battle& battle, bool may_make, bool start = true)
        : b(battle), decision(current_decision(b)), starts(starts_for(b, decision.kind)), money(b, std::max(decision.player, 0), may_make),
          program{b, std::max(decision.player, 0), money, starts, engine_detail::everything_to_target(b, std::max(decision.player, 0))} {
        if (start) proceed();
    }
    static move_starts starts_for(const Battle& b, decision_kind kind) {
        if (kind == decision_kind::priority || kind == decision_kind::optional_choice) return engine_detail::starts_of_moves(b);
        switch (kind) {
            case decision_kind::library_look: case decision_kind::trigger: case decision_kind::attackers: case decision_kind::blockers:
            case decision_kind::combat_damage: case decision_kind::discard: case decision_kind::hand_choice:
            case decision_kind::permanent_choice: case decision_kind::copy_targets: return {};
            default: return {legal_game_actions(b), {}, {}};
        }
    }

    outcome run(const std::vector<std::size_t>& given, bool searching) const {
        script s{given, searching};
        outcome result;
        try {
            result.payload = program.run(s, decision.kind);
        } catch (const question&) {
            result.options = std::move(s.asked);
            result.cost_fixed = s.cost_fixed;
            result.verified = s.verified;
        } catch (const dead_end&) {
            result.dead = true;
        } catch (const settled& how) {
            result.known = how;
        }
        return result;
    }

    enum class verdict { no, yes, unsure, too_dear };
    verdict leads_somewhere(std::vector<std::size_t>& given, int& tries) const {
        if (stuck.count(given)) return verdict::no;
        if (--tries < 0) return verdict::unsure;
        const auto now = run(given, true);
        if (now.dead) return verdict::no;
        if (now.known) return now.known->possible ? verdict::yes : now.known->sure ? verdict::too_dear : verdict::unsure;
        if (now.payload) return is_legal_game_action(b, {decision.player, *now.payload}) ? verdict::yes : verdict::no;
        bool unsure = false;
        for (std::size_t i = 0; i < now.options.size(); ++i) {
            given.push_back(i);
            const auto found = leads_somewhere(given, tries);
            given.pop_back();
            if (found == verdict::yes) return found;
            if ((found == verdict::too_dear || found == verdict::unsure) && now.cost_fixed) return found;
            unsure = unsure || found == verdict::unsure;
            if (tries < 0) return verdict::unsure;
        }
        return unsure ? verdict::unsure : verdict::no;
    }

    void proceed() {
        while (true) {
            auto now = run(answers, false);
            if (now.payload) {
                game_action action{decision.player, std::move(*now.payload)};
                if (is_legal_game_action(b, action)) { finished = std::move(action); return; }
                now.options.clear();
            }
            options.clear();
            places.clear();
            for (std::size_t i = 0; i < now.options.size(); ++i) {
                auto given = answers;
                given.push_back(i);
                int tries = 400;
                const auto found = now.verified && !stuck.count(given) ? verdict::yes : leads_somewhere(given, tries);
                if (found != verdict::yes && found != verdict::unsure) continue;
                options.push_back(now.options[i]);
                places.push_back(i);
            }
            if (options.size() > 1) return;
            if (options.size() == 1) { answers.push_back(places.front()); continue; }
            if (answers.empty()) throw std::logic_error("move_builder: no legal move");
            stuck.insert(answers);
            answers.pop_back();
            if (!selection_depths.empty() && selection_depths.back() == answers.size()) {
                selection_depths.pop_back();
                selected.pop_back();
            }
        }
    }
};

std::optional<std::vector<game_action>> engine_detail::every_built_move(const Battle& b, bool mana_while_paying, std::size_t limit) {
    const move_builder::state state(b, mana_while_paying, false);
    std::vector<game_action> result;
    std::size_t steps = 0;
    std::vector<std::vector<std::size_t>> open{{}};
    while (!open.empty()) {
        if (++steps > 20 * limit) return std::nullopt;
        const auto given = std::move(open.back());
        open.pop_back();
        auto now = state.run(given, false);
        if (now.payload) {
            game_action action{state.decision.player, std::move(*now.payload)};
            if (!is_legal_game_action(b, action)) continue;
            result.push_back(std::move(action));
            if (result.size() > limit) return std::nullopt;
        }
        for (std::size_t i = now.options.size(); i-- > 0;) {
            open.push_back(given);
            open.back().push_back(i);
        }
    }
    return result;
}

move_builder::move_builder(const Battle& b, bool mana_while_paying) : state_(std::make_unique<state>(b, mana_while_paying)) {}
move_builder::~move_builder() = default;
move_builder::move_builder(move_builder&&) noexcept = default;
move_builder& move_builder::operator=(move_builder&&) noexcept = default;
bool move_builder::finished() const { return state_->finished.has_value(); }
const game_action& move_builder::action() const { return state_->finished.value(); }
const std::vector<move_option>& move_builder::options() const { return state_->options; }
const std::vector<move_option>& move_builder::selected() const { return state_->selected; }
void move_builder::choose(std::size_t option) {
    if (finished()) throw std::logic_error("move_builder: the move is finished");
    state_->selected.push_back(state_->options.at(option));
    state_->selection_depths.push_back(state_->answers.size());
    state_->answers.push_back(state_->places.at(option));
    state_->proceed();
}

std::string move_option_text(const move_option& option, const std::function<std::string(int)>& name,
                             const std::function<std::string(const game_action&)>& whole) {
    const auto number = std::to_string(option.number);
    const auto it = [&] { return name(option.id); };
    const auto mana_of = [](const mana_pool& pool) {
        std::string text;
        const char* const symbols[] = {"{W}", "{U}", "{B}", "{R}", "{G}", "{C}"};
        const auto each = amounts(pool);
        for (std::size_t i = 0; i < 6; ++i) for (int n = 0; n < each[i]; ++n) text += symbols[i];
        return text;
    };
    const auto way = option.number > 0 ? " (way " + std::to_string(option.number + 1) + ")" : std::string();
    switch (option.part) {
        case move_part::whole: return whole(*option.whole);
        case move_part::cast: return "Cast " + (option.id > 0 ? it() : std::string("the prepared spell")) + way;
        case move_part::activate: return "Use an ability of " + it() + way;
        case move_part::form: return option.number == 1 ? "Cast it for its overload cost" : option.number == 2 ? "Cast it for its bestow cost" : "Cast it as printed";
        case move_part::splice: return "Splice " + it() + " onto it";
        case move_part::additional_cost: return "Additional cost: choice " + number;
        case move_part::alternative_cost: return option.number == 0 ? "Pay its usual cost" : "Pay its alternative cost " + number;
        case move_part::kicker: return option.number ? "Pay the kicker" : "Don't pay the kicker";
        case move_part::buyback: return option.number ? "Pay the buyback" : "Don't pay the buyback";
        case move_part::replicate: return "Pay the extra cost " + number + " times";
        case move_part::modes: {
            std::string text = "Mode";
            for (int mode : option.numbers) text += " " + std::to_string(mode);
            return option.numbers.empty() ? "No mode" : text;
        }
        case move_part::x: return "X = " + number;
        case move_part::counter_kind: return "Remove a counter of kind " + number + " from " + it();
        case move_part::life_for_mana: return option.number ? "Pay 2 life for a Phyrexian symbol" : "Pay mana for a Phyrexian symbol";
        case move_part::sacrifice: return "Sacrifice " + it();
        case move_part::exile_from_hand: return "Exile " + it() + " from your hand";
        case move_part::return_to_hand: return "Return " + it() + " to its owner's hand";
        case move_part::discard: return "Discard " + it();
        case move_part::exile_from_graveyard: return "Exile " + it() + " from your graveyard";
        case move_part::delve: return "Exile " + it() + " to pay {1} (delve)";
        case move_part::tap: return "Tap " + it() + " to help pay";
        case move_part::target_count: return option.number == 1 ? "One target" : number + " targets";
        case move_part::aim: {
            const auto& at = option.aimed;
            if (at.permanent_id) return "Target " + name(at.permanent_id);
            if (at.stack_id) return "Target " + name(at.stack_id);
            if (at.graveyard_id) return "Target " + name(at.graveyard_id);
            if (at.exile_id) return "Target " + name(at.exile_id);
            if (at.player_index >= 0) return "Target player " + std::to_string(at.player_index);
            return "No target (a copy keeps the one it has)";
        }
        case move_part::share: return "The next target gets " + number;
        case move_part::pay_automatically: return "Make the missing mana automatically";
        case move_part::make_mana: {
            std::string text = "Use " + it() + " for mana (ability " + std::to_string(option.mana.ability_index) + ", output " + std::to_string(option.mana.option + 1) + ")";
            for (int id : option.mana.choice.sacrifice_ids) text += ", sacrificing " + name(id);
            for (int id : option.mana.choice.tap_ids) text += ", tapping " + name(id);
            for (int answer : option.mana.answers) text += ", choice " + std::to_string(answer + 1);
            return text;
        }
        case move_part::pay: return "Pay with the mana you have";
        case move_part::spend: {
            if (option.numbers.size() == 3) {
                const char* const colors[] = {"white", "blue", "black", "red", "green", "colorless"};
                const auto& range = option.numbers;
                const auto end = range[1] == range[2] ? std::string() : " to " + std::to_string(range[2]);
                return "Spend " + std::to_string(range[1]) + end + " " + colors[range[0]] + " mana";
            }
            return option.pool.total() == 0 ? "Spend mana in the usual way" : "Spend " + mana_of(option.pool);
        }
        case move_part::trigger: return "Put a triggered ability of " + it() + " on the stack next (waiting ability " + std::to_string(option.number + 1) + ")";
        case move_part::leave_unrevealed: return "Don't reveal the miracle card";
        case move_part::attack: return it() + (option.number < 0 ? " doesn't attack" : option.number == 0 ? " attacks the player" : " attacks " + name(option.number));
        case move_part::block: return it() + (option.number == 0 ? " doesn't block" : " blocks " + name(option.number));
        case move_part::damage: return number + " damage to " + (option.id ? it() : std::string("the defender"));
        case move_part::prevent: return "Prevent " + number + " of the damage from source " + std::to_string(option.id);
        case move_part::pick: return "Choose " + it();
        case move_part::on_top: return "Keep " + it() + " on top";
        case move_part::away: return "Put " + it() + " away";
        case move_part::next: return "Next, from the top down: " + it();
        case move_part::shuffle: return option.number ? "Then shuffle" : "Don't shuffle";
        case move_part::done: return "No more";
    }
    return {};
}

std::string move_option_text(const Battle& b, const move_option& option) {
    return move_option_text(option, [&](int id) {
        const auto at = engine_detail::locate_card(b, id);
        return (at ? engine_detail::definition_at(b, *at).card_name : std::string("object")) + " #" + std::to_string(id);
    }, format_game_action);
}
