# mtg-vintage-cube-bot

The C++ engine and its tests are in [card-game](card-game/README.md).

## Cube coverage audit

[cube-coverage.json](cube-coverage.json) inventories all 552 entries in [CubeList.txt](CubeList.txt). Each row records the source line, canonical Oracle ID, faces, mechanic tags, and current catalog status. [cube_catalog.sql](card-game/cube_catalog.sql) registers all 552 entries with their source references. The database view `cube_catalog` links entries to their gameplay definitions when available. All 552 entries are playable, each with a behaviour test; [cube_implemented.txt](card-game/cube_implemented.txt) lists them. [MtgoVintageCube.txt](MtgoVintageCube.txt) is the official [MTGO Vintage Cube list](https://www.mtgo.com/vintage-cube-cardlist) (540 cards), which the draft simulator uses. Its 110 cards that weren't in `CubeList.txt` are in [CubeAdditions.txt](CubeAdditions.txt), so 662 cards are playable. See the [rules audit](docs/rules-audit.md#known-limits) for known limitations and what training code must handle. Mechanic tags are inferred from metadata and rules text. Each card requires a behavior scenario before it is considered verified.

Zone moves track physical card identity, object identity, and ownership. Entry and graveyard replacements can pause before a move commits. Effects can grant temporary permission to cast one card from a graveyard or exile. The battlefield evaluator supports type, color, ability, and stat changes. Remaining requirements include broader casting permissions, additional continuous and replacement effects, card faces, and special permanent types. Gleemox is retained as an explicit cube entry with a digital-only flag. [Scryfall bulk data](https://scryfall.com/docs/api/bulk-data) · [Gleemox printing history](https://www.maintable.app/en/mtg/cards/90255/gleemox/)

`legal_game_actions` lists a capped, deterministic subset of the legal actions for the current decision (always including pass or decline where legal), which is the action space for training a model to play. `view_for` returns what one player may know about the game, with nothing hidden in it; see [What one player may see](card-game/README.md#what-one-player-may-see). `fuzz_games` plays seeded games between random policies with random decks of the playable cube cards and writes any failure as a replay; see [Legal actions and fuzzing](card-game/README.md#legal-actions-and-fuzzing).

`draft_sim` drafts the cube and plays matches between any mix of agents: built-in bots, Claude Code, Codex, API models and your own programs. Each knows only what its seat may know, and every decision is recorded; see the [draft simulator](card-game/draft/README.md).

The engine includes two [seeded replay decks](card-game/README.md#headless-actions-and-replay) built from a small singleton fixture pool and basic lands.

To regenerate the audit and SQL registry, pass Scryfall's compressed Oracle JSONL snapshot and its source URL to the script from the project root.

    node tools/audit-cube.mjs path/to/oracle-cards.jsonl.gz https://data.scryfall.io/oracle-cards/oracle-cards-20261209100204.jsonl.gz --write-catalog

The output records SHA-256 hashes of the cube list, the SQL inputs, and the snapshot. The generator resolves the list by canonical name, unique face name, or verified printing alias and reports any ambiguous or unresolved entries. Omit `--write-catalog` to check the registry against the list and snapshot.

## Playable cube cards

[tools/scryfall-cube.mjs](tools/scryfall-cube.mjs) fetches every registered Oracle ID from the Scryfall collection API into [data/scryfall-cube.json](data/scryfall-cube.json). It then generates [cube_cards.sql](card-game/cube_cards.sql), which holds the printed characteristics of the cards in [cube_implemented.txt](card-game/cube_implemented.txt). Their rules behaviour is written by hand in [cube_abilities.sql](card-game/cube_abilities.sql), and [cube_card_tests.cpp](card-game/tests/cube_card_tests.cpp) covers each one. A cube card's ID is 1000 plus its line in `CubeList.txt`, or 1598 plus its line in `CubeAdditions.txt`.

    node tools/scryfall-cube.mjs fetch
    node tools/scryfall-cube.mjs generate
    node tools/scryfall-cube.mjs generate --check

`generate` refuses a card whose layout, mana symbols, types, stats or keywords the engine can't represent. To add a card, list it in `cube_implemented.txt`, regenerate, write its abilities, and add its name and a scenario to `cube_card_tests.cpp`. The catalog test fails if the playable cards and the tested cards differ. A triggered ability other than the simple ones (enters, dies, upkeep, attacks, ...) is a `card_triggers` row (what it waits for, described in [cards.sql](card-game/cards.sql)) plus `card_effects` rows with event `triggered`. A counterspell's `unless_pays` and `spell_destination` columns cover "unless its controller pays" and "if that spell is countered this way". Sacrifice costs are `sacrifice`/`sacrifice_filter` on abilities and `card_additional_costs` rows on spells; the player names what they sacrifice in `cost_choice::sacrifice_ids`. Resolving spells can ask each player to put cards from hand onto the battlefield, sacrifice permanents (edicts) or untap permanents (`put_from_hand`, `sacrifice` and `untap_chosen` with `choice_filter`). `then_gains` and `then_delayed` follow the cards an instruction moves ("that creature gains haste", "sacrifice it at the beginning of the next end step"), and the `another` target term excludes the ability's source. Keywords the engine supports are listed above `card_keywords` in [cards.sql](card-game/cards.sql).
