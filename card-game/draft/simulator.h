#pragma once
#include "recorder.h"

#include <iosfwd>

namespace draft {
struct card_pool {
    std::vector<card_ref> cube;
    std::vector<card_ref> others{};   // the other cards the engine can play: a draft of an earlier list can go on
    std::array<card_ref, 5> basics;   // Plains, Island, Swamp, Mountain, Forest
};
card_pool load_card_pool(const std::string& cards_db, const std::string& implemented_list);

struct run_options {
    draft_rules rules{};
    unsigned seed = 1;
    std::vector<seat_setup> seats{};
    int jobs = 0;          // matches played at once (0: as many as there are)
    // There is no turn limit, but an endless loop is legal when players keep choosing it. A game with this many moves
    // pauses the draft, or with draw_at_limit is a draw (0: no limit). An ordinary game has about a thousand.
    long max_moves = 20000;
    bool draw_at_limit = false;
    bool draft_only = false;   // stop when the decks are built; running it again without this plays the games
    std::vector<std::string> cards{};   // the order the cube is dealt in, from deal() (empty: worked out from the seed)
    bool full_record = true;   // states and options too, not just what was chosen
    std::ostream* log = nullptr;
};
struct seat_result {
    std::vector<std::string> picks, deck;
    int match_wins = 0, match_losses = 0, match_ties = 0, game_wins = 0, game_losses = 0;
};
// The cards of this draft in the order they are dealt. Kept with a run, so later changes to the cube can't change its packs.
std::vector<std::string> deal(const card_pool& pool, unsigned seed, const draft_rules& rules);
int first_flip(unsigned seed, int match);   // the coin flip before a match: which of its two players (0 or 1) wins it
// Drafts, builds decks and plays Swiss rounds. `record` may be null. Answers it already holds for this run are used
// again instead of asking, so running a paused draft once more goes on where it stopped.
// Throws agent_unavailable when an agent can't answer.
std::vector<seat_result> run_draft(const card_pool& pool, const run_options& options, recorder* record);

struct game_setup_for_agents {   // one game between two agents, for tests and training
    std::array<agent*, 2> agents{};
    std::array<std::vector<card_ref>, 2> decks{};
    unsigned seed = 1;
    int first = 0;
    long max_moves = 20000;   // then it is a draw (0: no limit)
    companion_choices companions{};
};
struct played_game { int winner = -1; int turns = 0; long moves = 0; long decisions = 0; };   // winner: 0, 1, or -1 for a draw
played_game play_one_game(const game_setup_for_agents& setup);
}
