// Rules audit group recorded: seeded random games that must stay exactly the same (see README.md here).
//
// Both players hold random cube cards and get mana of every color, so nearly every card is used. Before each
// action three listed actions are changed a little (another ID, amount or player) and offered to the engine:
// what it refuses is part of the record, and sometimes one that it accepts is played. A game's record is a
// hash of the listed actions, those answers and the whole visible state after every action.
//
// A difference isn't always a bug. If a change to the engine is meant to change these games, check one of them,
// then record them again: set AUDIT_RECORD=1 and put what this group prints in recorded_games.inc. To see where
// a game first differs, set AUDIT_TRACE to a folder, run both versions and compare the files.
#include "audit.h"
#include "rng.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace {
struct recorded_game { unsigned seed; std::uint64_t hash; };
const recorded_game recorded[] = {
#include "recorded_games.inc"
};
constexpr int turn_cap = 9;
constexpr int action_cap = 700;

class recorder {
public:
    explicit recorder(unsigned seed) {
        if (const char* folder = std::getenv("AUDIT_TRACE"))
            trace_.open(std::string(folder) + "/game-" + std::to_string(seed) + ".txt");
    }
    void add(const std::string& text) {
        for (const char c : text) hash_ = (hash_ ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
        hash_ = (hash_ ^ 10u) * 1099511628211ULL;
        if (trace_.is_open()) trace_ << text << "\n";
    }
    std::uint64_t hash() const { return hash_; }

private:
    std::uint64_t hash_ = 14695981039346656037ULL;
    std::ofstream trace_;
};

std::string state_text(const Battle& b) {
    std::ostringstream out;
    out << "turn " << b.turn_number << ' ' << b.active_player << ' ' << b.winner << ' ' << static_cast<int>(b.step) << ' '
        << b.next_object_id << ' ' << b.priority.holder << ' ' << b.priority.pending.size() << ' ' << b.monarch;
    const auto cards = [&](const char* name, const std::vector<card_instance>& zone) {
        out << ' ' << name;
        for (const auto& each : zone) out << ' ' << each.id << ':' << each.identity.id << (each.face_down ? "d" : "");
    };
    for (int player = 0; player < 2; ++player) {
        const auto& p = b.players[player];
        out << "\n player " << player << " life " << p.life << " lands " << p.lands_played_this_turn << " mana " << p.mana.white
            << ',' << p.mana.blue << ',' << p.mana.black << ',' << p.mana.red << ',' << p.mana.green << ',' << p.mana.colorless
            << ',' << p.restricted_mana.size();
        cards("library", p.library);
        cards("hand", p.hand);
        cards("graveyard", p.graveyard);
        out << " known";
        for (int id : known_hand_cards(b, player)) out << ' ' << id;
        for (const auto& seen : p.library_seen_by) {
            out << " seen";
            for (int id : seen) out << ' ' << id;
        }
        for (const auto& each : p.battlefield) {
            const auto now = current_characteristics(b, each);
            out << "\n  " << each.id << ' ' << each.source->card_name << ' ' << current_power(b, each) << '/'
                << current_toughness(b, each) << " colors " << static_cast<int>(now.colors) << " types";
            for (const auto type : now.types) out << ' ' << static_cast<int>(type);
            for (const auto& subtype : now.subtypes) out << ' ' << subtype;
            out << " keywords";
            for (const auto ability : now.keywords) out << ' ' << static_cast<int>(ability);
            out << ' ' << now.protections.size() << now.printed_abilities << ' '
                << (each.tapped ? "tapped " : "") << (each.attacking ? "attacking " : "") << (each.summoning_sick ? "sick " : "")
                << each.blocking_id << ' ' << each.damage_marked << ' ' << each.attached_to << ' ' << each.transformed;
            for (const auto& [kind, count] : each.counters) out << ' ' << kind << '=' << count;
        }
    }
    cards("\n exile", b.exile);
    for (const auto& entry : b.priority.stack)
        out << "\n stack " << entry.id << ' ' << entry.controller << ' ' << entry.source->card_name << ' ' << entry.targets.size();
    auto rng = b.rng;
    out << "\n random " << rng();
    return out.str();
}

// The action with one of its numbers changed, or nothing if that isn't an action at all.
std::optional<game_action> changed(const Battle& b, const game_action& action, std::mt19937& rng) {
    const auto line = format_game_action(action);
    std::vector<std::pair<std::size_t, std::size_t>> numbers;
    for (std::size_t i = 0; i < line.size();) {
        if (!std::isdigit(static_cast<unsigned char>(line[i]))) { ++i; continue; }
        std::size_t end = i;
        while (end < line.size() && std::isdigit(static_cast<unsigned char>(line[end]))) ++end;
        numbers.push_back({i, end - i});
        i = end;
    }
    if (numbers.empty()) return std::nullopt;
    const auto [at, length] = numbers[engine_rng::below(rng, static_cast<std::uint32_t>(numbers.size()))];
    if (length > 8) return std::nullopt;
    const int old = std::stoi(line.substr(at, length));
    int next = 0;
    switch (engine_rng::below(rng, 6)) {
        case 0: next = old + 1; break;
        case 1: next = old - 1; break;
        case 2: next = 0; break;
        case 3: next = 99; break;
        default: {   // an object that is really there
            std::vector<int> ids;
            for (const auto& p : b.players) {
                for (const auto& each : p.battlefield) ids.push_back(each.id);
                for (const auto& each : p.hand) ids.push_back(each.id);
                for (const auto& each : p.graveyard) ids.push_back(each.id);
            }
            for (const auto& entry : b.priority.stack) ids.push_back(entry.id);
            if (!ids.empty()) next = ids[engine_rng::below(rng, static_cast<std::uint32_t>(ids.size()))];
        }
    }
    try {
        return parse_game_action(line.substr(0, at) + std::to_string(next) + line.substr(at + length));
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::uint64_t play(unsigned seed, const std::vector<card>& cube) {
    std::mt19937 rng(seed * 2654435761u + 91u);
    std::vector<card> decks[2];
    std::vector<int> order;
    // Neighbouring seeds share one shuffle of the cube and take its next 40 cards: 14 games use every card.
    std::mt19937 shared(seed / 14 + 1);
    for (int i = 0; i < static_cast<int>(cube.size()); ++i) order.push_back(i);
    engine_rng::shuffle(order, shared);
    for (int i = 0; i < 40; ++i)
        decks[i % 2].push_back(cube[static_cast<std::size_t>(order[(seed % 14 * 40 + static_cast<unsigned>(i)) % order.size()])]);
    Battle b;
    start_battle(b, decks[0], decks[1], seed, static_cast<int>(seed % 2));
    recorder record(seed);
    int supplied_turn = 0, supplied_step = -1;
    for (int actions = 0; actions < action_cap && b.step != turn_step::game_over && b.turn_number <= turn_cap; ++actions) {
        // Mana for everyone at the start of each main phase and combat.
        if (b.step >= turn_step::upkeep && (supplied_turn != b.turn_number || supplied_step != static_cast<int>(b.step))) {
            supplied_turn = b.turn_number;
            supplied_step = static_cast<int>(b.step);
            for (auto& p : b.players) p.mana = pool_of(2, 2, 2, 2, 2, 2);
        }
        const auto choices = legal_game_actions(b);
        for (const auto& each : choices) record.add(format_game_action(each));
        if (choices.empty()) { record.add("no action"); break; }
        // A kind of action first, then one of that kind; passing only one time in four, so games are busy.
        std::vector<std::size_t> kinds;
        for (const auto& each : choices)
            if (std::find(kinds.begin(), kinds.end(), each.payload.index()) == kinds.end()) kinds.push_back(each.payload.index());
        const std::size_t pass = action_payload{pass_action{}}.index();
        if (kinds.size() > 1 && engine_rng::below(rng, 4) != 0) kinds.erase(std::remove(kinds.begin(), kinds.end(), pass), kinds.end());
        const auto kind = kinds[engine_rng::below(rng, static_cast<std::uint32_t>(kinds.size()))];
        std::vector<const game_action*> of_kind;
        for (const auto& each : choices)
            if (each.payload.index() == kind) of_kind.push_back(&each);
        const auto pick = [&]() -> const game_action& {
            return *of_kind[engine_rng::below(rng, static_cast<std::uint32_t>(of_kind.size()))];
        };
        game_action chosen = pick();
        for (int i = 0; i < 3; ++i) {
            const auto other = changed(b, pick(), rng);
            if (!other) continue;
            const bool legal = is_legal_game_action(b, *other);
            record.add((legal ? "accepted " : "refused ") + format_game_action(*other));
            if (legal && engine_rng::below(rng, 2) == 0) chosen = *other;
        }
        record.add("> " + format_game_action(chosen));
        if (!apply_game_action(b, chosen)) record.add("refused");
        record.add(state_text(b));
    }
    return record.hash();
}

template <int Part, int Parts>
void run_part() {
    static const auto cube = [] {
        std::vector<card> cards;
        for (const auto& each : audit_cards())
            if (each.id > 1000 && each.id < 1600 && !each.is_face && !each.token) cards.push_back(each);
        std::sort(cards.begin(), cards.end(), [](const card& a, const card& c) { return a.id < c.id; });
        return cards;
    }();
    const bool print = std::getenv("AUDIT_RECORD") != nullptr;
    const int count = print ? 56 : static_cast<int>(sizeof recorded / sizeof *recorded);
    for (int i = Part; i < count; i += Parts) {
        const unsigned seed = print ? static_cast<unsigned>(i) : recorded[i].seed;
        const auto hash = play(seed, cube);
        if (print) {
            std::cerr << "    {" << seed << ", " << hash << "ULL},\n";
            continue;
        }
        std::cout << (hash == recorded[i].hash ? "ok   " : "DIFF ") << "recorded game " << seed << "\n";
        if (hash != recorded[i].hash && std::getenv("CARD_TESTS_FAIL_FAST")) return;
    }
}
}

std::vector<audit_probe> audit_probes_recorded() {
    return {
        {"recorded_1", run_part<0, 4>}, {"recorded_2", run_part<1, 4>},
        {"recorded_3", run_part<2, 4>}, {"recorded_4", run_part<3, 4>},
    };
}
