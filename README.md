# mtg-vintage-cube-bot

The C++ engine and its tests are in [card-game](card-game/README.md).

## Cube coverage audit

[cube-coverage.json](cube-coverage.json) inventories all 552 entries in [CubeList.txt](CubeList.txt). Each row records the source line, canonical Oracle ID, faces, mechanic tags, and current catalog status. The report distinguishes a name match from fixture coverage. Lightning Bolt is the one cube card present in the SQL catalog and still needs full target coverage. Mechanic tags are inferred from metadata and rules text. Each card requires a behavior scenario before it is considered verified.

Zone moves track physical card identity, object identity, and ownership. Catalog activations support fixed mana, tap, and sacrifice costs. Library searches can move a matching card to hand or battlefield, including tapped entry. Graveyard effects can target and move cards, mill libraries, or allow a card to be cast from its owner's graveyard at a configured cost. Remaining requirements include broader searches and casting permissions, continuous and replacement effects, card faces, and special permanent types. Gleemox is retained as an explicit cube entry with a digital-only flag. [Scryfall bulk data](https://scryfall.com/docs/api/bulk-data) · [Gleemox printing history](https://www.maintable.app/en/mtg/cards/90255/gleemox/)

To regenerate the audit, pass Scryfall's compressed Oracle JSONL snapshot and its source URL to the script from the project root.

    node tools/audit-cube.mjs path/to/oracle-cards.jsonl.gz https://data.scryfall.io/oracle-cards/oracle-cards-20261209100204.jsonl.gz

The output records SHA-256 hashes of the cube list, SQL catalog, and snapshot. The generator resolves the list by canonical name, unique face name, or verified printing alias and reports any ambiguous or unresolved entries.
