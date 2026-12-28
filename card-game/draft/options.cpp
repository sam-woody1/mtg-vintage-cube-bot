#include "options.h"

#include <algorithm>
#include <functional>
#include <set>

namespace draft {
namespace {
using amounts = std::array<int, 6>;   // WUBRG and colorless
amounts read(const mana_pool& m) { return {m.white, m.blue, m.black, m.red, m.green, m.colorless}; }
mana_pool pool(const amounts& a) {
    mana_pool m;
    m.white = a[0]; m.blue = a[1]; m.black = a[2]; m.red = a[3]; m.green = a[4]; m.colorless = a[5];
    return m;
}
int total(const amounts& a) { int sum = 0; for (int each : a) sum += each; return sum; }

struct way { game_action action; amounts gain{}; int life = 0; };
struct source { int id = 0; std::vector<way> ways; };

// What a mana ability gives, if tapping (and perhaps life) is all it costs.
std::optional<way> plain_way(const Battle& b, int player, const game_action& action) {
    const auto& a = std::get<mana_action>(action.payload);
    if (!a.choice.sacrifice_ids.empty() || !a.choice.tap_ids.empty()) return std::nullopt;
    const permanent* before = find_permanent(b, a.object_id);
    if (!before) return std::nullopt;
    Battle after = b;
    if (!apply_game_action(after, action)) return std::nullopt;
    const permanent* now = find_permanent(after, a.object_id);
    const auto& old = b.players[player];
    const auto& p = after.players[player];
    if (!now || now->counters != before->counters || now->exerted_by != before->exerted_by || p.hand.size() != old.hand.size() ||
        p.battlefield.size() != old.battlefield.size() || after.priority.stack.size() != b.priority.stack.size() ||
        after.priority.pending.size() != b.priority.pending.size() || now->exhausted_mana_abilities != before->exhausted_mana_abilities ||
        current_decision(after).player != player || current_decision(after).kind != current_decision(b).kind)
        return std::nullopt;
    way result{action, {}, old.life - p.life};
    const auto from = read(old.mana), to = read(p.mana);
    for (std::size_t c = 0; c < 6; ++c) {
        result.gain[c] = to[c] - from[c];
        if (result.gain[c] < 0) return std::nullopt;
    }
    if (total(result.gain) == 0 || result.life < 0) return std::nullopt;
    return result;
}

bool worth_paying_for(const game_action& action) {
    return std::visit([](const auto& a) {
        using T = std::decay_t<decltype(a)>;
        return std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> || std::is_same_v<T, permitted_cast_action> ||
               std::is_same_v<T, prepared_cast_action> || std::is_same_v<T, activate_action> || std::is_same_v<T, plot_action> || std::is_same_v<T, turn_up_action> || std::is_same_v<T, companion_action>;
    }, action.payload);
}

// The action without its targets: what it costs is worked out once for all of them.
game_action untargeted(game_action action) {
    std::visit([](auto& a) {
        using T = std::decay_t<decltype(a)>;
        if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, graveyard_cast_action> || std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, prepared_cast_action>) {
            a.targets.clear();
            a.choice.division.clear();
        } else if constexpr (std::is_same_v<T, activate_action>) {
            a.targets.clear();
            a.payment.choice.division.clear();
        }
    }, action.payload);
    return action;
}

class payer {
public:
    payer(const Battle& b, int player, std::vector<source> sources) : rich_(b), player_(player), have_(read(b.players[player].mana)), sources_(std::move(sources)) {
        most_ = have_;
        for (const auto& each : sources_) {
            amounts best{};
            for (const auto& w : each.ways) for (std::size_t c = 0; c < 6; ++c) best[c] = std::max(best[c], w.gain[c]);
            for (std::size_t c = 0; c < 6; ++c) most_[c] += best[c];
        }
        rich_.players[player].mana = pool(most_);
    }
    // The game as if every permanent had been tapped for every kind of mana it makes: anything affordable is legal in it.
    const Battle& rich() const { return rich_; }

    bool legal_with(const amounts& mana, const game_action& action) {
        rich_.players[player_].mana = pool(mana);
        const bool legal = is_legal_game_action(rich_, action);
        rich_.players[player_].mana = pool(most_);
        return legal;
    }

    // Which permanents to tap for it, or nothing. Few colors are tapped before many, so what is left can pay for more.
    std::optional<std::vector<const way*>> plan(const game_action& action) {
        if (!legal_with(most_, action)) return std::nullopt;
        amounts need{};
        for (std::size_t c = 0; c < 6; ++c)
            for (auto some = most_; need[c] < most_[c]; ++need[c]) {
                some[c] = need[c];
                if (legal_with(some, action)) break;
            }
        Battle paid = rich_;
        if (!apply_game_action(paid, action)) return std::nullopt;
        const int cost = std::max(0, total(most_) - total(read(paid.players[player_].mana)));

        std::vector<const source*> order;
        for (const auto& each : sources_) order.push_back(&each);
        const auto rank = [](const source& s) { return std::make_tuple(s.ways.front().life, static_cast<int>(s.ways.size()), total(s.ways.front().gain)); };
        std::stable_sort(order.begin(), order.end(), [&](const source* x, const source* y) { return rank(*x) < rank(*y); });
        for (const bool big_first : {false, true}) {
            if (big_first) std::stable_sort(order.begin(), order.end(), [](const source* x, const source* y) { return total(x->ways.front().gain) > total(y->ways.front().gain); });
            std::vector<const way*> chosen;
            int tries = 0;
            dead_.clear();
            if (search(action, order, 0, have_, need, cost, chosen, tries)) return pruned(action, chosen);
        }
        // Costs with a choice of colors: everything tapped, then only what is needed.
        std::vector<const way*> chosen;
        int tries = 0;
        if (every(action, order, 0, have_, chosen, tries)) return pruned(action, chosen);
        return std::nullopt;
    }

private:
    Battle rich_;
    int player_;
    amounts have_, most_{};
    std::vector<source> sources_;
    std::set<std::pair<unsigned long long, amounts>> dead_;   // what is tapped and the mana made, where no more tapping helps

    static amounts plus(amounts a, const amounts& b) { for (std::size_t c = 0; c < 6; ++c) a[c] += b[c]; return a; }

    // First the colors the cost names, then anything until there is enough.
    bool search(const game_action& action, const std::vector<const source*>& order, unsigned long long used, const amounts& mana, const amounts& need, int cost,
                std::vector<const way*>& chosen, int& tries) {
        std::size_t missing = 6;
        for (std::size_t c = 0; c < 6 && missing == 6; ++c) if (mana[c] < need[c]) missing = c;
        if (missing == 6 && total(mana) >= cost) return ++tries <= 24 && legal_with(mana, action);
        // Not if all the rest can't make up what is missing (a dual land is one mana, not two), nor what was tried in another order.
        amounts left{};
        int most = total(mana);
        for (std::size_t i = 0; i < order.size() && i < 64; ++i) {
            if ((used >> i) & 1ull) continue;
            int best = 0;
            for (const auto& w : order[i]->ways) best = std::max(best, total(w.gain));
            most += best;
            for (std::size_t c = 0; c < 6; ++c) {
                int one = 0;
                for (const auto& w : order[i]->ways) one = std::max(one, w.gain[c]);
                left[c] += one;
            }
        }
        if (most < cost || dead_.size() > 5000) return false;
        for (std::size_t c = 0; c < 6; ++c) if (mana[c] + left[c] < need[c]) return false;
        if (dead_.count({used, mana})) return false;
        for (std::size_t i = 0; i < order.size() && i < 64; ++i) {
            if ((used >> i) & 1ull) continue;
            for (const auto& w : order[i]->ways) {
                if (missing < 6 && w.gain[missing] == 0) continue;
                chosen.push_back(&w);
                if (search(action, order, used | (1ull << i), plus(mana, w.gain), need, cost, chosen, tries)) return true;
                chosen.pop_back();
                if (tries > 24) return false;
                if (missing == 6) break;   // any mana will do: one way is as good as another
            }
        }
        dead_.insert({used, mana});
        return false;
    }
    bool every(const game_action& action, const std::vector<const source*>& order, std::size_t at, const amounts& mana, std::vector<const way*>& chosen, int& tries) {
        if (at == order.size()) return ++tries <= 64 && legal_with(mana, action);
        for (const auto& w : order[at]->ways) {
            chosen.push_back(&w);
            if (every(action, order, at + 1, plus(mana, w.gain), chosen, tries)) return true;
            chosen.pop_back();
            if (tries > 64) return false;
        }
        return false;
    }
    std::vector<const way*> pruned(const game_action& action, std::vector<const way*> chosen) {
        for (std::size_t i = chosen.size(); i-- > 0;) {
            auto mana = have_;
            for (std::size_t j = 0; j < chosen.size(); ++j) if (j != i) mana = plus(mana, chosen[j]->gain);
            if (legal_with(mana, action)) chosen.erase(chosen.begin() + static_cast<std::ptrdiff_t>(i));
        }
        return chosen;
    }
};

bool works(Battle b, const std::vector<game_action>& steps) {
    for (const auto& each : steps) if (!apply_game_action(b, each)) return false;
    return true;
}
}

std::vector<option> options_for(const Battle& b, int player, const player_view& view) {
    std::vector<option> result;
    const auto kind = current_decision(b).kind;
    const auto listed = legal_game_actions(b, player);
    const object_index objects(view);
    std::vector<source> sources;
    std::set<std::string> known;
    std::vector<option> mana_only;
    for (const auto& action : listed) {
        if (!std::holds_alternative<mana_action>(action.payload)) {
            known.insert(format_game_action(action));
            result.push_back({{action}, action_text(view, objects, action)});
            continue;
        }
        const auto& a = std::get<mana_action>(action.payload);
        auto text = action_text(view, objects, action);
        const auto found = plain_way(b, player, action);
        if (found) {
            text = "Tap " + objects.name(a.object_id) + " for " + mana_text(pool(found->gain)) + (found->life > 0 ? " (costs " + std::to_string(found->life) + " life)" : "");
            if (sources.empty() || sources.back().id != a.object_id) sources.push_back({a.object_id, {}});
            sources.back().ways.push_back(*found);
        } else {
            Battle after = b;
            if (apply_game_action(after, action)) {
                amounts gain = read(after.players[player].mana);
                const auto from = read(b.players[player].mana);
                for (std::size_t c = 0; c < 6; ++c) gain[c] = std::max(0, gain[c] - from[c]);
                if (total(gain) > 0) text = "Use " + objects.name(a.object_id) + " for " + mana_text(pool(gain)) + (find_permanent(after, a.object_id) ? "" : " (it is used up)") + cost_choice_text(objects, a.choice);
            }
        }
        mana_only.push_back({{action}, text});
    }
    for (auto& each : sources)
        std::stable_sort(each.ways.begin(), each.ways.end(), [](const way& x, const way& y) { return std::make_pair(x.life, -total(x.gain)) < std::make_pair(y.life, -total(y.gain)); });

    if (!sources.empty() && (kind == decision_kind::priority || kind == decision_kind::mana_payment)) {
        payer pay(b, player, sources);
        std::map<std::string, std::optional<std::vector<const way*>>> plans;
        auto candidates = legal_game_actions(pay.rich(), player);
        for (const auto& action : candidates) {
            const auto* payment = std::get_if<payment_action>(&action.payload);
            if ((!worth_paying_for(action) && !(payment && payment->pay)) || known.count(format_game_action(action))) continue;
            const auto key = format_game_action(untargeted(action));
            auto found = plans.find(key);
            if (found == plans.end()) found = plans.emplace(key, pay.plan(action)).first;
            if (!found->second) continue;
            option each;
            std::vector<std::string> tapped;
            int life = 0;
            for (const auto* w : *found->second) {
                each.steps.push_back(w->action);
                tapped.push_back(objects.name(std::get<mana_action>(w->action.payload).object_id));
                life += w->life;
            }
            each.steps.push_back(action);
            if (!works(b, each.steps)) continue;
            each.text = action_text(view, objects, action) + " (tapping ";
            for (std::size_t i = 0; i < tapped.size(); ++i) each.text += (i ? ", " : "") + tapped[i];
            each.text += life > 0 ? "; costs " + std::to_string(life) + " life)" : ")";
            result.push_back(std::move(each));
        }
    }
    result.insert(result.end(), std::make_move_iterator(mana_only.begin()), std::make_move_iterator(mana_only.end()));
    return result;
}

namespace {
std::string part_text(const Battle& b, const player_view& view, const object_index& objects, const move_option& part) {
    const auto name = [&](int id) { return objects.name(id); };
    const auto whole = [&](const game_action& action) { return action_text(view, objects, action); };
    const card* about = part.card ? &part.card->get() : nullptr;
    const auto way = part.number > 0 ? " (way " + std::to_string(part.number + 1) + " of doing so)" : std::string();
    switch (part.part) {
        case move_part::cast: {
            const auto location = engine_detail::locate_card(b, part.id);
            const bool as_other = location && about && engine_detail::definition_at(b, *location).card_name != about->card_name;
            const auto cost = about ? mana_text(about->cost) : std::string();
            return "Cast " + name(part.id) + (as_other ? " as " + about->card_name : "") + (cost.empty() ? "" : " " + cost) + way;
        }
        case move_part::activate:
            for (const auto& each : about->activated_abilities)
                if (each.index == part.ability) return "Activate ability " + std::to_string(each.index) + " of " + name(part.id) + " [cost: " + ability_cost_text(each) + "]" + way;
            break;
        case move_part::alternative_cost:
            if (const auto* cost = about && part.number > 0 ? about->cost_option_at(part.number) : nullptr; cost && !mana_text(cost->mana).empty())
                return "Pay alternative cost " + std::to_string(part.number) + " (" + mana_text(cost->mana) + ")";
            break;
        case move_part::additional_cost:
            for (const auto& each : about->additional_choices)
                if (each.position == part.number) {
                    const auto n = std::to_string(each.amount);
                    switch (each.kind) {
                        case additional_cost_kind::sacrifice: return "Additional cost: sacrifice a permanent";
                        case additional_cost_kind::discard: return "Additional cost: discard " + n;
                        case additional_cost_kind::exile_graveyard: return "Additional cost: exile " + n + " from your graveyard";
                        case additional_cost_kind::life: return "Additional cost: pay " + n + " life";
                    }
                }
            break;
        case move_part::make_mana:
            return "Use " + name(part.id) + " for " + mana_text(part.pool) + cost_choice_text(objects, part.mana.choice);
        case move_part::aim:
            if (part.aimed.player_index >= 0 && part.aimed.permanent_id == 0) return part.aimed.player_index == view.viewer ? "Target yourself" : "Target the opponent";
            if (part.aimed.player_index < 0 && !part.aimed.permanent_id && !part.aimed.stack_id && !part.aimed.graveyard_id && !part.aimed.exile_id)
                return view.copy ? "Keep the target it has" : "No target";
            break;
        default: break;
    }
    return move_option_text(part, name, whole);
}
}

std::vector<option> options_for(const Battle& b, const move_builder& building, const player_view& view) {
    const object_index objects(view);
    std::vector<option> result;
    for (const auto& each : building.options()) result.push_back({{}, part_text(b, view, objects, each), false, each});
    result.push_back({{}, "Start over: back to the first choices", true, std::nullopt});
    return result;
}

bool nothing_to_decide(const std::vector<option>& options) {
    if (options.size() <= 1) return true;
    return pass_index(options) >= 0 && std::all_of(options.begin(), options.end(), [](const option& each) {
        return std::holds_alternative<pass_action>(each.main().payload) || std::holds_alternative<mana_action>(each.main().payload) || std::holds_alternative<tap_action>(each.main().payload);
    });
}

int pass_index(const std::vector<option>& options) {
    for (std::size_t i = 0; i < options.size(); ++i) if (std::holds_alternative<pass_action>(options[i].main().payload)) return static_cast<int>(i);
    return -1;
}
}
