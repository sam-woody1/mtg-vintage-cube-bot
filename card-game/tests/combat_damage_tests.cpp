#include "test_support.h"

namespace {
card creature(int power, int toughness, std::vector<keyword> keywords = {}) {
    card result;
    result.card_name = "Combat fixture";
    result.types = {card_type::creature};
    result.power = power;
    result.toughness = toughness;
    result.keywords = keywords;
    return result;
}

void start_attack(Battle& b, const std::vector<int>& attackers) {
    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, attackers));
    CHECK(pass_pair(b));
    CHECK(b.step == turn_step::declare_blockers);
}

void test_divided_damage(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    put_on_battlefield(b, 0, creature(4, 4));
    put_on_battlefield(b, 1, creature(2, 3));
    put_on_battlefield(b, 1, creature(2, 2));
    start_attack(b, {0});
    const int attacker = b.players[0].battlefield[0].id;
    const int first = b.players[1].battlefield[0].id;
    const int second = b.players[1].battlefield[1].id;
    CHECK(!declare_blockers(b, {{0, attacker}, {0, attacker}}));
    CHECK(declare_blockers(b, {{0, attacker}, {1, attacker}}));
    CHECK(pass_pair(b));
    const auto choices = pending_combat_damage(b);
    CHECK(choices.size() == 1);
    if (choices.size() != 1) return;
    CHECK(choices.front().damage == 4 && choices.front().blockers.size() == 2);
    CHECK(priority_player(b) == -1 && !pass_priority(b, 0));
    advance_step(b);
    CHECK(b.step == turn_step::combat_damage);
    CHECK(!assign_combat_damage(b, 0, {}));
    CHECK(!assign_combat_damage(b, 1, {{attacker, {{second, 4}}}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{second, 3}}, 1}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{second, 3}, {second, 1}}}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{first, -1}, {second, 5}}}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{second, 5}}}}));
    CHECK(b.players[0].battlefield[0].damage_marked == 0 && b.players[1].battlefield[1].damage_marked == 0);
    CHECK(assign_combat_damage(b, 0, {{attacker, {{second, 4}}}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{second, 4}}}}));
    CHECK(b.players[0].battlefield.empty());  // both blockers dealt damage, including the one that died
    CHECK(b.players[1].battlefield.size() == 1 && b.players[1].battlefield.front().id == first);
    CHECK(b.players[1].life == 20 && priority_player(b) == 0);
}

void test_trample_lethal(const std::vector<card>& deck) {
    for (bool deathtouch : {false, true}) {
        Battle b = started_battle(deck);
        auto trampler = creature(6, 8, {keyword::trample});
        if (deathtouch) trampler.keywords.push_back(keyword::deathtouch);
        put_on_battlefield(b, 0, trampler);
        put_on_battlefield(b, 1, creature(1, 4));
        put_on_battlefield(b, 1, creature(1, 2));
        b.players[1].battlefield[0].damage_marked = 1;
        start_attack(b, {0});
        const int attacker = b.players[0].battlefield[0].id;
        const int first = b.players[1].battlefield[0].id;
        const int second = b.players[1].battlefield[1].id;
        const int first_lethal = deathtouch ? 1 : 3;
        const int second_lethal = deathtouch ? 1 : 2;
        const int spill = 6 - first_lethal - second_lethal;
        CHECK(declare_blockers(b, {{0, attacker}, {1, attacker}}));
        CHECK(pass_pair(b));
        const auto choices = pending_combat_damage(b);
        CHECK(choices.size() == 1 && choices.front().blockers.size() == 2);
        if (choices.size() != 1 || choices.front().blockers.size() != 2) continue;
        CHECK(choices.front().blockers[0].lethal_damage == first_lethal);
        CHECK(choices.front().blockers[1].lethal_damage == second_lethal);
        CHECK(!assign_combat_damage(b, 0, {{attacker, {{first, first_lethal - 1}, {second, second_lethal}}, spill + 1}}));
        CHECK(b.players[1].life == 20 && b.players[1].battlefield.size() == 2);
        CHECK(assign_combat_damage(b, 0, {{attacker, {{first, first_lethal}, {second, second_lethal}}, spill}}));
        CHECK(b.players[1].life == 20 - spill && b.players[1].battlefield.empty());
        CHECK(b.players[0].battlefield.front().damage_marked == 2);
    }
}

void test_removed_blocker(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const card bolt = find_card(all, "Lightning Bolt");
    put_on_battlefield(b, 0, creature(5, 5, {keyword::trample}));
    put_on_battlefield(b, 1, creature(1, 3));
    put_on_battlefield(b, 1, creature(1, 2));
    start_attack(b, {0});
    const int attacker = b.players[0].battlefield[0].id;
    const int removed = b.players[1].battlefield[0].id;
    const int survivor = b.players[1].battlefield[1].id;
    CHECK(declare_blockers(b, {{0, attacker}, {1, attacker}}));
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, put_in_hand(b, 0, bolt), {{1, 0}}));
    CHECK(pass_pair(b));
    CHECK(b.step == turn_step::declare_blockers && b.players[1].battlefield.size() == 1);
    CHECK(pass_pair(b));
    const auto choices = pending_combat_damage(b);
    CHECK(choices.size() == 1 && choices.front().blockers.size() == 1);
    if (choices.size() != 1 || choices.front().blockers.size() != 1) return;
    CHECK(choices.front().blockers.front().id == survivor);
    CHECK(!assign_combat_damage(b, 0, {{attacker, {{removed, 2}}, 3}}));
    CHECK(!assign_combat_damage(b, 0, {{attacker, {}, 5}}));
    CHECK(assign_combat_damage(b, 0, {{attacker, {{survivor, 5}}}}));  // trample is optional
    CHECK(b.players[1].battlefield.empty() && b.players[1].life == 20);
    CHECK(b.players[0].battlefield.front().damage_marked == 1);
}

void test_assignment_batch(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    put_on_battlefield(b, 0, creature(3, 6));
    put_on_battlefield(b, 0, creature(3, 6));
    for (int i = 0; i < 4; ++i) put_on_battlefield(b, 1, creature(1, 3));
    start_attack(b, {0, 1});
    const int first = b.players[0].battlefield[0].id;
    const int second = b.players[0].battlefield[1].id;
    const int first_blocker = b.players[1].battlefield[0].id;
    const int second_blocker = b.players[1].battlefield[2].id;
    CHECK(declare_blockers(b, {{0, first}, {1, first}, {2, second}, {3, second}}));
    CHECK(pass_pair(b));
    CHECK(pending_combat_damage(b).size() == 2);
    CHECK(!assign_combat_damage(b, 0, {{first, {{first_blocker, 3}}}, {second, {{first_blocker, 3}}}}));
    CHECK(!assign_combat_damage(b, 0, {{first, {{first_blocker, 3}}}, {first, {{first_blocker, 3}}}}));
    CHECK(!assign_combat_damage(b, 0, {{first, {{first_blocker, 3}}}}));
    CHECK(b.players[1].battlefield.size() == 4);
    CHECK(b.players[1].battlefield.front().damage_marked == 0);
    CHECK(assign_combat_damage(b, 0, {{first, {{first_blocker, 3}}}, {second, {{second_blocker, 3}}}}));
    CHECK(b.players[1].battlefield.size() == 2 && pending_combat_damage(b).empty());
    CHECK(b.players[0].battlefield[0].damage_marked == 2 && b.players[0].battlefield[1].damage_marked == 2);
}
}

void run_combat_damage_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Multiple blockers and combat damage assignment\n";
    test_divided_damage(deck);
    test_trample_lethal(deck);
    test_removed_blocker(deck, all);
    test_assignment_batch(deck);
}
