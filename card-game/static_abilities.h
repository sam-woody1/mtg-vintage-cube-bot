#pragma once

#include "cards.h"
#include "card_instance.h"

#include <vector>

struct Battle;
struct card_instance;
struct permanent;

// Static abilities of permanents (rule 604; docs/static-abilities-design.md). Every rule they
// change is asked through one of these queries; nothing else reads card_static_abilities rows.

// A static ability that applies right now: its source is on the battlefield, hasn't lost its
// abilities to a timed effect, and its condition holds.
struct active_static {
    const permanent* source;
    const static_ability* ability;
};
// `characteristics`: also the statics of a permanent that lost its abilities (layer 6) that start to
// apply in an earlier layer: they keep applying (rule 613.6; Urborg made an Elk).
std::vector<active_static> active_statics(const Battle& b, bool characteristics = false);
// Whether any permanent has a characteristic static (cheap: one flag per permanent).
bool any_characteristic_statics(const Battle& b);
// Whether the ability affects this permanent ('self', or its filter from the source's view).
// Reads the permanent's current characteristics, so it is not for use inside them.
bool static_affects(const Battle& b, const active_static& active, const permanent& object);

// Whether this static ability's condition holds, its source being `source` (which may still be entering).
bool static_condition_holds(const Battle& b, const static_ability& ability, const permanent& source);
// While one exists, the card with this id is taken to be on the stack: a spell's targets and cost are chosen after
// its card has left the hand or graveyard (rules 601.2a, c, f), which statics that count those cards see.
class casting_card {
public:
    explicit casting_card(int object_id);
    ~casting_card();
    casting_card(const casting_card&) = delete;
    casting_card& operator=(const casting_card&) = delete;

private:
    int before;
};

// Four or more card types among the cards in the player's graveyard.
// Lane Y, ascend (rule 702.131): the player has the city's blessing, or gets it now (a permanent with ascend and ten
// or more permanents). State-based checks keep it (Player::city_blessing).
bool has_city_blessing(const Battle& b, int player);
bool has_delirium(const Battle& b, int player);
// The number of card types among cards in all graveyards (Lhurgoyfs).
int graveyard_card_types(const Battle& b);
bool noncombat_damage_as_counters(const Battle& b, int player);   // MTGO cube: for sources this player controls
// Lane X: the number of card types among cards in `player`'s graveyard.
int graveyard_card_types(const Battle& b, int player);
unsigned card_type_bits(const card& c);   // MTGO cube: a card's card types, one bit for each
int count_bits(unsigned bits);
// How many lands the player may play this turn (rule 305.2). INT_MAX for "any number".
int land_plays_allowed(const Battle& b, int player);
// The cost to cast this spell after increases (rule 601.2f).
// `from_hand`: whether it is cast from its owner's hand (Bilbo). Reductions come after increases.
mana_cost adjusted_spell_cost(const Battle& b, int caster, const card& spell, const mana_cost& cost, bool from_hand = true);
// The game as costs may be counted in too: Battle::before_mana if it is this player's, or null.
const Battle* locked_battle(const Battle& b, int player);
// The most generic mana static abilities would take off that spell's cost: for listing values of X.
int spell_cost_reduction(const Battle& b, int caster, const card& spell, bool from_hand);
// The cards in `player`'s graveyard that match (not a card being cast from there).
int graveyard_matching(const Battle& b, int player, const target_filter& filter);
// The "legend rule" doesn't apply to this permanent (Council of Reeds).
bool ignores_legend_rule(const Battle& b, const permanent& object);
// The player may look at the top card of their library any time (Bolas's Citadel, Mystic Forge).
bool may_look_at_library_top(const Battle& b, int player);
// The player may cast this spell from the top of their library for its costs (Mystic Forge).
bool may_cast_from_library_top(const Battle& b, int player, const card& spell);
// "attacks each combat if able" (rule 508.1d).
bool must_attack(const Battle& b, const permanent& object);
// "You may activate its loyalty abilities any time you could cast an instant" (The Wandering Emperor).
bool loyalty_at_instant_speed(const Battle& b, const permanent& object);
// MTGO cube (Agatha's Soul Cauldron): an activated or mana ability a permanent has from a card exiled with the Cauldron.
// Actions name it by `index`; it is ability `own_index` of `source`.
constexpr int lent_ability_base = 1000000;
struct lent_ability {
    int index = 0;
    card_ref source{};
    int own_index = 0;
};
inline int lent_index(const card& source, int own_index) { return lent_ability_base + source.id * 100 + own_index; }
// The creature cards whose activated abilities it has that way, and those abilities (mana abilities are in
// mana_abilities_of).
std::vector<card_ref> lending_cards(const Battle& b, const permanent& object);
std::vector<lent_ability> lent_abilities(const Battle& b, const permanent& object);
// "You may spend mana as though it were mana of any color to activate abilities of creatures you control".
bool any_color_activates(const Battle& b, const permanent& object);
// MTGO cube (Painter's Servant): the colors everything that isn't a permanent is in addition to its own. (Its effect
// applies in layer 5, so losing its abilities in layer 6 doesn't stop it, rule 613.6.)
color_mask painted_colors(const Battle& b);
color_mask color_named(const std::string& name);   // "white" ... "green"; 0 for anything else
// The power it crews Vehicles with: its power plus any crew_bonus ("as though its power were 2
// greater", rule 702.122).
int crew_power(const Battle& b, const permanent& object);
// "This creature can block only creatures with flying."
bool blocks_only_flying(const Battle& b, const permanent& object);
// "Prevent all damage that would be dealt to this creature."
bool prevents_damage_to_self(const Battle& b, const permanent& object);
// Whether it untaps during its controller's untap step (rule 502.3).
bool untaps_during_untap(const Battle& b, const permanent& object);
// "You may play lands from your graveyard" (Crucible of Worlds; rule 305.1).
bool may_play_lands_from_graveyard(const Battle& b, int player);
// Lane Y (Bolas's Citadel): the player may look at, play and cast the top card of their library.
bool may_play_from_library_top(const Battle& b, int player);
// How many cards the player may draw this turn: "can't draw more than one card each turn"
// (Narset, Parter of Veils). INT_MAX when nothing limits it.
int draws_allowed_per_turn(const Battle& b, int player);
// Whether an effect at least as new as `timestamp` makes this permanent lose its abilities.
bool lost_abilities_since(const Battle& b, const permanent& object, int timestamp);
// Whether a permanent has this ability of its card now: with no `gained` key, unless it has lost its abilities;
// with one, if it gained that ability and hasn't lost its abilities since.
bool has_ability_now(const Battle& b, const permanent& object, int gained);
// "Each opponent can cast spells only any time they could cast a sorcery" (Teferi, Time Raveler).
bool casts_only_at_sorcery_speed(const Battle& b, int player);
// "Can't be blocked except by N or more creatures": the largest such N, or 0.
int min_blockers(const Battle& b, const permanent& attacker);
// "Can't be blocked by creatures with power 2 or less."
bool cant_be_blocked_by(const Battle& b, const permanent& attacker, const permanent& blocker);
// "Combat damage that would be dealt by creatures you control can't be prevented."
bool combat_damage_unpreventable(const Battle& b, const permanent& source);
// How many "if one or more tokens would be created under your control, twice that many of those
// tokens are created instead" replacements apply to tokens `player` creates.
int token_doublings(const Battle& b, int player);
// Lane P: the additional mana triggered mana abilities add when `player` taps `tapped` for mana
// ("Whenever you tap a Forest for mana, add an additional {G}"), one for each such ability.
mana_cost extra_mana_when_tapped(const Battle& b, int player, const permanent& tapped);
// MTGO cube: how many times "add one mana of any type that permanent produced" triggers for it (Kinnan).
int extra_produced_mana(const Battle& b, int player, const permanent& tapped);
// Lane Q: whether a card `player` owns in their graveyard has retrace (rule 702.81) from a static
// ability ("During your turn, nonland permanent cards in your graveyard have retrace") or an emblem
// (instants and sorceries).
bool has_granted_retrace(const Battle& b, int player, const card& c);
// Lane Q: the escape a static ability grants that card ("Each nonland card in your graveyard has
// escape": its mana cost plus exiling this many other cards from that graveyard), or 0 for none.
int granted_escape_exiles(const Battle& b, int player, const card& c);
// Lane Q: "Your opponents can't cast spells during your turn."
bool cant_cast_spells(const Battle& b, int player);
// Lane X (Hexing Squelcher): whether spells `player` controls can't be countered.
bool spells_cant_be_countered(const Battle& b, int player);
// Lane T: how much less an activated ability `player` activates costs (ability_cost_reduction): of
// this permanent, or (source null) of a card in hand or a graveyard. Lane U: a reduction without
// object_filter (Zirda) applies to every ability its controller activates.
// Lane X: `no_minimum` sums only the reductions that may bring a cost to {0} (Mutagen Man); otherwise only the
// others.
int ability_cost_reduction(const Battle& b, int player, const permanent* source, bool no_minimum = false);
// `cost` with every such reduction taken off (a mana ability's cost too).
mana_cost reduced_ability_cost(const Battle& b, int player, const permanent* source, mana_cost cost);
// Lane V (Phyrexian Revoker): whether activated abilities (mana and loyalty abilities included) of
// a source with this name can't be activated: a cant_activate_named static that chose this name.
bool activation_forbidden(const Battle& b, const std::string& source_name);
// Lane V (Anointed Peacekeeper): how much more the activated abilities (not mana abilities) of a
// source with this name cost: the ability_cost_increase statics that chose this name.
int ability_cost_increase(const Battle& b, const std::string& source_name);

// Lane W (Quantum Riddler): how many more cards `player` draws whenever they would draw one or more
// ("you draw that many cards plus one instead"), one amount for each such ability that applies.
int extra_draws(const Battle& b, int player);
// Lane W (Leader, Super-Genius): how many more cards `player` draws as a creature they control connives.
int connive_extra_draws(const Battle& b, int player);
// Lane W (Wolverine): damage dealt to it heals the damage already marked on it.
bool damage_heals(const Battle& b, const permanent& object);

// Lane U (Lurrus): a permanent `player` controls whose grant_graveyard_cast lets them cast this card
// from their graveyard now (during their turn, not used yet this turn): its object id, or 0.
// `x`: the X chosen for the spell (it counts in its mana value, rule 202.3e).
// `chosen`: that permanent, if its permission allows it (0: the first whose does).
int graveyard_cast_source(const Battle& b, int player, const card& c, int x = 0, int chosen = 0);
std::vector<int> graveyard_cast_sources(const Battle& b, int player, const card& c, int x = 0);
// Lane Y (Green Goblin): how much less spells cast from the player's graveyard cost, and whether this card there may
// be cast for mayhem (it was discarded this turn).
int graveyard_spell_reduction(const Battle& b, int player);
// Lane Y (Tamiyo): what `controller` controls can't cause `player` to discard cards or sacrifice permanents.
bool cant_be_forced(const Battle& b, int player, int controller);
bool has_mayhem(const Battle& b, int player, const card_instance& object);
