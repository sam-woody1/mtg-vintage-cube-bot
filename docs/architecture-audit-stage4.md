# Engine architecture audit, after Stage 4 (2026-12-12)

Taken after Stage 4 (247 of 552 cube cards playable, 6,415 engine checks), before Stage 5
(static effects, alternative costs, modes and choices, about 189 cards). The question: will the
architecture carry the remaining cards, and can it serve as the environment for training a model
to play? The earlier audit is in [architecture-audit.md](architecture-audit.md).

## Verdict

No rewrite is needed. The core game state is already the right shape for training. It is a
copyable value, uses object IDs, and is deterministic for a given seed. Every decision goes
through `current_decision` and `apply_game_action`, and legality can be checked without changing
the game. The fixes from the first audit have held through Stages 3 and 4.

Two changes inside the engine should happen before they get expensive:
1. **Design static abilities before Stage 5** (S1). This is the only place where waiting would
   force a real refactor later.
2. **Replace the eight amount flags and split `effect` up again** (S2). This is a medium-sized
   cleanup.

Training also needs five new layers on top of the engine (T1 to T5). They add code but change
nothing that exists. The biggest is listing the legal actions.

## Measurements

Release build, MinGW, one core, two 60-card cube decks. The machine was also running a full
mutation run, so these are lower bounds.

| What | Result |
|---|---|
| Copy a mid-game `Battle` | 2.1 µs |
| `is_legal_game_action` probe (it copies the game) | 1.9 µs |
| 200 games with the scripted demo pilot | 486 ms. All 200 finished, with 421,596 actions in total, about 870k actions per second. |
| Mutable global state in the engine | None, so parallel games in threads are safe |

Speed is not a concern. A trained policy's own computation will cost far more than the engine.

## What already works for training (keep it)

- **State is one value.** `Battle` holds everything, including its RNG. Card definitions are
  shared and never change (`card_ref`), so copying a game for search or rollouts is cheap.
- **One decision model.** `current_decision` says who acts and what kind of decision it is (18
  kinds). `apply_game_action` takes typed actions, and the CLI uses the same loop.
- **Actions name objects by ID**, so a recorded action means the same thing however zones are
  ordered. `replay_game` replays a game from its setup and seed.
- **Choice views are per viewer.** `*_for(b, viewer)` returns nothing to a player who may not
  see the choice.
- **The loader refuses bad data**, and mutation runs show that the tests notice wrong card
  rules.

## Gaps for training (new layers on top of the engine)

### T1. No list of legal actions (high; the biggest piece)

- Today the only way to find a legal move is to guess and check. `tools/replay_policy.cpp` tries
  actions until `apply_game_action` accepts one.
- Actions are combinations, so they can't be listed directly. A move may need targets, an X
  value, sacrifice or discard picks, or a mana allocation. Attacks pick a subset of creatures,
  blocks are an assignment, and library looks are an arrangement.
- **Fix:** add `legal_actions(b)` as a step-by-step choice tree. The player picks the card or
  ability, then each target, then X, then the costs. A model then picks from a short list at each
  step, instead of from an exponential space.
  - Build it from the checks that already exist (`is_valid_target`, `targets_needed`, cost
    checks). Check every finished leaf with `is_legal_game_action` in tests.
  - Add a consistency test with two parts. Every listed action must be accepted. Random actions
    that weren't listed must be refused.
- Attacks and blocks can be listed one creature at a time ("attack with this?"), so the subsets
  never need to be listed.

### T2. No observation for a player (high)

- `Battle` shows everything to whoever holds it. Three things need hiding.
  - `card_identity::id` never changes. It would let a model follow a card through a shuffle or
    into the opponent's hand.
  - The RNG is part of the state. A copy of the game predicts future draws.
  - Face-down exile (Memory Jar) is hidden only by the CLI.
- **Fix:**
  - `observe(b, viewer)`: a view with hidden cards removed, built from the knowledge records that
    already exist (`hand_seen_by_opponent`, `library_seen_by`, `face_down`).
  - `determinize(b, viewer, seed)` for search: shuffle the cards the viewer can't see among their
    hidden zones, and reseed the RNG.
- Test that a view never includes an unseen card's name or identity.

### T3. Spells are paid only from the mana pool (medium)

- To cast a spell, the player first activates mana abilities (`tap_action` / `mana_action`),
  then casts. That is how the rules work, but for a model it adds many steps per spell, and
  mistakes leave mana floating.
- **Fix:** an optional automatic payment. A planner chooses which mana abilities to activate
  while the spell is being cast (rule 601.2g activates them then). It offers only real
  differences, such as which land to keep untapped.

### T4. No environment wrapper or Python binding (medium)

- Training code usually runs in Python. There is no binding.
- **Fix:** a pybind11 module, or a small C API, with `reset(setup)`, `decision()`,
  `legal_actions()`, `step(action)`, `observe(viewer)` and `clone()`.
- Add a limit on actions per game. The engine has no turn limit and no loop draw. Scripted
  games finish by decking, but a learning policy can loop forever with free repeatable
  abilities.

### T5. Replays depend on the compiler (low; cheap)

- Shuffles use `std::shuffle` with `std::mt19937`, in three places: `zones.cpp`, `effects.cpp`
  and `library_look.cpp`. The standard leaves `std::shuffle`'s algorithm to each library.
  libstdc++ and MSVC differ, so a seed recorded on one compiler replays differently on another.
- **Fix:** one engine shuffle function (Fisher–Yates drawing from the engine's own generator),
  used everywhere. Add a test that pins the result for a known seed.

## Rules engine scaling

### S1. No static abilities, and Stage 5 depends on them (high; design before Stage 5)

- `continuous_effects` holds only effects created by resolved spells and abilities. Their
  filter is narrow: type, color, keyword and controller. It doesn't use the target filter
  language, so it can't say "other", subtypes or power bounds.
- There is no table for static abilities of permanents ("Other Dwarves you control get +1/+0").
- Rules that change the game's rules are hard-coded:
  - One land per turn (`battle.cpp`, `lands_played_this_turn >= 1`).
  - No cost changes.
  - No "can't cast", "can't attack" or "attacks each combat if able".
  - No "doesn't untap", no "can't gain life".
- Stage 5 needs all of this, and the deferred Stage 4 cards are waiting on it: Magda,
  Rabblemaster, Mana Vault, Fastbond, Screaming Nemesis, Surrak. Most of Stage 5's ~189 cards
  have a static ability or a rule change.
- **Fix (design before Stage 5's first part):**
  - A `card_static_abilities` table, active while the source is on the battlefield, or in
    another zone for cards that work from there.
  - **Characteristic statics** fed into the layer system that already exists each time it
    computes, not stored. They use `target_filter` (with `another` and `you_control`) and
    timestamps (rule 613.7). Dependency ordering (rule 613.8) can wait until a cube card needs
    it.
  - **Rule hooks** asked at fixed points:
    - `max_land_plays(player)`
    - `cost_adjustment(spell or ability)`
    - `can_cast / can_attack / can_block / must_attack`
    - `untaps_during_untap(permanent)`
    - `can_gain_life(player)`
    - draw replacements, which `timed_draw_rules` already partly covers
  - Build each hook when its first card arrives, but agree on the shape first.
- This is the one item that turns into a refactor if it's added card by card.

### S2. `effect` has grown back (medium; before or early in Stage 5)

- `effect` has 49 fields, and there are 62 actions (43 at the first audit).
- Eight booleans choose where an amount comes from (`amount_is_x`,
  `amount_is_target_mana_value`, ... `amount_is_count`). Only one may be set, and the same long
  OR of all eight is written out in `resolution.cpp` and the loader. Adding a source means
  updating every copy, and Stage 4 part 2 hit exactly that bug.
- Token settings (`token_card_id`, `token`, `token_tapped`, `token_attacking`) and delay settings
  (`delay_step`, `delay_your_main`) are loose fields for single actions.
- A new action touches about six places:
  - the enum
  - the name table
  - the `validate_effect_action` case
  - the "takes no target" lists
  - the pass-through list in `apply_effect`
  - its `resolve_instruction` case
- **Fix:**
  - One `amount_source` enum with its parameters.
  - Move the token and delay settings into the existing `effect_details` variant.
  - A per-action table (name, target rule, validate, resolve), so a new action is one entry.
  - Do it as its own commit, with the full suite and mutation runs passing before and after.

### S3. A list in `Battle` for each feature (low to medium; with S1)

- `Battle` now has a separate list for each of these:
  - cast permissions
  - continuous effects
  - delayed triggers
  - linked exiles
  - turn triggers
  - extra turns
  - damage prevention
  - timed draw rules
  - last known power

  It also has six paused-state `optional`s. Each list ends in its own way at cleanup.
- Stage 5 adds more durations: "until your next turn" and "for as long as".
- **Fix:** when S1 lands, give timed effects one shared duration type and one expiry pass.
- `last_known_power` (now part of `Battle::departed`) is never cleared. That is harmless now, but cheap to cap.

### S4. The loader is one 2,262-line file (low)

`cards.cpp` holds parsing, the trigger loader and every validation rule.
`validate_effect_action` alone is about 420 lines. Split it by area when S2's action table
moves the per-action checks out.

### S5. Test fixtures are still copied (low)

Each Stage 4 test file defines nearly the same `fixture` struct (`field`, `cast`, `counters`,
`next_upkeep_of`, `index_of`). Move one into `test_support.h`.

### S6. A test failed once without explanation (low)

- One ctest run in five failed one test while the machine was busy. The failing test's log was
  overwritten before it could be read.
- The rejection tests write `cards.rejection-test.db` beside the build's `cards.db`. The build
  folder is inside OneDrive, and a sync lock on that file is a likely cause, but this is not
  confirmed.
- **Fix:** keep build folders outside OneDrive, or exclude them from sync, and give the scratch
  database a unique name per run.

## Status (2026-12-12)

- **T5 done.** `rng.h` holds the engine's own `below` (rejection sampling) and `shuffle`
  (Fisher–Yates). Every shuffle and random pick uses them, and `tests/rng_tests.cpp` pins the
  results for known seeds.
- **S5 done.** `game_fixture` in `test_support.h`. The Stage 4 part 3-5 test files use it.
- **S6 mitigated.** Each run's scratch database has its own name (label and process ID), and a
  locked copy is retried. The build folders are still inside OneDrive. Repeated ctest runs are
  logged to look for the failure again.
- **S1 started.** [static-abilities-design.md](static-abilities-design.md) sets the shape.
  Stage 5 part 1 built characteristic statics in the layer system, the first four rule
  queries, and the delirium condition, with Thalia, Dragon's Rage Channeler, Goblin Rabblemaster
  and Fastbond. Real timestamps between statics and timed effects wait for the first static
  that sets P/T or changes types: the loader refuses those until then.
- **S2, S3, S4 and T1-T4 are still open.**

## Recommended order

| When | Work | Size |
|---|---|---|
| Now (cheap) | Engine-owned shuffle (T5), build folders out of OneDrive (S6), shared test fixture (S5) | Small |
| Before Stage 5 | Static ability design (S1); `amount_source` and an action table (S2) | Medium |
| Before training starts | Player observation and determinization (T2), then the legal action tree (T1), automatic mana payment (T3), Python binding with an action limit (T4) | Medium to large |
| With S1 | One duration and expiry model (S3), loader split (S4) | Small |

The training layers (T1 to T4) can be built in parallel with Stage 5, because they sit on top of
`game_actions` and don't change the rules core. Each new card mechanic then only has to keep the
legal action consistency test passing.
