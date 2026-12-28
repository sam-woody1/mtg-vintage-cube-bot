# Cube implementation plan

Goal: every entry in `CubeList.txt` (552, including Lightning Bolt) is playable in the engine and behaves as its Oracle text says.
Approach: extend the engine one mechanic at a time, and add each card only once every rule it needs is supported.

**The rules audit of 2026-12-24 removed many of the limits listed for the stages below.** What still holds
is under "Known limits" in [rules-audit.md](rules-audit.md); the stage notes are kept as history.

Baseline (2026-12-11): the build is clean and all 3 CTest suites pass. Card data for all 552 Oracle IDs was fetched from the Scryfall `/cards/collection` endpoint, and every ID resolved.

## Ground rules

1. **No partial cards.** A card goes into the playable `cards` table only when the engine supports all of its abilities. A card that loads but plays wrongly is worse than a missing card.
2. **Generated printed data, hand-written rules.** Name, cost, types, subtypes, P/T, keywords and Oracle text come from Scryfall through a generator, so they are never typed by hand. Ability rows (`card_effects`, `card_activated_abilities` and similar) are written by hand and reviewed against the Oracle text.
3. **Every card gets a behaviour test.** Each card has at least one scenario test that casts or activates it and checks the result. It counts as done only when its test passes.
4. **Every mechanic gets engine tests first.** That happens before any card uses the mechanic. The loader rejects bad data, so a typo stops the database build.
5. **Coverage is measured.** `cube-coverage.json` and the `cube_catalog` view report which cards are implemented. `cube_catalog_tests.cpp` asserts the linked count, so it can never fall without a test failing.

## Estimated progress by stage

The counts come from a heuristic tagger run over the Oracle text. Each one is the cumulative number of cards whose needs are all met once that stage is done. Expect ±10%. Most cards need several mechanics, so the count grows slowly at first and much faster in stages 4–6.

| Stage | Theme | Cards playable (cumulative) | New |
|---|---|---|---|
| 0 | Pipeline + cards that work today (done) | 21 | 21 |
| 1 | Mana and costs (done) | 118 | 97 |
| 2 | Targeting, search, hand and library (181 after part 8; one part left) | ~168 | ~75 |
| 3 | Keywords, counters, tokens, combat (done) | 223 | 42 |
| 4 | Triggers, delayed effects, variable amounts (done) | 247 | 24 |
| 5 | Static effects, alternative costs, modes, choices (266 after part 3) | ~453 | ~189 |
| 6 | Planeswalkers, attachments, faces, copy (done, 289) | 552 | ~99 |
| 7 | Remaining cards, ranked by payoff (361 after part 3) | 552 | 263 |

Stage 5 is large. It will be split into sub-stages when it starts.

## Stage 0: pipeline and the cards that work today (done, 21 cards)

- `tools/scryfall-cube.mjs fetch` stores all 552 cards in `data/scryfall-cube.json`. `generate` writes `card-game/cube_cards.sql` for the cards in `card-game/cube_implemented.txt` and rejects anything the schema can't represent.
- `card-game/cube_abilities.sql` holds the hand-written abilities. Decks moved to `card-game/decks.sql` so they can use cube cards. A cube card's ID is 1000 plus its `CubeList.txt` line. Lightning Bolt moved out of the fixtures to ID 1228.
- `tests/cube_card_tests.cpp` tests each card's behaviour. `cube_catalog_tests.cpp` fails if the linked cube cards and the tested cards differ.
- The loader now accepts `destroy` with a `permanent` target, which the engine already supported. Vindicate needs it.
- Playable: Ancestral Recall, Counterspell, Night's Whisper, Flametongue Kavu, Lightning Bolt, Flame Slash, Pyrite Spellbomb, Avacyn's Pilgrim, Elvish Mystic, Llanowar Elves, the five Moxen, Expedition Map, Sol Ring, Soul-Guide Lantern, Mind Stone, Baleful Strix and Vindicate.
- Eternal Witness moved to Stage 2. Its trigger is optional ("you may"), but the engine always makes the controller choose a target.

## Stage 1: mana and costs (done, 97 cards)

Part 1 (72 cards)
- **Mana abilities with choices.** The `card_mana_abilities` table holds a cost, tap, life, sacrifice, exile-from-hand, self-damage, output options separated by `|`, and an activation condition. Index 0 is built in: `cards.produces` plus the intrinsic ability of each basic land type, so dual lands need no rows. `activate_mana_ability` doesn't use the stack, and the player keeps priority. `tap_for_mana` is now shorthand for an index 0 ability with a single output. `game_actions` gains `mana_action`, and the CLI gains `mana` and `mana-hand`.
- **Life as a cost** (`life` column) on activated and mana abilities. A player can pay only life they have (rule 119.4).
- **Activation conditions**: `control_subtype` (Verges), `entered_this_turn_or_control_basic` (the bastion lands) and `exactly_seven_cards_in_hand` (Library of Alexandria).
- **Enters-tapped-unless replacements**: `enter_tapped_unless_two_or_fewer_other_lands` (fast lands) and `enter_tapped_unless_first_three_turns` (Starting Town). `permanent::entered_turn` and `Player::turns_started` track the state they need.
- **"A or B" searches**: `search_subtype` accepts alternatives separated by `|`, as the fetchlands need.
- **`add_mana`** effect action, used by Dark Ritual.
- Playable:
  - Lands: the 10 dual lands, 10 shocklands, 10 fast lands, 6 horizon lands, 11 fetchlands, 4 Verges and 5 bastion lands, plus Mana Confluence, Ancient Tomb, Library of Alexandria and Starting Town.
  - Artifacts: 6 Talismans, Black Lotus and Lotus Petal.
  - Creatures: Birds of Paradise and both Spirit Guides.
  - Spells: Dark Ritual.
  - Tests are in `tests/cube_stage1_tests.cpp`.

Part 2 (25 cards)
- **Hybrid, Phyrexian and X symbols** in `mana_cost`. A `cost_choice` picks each hybrid color, which Phyrexian symbols are paid with 2 life, and X (rule 601.2f). `choose_payment` fills in any choices the caller leaves out, preferring mana to life. The choices reach `play_card`, the graveyard and permission casts, `activate_ability` (through `activation_payment::choice`), `activate_mana_ability` and the matching `game_actions` payloads. X is stored on the stack entry, and `amount_x` effects read it.
- **Activation from hand** (`card_activated_abilities.from_hand`): discarding the card is part of the cost (cycling).
- **Restricted mana** (`spend_restriction`): `artifact_spells` (Mishra's Workshop) or `legendary_spells_uncounterable` (Delighted Halfling). It sits in `Player::restricted_mana`, empties with the pool, and is spent before unrestricted mana of the same color on spells it allows. A spell paid with the Halfling's mana is marked `uncounterable`.
- **Variable mana** (`multiplier`: creatures or artifacts you control) and the `control_artifacts_at_least` condition (metalcraft).
- **Legend rule** (rule 704.5j) as a state-based action. Its controller chooses which permanent to keep through the `legend_rule` event choice. Resolution can likewise pause for an `add_mana` effect with several options (the `mana` event choice).
- **Other additions:**
  - `discard_hand` costs.
  - The `put_into_graveyard_from_battlefield` trigger, for permanents of any type.
  - The `doesnt_untap` static ability (`card_static_abilities`).
  - The `untap_source` and `discard_random` actions.
  - The `threshold`/`no_threshold` effect conditions.
- Playable:
  - Spells: Dismember, Manamorphose, Cabal Ritual and Mind Twist.
  - Lands: the 10 Triomes, Sunken Ruins, Gaea's Cradle, Tolarian Academy and Mishra's Workshop.
  - Artifacts: Grim Monolith, Basalt Monolith, Mox Opal, Gleemox, Lion's Eye Diamond and Chromatic Star.
  - Creatures: Delighted Halfling.
  - Tests are in `tests/cube_stage1b_tests.cpp`.
- A mutation run broke 11 of the new cards' rows: wrong amounts, symbols, conditions, multipliers, restrictions, costs and triggers. Each one failed the suite.

Known simplifications
- The legend rule runs after lethal-damage deaths, not alongside them. The difference never helps a player.
- A spell's remaining restricted mana is spent greedily by color. Callers can pass an exact `allocation` to override that.

Cards left for the stages that hold their other mechanics
- **Stage 2:**
  - Gitaxian Probe: looking at a hand.
  - Traumatic Critique: discarding a chosen card.
  - Green Sun's Zenith: color and mana value search filters.
  - Unexpectedly Absent.
  - Candelabra of Tawnos: X targets.
  - Strip Mine and Wasteland: land targets.
  - The surveil lands.
- **Stage 3:**
  - Noble Hierarch and Ignoble Hierarch: exalted.
  - Sylvan Caryatid: defender and hexproof.
  - Coalition Relic, Pentad Prism and Gemstone Mine: counters.
  - Walking Ballista, Jacked Rabbit and Mawloc: counters.
- **Stage 4:**
  - Mana Crypt, Mana Vault and Lotus Cobra: triggers.
  - Coveted Jewel: attack triggers.
  - Fanatic of Rhonas: power condition and eternalize.
- **Stage 5:**
  - Chrome Mox and Mox Diamond: imprint and replacement choices.
  - Orcish Lumberjack: sacrificing another permanent in a mana ability.
  - Relic of Sauron: discarding a chosen card.
  - Arena of Glory: exert.
  - City of Traitors.
  - Castle Doom: tokens.
  - Figure of Destiny and Figure of Fable.
  - Prismatic Ending: converge.
  - Abandoned Air Temple and Shifting Woodland.
- **Stage 6:** Phyrexian Metamorph, Carnage Interpreter and the companions.

## Stage 2: targeting, search, hand and library (~75 new cards)

Part 1: target filters (done, 9 cards)
- **`target_filter`** column in `card_effects`. It narrows a chosen creature, permanent, spell, graveyard or exile target. Alternatives are separated by `|`, and an alternative's terms are separated by spaces. The terms cover types, supertypes and colors (each also negatable with `non`), `mv`, `power`, `toughness` and `power+toughness` bounds, `you_control`/`opponent_controls`, and `tapped`/`untapped`.
  - The existing `target_kind` values stay as the zone and base category, and the filter narrows them. This replaced the plan to turn every kind into a preset, which would have meant rewriting every caller for no gain.
  - `targets_needed` now returns `target_spec` (kind plus filter). The filter is checked when targets are chosen, when triggers are placed and again on resolution, using current characteristics for permanents and printed ones elsewhere. A spell's mana value includes X.
  - The loader rejects unknown or repeated terms, contradictions, empty alternatives, filters on targets that aren't chosen, and controller or tapped terms where they don't apply. Engine tests are in `tests/target_filter_tests.cpp` and use original fixture cards 45–50.
- **`exile`** is now accepted from SQL for a chosen creature or permanent. The engine already supported it.
- **Card colors** now count hybrid and Phyrexian symbols (rule 105.2). Before this, `{B/R}` and `{U/P}` cards were treated as colorless.
- Playable: Strip Mine, Wasteland, Cut Down, Exorcise, Stern Scolding, Unearth, Haywire Mite and Auriok Salvagers. Firebolt only needed its flashback written as a `card_graveyard_casting` row. Tests are in `tests/cube_stage2_tests.cpp`.
- A mutation run changed 19 of the new rows. Each one failed the suite except one: replacing Stern Scolding's `creature power<=2` with `power<=2` behaves the same until noncreature spells with power exist (Vehicles, Stage 6).
- Deferred: cards that target "creature or planeswalker" (Sear, Bitter Triumph and others) wait for planeswalkers in Stage 6, and "another target" (Giver of Runes) needs the source excluded.

Part 2: library search (done, 10 cards)
- **Any card.** `search_type` is now optional. A `search_library` row with no restrictions finds any card.
- **`search_filter`** takes the target filter terms (no controller or tapped terms), so searches can use mana value, colors, "A or B" types and so on.
- **New destinations.** `graveyard` (Entomb) and `library_top`: the library is shuffled and the card goes on top without leaving it. A `battlefield` search must find only permanents, either by its type or because every filter alternative names a permanent type.
- **Optional searches** ("you may search"). Now the general `optional` column (see the engine refactor below): saying no skips the search and the shuffle.
- Engine tests are in `tests/search_filter_tests.cpp` and use original fixture cards 51–55. They include 8 database rows the loader must reject.
- Playable: Demonic Tutor, Vampiric Tutor, Imperial Seal, Entomb, Enlightened Tutor, Mystical Tutor, Spellseeker, Trinket Mage, Environmental Scientist and Lórien Revealed (Islandcycling). Tests are in `tests/cube_stage2b_tests.cpp`.
- A mutation run changed 21 rows. After adding an enchantment fixture and a sorcery case for Spellseeker, every change fails the suite.
- Deferred:
  - Green Sun's Zenith: a mana value bound relative to X, and shuffling itself into the library.
  - Tinker and Natural Order: sacrifice as an additional cost.
  - Stoneforge Mystic: putting a card onto the battlefield from hand.
  - The other landcyclers: Eagles of the North, Troll of Khazad-dûm, Oliphaunt and Generous Ent each need a Stage 3 mechanic.
  - Path to Exile and Boseiju: a search by the target's controller.
  - Doomsday: searching several cards and the graveyard.

Part 3: library looks (done, 14 cards)
- **`library_look`** effect, written as one of four actions:
  - `scry` and `surveil`.
  - `look_arrange`: back on top in any order, with an optional shuffle through `look_shuffle`.
  - `look_take`: `look_take` cards to hand, filtered by `look_filter` and optional with `look_optional`. The rest go to the bottom in any order, or a random one with `look_rest = 'bottom_random'`.
- `amount` or `amount_x` sets how many cards are looked at. A shorter library shows what is there, and an empty one skips the choice.
- **How the choice works.**
  - Resolution pauses, like a library search. `library_look_for` shows the cards only to their owner, top first.
  - `choose_library_look` or the `look_action` game action takes a `library_look_choice` that places every card exactly once. `decision_kind::library_look` exposes it to clients, the CLI prompts for each card, and the replay policy keeps cards where they are.
  - Cards going to hand or the graveyard move as one batch, so zone replacements still apply.
- **`source_to_library_top`** puts an activated ability's source on top of its owner's library.
- Engine tests are in `tests/library_look_tests.cpp` and use original fixture cards 56–61. They include 11 database rows the loader must reject.
- Playable: the 10 surveil lands, Preordain, Ponder, Stock Up and Sensei's Divining Top. Tests are in `tests/cube_stage2c_tests.cpp`.
- A mutation run changed 20 rows, and each one fails the suite. Engine mutations (ignoring the take filter, reversing the bottom order) also fail it. The bottom-order mutation needed a new test.
- Deferred. Each card also needs a mechanic from a later stage:
  - Variable look sizes: Consult the Star Charts and Pillage the Bog (lands you control), and Thassa's Oracle (devotion).
  - Dig Through Time: delve.
  - Once Upon a Time: free first spell.
  - Thundertrap Trainer: offspring.
  - Dark Confidant: life loss equal to mana value.
  - Malevolent Rumble and Torsten: tokens.

Part 4: hands and discards (done, 9 cards)
- New actions:
  - `discard`: the player discards `amount` (or X) cards of their choice.
  - `discard_chosen`: the player reveals their hand and the controller picks `amount` cards matching `look_filter`.
  - `look_hand`: the controller looks at a player's hand.
  - `discard_hand`: a player discards their hand. The new `each_player` target discards both hands at once. (The engine refactor below extended `each_player` to draws, discards, life, damage and mill.)
- **How the choice works.** Resolution pauses with a `hand_choice_request`. Only the chooser sees it, through `hand_choice_for`. `choose_hand_cards` or the `hand_choice_action` game action picks exactly the required cards. `decision_kind::hand_choice` exposes it to clients, the CLI prompts for card numbers, and the replay policy takes the first eligible cards. When there is no real choice (no more eligible cards than the count), the cards go without a pause.
- **Hidden information.** Looking at or revealing a hand records which of its cards the other player has seen. `known_hand_cards` lists those still in the hand; a card that leaves and comes back, or is drawn later, is unknown.
- The loader now accepts `amount_x` on damage, draw and life effects (Traumatic Critique).
- Engine tests are in `tests/hand_choice_tests.cpp` and use original fixture cards 62–67. They include 13 database rows the loader must reject.
- Playable: Gitaxian Probe, Duress, Inquisition of Kozilek, Thoughtseize, Hymn to Tourach, Faithless Looting, Wheel of Fortune, Traumatic Critique and Relic of Sauron. Tests are in `tests/cube_stage2d_tests.cpp`.
- A mutation run changed 28 rows, and each one fails the suite or the loader. Engine mutations (ignoring the filter, letting the owner choose, skipping the reveal, discarding only one hand for `each_player`) also fail it.
- Deferred. Each card also needs a mechanic from a later stage:
  - Discard as a cost: Bone Shards, Bitter Triumph, Mox Diamond, Formidable Speaker, Collective Brutality (escalate).
  - Each player choosing a discard: Liliana of the Veil (planeswalker), Balance.
  - Grief (evoke), Elite Spellbinder and Deep-Cavern Bat (exile from hand), Anointed Peacekeeper (naming a card).
  - Frantic Search (untap up to three lands), Chain of Smog (copies), Urza's Bauble (delayed draw).
  - Tokens or counters: Seasoned Pyromancer, Occult Epiphany, Archon of Cruelty, Fear of Missing Out.
  - Discard triggers: Inti, Ivora, Currency Converter.

Part 5: counterspell variants and bounce (done, 9 cards)
- **"Unless its controller pays."** A `counter` row's `unless_pays` ('{3}') asks the targeted spell's controller, as the counterspell resolves, whether to pay. Nothing is asked if the spell is gone or can't be countered.
  - The decision is a `mana_payment_request`: `mana_payment_for` shows it, `choose_mana_payment` or the `payment_action` game action answers it, and `decision_kind::mana_payment` exposes it. The CLI offers pay, decline and the mana commands; the replay policy pays when its pool can.
  - While deciding, that player (only) may activate mana abilities (rule 605.3a). Triggers from those abilities wait, and state-based actions aren't checked until the counterspell finishes.
- **Where a countered spell goes.** `spell_destination` ('library_top', 'hand' or 'exile') applies only if the spell is countered this way, so an uncounterable spell stays put. Flashback's exile still wins.
- **`return_to_hand`** puts a target spell, creature or permanent into its owner's hand. A spell that can't be countered can still be returned.
- Engine tests are in `tests/counter_variant_tests.cpp` and use original fixture cards 82–87. They include 10 database rows the loader must reject.
- Playable: Spell Pierce, Mana Leak, Miscalculation, No More Lies, Memory Lapse, Remand, Reprieve, Aether Spellbomb and Karakas. Tests are in `tests/cube_stage2e_tests.cpp`.
- A mutation run changed 30 rows (`tools/mutations/stage2e-counters.txt`), and each one fails the suite. Engine mutations (an inverted payment, asking the wrong player, letting the other player use mana abilities, granting priority mid-payment, a free payment, ignoring destinations or "can't be countered") also fail it. Two needed new tests.
- Deferred. Each card also needs a mechanic from a later stage:
  - Daze, Force of Will and Force of Negation: alternative costs.
  - Mana Drain: a delayed trigger with a variable amount. Lose Focus: replicate (copies).
  - Mystic Confluence: modes. Brazen Borrower: adventure. Otawara: channel with cost reduction.

Part 6: sacrifice as a cost (done, 6 cards)
- **One sacrifice model.** A `sacrifice_requirement` is "a permanent you control matching a filter", optionally "another" (not the source). The player names what they sacrifice in `cost_choice::sacrifice_ids`, one per requirement in order, for spells, activated abilities and mana abilities alike. This replaces `activation_payment::sacrifice_id` and the fixed `creature`/`another_creature` kinds.
  - Spells: the new `card_additional_costs` table ("As an additional cost to cast this spell, sacrifice a ..."). The sacrifice is paid with the other costs once the spell is on the stack, after targets are chosen, so sacrificing your own target makes it illegal.
  - Activated abilities: `sacrifice` is `none`, `source`, `permanent` or `another`, with `sacrifice_filter`. New `return_to_hand` (returning the source is part of the cost) and `sorcery_speed` columns.
  - Mana abilities: `sacrifice_filter` adds "Sacrifice a <filter>" to the cost.
  - The loader refuses controller or tapped terms in sacrifice filters, a filter without a sacrifice, a source that is both sacrificed and returned, and additional costs on permanents.
- **Subtype filter terms.** A capitalised target filter term is a printed subtype ('Forest'), so filters can name land types and creature types.
- The CLI asks for each sacrifice by battlefield index. The oracle cost test now also checks sacrifice counts, "Return this" costs and spell additional costs against the printed text.
- Engine tests are in `tests/sacrifice_cost_tests.cpp` and use original fixture cards 88–92. They include 9 database rows the loader must reject.
- Playable: Tinker, Natural Order, Goblin Bombardment, Zuran Orb, Recurring Nightmare and Orcish Lumberjack. Tests are in `tests/cube_stage2f_tests.cpp`.
- A mutation run changed 26 rows (`tools/mutations/stage2f-sacrifice.txt`), and each one fails the suite. Engine mutations (ignoring "another", the filter, subtypes, sorcery speed, repeated or extra picks, or skipping any of the sacrifices or the return) also fail it. Two needed new tests.
- Deferred:
  - Bone Shards and Bitter Triumph: "creature or planeswalker" targets (Stage 6). Discard as a cost goes with them.
  - Mox Diamond: a replacement that discards a land. Thopter Foundry, Legion Extruder and Castle Doom: tokens. Sylvan Safekeeper: shroud. Broadside Bombardiers: boast and the sacrificed permanent's mana value. Bolas's Citadel: casting from the library.

Part 7: choices while resolving (done, 3 cards)
- **Three per-player actions** that pause for the player's choice, carried out for each player in APNAP order and then acted on together (rule 101.4). The picks are held in `resolution_progress::held_objects`, which replaces `held_discards`.
  - `put_from_hand`: "may put up to N matching cards from your hand onto the battlefield". It reuses the hand choice with `put_onto_battlefield` (between 0 and `count` picks); each card enters under its owner's control.
  - `sacrifice` (edicts): "sacrifices N matching permanents of their choice". There is no choice when the player has N or fewer, so they all go.
  - `untap_chosen`: "untap up to N lands". Only tapped permanents are offered; with N or fewer they all untap.
  - `choice_filter` names what may be picked.
- **A permanent choice.** `permanent_choice_request` and `view`, `choose_permanents`, `decision_kind::permanent_choice` and `permanent_choice_action`. The CLI asks by index (-1 stops an "up to"), and the replay policy takes the first options.
- **Life by mana value.** `amount_from = 'target_mana_value'` on `lose_life` uses the first target's mana value as resolution began (last known information), so Reanimate still counts after the card has moved. The loader requires that first target to be a card or permanent.
- Engine tests are in `tests/resolution_choice_tests.cpp` and use original fixture cards 93–97. They include 11 database rows the loader must reject.
- Playable: Show and Tell, Frantic Search and Reanimate. Tests are in `tests/cube_stage2g_tests.cpp`.
- A mutation run changed 18 rows (`tools/mutations/stage2g-resolution-choices.txt`), and each one fails the suite after two tests were tightened. Engine mutations also fail it: offering untapped lands, ignoring the filter, sacrificing fewer, always asking, using the wrong battlefield, putting cards under the wrong player, moving them one at a time, and losing the mana value snapshot. The one-at-a-time case needed a new test (a dying watcher must still see the others die).
- Deferred:
  - Portal to Phyrexia: "it's a Phyrexian in addition to its other types".
  - Sneak Attack, Through the Breach and Flash: haste until end of turn, a delayed sacrifice, and paying the reduced cost.
  - Liliana of the Veil: planeswalkers. Sheoldred's Edict: modes and tokens.
  - Archon of Cruelty: "creature or planeswalker".

Part 8: follow-ups and delayed triggers (done, 3 cards)
- **Follow-ups on moved cards.** `then_gains` (a keyword, with `then_until_end_of_turn` for "until end of turn") applies to each card an instruction puts onto the battlefield. `then_delayed` sets up a delayed trigger for each card it puts onto the battlefield or exiles. Cards are followed by their physical identity once the move has finished, so a move that paused for a replacement choice still counts. A card a replacement sent somewhere else is not followed.
- **Delayed triggers** (rule 603.7): `Battle::delayed_triggers`. Each fires once, at the beginning of the next end step after it was set up, so one set up during an end step waits for the next one. Its instructions are the card's `delayed` rows with the same ability index: `sacrifice_it` (only if the trigger's controller still controls it), `exile_it`, or `return_it` (from exile, under its owner's control). They act only on that exact object: one that left and came back is new.
- **Top creature card.** `return_top_graveyard_creature` puts the top creature card of your graveyard onto the battlefield.
- **"Another target".** The `another` term in `target_filter` excludes the ability's own source (`target_spec::excluded_id`). It is checked at targeting, when triggers are removed for lack of targets, and at resolution. Only target filters on a permanent's abilities may use it.
- **Bug fixed:** the preset trigger table was sized from a fixed enum value, so the new `delayed` event read past its end. That was undefined behaviour, which crashed the suite now and then. The table is now sized from `effect_event_count`, with a bounds check. It was found by building with `_GLIBCXX_DEBUG`, after two mutation runs crashed instead of failing.
- Engine tests are in `tests/delayed_trigger_tests.cpp` and use original fixture cards 98–101. They include 12 database rows the loader must reject.
- Playable: Sneak Attack, Shallow Grave and Flickerwisp. Tests are in `tests/cube_stage2h_tests.cpp`.
- A mutation run changed 15 rows (`tools/mutations/stage2h-delayed.txt`), and each one fails the suite. Engine mutations also fail it: firing at the wrong step, every gain lasting until end of turn, sacrificing what you don't control, returning under your control, the wrong graveyard card, the wrong exiled card, ignoring "another" when choosing or keeping triggers, following a move before it has finished, and delayed triggers that repeat. Two mutations can't change behaviour, because an object's ID changes when it changes zones: dropping the exile check on return_it (that check was removed) and ignoring "another" at resolution.
- Deferred:
  - Through the Breach and Goryo's Vengeance: splice onto Arcane.
  - Flash: "sacrifice it unless you pay its mana cost reduced by {2}".
  - Corpse Dance: buyback. Phelia: +1/+1 counters. Memory Jar and Teferi: other delayed effects.

Remaining parts:
- **Discard as a cost** (Mox Diamond's replacement, Psychic Frog), carried over from part 4.

## Engine refactor after Stage 2 part 4 (done)

Carried out from `docs/architecture-audit.md` before Stage 3. Still 160 playable cards; no card behaviour changed except where noted.
- **Loader reads columns by name.** A `named_row` maps names to columns once per query, the `NULL AS` fallbacks are gone, and a missing table or column stops the load.
- **One paused-choice slot.** `resolution_progress::choice` is a variant of the search, look, hand and yes/no requests, with one "who is choosing" check. Follow-up work after a paused zone move (shuffle, finish cleanup) is a queue rather than one-off flags.
- **"You may".** `card_effects.optional` asks the controller as the instruction resolves (`decision_kind::optional_choice`, `choose_optional`, `optional_action`; CLI `1`/`0`). It replaces `search_optional` and `decline_library_search`. `look_optional` stays: "you may put one into your hand" looks either way and only the pick is optional. Fixture cards 68–69.
- **Each player and each opponent.** Draws and discards go one player at a time in APNAP order and survive pauses between players; "each player discards" collects every player's choice and then discards together. Damage, life, mill and random discards happen at once. Wheel of Fortune and Ashen Reset now use one `each_player` draw row. Fixture cards 70–74.
- **Effect data.** Per-mechanic settings are one `effect_details` variant (`effect` shrank from 384 to 168 bytes); `effect` has a constructor for its five core fields, so tests no longer build it by position. The loader checks each action in its own `switch` case, and resolution's special cases are one `resolve_instruction` switch.
- **Shared card definitions.** Instances and stack entries hold a `card_ref` (a shared, immutable definition). Copying a game went from about 25 µs to 1.7 µs.
- **Actions by object ID.** Every game action names cards and permanents by object ID (`target::permanent_id`); positions are refused.
- **Tests.** Every cube card's costs are checked against its oracle text. Flametongue Kavu and Flame Slash now check exact damage. `tools/mutate-cards.mjs` with `--auto` kills every generated mutation.

## General trigger events (done)

Audit item 8, done before Stage 3. Still 160 playable cards; no card behaviour changed.
- **Trigger conditions.** A `card_triggers` row says what an ability waits for: `enters`, `leaves_battlefield`, `put_into_graveyard`, `cast`, `attacks`, `step_begins`, `draws`, `discards` or `plays_land`; whether it is about this object, another or any; whose action or turn (`you`, `opponent`); zones; the step; and "Nth this turn". A target filter (`noncreature`, `creature opponent_controls`) checks the event's object. Its instructions are `card_effects` rows with event `triggered`. The loader refuses fields that don't fit the event.
- **One event path.** The engine raises a game event wherever one of these happens and every matching ability triggers, from the battlefield, or from the stack ("when you cast this spell") or graveyard ("put into a graveyard from anywhere") for the card itself. Leaving the battlefield is matched before the move, so abilities look back in time. Triggered stack entries record their source and event object.
- **Old events are presets.** enters, dies, upkeep, attacks and the other seven events are conditions on the same matcher, so the four hand-written collection sites are gone.
- **Discards are marked.** Discards from effects, cleanup, cycling and Lion's Eye Diamond raise `discards`; other hand-to-graveyard moves don't. Players count spells cast and cards drawn each turn.
- **Tests.** Fixture cards 75–81 cover each event, both players, the Nth draw, look-back on simultaneous moves, and 13 rejected rows.

## Stage 3: keywords, counters, tokens and combat (done, 42 cards)

- **Keywords:** flash, lifelink, first strike, double strike (check against the existing combat damage steps), menace, reach, defender, indestructible, hexproof, shroud, ward, protection (from colour, player, everything) and prowess.
- **Counters:** a counter map on permanents covering +1/+1, -1/-1 (with annihilation), stun and named counters. Counters feed the layer evaluator.
- **Tokens:** a token definition table, plus predefined Treasure, Food, Clue and Blood. Tokens cease to exist when they leave the battlefield.
- **Combat triggers and restrictions:** combat damage to a player, beginning of combat, "whenever you attack", can't block, and can't be blocked (by power or count).

Part 1: keywords (done, 7 cards)
- **Keywords** in `card_keywords` (and in `then_gains` and `grant_keyword` effects): reach, defender, menace, lifelink, indestructible, hexproof, shroud, flash, first strike, double strike and prowess. `tools/scryfall-cube.mjs` maps them from Scryfall.
  - Reach blocks flying. Defender can't attack. Menace can't be blocked by just one creature (rule 702.111b).
  - Lifelink (702.15b): the controller gains life equal to the damage dealt, after prevention, in combat or not. Damage from an ability counts if its source has lifelink, as the source last existed on the battlefield if it has left. A spell's damage counts if the spell has lifelink.
  - Indestructible (702.12b): not destroyed by lethal damage, deathtouch damage or a `destroy` instruction. Toughness 0 or less still puts it into its owner's graveyard, and the legend rule still applies.
  - Hexproof and shroud (702.11, 702.18): shroud stops every player from targeting it; hexproof stops only its controller's opponents.
  - Flash: a card with flash may be cast whenever an instant could be.
  - First and double strike (510.4): if an attacking or blocking creature has either as combat damage begins, there are two combat damage steps. Creatures that had first or double strike then deal damage in the first; the others, and those with double strike now, in the second. `Battle::first_strikers` is rebuilt for each combat.
  - Prowess (702.108): the loader gives each card with prowess the trigger "whenever you cast a noncreature spell, this gets +1/+1 until end of turn", with the next free ability index.
- **Ward** is a `becomes_target` trigger (`card_triggers`, player `opponent`) whose instruction is `counter` with target `targeting_object`, and `unless_pays` ('{2}') or `unless_pays_life` (3). A permanent becomes a target when an ability is put on the stack, or when a spell becomes cast, once per spell or ability. Countering an ability removes it from the stack; its costs stay paid. A player can pay life only if they have at least that much (119.4). The generator treats ward as hand-written.
- **Protection** (702.16) is granted by `apply_continuous` with `grant_protection`: from colors ('R'), 'colorless', 'everything', 'chosen_color' or 'chosen_color_or_colorless'. Chosen colors are asked as the instruction resolves (`color_choice_request`, `choose_color`, `color_action`; CLI 1–5, 0 for colorless). Protection prevents damage from sources with the quality (not unpreventable damage), stops blocks by such creatures, and stops targeting by spells and abilities from such sources. A permanent's ability uses that permanent's current colors; spells and cards elsewhere use their mana cost's colors. Losing all abilities loses protection. Auras and Equipment come later.
- **`self` target**: the permanent whose ability it is (`adjust_stats`, `apply_continuous`). It does nothing once that object has left the battlefield.
- Engine tests are in `tests/keyword_tests.cpp`. They build creatures in code, plus fixture cards 102–106: Many-Gifted Sentinel (every new keyword loads), Warded Sentry and Bloodward Adept (ward), Ember Adept (prowess beside its own trigger) and Swelling Brute (`self`). They include 9 rejected rows.
- Playable: Cathar Commando, Faerie Mastermind, Snapcaster Mage, Griselbrand, Sylvan Caryatid, Mother of Runes and Giver of Runes. Tests are in `tests/cube_stage3a_tests.cpp`. Snapcaster Mage's flashback is the existing temporary cast permission: the card's own mana cost, then exile it.
- A mutation run changed 45 rows (`tools/mutations/stage3a-keywords.txt`), and each one fails the suite. Engine mutations also fail it, for every rule above: blocking, lifelink amounts and recipients, indestructible against damage and `destroy`, the two combat damage steps and who deals damage in each, a stale first-striker list, ward's payer, life and abilities, prowess's filter, player and index, `self` on the wrong object, and each protection check, quality and color choice.
- Most cards with these keywords also need something later in Stage 3 or beyond: Ocelot Pride and Monastery Mentor (tokens), Kappa Cannoneer and Moonshadow (counters), Fury and Solitude (evoke), Thalia (cost increases), True-Name Nemesis (choosing a player as it enters), Hexdrinker (level up).

Part 2: counters (done, 3 cards)
- **Counters** are a map from kind to number on each permanent: '+1/+1', '-1/-1' or a lowercase name ('wish', 'stun'). They stay through a change of control and are lost when the permanent changes zones.
- **Stats:** +1/+1 and -1/-1 counters apply with the other power and toughness adjustments (rule 613.4c): after effects that set them, before switching them. A permanent with both loses that many of each as a state-based action (704.5q); -1/-1 counters that bring toughness to 0 kill it.
- **Instructions:** `put_counters` (amount, `counter_kind`) on a creature, permanent, `self` or `each_creature`; `double_counters` (amount 0). `each_creature` now honours `target_filter`, for "each creature you control".
- **Entering with counters:** `card_entering_counters` rows (rule 614.1c), for permanents only.
- Engine tests are in `tests/counter_tests.cpp`, with fixture cards 107 (Seasoned Recruit, a 0/0 entering with two +1/+1 counters) and 108 (Withering Shade, -1/-1 counters), and 8 rejected rows.
- Playable: Luminarch Aspirant, Super Shredder and Bristly Bill, Spine Sower. Tests are in `tests/cube_stage3b_tests.cpp`.
- A mutation run changed 20 rows (`tools/mutations/stage3b-counters.txt`), and each one fails the suite. Engine mutations also fail it: ignoring -1/-1 counters or all counters in either stat path, no annihilation, keeping empty counter entries, no entering counters, setting instead of adding, and ignoring the each_creature filter.
- Removing counters as a cost, stun counters and "up to N targets" were done in part 4. Level up and fading moved to Stage 4.

Part 3: tokens (done, 10 cards)
- **Token definitions** are `cards` rows with no mana cost plus a `token_cards` row giving their colors (a color indicator, so they keep a color without a cost). They carry types, subtypes, keywords and abilities like any card. A deck can't list one. Cube token definitions use IDs from 3001 in `cube_abilities.sql`.
- **Creating tokens:** `create_token` (amount or X, a player recipient, `token_card_id`). The loader links each instruction to its token's definition, innermost first, so a token's own abilities can make tokens; a loop is rejected. Tokens enter from no zone, together, and each raises an enters event.
- **Leaving the battlefield:** a token that leaves still triggers leaves and dies abilities, then ceases to exist as a state-based action (rule 704.5d).
- **Filters:** the terms `token` and `nontoken`.
- Engine tests are in `tests/token_tests.cpp`, with fixture cards 109 (Squire, a token) and 110 (Call the Squires), and 9 rejected rows plus a deck that lists a token.
- Playable: Thraben Inspector, Monastery Mentor, Third Path Iconoclast, Ravenous Robots, Retrofitter Foundry, Legion Extruder, Thopter Foundry, Lingering Souls, Titania, Protector of Argoth and Generous Ent. Tests are in `tests/cube_stage3c_tests.cpp`.
- Engine mutations fail the suite: no color indicator, ignoring or inverting the token filter, no enters event, no entered turn, no entering counters, the wrong controller, one token instead of N, tokens lingering in any zone, a deck holding a token, a token loop or a token with a mana cost accepted. Card mutations are in `tools/mutations/stage3c-tokens.txt`.
- Treasure, tokens that enter tapped and attacking, and tokens made for an opponent were done in part 4. Copies are in Stage 6.

Part 4: Treasure, counter costs and stun, attacking tokens and battle cry, "up to" targets (done, 8 cards)
- **Treasure** is a token definition with Lotus Petal's ability ({T}, sacrifice: one mana of any color).
- **Counter costs:** `remove_counter_kind` and `remove_counter_count` on activated abilities ('any' is any kind; with several kinds, -1/-1 counters go first). `remove_counters` removes up to N counters of a kind.
- **Stun counters:** a permanent with one that would untap loses a stun counter instead (rule 122.1d), in the untap step and for untap effects.
- **Attacking tokens:** `token_tapped` and `token_attacking` on create_token. The tokens attack only in a combat their controller is attacking in; they were never declared, so they raise no attack triggers.
- **Battle cry:** a keyword; the loader adds "each other attacking creature gets +1/+0 until end of turn". The filter term `attacking`; `each_creature` with `another` leaves out the source.
- **"Up to" targets:** `target_optional` lets a target be left unchosen; rows with the same `target_group` must name different objects (rule 115.3). A spell or ability that chose no targets still resolves; one whose chosen targets are all illegal doesn't.
- **Also:** `target_controller` ("its controller"); `target_opponent`; the `if_you_did` condition ("When you do"); `amount_from 'recipient_artifacts'`; the activation condition `your_turn`; `source_to_opponent`; the trigger event `creates_tokens` (once per batch of tokens).
- Engine tests are in `tests/stage3_extra_tests.cpp`, with fixture cards 111-115 and 15 rejected rows. Writing them found a bug: per-player draws ignored "its controller" and "target opponent", which is now fixed.
- Playable: Generous Plunderer, Glen Elendra Guardian, Cryogen Relic, Wishclaw Talisman, Staff of the Storyteller, Hero of Bladehold, Sanguine Evangelist and Agent Bishop, Man in Black. Tests are in `tests/cube_stage3d_tests.cpp`.
- Engine mutations fail the suite for each new rule. Two that can't change any result yet are left: re-checking an unchosen target, and clearing a stale "its controller" (both need a card with two separate targets). Card mutations are in `tools/mutations/stage3d-treasure-combat.txt`.
- Limits: Generous Plunderer's target opponent is chosen when its upkeep trigger goes on the stack, not when the reflexive trigger triggers (the same player with one opponent).
- The cards still to do moved to Stage 4.

Part 5: combat damage triggers, discard and graveyard-exile costs, amounts from objects (done, 4 cards)
- **Combat damage triggers:** the trigger event `deals_combat_damage`, raised once per creature that deals combat damage to a player. Its `player` is the player dealt damage, so "to an opponent" is player 'opponent'. Prevented damage isn't dealt and doesn't trigger.
- **Discard and exile costs:** `discard_cost` and `exile_graveyard_cost` on activated abilities. The player names the cards in `cost_choice::discard_ids` and `exile_ids`: exactly that many different cards from their own hand or graveyard, never the ability's source. Discarding as a cost is a discard, so "whenever you discard" sees it. The command-line game asks for them.
- **Amounts from objects:** `amount_from 'target_power'` (the first target's power as resolution began, for "gains life equal to its power"), and the action `top_to_hand` with `amount_from 'moved_mana_value'` (the total mana value of the cards it moved).
- **Blood** is a token definition: {1}, {T}, discard a card, sacrifice it: draw a card.
- Engine tests are in `tests/stage3_combat_tests.cpp`, with fixture cards 116-120 and 15 rejected rows.
- Playable: Swords to Plowshares, Dark Confidant, Ivora, Insatiable Heir and Psychic Frog. Tests are in `tests/cube_stage3e_tests.cpp`.
- Mutations: `tools/mutations/stage3e-combat-costs.txt` (cards) and `tools/mutations/engine/stage3e.txt` (engine).
- Limits: revealing a card isn't recorded for the opponent. "Or planeswalker" waits for planeswalkers (Stage 6).
- The cards still to do moved to Stage 4.

Part 6: exalted, "that creature", basic-land entry, into library (done, 10 cards)
- **Exalted:** a keyword. The loader adds "whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn"; each instance triggers. The trigger event `attacks_alone` is raised when exactly one creature is declared as an attacker.
- **"That creature":** the recipient `event_object` is the permanent a triggered ability's event was about (enters, attacks, attacks alone, combat damage).
- **Entering tapped:** the zone replacement `enter_tapped_unless_control_basic`.
- **Into a library:** the action `into_library` puts the target into its owner's library `amount`th from the top (Oust: second). A short library takes it as deep as it goes.
- Engine tests are in `tests/stage3_part6_tests.cpp`, with fixture cards 121-125 and 7 rejected rows.
- Playable: Ignoble Hierarch, Noble Hierarch, Oust and Abandoned Air Temple, plus six cards the engine already supported: Selfless Spirit, Loran of the Third Path, Sheoldred, the Apocalypse, Sylvan Safekeeper, Lotus Cobra and Eternal Witness. Tests are in `tests/cube_stage3f_tests.cpp`.
- Mutations: `tools/mutations/stage3f-exalted-more.txt` (cards) and `tools/mutations/engine/stage3f.txt` (engine).

## Engine mutation runner

`tools/mutate-engine.mjs` runs engine mutants (blocks of "replace this text with that" in `tools/mutations/engine/*.txt`) on a snapshot of `card-game` in a scratch folder, several at a time. The real sources can be edited while it runs.

## Stage 4: triggers, delayed effects and variable amounts (~62 new cards)

- **More trigger events** on the general matcher (cast, draw, discard, land play and leaving the battlefield are done): sacrifice, damage dealt, becomes target, counters, tokens created.
- **Delayed triggers:** next end step, next upkeep, "until your next turn".
- **Linked exile** ("until this leaves the battlefield"), as on Portable Hole and Skyclave Apparition.
- **Variable amounts:** X, "for each", "equal to its power", devotion.
- **Mass effects:** destroy all, return all, each player draws seven, and Wheel- and Timetwister-style effects.
- **Carried over from Stage 3** (each needs one of the above or one more mechanic; part 5 says where each one went):
  - Treasure and Blood cards: Ragavan (dash; exile and cast), Magda, Hullbreacher (replacing an opponent's draws), Currency Converter, Reckoner Bankbuster (crew) and Bloodtithe Harvester (counting your Blood tokens).
  - Combat: Goblin Rabblemaster (must attack), Adeline (power equal to a count), Kappa Cannoneer, Flitterwing Nuisance ("this turn" triggers), Leatherhead (a hexproof counter; "that player"), Malcolm, Black Widow and Barrowgoyf (combat damage triggers that need more).
  - Others: Pest Infestation ("up to X" targets), Moonshadow (cards put into a graveyard together), Hexdrinker (level up) and Parallax Wave (fading).

Part 1: linked exile, scheduled delayed triggers, looking at cards (done, 5 cards)
- **Linked exile** (rule 610.3): the `link` column on an exile of a chosen permanent, or on the new action `exile_chosen` (as `discard_chosen`, but the cards are exiled).
  - `until_source_leaves`: the cards return as soon as the permanent leaves the battlefield. If it has already left when the ability resolves, nothing is exiled.
  - `exiled_with_source`: "the exiled card", returned by a later `return_linked` instruction.
  - A permanent returns under its owner's control; a card from a hand returns to that hand.
- **Scheduled delayed triggers:** the action `schedule` sets up the ability's 'delayed' rows for the next `delay_step` ('end' or 'upkeep'), with no object ("Draw a card at the beginning of the next turn's upkeep").
- **Looking at cards:** `look_library_top` and `look_random_hand`. What a player has seen in a library is forgotten when it is shuffled.
- Engine tests are in `tests/stage4_part1_tests.cpp`, with fixture cards 126-129 and 13 rejected rows. They include a returning card whose entry asks its owner a question.
- Playable: Portable Hole, Deep-Cavern Bat, Tidehollow Sculler, Mishra's Bauble and Urza's Bauble. Tests are in `tests/cube_stage4a_tests.cpp`.
- Goryo's Vengeance and Through the Breach can be spliced onto each other (they are the cube's only Arcane cards), so they wait for splice in Stage 5.
- Mutations: `tools/mutations/stage4a-linked-exile.txt` (cards) and `tools/mutations/engine/stage4a.txt` (engine).

Part 2: variable amounts (done, 8 cards)
- **X in more places:** the filter term `mv<=x` (mana value X or less) for searches and `each_permanent`; X life as an additional cost (`x_life`, rule 119.4); entering counters per X (`per_x`); X passed on to the permanent it becomes (`min_source_x` triggers, ravenous).
- **Amounts from the game:** `amount_from 'source_power'` (last known power if it left), `'count'` with `count_filter` (permanents you control), and `amount_multiplier` (×2, ×-1).
- **Also:** `shuffle_self_into_library`; the target kind `each_permanent` (destroy, exile or return every permanent matching a filter, or every permanent).
- Engine tests are in `tests/stage4_part2_tests.cpp`, with fixture cards 130-137 and 17 rejected rows.
- Playable: Unexpectedly Absent, Green Sun's Zenith, Walking Ballista, Jacked Rabbit, Ouroboroid, Bloodtithe Harvester, Toxic Deluge and Vicious Rivalry. Tests are in `tests/cube_stage4b_tests.cpp`.
- Mutations: `tools/mutations/stage4b-variable-amounts.txt` and `tools/mutations/engine/stage4b.txt`. The first run found that X life could exceed your life total, that "beneath the top X" ignored X, and that the X filter wasn't filled in on fixed amounts; all are fixed.

Part 3: mass effects and turns (done, 7 cards)
- **Wheels:** `shuffle_hand_graveyard` (each recipient, all at once, then each library is shuffled); `exile_self` for "Exile Time Spiral".
- **Face-down exile:** `exile_hand` exiles each recipient's hand face down (rule 406.3; the CLI shows "a face-down card"). With link `exiled_with_source`, a later `return_linked` puts the cards back into their owners' hands.
- **Extra turns:** `extra_turn` (rule 500.7): the most recently created one is taken first, then the usual order resumes.
- **Delayed amounts:** `schedule` with `delay_step 'your_next_main'` waits for the controller's next main phase; with `amount_from 'target_mana_value'` it fixes X for the delayed rows ("add {C} equal to that spell's mana value"). `add_mana` with `amount_x` adds X mana.
- `each_permanent` with no filter is every permanent (Upheaval).
- Engine tests are in `tests/stage4_part3_tests.cpp`, with fixture cards 138-142 and 10 rejected rows.
- Playable: Upheaval, Timetwister, Time Spiral, Memory Jar, Mana Drain, Time Walk and Time Warp. Tests are in `tests/cube_stage4c_tests.cpp`.
- Echo of Eons waits for flashback-style casting of a wheel (Stage 5; done in part 2).

Part 4: sacrifice triggers (done, 2 cards)
- **The `sacrificed` trigger event** (rule 701.21): every sacrifice marks its move (`sacrifice_destination()`): activated and mana ability costs, a spell's additional costs, chosen sacrifices while resolving, and "sacrifice it". `player` is the one who sacrificed it; the object is seen as it was on the battlefield.
- A trigger may now `untap_source`.
- Engine tests are in `tests/stage4_part4_tests.cpp`, with fixture cards 143-144 and 4 rejected rows.
- Playable: Tireless Tracker and Baloth Prime. Tests are in `tests/cube_stage4d_tests.cpp`.

Part 5: fading, "this turn" triggers and the Stage 3 stragglers (done, 2 cards)
- **Fading** (rule 702.32): `remove_counter_or_sacrifice`, a permanent's trigger that removes a counter of a kind or, if it can't, sacrifices the permanent.
- **Granted "this turn" triggers** (rule 603.7): a `card_triggers` row with `granted = 1` isn't the permanent's own; a `grant_trigger` instruction gives it to the controller until cleanup, whether or not the permanent stays.
- A linked exile may target a creature.
- Engine tests are in `tests/stage4_part5_tests.cpp`, with fixture cards 145-146 and 9 rejected rows.
- Playable: Parallax Wave and Flitterwing Nuisance. Tests are in `tests/cube_stage4e_tests.cpp`.
- The other stragglers each need a later mechanic, so they moved:
  - Stage 5: Ragavan (dash), Magda (an anthem for other Dwarves), Hullbreacher (replacing an opponent's draws), Goblin Rabblemaster ("attack each combat if able"; done in Stage 5 part 1), Kappa Cannoneer (improvise and ward), Malcolm and Black Widow (casting a card without paying its cost), Currency Converter (a choice among its linked cards with a result that depends on the card's type), Leatherhead (a hexproof counter and a reflexive trigger targeting "that player's" permanent), Moonshadow ("one or more cards put into your graveyard" as one event), Pest Infestation and Candelabra of Tawnos (X targets, and X in an activation cost).
  - Stage 6: Reckoner Bankbuster (crew), Adeline and Barrowgoyf (characteristic-defining power), Hexdrinker (level up).
- Stage 4 also left cards whose trigger is done but that need a Stage 5 mechanic, for example Mana Crypt (a coin flip), Mana Vault ("doesn't untap"), Fastbond (extra land plays; done in Stage 5 part 1), Screaming Nemesis ("can't gain life") and Surrak ("can't be countered"). They are counted in Stage 5.
- Mutations: `tools/mutations/stage4{c,d,e}-*.txt` (cards) and `tools/mutations/engine/stage4{c,d,e}.txt` (engine).

## Stage 5: static effects, alternative costs, modes and choices (~189 new cards, to be split)

### Part 1: static abilities (done, 251 playable)

- Design: [static-abilities-design.md](static-abilities-design.md).
- New table `card_static_abilities`, which replaces the old flag table (Grim and Basalt Monolith's
  "doesn't untap" moved into it). Effects:
  - Characteristic: `adjust_stats` and `grant_keyword`, fed into the layer system.
  - Rule: `extra_land_plays`, `cost_increase`, `attacks_each_combat` and `doesnt_untap`.
  - Condition: `delirium`.
- Query functions in `static_abilities.h`: `land_plays_allowed`, `adjusted_spell_cost`,
  `must_attack`, `untaps_during_untap` and `has_delirium`. Also `required_attackers` in
  `combat.h`, which policies and test helpers use as the smallest legal attack.
- Triggers: `min_nth_this_turn` ("if it wasn't the first"); `plays_land` now counts its Nth.
- Effects: `apply_continuous` with `amount_from 'count'` scales a stat change ("+1/+0 for
  each"); count filters accept `another`.
- Engine tests are in `tests/static_ability_tests.cpp`, with fixture cards 147-153 and 20
  rejected rows.
- Playable: Thalia, Guardian of Thraben; Dragon's Rage Channeler; Goblin Rabblemaster (Goblin
  token 3019); Fastbond. Tests are in `tests/cube_stage5a_tests.cpp`.
- Mutations: `tools/mutations/stage5a-statics.txt` and `tools/mutations/engine/stage5a.txt`.

### Part 2: alternative costs, evoke and kicker (done, 260 playable)

- New table `card_cost_options`. Each row is one of:
  - `alternative`: paid instead of the mana cost (rule 118.9).
  - `evoke`: an alternative cost; the loader adds the "sacrifice it as it enters" trigger
    (rule 702.74a).
  - `kicker`: an optional extra mana cost (rule 702.33).
- An alternative or evoke cost can pay mana, life, cards exiled from hand matching a filter
  ("a blue card") and permanents you control returned to hand ("an Island"). Conditions:
  `not_your_turn`, `your_turn`, or `control` a permanent matching a filter ("a Swamp").
- Casting: `cost_choice` gained `option`, `kicked`, `pitch_ids` and `return_ids`. Alternatives
  apply only when casting from hand. Cost increases (Thalia) apply to them (rule 601.2f), and a
  kicker adds to whichever cost is paid. All costs that move objects are paid together.
- Effects: conditions `kicked` and `not_kicked`, and `amount_kicked` ("it deals 4 damage
  instead"). New actions `sacrifice_source` and `graveyard_to_bottom`.
- The terminal demo asks which cost to use when a card has options.
- Engine tests are in `tests/alternative_cost_tests.cpp`, with fixture cards 154-161 and 23
  rejected rows.
- Playable: Force of Will, Force of Negation, Daze, Snuff Out, Burst Lightning, Solitude, Grief,
  Endurance and Echo of Eons (flashback, through the existing graveyard casting). Tests are in
  `tests/cube_stage5b_tests.cpp`.
- Waiting for later parts:
  - Planeswalkers (Stage 6): Bitter Triumph, Bone Shards, Mine Collapse, Baleful Mastery.
  - Divided damage: Pyrokinesis, Fury, Fire Covenant.
  - Kicker that changes targets (Tear Asunder), multikicker (Batroc), kicker on permanents
    (Thieving Skydiver, Sowing Mycospawn).
  - Buyback (Corpse Dance), dash, ninjutsu, escape, warp, plot and overload.
  - Subtlety targets a creature spell and puts it on top or bottom.
  - Consult the Star Charts looks at a number of cards equal to your land count.
- Mutations: `tools/mutations/stage5b-alt-costs.txt` and `tools/mutations/engine/stage5b.txt`.

### Part 3: modal spells and escalate (done, 266 playable)

- New table `card_modes`: how many modes a spell chooses (`choose_min`, `choose_max`), whether a
  mode may be chosen more than once (`repeatable`), and escalate (`escalate_discard`: cards
  discarded for each mode after the first, rule 702.120).
- `card_effects.mode` puts each instruction in a mode. A mode can have several instructions
  ("target opponent loses 2 life and you gain 2 life").
- Casting: `cost_choice.modes` lists the chosen modes, and escalate's discards go in
  `cost_choice.discard_ids`. The engine sorts the modes into printed order (rule 700.2). Targets
  are chosen for each mode in that order, and a repeated mode gets its own targets each time.
- `instruction_order` lists the instructions an entry carries out. Resolution and
  `targets_needed` both use it, so targets and instructions line up for modal spells and for
  everything else.
- New condition `target_matches` with `condition_filter` ("counter target spell if it's
  blue"). The target can be any spell or permanent; the check happens as it resolves.
- Only instants and sorceries are modal so far (a permanent has no cast instructions), and a modal instruction can't depend on an
  earlier one (`if_you_did`, `target_controller`).
- The terminal demo asks for modes (and escalate discards) before targets.
- Engine tests are in `tests/modal_spell_tests.cpp`, with fixture cards 162-165 and 19
  rejected rows.
- Playable: Mystic Confluence, Fiery Confluence, Kolaghan's Command, Abrade, Pyroblast and
  Collective Brutality. Tests are in `tests/cube_stage5c_tests.cpp`.
- Waiting for later parts:
  - Modal triggered and activated abilities: Cosmogrand Zenith, Territorial Kavu, The Mightstone
    and Weakstone, Cankerbloom, Umezawa's Jitte (also needs Equipment), Hawkeye, Ertai
    Resurrected, The Ruinous Wrecking Crew.
  - Planeswalkers (Stage 6): Sheoldred's Edict (done in Stage 6 part 1).
  - Suplex needs "if it would die this turn, exile it instead".
- Mutations: `tools/mutations/stage5c-modal.txt` and `tools/mutations/engine/stage5c.txt`.

- **Static ability layer:** anthems, "can't" rules, cost modification (Thalia, Anointed Peacekeeper), extra land plays, play lands or cast spells from other zones (Crucible of Worlds, Yawgmoth's Will, Bolas's Citadel).
- **Alternative and additional costs:** Force of Will, Daze, evoke, kicker, flashback, escape, dash, ninjutsu.
- **Modal spells:** choose one, two or three, including repeated modes.
- **Named choices:** card name, colour, player.
- **Game designations:** monarch, energy, initiative.
- **Randomness:** coin flips, dice, random selection.
- **Keyword mechanics:** cascade, storm, landfall, delirium, connive, explore and others.

## Stage 6: special permanents, card faces and copying (~99 new cards)

- **Planeswalkers:** loyalty, activation once per turn, damage to planeswalkers, and attacking them.
- **Equipment and Auras:** attach, equip, legality and falling off. Also Vehicles and crew.
- **Sagas** (lore counters and chapters) and **Classes** (levels).
- **Card faces:** transform, modal double-faced, adventure and prepare layouts. This needs a `card_faces` schema.
- **Characteristic-defining abilities and animation:** creature lands, and Tarmogoyf-style P/T.
- **Copying:** clones, token copies and copied spells. Also **extra turns and combats**.
- **Draft-only text:** Cogwork Librarian plays as a 4-mana 3/3, and Gleemox carries a digital-only flag.

### Part 1: planeswalkers (done, 272 playable)

The design is in [planeswalker-design.md](planeswalker-design.md).

- Card type `Planeswalker` and the `cards.loyalty` column. A planeswalker enters with that many
  loyalty counters (rule 306.5b), and only planeswalkers have loyalty.
- Loyalty abilities: `card_activated_abilities.loyalty` (+N, 0 or -N) and `loyalty_x` (-X). Each
  permanent may activate one loyalty ability a turn, at sorcery speed, and can't pay more loyalty
  than it has (606.3, 606.4). A loyalty ability has no other cost. `-X` sets X for `amount_x`.
- Static `instant_speed_loyalty`, with the static condition `entered_this_turn` (The Wandering
  Emperor).
- Damage to a planeswalker removes loyalty counters (120.3c). A planeswalker with no loyalty dies
  as a state-based action (704.5i). "Any target" includes planeswalkers, and `target_kind::permanent`
  may now deal damage ("target creature or planeswalker" is `permanent` with the filter
  `creature|planeswalker`).
- Attacking planeswalkers: `attack_action.planeswalker_ids` (and `declare_attackers`) give, for
  each attacker, the planeswalker it attacks, or 0 for the player. If that planeswalker is gone
  or has changed controller by combat damage, the attacker deals no damage (506.4c).
- New target kind `previous_target` ("it": the previous chosen target in the same ability). New
  effect conditions `delirium`, `no_delirium` and `alternative_paid`.
- The terminal demo shows loyalty, asks for X on -X abilities, and asks which planeswalker each
  attacker attacks.
- The oracle cost check in `tests/cube_card_tests.cpp` reads loyalty costs.
- Engine tests are in `tests/planeswalker_tests.cpp`, with fixture cards 166-169 and 18 rejected
  rows.
- Playable: The Wandering Emperor (with the Samurai token 3020), Archon of Cruelty, Sheoldred's
  Edict, Baleful Mastery, Unholy Heat and Sear. Tests are in `tests/cube_stage6a_tests.cpp`.
  Archon of Cruelty's "enters or attacks" is two triggers with the same instructions.
- Waiting for later parts: emblems; the other planeswalkers (see the design doc); Bitter Triumph
  and Bone Shards (a choice of additional costs); Mine Collapse; Get Lost.
- Mutations: `tools/mutations/stage6a-planeswalkers.txt` and `tools/mutations/engine/stage6a.txt`.
  One engine mutant survives: "previous target kept when illegal". "It" only follows a spell's or
  ability's single target so far, and an ability whose only target is illegal doesn't resolve,
  so no card reaches that case yet.

### Part 2: Equipment and Vehicles (done, 278 playable)

The design is in [equipment-design.md](equipment-design.md).

- `permanent::attached_to`, and the effect action `attach`. Equip is an ordinary activated
  ability: its mana cost, `sorcery_speed`, and one `attach` row with target `creature` and filter
  `you_control`. Only an Equipment attaches.
- Static abilities with `affects = 'attached'` and triggers with `subject = 'attached'` are about
  the equipped creature ("equipped creature gets ...", "whenever equipped creature dies").
- State-based actions unattach an Equipment whose creature is gone or no longer a creature, and
  an Equipment that is itself a creature (704.5n, 301.5c).
- Vehicles: noncreature artifacts with power and toughness. `card_activated_abilities.crew` is
  the crew cost, paid with `cost_choice::tap_ids`; static `crew_bonus` (the Pilot token).
- Trigger event `blocks`. Effect condition `no_source_counters` with `counter_kind`.
- The terminal demo shows attachments and asks which creatures crew.
- The oracle cost check reads "Equip {N}" and "Crew N".
- Engine tests are in `tests/equipment_tests.cpp`, with fixture cards 170-173 and 18 rejected rows.
- Playable: Stoneforge Mystic, Lavaspur Boots, Skullclamp, Lightning Greaves, Reckoner Bankbuster
  (with the Pilot token 3021) and Smuggler's Copter. Tests are in `tests/cube_stage6b_tests.cpp`.
  Lavaspur Boots' ward is the equipped creature's `becomes_target` trigger written on the
  Equipment; Smuggler's Copter's "attacks or blocks" is two triggers.
- Waiting for later parts: living weapon and "For Mirrodin!", attaching from other zones and to
  new tokens, Umezawa's Jitte, Lion Sash, Iron Man Armor, Esika's Chariot, The Fantasticar and
  Auras (see the design doc).
- Mutations: `tools/mutations/stage6b-equipment.txt` and `tools/mutations/engine/stage6b.txt`.
  One engine mutant survives: "attached rule static ignored". `static_affects` handles
  `affects_attached` for rule statics, but the loader allows `attached` only on adjust_stats and
  grant_keyword, which use the layer system instead. The branch stays so a later rule static
  can't match every permanent by accident.

### Part 3: adventures and prepare (done, 282 playable)

The design is in [card-faces-design.md](card-faces-design.md).

- `card_faces (card_id, face_card_id, kind, enters_prepared)` links a creature to its second face,
  an instant or sorcery that is a `cards` row with `is_face = 1`. A face may repeat a card's name
  ("Lightning Bolt"): `cards.name` is unique only among non-faces, decks and the cube catalog
  skip faces, and the generator writes faces at 4000 + CubeList line.
- Adventures (rule 715): `cost_choice::adventure` casts the card from hand as its adventure. On
  the stack it has only the adventure's characteristics; it leaves as the whole card. Resolving,
  it is exiled with a lasting cast permission for the creature; countered or not resolving, it
  goes to the graveyard.
- Prepare: `permanent::prepared`, effect action `prepare` (target `self`), and
  `prepared_cast_action` / `cast_prepared`, which casts a copy of the prepare spell for its mana
  cost and timing and unprepares the permanent. Copies (`stack_entry::copy`) cease to exist when
  they leave the stack (707.10a).
- Static `blocks_only_flying`. An intervening "if you control N or more ..." (603.4):
  `card_triggers.if_controls_filter` / `if_controls_count`, checked again by the effect condition
  `controls_at_least` with `condition_filter` / `condition_count`.
- The terminal demo shows faces and prepared permanents and has `adventure` and `cast-prepared`
  commands; the replay policy tries both.
- Engine tests are in `tests/card_face_tests.cpp`, with fixture cards 174-181 and 24 rejected
  rows plus a deck that lists a face.
- Playable: Brazen Borrower, Embereth Shieldbreaker, Emeritus of Conflict and Emeritus of
  Abundance. Tests are in `tests/cube_stage6c_tests.cpp`.
- Waiting: Emeritus of Ideation (exile eight cards from the graveyard as a cost of a "you may"),
  Vastlands Scavenger (a creature from among milled cards), split cards (Life // Death),
  transform and the other face layouts.
- Mutations: `tools/mutations/stage6c-faces.txt` and `tools/mutations/engine/stage6c.txt`.

### Part 4: transform (done, 286 playable)

The design is in [transform-design.md](transform-design.md).

- `card_faces.kind` adds `transform` (a transforming double-faced card: back face without a
  mana cost, its colors in `face_colors`) and `modal` (a modal double-faced card: both faces have
  costs). Both faces are permanents. The generator reads the `transform` and `modal_dfc`
  layouts and gives each face the keywords its own text names.
- `permanent::transformed` / `whole_card`: transforming (701.28) swaps the face that is up on the
  same object, so counters, damage and attachments stay. Effect action `transform` (target
  `self`) does nothing if the permanent transformed since the ability went on the stack
  (701.28f). The trigger event `transforms` ("when this transforms into ...") is subject `self`
  on a double-faced card. Leaving the battlefield, it is the whole card, front face up (712.8a).
- A transforming back face's mana value is its front's (712.8e); an MDFC face uses its own.
- `cost_choice::back_face` casts an MDFC as its back face, for that face's cost and timing; the
  permanent enters with that face up and can transform to its front.
- Static `prevent_damage_to_self`. `discard_chosen` with `optional` is an up-to choice ("you may
  choose a nonland card"); a following `if_you_did` instruction needs a card chosen.
- The terminal demo shows transformed permanents and has a `back-face` command; the replay
  policy tries back faces.
- Engine tests are in `tests/transform_tests.cpp`, with fixture cards 182-185 and 14 rejected rows.
- Playable: Concealing Curtains, Ulvenwald Oddity, King T'Challa and Monica Rambeau. Tests are in
  `tests/cube_stage6d_tests.cpp`.
- Waiting: the other double-faced cards (planeswalker backs, daybound, sagas, lands) need
  their own mechanics first.
- Mutations: `tools/mutations/stage6d-transform.txt` and `tools/mutations/engine/stage6d.txt`.

### Part 5: planeswalker back faces (done, 289 playable)

- Effect action `exile_return_transformed` (target `self`): exiles the permanent and returns it
  transformed under its owner's control, a new object with its back face's printed loyalty.
  Nothing happens if it left or changed face first; a card that can't transform stays exiled.
- Conditions `graveyard_at_least` (with `condition_count`) and `target_card_matches` (the
  ability's targeted graveyard card, as resolution began: "If it's a green card"). A
  `controls_at_least` filter may use `another` ("a red permanent other than Ajani").
- `until_your_next_turn` on `apply_continuous`, `adjust_stats` and `grant_trigger`: kept past
  cleanup and ended as the controller's next turn begins.
- Emblems: `create_emblem` (a granted trigger row that lasts the game, `Battle::emblems`) and
  `no_maximum_hand_size` (`hand_size_limit`).
- `amount_from 'half_library'` for draws. `card_triggers.once_per_batch`: "one or more ... die"
  triggers once for objects leaving the battlefield together (603.2c).
- Reflexive triggers: `reflexive_trigger` (amount = an ability index) puts the `reflexive` rows
  on the stack as it resolves; they choose their targets then (603.12). Damage may use
  `amount_from 'count'`.
- `sacrifice_unchosen`: each player keeps one nonland permanent for each `choice_filter` type
  (each permanent for a different one, as many as possible) and sacrifices the rest, through
  `permanent_choice_purpose::keep`. The view suggests a largest valid set.
- Engine tests are in `tests/planeswalker_face_tests.cpp`, with fixture cards 186-190 and 21
  rejected rows.
- Playable: Jace, Vryn's Prodigy, Ajani, Nacatl Pariah and Tamiyo, Inquisitive Student. Tests
  are in `tests/cube_stage6e_tests.cpp`.
- Limits: Tamiyo's +2 trigger is "a creature an opponent controls attacks", which is the same
  with two players.
- Mutations: `tools/mutations/stage6e-planeswalker-faces.txt` and `tools/mutations/engine/stage6e.txt`.

## Legal actions and random-play fuzzing (done)

The foundation for training a model to play: an action space and a way to shake out engine bugs.

- `legal_game_actions(b)` (`game_actions.h`, `legal_actions.cpp`) lists a capped, deterministic
  subset of the legal actions for `current_decision(b)`, always including passing or declining
  where that is legal. It covers passing, lands, spells from hand, graveyard, exile permissions,
  adventures, back faces and prepared permanents (with alternative costs, kicker, modes,
  escalate, X, Phyrexian life, sacrifices, pitches and returns), activated and loyalty abilities
  (with crew, discard and exile costs), mana abilities, attacks, blocks, combat damage, the
  cleanup discard, the opening hand, and every paused choice. Each candidate is kept only if
  `is_legal_game_action` accepts it, so no rule is written twice. Mana comes from the pool
  automatically and hybrid symbols use the engine's default; `tap_action` is left out (it is
  `mana_action` ability 0).
- (The caps and the order below were replaced in the rules audit; see `legal_action_caps` in `game_actions.h`.)
  Large spaces are cut off in a fixed order at the caps in `legal_action_caps`: X up to 10 (and
  what is affordable), 48 target sets (from 384 product rows) and 96 cost choices per way of
  casting, 64 card subsets, 8 subsets per cost component (32 sacrifice rows), every Phyrexian
  pick up to 3 symbols (and the engine default), crew as the strongest creatures first then
  minimal sets (8 sets, 512 looked at), every attack subset up to 6 attackers (then none, all,
  each alone, all but each one; must-attack creatures always added; every attacker at the player
  or every one at a single planeswalker, never a mix; 96 legal declarations), every block
  combination up to 96 (then none, each single block, all on one attacker, 16 pairs on each
  attacker, spread out), 48 damage assignments (lethal in order with the rest on the player or
  one blocker, or all on one blocker), 64 library_look arrangements (scry/surveil: all top and
  all away first, splits of the first 6 cards, every order up to 3 on top; arrange: every order
  up to 4 cards) and 48 prevention splits. After two refused target sets in a row with none
  accepted, the rest for that cost are skipped.
- `format_game_action` / `parse_game_action` (`action_text.cpp`) write an action as one line.
- `fuzz_games` (`tools/fuzz_games.cpp`) plays seeded games between random policies (`uniform`
  over the listed actions, or `kinds`: a kind first, then an action of it) with random two-color
  decks of 23 implemented cube cards and 17 basics. It fails a game on an exception, a crash or
  hang (a journal file survives the process), a decision with no listed action, a listed action
  the engine refuses, 3000 actions in one turn, a broken invariant (each card in one place,
  unique object IDs, state-based actions done whenever a player has priority, listing changing
  nothing), or a log that doesn't replay to the same game. Each failure is a replay file that
  `fuzz_games --replay` feeds to `replay_game`.
- Runs: 2000 uniform games (seeds 1-2000, 40-turn cap) and 3000 `kinds` games (seeds
  2001-5000, 60-turn cap), all clean after one fix.
- Bug found and fixed: a token that died to a state-based action stayed in the graveyard until
  the next check, so a player could get priority with it there (rule 704.3: the checks repeat).
- Engine tests are in `tests/legal_actions_tests.cpp`; mutations in
  `tools/mutations/engine/legal-actions.txt`.

## Stage 7: the remaining cards

Stage 7 works through the cards left after Stage 6, in order of cards unlocked per unit of
engine work (see the ranking that opened the stage). Independent pieces run in parallel
worktrees and are merged, tested and mutation-checked together.

### Part 1: cards needing little or no engine work (done, 302 playable)

- Cards: Containment Priest, Deathrite Shaman, Path to Exile, Cogwork Librarian (as a vanilla
  4-mana 3/3), Teferi, Hero of Dominaria, Torsten, Founder of Benalia, Castle Doom, Spectacular
  Spider-Man, Krang, Utrom Warlord, Sedgemoor Witch, Witherbloom Apprentice, Eagles of the North
  and Oliphaunt. Tests are in `tests/cube_stage7a_tests.cpp`, `cube_stage7b_tests.cpp` and
  `cube_stage7c_tests.cpp`.
- Engine: `search_library` may be performed by the target's controller (Path to Exile).
- Fix: tokens now get the same entering replacements as cards (rule 614.12), such as
  "permanents enter tapped". Tests are in `tests/token_tests.cpp`.
- Mutations: `tools/mutations/stage7a-removal-graveyard.txt`, `stage7b-teferi-torsten-castle.txt`,
  `stage7c-magecraft-cyclers.txt`, `engine/stage7a.txt` and `engine/token-entering.txt`.
### Part 2, lane A: conditions, tap and untap, keyword counters (done)

- Effect conditions `revolt` (a permanent left the battlefield under the controller's control this
  turn, `Player::permanent_left_turn`, set by the zone move), `library_empty`, and
  `nth_resolution` / `not_nth_resolution` (with `condition_count`; activated and triggered
  abilities only). Resolutions are counted per object, event and ability index in
  `Battle::ability_resolutions`, counted as the ability starts to resolve (after its targets are
  checked, so a fizzled one doesn't count) and cleared as each turn begins.
- Static conditions `control` (with `condition_filter`, read from printed characteristics, so the
  statics never consult themselves) and `hand_at_most` (with `condition_count`); new
  `card_static_abilities` columns `condition_filter` and `condition_count`.
- Actions `win_game` (target `you`), `tap` and `untap` (a chosen creature or permanent; untapping a
  stunned permanent removes a stun counter instead) and `tap_or_untap` (always `optional`: its
  tapped state switches, the only choice that changes anything).
- Keyword counters: flying, lifelink, hexproof and indestructible counters give the keyword (rule
  122.1b). They are part of the projection's starting keywords, so "loses all abilities" removes
  them whatever the timestamps.
- `remove_counters` with `counter_kind 'any'` (target `self`, amount 1, optional): its controller
  is asked about each kind of counter on it in turn (no new decision kind; it is the optional
  choice), and `if_you_did` follows only a removal. An optional `discard` counts as done only if
  a card was discarded.
- `previous_target` also works with `destroy` and `double_counters` and may have a
  `target_filter` it must still match ("destroy it if its mana value is 4 or less").
  `each_permanent` may be dealt damage.
- Engine tests are in `tests/condition_tap_counter_tests.cpp`, with fixture cards 200-212 and
  rejected rows.
- Playable: Fatal Push, Doctor Doom, Carnage Interpreter, Scythecat Cub, Omnath, Locus of
  Creation, Jace, Wielder of Mysteries, Formidable Speaker, Sewer-veillance Cam, Leatherhead,
  Swamp Stalker and Arwen, Mortal Queen. Tests are in `tests/cube_stage7d_tests.cpp`.
- Limits: Doctor Doom's "artifact creature or a Plan" and Guarded Smith-style conditions read
  printed types, so an animated artifact doesn't count. Omnath's "each planeswalker you don't
  control" and Leatherhead's "that player" are the opponent with two players.
- Not done: The Wondrous Wasp (an ability loss that lasts while its source remains), Manifold Key
  ("can't be blocked this turn"), Candelabra of Tawnos ({X} in an activation cost) and
  Metamorphosis Fanatic (miracle).
- Mutations: `tools/mutations/stage7d-conditions-tap-counters.txt` and
  `tools/mutations/engine/stage7d.txt`.
### Part 2, lane B: cost kinds and library extensions (done)

- `card_additional_costs` kinds `discard` and `exile_graveyard` (`amount` cards, paid with
  `cost_choice::discard_ids` and `exile_ids`) and `life` (`amount` life, rule 119.4). Rows with
  `choice = 1` are one choice ("sacrifice a creature or discard a card"): the caster pays exactly
  one, named by `cost_choice::additional_choice` (its position). A chosen sacrifice follows the
  card's other sacrifices in `sacrifice_ids`.
- `card_cost_options`: an alternative cost may sacrifice permanents (`sacrifice`,
  `sacrifice_filter`; Mine Collapse). New kinds `delve` (rule 702.66: `cost_choice::delve_ids`,
  each pays one generic mana of the total cost, after increases) and `buyback` (rule 702.27: an
  optional extra mana cost, `cost_choice::buyback`; a spell that resolves goes to its owner's hand).
- Effects: `look_rest 'graveyard'` for `look_take`; a library look's size may be `amount_from
  'count'` ("the number of lands you control"); `hand_to_library_top` (Brainstorm: N cards from
  hand on top in any order, through a `hand_choice` with `to_library_top`, top card first); and
  `search_library` with amount N for "up to N cards" (the searcher picks one at a time on the same
  request, and the cards move together).
- The terminal demo asks for the additional cost choice, its discards and exiles, delve cards,
  buyback and an alternative cost's sacrifices.
- Engine tests are in `tests/cost_and_library_tests.cpp`, with fixture cards 220-233 and 31
  rejected rows.
- Playable: Brainstorm, Dig Through Time, Bitter Triumph, Bone Shards, Mine Collapse, Corpse Dance,
  Malevolent Rumble (with the Eldrazi Spawn token 3035), Consult the Star Charts and Brightglass
  Gearhulk. Tests are in `tests/cube_stage7e_tests.cpp`.
- Waiting: Vastlands Scavenger (Bind to Life puts a creature card from among the milled cards onto
  the battlefield).
- Mutations: `tools/mutations/stage7e-costs-library.txt` and `tools/mutations/engine/stage7e.txt`.
### Part 2, lane C: converge, sunburst, explore, fight and exile-instead (done)

- Casting a spell records how many colors of mana were spent (`stack_entry.colors_spent`).
  `amount_from 'colors_spent'` (converge) and the condition `target_mv_at_most_colors_spent`
  (Prismatic Ending) read it, and sunburst permanents enter with that many counters.
- Mana abilities may remove a counter from their source as a cost, and a land may be sacrificed
  when it has none left (Gemstone Mine, Pentad Prism).
- Actions `explore` (rule 701.44, asked as a one-card surveil) and `fight` (rule 701.14), and
  `exile_if_dies`: "if that creature would die this turn, exile it instead", ended at cleanup.
- The Map token (3038): {1}, {T}, sacrifice it: target creature you control explores, sorcery speed.
- Cards: Prismatic Ending, Together as One, Pentad Prism, Gemstone Mine, Get Lost, Sentinel of
  the Nameless City, Suplex and Mawloc. Engine tests are in `tests/converge_explore_fight_tests.cpp`,
  card tests in `tests/cube_stage7f_tests.cpp`. Mutations: `tools/mutations/stage7f-converge-explore-fight.txt`
  and `tools/mutations/engine/lane-c.txt`.

### Part 2, lane D: player-rule statics (done)

- Static `play_lands_from_graveyard` (`may_play_lands_from_graveyard`): its controller plays a land
  from their graveyard with `graveyard_cast_action` / `cast_from_graveyard`, as their land play
  for the turn (no targets or cost choices). The CLI's `cast-graveyard` and the replay policy
  accept lands.
- Static `draw_limit` (`draws_allowed_per_turn`, with `player` and `amount`): the players it names
  can't draw more than `amount` cards each turn, counting draws before it applied. A draw they
  can't make doesn't happen, so nothing replaces it and an empty library doesn't lose.
- Static `sorcery_speed_casting` (`casts_only_at_sorcery_speed`, with `player`): those players
  cast spells only in their own main phase with an empty stack, even with flash, from any zone.
- Effect action `sorceries_as_flash` (target 'you', `until_your_next_turn` 1):
  `Player::sorceries_as_flash`, cleared by `expire_until_turn_of` as that player's turn begins.
  An opponent's `sorcery_speed_casting` still wins.
- Trigger event `you_become_target` (subject 'any', no filter, `player` = who controls the spell
  or ability): raised once per spell or ability for each player it targets.
- Engine tests are in `tests/player_rule_static_tests.cpp`, with fixture cards 260-266 and 19
  rejected rows.
- Playable: Crucible of Worlds, Icetill Explorer, Narset, Parter of Veils, Teferi, Time Raveler
  and Leovold, Emissary of Trest ("you or a permanent you control" is two triggers). Tests are in
  `tests/cube_stage7g_tests.cpp`.
- Limits: revealing Narset's card isn't recorded; modal double-faced cards with a land face can't
  be played from a graveyard yet (no MDFC land faces exist).
- Mutations: `tools/mutations/stage7g-player-rules.txt` and `tools/mutations/engine/stage7g.txt`.

### Part 3 (lane E): subtypes and lasting continuous effects (done, 343 playable)

- Layer 4 now has subtypes: `permanent_characteristics::subtypes`, `current_has_subtype`, and
  continuous operations `add_subtype` and `set_subtypes` (arguments are subtypes separated by
  spaces). Target filters, `control_subtype` conditions and the dependency order read current
  subtypes (a subtype term reads layer 4).
- Static effect `add_subtype` ("Each land is a Swamp in addition to its other land types"). A land
  that gains a basic land type gains its intrinsic mana ability (rule 305.6).
- `card_effects.duration`: `indefinite` (as long as the object stays, "becomes a Kithkin Spirit")
  or `while_source` ("for as long as this creature remains on the battlefield"; the effect stops
  applying when the source leaves and is cleaned up at the next cleanup).
- `card_effects.then_subtype`: each object an instruction puts onto the battlefield has these
  subtypes for as long as it stays ("It's a Phyrexian in addition to its other types").
- Effect condition `source_matches` with `condition_filter` ("If this creature is a Spirit"),
  checked per row as it resolves, so a row that changes the subtype comes last.
- Keyword `unblockable` ("It can't be blocked this turn", granted until end of turn).
- `grant_protection` argument `opponents` ("protection from each of your opponents").
- Creature lands animate with `apply_continuous` rows on 'self' (add_type, add_subtype,
  set_colors, set_stats, keywords). Lands may now use target 'self' and 'another' filters.
- Target `ability` ("counter target activated or triggered ability": a non-spell stack entry;
  `legal_game_actions` offers each one) and `countered_source` ("that permanent": the source of
  the ability an earlier counter instruction of the same ability countered, if it is still on the
  battlefield and matches the target filter).
- Engine tests are in `tests/subtype_effect_tests.cpp` (fixture cards 280-289, 21 rejected rows)
  and `tests/legal_actions_tests.cpp`.
- Playable: Celestial Colonnade, Restless Vinestalk, Creeping Tar Pit, Urborg, Tomb of Yawgmoth,
  Yavimaya, Cradle of Growth, Figure of Destiny, Figure of Fable, Portal to Phyrexia and Tishana's
  Tidebinder. Tests are in `tests/cube_stage7h_tests.cpp`.
- Not yet: Badgermole Cub (earthbend's granted "when it dies or is exiled, return it" trigger and
  the triggered mana ability "whenever you tap a creature for mana, add an additional {G}").
- Mutations: `tools/mutations/stage7h-lane-e.txt` and `tools/mutations/engine/stage7h-subtypes.txt`.

### Part 3 (lane F): combat restrictions and attack triggers (done, 348 playable)

- Trigger events `player_attacks` ("whenever you attack": once per combat, as one or more
  creatures are declared as attackers; player 'opponent' is "whenever an opponent attacks") and
  `attackers_unblocked` (once, as blockers are declared, if one or more creatures attacking a
  player rather than a planeswalker are unblocked). Both are about a player: subject 'any', no
  filter; `player` is the attacking player.
- Statics `min_blockers` ("can't be blocked except by N or more creatures", with menace the larger
  number counts), `cant_be_blocked_by` (blockers matching the new `object_filter` column can't
  block it), `combat_damage_unpreventable` (combat damage the affected creatures would deal can't
  be prevented, by shields or protection) and `power_equals_count` (a characteristic-defining
  power, rule 604.3: the number of permanents matching `object_filter`, counted in layer 7a after
  type and ability changes).
- Keyword shadow (702.28): blocks and is blocked only by creatures with shadow.
- `amount_from 'event_amount'`: the combat damage a `deals_combat_damage` event dealt ("it deals
  that much damage to target planeswalker that player controls"). `game_event::amount` and
  `stack_entry::event_amount` carry it.
- Actions `cant_block` and `cant_be_blocked` (this turn): on a creature ('creature', 'self') or on
  every creature a player controls, including later arrivals ('player', 'opponent',
  `each_player` for "creatures can't block this turn"). They are rules effects
  (`Battle::combat_restrictions`), not abilities, and end at cleanup.
- `sacrifice` choice filters may say 'another' (not the ability's source). After an optional
  sacrifice or discard, `if_you_did` needs something to have been sacrificed or discarded.
- No new player decision: blocks and attacks are still checked by `declare_blockers`, which
  `legal_game_actions` already filters through.
- Engine tests are in `tests/combat_restriction_tests.cpp`, with fixture cards 300-314 and 23
  rejected rows.
- Playable: Troll of Khazad-dûm, Questing Beast, Gut, True Soul Zealot (with the Skeleton token
  3047; "Choose a Background" does nothing outside Commander), Adeline, Resplendent Cathar (with
  the White Human token 3048) and Coveted Jewel. Tests are in `tests/cube_stage7i_tests.cpp`.
- Limits: Adeline's power is defined only on the battlefield (in other zones it is 0), and her
  token attacks the player, as every token that enters attacking does.
- Waiting: Raffine, Scheming Seer (connive), Inti, Seneschal of the Sun and Headliner Scarlett
  (playing an exiled card, lands included, until a later turn), Aragorn, King of Gondor (the
  monarch), Kappa Cannoneer (improvise) and Dauthi Voidwalker (exiling with void counters and
  playing such a card free). Their combat parts (`player_attacks`, `cant_block`,
  `cant_be_blocked`, shadow) are done.
- Mutations: `tools/mutations/stage7i-combat-attack-triggers.txt` and
  `tools/mutations/engine/stage7i-combat.txt`.

### Part 3 (lane G): impulse play and dash (done, 353 playable)

- Cards: Ragavan, Nimble Pilferer, Laelia, the Blade Reforged, Elite Spellbinder, Practiced
  Scrollsmith and Tersa Lightshatter. Tests are in `tests/cube_stage7j_tests.cpp`.
- Engine: impulse play. An exiling instruction (`exile_library_top`, new; `exile_graveyard_random`,
  new; `exile_chosen`; `exile_graveyard_card`) can grant "you may play/cast that card" with the
  `then_play` columns: lands too (`play`) or spells only (`cast`); this turn, until the end of
  your next turn, or for as long as it stays exiled; free, or costing {N} more; to the
  controller or to the card's owner. It extends the temporary cast permissions (an exiled land is
  played with a land play, through `permitted_cast_action`, and listed by `legal_game_actions`).
- Engine: trigger event `put_into_exile` ("whenever one or more cards are put into exile from your
  library and/or your graveyard"), with from_zone `library|graveyard` and `once_per_batch`.
- Engine: dash (cost option kind `dash`): haste while dashed, and the loader adds the delayed
  "return it to its owner's hand at the beginning of the next end step".
- Engine: "discard up to N cards, then draw that many" (`discard_chosen` for 'you' with
  optional, and draw `amount_from 'discarded'`), and an intervening "if there are N or more cards
  in your graveyard" (`card_triggers.if_graveyard_count`, rows rechecked with
  `graveyard_at_least`).
- Fix: a permanent's keywords on the no-continuous-effects fast path now include dash's haste.
- Engine tests (fixtures 320-326) are in `tests/impulse_tests.cpp` and
  `tests/legal_actions_tests.cpp`. Mutations: `tools/mutations/stage7j-impulse.txt` and
  `engine/impulse.txt`.
- Not done, with blockers: Chandra, Torch of Defiance (casting during resolution, emblem),
  Etali, Primal Conqueror (casting any number during resolution, poison counters), Urza, Lord
  High Artificer (tapping an artifact for mana and a Construct token with a characteristic-defining
  power), Fallen Shinobi (ninjutsu), The Legend of Roku (Sagas and firebending). A permission
  can't cast an adventure or back face (as before).

### Part 3 (lane H): divided damage and copies of spells (done, 361 playable)

- Cards: Fury, Pyrokinesis, Fire Covenant (divided damage); Brain Freeze, Tendrils of Agony
  (storm); Lose Focus (replicate); Chain of Smog, Chain Lightning ("that player may copy this
  spell"). Sedgemoor Witch and Witherbloom Apprentice now also trigger on copies (magecraft).
  Tests are in `tests/cube_stage7k_tests.cpp`.
- Engine: a `divided` damage instruction (rule 601.2d): the division is chosen with the targets,
  in `cost_choice::division` for a spell and `trigger_action::division` for a trigger; an illegal
  target's share isn't dealt. `copy_spell` (rule 707.10) copies the spell for you or the earlier
  target's controller, optionally after paying `unless_pays`; a copy with targets asks its
  controller to keep or change them (decision `copy_targets`, `copy_action`) and goes on the stack
  above the original. The `storm` keyword and `replicate` cost options add "when you cast this
  spell" copy triggers (copy counts from the spell as cast: spells cast before it this turn, or
  times replicate was paid). `card_triggers.or_copy` makes a cast trigger see copies
  ("whenever you cast or copy"). Fix: a replicate cost option is not an alternative cost.
- Fixture cards 340-349 and engine tests in `tests/divided_copy_tests.cpp`; legal-action tests
  in `tests/legal_actions_tests.cpp`.
- Mutations: `tools/mutations/stage7k-divided-copies.txt` and `engine/divided-copies.txt`.

### Part 4 (lane I): the monarch, linked exile and blink (done, 370 playable)

- Cards: Palace Jailer, Emberwilde Captain, Okoye, Mighty and Adored, Aragorn, King of Gondor,
  Forth Eorlingas! (the monarch); Skyclave Apparition, Leyline Binding (linked exile, domain);
  Displacer Kitten, Phelia, Exuberant Shepherd (blink). Tests are in
  `tests/cube_stage7l_tests.cpp`.
- Engine: the monarch (rule 724, `Battle::monarch`, `monarch.cpp`): action `become_monarch`; the
  draw at the monarch's end step and "combat damage to the monarch" are real triggers from a
  hidden rules card ("The Monarch"), so they use the stack and need no new decision. Effect
  condition `monarch`; `card_triggers.monarch` (`you_attacked`: an opponent attacks you, not just
  your planeswalkers, while you're the monarch; `attacked`: the creature attacks the player who
  is the monarch); link `until_opponent_monarch` on `exile`. `amount_from 'recipient_hand'`
  (damage equal to the cards in that player's hand). `grant_trigger` may now be in a sorcery's or
  instant's `cast` rows, and with target `previous_target` the granted trigger is about that
  creature only; `once_per_batch` works for `deals_combat_damage` ("one or more creatures deal
  combat damage"). `create_linked_token` (with link `exiled_with_source`): each owner of a card
  still exiled with the source creates the token as an X/X, X the card's mana value.
  `exile_return` is now loadable ("exile, then return it under its owner's control"; a token
  doesn't return). Condition `it_returned_to_you` after `return_it` in delayed rows. Domain:
  statics `domain_cost_reduction` (the spell's generic cost, after increases) and
  `stats_equal_domain` (layer 7a, on the battlefield). The CLI shows who is the monarch.
- Fixture cards 360-372 and engine tests in `tests/monarch_blink_tests.cpp`. Cube tokens 3090
  (Illusion) and 3091 (Human Knight).
- Limits: becoming the monarch while already the monarch does nothing; two granted
  once-per-batch triggers from the very same card object would count as one (a singleton cube
  can't produce that); `stats_equal_domain` isn't applied outside the battlefield.
- Not yet: Territorial Kavu, because its attack trigger is modal ("choose one") and triggered
  abilities have no modes yet (`stats_equal_domain` for its power and toughness is done and
  tested with a fixture). Aang's Iceberg, because waterbend (tapping artifacts and creatures to
  help pay) isn't modelled.
- Mutations: `tools/mutations/stage7l-lane-i.txt` and `engine/stage7l-monarch-blink.txt`. After
  the merge, tests were added for four survivors: becoming the monarch ends no other kind of link,
  combat damage to a player who isn't the monarch raises no trigger, a domain reduction larger than
  the generic cost leaves {0}, and an owner with nothing exiled gets no (0/0) linked token.

### Part 4 (lane K): graveyard recursion and finishers (done, 378 playable)

- Cards: Uro, Titan of Nature's Wrath and Phlage, Titan of Fire's Fury (escape); Woodfall Primus
  (persist); Worldspine Wurm; Blightsteel Colossus (infect); Emrakul, the Aeons Torn; Seasoned
  Pyromancer; Yawgmoth's Will. Tests are in `tests/cube_stage7n_tests.cpp`.
- Engine: escape is `card_graveyard_casting.escape_exiles` (the other graveyard cards go in
  `cost_choice::exile_ids`; the spell and its permanent are `escaped`, read by effect condition
  `not_escaped`). The `persist` keyword adds its trigger (`return_it_from_graveyard`, with a
  -1/-1 counter). `infect` turns damage into poison counters (`Player::poison`, ten lose) and
  -1/-1 counters. `shuffle_it_into_library` and `owner_shuffles_graveyard` are for a card's own
  "put into a graveyard from anywhere" trigger; zone replacement `shuffle_into_library_instead`
  is the card's own in every zone. Keyword rows `cant_be_countered` and
  `protection_from_colored_spells` (a spell's targets and damage only). `amount_from
  'discarded_nonland'` counts tokens; `card_activated_abilities.from_graveyard` exiles the card
  from its owner's graveyard as a cost. `play_from_graveyard` and `exile_instead_of_graveyard`
  last the turn: `cast_from_graveyard` then takes any card for its own cost
  (`cost_choice::graveyard_play` picks that over the card's own flashback or escape).
- No new decision kind: the CLI has `activate-graveyard` and asks for escape's cards, legal
  actions list each way, and the replay policy tries them.
- Fixture cards 400-412 and engine tests in `tests/graveyard_finisher_tests.cpp`.
- Mutations: `tools/mutations/stage7n-lane-k.txt` and `engine/stage7n-graveyard-finishers.txt`.
  After the merge, a test was added for an ability whose source has left the battlefield (still
  not a spell, for both targeting and damage), and the "escape on an instant" rejected row no
  longer trips the flashback check first. "return_it" and "shuffle_it" from another zone were
  removed as equivalent.
- Not yet: Goryo's Vengeance and Through the Breach, because splice onto Arcane isn't
  implemented (their own effects fit existing actions). Animate Dead and Necromancy, because
  Aura spells aren't supported (an Aura that targets a graveyard card, then enchants the
  creature it returned and sacrifices it when the Aura leaves).
- Known limits: a discard or mill replaced by `shuffle_into_library_instead` raises no discard
  event. Poison counters are only given by infect damage.

### Part 4 (lane L): spell-count triggers, emblems and planeswalkers (done, 390 playable)

- Cards: Cosmogrand Zenith, Cori-Steel Cutter, Sage of the Skies, Stormchaser's Talent (spell-count
  triggers, flurry, a Class); Thor, God of Thunder; Professor Dellian Fel, Chandra, Torch of
  Defiance, Wrenn and Six, Dack Fayden, Jace, the Mind Sculptor, Elspeth, Storm Slayer, Liliana of
  the Veil (planeswalkers and their emblems). Tests are in `tests/cube_stage7o_tests.cpp`.
- Engine: modal triggered abilities (`mode` on `triggered` rows; the modes are picked as the
  trigger is put on the stack, `trigger_action::modes`). Since the merge with lane N, the ability's
  modes are a `card_ability_modes` row (see Part 5, lane N), and its modes may choose targets.
  Attach with target `created_token` ("you may attach this Equipment to it"). `amount_from
  'event_amount'` is a cast spell's mana value or the life gained; trigger event `gains_life`
  (`engine_detail::player_gains_life` raises it for every life gain). `cast_exiled` ("you may cast
  that card" as the ability resolves, rule 608.2g): an optional choice naming the card, answered by
  declining or by `permitted_cast_action` (`cast_during_resolution`); the spell goes under the
  resolving ability. Condition `if_you_didnt`. `change_control` is loadable ("gain control of target
  artifact"), and with target `event_targets` in a cast trigger with `targets_permanent` it takes
  the permanents the spell targeted. `graveyard_retrace` (an emblem: instants and sorceries cast
  from the graveyard for their mana cost and a discarded land card, `cost_choice::discard_ids`).
  `top_to_bottom`, `exile_library`, `shuffle_hand_into_library`, and `separate_piles` (a permanent
  choice with purpose `pile`, then the player's optional choice of pile). Static `double_tokens`.
  A permanent spell's own cast trigger may copy it (the copy becomes a token, rule 608.3f). Classes
  (rule 716): `card_activated_abilities.level_up` with a `gain_level` row, trigger event
  `becomes_level`, and `card_triggers.class_level`; the generator accepts layout `class`. Flurry is
  written by hand.
- The CLI prompts for the first pile and for retrace's land card; legal actions list retrace and
  the cast during resolution; the replay policy declines "you may cast that card" (modal triggers:
  see lane N).
- Fixture cards 420-428 and engine tests (with rejected rows) in
  `tests/emblem_spellcount_tests.cpp`. Cube tokens 3080 (Human Soldier) and 3081 (Otter).
- Merged with lanes I and K: a graveyard card is cast by its own flashback or escape, or by
  "cast spells from your graveyard", before retrace is tried; a card put into a library is a new
  object, so the Jace 0 test compares physical cards.
- Not yet: mutation lists for this lane (run on request).

### Part 4 (lane J): mana rocks and artifact abilities (done, 403 playable)

- Cards: Manifold Key, City of Traitors, Mana Crypt, Mana Vault, The One Ring, Coalition Relic,
  The Mightstone and Weakstone, Umezawa's Jitte, Vivi Ornitier, Loot, the Pathfinder, Chrome Mox,
  Mox Diamond, Candelabra of Tawnos. Tests are in `tests/cube_stage7m_tests.cpp`.
- Engine, effect rows: `flip_coin` (the game's seeded generator) with conditions `lost_flip` and
  `won_flip`; `pay_mana` ("you may pay {4}": a mana payment decision for the controller, followed
  by `if_you_did` rows); `remove_counters_for_mana` (every counter of a kind comes off the source
  and each adds one mana, chosen one at a time); `player_protection` ("you gain protection from
  everything until your next turn": the player can't be targeted and all preventable damage to
  them is prevented); `amount_from 'source_counters'` (draw, lose_life, gain_life: one per counter
  of `counter_kind` on the source, as it last existed if it has left); target `attached`
  ("equipped creature", as the row resolves); condition `no_target_chosen` (the untargeted mode of
  "choose one - draw two cards; or target creature gets -5/-5", written as an "up to one target"
  row and a row for when no target was chosen); `targets_x` ("untap X target lands").
- Engine, abilities: `{X}` in a permanent's activation cost (`cost_choice::x`, read by `amount_x`
  and `targets_x`); `exhaust` on activated and mana abilities (once per permanent object);
  mana abilities with `once_per_turn`, `variable 'source_power'` ("X mana in any combination of
  {U} and/or {R}": one option for each split) and `variable 'imprinted_colors'` (the colors of the
  card exiled with it by an optional `exile_chosen` from your own hand, link
  `exiled_with_source`); spend restriction `not_nonartifact_spells`, which also pays for costs
  that aren't spells (activated and mana abilities, "unless you pay", `pay_mana`), all of which
  now spend such restricted mana first.
- Engine, triggers and replacements: trigger event `deals_any_combat_damage` (a creature deals
  combat damage to anything, once for each batch of damage); `plays_land` with subject `another`
  (the event now names the land played); `card_triggers.if_source_matches` (an intervening "if
  this artifact is tapped", checked again by `source_matches` rows); zone replacement
  `discard_land_or_graveyard` with the zone choice kind `discard_land` (0 declines and the card
  goes to its owner's graveyard, N discards the Nth land card in hand).
- No new decision kind: the new choices reuse mana payment, game event (mana), hand choice and
  zone replacement decisions, and are listed by `legal_game_actions`, the CLI and the replay policy.
- Notes: The One Ring's "if you cast it" is entering from the stack. Umezawa's Jitte's modal
  ability is three abilities with the same cost. The Mightstone and Weakstone's meld line is
  reminder text (Urza, Lord Protector isn't in the cube); the generator prints it as an ordinary
  card. A mana ability with a variable output that would add nothing (no imprinted card, power 0)
  can't be activated.
- Fixture cards 380-393 and engine tests in `tests/artifact_mana_tests.cpp`, with 74 rejected
  rows.
- Merged up with main after lanes I and K: the shared lists were kept both ways. A link
  `exiled_with_source` now goes with exactly one reader: `return_linked`, `create_linked_token`
  (lane I) or a mana ability with `imprinted_colors`. Checked: the build, CTest and a 200-game
  fuzz run (seeds 1-200, no failures).
- Merged with lane L: the shared lists were kept both ways; `if_you_did` / `if_you_didnt` follow
  an optional row or a `pay_mana` row; a row targeting `self`, `event_object`, `created_token` or
  `attached` finds the same object; the generator accepts layout `class` and the standalone meld
  card. Checked: the build, CTest and a 600-game fuzz run (seeds 1-600, both policies, no
  failures).
- Known limits: exhaust and "once each turn" are remembered on the permanent, so a blinked or
  returned permanent starts fresh (rule 400.7). Protection from everything covers targeting and
  damage only. With no land card in hand, Mox Diamond goes to the graveyard without a question.
- Not yet: no lane J card was dropped.
- Mutations: `tools/mutations/stage7m-lane-j.txt` and `engine/stage7m-artifact-mana.txt` were
  written with the WIP commit and have not been run since the merge; runs wait for a request.

### Part 5 (lane O): channel lands, Lhurgoyfs and voting (done, 408 playable)

- Cards: Boseiju, Who Endures and Otawara, Soaring City (channel); Barrowgoyf and Pyrogoyf
  (Lhurgoyf power and toughness); Council's Judgment (will of the council). Tests are in
  `tests/cube_stage7r_tests.cpp`. 383 playable on the lane branch (378 before).
- Engine: `card_activated_abilities.cost_reduction_filter` ("costs {1} less to activate for each
  <filter> you control"): generic mana only, never below {0}, counted for the activating player
  (`activation_mana_cost`). Channel is an existing `from_hand` ability (discard as the cost).
  Static `stats_equal_graveyard_types` (affects 'self', a creature, no condition): power is the
  number of card types among cards in all graveyards, toughness that plus `amount`.
  `event_object_damage`: "that creature deals damage equal to its power to any target", for a
  trigger about a permanent; the creature deals it (its deathtouch and lifelink count), or the
  ability deals its last known power if it has left. `look_rest 'mill'` on `look_take`: every card
  looked at is milled together, then the chosen ones go to hand from the graveyard if they are
  still there; its amount may be `amount_from 'event_amount'` in a `deals_combat_damage` trigger.
  `vote_exile` (with `choice_filter`): starting with the controller, each player votes for a
  matching permanent the controller doesn't control; the most-voted and tied are exiled together.
- Decisions: no new kind. A vote is a `permanent_choice` with purpose `vote` (one pick, required,
  options on both battlefields); the CLI prints it, legal actions list each vote, and the replay
  policy picks the first option. The CLI also explains a milling look.
- Generator: `channel` and `will of the council` are hand-written keywords; Barrowgoyf and
  Pyrogoyf are hand-written stats, and a printed "1+*" is written as its number.
- Fixture cards 480-486 and engine tests (with rejected rows) in
  `tests/hand_land_ability_tests.cpp`.
- Not yet: Shelldock Isle, because hideaway's "you may play that card without paying its mana
  cost" needs casting a card during an ability's resolution, which the engine doesn't do (the
  same gap as Chandra and Etali). Gemstone Caverns, because its "if this card is in your opening
  hand and you're not the starting player, you may begin the game with it on the battlefield"
  needs a new opening-hand action between the mulligan and the first turn, and its mana ability
  depends on a luck counter; neither fits the keep flow without a new decision.
- Known limits: a Lhurgoyf's stats are only defined on the battlefield (elsewhere the printed
  0/1). The cost reduction counts permanents only (no "creature cards in hand"-style counts).
  Votes are not targets, so hexproof and protection don't stop them; each player gets exactly
  one vote (no extra-vote effects exist in the cube).

### Part 5 (lane M): Auras and "For Mirrodin!" (done, 411 playable)

- Cards: Animate Dead, Necromancy and Glimmer Lens. Tests are in
  `tests/cube_stage7p_tests.cpp`. Design: [aura-design.md](aura-design.md).
- Engine: an Aura's one `enchant` row (event `cast`, target `creature` with an optional filter, or
  `graveyard_creature`) is its spell's target (rule 303.4a); a spell whose target is illegal as
  it resolves goes to the graveyard (608.3b), otherwise it enters attached (`attached_to`, or
  `permanent::enchanted_card` for a graveyard card). State-based actions put an Aura that enchants
  nothing it legally can into the graveyard (704.5m: not a creature, the filter, protection, the
  card left the graveyard). `return_and_attach` (Animate Dead's and Necromancy's enters trigger;
  Necromancy becomes an Aura) and `sacrifice_returned` (the leaves trigger, through
  `permanent::returned_creature`). Keyword `flash_sacrifice`: cast as though it had flash, and
  when cast without sorcery timing the loader-added delayed `sacrifice_it` fires at the next
  cleanup step (`trigger_step::cleanup`, fired by `complete_cleanup`). `create_token_attach`
  ("For Mirrodin!") and `card_triggers.min_attackers` ("equipped creature and at least one other
  creature attack"). Statics with `affects 'attached'` are allowed on Auras.
- No new decision kind: the Aura's target is a `cast` row, so casting, legal actions, the CLI and
  the replay policy list it already. The CLI shows the graveyard card an Aura enchants, and the
  fuzzer checks that no Aura stays illegally attached.
- Fixture cards 440-445 and engine tests in `tests/aura_tests.cpp`, with rejected rows.
- Not yet: Lion Sash (reconfigure: an Equipment creature that stops being a creature while
  attached, an unattach action, and +1/+1 counters per exiled card), Springheart Nantuko (bestow:
  an alternative cost that makes the spell an Aura, and its landfall copy-token trigger), and
  Thieving Skydiver (kicker {X} with X in a target filter, then gain control and attach if it is
  an Equipment).
- Known limits: an Aura put onto the battlefield other than by resolving can't choose what to
  enchant, so it goes to the graveyard (no cube card does that yet). `is_aura` reads printed
  subtypes.

### Part 5 (lane N): Sagas and modal triggered abilities (done, 414 playable)

- Cards: Territorial Kavu (modal attack trigger with a targeted mode), Fable of the Mirror-Breaker
  // Reflection of Kiki-Jiki and The Legend of Roku // Avatar Roku (Sagas that return transformed).
  Tests are in `tests/cube_stage7q_tests.cpp`; tokens 3161-3162 (Goblin Shaman with its Treasure
  attack trigger, Dragon with firebending). The lane also wrote Cosmogrand Zenith, which lane L had
  already added: the merge kept lane L's rows and test (token 3080), moved to `card_ability_modes`.
- Engine, modal abilities: table `card_ability_modes (card_id, event, ability_index,
  choose_min, choose_max)` makes a triggered ability (event `triggered` or an older trigger event
  such as `enters`) or an activated ability modal; its effect rows carry `mode` as a modal spell's
  do (no repeats, no escalate). `mode_rule_of`, `sorted_modes` and `mode_choices` (targets.cpp)
  are shared by spells and abilities. A modal trigger waits in `pending` for its modes:
  `choose_trigger(..., modes)` and `trigger_action::modes` (action text too), and targets follow
  the chosen modes. A trigger is removed only if no choice of modes has legal targets (rule
  603.3c). A modal activated ability takes `cost_choice::modes`. Legal actions list each mode
  choice (capped like cost variants), the CLI asks for modes before targets, and the replay
  policy takes the first mode choice with targets.
- Engine, Sagas (rule 714): `card_triggers` event `chapter` with column `chapter` (the chapter
  number; subject `self` on a Saga, nothing else). The loader gives a Saga its final chapter and
  an entering lore counter. `sagas.cpp`: lore counters added as it enters (permanents and
  tokens), as its controller's precombat main phase begins, or by `put_counters` / doubling
  raise a `lore_counters` event with the counts before and after, so each chapter passed
  triggers. The state-based action sacrifices a Saga with at least its final chapter's count of
  lore counters, none of whose chapter abilities is pending or on the stack (the one resolving
  stays on the stack). `grant_priority` now checks state-based actions again after removing
  triggers that can't be put on the stack, so a Saga whose last chapter had no target goes at
  once.
- Engine, token copies: effect action `create_token_copy` (target creature or permanent): a token
  whose copiable values are the permanent's current face (no second face, not prepared, mana
  value from its own cost); `then_gains` is part of the copy (rule 707.9b), and `then_delayed`
  follows the token (Reflection of Kiki-Jiki's end-step sacrifice).
- Engine, firebending: `card_effects.mana_until_end_of_combat` on an `add_mana` with one fixed
  output. `Player::combat_mana` records it; as a combat step ends, up to that much of each type
  stays in the pool (spent mana is taken from the rest first), and it all empties as combat
  ends.
- Fixture cards 460-468 and engine tests in `tests/saga_modal_trigger_tests.cpp`, with rejected
  rows for chapters, ability modes, token copies and combat mana.
- Known limits: chapter III of both Sagas returns the card under its owner's control (the same
  unless control of the Saga changed). Read-ahead and Sagas that are creatures aren't supported.
  Firebending's mana is a red-only pool kept by amount; it isn't told apart from other red mana
  as it is spent.
- Not yet: Cankerbloom (its modal sacrifice ability needs proliferate). Ertai Resurrected (a "spell or ability"
  target and "up to one"). Ruinous Wrecking Crew ("choose up to X"). Hawkeye (becomes-tapped
  trigger with a reflexive payment). Super Hero Civil War (a total mana value limit across
  targets). Urza's Saga (a land Saga whose chapters grant abilities). Summon: Good King Mog XII
  (a creature Saga that copies a token).
- Merged with lanes L, J, O and M: lane L had built modal triggered abilities too (a
  `card_modes` row on a permanent, modes chosen as the trigger goes on the stack, no targeted
  modes). The two were unified on this lane's `card_ability_modes`, which also covers targeted
  modes and activated abilities: lane L's `engine_detail::is_modal_trigger`, the global
  `chosen_modes` and its permanent branch of `validate_modes` were removed (`card_modes` is for
  spells again), and Drill Marshal (420) and Cosmogrand Zenith got `card_ability_modes` rows. Lane
  L's rejected row "a modal trigger that chooses a target" was dropped (now allowed); a granted
  modal trigger is still refused. Candelabra's X targets and modal activated abilities share one
  listing loop.

### Part 6 (lane P): the remaining planeswalkers (done, 419 playable)

- Cards: Oko, Thief of Crowns; Tezzeret, Cruel Captain; Ugin, Eye of the Storms; Minsc & Boo,
  Timeless Heroes; Nissa, Who Shakes the World. Tests are in `tests/cube_stage7s_tests.cpp`. Cube
  token 3500 (Boo, a legendary 1/1 red Hamster with trample and haste).
- Engine, control and types: `exchange_control`, two rows of one ability, each with a chosen
  creature or permanent target. The first row remembers its permanent
  (`resolution_progress::exchange_first`); the second swaps the two controllers. Nothing happens
  if either target is illegal or both now have the same controller (rule 701.12b). Continuous
  operation `set_creature_types` (layer 4) replaces creature types and keeps artifact,
  enchantment and land types (`is_noncreature_subtype`), and a planeswalker's own subtypes. Oko's
  Food becomes a Food Elk. Target `previous_target` also works with `untap`.
- Engine, filters: the terms `colored` and `colorless`, and keyword terms (`flying`, `haste`,
  `trample`, `vigilance`, `deathtouch`, `lifelink`, `reach`, `menace`, `indestructible`,
  `hexproof`, `first_strike`, `double_strike`). Keywords are read from a permanent's current
  characteristics, so a granted haste counts. `filter_subject::keywords` carries them, and the
  continuous-effect dependency check reads them in the color and ability layers.
- Engine, searches: `search_library` with amount -1 searches for any number of cards; the
  searcher stops by answering with no card. `search_destination 'exile'`: with `then_play`, the
  cards it exiles may be played as an impulse would allow. `library_search.cpp` hands the moved
  cards to the instruction's follow-ups (Ugin's −11).
- Engine, sacrifices: a sacrifice (optional or not) counts as done for `if_you_did` only if
  something was sacrificed. A reflexive ability set up after a sacrifice of one creature carries
  that creature as it last existed (`sacrificed_snapshot`, on `stack_entry::sacrificed`).
  `amount_from 'event_amount'` in a `reflexive` row (damage, draw or gain_life) is its power, and
  condition `sacrificed_matches` with `condition_filter` checks it ("If the sacrificed creature was
  a Hamster").
- Engine, mana and emblems: static `extra_mana_when_tapped` (`object_filter`, and the new column
  `card_static_abilities.mana`). It is a triggered mana ability (rule 605.1b): when its
  controller taps a matching permanent for mana, the mana is added at once, unrestricted
  (`mana_abilities.cpp`). `emblem_grant_keyword` (a planeswalker's emblem, target `you`,
  `target_filter` one card type, `grant_keyword`) adds a lasting global continuous effect on that
  type for its controller ("Lands you control have indestructible").
- No new decisions: the CLI, legal actions and the replay policy already handle every choice
  these cards ask for (trigger targets, up-to targets, any-number searches, sacrifices).
- Fixture cards 500-508 and engine tests, with rejected rows, in
  `tests/planeswalker_extra_tests.cpp`.
- Known limits: Nissa's extra mana looks at the permanent as it is after the ability is paid, so
  a Forest sacrificed for its own mana adds none. Only a mana ability with {T} in its cost
  triggers it, not an ability that taps the Forest some other way. An emblem's static effect lives as a continuous effect, not in
  `Battle::emblems`, so the CLI doesn't list it as an emblem. Tezzeret's "If it's not a creature"
  is a `previous_target` filter checked row by row, with the 0/0 and Robot rows before the row
  that makes it a creature.
- Not yet: Karn, Scion of Urza (counters on cards in exile, an opponent choosing among revealed
  cards, a choice among exiled cards, and a "+1/+1 for each artifact" token). Kaito, Bane of
  Nightmares (ninjutsu, a planeswalker that is a creature during your turn, "for each opponent
  who lost life this turn"). Saheeli, Sublime Artificer (layer 1 "becomes a copy" until end of
  turn). Tamiyo, Collector of Tales (naming a card, and "can't cause you to discard or sacrifice").
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane Q): classic spells and creatures (done, 431 playable)

- Cards: Six; Underworld Breach; Voice of Victory; Descendant of Storms; Raffine, Scheming Seer;
  Orcish Bowmasters; Balance; Tear Asunder; Thassa's Oracle; Subtlety; Flash; Atraxa, Grand
  Unifier. Tests are in `tests/cube_stage7t_tests.cpp`. Cube tokens 3520 (a white Spirit, made
  N/N by endure), 3521 (a red 1/1 Warrior, for mobilize) and 3522 (a black 0/0 Orc Army).
- Engine, graveyard casting: static `grant_retrace` (Six) and `grant_escape` (Underworld Breach,
  `amount` the other cards exiled) give the controller's graveyard cards matching `spell_filter`
  retrace or escape; the filter must exclude lands. Static condition `your_turn`. Static
  `cant_cast_spells` with `player` (Voice of Victory: opponents during your turn). A card's own
  flashback or escape is tried before a granted one; granted retrace needs a discarded land card.
- Engine, keyword actions: `endure` (target `self`, amount N, the Spirit `token_card_id`, rule
  701.63) asks the controller (an optional choice) while the permanent is there; otherwise, or on
  no, it makes the token N/N. `amass` (target `you`, amount N, the Army token, rule 701.47) makes
  an Army if there is none, then puts the counters on an Army the controller chooses (permanent
  choice purpose `counters`). Mobilize is `create_token` with `token_attacking` and
  `then_delayed`, which now follows the created tokens to the `delayed` `sacrifice_it` rows.
  Connive is a draw and a discard with `amount_from 'count'` (target `you`) and `put_counters`
  with `amount_from 'discarded_nonland'`.
- Engine, triggers: `card_triggers.except_first_draw_step` (event `draws`): not the first card a
  player draws in their own draw step (`Player::draw_step_draw_turn`, `game_event::first_draw_step_draw`).
- Engine, spells: `amount_from 'over_fewest'` (Balance; `each_player` sacrifices with a
  `choice_filter`, or a discard) is each player's excess over the player with the fewest,
  counted as that player chooses (earlier picks are only held). `card_modes.kicker_picks`
  (Tear Asunder): two modes, mode 1 unkicked and mode 2 kicked; the cast, legal actions and CLI
  tie the mode to the kicker. `spell_to_library` (target `spell`; Subtlety) asks the spell's owner
  top or bottom. `sacrifice_put_unless_pays` (Flash; amount the generic reduction) follows a
  `put_from_hand` of one card and asks for that card's mana cost less {N}, sacrificing it if not paid.
- Engine, library looks: `amount_from 'devotion'` with one color as `count_filter` (rule 700.5,
  hybrid and Phyrexian symbols included). `look_rest 'keep_top'`: the chosen cards stay on top and
  the rest go on the bottom at random. Condition `looked_at_library`: the look's X is at least the
  library's size (Thassa's Oracle wins, even with an empty library). `look_one_per_type` (Atraxa):
  the cards taken match distinct card types (a bipartite matching; the default choice is greedy,
  which is maximal because such sets form a matroid). `library_look_card::types` carries the types.
- Decisions: no new decision kinds. Endure and Subtlety use the optional choice, Flash the mana
  payment, amass the permanent choice, and the CLI, legal actions and replay policy handle the
  new look and cast shapes (granted retrace and escape, kicker-picked modes, keep-on-top and
  one-per-type looks).
- Fixture cards 520-522 (Retrace Totem, Escape Hatch, Hush Warden) and engine tests, with rejected
  rows, in `tests/classic_spell_tests.cpp`.
- Known limits: amass doesn't give a non-Orc Army the Orc type (the only Armies are Orc Army
  tokens). Atraxa's reveal isn't shown to the opponent. Battles aren't a card type in this engine,
  so Atraxa counts seven types.
- Not yet: True-Name Nemesis and Phyrexian Revoker ("as this enters, choose a player" or a card
  name: as-enters choices). Galvanic Discharge (energy). Goryo's Vengeance and Through the Breach
  (splice onto Arcane). Doomsday (a search of library and graveyard building the library). Serra
  Paragon (a once-each-turn permission with a granted ability). Oath of Druids (a trigger targeting
  a player who controls more creatures, revealing until a creature). Sunfall (incubate, a
  transforming token). Winds of Abandon (overload). Pillage the Bog (plot). Rain of Filth (granting
  lands an activated ability). Hexdrinker (level up). Sicarian Infiltrator (squad, token copies
  for each payment). Enduring Innocence (a once-each-turn batch trigger and returning as a
  non-creature enchantment). Nadu, Winged Wisdom and Surrak, Elusive Hunter (granted
  becomes-target triggers with a per-turn limit; targeting of creature spells).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane R): Equipment and attachments (done, 441 playable)

- Cards: Nettlecyst; Kaldra Compleat; Sword of the Meek; Iron Man Armor; Lion Sash; Thieving
  Skydiver; Tony Stark // The Invincible Iron Man; Esika's Chariot; The Fantasticar; Urza's Saga.
  Tests are in `tests/cube_stage7u_tests.cpp`. Cube tokens 3540 (a black 0/0 Phyrexian Germ, for
  living weapon), 3541 ("Artifact Construct", Urza's Saga's 0/0 that counts artifacts), 3542 (a
  green 2/2 Cat) and 3543 ("Flying Construct", a 4/4 with flying and haste). Token names are
  unique, and 3006 already is "Construct".
- Engine, counted bonuses: continuous operation `adjust_stats_per_count` (layer 7c) adds the
  stats once for each permanent matching a filter, or each counter of a kind on the source. As a
  static (`adjust_stats` rows): `object_filter` ("for each artifact and/or enchantment you
  control", "you" the source's controller) or the new `card_static_abilities.counter_kind` (Lion
  Sash: its +1/+1 counters). As `apply_continuous`: `count_filter`, "you" being the affected
  permanent's controller (Iron Man Armor). Every bonus in the layer is counted before any applies.
- Engine, reconfigure (rule 702.151): keyword `reconfigure`. Attached, the permanent's printed
  characteristics lose Creature and its creature types, so state-based actions leave it attached;
  unattached (its creature left), it is a creature again. Its abilities are rows: `attach` with
  filter `another you_control`, and the new action `unattach` with activation condition
  `attached`. `attach` may now also be a triggered ability's (Iron Man Armor's enters trigger).
- Engine, triggers: event `deals_combat_damage_to_creature` (subject `self` or `attached`; target
  `event_object` is the creature dealt damage, for `exile` or `destroy`; Kaldra Compleat).
  `card_triggers.from_graveyard`: an enters trigger about another permanent that works only while
  its card is in its owner's graveyard, controlled by the owner, with the new action
  `return_self_attach` (Sword of the Meek). `card_triggers.min_source_x` ("if it was kicked" for
  kicker {X}; the trigger's X is the source's, so its target may say `mv<=x`).
  `card_triggers.nth_noncreature`: a cast trigger's `nth_this_turn` counts noncreature spells
  only (`Player::noncreature_spells_cast_this_turn`; The Fantasticar).
- Engine, other: kicker {X} (one {X}, a permanent spell without X of its own; kicked, X is at
  least 1, in the cast and the legal actions). `attach_to_source` attaches an Equipment that an
  earlier row took control of (`previous_target`) or put onto the battlefield (`none`) to the
  source creature. `gain_ability` with the `gained` column of `card_activated_abilities` and
  `card_mana_abilities`: an ability that works once the permanent's own instruction has given it
  (`permanent::gained_abilities`; Urza's Saga's chapters). Filter term `cost={1}`: an exact
  printed mana cost. Urza's Saga is a land Saga (the generator allows layout `saga`); Tony Stark is
  a modal double-faced card that transforms. `last_known_x` keeps a permanent's X as it leaves.
- Decisions: no new decision kinds. The CLI lists only gained abilities a permanent has; the legal
  actions skip X 0 for kicker {X}; the replay policy needs nothing new.
- Fixture cards 540-544 (Tallying Plate, Grafting Hook, Waking Totem, Tuskbreaker, Trinket Call)
  and engine tests, with rejected rows, in `tests/equipment_extra_tests.cpp`. The oracle-cost
  check reads "Reconfigure {N}" as two abilities and a Saga's quoted gained abilities.
- Known limits: a `cost=` filter can't tell no mana cost from {0}. The Fantasticar's "becomes an
  artifact creature" adds the Creature type (it is already an artifact). Kaldra's granted trigger
  is the Equipment's own ability about the creature it equips, so it stops if the Equipment is
  unattached even mid-combat (the printed one is the creature's). Gained abilities aren't copied
  by token copies.
- Not yet: Springheart Nantuko (bestow: an Aura spell cast for an alternative cost that becomes a
  creature when unattached, and a landfall payment that depends on what it is attached to).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane S): copy effects and token copies (done, 448 playable)

- Cards: Phyrexian Metamorph; Superior Spider-Man (the cube's "Kavaero, Mind-Bitten"); Fractured
  Identity; Saheeli, Sublime Artificer; Vaultborn Tyrant; Ultron, Artificial Malevolence; Shifting
  Woodland. Tests are in `tests/cube_stage7v_tests.cpp`. No new cube tokens (Saheeli's Servo is
  3004).
- Engine, copiable values (rule 707): a copy swaps the permanent's `source` for the copied card's
  copiable values (`engine_detail::copiable_values`: face fields cleared, its own "enter as a copy"
  dropped), keeping its own card in `permanent::uncopied`. It is its own card again as it leaves
  the battlefield (rule 400.7), and an until-end-of-turn copy ends in cleanup
  (`engine_detail::end_turn_copies`), going back to what it was copying before. A copied permanent
  can't transform. `Battle::last_known_copiable` keeps each permanent's copiable values and
  controller as it leaves, under its old and new object IDs, for "a copy of it" after it has gone.
- Engine, entering as a copy: the new table `card_copy_entries` (`copy_from` battlefield or
  graveyard, a `filter`, `add_type`, and the exceptions `keep_name`, `keep_stats`,
  `add_own_subtypes`, `exile_copied`) becomes a zone replacement `enter_as_copy`, so it applies
  however the card enters. Its controller chooses (new `zone_choice_kind::copy`: 0 enters as
  itself, N as a copy of the Nth listed object); with nothing to copy, nothing is asked.
  `exile_copied` ("When you do, exile that card") is a reflexive trigger the loader adds (ability
  `copy_exile_ability_index`, `exile_it` on the event object, which may be in a graveyard).
- Engine, becoming a copy: the new action `become_copy`. One row: the source becomes a copy of
  the target until end of turn (a permanent, or a graveyard card for `own_graveyard_permanent`).
  Two rows in one target group: the first (amount 1) is the copier, the second what it copies,
  with `copy_add_type` an added card type (Saheeli's "except it's an artifact in addition").
- Engine, token copies: `create_token_copy` may now copy `self`, `event_object` or
  `previous_target` (on the battlefield, or as it last existed), with `copy_add_type`, and
  `copy_for_others` (the token is the other player's: "each player other than its controller").
  `created_token` rows after it (`apply_continuous`, with `target_matches`) change the token made.
- Engine, other: zone replacement `enter_tapped_unless_control_subtype` with `subtype` (`A|B`
  alternatives); activation condition `delirium`.
- Decisions: the copy choice is declinable in the legal actions; the CLI lists "Enter as itself"
  and each object; the replay policy copies the first listed object.
- Fixture cards 560-565 (Mirror Mimic, Grave Mimic, Copy Lantern, Swap Image, Echo Beast, Glade
  Gate) and engine tests, with rejected rows, in `tests/copy_token_tests.cpp`.
- Known limits: a copy keeps its own counters and continuous effects but its gained abilities
  (`permanent::gained_abilities`) aren't copied. Copy effects are copiable (a copy of a copy is
  what that one copies), but a later copy effect on an until-end-of-turn copy replaces it rather
  than layering on it.
- Not yet: Mister Fantastic (copying triggered abilities); Ocelot Pride (the city's blessing, and
  copying tokens that entered this turn); Lutri (companion); Hullbreacher (a draw replacement
  counting draws per step); Magda (a becomes-tapped trigger); Wan Shi Tong (a library trigger and
  block restrictions); Currency Converter (discard-then-choose tokens); Pinnacle Emissary (warp);
  Iron Man, Titan of Innovation; Pest Infestation (up to X targets); Occult Epiphany (tokens by
  card types among discarded cards); The Ooze; Otharri (experience counters); Summon: Good King Mog
  XII (a creature Saga).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane T): creatures with counters, triggers and small statics (done, 463 playable)

- Cards: The Wondrous Wasp, Headliner Scarlett, Sowing Mycospawn, Death-Greeter's Champion,
  Thundertrap Trainer, Guide of Souls, Galvanic Discharge, Broadside Bombardiers, Alpha Deathclaw,
  Inti, Seneschal of the Sun, Forensic Gadgeteer, Does Machines, Screaming Nemesis, Caustic Bronco,
  Fanatic of Rhonas. Tests are in `tests/cube_stage7w_tests.cpp`. No new cube tokens (Forensic
  Gadgeteer's Clue is 3001).
- Engine, kicked triggers and offspring: `card_triggers.if_kicked` ("if it was kicked") on a card's
  own cast or enters trigger; the permanent remembers its spell's kicker (`permanent::kicked`).
  Offspring is kicker plus an `if_kicked` enters trigger doing `create_token_copy` of `self` with
  the new `copy_power`/`copy_toughness` (both or neither): "a 1/1 token copy". Keyword `devoid`:
  no colors from the mana cost.
- Engine, backup: effect condition `another_target` ("if that's another creature"), on a chosen
  target or `previous_target`.
- Engine, energy (rule 122.1g): `Player::energy`; actions `get_energy` and `pay_energy` (target
  `you`, a "may" by itself). A fixed amount is one question, asked only if the player has that
  much; amount 0, "any amount of {E}", asks once per {E}. `if_you_did` rows follow a payment, and
  amount_from `energy_paid` (damage, amount 0) is "that much damage". The CLI shows energy.
- Engine, boast and monstrosity: activation condition `attacked_this_turn`
  (`permanent::attacked_turn`) and `once_each_turn` (`permanent::ability_turns`) on
  `card_activated_abilities`; amount_from `plus_sacrificed` (the amount plus the mana value of
  what the activation's cost sacrificed, `stack_entry::cost_sacrificed_mana_value`). Action
  `monstrosity` (target `self`) sets `permanent::monstrous` and raises the new trigger event
  `becomes_monstrous`.
- Engine, discards: a `discards` trigger may be `once_per_batch` (the cards one move discarded
  together); impulse `then_play_until` `your_next_end_step` (a permission granted during its
  player's turn before the end step ends that turn; otherwise in their next turn).
- Engine, statics: `ability_cost_reduction` (amount N, `object_filter`): activated abilities of
  matching permanents you control cost {N} less, generic only, never below one mana.
- Engine, other: `target_matches` may be on `previous_target` ("if it isn't a creature"); trigger
  event `dealt_damage` (once per permanent for damage dealt at the same time; `event_amount` is
  how much); action `no_life_gain` (`Player::cant_gain_life`, checked by every life gain); target
  `any` with target_filter `another`; saddle (`crew` N with `saddle` 1 on a Mount: other
  creatures, by power, as a sorcery) with action `become_saddled` and conditions
  `source_saddled`/`source_not_saddled`; activation condition `control_matching` (a target filter
  of what you control; mana abilities too); `create_token_copy` of `self` from an ability
  activated in a graveyard copies that card, with `copy_no_mana_cost`, `copy_colors` (needs
  `copy_no_mana_cost`) and `copy_subtype` (eternalize, embalm).
- Decisions: energy payments are optional choices, already handled by the legal actions, the CLI
  and the replay policy. Saddle uses crew's tap choices: the legal actions count power (no crew
  bonuses) and leave the source out, and the CLI says "Saddle".
- Fixture cards 580-594 (Brood Kicker, Backup Squire, Void Sprite, Charge Cell, Arc Release,
  Energy Tap, Boasting Brute, Swollen Wurm, Discard Muse, Delayed Spark, Tinker's Patron, Pain
  Sponge, Spiteful Imp, Trail Mule, Embalmed Herald) and engine tests, with rejected rows, in
  `tests/creature_trigger_tests.cpp`.
- Known limits: Headliner Scarlett's card is exiled face up. `ability_cost_reduction` leaves mana
  abilities alone. "If a player is dealt damage this way" doesn't check for prevented damage. A
  saddled source that has left the battlefield counts as not saddled (no last known information).
- Not yet: Kappa Cannoneer (improvise); Black Widow (cast the exiled card with any mana); Emperor
  of Bones (adapt, "counters are put on" triggers and linked exile); Metamorphosis Fanatic
  (miracle); Batroc (multikicker and up to X targets); Dauthi Voidwalker (void counters on exiled
  cards and a graveyard replacement); Malcolm (chorus counters and casting a discarded card free);
  Hexing Squelcher (granted ward with a life cost; "spells you control can't be countered");
  Badgermole Cub (earthbend, and extra mana when tapping creatures); Quantum Riddler (warp and a
  draw replacement); Leader, Super-Genius (connive and a connive replacement); Cloak and Dagger
  (exile from hand or battlefield, linked); Emeritus of Ideation (becoming prepared again); Abhorrent
  Oculus (manifest dread); Anointed Peacekeeper (naming a card); Moonshadow ("one or more permanent
  cards put into your graveyard from anywhere" as one batch); Plagon (toughness-greater-than-power
  counts and assigning combat damage by toughness); Wolverine (a damage replacement that heals);
  Hexdrinker (level up); Keen-Eyed Curator (card types among cards exiled with it); Bloodbraid
  Challenger (cascade).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane U): named keyword mechanics (done, 476 playable)

- Cards: Batroc the Leaper, Sicarian Infiltrator, Pest Infestation, The Ruinous Wrecking Crew,
  Bloodbraid Challenger, Zirda, the Dawnwaker, Lutri, the Spellchaser, Lurrus of the Dream-Den,
  Hexdrinker, Kappa Cannoneer, Pinnacle Emissary, Pillage the Bog, Metamorphosis Fanatic. Tests are
  in `tests/cube_stage7x_tests.cpp`. New cube token: Drone 3600 (Pinnacle Emissary).
- Engine, counted costs and up to X: cost option kinds `multikicker` and `squad` (a permanent
  spell's additional mana cost paid any number of times, `cost_choice::replicate`); the count is
  the spell's X and the permanent's (`permanent::x`, which every trigger of a permanent now
  carries as `stack_entry::x`). Multikicked at least once is kicked. `targets_x` also works on a
  spell with {X} or a permanent with X, with `target_optional` ("each of up to X targets"; damage
  from `source_power` counts too, dealt as one batch); `create_token_copy` takes `amount_x`
  (squad's copies); `card_ability_modes.max_x` is "choose up to X" (`choose_min` 0).
- Engine, cascade (rule 702.85): keyword `cascade`; the loader adds a cast trigger with action
  `cascade`: exile until a nonland card with lesser mana value, offer to cast it free during the
  resolution (`cast_during_resolution`), the rest on the bottom in a random order.
- Engine, companions' own text (companion itself is left out: no sideboard or outside-the-game
  zone): `ability_cost_reduction` without `object_filter` is every ability its controller
  activates, from any zone (Zirda); `card_triggers.if_cast` ("if you cast it", a permanent's own
  enters trigger; `permanent::was_cast`); `copy_spell` with target `spell` copies a target spell
  (Lutri, `instant you_control|sorcery you_control`); static `grant_graveyard_cast` (condition
  `your_turn`, a nonland `spell_filter`): once during each of your turns, per source permanent
  (`permanent::graveyard_cast_turn`), cast a matching card from your graveyard for its mana cost
  (Lurrus).
- Engine, level up (rule 711): static condition `level` with `condition_count` and the new
  `condition_max` (NULL for "LEVEL N+"), on a leveler's own statics; a static `adjust_stats` may
  `set_stats` (layer 7b) only with it, and `grant_keyword` may `grant_protection`. Protection
  from `instants` (instant spells as sources and targeters). Level up itself is an activated
  `put_counters` of a `level` counter, sorcery speed. The generator accepts the `leveler` layout.
- Engine, improvise (rule 702.126): keyword `improvise`; `cost_choice::tap_ids` on a spell names
  untapped artifacts you control, each paying {1} of the generic mana after other reductions.
- Engine, warp (rule 702.185): cost option kind `warp`, from the hand only; the loader adds the
  delayed `warp_exile` (exile at the next end step), which grants a lasting permission with the
  new `play_permission_terms::later_turn` (only on a later turn).
- Engine, plot (rule 702.170): cost option kind `plot` (sorceries and permanents without flash)
  and the special action `plot_action` / `plot_card`: at sorcery timing, pay and exile the card
  from the hand without the stack; on a later turn it may be cast free from exile. Library looks
  now honour `amount_multiplier` ("twice the number of lands you control").
- Engine, miracle (rule 702.94): cost option kind `miracle`; the loader adds the card's own draw
  trigger (first card drawn this turn, from the hand); as it resolves the owner may cast it from
  the hand for the miracle cost (a hand permission, revoked as it finishes). A battlefield return
  from the graveyard may carry a `counter_kind` counter ("with a lifelink counter on it").
- Decisions: multikicker and squad counts are `cost_choice::replicate` (legal actions offer the
  counts the mana allows, the CLI asks); up-to-X target slots follow X (or the count); cascade
  and miracle casts are optional choices with `cast_object_id`; improvise's artifacts are
  `tap_ids` (legal actions offer none or as many as can pay, artifacts without mana abilities
  first; the CLI asks); warp is an alternative cost; plot is the new `plot_action` (legal actions,
  action text "plot", the CLI command `plot <hand index>`). The replay policy needs nothing new.
- Fixture cards 600-612 (Volley Captain, Squad Recruiter, Scrap Sweep, Mob Boss, Cascade Herald,
  Echo Familiar, Grave Patron, Tinker Savant, Ladder Squire, Scrap Colossus, Blink Courier,
  Patient Scheme, Sudden Insight) and engine tests, with rejected rows, in
  `tests/keyword_mechanic_tests.cpp`.
- Known limits: companion (rule 702.139) is not implemented, so Zirda, Lutri and Lurrus are only
  their other text. Miracle's reveal is not modelled: the trigger always happens and the question
  is asked as it resolves. Cascade's exiled cards are face up. Improvise is offered in the legal
  actions only as "none" or "as many as can pay". A plotted or warped card's permission lasts while
  it stays in exile.
- Not yet: Winds of Abandon (overload: "each" instead of "target", and a search per exiled
  creature); Fallen Shinobi (ninjutsu from the hand during combat, and playing the exiled cards
  free); Otharri (experience counters, tokens entering tapped and attacking per counter, and a
  graveyard return costing a tapped Rebel); Ocelot Pride (ascend and the city's blessing, "if you
  gained life this turn", copies of tokens that entered this turn); Sunfall (incubate: an
  Incubator token that transforms); Goryo's Vengeance and Through the Breach (splice onto Arcane,
  and their delayed exile/sacrifice of "that creature"); Abhorrent Oculus (manifest dread: face-down
  2/2s); Emperor of Bones (adapt, a linked exile and "counters are put on" triggers); Kaito
  (ninjutsu, emblems with counters); Quantum Riddler (warp is done, but its draw replacement is
  not).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane V): entry choices, day and night, and other double-faced cards (done, 486 playable)

- Cards: True-Name Nemesis, Phyrexian Revoker, Anointed Peacekeeper, Multiversal Passage, Jennifer
  Walters, Vastlands Scavenger, Cankerbloom, Reckless Stormseeker, Outland Liberator, Shelldock
  Isle. Tests are in `tests/cube_stage7y_tests.cpp`.
- Engine, entry choices (rule 614.12): table `card_entry_choices` (`kind` `player`, `card_name`
  with an optional `name_filter`, or `basic_land_type`; `look_opponent_hand` for "look at an
  opponent's hand, then choose any card name"). The entering permanent's controller is asked as
  the last of its zone replacement choices (`zone_choice_kind::entry_choice`, options in
  `zone_replacement_choice::options`, a card name from the cards in the game); the answer is kept
  on the permanent (`chosen_player`, `chosen_name`). Statics read it: `grant_protection` with
  argument `chosen_player`, `add_subtype` with `chosen_type`, the new `cant_activate_named`
  (Revoker; mana abilities too) and `ability_cost_increase` (not mana abilities), and
  `cost_increase` with the new `card_static_abilities.chosen_name` flag (spells with that name).
- Engine, triggers: `card_triggers.once_each_turn` ("Do this only once each turn"; per permanent,
  in `permanent::ability_turns`). Library looks: `look_rest` `mill_battlefield` ("mill seven,
  then put a creature card from among them onto the battlefield") and `hideaway` (one card exiled
  face down and linked to the source, `permanent::hidden_cards`; the rest on the bottom in a
  random order). Action `play_hidden` (an activated "you may"): cast the hidden card free during
  the resolution (`cast_during_resolution`), with the new effect condition `library_at_most`.
- Engine, proliferate (rule 701.34): action `proliferate`, a resolution choice of any number of
  permanents with counters on either battlefield (`permanent_choice_purpose::proliferate`); each
  opponent with poison counters and the controller with energy counters get one more as well.
- Engine, day and night (rules 726, 702.145): keywords `daybound` and `nightbound` (the loader
  checks they are a transforming card's front and back faces) and `Battle::time_of_day`. It
  becomes day when a daybound permanent is on the battlefield (night for nightbound); as each
  untap step begins, day becomes night if the previous turn's active player cast no spells, and
  night becomes day if they cast two or more. Permanents transform as it changes; a daybound
  permanent enters transformed at night.
- Decisions: the entry choice is a zone replacement choice (legal actions probe each option, the
  CLI lists them; the replay policy picks the opponent or a name an opponent's permanent has);
  proliferate is a permanent choice (the replay policy proliferates its own permanents only); the
  hidden card's cast is an optional choice with `cast_object_id`. The CLI shows day or night and
  each permanent's choice.
- Fixture cards 620-629 (Chosen Warden, Name Lock, Toll Keeper, Shifting Ground, Grave Harvest,
  Watchful Sentry, Spread the Growth, Dusk Prowler // Midnight Prowler, Hidden Grotto) and engine
  tests, with rejected rows, in `tests/entry_choice_tests.cpp`.
- Known limits: Multiversal Passage asks for its 2 life before the land type (the printed order
  is the reverse; the outcome is the same). A hideaway land card can't be played by `play_hidden`.
  Proliferate's player counters are not a choice: opponents' poison and your own energy always
  grow (the only player counters, and never worse for you). Cankerbloom's modes are three
  abilities with the same cost, like Umezawa's Jitte.
- Not yet: Tamiyo, Collector of Tales (naming a card as an ability resolves, and protection from
  opponents' discard and sacrifice effects); Emeritus of Ideation (choosing eight cards of your
  graveyard to exile as a "you may"); Etali, Primal Conqueror (each player exiles until a nonland
  card, then any number of free casts; poison counters from combat damage; {G/P} in an
  activation); Goben, Gene-Splice Savant (= Norman Osborn // Green Goblin: graveyard cost reduction
  and mayhem); Aang, Swift Savior (airbend and waterbend); Life // Death (the generator has no
  `split` layout).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane W): replacements, linked exile and the graveyard (done, 498 playable)

- Cards: Hullbreacher, Quantum Riddler, Leader, Super-Genius, Wolverine, Fierce Fighter, Keen-Eyed
  Curator, Currency Converter, Ghost Vacuum, Dauthi Voidwalker, Once Upon a Time, Occult Epiphany,
  Urza, Lord High Artificer, Moonshadow. Tests are in `tests/cube_stage7z_tests.cpp`.
- Engine, draws and damage: draw replacement kind `create_token` ("if an opponent would draw a
  card except the first one they draw in each of their draw steps, instead you create a token":
  `except_first_draw_step` and `token_card_id`). Statics `extra_draws` ("as long as you have one or
  fewer cards in hand, if you would draw one or more cards, you draw that many plus one"),
  `connive_extra_draw` (connive draws one more card) and `damage_heals` (damage that would be
  dealt to the permanent removes that much damage from it instead, before deathtouch or lethal
  damage counts). Connive is a flag on draw rows (`card_effects.connive`); Raffine's row uses it.
- Engine, linked exile: `exile_graveyard_card` and the new `exile_it_from_graveyard` (a discards
  or put_into_graveyard trigger's card) take link `exiled_with_source`, read by exactly one of the
  static condition `linked_card_types` (N or more card types among the linked cards), the action
  `linked_to_battlefield` (a chosen linked card that matches `choice_filter`, optionally with
  counters, and `then_power`/`then_toughness` for "it's a 4/4") or `linked_to_graveyard`
  (`target_card_matches` rows after it read that card). Choosing an exiled card is a game event
  choice (`event_choice_kind::exiled_card`).
- Engine, marked exile: `card_zone_replacements.exile_counter` puts a counter of that kind on each
  card an `exile_opponents_graveyard_cards` replacement exiles (`Battle::exile_counters`); the
  action `play_marked_exiled` lets its controller choose one and play it free this turn.
- Engine, other: cost option condition `first_spell_this_game` (`Player::spells_cast_this_game`);
  `amount_from` `discarded_card_types` (card types among the cards the spell discarded); mana
  ability column `tap_filter` ("Tap an untapped artifact you control: Add {U}": the cost taps one
  untapped permanent you control, `cost_choice::tap_ids`); action `shuffle_library`;
  `put_into_graveyard` triggers take `player` (the card's owner: "your graveyard") and
  `once_per_batch` (every card the same zone moves put into a graveyard, from any zone), and the
  trigger column `if_source_counter` ("while this creature has a -1/-1 counter on it").
- Decisions: exiled-card choices are game event choices (generic in legal actions, the CLI and
  the replay policy). Mana abilities with `tap_filter` get one legal action per untapped matching
  permanent; the CLI's `mana` command asks for the permanent to tap.
- Fixture cards 640-651 (Toll Diver, Riddle Owl, Scheme Mentor, Mending Brute, Relic Warden,
  Spirit Jar, Coin Press, Void Reaper, Eager Start, Sorting Rite, Tinker Adept, Gloom Tide), token
  3640 (Currency Converter's Rogue), and engine tests, with rejected rows, in
  `tests/replacement_exile_tests.cpp`.
- Known limits: the replay policy takes the first exiled card offered. `tap_filter` taps exactly
  one permanent. `if_source_counter` is a trigger condition only, not checked again on resolution
  (the removal of a counter that isn't there does nothing).
- Not yet: Emperor of Bones (finality counters, a "+1/+1 counters put on it" trigger, adapt from a
  reanimated card); Doomsday (choosing five cards from library and graveyard, in order); Palantír
  of Orthanc (a "you may" asked of the target opponent, and an amount from the milled cards' mana
  values); Oath of Druids (the active player's choices on another player's trigger); Bolas's
  Citadel (casting from the top of the library paying life); Goblin Welder (swapping two targets
  between zones at once); Wan Shi Tong (a trigger on cards put into a library, and block
  restrictions); Malcolm, Black Widow and Cloak and Dagger (casting a discarded card, mana of any
  type, a choice between a hand card and a permanent to exile).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane X): one-off pieces (done, 510 playable)

- Cards: Impractical Joke, Chaos Defiler, Mutagen Man, Living Ooze, The Ooze, Plagon, Lord of the
  Beach, Surrak, Elusive Hunter, Ertai Resurrected, Enduring Innocence, Hexing Squelcher, Ursine
  Monstrosity, The Mind Stone, Rain of Filth. Tests are in `tests/cube_stage8a_tests.cpp`.
- Engine, actions: `damage_cant_be_prevented` ("damage can't be prevented this turn":
  `Battle::damage_unpreventable_turn`); `destroy_chosen_random` (target 'each_opponent': for each opponent
  you choose a `choice_filter` permanent that player controls, then one of those chosen is
  destroyed at random; a permanent choice with the new purpose `opponent_permanent`); `assigns_damage_by_toughness`
  (target creature or 'self' assigns combat damage equal to its toughness this turn:
  `Battle::damage_by_toughness`); `attacks_player_this_combat` ('self': it attacks the defending
  player, not a planeswalker, this combat if able: `Battle::must_attack_player`, cleared as combat
  ends); `grant_sacrifice_mana` (target 'you', `mana`, `count_filter`: until end of turn the
  matching permanents you control as it resolves gain "Sacrifice this: Add <mana>":
  `Battle::granted_mana_abilities`, listed by `mana_abilities_of` from index 900).
- Engine, amounts and filters: `amount_from` `event_counters` (a leaves_battlefield trigger's
  create_token: one per `counter_kind` counter the event object had, last known) and
  `graveyard_card_types` (apply_continuous adjust_stats: card types among cards in your
  graveyard). Filter terms `+1/+1_counter` ("with a +1/+1 counter on it") and `toughness>power`.
- Engine, other: target kind `spell_or_ability` (a plain counter of a spell, activated or
  triggered ability); a triggered ability's `card_ability_modes.choose_min` 0 with choose_max 1
  ("choose up to one"), and a modal `target_controller` right after a chosen target of the same
  mode ("Its controller draws a card"); trigger event `spell_becomes_target` (subject 'any': a
  spell becomes the target of a spell or ability; the filter sees its card); `card_triggers.gained`
  (a trigger active only once its own `gain_ability` resolved: harness); `card_effects.
  then_not_creature` (return_it_from_graveyard of an enchantment creature: it returns without the
  creature type, "It's an enchantment"); static `spells_cant_be_countered` (player 'you'); static
  column `no_minimum` on `ability_cost_reduction` (may reduce to {0}: Mutagen Man).
- Decisions: the opponent-permanent choice is a permanent choice (generic in legal actions, the CLI
  and the replay policy); `spell_or_ability` targets are stack IDs like 'spell' and 'ability'; the
  CLI asks for a spell or ability ID. Granted mana abilities are ordinary mana abilities.
- Fixture cards 660-671 (Bare Spark, Grudge Totem, Counter Keeper, Slim Tinker, Lanky Sage, Spell
  Watcher, Stack Snap, Lasting Lamb, Hushed Hall, Grave Brute, Dormant Lantern, Ash Offering), the
  Mutagen token 3660 (cube_abilities.sql), and engine tests, with rejected rows, in
  `tests/one_off_tests.cpp`.
- Known limits: Hexing Squelcher's "Other creatures you control have ward" is its own
  becomes_target trigger about another creature you control (it differs only if that creature loses
  its abilities). Ursine Monstrosity's random opponent is the only opponent. `must_attack_player`
  also clears at cleanup, so it lasts one combat in a turn with several. Enduring Innocence's "one
  or more ... enter" is its once-each-turn trigger on any one of them.
- Not yet: Ocelot Pride (ascend and copying the tokens that entered this turn); Serra Paragon
  (playing a land or casting from the graveyard once each turn, granting the dies trigger); Summon:
  Good King Mog XII (copying a non-Saga token on each noncreature spell); Winds of Abandon (overload
  and each controller's basic land search); Sunfall (incubate X from the creatures exiled);
  Aang's Iceberg and Aang, Swift Savior (waterbend, airbend); Abhorrent Oculus (manifest dread);
  Emeritus of Ideation (choosing eight graveyard cards to exile, becoming prepared on attack);
  Wan Shi Tong, Malcolm, Black Widow, Cloak and Dagger, Emperor of Bones, Doomsday, Bolas's
  Citadel, Goblin Welder, Oath of Druids and Palantír of Orthanc (as lane W lists them); Goryo's
  Vengeance and Through the Breach (splice onto Arcane); Life // Death (split card, lands becoming
  creatures); Fear of Missing Out (an additional combat phase); Hawkeye and Magda (a "becomes
  tapped" trigger; Hawkeye's pay-up-to-three-times modes, Magda's sacrifice of five Treasures);
  "Name Sticker" Goblin (entering from anywhere other than a graveyard or exile, a d20); Etali
  (each player exiles until a nonland card, casting any of them free); Badgermole Cub (earthbend);
  Springheart Nantuko (bestow, a token copy of the enchanted creature); Karn, Scion of Urza (an
  opponent chooses a revealed card, silver counters); Kaito and Fallen Shinobi (ninjutsu); Iron
  Man, Titan of Innovation (a search for mana value exactly one more than the sacrificed
  artifact's); Otharri (experience counters, a graveyard ability tapping a Rebel); The Super Hero
  Civil War (gaining control of targets with total mana value 6 or less); Nadu (granting a trigger
  to every creature, twice each turn); Tamiyo, Collector of Tales (naming a card, a "can't cause
  you to discard or sacrifice" rule); Goben, Gene-Splice Savant (Norman Osborn // Green Goblin:
  mayhem); Sin, Spira's Punishment (token copies of random graveyard cards, repeating); Mister
  Fantastic (copying a triggered ability twice); Arena of Glory (exert, haste from spent mana);
  Gemstone Caverns (opening hand action, luck counters).
- Not yet: mutation lists for this lane (run on request).

### Part 6 (lane Y): rules-heavy cards (done, 552 playable: the whole cube)

- Cards: the last 42, listed under "lane Y" in `cube_implemented.txt`. Tests are in
  `tests/cube_stage8b_tests.cpp`; each card's rules text and row notes are in `cube_abilities.sql`.
- Engine, ways to cast or put a card into play: splice onto Arcane (`spliced_definition`), overload
  (`overloaded_definition`), bestow (`bestowed_definition`), ninjutsu, mayhem (`grant_mayhem`), split
  cards (`face_kind::split`), playing the top card of the library for life (`play_from_library_top`),
  beginning the game on the battlefield (`begins_on_battlefield`), manifest dread and turning a card
  face up, airbend, and mana of any type for one spell (`any_mana`).
- Engine, costs: `sacrifice_count`, `tap_filter`, `waterbend`, `exert`, and mana that gives a creature
  spell haste (`creature_spells_haste`).
- Engine, triggers: `becomes_tapped`, `cards_into_library`, `plus_counters_put`, a limit for each object
  (`object_times_each_turn`), the first attack each turn, and `if_delirium`, `if_fewer_creatures` and
  life-gained conditions.
- Engine, state: additional combat phases, experience and finality counters, the city's blessing, control
  while a source remains (`Battle::borrowed`), and a planeswalker that is a creature (`become_creature`).
- Engine, one-card actions: the lane Y entries of `effect_action` in `cards.h`, each documented there.
- Decisions: two new actions, `begin_action` and `turn_up_action`; the CLI adds `ninjutsu`, `play-top` and
  `face-up`. The other choices use the existing decision kinds.
- Tools: `fuzz_games` and `audit-cube.mjs` find a card listed as "A // B" by its front name.
- Verified on 2026-12-24: CTest (17,150 engine checks) and 1,008 `fuzz_games` games (seeds 1-504 with
  each policy) over all 552 cards, with no failures.
- Known limits: Oath of Druids' target is automatic (there is one opponent). Nadu's granted ability is one
  trigger of Nadu's own, limited for each creature. Aang, Swift Savior's "up to one" target is two modes.
  `cards_into_library` and `plus_counters_put` are seen as state-based actions are checked, once for
  everything since the last check. `legal_game_actions` lists at most one card spliced onto a spell.
- Not yet: mutation lists for this lane (run on request).

### The MTGO Vintage Cube (done, 662 playable)

`MtgoVintageCube.txt` is the official list; `CubeAdditions.txt` holds the 110 cards the first list didn't have. The old
cards and their IDs stay. The new cards are tested in `cube_mtgo1_tests.cpp` to `cube_mtgo8_tests.cpp`, companions in
`companion_tests.cpp` and the closed rules gaps in `rules_gaps_tests.cpp`; see [the audit](rules-audit.md).

## Per-mechanic workflow

1. Design the data shape, meaning the schema columns or table and the loader validation.
2. Implement it in the engine, with focused unit tests that use original fixture cards.
3. Expose any new decision through `game_actions` (legality probe, typed submission and `legal_game_actions`), and update the CLI and the replay policy.
4. Author the cube cards that the mechanic completes, each with a behaviour test.
5. Regenerate the coverage and catalog, then run the full build and CTest.
6. Commit one mechanic per commit.

## Open questions

- **Tooling language.** Settled: Node LTS is installed and all tooling is `.mjs`.
- **Deferred from Stage 1.** See the end of the Stage 1 section.
- **Two players only.** The engine is two-player, so "each opponent" equals "the opponent". That is fine for cube drafts played one-on-one. `each_player` instructions still follow APNAP order, which matters when a draw or discard needs a choice.
