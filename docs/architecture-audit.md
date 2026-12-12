# Engine architecture audit (2026-12-11)

Taken after Stage 2 part 4 (160 of 552 cube cards playable, 4,244 engine checks), before
Stage 3 (keywords, counters, tokens and combat).

## Status (updated after the refactor)

| Item | Status |
|---|---|
| 1. Paused choices | Done: one choice variant, a yes/no choice for "you may", follow-ups as a queue, CLI on `current_decision`. Game event choices still use `event_choice`. |
| 2. Columns by name | Done. Mechanics keep using columns on `card_effects` for now. |
| 3. Effect special cases | Done: `effect_details` variant, a five-field constructor, and one `resolve_instruction` switch. Each action's resolve step still lives in `apply_effect`. |
| 4. `validate_card` | Done: split into card shape, events, filters, and one `switch` case per action. |
| 5. Copying a game | Done: shared `card_ref` definitions and a Release default. A copy takes 1.7 µs instead of 25. |
| 6. Positions and IDs | Done for game actions. The engine's positional functions remain for the CLI and tests. |
| 7. One player | Done for 1v1: APNAP draws and discards, simultaneous discards after the choices, and batched mills. |
| 8. Trigger events | Done: general game events matched against trigger conditions (`card_triggers`). |
| 9. Test helpers | Done, plus `tools/mutate-cards.mjs --auto` and an oracle cost check. |
| 10. Minor | The pause/continue difference is gone. `opponent` is still not a real target. |

The findings below are as written before the refactor.

## Verdict

The engine is sound. Rules behaviour is well tested and nothing here is a correctness bug.
The strain is in how new mechanics are added: each one touches many files, and the parts
that will see the most new work in Stage 3 and later (choices, effect data and triggers) are
the ones that scale worst. Fix two of them before Stage 3, a third before the bot does
search, and plan the rest as part of the stages that need them.

## What is working well (keep it)

- **Object identity follows the rules.** A card gets a new object ID each time it changes zone
  (rule 400.7). Stack targets are stored by object ID (`stack_target`), not by position.
- **Zone moves are batched.** `move_cards_simultaneously` applies replacements and pauses for
  their choices. Every new mechanic so far has reused it.
- **The loader refuses bad data.** 142 checks in `cards.cpp`, with tests that confirm bad rows
  are rejected.
- **Tests catch broken behaviour.** Every card has a behaviour test, and mutation runs show the
  tests notice when a card's rules are wrong.
- **Hidden information is per player.** Library searches, looks and hand choices are only
  visible to the player who chooses.

## Findings, most urgent first

### 1. Paused choices have no shared model (high; before Stage 3)

Evidence:
- Choices that resolve during a spell each have their own type: library search, library look
  and hand choice. Each has its own request struct, its own slot in `resolution_progress`, and
  its own early return in `resume_resolution`.
- Game event choices use one `event_choice` type. `choose_game_event` works out what is
  being answered by checking five `Battle` fields in turn: `pending_mana_choice`,
  `pending_legend_rule`, `pending_draws`, `pending_damage` and `zone_moves`.
- Zone replacement, trigger, mulligan, combat and cleanup discard choices each work their own
  way. `decision_kind` has 14 values.
- Adding the hand choice meant changing 8 existing files: `stack.h`, `resolution.cpp`,
  `game_actions.h`, `game_actions.cpp`, `tools/replay_policy.cpp`, `main.cpp`, `CMakeLists.txt`
  and `effects.cpp`. It also needed 2 new files.
- The CLI (`main.cpp`) doesn't call `current_decision`. It repeats the same order of checks by
  hand: zone choice, event, search, look, hand, trigger, priority. The two lists can drift
  apart without any test noticing.
- What happens after a pause is tracked by one-off flags: `shuffle_after_zone_move` and
  `cleanup_after_zone_move`, read in `continue_after_game_event`. Every new "after the move,
  do X" needs another flag.
- Optional actions are built separately for each mechanic (`search_optional`,
  `look_optional`). **120 of the 392 remaining cube cards say "you may"**, and more need
  modes (13), piles or sacrifice choices (77 mention sacrifice).

Cost of leaving it: every one of those mechanics repeats the 8-file change, and the CLI's copy
of the order gets riskier each time.

Fix:
1. Make the CLI loop dispatch on `current_decision` (small, and safe to do on its own).
2. Replace the three resolution choice slots with one `std::optional<resolution_choice>`: a
   variant of search, look and hand requests. That gives one place for the early return, the
   "who chooses" check and the `decision_kind` mapping.
3. Add a general "yes or no" choice as the first new user of that variant, for "you may", and
   move `search_optional` and `look_optional` onto it.
4. Later, move the one-off continuation flags into the paused request itself, so it records
   what happens next.

### 2. Effect rows are read by column number (high; cheap)

Evidence:
- `card_effects` has 29 columns. 22 optional columns are added to the SELECT from a list in
  `load_all_cards`, and the readers use fixed numbers (`read_look` reads 23 to 27 and
  `read_effect_row` reads 17 to 20).
- Putting a new name in the middle of that list would quietly shift every column after it.
- There are already signs of strain: I reused `look_filter` for `discard_chosen`, because
  adding another column meant another fixed number.
- The loader still has fallbacks (`NULL AS name`) for databases without newer columns, but
  `cards.db` is always rebuilt from the SQL files. That fallback code is unused.

Fix:
- Read columns by name: build a name-to-index map once per query, and drop the fallbacks.
- Then decide how new mechanics store their settings. Choose between more columns on
  `card_effects`, separate tables per mechanic (as `card_zone_replacements` already does), or
  one checked JSON column. Separate tables match what the project already does.

### 3. Effects grow by special cases (medium; during Stage 3)

Evidence:
- There are 43 effect actions.
- `apply_effect` has 35 cases, and `resume_resolution` handles 7 actions itself before
  falling through to `apply_effect`.
- `effect` carries a field for each mechanic: `search`, `temporary_cast`, `continuous`,
  `mana`, `look` and `card_choice`, plus `filter`.
- Tests build `effect` by field position, so every new field has to go at the end.

Fix:
- Give each action a handler that holds its loader checks and its resolve step. New Stage 3
  actions start there, and older ones move over when they are next touched.
- Group the per-mechanic fields into one variant.
- First step: stop building `effect` by field position in tests.

### 4. Loader validation is one 163-line function (medium; with item 3)

Evidence: `validate_card` (lines 828 to 991 of `cards.cpp`) mixes the rules for every action
in one if-chain.

Fix: move each action's rules into its handler from item 3. The rejection tests stay as they
are and confirm nothing was lost.

### 5. Copying a game copies every card definition (medium; before bot search)

Evidence:
- `card_instance` holds a full `card` by value, including the name, the rules text and the
  effects vector. `sizeof(card)` is 568 and `sizeof(effect)` is 384, before any heap memory.
- `is_legal_game_action` copies the whole `Battle` for every legality check.
- A scratch benchmark measured one `Battle` copy (two 40-card decks) at **about 20 µs**.
  CMake has no build type set, so that build is unoptimised, and a release build would be
  faster. Cube cards carry more effects than the starter deck used here.

Cost: a bot that tries many moves per decision copies the game thousands of times, and most
of that work is copying card text that never changes.

Fix:
- Share card definitions that never change (`std::shared_ptr<const card>`, or an index into
  a card table) and keep only per-object state in each instance. Changes to a card during
  play already go through continuous effects.
- Default `CMAKE_BUILD_TYPE` to Release for the tools.

### 6. The public API mixes positions and object IDs (low to medium)

Evidence:
- `play_card` and `discard_action` use hand positions, and `target{player, permanent_index}`
  uses battlefield positions.
- `activate_ability`, `cast_from_graveyard` and all the new choices use object IDs.

Cost: a recorded action or a bot's plan that uses positions breaks when a list is reordered.

Fix: move game actions to object IDs over time. The CLI can keep converting from positions.

### 7. Effects mostly assume one player (low now; grows)

Evidence:
- A draw batch (`draw_batch`) handles one player, which is why Wheel of Fortune uses two draw
  rows.
- Hand choices also handle one player, and `each_player` is allowed only on `discard_hand`.
- 14 remaining cards say "each player". Liliana of the Veil and Balance need choices made in
  turn order (active player first).

Fix: once item 1 exists, queue one choice per player in turn order. Do this when the first of
those cards is built.

### 8. Trigger events are a fixed list (design needed at Stage 3 start)

Evidence:
- `effect_event` has 11 events, collected at four places (upkeep, attacks, zone triggers and
  the stack).
- **124 remaining cards say "whenever"**, mostly with conditions ("whenever you cast a
  noncreature spell", "whenever you discard", "whenever ~ deals combat damage").

Fix: before Stage 3, design a general event (what happened, to which object, controlled by
whom) and match it against a trigger's conditions, reusing the target filter language.
Adding one enum value per trigger won't scale to 124 cards.

Done: `trigger_condition.h` describes what an ability waits for (event, subject, player, zones,
step, Nth this turn) plus a target filter on the event's object. The engine raises one
`game_event` per happening (`engine_detail::raise_event` in `triggers.cpp`) at the zone-change,
cast, step, draw, discard, land-play and attack points, and every matching ability triggers with
its source and event object recorded. The 11 old events are presets of the same matcher, so no
existing row changed. Combat damage, sacrifice, becoming a target and counters are still to add
as events when Stage 3 and 4 cards need them.

### 9. Test helpers are copied between files (low; cheap)

Evidence:
- 11 test files define their own fixture struct.
- 6 files define `report`, 4 copy the "edit a database copy and expect a rejection" loop,
  and 2 define `pool_of`.
- Mutation runs are written by hand as shell loops each time.

Fix:
- Move the shared helpers into `test_support.h`: a fixture, setting a hand or library top,
  pools, and the rejection loop.
- Add a script (for example `tools/mutate-cards.mjs`) that runs a checked-in list of
  mutations for each stage. Mutation testing can then be repeated, not just reported.

### 10. Minor

- `opponent` is not a real target ("target opponent" is treated as "an opponent"). No cube
  card gives a player hexproof or shroud, so this is fine for now. Revisit it if one is added.
- Most recently added effects pause or continue in slightly different ways. For example, the
  hand choice checks `pending_game_event` while library look checks `zone_moves`. Both
  behave correctly today, because `resume_resolution` checks `pending_game_event` again
  itself. Item 1 removes the difference.

## Recommended order

| When | Work | Size |
|---|---|---|
| Now | CLI uses `current_decision` (1.1), loader reads columns by name (2), shared test helpers and a mutation script (9) | Small |
| Now, before Stage 3 | One resolution choice variant and a yes/no choice for "you may" (1.2 and 1.3) | Medium |
| Start of Stage 3 | Design the general trigger event (8) | Design |
| During Stage 3 | Action handlers with their own checks (3 and 4), adding new actions there first | Ongoing |
| Before bot search | Shared card definitions and a Release build (5), actions by object ID (6) | Medium |
| When needed | Choices for each player in turn order (7) | Small, after 1 |

Each refactor should be its own commit, with the full suite and a card-row mutation run
passing before and after, so behaviour is shown not to change.
