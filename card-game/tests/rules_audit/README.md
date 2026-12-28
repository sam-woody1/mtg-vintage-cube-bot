# Rules audit suite

`rules_audit_tests` checks the engine against the Comprehensive Rules and against the text of the 552
cards of `CubeList.txt`. [docs/rules-audit.md](../../../docs/rules-audit.md) says what was audited and found.

Each `.inc` file is a probe: it sets up positions, prints one line for each check and is run by its
`group_*.cpp`. A line that starts with `ok` is right; `DIFF`, `FAIL`, `WRONG` or `BUG` is a failure.

| Group | What it covers |
|---|---|
| `c1` to `c5` | the cube's cards, in the order of `CubeList.txt` |
| `r1` | rules 100 to 408 |
| `r2` | rules 500 to 514, the combat keywords, 703, 704 and 720 to 734; 4,000 random combats against a second model |
| `r3` | rules 600 to 609, 700 and 705 to 723 |
| `r4` | rules 610 to 616 and 701 |
| `r5` | rule 702 and the rules it needs from 705 to 713 |
| `cards` | exact amounts that no other test noticed when they were changed |
| `listing` | what a training program sees: listed actions, object IDs, known cards, shuffles |
| `gaps` | refused actions, rules that hold for one player only, and amounts exactly at their limit |
| `found` (part of `gaps`) | one check or more for each bug found by comparing with Forge, by reading the official rulings and by playing every pair of cards |
| `combos` | about 150 situations in which two or three cube cards meet in an unusual way, found by hunting for bugs in combinations |
| `layers`, `fights`, `pauses`, `texts`, `leftovers`, `grids` | about 550 more such situations: effects on effects, copies and linked cards; combat, triggers and paying; moves that wait for a choice; rarely used wordings |
| `samples1`, `samples2` | 138 situations from randomly drawn card triples, predicted from the card texts before running them |
| `leaving` | the source or target leaves, or changes hands, while its ability waits on the stack |
| `reading` | found by reading the engine line by line: wrong player, stale values, protection, copies of triggers |
| `knowledge` | what a player may know: seen hand and library cards, face-down exile, and random games where every hidden card is swapped |
| `views` | what `view_for` shows each player: its contents, and random games where every hidden card is swapped or a hidden choice made differently |
| `recorded` | 56 seeded games of random cube cards that must stay exactly the same |

The `recorded` games play 20,520 actions and offer the engine 53,000 slightly wrong ones. A hash of every listed
action, every answer and every state is kept for each game, so any change in behaviour shows. If a change to the
engine is meant to alter them, look at one game first (set `AUDIT_TRACE` to a folder and compare the files of both
versions), then run `rules_audit_tests recorded` with `AUDIT_RECORD=1` and put its lines in `recorded_games.inc`.

From the build directory:

    rules_audit_tests                    # everything
    rules_audit_tests r2 c2_f            # one group, one probe
    set AUDIT_VERBOSE=1                  # show the checks that pass too

CTest runs every group as its own test (`rules_audit_<group>`), so they run side by side with `-j`.

To add a probe, write `name.inc` with a `probe()` function, include it in a namespace of its own in a
`group_*.cpp`, and list it there.
