# mtg-vintage-cube-bot

The C++ engine and its tests are in [card-game](card-game/README.md).

## Cube coverage audit

The engine has 662 playable cards. [CubeList.txt](CubeList.txt) contains the original 552.
[CubeAdditions.txt](CubeAdditions.txt) adds the other 110 needed for the 540-card
[MTGO Vintage Cube](MtgoVintageCube.txt) used by the draft simulator.
The [catalog test](card-game/tests/cube_catalog_tests.cpp) checks the playable cards against the cards with behaviour tests.
See the [rules audit](docs/rules-audit.md#known-limits) for the remaining limitations.

[cube-coverage.json](cube-coverage.json) is a historical import report. It records names, Oracle IDs, faces and
mechanic tags for all 662 entries. Its implementation counts and SQL hashes predate the finished cube.
Use the `cube_catalog` view in [cube_catalog.sql](card-game/cube_catalog.sql) for current gameplay IDs.
[Source data](https://scryfall.com/docs/api/bulk-data) · [Gleemox printing history](https://www.maintable.app/en/mtg/cards/90255/gleemox/)

`legal_game_actions` lists a capped, deterministic subset of the legal actions for the current decision (always including pass or decline where legal). `view_for` filters the game for one player. See [What one player may see](card-game/README.md#what-one-player-may-see). `fuzz_games` plays seeded games between random policies with random decks of the playable cube cards and writes any failure as a replay; see [Legal actions and fuzzing](card-game/README.md#legal-actions-and-fuzzing).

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

`generate` refuses a card whose layout, mana symbols, types, stats or keywords the engine can't represent. To add a card, list it in `cube_implemented.txt`, regenerate, write its abilities, and add its name and a scenario to `cube_card_tests.cpp`. The catalog test fails if the playable cards and the tested cards differ. A triggered ability other than the simple ones (enters, dies, upkeep, attacks, ...) is a `card_triggers` row (the event it waits for, defined in [cards.sql](card-game/cards.sql)) plus `card_effects` rows with event `triggered`. A counterspell's `unless_pays` and `spell_destination` columns cover "unless its controller pays" and "if that spell is countered this way". Sacrifice costs are `sacrifice`/`sacrifice_filter` on abilities and `card_additional_costs` rows on spells; the player names what they sacrifice in `cost_choice::sacrifice_ids`. Resolving spells can ask each player to put cards from hand onto the battlefield, sacrifice permanents (edicts) or untap permanents (`put_from_hand`, `sacrifice` and `untap_chosen` with `choice_filter`). `then_gains` and `then_delayed` follow the cards an instruction moves ("that creature gains haste", "sacrifice it at the beginning of the next end step"), and the `another` target term excludes the ability's source. See `parse_keyword` in [cards.cpp](card-game/cards.cpp) for supported keywords.
