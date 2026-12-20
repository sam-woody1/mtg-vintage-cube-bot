# Static abilities: design (Stage 5 foundation)

Item S1 of [architecture-audit-stage4.md](architecture-audit-stage4.md). Most Stage 5 cards
have a static ability (rule 604) or change a game rule. This sets the shape before cards arrive
one by one.

## Two kinds of static ability

A static ability is active while its source is on the battlefield (rule 604.2). Each row of the
new `card_static_abilities` table has one `effect`.

1. **Characteristic effects** change permanents' characteristics: `adjust_stats`,
   `grant_keyword`, and later the other `continuous_operation`s. They aren't stored anywhere.
   Every time characteristics are computed, the active statics are fed into the layer system
   that already exists, beside the timed effects in `Battle::continuous_effects`.
   - **Which permanents they affect:** `affects = 'self'`, or a target filter (`filter`) read
     from the source's point of view. `you_control` means the source's controller, and
     `another` leaves out the source. This is the same filter language as everywhere else, so
     "Other Goblin creatures you control" is `another creature Goblin you_control`.
   - **Order:** a static ability's timestamp is when its source entered the battlefield
     (rule 613.7a), so it applies before any timed effect created later.
     - The current statics (`adjust_stats`, `grant_keyword`) commute, so for now they apply
       ahead of the timed effects in each layer.
     - A card whose result depends on the order (a static that sets P/T, or that adds or
       removes types) must add real timestamps first. The loader refuses those operations until
       then.
2. **Rule effects** change a rule the engine checks at one fixed place. Each has a query
   function in `static_abilities.h`:

   | effect | Asked by | Meaning |
   |---|---|---|
   | `extra_land_plays` | `land_plays_allowed(b, player)` | `amount` more land plays a turn, or any number with -1 (rule 305.2) |
   | `cost_increase` | `adjusted_spell_cost(b, player, spell, cost)` | spells matching `spell_filter`, cast by `player` ('you', 'opponent', 'each'), cost `amount` more generic mana (rule 601.2f) |
   | `attacks_each_combat` | `must_attack(b, permanent)` | the affected creatures attack each combat if able (rule 508.1d) |
   | `play_lands_from_graveyard` | `may_play_lands_from_graveyard(b, player)` | its controller may play lands from their graveyard (rule 305.1) |
   | `draw_limit` | `draws_allowed_per_turn(b, player)` | the players `player` names draw at most `amount` cards each turn |
   | `sorcery_speed_casting` | `casts_only_at_sorcery_speed(b, player)` | the players `player` names cast spells only at sorcery speed |

   New rules get a query function when their first card arrives: `can_cast`, `can_block`,
   `untaps_during_untap`, `can_gain_life` and so on. A rule check never reads card rows
   directly. It asks its query, so all the static logic lives in one file.

## Conditions

`condition` makes the whole ability apply only while something is true. The first one is
`delirium`: four or more card types among cards in the controller's graveyard. A condition is
checked each time an effect is computed, so it switches on and off with no events.

## Loops between abilities

Statics are computed inside `current_characteristics`, and deciding whether a source still has
its abilities would need its characteristics, which can loop. To break the loop:
- A source loses its statics only to a *timed* `remove_abilities` effect (no cube card removes
  abilities with a static ability).
- Conditions read only zones other than the battlefield.

Both limits are checked by the loader and noted in the code. Revisit them if a card such as
Humility or Opalescence is added.

## Performance

When neither timed effects nor statics are present, the fast paths stay as they are. A
`card` records whether it has characteristic statics, so checking the battlefield for them costs
one flag per permanent.

## First cards

| Card | Uses |
|---|---|
| Thalia, Guardian of Thraben | `cost_increase` (noncreature spells, each player) |
| Fastbond | `extra_land_plays -1`, plus a `plays_land` trigger for every land after the first (`min_nth_this_turn`) |
| Goblin Rabblemaster | `attacks_each_combat` for other Goblins you control; a beginning-of-combat token; +1/+0 for each other attacking Goblin |
| Dragon's Rage Channeler | statics on itself under `delirium`: +2/+2, flying, attacks each combat; surveil when you cast a noncreature spell |
