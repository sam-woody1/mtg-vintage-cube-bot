#pragma once
#include "recorder.h"

#include <iosfwd>

namespace draft {
struct card_pool {
    std::vector<card_ref> cube;
    std::vector<card_ref> others{};
    std::array<card_ref, 5> basics;
};
card_pool load_card_pool(const std::string& cards_db, const std::string& implemented_list);

struct run_options {
    draft_rules rules{};
    unsigned seed = 1;
    std::vector<seat_setup> seats{};
    int jobs = 0;
    long max_moves = 20000;
    bool draw_at_limit = false;
    bool draft_only = false;
    std::vector<std::string> cards{};
    bool full_record = true;
    std::ostream* log = nullptr;
};
struct seat_result {
    std::vector<std::string> picks, deck;
    int match_wins = 0, match_losses = 0, match_ties = 0, game_wins = 0, game_losses = 0;
};
std::vector<std::string> deal(const card_pool& pool, unsigned seed, const draft_rules& rules);
int first_flip(unsigned seed, int match);
std::vector<seat_result> run_draft(const card_pool& pool, const run_options& options, recorder* record);

struct game_setup_for_agents {
    std::array<agent*, 2> agents{};
    std::array<std::vector<card_ref>, 2> decks{};
    unsigned seed = 1;
    int first = 0;
    long max_moves = 20000;
    companion_choices companions{};
};
struct played_game { int winner = -1; int turns = 0; long moves = 0; long decisions = 0; };
played_game play_one_game(const game_setup_for_agents& setup);
}
