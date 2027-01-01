# Rules audit

## Known limits

The December 2026 audit had 13 `LIMIT` entries. The [updated table](rules-audit-rules.tsv) has 11 after
fixing simultaneous Equipment detachment and testing backup on a copy. The remaining entries include
overlapping rules, assumptions about the cube and cases without a dedicated test.
For example, three entries describe the same shortcut for casting copies of prepared spells.

### Training

- **Move selection.** [`legal_game_actions`](../card-game/legal_actions.cpp) returns a deterministic menu. It can
  omit legal moves, including different ways to pay for a spell or order cards on the bottom of a library.
  The [limits](../card-game/game_actions.h) include 256 attack declarations and 256 block declarations per decision.
  Larger X values are sampled above 20.
- **Building a move.** The [`move_builder`](../card-game/move_builder.cpp) lets players choose targets, make mana,
  spend specific colours, order cards and assign blockers individually. It splits large payments into ranges
  and large mode sets into individual choices. Tests reach the last of 184,756 mode sets. The [trigger check](../card-game/stack.cpp)
  also considers modes beyond the flat menu's first 96 combinations. Automatic payment searches still have budgets.
  Speculative checks can keep a choice whose legality is uncertain and backtrack if it fails. Every completed
  move is validated. Repeated extra costs such as replicate are limited to 1,000 payments.
- **Move listing cost.** Across 100 games with uniform random moves (seeds 1–100, up to 30 turns), listing moves took about 81%
  of the combined C++ time for listing, building player views and applying actions. The sample included 79,097
  player decisions. It excludes Python serialization and model inference.
- **Game length.** [Loop detection](../card-game/endless_loops.cpp) handles forced repeats, some forced increases
  and avoidable repeats. It resets each turn. The comparison interval grows to 2,048 actions. A player can keep
  choosing to change the position, for example by gaining life. Cap decisions per game and record a cutoff separately
  from a draw.
- **Private information.** Give each seat its own [`view_for`](../card-game/player_view.cpp) observations and history.
  Raw `Battle` contains both libraries and hands. Keep request IDs and the timing of private prompts out of the other
  seat's inputs. [Hand memory](../card-game/zones.cpp) separates confirmed hand cards from earlier observations.
  After a secret library return or foretell, the viewer retains the previously seen names and a lower bound
  on how many remain. The record has no object IDs or probabilities. A full reveal or empty hand clears it.

[Regression tests](../card-game/tests/exact_rules_tests.cpp) cover mana during casting, combat choices, loops,
private graveyard ordering and simultaneous entries. The [knowledge tests](../card-game/tests/rules_audit/knowledge_s1_a.inc)
compare what opponents see after different hidden choices.

### Rules and card interactions

- **Graveyard order.** With [`always_order_graveyard`](../card-game/graveyard_order.cpp) enabled, the owner
  orders differently named nontoken creature cards entering their graveyard together. This covers later access to
  Corpse Dance or Shallow Grave without revealing an opponent's hidden copy. Legacy setups ask only when the
  owner already has or knows about an order-sensitive card.
- **Equipment.** [Simultaneous deaths](../card-game/tests/equipment_tests.cpp) use the creature's power before
  illegal Equipment detaches. A creature that dies on the next check uses its power after detachment.
- **Backup.** [A copy of Death-Greeter's Champion](../card-game/tests/rules_audit/r5_kw5.inc) created by
  Reflection of Kiki-Jiki passes on double strike with backup. The copy's extra haste stays with the copy.
- **Simultaneous entries.** [Timestamps](../card-game/zones.cpp) put the active player's permanents first.
  For permanents entering together under one player's control, the engine uses batch order. The audit found no
  pair in this cube where choosing the order changes the outcome.
- **Figure of Fable.** When the [ability resolves](../card-game/resolution.cpp), the creature gains protection
  from the ability controller's opponent. It stays protected from that same player if control changes.
- **Token names.** [Some tokens](../card-game/cube_abilities.sql) use distinct internal names such as White Cat
  and White Soldier. The audit found no gameplay difference with these cards.

## What was checked

The December 2026 review covered two-player games with this cube. The counts below include the follow-up checks.

- **Every rule.** All 3,183 numbered rules of the Comprehensive Rules (November 6, 2026) have a verdict and a
  line of evidence in [rules-audit-rules.tsv](rules-audit-rules.tsv).
- **Every card.** All 552 cards of the first list were compared with their Oracle text, clause by clause:
  [rules-audit-cards.tsv](rules-audit-cards.tsv).
- **What a training program sees.** The listed actions, the records of known cards, object IDs, shuffles, replay.

| Verdict | Rules | Cards |
|---|---|---|
| Right (`OK`) | 1,060 | 566 |
| Was wrong or missing, now fixed (`FIXED`) | 127 | 96 |
| Cube-specific approximation or untested edge case (`LIMIT`) | 11 | 0 |
| Only a definition (`DEF`) | 413 | |
| Can't come up with two players and these cards (`NA`) | 1,572 | |

The table includes the 110 cards added for the MTGO Vintage Cube on 2026-12-27 (`add` in the card table). They came
after the audit: each has a test and was read twice against its text by whoever wrote it, not by separate auditors.

`OK` means the behaviour was tested, or the code was read against the rule; the evidence says which. A `FIXED` row may describe the original failure. IDs such as `r2-5` name a finding.

## What was fixed

The ones most likely to have skewed training or a benchmark come first.

**The action list and hidden information**
- Long lists of targets favoured one seat. Both seats now get the same choices.
- Half of the ways to put cards back with Brainstorm or Jace were never listed. Attacks split between the
  player and a planeswalker, many attacks and blocks, most damage splits, and X above 10 were missing too.
- Delve wasn't offered when a tax raised the cost.
- An object ID told a client where a hidden card was in the deck list. IDs are now dealt out again at each shuffle.
- "Choose a card name" listed exactly the names in the two decks. `Battle::name_pool` now sets the list.
- Revealed and returned cards weren't recorded as known, and Headliner Scarlett exiled its card face up.

**Casting**
- Adventures, modal back faces and the second half of split cards could be cast only from hand. Now any
  face can be cast from every zone a permission reaches.
- Alternative costs work with retrace, Lurrus and Serra Paragon. X counts in mana value on the stack (Mana Drain).
- Teferi, Time Raveler now stops casting during a resolution. Lion's Eye Diamond needs priority.
- A trigger from a mana ability no longer blocks the spell the mana was for.

**Copies and tokens**
- Token copies keep their back face and prepare spell, and make their "as this enters" choices.
- Tokens that enter attacking may attack a planeswalker.
- Dauthi Voidwalker no longer exiles tokens, which had stopped them from dying.

**Combat, layers and state-based actions**
- Equipment falls off a creature with protection from it. Deathtouch damage counts only since the last check.
- "Player or planeswalker" damage triggers see planeswalkers. Lifelink counts one gain for each source.
- Effects apply in timestamp order within a layer, and characteristic-defining power and toughness work in every zone.
- Last known information is used for an object that has left (lifelink, saddled, X, attachments).

**Single cards**
- "Target opponent" is a real target on Duress, Elite Spellbinder, Deep-Cavern Bat, Tidehollow Sculler and others.
- An unrestricted tutor can't fail to find. A discard that is exiled instead still counts as a discard.
- Generous Plunderer, Barrowgoyf, Reckoner Bankbuster, Mana Vault, Etali, Shelldock Isle, Caustic Bronco,
  The Sensational She-Hulk, Superior Spider-Man, Cloak and Dagger and others: see the card table.

## Hunting rare bugs

A second round, after the audit, looked for bugs that need an unusual mix of cards.

| Method | How much | Found |
|---|---|---|
| Comparing with Forge ([tools/forge_compare](../card-game/tools/forge_compare/README.md)), and official rulings turned into checks | thousands of random boards; the cards' rulings | about 25 bugs at first, 3 in later rounds, none in the last two (5,000 boards) |
| Random games built around every pair of cards (`fuzz_games --decks pairs`) | 152,628 pairs | no crash or broken state |
| Rare combinations worked out by hand from the rules | groups `combos` to `leftovers` | about 30 bugs |
| Listing every legal action by brute force | 372,000 decisions | 3 gaps in the list |
| Doing the same thing in a different order or from the other seat | 948,300 pair cases, about 101,000 random events | 3 bugs |
| Every ability with its source or target leaving, changing hands or changing form while it waits | about 100,000 comparisons | none by comparing, 4 by reading the code behind it |
| Reading every line of the rules code, each suspicion proved by a probe | about 12,800 lines | 18 bugs |
| The same again by fresh readers | the same files | 4 bugs, all needing rare combinations |
| Every card's data read against its exact text | all 552 cards | none |
| What each player may know | every place that moves or shows a hidden card | 7 bugs |
| Random games with every hidden card swapped: the choices offered must not change | 31,146 decisions | none |
| Random games comparing options that look the same from outside: the opponent must learn the same | 877,000 decisions, 382,000 pairs | 1, in the fix for the row two above |
| Situations from randomly drawn cards, predicted from the card texts first | 160, and 14 harder ones | none in the 160, 1 in the 14 |

The fixes most likely to matter in play: Atraxa's best picks are always listed, moves made while another waits for a
choice are no longer lost, a borrowed creature goes home before anything else is checked, and cost reductions cover X.
Fable of the Mirror-Breaker and Tersa Lightshatter no longer show the opponent the hand, Doomsday no longer gives away the
order of the library, and protection from colorless (Giver of Runes) no longer stops colored spells. When a player puts
cards from hand back on the library (Brainstorm, Jace, the Mind Sculptor), the opponent no longer learns which ones.

## The MTGO cube and the gaps closed with it

The audit had listed these as known limits, though the rules ask for them. They were closed on 2026-12-27.

- **Companion** (702.139): a companion waits outside the game and can be put into hand for {3}, once.
  Lurrus, Lutri and Zirda check the starting deck.
- **Costs are locked in** (601.2f). Sacrificing something for mana no longer changes the cost already calculated.
- **Mulligans go in rounds** (103.5): both players decide before anyone takes another mulligan.
- **Miracle** (702.94): the player decides whether to reveal the card, and the opponent learns nothing if not.
- **"Remove a counter"** as a cost: the player chooses which kind.
- **Conceding** (104.3a): a harness calls `lose_game`. It is never a listed action.

The new cards brought phasing, foretell, emerge, unearth, bargain, gift, impending, Roles, job select, collect evidence
and connive on a creature that has left. Tarfire brought the card type Kindred, which the draft simulator had no name for:
describing the card crashed it. That is fixed.

## Simplifications removed on 2026-12-28

- **Mana while casting** (601.2g, 602.2b): mana abilities can be used after a spell or ability is announced and its cost is
  fixed, so a creature can be targeted and then sacrificed for the mana. Making the mana first still works.
- **Proliferate** (701.34a): the player chooses which players with counters get another of each kind.
- **Building moves.** The step-by-step builder added choices beyond the capped menu. In sampled positions,
  [`fuzz_games --compare`](../card-game/tools/fuzz_games.cpp) checks that each listed move's result is reachable
  with the builder. It disables mana generation during payment for this check and skips searches over 1,500 moves.
  This comparison cannot establish that every legal move is available.
- **Endless loops** (104.4b). The engine starts watching after 100 consecutive response actions or 300 actions
  within one turn. A detected forced repeat ends the game in a draw.

A second round that day addressed several more cases.

- **Order in the graveyard** (404.3): the owner of several creature cards put into a graveyard together chooses their
  order, which only Corpse Dance and Shallow Grave look at. So a player is asked only if they own one of those or have
  seen one, and the opponent isn't shown that they were asked.
- **Loops somebody could stop** (733.3 to 733.6): after 300 actions in one turn, a position that comes up again bars the
  choice that led around: the active player has to choose differently, or the other player if the active one had no
  choice in it. Passing and declining are never barred. Untapping Basalt Monolith with its own mana for ever is over now.
- **Loops that only gain** (733.4): a loop without choices in which only life, mana, energy, experience or +1/+1 counters
  grow is a draw too, after 50 rounds.
- **Tamiyo, Collector of Tales** can name a card its controller doesn't have ("any other name").
- **Timestamps** (613.7m): of permanents that enter together, the active player's are older.
- Several notes in the tables were out of date and have been corrected; the engine had those rules right already.

## Engine audit, 2026-12-31

- Fixed: a keyword that a permanent has only from a counter (flying, hexproof, lifelink, ...) was missing from its
  current characteristics while no continuous effect was in play, so "creature with flying" filters and `view_for`
  didn't see it. Probe `layers_r`. Five recorded games changed because of it, only in the listed keywords.
- Characteristics are worked out only as far as a question needs, and refused candidate moves reuse one trial copy of
  the game. The ten `last_known_*` maps are one record, `last_known`, in `Battle::departed`.
- 400 random games (333,030 actions) list the same moves and reach the same states as before. Damaged and random
  moves were tried under AddressSanitizer and UndefinedBehaviorSanitizer: none changed a game they were refused in.
- Not read line by line in this round: the card loader (`cards.cpp`), the command line game (`main.cpp`) and `draft/`.

## Tests

The latest local run passed **41 of 41 CTest cases**. The engine reported 19,444 passes and zero failures.
The 29 [rules audit groups](../card-game/tests/rules_audit/README.md) ran 295 probes and reported 8,143 matching
checks with zero differences. The build used MinGW GCC 14.2 with `-O1` on Windows. GCC warned about possible
uninitialized values in stack data and a possible overflow when copying blockers in the audit tests.
The larger random, card-pair and mutation campaigns below are historical results.

| December 2026 runs | Result |
|---|---|
| Release build | no warnings |
| CTest | 40 of 40 pass |
| Engine tests | 19,402 checks, 0 failures |
| Rules audit suite | 8,023 checks, 0 failures |
| Random games | 1,320 games of up to 40 turns before the new cards, 720 of up to 30 turns with them, 0 failures |
| Random games with every move built step by step, or comparing the builder with the list | about 1,850 games of up to 30 turns, 0 failures |
| Every pair of cards | 152,628 short games before the new cards, then all 66,825 pairs that include one, 0 failures |

The audit suite holds the checks made during the audit, so the fixes stay fixed. It includes 4,000 random combats
compared with a second combat model, about 130 actions that must be refused, and 56 recorded games in which every
listed action and every state must stay the same.

## Mutation testing

This was done before the 110 new cards and hasn't been run again.

A mutation breaks one thing on purpose; a test should then fail.

**Card rows** (`tools/mutate-cards.mjs --auto`). 4,270 mutations in that run, 4,268 caught. Before the audit 66
of 4,267 went unnoticed. The last two change nothing: they delete the row that makes Nissa's land or Iron Man Armor
0/0, which a noncreature already is.

**Engine conditions** (`tools/mutate-engine-auto.mjs`, new). 7,455 mutations, one for each part of each condition:

| | |
|---|---|
| Noticed by the tests in the full run | 4,931 (66%) |
| Noticed afterwards by the tests written for the gaps | 44 more |
| Noticed by the recorded games, tried on 1 in 8 of the rest | 28 of 307 (9%), so about 220 more in all |
| Not noticed, by that estimate | about 2,250 (30%) |

The source lines of the unnoticed ones were read, except part of the action lister's and a few small files'. Most
can't change a game: a null check whose caller has already checked, a list that is filtered twice, a shortcut for
speed. The real gaps found that way got tests, and those tests found no new engine bug. Some gaps surely remain.

The [handwritten mutations](../tools/mutate-engine.mjs) depend on exact source text. A fresh check of the
1,103 patterns found 789 unique matches, 284 missing and 30 ambiguous. This checks whether each edit can be
applied. It does not measure how many mutations the tests catch.

