cmake_minimum_required(VERSION 3.15)
project(card_game LANGUAGES C CXX)

# Optimised by default; pass -DCMAKE_BUILD_TYPE=Debug for debugging.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Warnings for our own code (not the bundled SQLite).
function(card_game_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    endif()
endfunction()

add_library(card_game_sqlite STATIC sqlite3.c)
find_package(Threads REQUIRED)
target_link_libraries(card_game_sqlite PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
add_library(card_engine STATIC
    abilities.cpp battle.cpp cards.cpp casting_permissions.cpp combat.cpp combat_damage.cpp
    continuous_effects.cpp damage.cpp draws.cpp effects.cpp event_choice.cpp graveyard_order.cpp game_actions.cpp endless_loops.cpp move_builder.cpp legal_actions.cpp action_text.cpp graveyard_effects.cpp
    hand_choice.cpp library_look.cpp optional_choice.cpp protection.cpp color_choice.cpp mana_payment.cpp library_search.cpp mana.cpp mana_abilities.cpp player.cpp resolution.cpp stack.cpp state_actions.cpp stats.cpp targets.cpp
    zone_replacements.cpp sacrifice_costs.cpp permanent_choice.cpp static_abilities.cpp triggers.cpp zones.cpp
    spell_copies.cpp monarch.cpp auras.cpp sagas.cpp player_view.cpp)
target_compile_features(card_engine PUBLIC cxx_std_17)
target_include_directories(card_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(card_engine PRIVATE card_game_sqlite)
card_game_warnings(card_engine)

add_executable(card-game main.cpp)
target_link_libraries(card-game PRIVATE card_engine)
card_game_warnings(card-game)

add_executable(build_card_database tools/build_card_database.cpp)
target_compile_features(build_card_database PRIVATE cxx_std_17)
target_include_directories(build_card_database PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(build_card_database PRIVATE card_game_sqlite)
card_game_warnings(build_card_database)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cards.db"
    COMMAND build_card_database "${CMAKE_CURRENT_SOURCE_DIR}/cards.sql"
            "${CMAKE_CURRENT_BINARY_DIR}/cards.db"
            "${CMAKE_CURRENT_SOURCE_DIR}/cube_cards.sql"
            "${CMAKE_CURRENT_SOURCE_DIR}/cube_abilities.sql"
            "${CMAKE_CURRENT_SOURCE_DIR}/decks.sql"
            "${CMAKE_CURRENT_SOURCE_DIR}/cube_catalog.sql"
    DEPENDS build_card_database cards.sql cube_cards.sql cube_abilities.sql decks.sql cube_catalog.sql
    VERBATIM)
add_custom_target(card_database DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/cards.db")
add_dependencies(card-game card_database)

add_executable(card-engine-replay tools/replay_demo.cpp tools/replay_policy.cpp)
target_link_libraries(card-engine-replay PRIVATE card_engine)
card_game_warnings(card-engine-replay)
add_dependencies(card-engine-replay card_database)

# Random-play fuzzer over legal_game_actions (see tools/fuzz_games.cpp).
add_executable(fuzz_games tools/fuzz_games.cpp)
target_link_libraries(fuzz_games PRIVATE card_engine Threads::Threads)
card_game_warnings(fuzz_games)
add_dependencies(fuzz_games card_database)

# The draft simulator (see draft/README.md). Its database schema is compiled in.
file(READ draft/schema.sql draft_schema)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/draft/schema.inc" "R\"SCHEMA(${draft_schema})SCHEMA\"")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS draft/schema.sql)
get_filename_component(draft_database "${CMAKE_CURRENT_SOURCE_DIR}/../draft-data/drafts.db" ABSOLUTE)
add_library(draft_simulator STATIC draft/describe.cpp draft/options.cpp draft/bots.cpp draft/program_agents.cpp draft/recorder.cpp draft/simulator.cpp)
target_include_directories(draft_simulator PUBLIC draft PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/draft")
target_link_libraries(draft_simulator PUBLIC card_engine PRIVATE card_game_sqlite Threads::Threads)
card_game_warnings(draft_simulator)
add_executable(draft_sim draft/main.cpp)
target_link_libraries(draft_sim PRIVATE draft_simulator)
target_compile_definitions(draft_sim PRIVATE DRAFT_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/draft" DRAFT_DATABASE="${draft_database}"
    CARDS_DATABASE="${CMAKE_CURRENT_BINARY_DIR}/cards.db" CUBE_LIST="${CMAKE_CURRENT_SOURCE_DIR}/../MtgoVintageCube.txt")
card_game_warnings(draft_sim)
add_dependencies(draft_sim card_database)

include(CTest)
if(BUILD_TESTING)
    add_executable(card_engine_tests
        tests/tests.cpp tests/test_support.cpp tests/stack_tests.cpp tests/combat_damage_tests.cpp tests/zone_tests.cpp
        tests/ability_tests.cpp tests/library_search_tests.cpp tests/battlefield_search_tests.cpp
        tests/graveyard_effect_tests.cpp tests/graveyard_cast_tests.cpp
        tests/casting_permission_tests.cpp tests/continuous_effect_tests.cpp tests/effects_catalog_tests.cpp
        tests/zone_replacement_tests.cpp tests/zone_event_tests.cpp
        tests/damage_prevention_tests.cpp tests/draw_replacement_tests.cpp tests/target_filter_tests.cpp tests/search_filter_tests.cpp tests/library_look_tests.cpp tests/hand_choice_tests.cpp tests/optional_choice_tests.cpp tests/each_player_tests.cpp tests/trigger_event_tests.cpp tests/counter_variant_tests.cpp tests/sacrifice_cost_tests.cpp tests/resolution_choice_tests.cpp tests/delayed_trigger_tests.cpp tests/keyword_tests.cpp tests/counter_tests.cpp tests/token_tests.cpp tests/stage3_extra_tests.cpp tests/stage3_combat_tests.cpp tests/stage3_part6_tests.cpp tests/stage4_part1_tests.cpp tests/stage4_part2_tests.cpp tests/stage4_part3_tests.cpp tests/stage4_part4_tests.cpp tests/stage4_part5_tests.cpp tests/rng_tests.cpp tests/static_ability_tests.cpp tests/alternative_cost_tests.cpp tests/modal_spell_tests.cpp tests/planeswalker_tests.cpp tests/equipment_tests.cpp tests/card_face_tests.cpp tests/transform_tests.cpp tests/planeswalker_face_tests.cpp tests/legal_actions_tests.cpp tests/condition_tap_counter_tests.cpp tests/cost_and_library_tests.cpp tests/converge_explore_fight_tests.cpp tests/player_rule_static_tests.cpp
        tests/cube_catalog_tests.cpp
        tests/cube_card_tests.cpp tests/cube_stage1_tests.cpp tests/cube_stage1b_tests.cpp
        tests/cube_stage2_tests.cpp tests/cube_stage2b_tests.cpp
        tests/cube_stage2c_tests.cpp tests/cube_stage2d_tests.cpp tests/cube_stage2e_tests.cpp tests/cube_stage2f_tests.cpp tests/cube_stage2g_tests.cpp tests/cube_stage2h_tests.cpp tests/cube_stage3a_tests.cpp tests/cube_stage3b_tests.cpp tests/cube_stage3c_tests.cpp tests/cube_stage3d_tests.cpp tests/cube_stage3e_tests.cpp tests/cube_stage3f_tests.cpp tests/cube_stage4a_tests.cpp tests/cube_stage4b_tests.cpp tests/cube_stage4c_tests.cpp tests/cube_stage4d_tests.cpp tests/cube_stage4e_tests.cpp tests/cube_stage5a_tests.cpp tests/cube_stage5b_tests.cpp tests/cube_stage5c_tests.cpp tests/cube_stage6a_tests.cpp tests/cube_stage6b_tests.cpp tests/cube_stage6c_tests.cpp tests/cube_stage6d_tests.cpp tests/cube_stage6e_tests.cpp tests/cube_stage7a_tests.cpp tests/cube_stage7b_tests.cpp tests/cube_stage7c_tests.cpp tests/cube_stage7d_tests.cpp tests/cube_stage7e_tests.cpp tests/cube_stage7f_tests.cpp tests/cube_stage7g_tests.cpp tests/subtype_effect_tests.cpp tests/cube_stage7h_tests.cpp tests/combat_restriction_tests.cpp tests/cube_stage7i_tests.cpp tests/impulse_tests.cpp tests/cube_stage7j_tests.cpp tests/divided_copy_tests.cpp tests/cube_stage7k_tests.cpp tests/monarch_blink_tests.cpp tests/cube_stage7l_tests.cpp tests/graveyard_finisher_tests.cpp tests/cube_stage7n_tests.cpp
        tests/emblem_spellcount_tests.cpp tests/cube_stage7o_tests.cpp tests/artifact_mana_tests.cpp tests/cube_stage7m_tests.cpp tests/hand_land_ability_tests.cpp tests/cube_stage7r_tests.cpp
        tests/aura_tests.cpp tests/cube_stage7p_tests.cpp
        tests/saga_modal_trigger_tests.cpp tests/cube_stage7q_tests.cpp
        tests/planeswalker_extra_tests.cpp tests/cube_stage7s_tests.cpp
        tests/classic_spell_tests.cpp tests/cube_stage7t_tests.cpp
        tests/equipment_extra_tests.cpp tests/cube_stage7u_tests.cpp
        tests/copy_token_tests.cpp tests/cube_stage7v_tests.cpp
        tests/creature_trigger_tests.cpp tests/cube_stage7w_tests.cpp
        tests/keyword_mechanic_tests.cpp tests/cube_stage7x_tests.cpp
        tests/entry_choice_tests.cpp tests/cube_stage7y_tests.cpp
        tests/replacement_exile_tests.cpp tests/cube_stage7z_tests.cpp
        tests/one_off_tests.cpp tests/cube_stage8a_tests.cpp
        tests/cube_stage8b_tests.cpp tests/cube_mtgo1_tests.cpp tests/cube_mtgo2_tests.cpp tests/cube_mtgo3_tests.cpp tests/cube_mtgo4_tests.cpp tests/cube_mtgo5_tests.cpp tests/cube_mtgo6_tests.cpp tests/cube_mtgo7_tests.cpp tests/cube_mtgo8_tests.cpp tests/companion_tests.cpp tests/rules_gaps_tests.cpp tests/exact_rules_tests.cpp)
    target_link_libraries(card_engine_tests PRIVATE card_engine card_game_sqlite)
    card_game_warnings(card_engine_tests)
    add_dependencies(card_engine_tests card_database)
    add_test(NAME engine COMMAND card_engine_tests)

    # The rules audit's probes (tests/rules_audit/README.md): one test for each group, so they run side by side.
    set(audit_groups c1 c2 c3 c4 c5 r1 r2 r3a r3b r4 r5a r5b cards listing recorded gaps combos layers fights pauses texts leftovers grids samples1 samples2 leaving reading knowledge views)
    list(TRANSFORM audit_groups PREPEND tests/rules_audit/group_ OUTPUT_VARIABLE audit_sources)
    list(TRANSFORM audit_sources APPEND .cpp)
    add_executable(rules_audit_tests tests/rules_audit/rules_audit_main.cpp tests/test_support.cpp ${audit_sources})
    target_include_directories(rules_audit_tests PRIVATE tests tests/rules_audit)
    target_link_libraries(rules_audit_tests PRIVATE card_engine card_game_sqlite)
    add_dependencies(rules_audit_tests card_database)
    foreach(group ${audit_groups})
        add_test(NAME rules_audit_${group} COMMAND rules_audit_tests ${group})
    endforeach()

    # The draft simulator; the parts that are scripts need node.
    add_executable(draft_tests tests/draft/draft_tests.cpp)
    target_link_libraries(draft_tests PRIVATE draft_simulator)
    target_compile_definitions(draft_tests PRIVATE CARDS_DATABASE="${CMAKE_CURRENT_BINARY_DIR}/cards.db"
        CUBE_LIST="${CMAKE_CURRENT_SOURCE_DIR}/../MtgoVintageCube.txt" DRAFT_TESTS="${CMAKE_CURRENT_SOURCE_DIR}/tests/draft")
    card_game_warnings(draft_tests)
    add_dependencies(draft_tests card_database)
    find_program(NODE_PROGRAM node)
    if(NODE_PROGRAM)
        add_test(NAME draft_rest COMMAND draft_tests rest "${NODE_PROGRAM}")
        add_test(NAME draft_helper COMMAND "${NODE_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/draft/helper_tests.mjs")
    else()
        add_test(NAME draft_rest COMMAND draft_tests rest)
    endif()
    foreach(part hidden hidden2 pause side)
        add_test(NAME draft_${part} COMMAND draft_tests ${part})
    endforeach()

    add_test(NAME replay_default COMMAND card-engine-replay)
    add_test(NAME replay_alternate COMMAND card-engine-replay 42)
    # A short random-play run: 20 games of up to 30 turns with each policy (a few seconds). At some decisions the listed
    # actions are compared with every move a move_builder can make.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fuzz-smoke")
    foreach(policy uniform kinds builder)
        add_test(NAME fuzz_smoke_${policy}
                 COMMAND fuzz_games --games 20 --turns 30 --policy ${policy} --compare 20
                         --db "${CMAKE_CURRENT_BINARY_DIR}/cards.db" --out "${CMAKE_CURRENT_BINARY_DIR}/fuzz-smoke")
        set_tests_properties(fuzz_smoke_${policy} PROPERTIES TIMEOUT 120
            ENVIRONMENT "CUBE_IMPLEMENTED=${CMAKE_CURRENT_SOURCE_DIR}/cube_implemented.txt")
    endforeach()
endif()
