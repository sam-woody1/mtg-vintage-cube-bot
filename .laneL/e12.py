FILES = {
'CMakeLists.txt': [("tests/divided_copy_tests.cpp tests/cube_stage7k_tests.cpp",
 "tests/divided_copy_tests.cpp tests/cube_stage7k_tests.cpp\n        tests/emblem_spellcount_tests.cpp tests/cube_stage7o_tests.cpp")],
'tests/tests.cpp': [
("""        run_divided_copy_tests(deck, all);
""","""        run_divided_copy_tests(deck, all);
        run_emblem_spellcount_tests(deck, all);
"""),
("""        run_cube_stage7k_tests(deck, all);
""","""        run_cube_stage7k_tests(deck, all);
        run_cube_stage7o_tests(deck, all);
"""),
],
'tests/test_support.h': [
("""void run_divided_copy_tests(const std::vector<card>& deck, const std::vector<card>& all);
""","""void run_divided_copy_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_emblem_spellcount_tests(const std::vector<card>& deck, const std::vector<card>& all);
"""),
("""void run_cube_stage7k_tests(const std::vector<card>& deck, const std::vector<card>& all);
""","""void run_cube_stage7k_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7o_tests(const std::vector<card>& deck, const std::vector<card>& all);
"""),
("""extern const std::vector<std::string> cube_stage7k_cards_with_tests;   // cube_stage7k_tests.cpp
""","""extern const std::vector<std::string> cube_stage7k_cards_with_tests;   // cube_stage7k_tests.cpp
extern const std::vector<std::string> cube_stage7o_cards_with_tests;   // cube_stage7o_tests.cpp
"""),
],
'tests/cube_catalog_tests.cpp': [
("""    all_tested.insert(all_tested.end(), cube_stage7k_cards_with_tests.begin(), cube_stage7k_cards_with_tests.end());
""","""    all_tested.insert(all_tested.end(), cube_stage7k_cards_with_tests.begin(), cube_stage7k_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7o_cards_with_tests.begin(), cube_stage7o_cards_with_tests.end());
"""),
],
}
