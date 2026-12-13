# Planeswalkers: design (Stage 6 part 1)

This part adds planeswalkers as a card type. They have loyalty and loyalty abilities, they take
damage, they can be attacked, and they can be targeted. The cards that need something more (emblems,
copies, gaining control, piles, naming a card) come in later parts.

## Rules covered

| Rule | What the engine does |
|---|---|
| 306.5b | A planeswalker enters with loyalty counters equal to its printed loyalty, however it enters. |
| 606.3 | A loyalty ability can be activated only at sorcery speed, and only if none of that permanent's loyalty abilities has been activated this turn. |
| 606.4 | Its cost is putting loyalty counters on it (+N) or removing them (−N, −X). It can't be activated if the permanent has fewer counters than it would remove. 0 costs nothing. |
| 120.3c | Damage dealt to a planeswalker removes that many loyalty counters from it. A creature that is also a planeswalker gets both. |
| 704.5i | A planeswalker with no loyalty counters is put into its owner's graveyard. |
| 115.4 | "Any target" is a creature, a player or a planeswalker. |
| 506.4, 508.1b | Each attacking creature attacks the defending player or a planeswalker that player controls. |
| 510.1 | An unblocked creature deals its combat damage to what it attacks. Trample's excess goes there too. A creature attacking a planeswalker that has left the battlefield deals no combat damage (506.4c). |
| 510.1 | "Deals combat damage to a player" doesn't trigger on damage to a planeswalker. |

The legend rule already applies, since every cube planeswalker is legendary.

## Data

- `cards.loyalty`: printed loyalty. It is required on a Planeswalker and allowed on nothing else.
- `card_activated_abilities.loyalty`: the loyalty cost (+2, 0, −3). NULL means not a loyalty
  ability. `loyalty_x = 1` is −X, which also needs `loyalty = 0`.
- A loyalty ability has no other cost and no condition.
- Its effects are ordinary 'activated' rows.
- −X sets X for `amount_x` rows.
- Filters accept the word `planeswalker`, so "creature or planeswalker" is target `permanent`
  with filter `creature|planeswalker`.

## Engine

- `permanent::loyalty_turn`: the turn a loyalty ability of this object was last activated. A
  permanent that changes zones is a new object, so it can be activated again (rule 400.7).
- `activate_ability` checks the timing, the once-per-turn rule and the counters. It pays by
  adding or removing loyalty counters, and puts X on the stack entry.
- Damage: `apply_damage_results` removes loyalty counters from a planeswalker.
- State-based actions: a planeswalker with 0 loyalty dies. The `dies` and `leaves` triggers see
  it like any permanent going to the graveyard.
- Combat:
  - `declare_attackers` takes an optional planeswalker for each attacker; it must be a
    planeswalker the defending player controls. `attack_action` carries the list in the same
    order as the attackers, with 0 meaning the player.
  - `permanent::attacking_planeswalker` holds the choice until combat ends.
  - Combat damage to the defender goes to that planeswalker instead of the player.
- New static effect `instant_speed_loyalty` with condition `entered_this_turn`: "As long as
  this entered this turn, you may activate its loyalty abilities any time you could cast an
  instant". The once-per-turn rule still applies.

## Small additions the first cards need

- Target `previous_target`: the object or player the previous instruction targeted ("Put a
  +1/+1 counter on target creature. It gains first strike"). Nothing happens if that target was
  illegal or left unchosen.
- Effect conditions:
  - `delirium` and `no_delirium`, checked as the instruction resolves (Unholy Heat).
  - `alternative_paid`: the spell was cast for its alternative cost (Baleful Mastery).

## Cards

- The Wandering Emperor and Archon of Cruelty.
- Removal that can now hit planeswalkers: Sear, Unholy Heat, Baleful Mastery and Sheoldred's
  Edict.
- Burn spells that already deal damage to "any target" now reach planeswalkers with no change to
  their rows.

## Later parts

- Emblems: Dellian Fel, Chandra, Nissa, Tezzeret, Teferi Hero, Wrenn and Six.
- Rules statics and "until your next turn": Teferi Time Raveler, Narset, Elspeth.
- Winning the game: Jace, Wielder of Mysteries.
- Brainstorm-style put-backs: Jace, the Mind Sculptor.
- Piles: Liliana of the Veil.
- Control, copies, naming, ninjutsu and similar: Dack, Oko, Saheeli, Tamiyo, Kaito, Karn, Ugin,
  Minsc & Boo.
