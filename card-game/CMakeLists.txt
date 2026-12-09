cmake_minimum_required(VERSION 3.15)
project(card_game LANGUAGES C CXX)

add_library(card_game_sqlite STATIC sqlite3.c)
find_package(Threads REQUIRED)
target_link_libraries(card_game_sqlite PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
add_library(card_engine STATIC
    abilities.cpp battle.cpp cards.cpp combat.cpp combat_damage.cpp effects.cpp graveyard_effects.cpp
    library_search.cpp mana.cpp player.cpp resolution.cpp stack.cpp state_actions.cpp stats.cpp targets.cpp zones.cpp)
target_compile_features(card_engine PUBLIC cxx_std_17)
target_include_directories(card_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(card_engine PRIVATE card_game_sqlite)

add_executable(card-game main.cpp)
target_link_libraries(card-game PRIVATE card_engine)

add_executable(build_card_database tools/build_card_database.cpp)
target_compile_features(build_card_database PRIVATE cxx_std_17)
target_include_directories(build_card_database PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(build_card_database PRIVATE card_game_sqlite)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cards.db"
    COMMAND build_card_database "${CMAKE_CURRENT_SOURCE_DIR}/cards.sql"
            "${CMAKE_CURRENT_BINARY_DIR}/cards.db"
    DEPENDS build_card_database cards.sql
    VERBATIM)
add_custom_target(card_database DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/cards.db")
add_dependencies(card-game card_database)

include(CTest)
if(BUILD_TESTING)
    add_executable(card_engine_tests
        tests/tests.cpp tests/stack_tests.cpp tests/combat_damage_tests.cpp tests/zone_tests.cpp
        tests/ability_tests.cpp tests/library_search_tests.cpp tests/battlefield_search_tests.cpp
        tests/graveyard_effect_tests.cpp tests/graveyard_cast_tests.cpp)
    target_link_libraries(card_engine_tests PRIVATE card_engine)
    add_dependencies(card_engine_tests card_database)
    add_test(NAME engine COMMAND card_engine_tests)
endif()
