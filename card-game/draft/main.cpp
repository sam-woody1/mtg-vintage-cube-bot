// draft_sim: drafts the cube, builds decks and plays Swiss rounds between any mix of agents. See README.md here.
#include "simulator.h"

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <sstream>

namespace {
const char* const usage =
    "usage: draft_sim --agents NAME,NAME*3,...   (names from agents.json; one seat each)\n"
    "                 [--seed N] [--rounds 3] [--wins 2] [--packs 3] [--pack-size 15] [--deck-size 40]\n"
    "                 [--cube FILE]                 (one card name a line; the MTGO Vintage Cube by default)\n"
    "                 [--draft-only] [--jobs N] [--max-moves 20000] [--at-limit pause|draw] [--record full|light|none] [--db FILE] [--settings agents.json]\n"
    "       draft_sim --resume [DRAFT] [--play]   go on with a paused draft (the latest one by default);\n"
    "                                       --play plays the games of one made with --draft-only;\n"
    "                                       --max-moves, --at-limit and --jobs may be changed\n"
    "       draft_sim --list                      the drafts in the database\n";

draft::json read_settings(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("can't read " + path);
    return draft::json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
}
}

int main(int argc, char* argv[]) {
    draft::run_options options;
    std::string agents, db = DRAFT_DATABASE, settings_path = DRAFT_DIRECTORY "/agents.json", mode = "full", cube = CUBE_LIST;
    int resume = -1;
    bool list = false, play = false, seeded = false, limited = false, ending = false;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string flag = argv[i];
            const bool more = i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0;
            if (flag == "--list") { list = true; continue; }
            if (flag == "--draft-only") { options.draft_only = true; continue; }
            if (flag == "--play") { play = true; continue; }
            if (flag == "--resume") { resume = more ? std::stoi(argv[++i]) : 0; continue; }
            if (!more) { std::cerr << usage; return 2; }
            const std::string value = argv[++i];
            if (flag == "--agents") agents = value;
            else if (flag == "--seed") { options.seed = static_cast<unsigned>(std::stoul(value)); seeded = true; }
            else if (flag == "--rounds") options.rules.rounds = std::stoi(value);
            else if (flag == "--wins") options.rules.wins_needed = std::stoi(value);
            else if (flag == "--packs") options.rules.packs = std::stoi(value);
            else if (flag == "--pack-size") options.rules.pack_size = std::stoi(value);
            else if (flag == "--deck-size") options.rules.deck_size = std::stoi(value);
            else if (flag == "--jobs") options.jobs = std::stoi(value);
            else if (flag == "--max-moves") { options.max_moves = std::stol(value); limited = true; }
            else if (flag == "--at-limit" && (value == "pause" || value == "draw")) { options.draw_at_limit = value == "draw"; ending = true; }
            else if (flag == "--record" && (value == "full" || value == "light" || value == "none")) mode = value;
            else if (flag == "--db") db = value;
            else if (flag == "--cube") cube = value;
            else if (flag == "--settings") settings_path = value;
            else { std::cerr << usage; return 2; }
        }
        if (agents.empty() && resume < 0 && !list) { std::cerr << usage; return 2; }
        std::unique_ptr<draft::recorder> record;
        if (mode != "none" || resume >= 0 || list) record = std::make_unique<draft::recorder>(db);
        if (list) { std::cout << record->list_runs(); return 0; }

        const auto pool = draft::load_card_pool(CARDS_DATABASE, cube);
        int run = 0;
        if (resume >= 0) {
            run = resume > 0 ? resume : record->latest_unfinished();
            if (run == 0) { std::cout << "no draft is waiting to go on\n"; return 0; }
            draft::json saved;
            record->open_run(run, options.seed, options.rules, options.seats, saved);
            if (!limited) options.max_moves = static_cast<long>(saved["max_moves"].as_number());
            if (!ending) options.draw_at_limit = saved["draw_at_limit"].as_bool();
            options.full_record = saved["record"].as_text() != "light";
            for (const auto& each : saved["cards"].items()) options.cards.push_back(each.as_text());
            options.draft_only = saved["draft_only"].as_bool() && !play;
            if (play) record->save_settings(saved.set("draft_only", false));
        } else {
            const auto known = read_settings(settings_path);
            std::stringstream names(agents);
            for (std::string name; std::getline(names, name, ',');) {
                int copies = 1;
                if (const auto star = name.find('*'); star != std::string::npos) { copies = std::stoi(name.substr(star + 1)); name.erase(star); }
                const auto& settings = known[name];
                if (!settings.is_object()) throw std::runtime_error("no agent \"" + name + "\" in " + settings_path);
                for (const auto& each : settings.members())
                    if (each.first == "api_key" || each.first == "key") throw std::runtime_error("agent \"" + name + "\": keep the key in an environment variable and name it in \"key_env\"");
                for (int i = 0; i < copies; ++i) options.seats.push_back({name, settings});
            }
            options.rules.seats = static_cast<int>(options.seats.size());
            if (!seeded) options.seed = std::random_device{}() % 1000000000u;
            options.full_record = mode == "full";
            options.cards = draft::deal(pool, options.seed, options.rules);
            if (record) run = record->new_run(options.seed, options.rules, options.seats, draft::json::object().set("max_moves", static_cast<double>(options.max_moves)).set("draw_at_limit", options.draw_at_limit).set("record", mode).set("draft_only", options.draft_only).set("cards", options.cards));
        }
        for (auto& each : options.seats) each.settings.set("helper", DRAFT_DIRECTORY "/helper.mjs");
        options.log = &std::cout;
        std::cout << (run ? "draft " + std::to_string(run) + ", " : "") << "seed " << options.seed << ", " << options.rules.seats << " seats\n";
        try {
            const auto results = draft::run_draft(pool, options, record.get());
            if (options.draft_only) {
                const auto next = "draft_sim --resume " + std::to_string(run) + " --play";
                if (record) record->finish_run("drafted", "the decks are built and no game has been played; play with: " + next);
                std::cout << "\nThe decks are built and nothing has been played.\n" << (run ? "Play the games with: " + next + "\n" : "");
                return 0;
            }
            if (record) record->finish_run("finished", "");
            std::cout << "\nseat  matches  games  agent\n";
            for (std::size_t i = 0; i < results.size(); ++i)
                std::cout << "  " << i << "    " << results[i].match_wins << "-" << results[i].match_losses << (results[i].match_ties ? "-" + std::to_string(results[i].match_ties) : "") << "      "
                          << results[i].game_wins << "-" << results[i].game_losses << "    " << options.seats[i].name << "\n";
        } catch (const draft::agent_unavailable& error) {
            if (record) record->finish_run("paused", error.what());
            std::cout << "\nPAUSED: " << error.what() << "\n" << (run ? "Go on with: draft_sim --resume " + std::to_string(run) + "\n" : "");
            return 3;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "draft_sim: " << error.what() << "\n";
        return 1;
    }
}
