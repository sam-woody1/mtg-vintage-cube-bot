// Behaviour tests for the Stage 7 part 4 (lane L) cube cards: spell-count triggers (Cosmogrand
// Zenith, Cori-Steel Cutter, Sage of the Skies, Thor, God of Thunder, Stormchaser's Talent) and
// planeswalkers with emblems (Professor Dellian Fel, Chandra, Torch of Defiance, Wrenn and Six,
// Dack Fayden, Jace, the Mind Sculptor, Elspeth, Storm Slayer, Liliana of the Veil).
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7o_cards_with_tests = {
    "Cosmogrand Zenith", "Cori-Steel Cutter", "Thor, God of Thunder", "Professor Dellian Fel",
    "Chandra, Torch of Defiance", "Wrenn and Six", "Dack Fayden", "Jace, the Mind Sculptor",
    "Elspeth, Storm Slayer", "Sage of the Skies", "Liliana of the Veil", "Stormchaser's Talent"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}
target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

const mana_pool red = pool_of(0, 0, 0, 1, 0, 0);

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int who) const { return b.players[who].life; }
    int walker(const std::string& name, int loyalty) {
        const int id = field(0, name);
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        return id;
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    bool activate(int source, int index, std::vector<target> targets = {}, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, 0);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{source, index, std::move(targets), {}}});
    }
    bool place(std::vector<target> targets, std::vector<int> modes = {}) {
        return apply_game_action(b, {0, trigger_action{0, std::move(targets), {}, std::move(modes)}});
    }
    bool answer(int who, bool yes) {
        const auto view = optional_choice_for(b, who);
        return view && apply_game_action(b, {who, optional_action{view->request_id, yes}});
    }
    // Lightning Bolt from player 0's hand at this target; left on the stack.
    bool bolt(target where) { return start(0, "Lightning Bolt", red, {where}) > 0; }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int tokens(int who, const std::string& name) const {
        const auto& field = b.players[who].battlefield;
        return static_cast<int>(std::count_if(field.begin(), field.end(), [&](const permanent& each) {
            return each.source->token && each.source->card_name == name;
        }));
    }
    bool has(int id, keyword ability) const {
        const permanent* object = find_permanent(b, id);
        return object && current_has_keyword(b, *object, ability);
    }
    int power(int id) const { return current_power(b, *find_permanent(b, id)); }
    int toughness(int id) const { return current_toughness(b, *find_permanent(b, id)); }
    // `who` picks these cards for the hand choice they face.
    bool pick(int who, std::vector<int> ids) {
        const auto view = hand_choice_for(b, who);
        return view && apply_game_action(b, {who, hand_choice_action{view->request_id, std::move(ids)}});
    }
};

void test_spell_count_creatures(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        const char* name = "Cosmogrand Zenith";
        for (const int mode : {1, 2}) {
            fixture f(deck, all);
            f.b.players[1].battlefield.clear();
            const int zenith = f.field(0, name);
            const int bear = f.field(0, "Grizzly Bear");
            const int theirs = f.field(1, "Grizzly Bear");
            report(f.bolt(player(1)) && f.b.priority.pending.empty(), name, "the first spell doesn't trigger it");
            resolve_pending(f.b);
            report(f.bolt(player(1)) && trigger_choice_player(f.b) == 0 && !f.place({}) && !f.place({}, {1, 2}), name,
                   "the second spell triggers it, and one mode must be chosen");
            report(f.place({}, {mode}), name, "one mode");
            resolve_pending(f.b);
            if (mode == 1) {
                const int soldier = f.first(0, "Human Soldier");
                report(f.tokens(0, "Human Soldier") == 2 && f.counters(zenith, "+1/+1") == 0, name,
                       "two Human Soldier tokens, no counters");
                const permanent* token = find_permanent(f.b, soldier);
                report(token && token->source->has_subtype("Human") && token->source->has_subtype("Soldier") &&
                           f.power(soldier) == 1 && f.toughness(soldier) == 1 && printed_colors(token->source) == color_bit(card_color::white),
                       name, "1/1 white Human Soldiers");
            } else {
                report(f.counters(zenith, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 1 &&
                           f.counters(theirs, "+1/+1") == 0 && f.tokens(0, "Human Soldier") == 0,
                       name, "a +1/+1 counter on each creature you control, no tokens");
            }
            report(f.life(1) == 14, name, "both spells resolved");
            report(f.bolt(player(1)) && f.b.priority.pending.empty(), name, "the third spell doesn't trigger it");
        }
        {   // An opponent's spells don't count.
            fixture f(deck, all);
            f.field(1, name);
            report(f.bolt(player(1)), name, "an opponent's first spell");
            resolve_pending(f.b);
            report(f.bolt(player(1)) && f.b.priority.pending.empty(), name, "only its controller's spells");
        }
    }
    {
        const char* name = "Cori-Steel Cutter";
        fixture f(deck, all);
        const int cutter = f.field(0, name);
        report(f.bolt(player(1)) && f.b.priority.pending.empty(), name, "the first spell doesn't trigger it");
        resolve_pending(f.b);
        report(f.bolt(player(1)), name, "the second spell");
        resolve_pending(f.b);
        const int monk = f.first(0, "Monk");
        report(f.tokens(0, "Monk") == 1 && optional_choice_player(f.b) == 0, name, "a Monk token, then you may attach");
        report(f.has(monk, keyword::prowess) && f.power(monk) == 1 && !f.has(monk, keyword::haste), name,
               "a 1/1 with prowess");
        report(f.answer(0, true) && find_permanent(f.b, cutter)->attached_to == monk, name, "attached to the token");
        report(f.power(monk) == 2 && f.toughness(monk) == 2 && f.has(monk, keyword::trample) &&
                   f.has(monk, keyword::haste),
               name, "equipped creature gets +1/+1 and has trample and haste");
        resolve_pending(f.b);
        // Equip {1}{R}, as a sorcery.
        const int bear = f.field(0, "Grizzly Bear");
        report(!f.activate(cutter, 1, {at(bear)}, pool_of(0, 0, 0, 1, 0, 0)), name, "equip costs {1}{R}");
        report(f.activate(cutter, 1, {at(bear)}, pool_of(0, 0, 0, 1, 0, 1)), name, "equip");
        resolve_pending(f.b);
        report(find_permanent(f.b, cutter)->attached_to == bear && f.power(bear) == 3 && f.toughness(bear) == 3 &&
                   f.has(bear, keyword::trample) && f.has(bear, keyword::haste) && f.power(monk) == 1 &&
                   !f.has(monk, keyword::haste),
               name, "moved to the Bear");
    }
    {
        const char* name = "Cori-Steel Cutter";
        fixture f(deck, all);
        const int cutter = f.field(0, name);
        report(f.bolt(player(1)), name, "first");
        resolve_pending(f.b);
        report(f.bolt(player(1)), name, "second");
        resolve_pending(f.b);
        report(f.answer(0, false) && find_permanent(f.b, cutter)->attached_to == 0 && f.tokens(0, "Monk") == 1, name,
               "you may leave it unattached");
    }
    {
        const char* name = "Sage of the Skies";
        const mana_pool cost = pool_of(1, 0, 0, 0, 0, 2);
        {
            fixture f(deck, all);
            report(f.cast(name, cost) && f.count(0, name) == 1 && f.tokens(0, name) == 0, name,
                   "the first spell of the turn isn't copied");
        }
        fixture f(deck, all);
        report(f.bolt(player(1)), name, "another spell first");
        resolve_pending(f.b);
        report(f.cast(name, cost), name, "cast");
        report(f.count(0, name) == 2 && f.tokens(0, name) == 1, name, "the copy becomes a token");
        bool keywords = true;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == name)
                keywords = keywords && f.has(each.id, keyword::flying) && f.has(each.id, keyword::lifelink) &&
                           f.power(each.id) == 2 && f.toughness(each.id) == 3;
        report(keywords, name, "both are 2/3 with flying and lifelink");
    }
    {
        const char* name = "Thor, God of Thunder";
        fixture f(deck, all);
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        report(f.cast(name, pool_of(0, 0, 0, 2, 0, 3)) && trigger_choice_player(f.b) == 0, name,
               "its enters trigger wants a target");
        const int thor = f.first(0, name);
        report(f.has(thor, keyword::flying), name, "flying");
        report(!f.place({in_graveyard(bear)}), name, "not a creature card");
        report(f.place({in_graveyard(bolt)}), name, "an instant card from your graveyard");
        resolve_pending(f.b);
        const int exiled = f.in_zone(f.b.exile, "Lightning Bolt");
        report(exiled != 0 && f.b.cast_permissions.size() == 1 &&
                   f.b.cast_permissions.front().terms.until_end_of_turn_of == 0 && f.b.cast_permissions.front().terms.lands,
               name, "exiled; you may play it until the end of your next turn");
        f.b.players[0].mana = red;
        report(apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {player(1)}, std::nullopt, {}}}), name,
               "cast it from exile");
        report(trigger_choice_player(f.b) == 0 && f.place({player(1)}), name, "a noncreature spell triggers Thor");
        report(pass_pair(f.b) && f.life(1) == 19, name, "damage equal to that spell's mana value");
        resolve_pending(f.b);
        report(f.life(1) == 16, name, "then the Bolt");
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.b.priority.pending.empty() && f.life(1) == 16, name,
               "a creature spell doesn't trigger it");
        report(f.start(0, "Night's Whisper", pool_of(0, 0, 1, 0, 0, 1)) > 0 && f.place({at(thor)}), name,
               "mana value 2, at any target");
        report(pass_pair(f.b) && find_permanent(f.b, thor)->damage_marked == 2, name, "2 damage to Thor himself");
    }
    {
        const char* name = "Stormchaser's Talent";
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0)), name, "cast");
        const int talent = f.first(0, name);
        const int otter = f.first(0, "Otter");
        const permanent* token = find_permanent(f.b, otter);
        report(f.tokens(0, "Otter") == 1 && token && f.power(otter) == 1 && f.toughness(otter) == 1 &&
                   f.has(otter, keyword::prowess) && printed_colors(token->source) == (color_bit(card_color::blue) | color_bit(card_color::red)),
               name, "a 1/1 blue and red Otter with prowess as it enters");
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        report(!f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 5)), name, "level 3 only after level 2");
        report(!f.activate(talent, 2, {}, pool_of(0, 1, 0, 0, 0, 2)), name, "level 2 costs {3}{U}");
        report(f.activate(talent, 2, {}, pool_of(0, 1, 0, 0, 0, 3)), name, "level 2");
        report(pass_pair(f.b) && find_permanent(f.b, talent)->class_level == 2 && trigger_choice_player(f.b) == 0, name,
               "becoming level 2 triggers");
        report(!f.place({in_graveyard(bear)}) && f.place({in_graveyard(bolt)}), name,
               "target instant or sorcery card in your graveyard");
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, "Lightning Bolt") != 0, name, "returned to your hand");
        report(f.bolt(player(1)) && f.b.priority.pending.empty(), name, "no Otters from spells before level 3");
        resolve_pending(f.b);
        report(!f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 4)), name, "level 3 costs {5}{U}");
        report(f.tokens(0, "Otter") == 1 && f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 5)), name, "level 3");
        resolve_pending(f.b);
        report(find_permanent(f.b, talent)->class_level == 3, name, "it is level 3");
        report(f.bolt(player(1)), name, "an instant spell");
        resolve_pending(f.b);
        report(f.tokens(0, "Otter") == 2, name, "an Otter for an instant or sorcery spell");
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.tokens(0, "Otter") == 2, name,
               "none for a creature spell");
    }
}

void test_red_walkers(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        const char* name = "Chandra, Torch of Defiance";
        {   // +1: exile the top card; cast it...
            fixture f(deck, all);
            const int chandra = f.walker(name, 4);
            put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
            report(f.activate(chandra, 1, {}, red) && f.loyalty(chandra) == 5 && pass_pair(f.b), name, "+1");
            const int bolt = f.in_zone(f.b.exile, "Lightning Bolt");
            const auto view = optional_choice_for(f.b, 0);
            report(bolt != 0 && view && view->cast_object_id == bolt, name, "you may cast the exiled card");
            report(apply_game_action(f.b, {0, permitted_cast_action{bolt, 0, {player(1)}, std::nullopt, {}}}), name,
                   "cast it as the ability resolves");
            report(f.life(1) == 20 && f.b.priority.stack.size() == 1, name, "no damage from Chandra");
            resolve_pending(f.b);
            report(f.life(1) == 17, name, "the Bolt resolves");
        }
        {   // ... or don't.
            fixture f(deck, all);
            const int chandra = f.walker(name, 4);
            put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
            report(f.activate(chandra, 1, {}, red) && pass_pair(f.b) && f.answer(0, false), name, "declined");
            report(f.life(1) == 18 && f.life(0) == 20 && f.in_zone(f.b.exile, "Lightning Bolt") != 0, name,
                   "2 damage to each opponent; the card stays exiled");
        }
        {   // +1: Add {R}{R}.
            fixture f(deck, all);
            const int chandra = f.walker(name, 4);
            report(f.activate(chandra, 2) && f.loyalty(chandra) == 5 && f.b.priority.stack.size() == 1, name,
                   "the mana ability uses the stack");
            resolve_pending(f.b);
            report(f.b.players[0].mana.red == 2 && f.b.players[0].mana.total() == 2, name, "{R}{R}");
        }
        {   // −3: 4 damage to target creature.
            fixture f(deck, all);
            const int chandra = f.walker(name, 4);
            const int charger = f.field(1, "Tusked Charger");
            report(!f.activate(chandra, 3, {player(1)}) && f.activate(chandra, 3, {at(charger)}), name, "−3 at a creature");
            resolve_pending(f.b);
            report(!find_permanent(f.b, charger) && f.loyalty(chandra) == 1, name, "4 damage kills a 5/4");
        }
        {   // −7: the emblem.
            fixture f(deck, all);
            const int chandra = f.walker(name, 7);
            report(f.activate(chandra, 4), name, "−7");
            resolve_pending(f.b);
            report(f.b.emblems.size() == 1 && !find_permanent(f.b, chandra), name, "an emblem; Chandra is gone");
            report(f.bolt(player(1)) && trigger_choice_player(f.b) == 0 && f.place({player(1)}), name,
                   "a spell you cast triggers it");
            resolve_pending(f.b);
            report(f.life(1) == 12, name, "5 damage, and the Bolt's 3");
        }
    }
    {
        const char* name = "Wrenn and Six";
        {
            fixture f(deck, all);
            const int wrenn = f.walker(name, 3);
            const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
            const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
            const std::size_t hand = f.b.players[0].hand.size();
            report(!f.activate(wrenn, 1, {in_graveyard(bear)}), name, "not a creature card");
            report(f.activate(wrenn, 1, {in_graveyard(forest)}), name, "+1 at a land card");
            resolve_pending(f.b);
            report(f.b.players[0].hand.size() == hand + 1 && f.in_zone(f.b.players[0].hand, "Forest") != 0 &&
                       f.loyalty(wrenn) == 4,
                   name, "the land returns to your hand");
        }
        {
            fixture f(deck, all);
            const int wrenn = f.walker(name, 3);
            report(f.activate(wrenn, 1, {target{}}) || f.activate(wrenn, 1), name, "+1 with no target");
            resolve_pending(f.b);
            report(f.loyalty(wrenn) == 4, name, "up to one");
        }
        {
            fixture f(deck, all);
            const int wrenn = f.walker(name, 3);
            report(f.activate(wrenn, 2, {player(1)}), name, "−1");
            resolve_pending(f.b);
            report(f.life(1) == 19 && f.loyalty(wrenn) == 2, name, "1 damage to any target");
        }
        {
            fixture f(deck, all);
            const int wrenn = f.walker(name, 7);
            const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
            const auto hand = set_hand(f.b, 0, {f.get("Forest"), f.get("Grizzly Bear")});
            report(f.activate(wrenn, 3), name, "−7");
            resolve_pending(f.b);
            report(f.b.players[0].graveyard_retrace && !find_permanent(f.b, wrenn), name, "the emblem");
            cost_choice land, creature;
            land.discard_ids = {hand[0]};
            creature.discard_ids = {hand[1]};
            f.b.players[0].mana = pool_of(0, 0, 0, 2, 0, 0);
            report(!apply_game_action(f.b, {0, graveyard_cast_action{bolt, {player(1)}, std::nullopt, creature}}) &&
                       !apply_game_action(f.b, {0, graveyard_cast_action{bolt, {player(1)}, std::nullopt, {}}}),
                   name, "retrace needs a land card discarded");
            report(apply_game_action(f.b, {0, graveyard_cast_action{bolt, {player(1)}, std::nullopt, land}}), name,
                   "cast from the graveyard");
            resolve_pending(f.b);
            report(f.life(1) == 17 && f.in_zone(f.b.players[0].graveyard, "Lightning Bolt") != 0 &&
                       f.in_zone(f.b.players[0].graveyard, "Forest") != 0 && f.b.players[0].hand.size() == 1,
                   name, "it resolves and returns to the graveyard, ready to be cast again");
        }
    }
    {
        const char* name = "Dack Fayden";
        {
            fixture f(deck, all);
            const int dack = f.walker(name, 3);
            const auto hand = set_hand(f.b, 1, {f.get("Forest"), f.get("Grizzly Bear"), f.get("Mountain")});
            report(f.activate(dack, 1, {player(1)}) && pass_pair(f.b), name, "+1 at a player");
            report(f.b.players[1].hand.size() == 5 && hand_choice_player(f.b) == 1, name, "they draw two, then discard");
            report(f.pick(1, {hand[0], hand[1]}), name, "two cards of their choice");
            report(f.b.players[1].hand.size() == 3 && f.in_zone(f.b.players[1].graveyard, "Forest") != 0 &&
                       f.in_zone(f.b.players[1].graveyard, "Grizzly Bear") != 0 && f.loyalty(dack) == 4,
                   name, "discarded");
        }
        {
            fixture f(deck, all);
            const int dack = f.walker(name, 3);
            const int mox = f.field(1, "Mox Pearl");
            const int bear = f.field(1, "Grizzly Bear");
            report(!f.activate(dack, 2, {at(bear)}) && f.activate(dack, 2, {at(mox)}), name, "−2 at an artifact");
            resolve_pending(f.b);
            report(find_permanent(f.b, mox)->controller == 0 && f.index_of(0, mox) >= 0 && f.loyalty(dack) == 1, name,
                   "you control it");
            f.next_upkeep_of(1);
            report(find_permanent(f.b, mox) && find_permanent(f.b, mox)->controller == 0, name, "for good");
        }
        {
            fixture f(deck, all);
            const int dack = f.walker(name, 6);
            report(f.activate(dack, 3), name, "−6");
            resolve_pending(f.b);
            report(f.b.emblems.size() == 1 && !find_permanent(f.b, dack), name, "the emblem; Dack is gone");
            const int charger = f.field(1, "Tusked Charger");
            report(f.bolt(at(charger)) && f.b.priority.stack.size() == 2 && pass_pair(f.b), name,
                   "a spell that targets a permanent triggers it");
            report(find_permanent(f.b, charger)->controller == 0, name, "gain control of that permanent");
            resolve_pending(f.b);
            report(find_permanent(f.b, charger) && find_permanent(f.b, charger)->damage_marked == 3, name,
                   "then the spell resolves");
            report(f.bolt(player(1)) && f.b.priority.stack.size() == 1, name, "a spell at a player doesn't");
        }
    }
}

void test_other_walkers(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        const char* name = "Professor Dellian Fel";
        {
            fixture f(deck, all);
            const int fel = f.walker(name, 5);
            report(f.activate(fel, 1), name, "+2");
            resolve_pending(f.b);
            report(f.life(0) == 23 && f.loyalty(fel) == 7, name, "you gain 3 life");
        }
        {
            fixture f(deck, all);
            const int fel = f.walker(name, 5);
            const std::size_t hand = f.b.players[0].hand.size();
            report(f.activate(fel, 2), name, "0");
            resolve_pending(f.b);
            report(f.b.players[0].hand.size() == hand + 1 && f.life(0) == 19 && f.loyalty(fel) == 5, name,
                   "draw a card and lose 1 life");
        }
        {
            fixture f(deck, all);
            const int fel = f.walker(name, 5);
            const int charger = f.field(1, "Tusked Charger");
            report(f.activate(fel, 3, {at(charger)}), name, "−3");
            resolve_pending(f.b);
            report(!find_permanent(f.b, charger) && f.loyalty(fel) == 2, name, "destroy target creature");
        }
        {
            fixture f(deck, all);
            const int fel = f.walker(name, 7);
            report(f.activate(fel, 4), name, "−6");
            resolve_pending(f.b);
            report(f.b.emblems.size() == 1 && f.loyalty(fel) == 1, name, "the emblem");
            report(!f.activate(fel, 1), name, "one loyalty ability a turn");
            report(f.cast("Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) && trigger_choice_player(f.b) == 0, name,
                   "gaining life triggers it");
            report(!f.place({player(0)}) && f.place({player(1)}), name, "target opponent");
            resolve_pending(f.b);
            report(f.life(0) == 23 && f.life(1) == 17, name, "they lose that much life");
        }
    }
    {
        const char* name = "Jace, the Mind Sculptor";
        for (const bool bottom : {true, false}) {
            fixture f(deck, all);
            const int jace = f.walker(name, 3);
            auto& library = f.b.players[1].library;
            const int top = library.back().id;
            report(f.activate(jace, 1, {player(1)}) && pass_pair(f.b) && optional_choice_player(f.b) == 0, name,
                   "+2: look, then you may");
            const auto& seen = f.b.players[1].library_seen_by[0];
            report(std::find(seen.begin(), seen.end(), top) != seen.end(), name, "you have seen the card");
            report(f.answer(0, bottom) && (bottom ? library.front().id : library.back().id) == top &&
                       f.loyalty(jace) == 5,
                   name, bottom ? "on the bottom" : "left on top");
        }
        {
            fixture f(deck, all);
            const int jace = f.walker(name, 3);
            const auto hand = set_hand(f.b, 0, {f.get("Forest"), f.get("Grizzly Bear")});
            // The physical cards: a card put into the library is a new object (rule 400.7).
            const int first = f.b.players[0].hand[0].identity.id, second = f.b.players[0].hand[1].identity.id;
            const std::size_t size = f.b.players[0].library.size();
            report(f.activate(jace, 2) && pass_pair(f.b), name, "0");
            report(f.b.players[0].hand.size() == 5 && hand_choice_player(f.b) == 0, name, "draw three, then choose two");
            report(f.pick(0, {hand[0], hand[1]}), name, "two cards from your hand");
            const auto& library = f.b.players[0].library;
            const int a = library.back().identity.id, b = library[library.size() - 2].identity.id;
            report(f.b.players[0].hand.size() == 3 && library.size() == size - 1 &&
                       ((a == first && b == second) || (a == second && b == first)) && f.loyalty(jace) == 3,
                   name, "on top of your library");
        }
        {
            fixture f(deck, all);
            const int jace = f.walker(name, 3);
            const int charger = f.field(1, "Tusked Charger");
            report(f.activate(jace, 3, {at(charger)}), name, "−1");
            resolve_pending(f.b);
            report(!find_permanent(f.b, charger) && f.in_zone(f.b.players[1].hand, "Tusked Charger") != 0 &&
                       f.loyalty(jace) == 2,
                   name, "return target creature to its owner's hand");
        }
        {
            fixture f(deck, all);
            const int jace = f.walker(name, 12);
            set_hand(f.b, 1, {f.get("Forest"), f.get("Grizzly Bear"), f.get("Mountain")});
            const std::size_t size = f.b.players[1].library.size(), exiled = f.b.exile.size();
            report(f.activate(jace, 4, {player(1)}), name, "−12");
            resolve_pending(f.b);
            report(f.b.exile.size() == exiled + size && f.b.players[1].library.size() == 3 &&
                       f.b.players[1].hand.empty() && !find_permanent(f.b, jace),
                   name, "their library is exiled and their hand becomes their library");
        }
    }
    {
        const char* name = "Elspeth, Storm Slayer";
        {
            fixture f(deck, all);
            const int elspeth = f.walker(name, 5);
            report(f.activate(elspeth, 1), name, "+1");
            resolve_pending(f.b);
            report(f.tokens(0, "White Soldier") == 2 && f.loyalty(elspeth) == 6, name, "twice that many Soldier tokens");
            report(f.tokens(1, "White Soldier") == 0 &&
                       engine_detail::create_tokens(f.b, 1, card_ref{f.get("White Soldier")}, 1).size() == 1,
                   name, "an opponent's tokens aren't doubled");
        }
        {
            fixture f(deck, all);
            f.b.players[1].battlefield.clear();
            const int elspeth = f.walker(name, 5);
            const int bear = f.field(0, "Grizzly Bear");
            const int theirs = f.field(1, "Grizzly Bear");
            report(f.activate(elspeth, 2), name, "0");
            resolve_pending(f.b);
            report(f.counters(bear, "+1/+1") == 1 && f.has(bear, keyword::flying) && f.counters(theirs, "+1/+1") == 0 &&
                       !f.has(theirs, keyword::flying) && f.loyalty(elspeth) == 5,
                   name, "a counter on each creature you control, and flying");
            const int late = f.field(0, "Grizzly Bear");
            report(!f.has(late, keyword::flying), name, "only those creatures");
            f.next_upkeep_of(1);
            report(f.has(bear, keyword::flying), name, "still flying on the opponent's turn");
            f.next_upkeep_of(0);
            report(!f.has(bear, keyword::flying) && f.counters(bear, "+1/+1") == 1, name, "until your next turn");
        }
        {
            fixture f(deck, all);
            const int elspeth = f.walker(name, 5);
            const int charger = f.field(1, "Tusked Charger");
            const int small = f.field(1, "Grizzly Bear");
            const int mine = f.field(0, "Tusked Charger");
            report(!f.activate(elspeth, 3, {at(small)}) && !f.activate(elspeth, 3, {at(mine)}), name,
                   "an opponent's creature with mana value 3 or greater");
            report(f.activate(elspeth, 3, {at(charger)}), name, "−3");
            resolve_pending(f.b);
            report(!find_permanent(f.b, charger) && f.loyalty(elspeth) == 2, name, "destroyed");
        }
    }
    {
        const char* name = "Liliana of the Veil";
        {
            fixture f(deck, all);
            const int liliana = f.walker(name, 3);
            const auto mine = set_hand(f.b, 0, {f.get("Forest"), f.get("Grizzly Bear")});
            const auto theirs = set_hand(f.b, 1, {f.get("Mountain"), f.get("Grizzly Bear")});
            report(f.activate(liliana, 1) && pass_pair(f.b) && hand_choice_player(f.b) == 0, name, "+1: you choose first");
            report(f.pick(0, {mine[1]}) && hand_choice_player(f.b) == 1 && f.pick(1, {theirs[0]}), name,
                   "then the opponent");
            report(f.b.players[0].hand.size() == 1 && f.b.players[1].hand.size() == 1 &&
                       f.in_zone(f.b.players[0].graveyard, "Grizzly Bear") != 0 &&
                       f.in_zone(f.b.players[1].graveyard, "Mountain") != 0 && f.loyalty(liliana) == 4,
                   name, "each player discards a card");
        }
        {
            fixture f(deck, all);
            f.b.players[1].battlefield.clear();
            const int liliana = f.walker(name, 3);
            const int bear = f.field(1, "Grizzly Bear");
            const int charger = f.field(1, "Tusked Charger");
            f.field(1, "Forest");
            report(f.activate(liliana, 2, {player(1)}) && pass_pair(f.b) && permanent_choice_player(f.b) == 1, name,
                   "−2: that player chooses");
            const auto view = permanent_choice_for(f.b, 1);
            report(view && view->options.size() == 2, name, "a creature");
            report(view && apply_game_action(f.b, {1, permanent_choice_action{view->request_id, {bear}}}), name,
                   "sacrifice");
            report(!find_permanent(f.b, bear) && find_permanent(f.b, charger) && f.loyalty(liliana) == 1, name,
                   "the creature they chose");
        }
        for (const bool first_pile : {true, false}) {
            fixture f(deck, all);
            f.b.players[1].battlefield.clear();
            const int liliana = f.walker(name, 6);
            const int bear = f.field(1, "Grizzly Bear");
            const int charger = f.field(1, "Tusked Charger");
            const int forest = f.field(1, "Forest");
            report(f.activate(liliana, 3, {player(1)}) && pass_pair(f.b) && permanent_choice_player(f.b) == 0, name,
                   "−6: you separate their permanents");
            const auto view = permanent_choice_for(f.b, 0);
            report(view && view->options.size() == 3 &&
                       apply_game_action(f.b, {0, permanent_choice_action{view->request_id, {charger, forest}}}),
                   name, "two piles");
            report(optional_choice_player(f.b) == 1 && f.answer(1, first_pile), name, "they choose a pile");
            report(!!find_permanent(f.b, bear) == first_pile && !!find_permanent(f.b, charger) != first_pile &&
                       !!find_permanent(f.b, forest) != first_pile,
                   name, "and sacrifice all permanents in it");
            report(f.in_zone(f.b.players[1].graveyard, first_pile ? "Tusked Charger" : "Grizzly Bear") != 0 &&
                       priority_player(f.b) == 0 && !find_permanent(f.b, liliana),
                   name, "they go to the graveyard");
        }
    }
}
}

void run_cube_stage7o_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "cube stage 7 part 4 (lane L): spell-count triggers, emblems and planeswalkers\n";
    test_spell_count_creatures(deck, all);
    test_red_walkers(deck, all);
    test_other_walkers(deck, all);
}
