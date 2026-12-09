# card-game
card game RPG  


v0.1 pure simple mtg game

State-based actions run before priority is granted.

player.h -> player.cpp contains player object, loosing life, drawing cards 

battle.h -> battle.cpp contains game actions, turn order, and dealing damage.

stack.h and stack.cpp handle priority, spell resolution, and triggered ability choices.
state_actions.cpp handles state-based actions. stats.h and stats.cpp evaluate
ordered power and toughness modifiers.
`resolution.cpp` runs instructions in order and resumes when a choice is
submitted. `library_search.cpp` provides the private search choice.

zones.h and zones.cpp handle movement between library, hand, stack, battlefield,
graveyard, and exile. Each physical card keeps its owner and physical ID.
Moving between zones assigns a fresh object ID. Battlefield entry can set the
tapped state before collecting entry triggers. Changing control on the
battlefield preserves the object ID and removes the permanent from combat.
Entry and death triggers are collected through this module. The terminal
game state retains cards still on the stack.

cards.db-> cards.h->cards.cpp contain the card library, creates card object, card types, taking cards from the db and making game objects 

mana.h -> mana.cpp : all of the mana/casting logic

effects.h -> effects.cpp : what each effect action does (damage, draw, gain_life, destroy), targeting rules

combat.h -> combat.cpp : attacking, blocking, combat damage

cards.sql : the source of truth for every card and deck (schema + all cards + all decks).
Edit this, never cards.db. cards.db is generated from it and is not committed to git.

tests/tests.cpp : automated tests for the engine

## Setup and build

From the card-game folder, configure, build, and run the tests.

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build --output-on-failure

The build generates `build/cards.db` from `cards.sql` using the bundled SQLite.
Run the CLI from the build directory so it can open that database.

## Decks

Decks live in cards.sql in two tables:

- `decks` : one row per deck (id, name)
- `decks_cards` : one row per card in a deck, with how many copies (`count`)

Add cards to a deck by name, so a typo stops the rebuild with an error
instead of silently leaving the card out:

    INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Forest'), 10);

`load_deck(database_path, deck_name)` (cards.cpp) returns every copy of every
card in the deck, e.g. 10 Forests = 10 separate cards.

## Starting a game

1. `start_battle(b, deck0, deck1, seed)` resets the battle, shuffles both
   libraries and draws 7 cards each. The step is now `opening_hand`.
   The same seed always gives the same shuffle (handy for tests);
   use `std::random_device{}()` for real games.
2. Each player either:
   - `mulligan(b, player)` : hand goes back, shuffle, draw a new 7, or
   - keeps. After N mulligans they first call `put_on_bottom(b, player, {indexes})`
     with N hand indexes, then `keep_hand(b, player)`.
3. Once both players have kept, turn 1 starts (untap step).

The engine never asks questions itself: main.cpp (or an AI or a test) asks
"keep this hand?" and calls these functions.

Library order: `library.back()` is the top (`Draw_card` takes from there),
`library.front()` is the bottom.

## Status

The starter catalog supports spells, lands, mana, and combat. Its effect
instructions include damage, drawing, life gain, destruction, spell counters,
and temporary stat adjustments. A triggered ability can have several effect
rows. Rows for the same card and event can use different `ability_index` values
to create independent stack entries.

`priority_player` reports who can act. Call `pass_priority` once for each player
to resolve the top entry or advance a step with an empty stack. Use
`trigger_choice_player` and `choose_trigger` when a trigger needs targets or its
controller has to order several triggers. `advance_step` advances untap and
completed cleanup.

`activate_ability` accepts the source object ID, the ability index, targets,
and payment choices. An ability can charge fixed mana, tap its
source, and require a sacrifice. The caller can select a creature to sacrifice
and supply an exact mana allocation. The engine validates the full action
before paying costs. Death triggers from the payment go above the ability on
the stack. Define catalog activation costs in `card_activated_abilities` and
their ordered instructions in `card_effects` with event `activated` and a
matching `ability_index`. The loader rejects unmatched costs or instructions.

`search_library` searches the ability or spell controller's library for up to
one card of the specified `search_type`. Optional `search_supertype` and
`search_subtype` further restrict the choices using `card_supertypes` and
`card_subtypes`. The engine pauses that stack entry until the searching player
chooses a matching card or skips. A pick moves to hand by default. Set
`search_destination` to `battlefield` to move a permanent directly there and
`search_enters_tapped` to `1` to set its entry state. `enters_tapped` triggers
are collected only for an object that is tapped when it enters. The library is
shuffled after a pick or skip, and the next instruction runs.
`library_search_for` returns only the requesting player's current search,
with names and selectable cards sorted independently of library order.

Graveyard effects can target cards in either graveyard or restrict the target
to the acting player's graveyard. The catalog can additionally restrict the
target to a creature or permanent card. A target's ID expires when the card
moves zones, so a response can invalidate a return even if the same physical
card later comes back. A battlefield return sets the controller and optional
tapped state before entry triggers are collected. Other supported destinations
include the owner's hand, either end of the owner's library, and exile.

`card_graveyard_casting` defines an alternate mana cost for casting a card
from its owner's graveyard and can send it to exile whenever it leaves the
stack. The cast still requires priority, legal targets, and ordinary timing.
Milling moves up to the specified number of cards from the library top to
the graveyard, including when the library runs out.

## Playing

Run card-game.exe from the build folder.
Both players share the keyboard.

- Opening hand: `k` to keep, `m` to mulligan, then the indexes of the cards to put on the bottom
- When you have priority, use `play <hand index>`, `tap <battlefield index>`, or `pass`.
- Use `activate <battlefield index> <ability index>` for abilities shown beside a permanent.
- The displayed graveyard IDs are used for graveyard targets and
  `cast-graveyard <card ID>` on cards with a graveyard casting permission.
- During a library search, enter the option number or `-1` to skip.
- For a battlefield target, enter the player and permanent index. Use a permanent index of -1 to target the player. For a spell target, enter its displayed stack ID.
- Attacking: how many attackers, then their battlefield indexes (0 = no attack)
- Blocking: how many blockers, then for each: your blocker's index, the attacker's index
- Combat damage: when an attacker has more than one legal assignment, enter the damage for each blocker and any damage to the defending player. Damage is dealt once all assignments are valid.
- End of turn: with more than 7 cards in hand, type the indexes of the cards to discard

## Rules audit

The priority, trigger, resolution, and state-action tests cover parts of rules
117, 603, 608, and 704. The stat evaluator covers independent base settings,
additive modifiers, and power/toughness swaps, in that order. Rule 613 also
requires characteristic-defining abilities, earlier layers such as control,
type and ability changes, and dependency ordering.

Multiple blockers can defend against one attacker. With trample, a damage
assignment to the defending player must leave lethal damage assigned to every
remaining blocker. First and double strike need a second combat damage step
when applicable. Broader search effects, replacement effects, additional
costs, and full zone and face handling remain open.
The starter fixtures are the current coverage boundary for the cube audit.
[Wizards Comprehensive Rules](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.pdf)

Launch `card-game.exe "Search Demonstration"` from the build directory to play
with Trailmark Crossing, Mossline Survey, and Bellgrove Underpass. Mossline
Survey searches for a basic Forest and puts it onto the battlefield tapped.
Bellgrove Underpass shows the difference between ordinary and tapped entry.

Launch `card-game.exe "Graveyard Demonstration"` for Cairnkeeper's Call,
Ashvault Seal, Emberline Echo, and Ruin Ledger. They exercise returning a
creature, exiling a graveyard card, recasting at a different cost, and milling.

