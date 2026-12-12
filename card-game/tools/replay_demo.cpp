#include "replay_policy.h"

#include <algorithm>
#include <charconv>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {
template<class Zone>
void append_objects(std::ostream& out, const Zone& zone) {
    out << '|' << zone.size();
    for (const auto& object : zone)
        out << ' ' << object.id << ' ' << object.identity.id << ' ' << object.identity.owner
            << ' ' << object.source->id;
}

std::string final_state(const Battle& b) {
    std::ostringstream out;
    out << b.turn_number << ' ' << b.active_player << ' ' << b.winner << ' '
        << static_cast<int>(b.step) << ' ' << b.next_object_id << ' ' << b.next_zone_choice_id;
    for (const auto& player : b.players) {
        out << '|' << player.life << ' ' << player.drew_from_empty;
        append_objects(out, player.hand);
        append_objects(out, player.library);
        append_objects(out, player.graveyard);
        append_objects(out, player.battlefield);
        for (const auto& object : player.battlefield)
            out << ' ' << object.tapped << ' ' << object.attacking << ' ' << object.damage_marked;
    }
    append_objects(out, b.exile);
    for (const auto& entry : b.priority.stack)
        out << '|' << entry.id << ' ' << entry.source->id << ' ' << entry.controller;
    out << '|' << b.rng;
    return out.str();
}
}

int main(int argc, char* argv[]) {
    unsigned seed = 83;
    if (argc > 2) return 2;
    if (argc == 2) {
        const std::string_view input = argv[1];
        const auto parsed = std::from_chars(input.data(), input.data() + input.size(), seed);
        if (parsed.ec != std::errc{} || parsed.ptr != input.data() + input.size()) {
            std::cerr << "Expected an unsigned seed.\n";
            return 2;
        }
    }
    try {
        const game_setup setup{{load_deck("cards.db", "Replay Green"), load_deck("cards.db", "Replay Red")}, seed};
        Battle played;
        start_battle(played, setup.decks[0], setup.decks[1], setup.seed, setup.starting_player);
        std::vector<game_action> transcript;
        constexpr std::size_t max_demo_actions = 10000;
        while (played.step != turn_step::game_over && transcript.size() < max_demo_actions) {
            auto step = play_demo_action(played);
            if (!step) {
                std::cerr << "No demo action for decision " << static_cast<int>(current_decision(played).kind)
                          << " on turn " << played.turn_number << ".\n";
                return 1;
            }
            transcript.push_back(std::move(*step));
        }
        Battle replayed;
        const auto rejected = replay_game(replayed, setup, transcript);
        if (played.step != turn_step::game_over || rejected || final_state(played) != final_state(replayed)) {
            std::cerr << "Demo did not reach the same complete game on replay.\n";
            return 1;
        }
        const auto replacements = std::count_if(transcript.begin(), transcript.end(), [](const auto& act) {
            return std::holds_alternative<replacement_action>(act.payload) ||
                   std::holds_alternative<game_event_action>(act.payload);
        });
        std::cout << "Seed " << seed << " replay matched after " << transcript.size() << " actions, "
                  << played.turn_number << " turns and " << replacements << " replacement choices. ";
        if (played.winner == draw_result) std::cout << "Draw.\n";
        else std::cout << "Player " << played.winner << " won.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
