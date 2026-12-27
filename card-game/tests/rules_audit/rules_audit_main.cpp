// Runs the rules audit probes: rules_audit_tests [group or probe name]... (none: all of them).
// A probe prints one line for each check; a line that starts with one of the marks below is a failure.
// Only failures are shown (set AUDIT_VERBOSE to see everything).
#include "cards.h"
#include "test_support.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>

int passed = 0;
int failed = 0;
void stop_if_fail_fast() {}

const std::vector<card>& audit_cards() {
    static const std::vector<card> cards = load_all_cards("cards.db");
    return cards;
}
const std::vector<card>& audit_deck() {
    static const std::vector<card> deck = load_deck("cards.db", "Red Green Starter");
    return deck;
}

struct audit_probe {
    const char* name;
    void (*run)();
};
std::vector<audit_probe> audit_probes_c1();
std::vector<audit_probe> audit_probes_c2();
std::vector<audit_probe> audit_probes_c3();
std::vector<audit_probe> audit_probes_c4();
std::vector<audit_probe> audit_probes_c5();
std::vector<audit_probe> audit_probes_r1();
std::vector<audit_probe> audit_probes_r2();
std::vector<audit_probe> audit_probes_r3a();
std::vector<audit_probe> audit_probes_r3b();
std::vector<audit_probe> audit_probes_r4();
std::vector<audit_probe> audit_probes_r5a();
std::vector<audit_probe> audit_probes_r5b();
std::vector<audit_probe> audit_probes_cards();
std::vector<audit_probe> audit_probes_listing();
std::vector<audit_probe> audit_probes_recorded();
std::vector<audit_probe> audit_probes_gaps();
std::vector<audit_probe> audit_probes_views();
std::vector<audit_probe> audit_probes_knowledge();
std::vector<audit_probe> audit_probes_reading();
std::vector<audit_probe> audit_probes_leaving();
std::vector<audit_probe> audit_probes_samples2();
std::vector<audit_probe> audit_probes_samples1();
std::vector<audit_probe> audit_probes_grids();
std::vector<audit_probe> audit_probes_leftovers();
std::vector<audit_probe> audit_probes_texts();
std::vector<audit_probe> audit_probes_pauses();
std::vector<audit_probe> audit_probes_fights();
std::vector<audit_probe> audit_probes_layers();
std::vector<audit_probe> audit_probes_combos();

int main(int argc, char** argv) {
    const std::pair<const char*, std::vector<audit_probe>> groups[] = {
        {"c1", audit_probes_c1()},
        {"c2", audit_probes_c2()},
        {"c3", audit_probes_c3()},
        {"c4", audit_probes_c4()},
        {"c5", audit_probes_c5()},
        {"r1", audit_probes_r1()},
        {"r2", audit_probes_r2()},
        {"r3a", audit_probes_r3a()},
        {"r3b", audit_probes_r3b()},
        {"r4", audit_probes_r4()},
        {"r5a", audit_probes_r5a()},
        {"r5b", audit_probes_r5b()},
        {"cards", audit_probes_cards()},
        {"listing", audit_probes_listing()},
        {"recorded", audit_probes_recorded()},
        {"gaps", audit_probes_gaps()},
        {"views", audit_probes_views()},
        {"knowledge", audit_probes_knowledge()},
        {"reading", audit_probes_reading()},
        {"leaving", audit_probes_leaving()},
        {"samples2", audit_probes_samples2()},
        {"samples1", audit_probes_samples1()},
        {"grids", audit_probes_grids()},
        {"leftovers", audit_probes_leftovers()},
        {"texts", audit_probes_texts()},
        {"pauses", audit_probes_pauses()},
        {"fights", audit_probes_fights()},
        {"layers", audit_probes_layers()},
        {"combos", audit_probes_combos()},
    };
    int good = 0, bad = 0, ran = 0;
    const bool verbose = std::getenv("AUDIT_VERBOSE") != nullptr;
    const bool fail_fast = std::getenv("CARD_TESTS_FAIL_FAST") != nullptr;
    for (const auto& [group, probes] : groups)
        for (const auto& probe : probes) {
            bool wanted = argc < 2;
            for (int i = 1; i < argc; ++i) wanted |= !std::strcmp(argv[i], group) || !std::strcmp(argv[i], probe.name);
            if (!wanted) continue;
            ++ran;
            std::cerr << probe.name << std::endl;   // the last name printed is the one that crashed
            std::ostringstream text;
            auto* shown = std::cout.rdbuf(text.rdbuf());
            probe.run();
            std::cout.rdbuf(shown);
            std::istringstream lines(text.str());
            for (std::string line; std::getline(lines, line);) {
                const auto at = line.find_first_not_of(" \t");
                const auto starts = [&](const char* mark) {
                    return at != std::string::npos && line.compare(at, std::strlen(mark), mark) == 0;
                };
                const bool wrong = starts("FAIL") || starts("DIFF") || starts("WRONG") || starts("BUG");
                if (wrong) ++bad;
                else if (starts("ok ")) ++good;
                if (wrong || verbose) std::cout << probe.name << ": " << line << "\n";
            }
            if (bad > 0 && fail_fast) return 1;
        }
    std::cout << good << " checks as the rules say, " << bad << " different (" << ran << " probes)\n";
    return bad > 0 || ran == 0 ? 1 : 0;
}
