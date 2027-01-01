# card-game
card game RPG  


v0.1 pure simple mtg game

State-based actions run before priority is granted.

player.h -> player.cpp contains player object, loosing life, drawing cards 

battle.h -> battle.cpp contains game actions, turn order, and dealing damage.

stack.h and stack.cpp handle priority, spell resolution, and triggered ability choices.
state_actions.cpp handles state-based actions. `continuous_effects.cpp` evaluates
current battlefield characteristics, including power and toughness.
`resolution.cpp` runs instructions in order and resumes when a choice is
submitted. `library_search.cpp` provides the private search choice.

zones.h and zones.cpp handle movement between library, hand, stack, battlefield,
graveyard, and exile. Each physical card keeps its owner and physical ID.
Moving between zones assigns a fresh object ID. Battlefield entry can set the
tapped state before collecting entry triggers. Changing control on the
battlefield preserves the object ID and removes the permanent from combat.
Entry and death triggers are collected through this module. The terminal
game state retains cards still on the stack.

`zone_replacements.cpp` evaluates supported replacements before a move commits.
`zones.cpp` handles committed arrivals and departures.

cards.db-> cards.h->cards.cpp contain the card library, creates card object, card types, taking cards from the db and making game objects 

mana.h -> mana.cpp : all of the mana/casting logic

effects.h -> effects.cpp : what each effect action does (damage, draw, gain_life, destroy), targeting rules

combat.h -> combat.cpp : attacking, blocking, combat damage

`cards.sql` defines the schema and the original fixture cards. `cube_cards.sql`
(generated from Scryfall) and `cube_abilities.sql` (written by hand) add the
playable cube cards. `decks.sql` defines decks from both. `cube_catalog.sql` is
generated from `CubeList.txt` and `CubeAdditions.txt` and supplies the cube's reference entries.
`load_cube_catalog` lists these entries and their optional gameplay IDs. CMake
generates `cards.db` from these files in that order.

tests/tests.cpp : automated tests for the engine

## Setup and build

From the card-game folder, configure, build, and run the tests.

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build --output-on-failure

The build generates `build/cards.db` from the SQL files using the bundled SQLite.
Run the CLI from the build directory so it can open that database.

## Decks

Decks live in decks.sql in two tables:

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
A cost can also include life (`life`), which a player can pay only if they have
that much. `condition` and `condition_argument` add "activate only if"
restrictions: `control_subtype` (subtypes separated by `|`),
`entered_this_turn_or_control_basic` and `exactly_seven_cards_in_hand`.

Mana abilities don't use the stack. `activate_mana_ability` takes the source's
object ID, the ability index and an option index, and the player keeps
priority. Ability 0 is built in: `cards.produces` plus the intrinsic ability of
each basic land type, with options in WUBRG order. A dual land therefore needs
no extra rows. Define other mana abilities in `card_mana_abilities`. Each row
has the cost (mana, tap, life, sacrifice, or exiling the card from hand), a
`produces` list of alternative outputs separated by `|` (for example
`'{W}|{U}'` or `'{R}{R}{R}|{G}{G}{G}'`), optional self-damage, and an optional
condition. `tap_for_mana` is shorthand for ability 0 when it has only one
output. The `add_mana` effect action adds the row's `mana` to the controller's
pool, as Dark Ritual does.

Mana abilities have a few more options:
- `discard_hand` makes discarding your hand part of the cost.
- `multiplier` repeats the output once per creature or artifact you control.
- `spend_restriction` puts the mana in `Player::restricted_mana`. That mana can
  pay only for artifact spells, or only for legendary spells, which then can't be
  countered. It empties with the main pool. A spell spends allowed restricted
  mana before ordinary mana of the same color.

Costs can contain hybrid (`{R/W}`), Phyrexian (`{B/P}`) and `{X}` symbols. Pass a
`cost_choice` to `play_card`, the graveyard and permission casts,
`activation_payment` or `activate_mana_ability` to pick each hybrid color, which
Phyrexian symbols cost 2 life, and X. Choices left empty are filled with the
first payable combination, preferring mana to life. The spell's X is stored on
its stack entry, and effects with `amount_x = 1` use it as their amount.
`card_activated_abilities.from_hand` marks an ability activated from hand by
discarding the card (cycling).

Some effects make a choice while they resolve. An `add_mana` row with several
options separated by `|` (Manamorphose) pauses for an event choice of kind
`mana`. The legend rule is a state-based action that pauses for an event choice
of kind `legend_rule`; the selected permanent stays. Answer either with
`choose_game_event`. Effect rows can carry a `threshold` or `no_threshold`
condition, checked as they resolve.
`card_static_abilities` holds flag abilities such as `doesnt_untap`.

`search_library` searches the ability or spell controller's library for up to
one card. With no restrictions any card matches. `search_type`,
`search_supertype` and `search_subtype` restrict the choices using
`card_types`, `card_supertypes` and `card_subtypes`, and `search_subtype` may
list alternatives separated by `|` (`'Mountain|Plains'`). `search_filter`
adds target filter terms such as `'instant mv<=2|sorcery mv<=2'`. The engine
pauses that stack entry until the searching player chooses a matching card or
finds nothing. A pick moves to hand by default. `search_destination` can
instead be `graveyard` (Entomb), `library_top` (the library is shuffled and
the card put on top, as Vampiric Tutor says), or `battlefield` for a search
that finds only permanents, with `search_enters_tapped` set to `1` to set
its entry state. `enters_tapped` triggers are collected only for an object
that is tapped when it enters. The library is shuffled after a pick or skip,
and the next instruction runs. "You may search" is an optional instruction
(see below): a player who says no doesn't search, and the library isn't
shuffled.
`library_search_for` returns only the requesting player's current search,
with names and selectable cards sorted independently of library order.

Library looks are four `card_effects` actions with target `you`:
- `scry`: each card goes on top or on the bottom.
- `surveil`: each card goes on top or into the graveyard.
- `look_arrange`: the cards go back on top in any order, and with
  `look_shuffle` the player may then shuffle.
- `look_take`: `look_take` of the cards go to hand and the rest to the bottom.
  `look_filter`, `look_optional` and `look_rest` (`bottom` or `bottom_random`)
  adjust it.

`amount` (or `amount_x`) says how many of the top cards to look at. Resolution
pauses for the controller: `library_look_for` shows the cards top first (only
to that player), and `choose_library_look` or a `look_action` takes a
`library_look_choice`. That choice lists every card once in `top`, `bottom`,
`graveyard` or `hand`, with `top` and `bottom` ordered from the top down, plus
`shuffle` when allowed. Cards that go to hand or the graveyard move together,
so zone replacements apply. `source_to_library_top` puts an activated
ability's source on top of its owner's library (Sensei's Divining Top).

Hands have four more actions:
- `discard`: the player discards `amount` (or X) cards of their choice.
- `discard_chosen`: the player reveals their hand and the controller picks
  `amount` cards, limited by `look_filter` (Thoughtseize uses `nonland`).
- `look_hand`: the controller looks at the player's hand.
- `discard_hand`: the player discards their hand. Target `each_player` discards
  every hand at once (Wheel of Fortune).

A discard with a real choice pauses resolution. `hand_choice_for` shows the
chooser the hand with eligible cards marked, and `choose_hand_cards` or a
`hand_choice_action` takes exactly `count` of them. `known_hand_cards` lists the
cards the viewer can still identify in the opponent's hand.

"You may" instructions set `optional` to `1` on their `card_effects` row. As the
instruction resolves, its controller gets `decision_kind::optional_choice`:
`optional_choice_for` names the source and the action, and `choose_optional` or
an `optional_action` answers yes or no. Each optional instruction asks on its
own. An instruction whose target has become illegal does nothing, so it asks
nothing.

Target `each_player` reaches both players and `each_opponent` the other player
(games are always two-player). Draws and discards go one player at a time,
active player first (rule 101.4). If one player's draw stops for a replacement
choice, the other player's draw waits and then happens. For "each player
discards", every player chooses in that order and the cards are then discarded
together. Damage, life changes, mills and random discards happen to both
players at once. The loader accepts `each_player` on `draw`, `discard`,
`discard_random`, `discard_hand`, `lose_life`, `gain_life`, `damage`,
`damage_unpreventable` and `mill`, and refuses it elsewhere.

Graveyard effects can target cards in either graveyard or restrict the target
to the acting player's graveyard. The catalog can additionally restrict the
target to a creature or permanent card. A target's ID expires when the card
moves zones, so a response can invalidate a return even if the same physical
card later comes back. A battlefield return sets the controller and optional
tapped state before entry triggers are collected. Other supported destinations
include the owner's hand, either end of the owner's library, and exile.

A chosen creature, permanent, spell, graveyard or exile target can carry a
`target_filter` in `card_effects`, such as `nonbasic land` or
`artifact|enchantment|creature power>=4`. Alternatives are separated by `|`
and match when any one does, and the space-separated terms of an alternative
must all hold. Terms cover card types, supertypes and colors (each also with
`non`), bounds on mana value, power, toughness and their total, controller and
tapped state. See `parse_target_filter` in [cards.cpp](cards.cpp) for the exact terms. `targets_needed` returns a
`target_spec` (kind plus filter) per target, and the filter is checked when
targets are chosen and again on resolution. Permanents use their current
characteristics, and cards elsewhere use their printed ones. A spell's colors
come from its mana cost, so hybrid and Phyrexian symbols count every color they
show.

`card_graveyard_casting` defines an alternate mana cost for casting a card
from its owner's graveyard and can send it to exile whenever it leaves the
stack. The cast still requires priority, legal targets, and ordinary timing.
Milling moves up to the specified number of cards from the library top to
the graveyard, including when the library runs out.

`grant_temporary_cast` lets an effect's controller cast its chosen graveyard
or exile card until cleanup. A grant is tied to the selected object ID and
its zone. It uses the printed mana cost unless `cast_permission_cost` is
provided. `cast_permission_exile` optionally sends the spell to exile whenever
it leaves the stack. `cast_with_permission` applies ordinary timing and checks
targets and payment before moving the card.

`apply_continuous` records a change for a selected battlefield object until
cleanup. `continuous_operation` selects the type, color, ability, or stat
change. Type and keyword changes take a `continuous_argument`, color changes
use a WUBRG string, and stat settings and adjustments use `continuous_power`
and `continuous_toughness`. The evaluator applies type, color, and ability
changes before stat settings, adjustments, and swaps. The C++ API also supports
battlefield-wide selectors and handles dependencies that change which objects
those selectors match. Starting colors are derived from printed mana costs.
Simultaneous battlefield deaths use a shared pre-move view of the battlefield
to determine which death triggers fire.

Define replacement abilities in `card_zone_replacements`. The supported kinds
cover tapped entry, tapped entry unless you control two or fewer other lands,
tapped entry unless it is one of your first three turns, paying life to avoid
that effect's tapped entry, a
battlefield source making permanents enter tapped, exiling uncast creatures as
they enter, and exiling cards headed to an opponent's graveyard. The engine
checks the incoming permanent's prospective characteristics and whether a
source still has its printed abilities.

`zone_choice_for` provides the affected player's pending choice. Submit the
request ID and a selection through `choose_zone_replacement`. An order choice
uses the zero-based option index. A life choice uses 0 to decline and 1 to pay.
Priority waits for the move and any in-progress resolution to finish.
For simultaneous moves, the engine resolves choices before moving cards and
checks available life across the batch.

Use `other_creature_dies`, `other_creature_you_control_enters`, and
`land_you_control_enters` in `card_effects` for abilities that observe other
cards. Death abilities look at the battlefield before the move. Entry
abilities use the battlefield after the entire batch arrives. A creature
redirected to exile doesn't trigger a death ability.

Damage prevention supports finite shields on a creature or player and
combat-wide prevention through cleanup. When several effects apply, the
affected player determines their order. If a finite shield has to cover
damage from several sources at once, that player assigns its points among
eligible sources before damage is applied. Unpreventable damage leaves shields
available for later damage. Direct life loss doesn't use damage shields.

`card_draw_replacements` defines ongoing ways to skip a draw, gain life in
its place, draw twice, or win on an empty-library draw. It also supports an optional graveyard ability that
mills a fixed number of cards and returns its source to hand. Timed effects
can replace the next draw before cleanup. A multi-card draw is handled one
card at a time. Check `event_choice_for` for damage or draw decisions and
submit the request ID through `choose_game_event` or the typed
`game_event_action`.

## Headless actions and replay

`game_actions.h` exposes the next decision and the responsible player, typed
action submission, a side-effect-free legality probe, and seeded replay.
Clients supply parameters such as targets, attackers, and replacement options.
Actions name cards and permanents by object ID, never by position: a target
names a permanent with `target::permanent_id`, and a target that gives a
battlefield position is refused. Record accepted actions with the ordered
starting decks, seed, and starting player to replay the same game with the same
engine build.

`Replay Green` and `Replay Red` share a 22-card singleton fixture pool, with
Forest and Mountain supplied separately. From the build directory, run
`card-engine-replay 83` to play both decks through the action API and check
that replay reaches the same result. The pilot is a deterministic test driver.

## What one player may see

`view_for(b, viewer)` in `player_view.h` returns a `player_view` filtered for that seat. Build observations
from this view. The full `Battle` holds both hands and libraries.

- Your hand in full, the opponent's hand size and the cards you are sure are in it.
  After a hidden return or foretell, `previous_hand_names` records previously seen names with duplicates.
  `previous_hand_min_remaining` is the minimum number of those copies still in hand.
- Both libraries' sizes, the cards whose place you know, and the names of your own cards you can't place, sorted.
- Permanents as every effect leaves them, the stack, graveyards, exile (a card that is face down to you has no
  name), lasting effects, and this turn's counts.
- The choice to make, if it is yours. For the opponent's choices you only see that they are choosing.

Pick the action from `legal_game_actions(b, viewer)`: object IDs are the same in both. Don't feed a model the
actions' request IDs, which count questions the opponent was asked. `format_player_view` writes a view as text.
The engine detects repeated positions within a turn. Forced repetitions can end in a draw, and avoidable
ones can rule out the choice that repeated the position. Set a per-game decision limit for training.
See [known limits](../docs/rules-audit.md#known-limits) for the cases that can keep going.

Set `game_setup::always_order_graveyard` or `Battle::always_order_graveyard` to let players order differently
named nontoken creature cards put into their graveyard together, even if they gain access to Corpse Dance or
Shallow Grave later. The default for existing replays asks only when the owner has or knows of such a card.
The opponent's view hides the prompt.

## Legal actions and fuzzing

`legal_game_actions(b)` lists a capped, deterministic subset of the legal actions for
`current_decision(b)`, each one checked with `is_legal_game_action`; it always includes passing
or declining where that is legal. Where the space is too large (targets, X, subsets, crew,
attacks, blocks and library arrangements) a sample spread evenly over it is listed, the same for both
seats, up to the caps in `legal_action_caps`, which lists every limit.

Use [`move_builder`](move_builder.h) to choose parts of a move individually, including targets, mana payments,
blockers and card order. Large payments are split into colour ranges and large mode sets into individual modes.
`selected()` gives the choices made so far, excluding forced steps. Each completed action is validated.
See [remaining limits](../docs/rules-audit.md#known-limits).

    move_builder build(b);
    while (!build.finished()) build.choose(pick_one_of(build.options()));
    apply_game_action(b, build.action());

Mana can be made while a spell or ability is being paid for (`cost_choice::mana`), after its targets are chosen. The
builder supports this. `legal_game_actions` lists mana abilities separately and pays from the pool.
With `--compare N`, `fuzz_games` samples about one in N decisions and checks whether the builder can reach
each listed result. This check disables mana generation during payment and skips searches over 1,500 moves.

`format_game_action` and `parse_game_action` write an action as one line of text.

`fuzz_games` plays seeded games between random policies with random 40-card decks of the
playable cube cards and basic lands. From the build directory:

    fuzz_games --games 500 --first 0 --out fuzz
    fuzz_games --games 500 --policy kinds --out fuzz
    fuzz_games --games 500 --policy builder --out fuzz
    fuzz_games --games 500 --policy kinds --compare 10 --out fuzz
    fuzz_games --replay fuzz/fail-123.txt

It reports exceptions, crashes, hangs, decisions with no legal action, refused actions, stalled
turns, broken invariants and logs that don't replay, and writes each failed game's seed, decks
and actions to `fail-<seed>.txt`. Run it with the compiler's runtime DLLs first on `PATH`.

## Playing

Run card-game.exe from the build folder.
Both players share the keyboard.

- Opening hand: `k` to keep, `m` to mulligan, then the indexes of the cards to put on the bottom
- When you have priority, use `play <hand index>`, `tap <battlefield index>`, or `pass`.
- Use `activate <battlefield index> <ability index>` for abilities shown beside a permanent.
- The displayed graveyard IDs are used for graveyard targets and
  `cast-graveyard <card ID>` on cards with a graveyard casting permission.
- Use `cast-permitted <card ID>` for temporary grants shown beside a graveyard
  or exiled card. Select the grant ID when more than one applies.
- For a "you may" instruction, enter `1` to do it or `0` not to.
- During a library search, enter the option number, or `-1` to find nothing.
- When a discard needs a choice, enter the number of each card to discard (marked cards are eligible).
- When looking at the top of your library, enter a destination for each card in turn (`0` top, `1` bottom, `2` graveyard, `3` hand, as the effect allows). Then enter the order of the top and bottom groups as card numbers, top first, and answer whether to shuffle when the effect allows it.
- For a zone replacement, enter the numbered effect or life-payment decision.
- For damage prevention and draw replacements, select the displayed option.
  A finite shield may ask how many points to prevent from each damage source.
- For a battlefield target, enter the player and permanent index. Use a permanent index of -1 to target the player. For a spell target, enter its displayed stack ID.
- Attacking: how many attackers, then their battlefield indexes (0 = no attack)
- Blocking: how many blockers, then for each: your blocker's index, the attacker's index
- Combat damage: when an attacker has more than one legal assignment, enter the damage for each blocker and any damage to the defending player. Damage is dealt once all assignments are valid.
- End of turn: with more than 7 cards in hand, type the indexes of the cards to discard

## Testing

From the build directory, `card_engine_tests` runs every engine and card test
(CTest also runs the replay demo). `cube_card_tests` checks every cube card's
ability costs against its oracle text: {T}, mana, life and sacrificing the
source. The ability rows are written by hand and the oracle text comes from
Scryfall, so a typo in either fails the suite.

`node tools/mutate-cards.mjs tools/mutations/*.txt` changes card rows one at a
time in a scratch copy of `cards.db` and checks that each change fails the
suite or the loader. `--auto` also derives mutations from every cube row
(deleted rows, amounts, costs and {T}). It runs one mutation per CPU at a
time; `--jobs N` sets how many.

`node tools/mutate-engine.mjs tools/mutations/engine/*.txt` does the same for
engine code: each mutant replaces one piece of source text, and the engine is
rebuilt and tested. It works on a snapshot copy of `card-game`, so the sources
can be edited while it runs.

`node tools/mutate-engine-auto.mjs` makes a mutant of every condition in the engine sources and
runs them all from one build, first on the rules audit suite and then on the engine tests.

`rules_audit_tests` checks the engine against the Comprehensive Rules and the original 552 cards
(see [tests/rules_audit](tests/rules_audit/README.md)). CTest runs each of its groups as a test.

The build defaults to Release with warnings on.

## Rules audit

The December 2026 audit covered the original 552 cards. The 110 later additions have separate
implementation tests. [docs/rules-audit.md](../docs/rules-audit.md) has the findings, the fixes and the known
limits, with one line of evidence for each [rule](../docs/rules-audit-rules.tsv) and each
[card](../docs/rules-audit-cards.tsv).
[Wizards Comprehensive Rules](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.pdf)

Launch `card-game.exe "Search Demonstration"` from the build directory to play
with Trailmark Crossing, Mossline Survey, and Bellgrove Underpass. Mossline
Survey searches for a basic Forest and puts it onto the battlefield tapped.
Bellgrove Underpass shows the difference between ordinary and tapped entry.

Launch `card-game.exe "Graveyard Demonstration"` for Cairnkeeper's Call,
Ashvault Seal, Emberline Echo, and Ruin Ledger. They exercise returning a
creature, exiling a graveyard card, recasting at a different cost, and milling.

Launch `card-game.exe "Effects Demonstration"` to try Cinder Archive Note,
Vault Dispatch, Tinbody Weave, and Quiet Mandate.

