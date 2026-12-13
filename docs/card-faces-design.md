# Card faces, part 1: adventures and prepare (Stage 6 part 3)

This part gives a card a second face that is never on the battlefield: an adventure (rule 715)
or a prepare spell (Secrets of Strixhaven). Transforming cards, split cards, sagas, classes and
meld come in later parts.

## Rules covered

| Rule | What the engine does |
|---|---|
| 715.2, 715.3 | An adventurer card has its creature characteristics everywhere except on the stack as an adventure. Its owner may cast it from hand as the creature or as its adventure (an instant or sorcery with the subtype Adventure), using the adventure's characteristics, cost and timing. |
| 715.4 | An adventure that resolves is exiled instead of going to the graveyard. While it stays exiled, the player who cast it may cast the creature (not the adventure). An adventure that is countered or doesn't resolve goes to the graveyard. |
| Prepare (release notes) | A preparation card is a creature card in every zone and is cast only as the creature. While the permanent is prepared, its controller may cast a copy of its prepare spell. The copy uses the spell's mana cost and its own timing, goes on the stack, counts as a spell cast, and makes the creature unprepared. A creature that is already prepared, or has no prepare spell, can't become prepared. Leaving the battlefield ends being prepared. |
| 707.10 | A copy of a spell isn't a card. When it resolves, is countered or leaves the stack, it ceases to exist. |

## Data

- `card_faces (card_id, face_card_id, kind, enters_prepared)`: the card's second face, a full
  `cards` row of its own (`kind` is `adventure` or `prepare`). The front is a creature; the face
  is an instant or sorcery. An adventure face has the subtype Adventure. `enters_prepared` is for
  prepare faces only.
- A face row is not a card of its own: it can't be in a deck, its name may repeat a real card's
  ("Lightning Bolt"), and the cube catalog never links it.
- Cube face IDs are 4000 + CubeList line.
- `cost_choice::adventure`: cast the card from hand as its adventure.
- `permanent::prepared`. Effect action `prepare` (target `self`): it becomes prepared.
- `prepared_cast_action { object_id, targets, choice, allocation }`: cast a copy of the prepared
  permanent's prepare spell.
- Static `blocks_only_flying` (affects self): "can block only creatures with flying".
- Effect condition `controls_at_least` with `condition_filter` and `condition_count`: "if you
  control eight or more lands", checked as the ability resolves.

## Engine

- A stack entry remembers the whole card (`whole_card`) when it is an adventure. It leaves the
  stack as the whole card, and on resolving it goes to exile with a cast permission for the
  creature that lasts until the card moves.
- `stack_entry::copy`: a copy has no physical card. Countering it or resolving it removes it.
- Casting a prepared copy checks the permanent (yours, prepared), the face's timing and targets,
  pays the face's mana cost (with cost increases), unprepares the permanent, puts the copy on
  the stack and raises the cast event.
- The terminal demo offers "cast as adventure" and "cast a prepared spell".

## Cards

- Brazen Borrower // Petty Theft, Embereth Shieldbreaker // Battle Display.
- Emeritus of Conflict // Lightning Bolt, Emeritus of Abundance // Regrowth.

## Later parts

- Emeritus of Ideation (choose eight cards from your graveyard to exile) and Vastlands Scavenger
  (put a creature from among the milled cards onto the battlefield).
- Split cards (Life // Death), transform (including the hero cards Scryfall lists as modal
  double-faced), sagas, classes, meld, level up.
