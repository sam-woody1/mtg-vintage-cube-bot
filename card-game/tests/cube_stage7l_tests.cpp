// Behaviour tests for the Stage 7 part 4 (lane I) cube cards: the monarch, linked exile and blink.
// Palace Jailer, Emberwilde Captain, Okoye, Mighty and Adored, Aragorn, King of Gondor,
// Forth Eorlingas!, Skyclave Apparition, Leyline Binding, Displacer Kitten and Phelia, Exuberant
// Shepherd.
#include "continuous_effects.h"
#include "game_actions.h"
#include "monarch.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7l_cards_with_tests = {
    "Palace Jailer", "Emberwilde Captain", "Okoye, Mighty and Adored", "Aragorn, King of Gondor",
    "Forth Eorlingas!", "Skyclave Apparition", "Leyline Binding", "Displacer Kitten",
    "Phelia, Exuberant Shepherd"};

namespace {
constexpr color_mask blue = static_cast<color_mask>(card_color::blue);
constexpr color_mask red = static_cast<color_mask>(card_color::red);

target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword k) const { return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), k); }
    void to_attack(int who) {
        if (b.active_player != who || b.step > turn_step::declare_attackers) next_upkeep_of(who);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int who, const std::vector<int>& ids) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(who, id));
        return declare_attackers(b, indexes);
    }
    bool blocks(const std::vector<std::pair<int, int>>& pairs) {
        std::vector<block> chosen;
        for (const auto& [blocker, attacker] : pairs) chosen.push_back({index_of(1 - b.active_player, blocker), attacker});
        return declare_blockers(b, chosen);
    }
    bool can_block_it(int blocker, int attacker) const {
        Battle copy = b;
        std::vector<block> chosen{{index_of(1 - b.active_player, blocker), attacker}};
        return declare_blockers(copy, chosen);
    }
    // No blocks, then combat damage and the triggers it causes.
    void connect() {
        resolve_pending(b);
        pass_pair(b);
        CHECK(declare_blockers(b, {}));
        advance_to(b, turn_step::end_combat);
        resolve_pending(b);
    }
    // Player 0 casts a permanent spell, which resolves; its enters triggers wait to be placed.
    bool spell(const std::string& name, const mana_pool& pool) {
        return start(0, name, pool) != 0 && pass_pair(b);
    }
    // Puts every waiting trigger on the stack, with these targets where they fit and none where
    // they don't ({}: an "up to one" target left unchosen), and resolves them.
    bool aim(std::vector<target> targets) {
        if (targets.empty()) targets.push_back(target{});
        bool used = false;
        for (int i = 0; i < 8; ++i) {
            const int chooser = trigger_choice_player(b);
            if (chooser < 0) break;
            if (apply_game_action(b, {chooser, trigger_action{0, targets}})) used = true;
            else if (!apply_game_action(b, {chooser, trigger_action{0, {}}})) return false;
        }
        resolve_pending(b);
        return used;
    }
    // Whether the first waiting trigger may take this target (the game is left unchanged).
    bool may_target(int id) const {
        Battle copy = b;
        const int chooser = trigger_choice_player(copy);
        return chooser >= 0 && apply_game_action(copy, {chooser, trigger_action{0, {at(id)}}});
    }
    std::size_t waiting() const { return b.priority.pending.size() + b.priority.stack.size(); }
    int exiled(const std::string& name) const {
        return static_cast<int>(std::count_if(b.exile.begin(), b.exile.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    // Outside the game's own flow, so its triggers are handed out here.
    void destroy(int id) {
        engine_detail::move_battlefield_to_graveyard(b, {id});
        engine_detail::grant_priority(b, b.active_player);
    }
    void hand_of(int who, int cards) {
        b.players[who].hand.clear();
        for (int i = 0; i < cards; ++i) put_in_hand(b, who, get("Forest"));
    }
};

void test_palace_jailer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Palace Jailer";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int attacker = f.field(1, "Eternal Witness");
        const int mine = f.field(0, "Grizzly Bear");
        report(f.spell(name, pool_of(2, 0, 0, 0, 0, 2)), name, "costs {2}{W}{W}");
        report(f.b.priority.pending.size() == 2, name, "two enters triggers");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {}}}));
        report(!f.may_target(mine) && f.may_target(bear), name, "target creature an opponent controls");
        CHECK(f.aim({at(bear)}));
        const int jailer = f.first(0, name);
        report(f.b.monarch == 0, name, "you become the monarch");
        report(f.power(jailer) == 2 && f.toughness(jailer) == 2, name, "a 2/2");
        report(f.exiled("Grizzly Bear") == 1 && !find_permanent(f.b, bear), name, "exiles the creature");
        f.destroy(jailer);
        report(f.exiled("Grizzly Bear") == 1, name, "it stays exiled when the Jailer leaves");
        f.hand_of(0, 0);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == 1, name, "the monarch draws at their end step");
        f.to_attack(1);
        CHECK(f.attack(1, {attacker}));
        f.connect();
        report(f.b.monarch == 1, name, "combat damage to the monarch takes the title");
        report(f.exiled("Grizzly Bear") == 0 && f.count(1, "Grizzly Bear") == 1, name,
               "until an opponent becomes the monarch: the creature returns to its owner");
    }
    {   // You becoming the monarch again (another Jailer) frees nothing.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.spell(name, pool_of(2, 0, 0, 0, 0, 2)));
        CHECK(f.aim({at(bear)}));
        engine_detail::become_monarch(f.b, 0);
        report(f.exiled("Grizzly Bear") == 1 && f.b.monarch == 0, name, "you staying the monarch keeps it exiled");
    }
}

void test_emberwilde_captain(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emberwilde Captain";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast(name, pool_of(0, 0, 0, 1, 0, 3)), name, "costs {3}{R}");
        const int captain = f.first(0, name);
        report(f.b.monarch == 0 && f.power(captain) == 4 && f.toughness(captain) == 2, name,
               "a 4/2 that makes you the monarch");
        f.to_attack(1);
        f.hand_of(1, 4);
        CHECK(f.attack(1, {bear}));
        report(f.waiting() == 1, name, "an opponent attacks you while you're the monarch");
        resolve_pending(f.b);
        report(f.b.players[1].life == 16 && f.b.players[0].life == 20, name,
               "damage to that player equal to the cards in their hand");
    }
    {   // Not the monarch any more: no trigger.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast(name, pool_of(0, 0, 0, 1, 0, 3)));
        engine_detail::become_monarch(f.b, 1);
        f.to_attack(1);
        f.hand_of(1, 4);
        CHECK(f.attack(1, {bear}));
        report(f.waiting() == 0 && f.b.players[1].life == 20, name, "only while you're the monarch");
    }
    {   // You attacking isn't an opponent attacking you.
        fixture f(deck, all);
        const int captain = f.field(0, name);
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(0);
        f.hand_of(0, 3);
        CHECK(f.attack(0, {captain}));
        report(f.waiting() == 0, name, "your own attack doesn't trigger it");
    }
}

void test_okoye(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Okoye, Mighty and Adored";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(1, 0, 0, 0, 1, 2)) && f.b.monarch == 0, name, "{2}{G}{W}: you become the monarch");
        const int okoye = f.first(0, name);
        report(f.power(okoye) == 3 && f.toughness(okoye) == 3, name, "a 3/3");
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 1);
        advance_to(f.b, turn_step::begin_combat);
        report(f.b.priority.pending.size() == 1, name, "at the beginning of combat on your turn");
        CHECK(f.aim({at(bear)}));
        report(f.counters(bear, "+1/+1") == 1 && f.power(bear) == 3, name, "a +1/+1 counter on target creature");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(f.attack(0, {bear, other}));
        report(f.waiting() == 1, name, "that creature attacks the monarch");
        resolve_pending(f.b);
        report(f.has(bear, keyword::double_strike) && f.has(bear, keyword::trample), name,
               "it gains double strike and trample");
        report(!f.has(other, keyword::double_strike) && !f.has(other, keyword::trample), name, "only that creature");
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {}));
        advance_to(f.b, turn_step::end_combat);
        resolve_pending(f.b);
        report(f.b.players[1].life == 12, name, "3 twice and 2: double strike");
        report(f.b.monarch == 0, name, "and its damage takes the title back");
        f.hand_of(0, 0);
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        report(!f.has(bear, keyword::double_strike) && f.counters(bear, "+1/+1") == 1, name,
               "until end of turn; the counter stays");
    }
    {   // The defending player isn't the monarch: only the counter.
        fixture f(deck, all);
        f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 0);
        advance_to(f.b, turn_step::begin_combat);
        CHECK(f.aim({at(bear)}));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(f.attack(0, {bear}));
        report(f.waiting() == 0 && !f.has(bear, keyword::double_strike), name, "attacking a player who isn't the monarch");
    }
    {   // Not on the opponent's turn.
        fixture f(deck, all);
        f.next_upkeep_of(1);
        f.field(0, name);
        f.field(0, "Grizzly Bear");
        advance_to(f.b, turn_step::begin_combat);
        report(f.waiting() == 0, name, "only on your turn");
    }
}

void test_aragorn(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Aragorn, King of Gondor";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(1, 1, 0, 1, 0, 1)) && f.b.monarch == 0, name, "{1}{U}{R}{W}: you become the monarch");
        const int aragorn = f.first(0, name);
        report(f.power(aragorn) == 4 && f.toughness(aragorn) == 4 && f.has(aragorn, keyword::vigilance) &&
                   f.has(aragorn, keyword::lifelink), name, "a 4/4 with vigilance and lifelink");
        find_permanent(f.b, aragorn)->summoning_sick = false;
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {aragorn}));
        report(!find_permanent(f.b, aragorn)->tapped, name, "vigilance");
        CHECK(f.aim({at(a)}));
        pass_pair(f.b);
        report(!f.can_block_it(a, aragorn) && !f.can_block_it(b2, aragorn), name,
               "you're the monarch: creatures can't block this turn");
        CHECK(declare_blockers(f.b, {}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].life == 16 && f.b.players[0].life == 24, name, "lifelink");
    }
    {   // Not the monarch: only the target can't block.
        fixture f(deck, all);
        const int aragorn = f.field(0, name);
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 1);
        f.to_attack(0);
        CHECK(f.attack(0, {aragorn}));
        CHECK(f.aim({at(a)}));
        pass_pair(f.b);
        report(!f.can_block_it(a, aragorn) && f.can_block_it(b2, aragorn), name,
               "not the monarch: only the target creature can't block");
    }
    {   // Up to one target: none, and the monarch's part still happens.
        fixture f(deck, all);
        const int aragorn = f.field(0, name);
        const int a = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(0);
        CHECK(f.attack(0, {aragorn}));
        CHECK(f.aim({}));
        pass_pair(f.b);
        report(!f.can_block_it(a, aragorn), name, "no target chosen, creatures still can't block");
    }
    {
        fixture f(deck, all);
        const int aragorn = f.field(0, name);
        const int a = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {aragorn}));
        CHECK(f.aim({}));
        pass_pair(f.b);
        report(f.can_block_it(a, aragorn), name, "no target and no monarch: blocks as usual");
    }
}

void test_forth_eorlingas(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Forth Eorlingas!";
    const auto cast_x = [&](fixture& f, int x, const mana_pool& pool) {
        const int index = put_in_hand(f.b, 0, f.get(name));
        f.b.players[0].mana = pool;
        cost_choice choice;
        choice.x = x;
        if (!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, choice}})) return false;
        resolve_pending(f.b);
        return true;
    };
    {
        fixture f(deck, all);
        report(!cast_x(f, 3, pool_of(1, 0, 0, 1, 0, 2)), name, "X is paid for");
        f.b.players[0].hand.clear();
        report(cast_x(f, 3, pool_of(1, 0, 0, 1, 0, 3)), name, "{X}{R}{W}");
        report(f.count(0, "Human Knight") == 3, name, "creates X Human Knights");
        const int knight = f.first(0, "Human Knight");
        const permanent* token = find_permanent(f.b, knight);
        report(token && token->source->token && f.power(knight) == 2 && f.toughness(knight) == 2 &&
                   current_characteristics(f.b, *token).colors == red &&
                   current_has_subtype(f.b, *token, "Human") && current_has_subtype(f.b, *token, "Knight"),
               name, "2/2 red Human Knight tokens");
        report(f.has(knight, keyword::trample) && f.has(knight, keyword::haste), name, "with trample and haste");
        std::vector<int> knights;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Human Knight") knights.push_back(each.id);
        f.to_attack(0);
        report(f.b.turn_number == 1 && f.attack(0, knights), name, "haste: they attack the turn they arrive");
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {}));
        pass_pair(f.b);
        assign_default_damage(f.b);
        report(f.waiting() == 1 && f.b.monarch == -1, name, "one or more creatures deal combat damage: one trigger");
        resolve_pending(f.b);
        report(f.b.monarch == 0 && f.b.players[1].life == 14, name, "you become the monarch");
    }
    {   // X = 0: no tokens, but the rest of the turn still counts.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        report(cast_x(f, 0, pool_of(1, 0, 0, 1, 0, 0)) && f.count(0, "Human Knight") == 0, name, "X can be 0");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.connect();
        report(f.b.monarch == 0, name, "any creature you control dealing combat damage to a player");
    }
    {   // Only this turn.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(cast_x(f, 0, pool_of(1, 0, 0, 1, 0, 0)));
        f.next_upkeep_of(0);
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.connect();
        report(f.b.monarch == -1, name, "this turn only");
    }
}

void test_skyclave_apparition(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Skyclave Apparition";
    {
        fixture f(deck, all);
        const int witness = f.field(1, "Eternal Witness");   // mana value 3
        const int big = f.field(1, "Griselbrand");            // mana value 8
        const int land = f.field(1, "Mountain");
        const int mine = f.field(0, "Sol Ring");
        const int token = engine_detail::create_tokens(f.b, 1, card_ref{f.get("Squire")}, 1).front();
        report(f.spell(name, pool_of(2, 0, 0, 0, 0, 1)), name, "costs {1}{W}{W}");
        const int apparition = f.first(0, name);
        report(f.power(apparition) == 2 && f.toughness(apparition) == 2, name, "a 2/2");
        report(!f.may_target(big), name, "mana value 4 or less");
        report(!f.may_target(land), name, "nonland");
        report(!f.may_target(mine), name, "a permanent you don't control");
        report(!f.may_target(token), name, "nontoken");
        CHECK(f.aim({at(witness)}));
        report(f.exiled("Eternal Witness") == 1, name, "exiles it");
        f.destroy(apparition);
        resolve_pending(f.b);
        const int illusion = f.first(1, "Illusion");
        const permanent* object = find_permanent(f.b, illusion);
        report(object && f.count(0, "Illusion") == 0, name, "the exiled card's owner creates a token");
        report(object && f.power(illusion) == 3 && f.toughness(illusion) == 3 &&
                   current_characteristics(f.b, *object).colors == blue &&
                   current_has_subtype(f.b, *object, "Illusion") && current_has_type(f.b, *object, card_type::creature),
               name, "an X/X blue Illusion, X the exiled card's mana value");
        report(f.exiled("Eternal Witness") == 1, name, "the card stays exiled");
    }
    {   // Up to one: with no target there is no token.
        fixture f(deck, all);
        f.field(1, "Eternal Witness");
        CHECK(f.spell(name, pool_of(2, 0, 0, 0, 0, 1)));
        CHECK(f.aim({}));
        f.destroy(f.first(0, name));
        resolve_pending(f.b);
        report(f.count(1, "Illusion") == 0 && f.count(0, "Illusion") == 0 && f.count(1, "Eternal Witness") == 1, name,
               "no target, no token");
    }
    {   // Leaving any way counts: returned to hand.
        fixture f(deck, all);
        const int ring = f.field(1, "Sol Ring");   // mana value 1
        CHECK(f.spell(name, pool_of(2, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(ring)}));
        CHECK(engine_detail::move_card(f.b, f.first(0, name), {zone::hand}).has_value());
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const int illusion = f.first(1, "Illusion");
        report(illusion != 0 && f.power(illusion) == 1 && f.toughness(illusion) == 1, name,
               "leaves the battlefield to anywhere: a 1/1 for a one-drop");
    }
}

void test_leyline_binding(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Leyline Binding";
    {
        fixture f(deck, all);
        report(f.get(name).has_keyword(keyword::flash), name, "flash");
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 4)) == 0, name, "no lands: {5}{W}");
        f.b.players[0].hand.clear();
        const int ring = f.field(1, "Sol Ring");
        const int land = f.field(1, "Mountain");
        const int mine = f.field(0, "Sol Ring");
        report(f.spell(name, pool_of(1, 0, 0, 0, 0, 5)), name, "the full cost with no basic land types");
        report(!f.may_target(land) && !f.may_target(mine), name, "target nonland permanent an opponent controls");
        CHECK(f.aim({at(ring)}));
        report(f.exiled("Sol Ring") == 1, name, "exiles it");
        f.destroy(f.first(0, name));
        report(f.exiled("Sol Ring") == 0 && f.count(1, "Sol Ring") == 1, name, "until the Binding leaves the battlefield");
    }
    {   // Domain: {1} less for each basic land type among lands you control.
        fixture f(deck, all);
        f.field(0, "Tundra");            // Plains Island
        f.field(0, "Volcanic Island");   // Island Mountain
        f.field(1, "Bayou");             // the opponent's lands don't count
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 1)) == 0, name, "three types: {2}{W}, not less");
        f.b.players[0].hand.clear();
        report(f.spell(name, pool_of(1, 0, 0, 0, 0, 2)), name, "three types: {2}{W}");
    }
    {
        fixture f(deck, all);
        f.field(0, "Tundra");
        f.field(0, "Volcanic Island");
        f.field(0, "Bayou");             // Swamp Forest
        report(f.start(0, name, pool_of(0, 0, 0, 0, 0, 3)) == 0, name, "the {W} is always paid");
        f.b.players[0].hand.clear();
        report(f.spell(name, pool_of(1, 0, 0, 0, 0, 0)), name, "all five types: {W}");
    }
    {   // Flash: on the opponent's turn.
        fixture f(deck, all);
        const int ring = f.field(1, "Sol Ring");
        f.next_upkeep_of(1);
        CHECK(pass_priority(f.b, 1));
        report(f.spell(name, pool_of(1, 0, 0, 0, 0, 5)) && f.aim({at(ring)}) && f.exiled("Sol Ring") == 1, name,
               "cast at instant speed");
    }
}

void test_displacer_kitten(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Displacer Kitten";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 1, 0, 0, 0, 3)), name, "costs {3}{U}");
        const int kitten = f.first(0, name);
        report(f.power(kitten) == 2 && f.toughness(kitten) == 2, name, "a 2/2");
        const int ring = f.field(0, "Sol Ring");
        find_permanent(f.b, ring)->tapped = true;
        const int theirs = f.field(1, "Grizzly Bear");
        const int land = f.field(0, "Mountain");
        f.b.players[0].hand.clear();
        const auto cards = f.b.players[0].hand.size();
        report(f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) != 0 && f.b.priority.pending.size() == 1, name,
               "casting a noncreature spell triggers it");
        report(!f.may_target(theirs) && !f.may_target(land) && f.may_target(kitten), name,
               "target nonland permanent you control");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(ring)}}}));
        CHECK(pass_pair(f.b));
        const int back = f.first(0, "Sol Ring");
        report(back != 0 && back != ring && !find_permanent(f.b, back)->tapped && f.b.exile.empty(), name,
               "exiled, then returned untapped as a new object");
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == cards + 2, name, "the spell still resolves");
    }
    {   // A creature spell, or an opponent's spell: no trigger.
        fixture f(deck, all);
        f.field(0, name);
        report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) != 0 && f.b.priority.pending.empty() &&
                   f.b.priority.stack.size() == 1, name, "a creature spell doesn't trigger it");
        resolve_pending(f.b);
        CHECK(pass_priority(f.b, 0));
        report(f.start(1, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) != 0 && f.b.priority.pending.empty() &&
                   f.b.priority.stack.size() == 1, name, "an opponent's spell doesn't trigger it");
    }
    {   // Up to one: no target is fine.
        fixture f(deck, all);
        const int kitten = f.field(0, name);
        CHECK(f.start(0, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) != 0);
        CHECK(f.aim({}));
        report(f.first(0, name) == kitten && f.b.players[0].life == 23, name, "no target: nothing is exiled");
    }
}

void test_phelia(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Phelia, Exuberant Shepherd";
    {
        fixture f(deck, all);
        report(f.get(name).has_keyword(keyword::flash), name, "flash");
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 1)), name, "costs {1}{W}");
        const int phelia = f.first(0, name);
        report(f.power(phelia) == 2 && f.toughness(phelia) == 2, name, "a 2/2");
        find_permanent(f.b, phelia)->summoning_sick = false;
        const int witness = f.field(0, "Eternal Witness");
        const int land = f.field(1, "Mountain");
        f.to_attack(0);
        CHECK(f.attack(0, {phelia}));
        report(!f.may_target(phelia) && !f.may_target(land), name, "another nonland permanent");
        CHECK(f.aim({at(witness)}));
        report(f.exiled("Eternal Witness") == 1, name, "exiles it");
        advance_to(f.b, turn_step::end);
        report(f.exiled("Eternal Witness") == 1, name, "until the beginning of the next end step");
        resolve_pending(f.b);
        report(f.count(0, "Eternal Witness") == 1 && f.b.exile.empty(), name, "returns under its owner's control");
        report(f.counters(phelia, "+1/+1") == 1 && f.power(phelia) == 3, name,
               "it entered under your control: a +1/+1 counter on Phelia");
    }
    {   // An opponent's permanent comes back to them: no counter.
        fixture f(deck, all);
        const int phelia = f.field(0, name);
        const int ring = f.field(1, "Sol Ring");
        f.to_attack(0);
        CHECK(f.attack(0, {phelia}));
        CHECK(f.aim({at(ring)}));
        report(f.exiled("Sol Ring") == 1, name, "exiles an opponent's permanent");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(1, "Sol Ring") == 1 && f.count(0, "Sol Ring") == 0 && f.counters(phelia, "+1/+1") == 0, name,
               "it entered under its owner's control: no counter");
    }
    {   // Up to one.
        fixture f(deck, all);
        const int phelia = f.field(0, name);
        f.to_attack(0);
        CHECK(f.attack(0, {phelia}));
        CHECK(f.aim({}));
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.counters(phelia, "+1/+1") == 0 && f.b.delayed_triggers.empty(), name, "no target, nothing happens");
    }
}

// One generic mana short of each card's cost isn't enough.
void test_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    const struct { const char* name; mana_pool short_pool; } cases[] = {
        {"Palace Jailer", pool_of(2, 0, 0, 0, 0, 1)},
        {"Emberwilde Captain", pool_of(0, 0, 0, 1, 0, 2)},
        {"Okoye, Mighty and Adored", pool_of(1, 0, 0, 0, 1, 1)},
        {"Aragorn, King of Gondor", pool_of(1, 1, 0, 1, 0, 0)},
        {"Skyclave Apparition", pool_of(2, 0, 0, 0, 0, 0)},
        {"Displacer Kitten", pool_of(0, 1, 0, 0, 0, 2)},
        {"Phelia, Exuberant Shepherd", pool_of(1, 0, 0, 0, 0, 0)},
    };
    for (const auto& each : cases) {
        fixture f(deck, all);
        report(f.start(0, each.name, each.short_pool) == 0, each.name, "one mana short of its cost");
    }
}
}

void run_cube_stage7l_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 7 part 4 (lane I): the monarch, linked exile and blink\n";
    test_costs(deck, all);
    test_palace_jailer(deck, all);
    test_emberwilde_captain(deck, all);
    test_okoye(deck, all);
    test_aragorn(deck, all);
    test_forth_eorlingas(deck, all);
    test_skyclave_apparition(deck, all);
    test_leyline_binding(deck, all);
    test_displacer_kitten(deck, all);
    test_phelia(deck, all);
}
