#pragma once
// Whoever drafts, builds a deck and plays. An agent is given only what its seat may know: its pack, its cards and a
// player_view. It never sees the Battle, another seat, or the database.
#include "options.h"

#include <functional>
#include <memory>

namespace draft {
struct draft_rules {
    int seats = 8, packs = 3, pack_size = 15, deck_size = 40, rounds = 3, wins_needed = 2;
};

struct model_call {   // one request to a model, as sent and answered
    std::string model, prompt, reply, reasoning, error;
    int input_tokens = 0, output_tokens = 0;
    double cost = 0, seconds = 0;
};

struct memory_entry { std::string when, choice, thoughts; };

// What every question comes with.
struct question {
    int seat = 0;
    draft_rules rules{};
    std::string key;                       // names the question within the run: "pick:1:3", "deck", "game:4:1:57"
    std::uint32_t seed = 0;                // for agents that roll dice: the same question always has the same seed
    std::string log;                       // its notebook's draft log, kept by the simulator: seat, model, and every pack it saw, card it took and why
    std::string notes;                     // the notebook's other half: what the agent itself wrote
    std::vector<memory_entry> recent{};    // its latest decisions
    std::string problem;                   // why its last answer to this question was refused; empty the first time
};
struct pick_question : question {
    int pack = 1, pick = 1;                // from 1
    std::vector<card_ref> cards{}, pool{};
};
struct deck_question : question {
    std::vector<card_ref> pool{};
};
// Between two games of a match: the deck may be changed for the next one. The answer is a whole deck, as for deck_question.
struct sideboard_question : question {
    int match = 0, game = 2, wins = 0, losses = 0;   // game: the one to come
    int last = 0;                          // the game before it: 1 won, -1 lost, 0 a draw
    std::string opponent;
    std::vector<card_ref> pool{};
    std::vector<int> main{};               // the deck as it was, as in answer
    std::array<int, 5> basics{};
    int companion = -1;
    std::vector<std::string> events{};     // how the last game ended, since its last decision
};
// Before a game: who chooses whether to play first? The winner of a coin flip, then whoever lost the last game.
struct first_question : question {
    int match = 0, game = 1, wins = 0, losses = 0;
    std::string opponent;
    std::string why;                       // "you won the coin flip", "you lost the last game", ...
    std::vector<card_ref> deck{};
};
struct game_question : question {
    int match = 0, game = 1, wins = 0, losses = 0;
    std::string opponent;                  // "seat 3", never which agent it is
    std::vector<card_ref> deck{};
    const player_view* view = nullptr;
    const std::vector<option>* options = nullptr;
    std::vector<std::string> events{};     // since its last decision
    bool building = false;                 // the options are parts of one move
    std::vector<std::string> built{};      // ... and these were chosen before
};

struct answer {
    int choice = -1;                       // an index into the cards or options
    std::vector<int> main{};               // deck: indexes into the pool
    std::array<int, 5> basics{};           // deck: Plains, Island, Swamp, Mountain, Forest
    int companion = -1;                    // deck: an index into the pool, a card that isn't in main (-1: no companion)
    std::vector<int> attackers{};          // instead of a choice (-1): these creatures attack the opponent
    std::vector<block_choice> blocks{};    // instead of a choice (-1): these blocks
    std::string until;                     // after a pass: "end_of_turn" or "my_main" (keep passing until the turn ends, or until the
                                           // agent's next main phase, unless the opponent puts something on the stack)
    std::string thoughts;
    std::optional<std::string> notes{};    // the whole new notebook; nothing keeps the old one
    std::vector<model_call> calls{};
};

// The agent can't answer now (no connection, a usage limit): the run is paused, never played on for it.
struct agent_unavailable : std::runtime_error {
    agent_unavailable(const std::string& what, std::vector<model_call> made = {}) : std::runtime_error(what), calls(std::move(made)) {}
    std::vector<model_call> calls;
};

class agent {
public:
    virtual ~agent() = default;
    virtual answer pick(const pick_question& q) = 0;
    virtual answer build(const deck_question& q) = 0;
    virtual answer act(const game_question& q) = 0;
    virtual answer play_or_draw(const first_question&) {   // choice 0: play first, 1: the opponent does, and it draws a card on its first turn
        answer a;
        a.choice = 0;
        return a;
    }
    virtual answer sideboard(const sideboard_question& q) {   // keeps the deck
        answer a;
        a.main = q.main;
        a.basics = q.basics;
        a.companion = q.companion;
        return a;
    }
    // The options never include every legal move where there are very many (blocks, targets, ways to pay). An agent that
    // says yes here also gets one that leads to any other legal move, step by step (option::build and option::part).
    virtual bool builds_moves() const { return false; }
};

// `settings` is the agent's entry in agents.json; its "kind" names a factory. To plug in an agent written in C++
// (a trained model, say), add a class above and register it before the run starts.
using agent_factory = std::function<std::unique_ptr<agent>(const json& settings)>;
void register_agent(const std::string& kind, agent_factory factory);
std::unique_ptr<agent> make_agent(const json& settings);   // throws std::runtime_error for an unknown kind

double rate_card(const card& definition);   // the heuristic bot's opinion of a card, about 0 to 10
std::unique_ptr<agent> make_random_agent();
std::unique_ptr<agent> make_heuristic_agent();
std::unique_ptr<agent> make_program_agent(const json& settings);   // see program_agents.cpp
}
