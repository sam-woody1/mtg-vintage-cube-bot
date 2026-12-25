// Behaviour tests for the second half of Stage 1: hybrid, Phyrexian and X costs, cycling,
// restricted and variable mana, the legend rule, untapping artifacts and mana choices on resolution.
#include "event_choice.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "test_support.h"

const std::vector<std::string> cube_stage1b_cards_with_tests = {
    "Dismember", "Sunken Ruins", "Manamorphose", "Cabal Ritual", "Mind Twist", "Spara's Headquarters",
    "Raffine's Tower", "Xander's Lounge", "Ziatora's Proving Ground", "Jetmir's Garden", "Savai Triome",
    "Ketria Triome", "Indatha Triome", "Raugrin Triome", "Zagoth Triome", "Grim Monolith", "Basalt Monolith",
    "Mox Opal", "Gaea's Cradle", "Tolarian Academy", "Mishra's Workshop", "Delighted Halfling", "Gleemox",
    "Lion's Eye Diamond", "Chromatic Star",
};

namespace {

bool same_pool(const mana_pool& a, const mana_pool& b) {
    return a.white == b.white && a.blue == b.blue && a.black == b.black && a.red == b.red &&
           a.green == b.green && a.colorless == b.colorless;
}

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    int field(int player, const card& c) { return b.players[player].battlefield[put_on_battlefield(b, player, c)].id; }
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    int hand_id(int player, int index) const { return b.players[player].hand[static_cast<std::size_t>(index)].id; }
    mana_pool& pool(int player = 0) { return b.players[player].mana; }
    permanent* object(int id) { return find_permanent(b, id); }
    void add_to_graveyard(int player, const std::string& name, int copies) {
        for (int i = 0; i < copies; ++i)
            b.players[player].graveyard.push_back(engine_detail::make_card_instance(b, player, get(name)));
    }
};


target creature_at(const Battle& b, int player, int id) {
    const auto& field = b.players[player].battlefield;
    for (std::size_t i = 0; i < field.size(); ++i)
        if (field[i].id == id) return target{player, static_cast<int>(i)};
    return {};
}

void test_dismember(const std::vector<card>& deck, const std::vector<card>& all) {
    const card dismember = find_card(all, "Dismember");
    CHECK(dismember.cost.mana_value() == 3 && dismember.cost.phyrexian[2] == 2 && dismember.cost.generic_cost == 1);
    // Mana when possible, life otherwise, and explicit choices as given.
    struct payment_case { mana_pool pool; cost_choice choice; bool castable; int life_paid; };
    const payment_case cases[] = {
        {pool_of(0, 0, 2, 0, 0, 1), {}, true, 0},
        {pool_of(0, 0, 1, 0, 0, 1), {}, true, 2},
        {pool_of(0, 0, 0, 0, 0, 1), {}, true, 4},
        {pool_of(0, 0, 2, 0, 0, 1), {0, {}, {true, false}}, true, 2},
        {pool_of(0, 0, 0, 0, 0, 1), {0, {}, {false, true}}, false, 0},   // no {B} for the first symbol
        {pool_of(0, 0, 0, 0, 0, 0), {}, false, 0},                       // the generic {1} can't be life
        {pool_of(0, 0, 0, 0, 0, 1), {0, {}, {true}}, false, 0},          // wrong number of choices
        {pool_of(0, 0, 0, 0, 0, 1), {1, {}, {}}, false, 0},              // no {X} in the cost
    };
    for (const auto& item : cases) {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int index = f.hand(0, "Dismember");
        f.pool() = item.pool;
        const bool cast = play_card(f.b, 0, index, {creature_at(f.b, 1, bear)}, item.choice);
        report(cast == item.castable, "Dismember", "castable with this payment");
        if (!cast) continue;
        const int mana_spent = 3 - item.life_paid / 2;
        report(f.b.players[0].life == 20 - item.life_paid && f.pool().total() == item.pool.total() - mana_spent,
               "Dismember", "life paid");
        resolve_pending(f.b);
        report(!f.object(bear), "Dismember", "-5/-5 kills a 2/2");
    }
    {
        fixture f(deck, all);   // a player can't pay more life than they have
        f.b.players[0].life = 3;
        const int bear = f.field(1, "Grizzly Bear");
        const int index = f.hand(0, "Dismember");
        f.pool() = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(!play_card(f.b, 0, index, {creature_at(f.b, 1, bear)}));
        f.b.players[0].life = 4;   // exactly enough: paying to 0 is allowed, and then you lose
        CHECK(play_card(f.b, 0, index, {creature_at(f.b, 1, bear)}));
        CHECK(f.b.step == turn_step::game_over && f.b.winner == 1);
    }
}

void test_sunken_ruins(const std::vector<card>& deck, const std::vector<card>& all) {
    const mana_pool outputs[] = {pool_of(0, 2, 0, 0, 0, 0), pool_of(0, 1, 1, 0, 0, 0), pool_of(0, 0, 2, 0, 0, 0)};
    for (int option = 0; option < 3; ++option) {
        for (int paid_with = 0; paid_with < 3; ++paid_with) {   // {U}, {B}, {R}
            fixture f(deck, all);
            const int ruins = f.field(0, "Sunken Ruins");
            f.pool() = paid_with == 0 ? pool_of(0, 1, 0, 0, 0, 0) : paid_with == 1 ? pool_of(0, 0, 1, 0, 0, 0)
                                                                                     : pool_of(0, 0, 0, 1, 0, 0);
            const bool activated = activate_mana_ability(f.b, 0, ruins, 1, option);
            report(activated == (paid_with != 2), "Sunken Ruins", "{U/B} accepts only blue or black");
            if (activated) report(same_pool(f.pool(), outputs[option]), "Sunken Ruins", "two-mana output");
        }
    }
    fixture f(deck, all);
    const int ruins = f.field(0, "Sunken Ruins");
    CHECK(tap_for_mana(f.b, 0, 0) && same_pool(f.pool(), pool_of(0, 0, 0, 0, 0, 1)));
    f.object(ruins)->tapped = false;
    f.pool() = pool_of(0, 0, 1, 0, 0, 0);
    CHECK(!activate_mana_ability(f.b, 0, ruins, 1, 0, std::nullopt, {0, {0}, {}}));   // {U/B} as {U}: no {U}
    CHECK(activate_mana_ability(f.b, 0, ruins, 1, 0, std::nullopt, {0, {1}, {}}));
    CHECK(same_pool(f.pool(), pool_of(0, 2, 0, 0, 0, 0)));
}

void test_manamorphose(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* colors = "WUBRG";
    int index = 0;
    for (int first = 0; first < 5; ++first) {
        for (int second = first; second < 5; ++second, ++index) {
            fixture f(deck, all);
            const int card_index = f.hand(0, "Manamorphose");
            f.pool() = pool_of(1, 0, 0, 0, 0, 0);
            CHECK(!play_card(f.b, 0, card_index));   // {R/G} needs red or green
            f.pool() = pool_of(0, 0, 0, 0, 1, 1);
            CHECK(play_card(f.b, 0, card_index) && pass_pair(f.b));
            const auto choice = event_choice_for(f.b, 0);
            report(choice && choice->kind == event_choice_kind::mana && choice->options.size() == 15 &&
                   current_decision(f.b).kind == decision_kind::game_event, "Manamorphose", "asks for a combination");
            if (!choice) continue;
            const auto hand = f.b.players[0].hand.size();
            CHECK(!choose_game_event(f.b, 1, choice->id, index));
            CHECK(!choose_game_event(f.b, 0, choice->id, 15));
            CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, index}}));
            mana_pool expected;
            for (int color : {first, second}) {
                switch (colors[color]) {
                    case 'W': ++expected.white; break;
                    case 'U': ++expected.blue; break;
                    case 'B': ++expected.black; break;
                    case 'R': ++expected.red; break;
                    case 'G': ++expected.green; break;
                }
            }
            report(same_pool(f.pool(), expected), "Manamorphose", "adds the chosen two");
            report(f.b.players[0].hand.size() == hand + 1 && priority_player(f.b) == 0, "Manamorphose", "then draws");
        }
    }
}

void test_cabal_ritual(const std::vector<card>& deck, const std::vector<card>& all) {
    for (int in_graveyard : {6, 7}) {
        fixture f(deck, all);
        f.add_to_graveyard(0, "Forest", in_graveyard);
        const int index = f.hand(0, "Cabal Ritual");
        f.pool() = pool_of(0, 0, 1, 0, 0, 1);
        CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
        report(f.pool().black == (in_graveyard == 7 ? 5 : 3) && f.pool().total() == f.pool().black,
               "Cabal Ritual", "threshold");
    }
}

void test_mind_twist(const std::vector<card>& deck, const std::vector<card>& all) {
    for (int x : {0, 3, 9}) {
        fixture f(deck, all);
        const int index = f.hand(0, "Mind Twist");
        const auto before = f.b.players[1].hand.size();
        const auto graveyard = f.b.players[1].graveyard.size();
        f.pool() = pool_of(0, 0, 1, 0, 0, x);
        const target opponent{1, -1};
        CHECK(!play_card(f.b, 0, index, {opponent}, {x + 1}));   // can't afford a larger X
        CHECK(!play_card(f.b, 0, index, {opponent}, {-1}));
        CHECK(play_card(f.b, 0, index, {opponent}, {x}));
        CHECK(f.b.priority.stack.back().x == x && f.pool().total() == 0);
        resolve_pending(f.b);
        const auto discarded = std::min<std::size_t>(before, static_cast<std::size_t>(x));
        report(f.b.players[1].hand.size() == before - discarded &&
               f.b.players[1].graveyard.size() == graveyard + discarded, "Mind Twist", "discards X");
    }
}

void test_triomes(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> triomes[] = {
        {"Spara's Headquarters", "GWU"}, {"Raffine's Tower", "WUB"}, {"Xander's Lounge", "UBR"},
        {"Ziatora's Proving Ground", "BRG"}, {"Jetmir's Garden", "RGW"}, {"Savai Triome", "RWB"},
        {"Ketria Triome", "GUR"}, {"Indatha Triome", "WBG"}, {"Raugrin Triome", "URW"}, {"Zagoth Triome", "BGU"},
    };
    for (const auto& [name, colors] : triomes) {
        fixture f(deck, all);
        CHECK(play_card(f.b, 0, f.hand(0, name)));
        const auto& land = f.b.players[0].battlefield.back();
        report(land.tapped, name, "enters tapped");
        const auto abilities = mana_abilities_of(f.b, land);
        report(abilities.size() == 1 && abilities.front().options.size() == 3, name, "three colors");
        int found = 0;
        for (const auto& option : abilities.front().options) {
            const std::string color = option.w_cost ? "W" : option.u_cost ? "U" : option.b_cost ? "B" :
                                      option.r_cost ? "R" : "G";
            if (std::string(colors).find(color) != std::string::npos && option.mana_value() == 1) ++found;
        }
        report(found == 3, name, "the right three colors");

        // Cycling {3}: from hand only, discarding the card, then draw a card.
        const int index = f.hand(0, name);
        const int id = f.hand_id(0, index);
        report(!activate_ability(f.b, 0, land.id, 1), name, "can't cycle from the battlefield");
        f.pool() = pool_of(0, 0, 0, 0, 0, 2);
        report(!activate_ability(f.b, 0, id, 1), name, "cycling costs {3}");
        f.pool().colorless = 3;
        report(!activate_ability(f.b, 1, id, 1), name, "only its owner cycles it");
        const auto hand = f.b.players[0].hand.size();
        CHECK(activate_ability(f.b, 0, id, 1));
        report(f.b.players[0].hand.size() == hand - 1 && f.b.players[0].graveyard.back().source->card_name == name &&
               f.pool().total() == 0 && f.b.players[0].lands_played_this_turn == 1, name, "discarded as a cost");
        CHECK(pass_pair(f.b));
        report(f.b.players[0].hand.size() == hand, name, "draws a card");
    }
}

void test_monoliths(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, int> monoliths[] = {{"Grim Monolith", 4}, {"Basalt Monolith", 3}};
    for (const auto& [name, untap_cost] : monoliths) {
        fixture f(deck, all);
        const int id = f.field(0, name);
        CHECK(tap_for_mana(f.b, 0, 0) && same_pool(f.pool(), pool_of(0, 0, 0, 0, 0, 3)));
        f.pool() = {};
        for (auto& player : f.b.players) player.hand.clear();   // no cleanup discards on the way
        advance_to(f.b, turn_step::end);
        advance_to(f.b, turn_step::main1);   // the opponent's turn
        advance_to(f.b, turn_step::end);
        advance_to(f.b, turn_step::main1);   // our next turn
        report(f.b.active_player == 0 && f.object(id)->tapped, name, "doesn't untap during the untap step");
        f.pool() = pool_of(0, 0, 0, 0, 0, untap_cost - 1);
        report(!activate_ability(f.b, 0, id, 1), name, "untap costs mana");
        f.pool().colorless = untap_cost;
        CHECK(activate_ability(f.b, 0, id, 1) && f.object(id)->tapped);
        CHECK(pass_pair(f.b));
        report(!f.object(id)->tapped, name, "untaps itself");
        CHECK(tap_for_mana(f.b, 0, 0) && f.pool().colorless == 3);
    }
}

void test_mox_opal_and_legend_rule(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int opal = f.field(0, "Mox Opal");
        f.field(0, "Sol Ring");
        CHECK(!activate_mana_ability(f.b, 0, opal, 1, 0));   // two artifacts
        f.field(1, "Mind Stone");                             // the opponent's don't count
        CHECK(!activate_mana_ability(f.b, 0, opal, 1, 0));
        f.field(0, "Mind Stone");
        for (int option = 0; option < 5; ++option) {
            f.pool() = {};
            f.object(opal)->tapped = false;
            CHECK(activate_mana_ability(f.b, 0, opal, 1, option) && f.pool().total() == 1 && f.pool().colorless == 0);
        }
    }
    // A second Mox Opal triggers the legend rule: its controller keeps one.
    for (int keep = 0; keep < 2; ++keep) {
        fixture f(deck, all);
        const int first = f.field(0, "Mox Opal");
        CHECK(cast_and_resolve(f.b, 0, f.hand(0, "Mox Opal")));
        const auto choice = event_choice_for(f.b, 0);
        report(choice && choice->kind == event_choice_kind::legend_rule && choice->options.size() == 2 &&
               current_decision(f.b).kind == decision_kind::game_event && priority_player(f.b) == -1,
               "Mox Opal", "legend rule asks which to keep");
        if (!choice) continue;
        const int kept = choice->options[static_cast<std::size_t>(keep)].source_id;
        CHECK(!choose_game_event(f.b, 1, choice->id, keep));
        CHECK(choose_game_event(f.b, 0, choice->id, keep));
        const auto& field = f.b.players[0].battlefield;
        report(field.size() == 1 && field.front().id == kept && f.b.players[0].graveyard.back().source->card_name ==
               "Mox Opal" && priority_player(f.b) == 0, "Mox Opal", "the other goes to the graveyard");
        CHECK((kept == first) == (keep == 0));
    }
    {
        // Each player may control one: the rule looks at one controller at a time.
        fixture f(deck, all);
        f.field(1, "Mox Opal");
        CHECK(cast_and_resolve(f.b, 0, f.hand(0, "Mox Opal")));
        CHECK(!event_choice_for(f.b, 0) && f.b.players[0].battlefield.size() == 1 && priority_player(f.b) == 0);
    }
}

void test_variable_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int cradle = f.field(0, "Gaea's Cradle");
        CHECK(activate_mana_ability(f.b, 0, cradle, 1, 0) && f.pool().total() == 0);   // no creatures
        f.object(cradle)->tapped = false;
        for (int i = 0; i < 3; ++i) f.field(0, "Grizzly Bear");
        f.field(1, "Grizzly Bear");
        CHECK(activate_mana_ability(f.b, 0, cradle, 1, 0) && same_pool(f.pool(), pool_of(0, 0, 0, 0, 3, 0)));
    }
    {
        fixture f(deck, all);
        const int academy = f.field(0, "Tolarian Academy");
        f.field(0, "Sol Ring");
        f.field(0, "Mox Pearl");
        f.field(0, "Grizzly Bear");
        f.field(1, "Mind Stone");
        CHECK(activate_mana_ability(f.b, 0, academy, 1, 0) && same_pool(f.pool(), pool_of(0, 2, 0, 0, 0, 0)));
    }
}

void test_mishras_workshop(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int workshop = f.field(0, "Mishra's Workshop");
    CHECK(!tap_for_mana(f.b, 0, 0));
    CHECK(activate_mana_ability(f.b, 0, workshop, 1, 0));
    CHECK(f.pool().total() == 0 && f.b.players[0].restricted_mana.size() == 1);
    CHECK(!play_card(f.b, 0, f.hand(0, "Night's Whisper")));   // not an artifact spell
    CHECK(!activate_ability(f.b, 0, f.field(0, "Mind Stone"), 1));   // not a spell at all
    CHECK(play_card(f.b, 0, f.hand(0, "Grim Monolith")));            // {2}
    const auto& left = f.b.players[0].restricted_mana;
    CHECK(left.size() == 1 && left.front().mana.colorless == 1 && f.pool().total() == 0);
    resolve_pending(f.b);
    advance_to(f.b, turn_step::begin_combat);
    CHECK(f.b.players[0].restricted_mana.empty());   // empties with the pool
    // Restricted mana is spent before ordinary mana.
    fixture g(deck, all);
    const int other = g.field(0, "Mishra's Workshop");
    CHECK(activate_mana_ability(g.b, 0, other, 1, 0));
    g.pool() = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(play_card(g.b, 0, g.hand(0, "Basalt Monolith")));   // {3}
    CHECK(g.pool().colorless == 2 && g.b.players[0].restricted_mana.empty());
}

void test_delighted_halfling(const std::vector<card>& deck, const std::vector<card>& all) {
    card legendary_bear = find_card(all, "Grizzly Bear");   // a stand-in legendary spell, {1}{G}
    legendary_bear.card_name = "Legendary Bear";
    legendary_bear.supertypes.push_back(card_supertype::legendary);
    {
        fixture f(deck, all);
        const int halfling = f.field(0, "Delighted Halfling");
        const card printed = f.get("Delighted Halfling");
        CHECK(printed.power == 1 && printed.toughness == 2);
        CHECK(tap_for_mana(f.b, 0, 0) && same_pool(f.pool(), pool_of(0, 0, 0, 0, 0, 1)));
        f.object(halfling)->tapped = false;
        CHECK(activate_mana_ability(f.b, 0, halfling, 1, 4));   // green, for legendary spells
        CHECK(f.b.players[0].restricted_mana.size() == 1);
        CHECK(!play_card(f.b, 0, f.hand(0, "Grizzly Bear")));   // not legendary
        CHECK(play_card(f.b, 0, put_in_hand(f.b, 0, legendary_bear)));
        CHECK(!f.b.priority.stack.empty());
        if (f.b.priority.stack.empty()) return;
        CHECK(f.b.priority.stack.back().uncounterable && f.pool().total() == 0);
        // The opponent's Counterspell resolves, but the spell can't be countered.
        const int spell = f.b.priority.stack.back().id;
        CHECK(pass_priority(f.b, 0));
        f.pool(1) = pool_of(0, 2, 0, 0, 0, 0);
        target the_spell;
        the_spell.stack_id = spell;
        CHECK(play_card(f.b, 1, f.hand(1, "Counterspell"), {the_spell}));
        resolve_pending(f.b);
        const auto& field = f.b.players[0].battlefield;
        CHECK(std::any_of(field.begin(), field.end(), [](const permanent& p) {
            return p.source->card_name == "Legendary Bear";
        }));
    }
    {
        // Paid without the Halfling's mana, the same spell can be countered.
        fixture f(deck, all);
        f.pool() = pool_of(0, 0, 0, 0, 1, 1);
        CHECK(play_card(f.b, 0, put_in_hand(f.b, 0, legendary_bear)));
        CHECK(!f.b.priority.stack.empty() && !f.b.priority.stack.back().uncounterable);
    }
}

void test_any_color_artifacts(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* colors = "WUBRG";
    for (int option = 0; option < 5; ++option) {
        {
            fixture f(deck, all);
            const int mox = f.field(0, "Gleemox");
            CHECK(activate_mana_ability(f.b, 0, mox, 1, option) && f.pool().total() == 1 && f.object(mox)->tapped);
        }
        {
            fixture f(deck, all);
            const int diamond = f.field(0, "Lion's Eye Diamond");
            f.object(diamond)->tapped = true;   // the cost doesn't tap it
            const auto hand = f.b.players[0].hand.size();
            const auto graveyard = f.b.players[0].graveyard.size();
            CHECK(hand > 0);
            CHECK(activate_mana_ability(f.b, 0, diamond, 1, option));
            report(f.b.players[0].hand.empty() && f.b.players[0].graveyard.size() == graveyard + hand + 1 &&
                   !f.object(diamond), "Lion's Eye Diamond", "discard hand and sacrifice");
            report(f.pool().total() == 3 && (colors[option] != 'B' || f.pool().black == 3),
                   "Lion's Eye Diamond", "three of one color");
        }
        {
            fixture f(deck, all);
            const int star = f.field(0, "Chromatic Star");
            CHECK(!activate_mana_ability(f.b, 0, star, 1, option));   // costs {1}
            f.pool() = pool_of(0, 0, 0, 0, 0, 1);
            const auto hand = f.b.players[0].hand.size();
            CHECK(activate_mana_ability(f.b, 0, star, 1, option));
            report(f.pool().total() == 1 && f.pool().colorless == 0 && !f.object(star), "Chromatic Star",
                   "one mana of the chosen color");
            // The trigger waits, so the mana can still pay for a sorcery-speed spell; passing puts it on
            // the stack first.
            CHECK(f.b.priority.stack.empty() && f.b.priority.pending.size() == 1 && priority_player(f.b) == 0);
            CHECK(pass_priority(f.b, 0) && f.b.priority.stack.size() == 1 && priority_player(f.b) == 0);
            CHECK(pass_pair(f.b));
            report(f.b.players[0].hand.size() == hand + 1, "Chromatic Star", "draws when put into a graveyard");
        }
    }
    {
        // Any route to the graveyard draws, including being destroyed.
        fixture f(deck, all);
        const int star = f.field(0, "Chromatic Star");
        const auto hand = f.b.players[0].hand.size();
        f.pool() = pool_of(1, 0, 1, 0, 0, 1);
        CHECK(play_card(f.b, 0, f.hand(0, "Vindicate"), {creature_at(f.b, 0, star)}));
        resolve_pending(f.b);
        CHECK(!f.object(star) && f.b.players[0].hand.size() == hand + 1);   // Vindicate left; the draw replaced it
    }
}
}

void run_cube_stage1b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: choices in costs, restricted and variable mana\n";
    test_dismember(deck, all);
    test_sunken_ruins(deck, all);
    test_manamorphose(deck, all);
    test_cabal_ritual(deck, all);
    test_mind_twist(deck, all);
    test_triomes(deck, all);
    test_monoliths(deck, all);
    test_mox_opal_and_legend_rule(deck, all);
    test_variable_mana(deck, all);
    test_mishras_workshop(deck, all);
    test_delighted_halfling(deck, all);
    test_any_color_artifacts(deck, all);
}
