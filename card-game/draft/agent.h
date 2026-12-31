#pragma once
#include "options.h"

#include <functional>
#include <memory>

namespace draft {
struct draft_rules {
    int seats = 8, packs = 3, pack_size = 15, deck_size = 40, rounds = 3, wins_needed = 2;
};

struct model_call {
    std::string model, prompt, reply, reasoning, error;
    int input_tokens = 0, output_tokens = 0;
    double cost = 0, seconds = 0;
};

struct memory_entry { std::string when, choice, thoughts; };

struct question {
    int seat = 0;
    draft_rules rules{};
    std::string key;
    std::uint32_t seed = 0;
    std::string log;
    std::string notes;
    std::vector<memory_entry> recent{};
    std::string problem;
};
struct pick_question : question {
    int pack = 1, pick = 1;
    std::vector<card_ref> cards{}, pool{};
};
struct deck_question : question {
    std::vector<card_ref> pool{};
};
struct sideboard_question : question {
    int match = 0, game = 2, wins = 0, losses = 0;
    int last = 0;
    std::string opponent;
    std::vector<card_ref> pool{};
    std::vector<int> main{};
    std::array<int, 5> basics{};
    int companion = -1;
    std::vector<std::string> events{};
};
struct first_question : question {
    int match = 0, game = 1, wins = 0, losses = 0;
    std::string opponent;
    std::string why;
    std::vector<card_ref> deck{};
};
struct game_question : question {
    int match = 0, game = 1, wins = 0, losses = 0;
    std::string opponent;                  // "seat 3", never which agent it is
    std::vector<card_ref> deck{};
    const player_view* view = nullptr;
    const std::vector<option>* options = nullptr;
    std::vector<std::string> events{};
    bool building = false;
    std::vector<std::string> built{};
};

struct answer {
    int choice = -1;
    std::vector<int> main{};
    std::array<int, 5> basics{};
    int companion = -1;
    std::vector<int> attackers{};
    std::vector<block_choice> blocks{};
    std::string until;
    std::string thoughts;
    std::optional<std::string> notes{};
    std::vector<model_call> calls{};
};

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
    virtual answer play_or_draw(const first_question&) {
        answer a;
        a.choice = 0;
        return a;
    }
    virtual answer sideboard(const sideboard_question& q) {
        answer a;
        a.main = q.main;
        a.basics = q.basics;
        a.companion = q.companion;
        return a;
    }
    virtual bool builds_moves() const { return false; }
};

using agent_factory = std::function<std::unique_ptr<agent>(const json& settings)>;
void register_agent(const std::string& kind, agent_factory factory);
std::unique_ptr<agent> make_agent(const json& settings);

double rate_card(const card& definition);
std::unique_ptr<agent> make_random_agent();
std::unique_ptr<agent> make_heuristic_agent();
std::unique_ptr<agent> make_program_agent(const json& settings);
}
