# Comparing the engine with Forge

[Forge](https://github.com/Card-Forge/forge) is an open source Magic engine with its own rules code and card
scripts. This tool has Forge play random turns from random boards of cube cards, writes down every state, and
checks that this engine can go from each state to the next.

Forge is licensed under the GPL-3.0. None of it is in this repository: download it to run the comparison.

- `ForgeTraces.java` runs inside Forge. For each seed it deals a board, takes random actions for the player whose
  turn it is and random responses for both players, and prints each action with the state after it.
- `compare_forge.cpp` sets up the same board here, applies the same action and searches the choices the rules
  leave open (targets, modes, order, payments) for a way to reach Forge's state. If there is none, it prints
  what differs.
- `build.sh` builds `compare_forge` from a copy of the engine that sorts a library after shuffling it, as
  `ForgeTraces` makes Forge do, so that both draw the same cards.

## Running it

With a Forge 2.0.x desktop release unpacked in `forge/` and JDK 17:

    sh build.sh OUT
    javac -d classes -cp forge/forge-gui-desktop-*-jar-with-dependencies.jar ForgeTraces.java
    cd forge
    java -cp "../classes;forge-gui-desktop-...jar" ForgeTraces cube_implemented.txt FIRST COUNT traces.txt
    OUT/compare_forge traces.txt --db cards.db

(Java 17 also needs `--add-opens` for `java.desktop/java.beans`, `java.base/java.util` and `java.base/java.lang`.)

## Reading the result

A difference is a question, not a verdict: look the rule or the card's official ruling up. Most of the
differences left come from the comparison itself. It says `too large` when the choices can't all be tried
(`--nodes` raises the limit). Known differences that aren't bugs here:

- Forge makes some triggers optional or picks for the player (Uro's attack trigger, random discards).
- Convoke, improvise and waterbend taps, and which mana paid for a spell, aren't in the traces.
- Forge skips additional costs on some alternative and free casts (Bitter Triumph, Bone Shards), and lets Bolas's
  Citadel or Urza combine with a second alternative cost.
- Forge gives X other values under Lurrus's or Serra Paragon's permission.
- Forge may crew with more creatures than needed, skips Tidehollow Sculler's exile at times, keeps Emperor of
  Bones' haste differently, and lets Wishclaw Talisman fail to find.
- Dig Through Time's order on the bottom, Pyrokinesis' division and attacks split many ways can lie outside the
  capped list here.
- Forge loses the mana value of a creature that entered as a copy to Death; the card's own counts (Reanimate's ruling).
- "Only twice each turn" counts (Nadu) from before the compared step aren't in the traces.
- A second combat without blocks, after a first one with blocks, is reported as "no way to do all of this".
- Forge counts too much for Sunfall when an Incubator token was turned into a creature in response, and copies
  Superior Spider-Man's own card instead of what he entered as (Fractured Identity).
- Forge's Remand doesn't counter a spell that exiles itself as it resolves.

Each real bug found this way has a test in `tests/rules_audit/found.inc`.
