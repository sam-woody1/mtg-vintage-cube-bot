#include "test_support.h"

#include <set>

void run_cube_catalog_tests() {
    std::cout << "SQL cube registry and gameplay eligibility\n";
    const auto registry = load_cube_catalog("cards.db");
    CHECK(registry.size() == 662);   // CubeList.txt's 552 and CubeAdditions.txt's 110
    std::set<std::string> identities;
    std::set<std::string> linked;
    int last_line = 0;
    // One load for all of them: load_card reads the whole database each call. It is still used for the cards
    // listed by another name than their own, which it finds through the registry.
    const auto all = load_all_cards("cards.db");
    const auto by_name = [&](const std::string& name) {
        for (const card& c : all)
            if (c.card_name == name && !c.is_face) return c;
        return load_card("cards.db", name);
    };
    for (const auto& row : registry) {
        identities.insert(row.oracle_id);
        CHECK(row.source_line > last_line && row.oracle_id.size() == 36 && !row.reference_url.empty());
        last_line = row.source_line;
        if (row.gameplay_card_id) {
            // Cube cards use ID 1000 + their number: their CubeList.txt line, or 598 + their CubeAdditions.txt line.
            CHECK(*row.gameplay_card_id == 1000 + row.source_line);
            linked.insert(row.canonical_name);
            // A card with a second face is named for both ("Brazen Borrower // Petty Theft").
            const card loaded = by_name(row.list_name);
            CHECK(loaded.id == *row.gameplay_card_id);
            CHECK((loaded.face_card ? loaded.card_name + " // " + loaded.face_card->card_name : loaded.card_name) ==
                  row.canonical_name);
        }
    }
    CHECK(identities.size() == registry.size());
    // Every playable cube card has a behaviour test, and every tested card is playable.
    std::vector<std::string> all_tested = cube_cards_with_tests;
    all_tested.insert(all_tested.end(), cube_stage1_cards_with_tests.begin(), cube_stage1_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage1b_cards_with_tests.begin(), cube_stage1b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2_cards_with_tests.begin(), cube_stage2_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2b_cards_with_tests.begin(), cube_stage2b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2c_cards_with_tests.begin(), cube_stage2c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2d_cards_with_tests.begin(), cube_stage2d_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2e_cards_with_tests.begin(), cube_stage2e_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2f_cards_with_tests.begin(), cube_stage2f_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2g_cards_with_tests.begin(), cube_stage2g_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage2h_cards_with_tests.begin(), cube_stage2h_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3a_cards_with_tests.begin(), cube_stage3a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3b_cards_with_tests.begin(), cube_stage3b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3c_cards_with_tests.begin(), cube_stage3c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3d_cards_with_tests.begin(), cube_stage3d_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3e_cards_with_tests.begin(), cube_stage3e_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage3f_cards_with_tests.begin(), cube_stage3f_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage4a_cards_with_tests.begin(), cube_stage4a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage4b_cards_with_tests.begin(), cube_stage4b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage4c_cards_with_tests.begin(), cube_stage4c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage4d_cards_with_tests.begin(), cube_stage4d_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage4e_cards_with_tests.begin(), cube_stage4e_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage5a_cards_with_tests.begin(), cube_stage5a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage5b_cards_with_tests.begin(), cube_stage5b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage5c_cards_with_tests.begin(), cube_stage5c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage6a_cards_with_tests.begin(), cube_stage6a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage6b_cards_with_tests.begin(), cube_stage6b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage6c_cards_with_tests.begin(), cube_stage6c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage6d_cards_with_tests.begin(), cube_stage6d_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage6e_cards_with_tests.begin(), cube_stage6e_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7a_cards_with_tests.begin(), cube_stage7a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7b_cards_with_tests.begin(), cube_stage7b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7c_cards_with_tests.begin(), cube_stage7c_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7d_cards_with_tests.begin(), cube_stage7d_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7e_cards_with_tests.begin(), cube_stage7e_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7f_cards_with_tests.begin(), cube_stage7f_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7g_cards_with_tests.begin(), cube_stage7g_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7h_cards_with_tests.begin(), cube_stage7h_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7i_cards_with_tests.begin(), cube_stage7i_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7j_cards_with_tests.begin(), cube_stage7j_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7k_cards_with_tests.begin(), cube_stage7k_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7o_cards_with_tests.begin(), cube_stage7o_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7m_cards_with_tests.begin(), cube_stage7m_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7l_cards_with_tests.begin(), cube_stage7l_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7n_cards_with_tests.begin(), cube_stage7n_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7r_cards_with_tests.begin(), cube_stage7r_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7p_cards_with_tests.begin(), cube_stage7p_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7q_cards_with_tests.begin(), cube_stage7q_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7s_cards_with_tests.begin(), cube_stage7s_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7t_cards_with_tests.begin(), cube_stage7t_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7u_cards_with_tests.begin(), cube_stage7u_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7v_cards_with_tests.begin(), cube_stage7v_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7w_cards_with_tests.begin(), cube_stage7w_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7x_cards_with_tests.begin(), cube_stage7x_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7y_cards_with_tests.begin(), cube_stage7y_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage7z_cards_with_tests.begin(), cube_stage7z_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage8a_cards_with_tests.begin(), cube_stage8a_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_stage8b_cards_with_tests.begin(), cube_stage8b_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo1_cards_with_tests.begin(), cube_mtgo1_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo2_cards_with_tests.begin(), cube_mtgo2_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo3_cards_with_tests.begin(), cube_mtgo3_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo4_cards_with_tests.begin(), cube_mtgo4_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo5_cards_with_tests.begin(), cube_mtgo5_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo6_cards_with_tests.begin(), cube_mtgo6_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo7_cards_with_tests.begin(), cube_mtgo7_cards_with_tests.end());
    all_tested.insert(all_tested.end(), cube_mtgo8_cards_with_tests.begin(), cube_mtgo8_cards_with_tests.end());
    const std::set<std::string> tested(all_tested.begin(), all_tested.end());
    CHECK(tested.size() == all_tested.size());
    CHECK(linked == tested);
    for (const auto& name : tested)
        if (!linked.count(name)) std::cout << "  tested but not linked: " << name << "\n";
    for (const auto& name : linked)
        if (!tested.count(name)) std::cout << "  linked without a behaviour test: " << name << "\n";

    const auto alias = std::find_if(registry.begin(), registry.end(), [](const auto& row) {
        return row.list_name != row.canonical_name && !row.gameplay_card_id;
    });
    if (alias == registry.end()) return;   // every card listed by another name is playable
    bool rejected = false;
    try {
        load_card("cards.db", alias->list_name);
    } catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).find("no gameplay definition") != std::string::npos;
    }
    CHECK(rejected);
}
