

BEGIN TRANSACTION;

DROP TABLE IF EXISTS decks_cards;
DROP TABLE IF EXISTS decks;
DROP TABLE IF EXISTS card_keywords;
DROP TABLE IF EXISTS card_entering_counters;
DROP TABLE IF EXISTS token_cards;
DROP TABLE IF EXISTS card_faces;
DROP TABLE IF EXISTS card_triggers;
DROP TABLE IF EXISTS card_effects;
DROP TABLE IF EXISTS card_activated_abilities;
DROP TABLE IF EXISTS card_mana_abilities;
DROP TABLE IF EXISTS card_static_abilities;
DROP TABLE IF EXISTS card_graveyard_casting;
DROP TABLE IF EXISTS card_cost_options;
DROP TABLE IF EXISTS card_modes;
DROP TABLE IF EXISTS card_ability_modes;
DROP TABLE IF EXISTS card_additional_costs;
DROP TABLE IF EXISTS card_zone_replacements;
DROP TABLE IF EXISTS card_copy_entries;
DROP TABLE IF EXISTS card_entry_choices;
DROP TABLE IF EXISTS card_companions;
DROP TABLE IF EXISTS card_draw_replacements;
DROP TABLE IF EXISTS card_subtypes;
DROP TABLE IF EXISTS card_supertypes;
DROP TABLE IF EXISTS card_types;
DROP TABLE IF EXISTS cards;

-- ---------------------------------------------------------------------------
-- Schema
-- ---------------------------------------------------------------------------

-- One row per card.
--   mana_cost : "{1}{G}"-style; '' for free (lands). Symbols: W U B R G C, or a number.
--   rules_text: just for duspaly
--   power/toughness: creatures only, NULL otherwise.
--   produces  : mana made when tapped, e.g. '{G}'; NULL if it makes none.
CREATE TABLE cards (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL,
    mana_cost  TEXT NOT NULL DEFAULT '',
    rules_text TEXT NOT NULL DEFAULT '',
    power      INTEGER,
    toughness  INTEGER,
    produces   TEXT,
    loyalty    INTEGER,  -- planeswalkers only: printed loyalty
    -- 1: another card's second face (card_faces), whose name may repeat a card's ("Lightning Bolt").
    is_face    INTEGER NOT NULL DEFAULT 0 CHECK (is_face IN (0, 1))
);
-- Card names are unique; faces are not cards.
CREATE UNIQUE INDEX cards_unique_name ON cards (name) WHERE is_face = 0;

-- One row per type a card has.
--   type: Creature, Instant, Sorcery, Land, Artifact, Enchantment, Planeswalker, Kindred
CREATE TABLE card_types (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    type    TEXT    NOT NULL,
    PRIMARY KEY (card_id, type)
);

CREATE TABLE card_supertypes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    supertype TEXT NOT NULL,
    PRIMARY KEY (card_id, supertype)
);

CREATE TABLE card_subtypes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    subtype TEXT NOT NULL,
    PRIMARY KEY (card_id, subtype)
);

-- Activation costs. The ability's instructions are in card_effects with event = 'activated'.
--   life: life paid as part of the cost (rule 119.4: only if the player has that much).
--   condition: "Activate only if ..." -- control_subtype (condition_argument lists subtypes
--   separated by '|'), entered_this_turn_or_control_basic, exactly_seven_cards_in_hand,
--   control_artifacts_at_least (condition_argument is the count, e.g. '3' for metalcraft),
--   control_matching (lane T; condition_argument a target filter of what you control, no controller
--   term: ferocious's 'creature power>=4'; mana abilities take it too).
--   from_hand: activated from its owner's hand by discarding the card as part of the cost
--   (cycling). It can't also tap, sacrifice or have a condition.
--   from_graveyard: activated from its owner's graveyard by exiling the card as part of the cost
--   ("{3}{R}{R}, Exile this card from your graveyard: ..."). It pays mana or life and nothing else.
--   sacrifice: 'source' (this permanent), 'permanent' (a permanent you control matching
--   sacrifice_filter, which may be this one) or 'another' (one other than this). The player
--   names it as they pay. sacrifice_filter takes target filter terms such as 'creature' or 'land'.
--   return_to_hand: returning this permanent to its owner's hand is part of the cost.
--   remove_counter_kind / remove_counter_count: removing that many counters of that kind from
--   this permanent is part of the cost; 'any' is a counter of any kind.
--   sorcery_speed: "Activate only as a sorcery" (your main phase, with an empty stack).
--   discard_cost / exile_graveyard_cost: discarding that many cards of your choice, or exiling
--   that many cards from your graveyard, is part of the cost.
--   mana_cost may contain hybrid ({U/B}) and Phyrexian ({B/P}) symbols, and {X} for a permanent's
--   ability: X is chosen as it is activated (cost_choice::x) and its rows read it with amount_x
--   or targets_x.
--   exhaust: it can be activated only once while the permanent stays the same object (rule 702.177).
CREATE TABLE card_activated_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    mana_cost TEXT NOT NULL DEFAULT '',
    tap_source INTEGER NOT NULL DEFAULT 0 CHECK (tap_source IN (0, 1)),
    sacrifice TEXT NOT NULL DEFAULT 'none' CHECK (sacrifice IN ('none', 'source', 'permanent', 'another')),
    sacrifice_filter TEXT,
    return_to_hand INTEGER NOT NULL DEFAULT 0 CHECK (return_to_hand IN (0, 1)),
    sorcery_speed INTEGER NOT NULL DEFAULT 0 CHECK (sorcery_speed IN (0, 1)),
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    condition TEXT CHECK (condition IN ('control_subtype', 'entered_this_turn_or_control_basic',
                                        'exactly_seven_cards_in_hand', 'control_artifacts_at_least',
                                        'your_turn', 'attached', 'delirium', 'attacked_this_turn',
                                        'control_matching', 'no_charge_counters')),
    condition_argument TEXT,
    from_hand INTEGER NOT NULL DEFAULT 0 CHECK (from_hand IN (0, 1)),
    remove_counter_kind TEXT,
    remove_counter_count INTEGER NOT NULL DEFAULT 0,
    discard_cost INTEGER NOT NULL DEFAULT 0,
    exile_graveyard_cost INTEGER NOT NULL DEFAULT 0,
    -- A loyalty ability (rule 606): its cost is +N, 0 or -N loyalty counters (or -X with
    -- loyalty_x = 1 and loyalty 0), and nothing else.
    loyalty INTEGER,
    loyalty_x INTEGER NOT NULL DEFAULT 0 CHECK (loyalty_x IN (0, 1)),
    -- Crew N (rule 702.122): tap any number of untapped creatures you control with total power N
    -- or more. Its rows make the Vehicle a creature until end of turn.
    crew INTEGER NOT NULL DEFAULT 0 CHECK (crew >= 0),
    -- A Class's "{cost}: Level N" (rule 716.2a): N here, sorcery_speed 1, a mana cost only, and one
    -- 'gain_level' effect row with amount N. It can be activated only while the Class is level N-1.
    level_up INTEGER NOT NULL DEFAULT 0 CHECK (level_up = 0 OR level_up >= 2),
    exhaust INTEGER NOT NULL DEFAULT 0 CHECK (exhaust IN (0, 1)),
    from_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (from_graveyard IN (0, 1)),
    -- "This ability costs {1} less to activate for each <filter> you control" (Channel: 'legendary
    -- creature'). Target filter terms with no controller or tapped term; generic mana only, never
    -- below {0}. The mana cost must have generic mana.
    cost_reduction_filter TEXT,
    -- Lane R: 0, or a key N: the permanent has this ability only once a gain_ability instruction of its
    -- own with amount N has resolved (Urza's Saga: "This Saga gains '{2}, {T}: Create ...'").
    -- condition 'attached' (lane R): "Activate only if this permanent is attached to a creature".
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),
    -- Lane T: boast is condition 'attacked_this_turn' ("only if this creature attacked this turn") and
    -- once_each_turn 1 ("and only once each turn"); a permanent's ability only.
    once_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_each_turn IN (0, 1)),
    -- Lane T: Saddle N (rule 702.171): crew N and saddle 1. Tap other untapped creatures you control
    -- with total power N or more (crew bonuses don't count), only as a sorcery (sorcery_speed stays
    -- 0); its one instruction is 'become_saddled' (target 'self'): saddled until end of turn. Effect
    -- conditions 'source_saddled' and 'source_not_saddled' ask about the source as they resolve.
    saddle INTEGER NOT NULL DEFAULT 0 CHECK (saddle IN (0, 1)),
    -- Lane Y: how many permanents sacrifice 'permanent' or 'another' takes, all matching
    -- sacrifice_filter ("Sacrifice ten nonland permanents": 10).
    sacrifice_count INTEGER NOT NULL DEFAULT 1 CHECK (sacrifice_count >= 1),
    -- Lane Y: ninjutsu (rule 702.49): from_hand 1 and ninjutsu 1. The cost is the mana and returning an
    -- unblocked attacker you control to its owner's hand; its one effect row is 'enter_attacking'.
    ninjutsu INTEGER NOT NULL DEFAULT 0 CHECK (ninjutsu IN (0, 1)),
    -- Lane Y: tap_filter: tapping one untapped permanent you control that matches is part of the cost.
    -- stays_in_graveyard 1 (with from_graveyard 1): the card isn't exiled as a cost; its one effect row is
    -- 'return_this_card' ("Return this card from your graveyard to the battlefield tapped"). With from_hand 1 the
    -- card isn't discarded: "Put this card from your hand onto the battlefield" (untapped).
    tap_filter TEXT,
    -- Lane Y: waterbend 1 ("Waterbend {3}"): while paying the cost you can tap your artifacts and creatures to help;
    -- each one pays for {1}.
    waterbend INTEGER NOT NULL DEFAULT 0 CHECK (waterbend IN (0, 1)),
    -- MTGO cube: exile_source 1: "Exile this artifact" is part of the cost. return_filter: returning one permanent
    -- you control that matches to its owner's hand is part of the cost ('Forest'). x_from_counters: X is the
    -- number of counters of that kind on it as the ability is activated ('mv<=x mv>=x' reads it).
    -- from_exile 1: not this permanent's: the exiled card an exile_copyable row names gains it. exile_hand_cost:
    -- exiling this many cards from your hand is part of the cost.
    from_exile INTEGER NOT NULL DEFAULT 0 CHECK (from_exile IN (0, 1)),
    exile_hand_cost INTEGER NOT NULL DEFAULT 0 CHECK (exile_hand_cost >= 0),
    exile_source INTEGER NOT NULL DEFAULT 0 CHECK (exile_source IN (0, 1)),
    return_filter TEXT,
    x_from_counters TEXT,
    stays_in_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (stays_in_graveyard IN (0, 1)),
    PRIMARY KEY (card_id, ability_index)
);

-- Mana abilities (rule 605). They don't use the stack: activating one adds exactly one of the
-- options in `produces` (separated by '|', e.g. '{W}|{U}' or '{R}{R}{R}|{G}{G}{G}') to the pool.
-- Index 0 is the built-in ability from `cards.produces` and basic land types; use 1 and up here.
--   exile_from_hand: the ability is activated from hand by exiling the card (Spirit Guides).
--   self_damage: the source then deals this much damage to its controller (Talismans).
--   discard_hand: discarding your hand is part of the cost (Lion's Eye Diamond).
--   multiplier: the output is added once per creature or artifact you control (Gaea's Cradle).
--   spend_restriction: the mana goes to a separate pool and can pay only for artifact spells,
--   or only for legendary spells, which then can't be countered. 'not_nonartifact_spells' ("this
--   mana can't be spent to cast nonartifact spells") pays for artifact spells and for any cost
--   that isn't a spell's: abilities, "unless you pay", "you may pay".
--   variable: the output depends on the game. 'imprinted_colors' ("one mana of any of the exiled
--   card's colors"): only the options (single colored mana each) that are a color of a card exiled
--   with this permanent by a link 'exiled_with_source' row; none, and it can't be activated.
--   'source_power' ("X mana in any combination of {U} and/or {R}, where X is its power"): produces
--   lists the two single mana, and option k adds X-k of the first and k of the second.
--   exhaust: activated only once while the permanent stays the same object. once_per_turn:
--   "Activate only once each turn".
--   condition / condition_argument: as for card_activated_abilities.
--   remove_counter_kind / remove_counter_count: removing that many counters of that (named) kind
--   from this permanent is part of the cost ("Remove a charge counter from this artifact").
--   sacrifice_if_no_counters: after the mana is added, if this permanent has no counters of
--   remove_counter_kind left, its controller sacrifices it (Gemstone Mine).
-- Additional costs of instants and sorceries (rule 601.2b): "As an additional cost to cast this
-- spell, sacrifice a <filter>". The player names what they sacrifice as they cast it
-- (cost_choice::sacrifice_ids, in position order). kind:
--   sacrifice: a permanent matching filter (amount 1; filter is the only kind's column).
--   x_life: pay X life, X chosen as it is cast (cost_choice::x; amount 1, never a choice).
--   discard: discard `amount` cards (cost_choice::discard_ids).
--   exile_graveyard: exile `amount` cards from your graveyard (cost_choice::exile_ids).
--   life: pay `amount` life (only if you have that much, rule 119.4).
-- choice = 1: "sacrifice a creature or discard a card": the caster pays exactly one of the rows
-- with choice = 1, named by its position in cost_choice::additional_choice. A choice has two or
-- more rows; the other rows are always paid. A chosen sacrifice comes after the others in
-- sacrifice_ids, and before an alternative cost's.
CREATE TABLE card_additional_costs (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    kind TEXT NOT NULL CHECK (kind IN ('sacrifice', 'x_life', 'discard', 'exile_graveyard', 'life')),
    filter TEXT,
    amount INTEGER NOT NULL DEFAULT 1,
    choice INTEGER NOT NULL DEFAULT 0 CHECK (choice IN (0, 1)),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_mana_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    mana_cost TEXT NOT NULL DEFAULT '',
    tap_source INTEGER NOT NULL DEFAULT 1 CHECK (tap_source IN (0, 1)),
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    sacrifice_source INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice_source IN (0, 1)),
    sacrifice_filter TEXT,   -- also sacrifice a permanent you control matching this ('Forest')
    exile_from_hand INTEGER NOT NULL DEFAULT 0 CHECK (exile_from_hand IN (0, 1)),
    self_damage INTEGER NOT NULL DEFAULT 0 CHECK (self_damage >= 0),
    produces TEXT NOT NULL,
    condition TEXT CHECK (condition IN ('control_subtype', 'entered_this_turn_or_control_basic',
                                        'exactly_seven_cards_in_hand', 'control_artifacts_at_least',
                                        'your_turn', 'control_matching')),
    condition_argument TEXT,
    discard_hand INTEGER NOT NULL DEFAULT 0 CHECK (discard_hand IN (0, 1)),
    multiplier TEXT NOT NULL DEFAULT 'one'
        CHECK (multiplier IN ('one', 'creatures_you_control', 'artifacts_you_control',
                              'charge_counters')),   -- MTGO cube: its own charge counters
    spend_restriction TEXT NOT NULL DEFAULT 'none'
        CHECK (spend_restriction IN ('none', 'artifact_spells', 'legendary_spells_uncounterable',
                                     'not_nonartifact_spells',
                                     -- Lane Y: spendable on anything; a creature spell it is spent on gains haste
                                     -- until end of turn (Arena of Glory).
                                     'creature_spells_haste')),
    exert INTEGER NOT NULL DEFAULT 0 CHECK (exert IN (0, 1)),   -- lane Y: "Exert this land" is part of the cost
    remove_counter_kind TEXT,
    remove_counter_count INTEGER NOT NULL DEFAULT 0,
    sacrifice_if_no_counters INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice_if_no_counters IN (0, 1)),
    -- Lane Y: 'luck_counter': the first option, or any of the others instead while it has a luck counter.
    variable TEXT CHECK (variable IN ('imprinted_colors', 'source_power', 'luck_counter',
                                      'noted_mana')),   -- MTGO cube: the option of the type its source last noted (note_mana)
    exhaust INTEGER NOT NULL DEFAULT 0 CHECK (exhaust IN (0, 1)),
    once_per_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_per_turn IN (0, 1)),
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),   -- lane R: as card_activated_abilities.gained
    -- Lane W: "Tap an untapped artifact you control: Add {U}": the cost taps one untapped permanent
    -- you control matching this ('artifact'; cost_choice::tap_ids), not the source (tap_source 0).
    tap_filter TEXT,
    PRIMARY KEY (card_id, ability_index)
);

-- A card can be cast from its owner's graveyard using this cost.
--   escape_exiles (a permanent card; rule 702.138): escape. Exiling that many other cards from
--   your graveyard is part of the cost (cost_choice::exile_ids), the spell and the permanent it
--   becomes have "escaped", and effect condition 'not_escaped' reads it ("sacrifice it unless it
--   escaped").
CREATE TABLE card_graveyard_casting (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    mana_cost TEXT NOT NULL DEFAULT '',
    exile_on_leave_stack INTEGER NOT NULL DEFAULT 0 CHECK (exile_on_leave_stack IN (0, 1)),
    escape_exiles INTEGER NOT NULL DEFAULT 0 CHECK (escape_exiles >= 0),
    sacrifice_filter TEXT,  -- MTGO cube: also sacrifice one permanent matching this ("Flashback—Sacrifice a Mountain")
    -- MTGO cube: escape by exiling any number of other cards from your graveyard with this many card types among them
    escape_types INTEGER NOT NULL DEFAULT 0 CHECK (escape_types >= 0),
    -- MTGO cube: "You may cast this card from your graveyard using its bestow ability" (its card_cost_options row)
    by_bestow INTEGER NOT NULL DEFAULT 0 CHECK (by_bestow IN (0, 1))
);

-- Other ways to pay for a spell cast from hand. kind:
--   alternative: paid instead of the mana cost (rule 118.9): "You may pay 1 life and exile a blue
--     card from your hand rather than pay this spell's mana cost."
--   evoke: an alternative cost; the permanent is sacrificed as it enters (rule 702.74). The
--     sacrifice trigger is added by the loader.
--   kicker: an optional extra mana_cost (rule 702.33); effects check it with condition 'kicked'.
--   buyback: an optional extra mana_cost (rule 702.27, instants and sorceries only,
--     cost_choice::buyback); a spell cast with it goes to its owner's hand as it resolves.
--   delve: no columns of its own (rule 702.66): each card exiled from your graveyard while
--     casting it (cost_choice::delve_ids) pays for one generic mana of the total cost.
--   dash: a creature's alternative mana_cost (rule 702.109), and nothing else. The permanent has
--     haste, and the loader adds the delayed trigger that returns it to its owner's hand at the
--     beginning of the next end step.
--   warp (lane U): a permanent card's alternative mana_cost (rule 702.185), and nothing else, only
--     while casting it from its owner's hand. The loader adds the delayed trigger that exiles the
--     permanent at the beginning of the next end step; its owner may then cast it from exile (for
--     its mana cost) on a later turn, for as long as it stays there.
--   plot (lane U): a mana_cost, and nothing else, on a sorcery or a permanent card without flash
--     (rule 702.170). Not a way to cast it: plot_action (a special action, any time its owner could
--     cast a sorcery) pays it and exiles the card from the hand; on a later turn its owner may cast
--     it from exile without paying its mana cost (cast_with_permission), as long as it stays there.
--   miracle (lane U): a mana_cost, and nothing else, on a nonland card (rule 702.94). The loader
--     adds its "when you draw this card, if it's the first card you drew this turn" trigger (from
--     the hand); as it resolves, its owner may cast it from their hand for this cost.
--   replicate: an extra mana_cost an instant or sorcery may pay any number of times (rule 702.56,
--     cost_choice::replicate). The loader adds "When you cast this spell, if its replicate cost was
--     paid, copy it for each time it was paid".
-- An alternative or evoke cost pays any of: mana_cost, life, exile_from_hand cards matching
-- exile_filter, return_to_hand permanents you control matching return_filter, and sacrifice
-- permanents matching sacrifice_filter ("you may sacrifice a Mountain rather than pay this
-- spell's mana cost"; cost_choice::sacrifice_ids). condition limits when it may be used:
-- 'not_your_turn', 'your_turn', or 'control' a permanent matching condition_filter.
-- Lane R: a kicker's mana_cost may be one {X} (Thieving Skydiver: "Kicker {X}. X can't be 0."), on a
-- permanent spell without X in its own cost: kicked, X is at least 1 and becomes the permanent's X.
-- Lane U: multikicker (rule 702.33c) and squad (rule 702.157): an extra mana_cost a permanent spell
--   without X in its cost (and without a kicker) may pay any number of times (cost_choice::replicate
--   counts them), once per card. The count is the spell's X, so the permanent's: card_entering_counters
--   per_x ("enters with a +1/+1 counter on him for each time he was kicked"), and its triggered
--   abilities' amount_x and targets_x ("create that many tokens that are copies of it"). Multikicked at
--   least once, the spell is kicked.
CREATE TABLE card_cost_options (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('alternative', 'evoke', 'kicker', 'delve', 'buyback', 'dash', 'replicate',
                                       'multikicker', 'squad', 'warp', 'plot', 'miracle',
                                       'splice',       -- lane Y: splice onto Arcane, for mana_cost
                                       -- Lane Y: overload (rule 702.96), an alternative cost: the spell's effect
                                       -- rows are then its rows with event 'overloaded' instead of 'cast'.
                                       'overload',
                                       -- MTGO cube. foretell (rule 702.143): plot_action pays {2} during its owner's turn
                                       -- and exiles it face down; on a later turn they may cast it for mana_cost.
                                       -- impending (rule 702.176): an alternative mana_cost; it enters with
                                       -- time_counters time counters and isn't a creature while it has one.
                                       'foretell', 'impending',
                                       'bestow')),     -- lane Y: rule 702.103, an enchantment creature's
    mana_cost TEXT NOT NULL DEFAULT '',
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    exile_from_hand INTEGER NOT NULL DEFAULT 0 CHECK (exile_from_hand >= 0),
    exile_filter TEXT,
    return_to_hand INTEGER NOT NULL DEFAULT 0 CHECK (return_to_hand >= 0),
    return_filter TEXT,
    -- Lane W: 'first_spell_this_game': a free alternative cost of a player's first spell of the game.
    condition TEXT CHECK (condition IN ('not_your_turn', 'your_turn', 'control', 'first_spell_this_game')),
    condition_filter TEXT,
    sacrifice INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice >= 0),
    sacrifice_filter TEXT,   -- MTGO cube: a kicker of '{0}' with sacrifice 1 is bargain
    time_counters INTEGER NOT NULL DEFAULT 0 CHECK (time_counters >= 0),   -- impending: how many
    emerge INTEGER NOT NULL DEFAULT 0 CHECK (emerge IN (0, 1)),   -- less the mana value of what sacrifice 1 takes
    collect_evidence INTEGER NOT NULL DEFAULT 0 CHECK (collect_evidence >= 0),   -- bestow: exile that much mana value
    PRIMARY KEY (card_id, position)
);

-- A modal spell (rule 700.2): its effects carry mode numbers 1..N, and the caster chooses
-- between choose_min and choose_max of them. repeatable: a mode may be chosen more than once.
-- escalate_discard: cards discarded for each mode chosen after the first (rule 702.120).
CREATE TABLE card_modes (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    choose_min INTEGER NOT NULL DEFAULT 1 CHECK (choose_min >= 1),
    choose_max INTEGER NOT NULL DEFAULT 1,
    repeatable INTEGER NOT NULL DEFAULT 0 CHECK (repeatable IN (0, 1)),
    escalate_discard INTEGER NOT NULL DEFAULT 0 CHECK (escalate_discard >= 0),
    -- Lane Q: 1 for a kicker spell whose kicker picks between its two modes ("If this spell was
    -- kicked, <mode 2> instead"): mode 1 unkicked, mode 2 kicked; choose_min and choose_max 1.
    kicker_picks INTEGER NOT NULL DEFAULT 0 CHECK (kicker_picks IN (0, 1)),
    -- MTGO cube: a target filter ('Wizard'): more than choose_min modes may be chosen only by a player who
    -- controls a matching permanent as they cast the spell (Flame of Anor).
    more_if_controls TEXT
);

-- A modal triggered or activated ability ("When ..., choose one —", rule 700.2): its effect rows
-- (event 'triggered', 'activated' or an older trigger event such as 'attacks', and this
-- ability_index) carry mode numbers 1..N, and its controller chooses between choose_min and
-- choose_max of them as it is put on the stack (603.3c) or activated (602.2b). No repeats.
-- Lane U: max_x = 1 (a triggered ability of a permanent with X: {X} in its cost, multikicker or
-- squad): "choose up to X", X being the permanent's. choose_min 0 and choose_max the mode count.
CREATE TABLE card_ability_modes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    event TEXT NOT NULL,
    ability_index INTEGER NOT NULL DEFAULT 1 CHECK (ability_index > 0),
    choose_min INTEGER NOT NULL DEFAULT 1 CHECK (choose_min >= 0),
    choose_max INTEGER NOT NULL DEFAULT 1,
    max_x INTEGER CHECK (max_x IN (0, 1)),
    PRIMARY KEY (card_id, event, ability_index)
);

-- Entering replacements (the "enters tapped" kinds and permanents_enter_tapped) apply to tokens
-- as they are created too; exile_uncast_creature only exiles nontoken creatures. A token can't
-- have pay_life_or_enter_tapped (there is no choice as it's created).
-- discard_land_or_graveyard (a nonland permanent card's own): "If this would enter, you may discard
-- a land card instead. If you do, put it onto the battlefield. If you don't, put it into its
-- owner's graveyard." Its controller chooses a land card in hand or declines (zone_choice_kind::
-- discard_land); with no land card in hand it goes to the graveyard.
--   shuffle_into_library_instead: "If this would be put into a graveyard from anywhere, reveal it
--   and shuffle it into its owner's library instead." The card's own, in every zone (on the
--   battlefield only while it has its abilities). A discard or mill it replaces isn't seen by
--   "whenever a player discards" triggers.
CREATE TABLE card_zone_replacements (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('enter_tapped', 'pay_life_or_enter_tapped',
        'enter_tapped_unless_two_or_fewer_other_lands', 'enter_tapped_unless_first_three_turns',
        'enter_tapped_unless_control_basic',
        'enter_tapped_unless_one_or_fewer_other_lands',   -- MTGO cube: tapped if you control two or more other lands
        'permanents_enter_tapped', 'exile_uncast_creature', 'exile_opponents_graveyard_cards',
        'opponents_creatures_enter_tapped',   -- MTGO cube: artifacts and creatures opponents control
        'discard_land_or_graveyard', 'shuffle_into_library_instead',
        'enter_tapped_unless_control_subtype')),
    life INTEGER NOT NULL DEFAULT 0 CHECK (
        (kind = 'pay_life_or_enter_tapped' AND life > 0) OR
        (kind <> 'pay_life_or_enter_tapped' AND life = 0)),
    -- Lane S, enter_tapped_unless_control_subtype only: "This land enters tapped unless you control
    -- a Forest": 'Forest' (alternatives separated by '|'), read from current subtypes.
    subtype TEXT CHECK ((kind = 'enter_tapped_unless_control_subtype') = (subtype IS NOT NULL)),
    -- Lane W, exile_opponents_graveyard_cards only: "exile it with a void counter on it": the kind
    -- of counter the exiled card gets ('void'), read by the play_marked_exiled action.
    exile_counter TEXT,
    PRIMARY KEY (card_id, position)
);

-- Lane S: "You may have this enter as a copy of ..." (rule 707.2; a replacement effect, 614.1c).
-- As the permanent card would enter the battlefield (cast or put there), its controller chooses
-- one of the objects listed (zone_choice_kind::copy) or none; it enters with that object's
-- copiable values (its face up; not a token's tokenness), with these exceptions (rule 707.9b):
--   copy_from: 'battlefield' (a permanent, as it is now) or 'graveyard' (a card in any graveyard).
--   filter   : target filter terms for what may be copied ('artifact|creature'); 'you_control'
--              is the player it enters under.
--   add_type : "except it's an artifact in addition to its other types" ('Artifact').
--   keep_name, keep_stats, add_own_subtypes: "except his name is <this card's>, and he's a 4/4
--              <this card's subtypes> in addition to his other types".
--   exile_copied (copy_from 'graveyard'): "When you do, exile that card", a reflexive trigger the
--              loader adds (rule 603.12).
-- The copy lasts while it stays on the battlefield; it leaves as its own card.
CREATE TABLE card_copy_entries (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    copy_from TEXT NOT NULL CHECK (copy_from IN ('battlefield', 'graveyard')),
    filter TEXT NOT NULL,
    add_type TEXT,
    keep_name INTEGER NOT NULL DEFAULT 0 CHECK (keep_name IN (0, 1)),
    keep_stats INTEGER NOT NULL DEFAULT 0 CHECK (keep_stats IN (0, 1)),
    add_own_subtypes INTEGER NOT NULL DEFAULT 0 CHECK (add_own_subtypes IN (0, 1)),
    exile_copied INTEGER NOT NULL DEFAULT 0 CHECK (exile_copied IN (0, 1)),
    add_own_keywords INTEGER NOT NULL DEFAULT 0 CHECK (add_own_keywords IN (0, 1))   -- MTGO cube: "and has menace"
);

-- Lane V: "As this enters, choose ..." (rule 614.12; a replacement effect on how it enters). As the
-- permanent card would enter the battlefield (cast or put there; as a copy or transformed, the
-- characteristics it enters with), its controller chooses one option (zone_choice_kind::entry_choice),
-- and the permanent keeps the choice while it stays there. kind:
--   player         : "choose a player" (permanent::chosen_player).
--   card_name      : "choose a card name": one of the card names in this game (every zone, both faces
--                    of a double-faced card, no tokens), matching name_filter if given ('nonland':
--                    "choose a nonland card name") (permanent::chosen_name).
--   basic_land_type: "choose a basic land type" (permanent::chosen_name).
-- look_opponent_hand (card_name): "look at an opponent's hand, then choose any card name".
-- Its static abilities read the choice: grant_protection 'chosen_player', add_subtype 'chosen_type',
-- cant_activate_named, and chosen_name on cost_increase / ability_cost_increase.
CREATE TABLE card_entry_choices (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    kind TEXT NOT NULL CHECK (kind IN ('player', 'card_name', 'basic_land_type',
                                       'color')),   -- MTGO cube: "choose a color" (permanent::chosen_name 'white' ...)
    name_filter TEXT,
    look_opponent_hand INTEGER NOT NULL DEFAULT 0 CHECK (look_opponent_hand IN (0, 1))
);

-- Companion (rule 702.139): what a starting deck must be like for this card to be its player's companion.
--   permanents_mv_at_most   : "Each permanent card in your starting deck has mana value <amount> or less."
--   nonland_names_differ    : "Each nonland card in your starting deck has a different name."
--   permanents_have_activated_abilities : "Each permanent card in your starting deck has an activated ability."
-- The companion is chosen with the deck (start_battle), waits outside the game (Player::companion), and is put
-- into its owner's hand once, for {3}, any time they could cast a sorcery (companion_to_hand).
CREATE TABLE card_companions (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    condition TEXT NOT NULL CHECK (condition IN ('permanents_mv_at_most', 'nonland_names_differ',
                                                 'permanents_have_activated_abilities')),
    amount INTEGER NOT NULL DEFAULT 0 CHECK ((condition = 'permanents_mv_at_most') = (amount > 0))
);

-- Lane W: create_token (amount N, token_card_id): "If an opponent would draw a card ..., instead you
-- create a Treasure token": the source's controller creates N of the token instead of the draw.
-- except_first_draw_step = 1: "except the first one they draw in each of their draw steps" (a
-- battlefield source's replacement only).
CREATE TABLE card_draw_replacements (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('skip', 'gain_life', 'draw_two', 'mill_and_return', 'win_with_empty_library',
                                       'create_token')),
    amount INTEGER NOT NULL DEFAULT 0 CHECK (
        (kind IN ('gain_life', 'mill_and_return', 'create_token') AND amount > 0) OR
        (kind IN ('skip', 'draw_two', 'win_with_empty_library') AND amount = 0)),
    opponent INTEGER NOT NULL DEFAULT 0 CHECK (opponent IN (0, 1)),
    only_empty_hand INTEGER NOT NULL DEFAULT 0 CHECK (only_empty_hand IN (0, 1)),
    except_first_draw_step INTEGER NOT NULL DEFAULT 0 CHECK (except_first_draw_step IN (0, 1)),
    token_card_id INTEGER REFERENCES cards(id),
    CHECK (kind <> 'mill_and_return' OR (opponent = 0 AND only_empty_hand = 0)),
    PRIMARY KEY (card_id, position)
);

-- Triggered abilities (rule 603). The ability's instructions are card_effects rows with event
-- 'triggered' and the same ability_index. The older events (enters, dies, upkeep, attacks, ...)
-- still work as effect events of their own.
--   event   : enters, leaves_battlefield, put_into_graveyard, cast, attacks, step_begins, draws,
--             discards, plays_land, becomes_target (a permanent becomes the target of a
--             spell or ability; ward), creates_tokens (once per batch) or deals_combat_damage
--             (a creature deals combat damage to a player) or attacks_alone (the only creature
--             declared as an attacker) or transforms (subject 'self' on a double-faced card:
--             "when this creature transforms into <its back face>") or you_become_target (the
--             ability's controller becomes the target of a spell or ability, once per spell or
--             ability; no filter) or player_attacks (once per
--             combat, as one or more creatures are declared as attackers: "whenever you attack")
--             or attackers_unblocked (once, as blockers are declared, if one or more creatures
--             attacking a player rather than a planeswalker aren't blocked: "whenever one or more
--             creatures an opponent controls attack you and aren't blocked"; both have no object) or put_into_exile (a card is put
--             into exile from a library or a graveyard; from_zone 'library', 'graveyard' or
--             'library|graveyard' says which, player whose card it is; once_per_batch: "one or more").
--   subject : 'self' (this object), 'another' (any other object) or 'any'. Player events
--             (step_begins, draws, discards, plays_land, you_become_target) use 'any'.
--   filter  : target filter terms the event's object must match; "you_control" means the
--             ability's controller ('creature you_control', 'noncreature').
--   player  : for cast, step_begins, draws, discards and plays_land: who acted, or whose turn it
--             is ('you', 'opponent' or 'any'). For becomes_target and you_become_target: who controls
--             the spell or ability.
--             For deals_combat_damage: the player dealt damage. For attacks_alone, player_attacks
--             and attackers_unblocked: the attacking player.
--   from_zone / to_zone : for enters (from), leaves_battlefield (to) and put_into_graveyard (from).
--   step    : for step_begins: upkeep, draw, main1, begin_combat, main2 or end.
--   nth_this_turn : for cast and draws: only that player's Nth this turn ("your second spell").
-- Only the source's own cast and its being put into a graveyard from anywhere other than the
-- battlefield are seen from outside the battlefield.
-- Static abilities (rule 604), active while the card is on the battlefield. See
-- docs/static-abilities-design.md. effect:
--   adjust_stats, grant_keyword: change the affected permanents' characteristics, using
--     continuous_operation (the same name) with continuous_power/toughness or
--     continuous_argument (the keyword).
--   add_subtype: the affected permanents have the subtypes in continuous_argument (separated by
--     spaces) in addition to their others, with continuous_operation 'add_subtype' ("Each land
--     is a Swamp in addition to its other land types": filter 'land'). A land that gains a basic
--     land type gains its mana ability (rule 305.6).
--   attacks_each_combat: the affected creatures attack each combat if able.
--   doesnt_untap (affects 'self'): this permanent doesn't untap during its controller's untap step.
--   extra_land_plays: amount more land plays each turn for its controller (-1: any number).
--   cost_increase: spells matching spell_filter (empty: all) cost amount more generic mana; player
--     says whose: 'you' (its controller), 'opponent' or 'each'.
--   play_lands_from_graveyard: its controller may play lands from their graveyard (a land play,
--     with the graveyard_cast_action; rule 305.1).
--   draw_limit: the players `player` names ('you', 'opponent' or 'each') can't draw more than
--     amount cards each turn, counting the cards they drew before it applied. A draw they can't
--     make doesn't happen, and nothing replaces it.
--   sorcery_speed_casting: the players `player` names cast spells only any time they could cast a
--     sorcery (their own main phase with an empty stack), even with flash.
--   min_blockers (affects 'self', amount 2 or more): "can't be blocked except by N or more creatures".
--   cant_be_blocked_by (affects 'self'): can't be blocked by creatures matching object_filter
--     ('power<=2'; 'you_control' is this permanent's controller).
--   combat_damage_unpreventable: combat damage the affected creatures would deal can't be prevented
--     (filter 'creature you_control').
--   power_equals_count (affects 'self'): a characteristic-defining ability (rule 604.3, layer 7a):
--     its power is the number of permanents matching object_filter ('creature you_control'),
--     counted with types already changed. It works only on the battlefield; printed power is 0.
--   double_tokens: "If one or more tokens would be created under your control, twice that many of
--     those tokens are created instead." Affects no permanents.
--   domain_cost_reduction (affects 'self'): "This spell costs {1} less to cast for each basic land
--     type among lands you control". It works as the spell is cast (from any zone), after cost
--     increases, and reduces generic mana only.
--   stats_equal_domain (affects 'self', a creature): a characteristic-defining ability: its power
--     and toughness are each the number of basic land types among lands its controller controls.
--     It works only on the battlefield; printed power and toughness are 0.
--   stats_equal_graveyard_types (affects 'self', a creature, no condition; lane O): a
--     characteristic-defining ability (Lhurgoyfs): its power is the number of card types among
--     cards in all graveyards and its toughness that number plus amount (1: "that number plus 1").
--     It works only on the battlefield; elsewhere the printed stats ("*" is 0, "1+*" is 1) apply.
--   extra_mana_when_tapped (lane P; affects no permanents): "Whenever you tap a Forest for mana,
--     add an additional {G}", a triggered mana ability (rule 605.1b): whenever its controller
--     activates a mana ability of a permanent matching object_filter (its current characteristics)
--     with {T} in the cost, `mana` is added as well.
--   grant_retrace (lane Q; affects no permanents): cards matching spell_filter (every alternative
--     'nonland') in its controller's graveyard have retrace (rule 702.81): cast for their mana cost
--     by discarding a land card as well (graveyard_cast_action with the land among discard_ids).
--   grant_escape (lane Q; affects no permanents; amount N): cards matching spell_filter (every
--     alternative 'nonland') in its controller's graveyard have escape: their mana cost plus exiling
--     N other cards from that graveyard (cost_choice::exile_ids). A card's own flashback or escape
--     is tried first; this one when the exiles given don't fit it.
--   grant_graveyard_cast (lane U; affects no permanents; condition 'your_turn'): once during each of
--     its controller's turns, they may cast a card matching spell_filter (every alternative
--     'nonland') from their graveyard for its mana cost (graveyard_cast_action with no discard or
--     exile; Lurrus). Each permanent with it allows one such spell a turn.
--   cant_cast_spells (lane Q; affects no permanents): the players `player` names can't cast spells
--     ("Your opponents can't cast spells during your turn": player 'opponent', condition 'your_turn').
--   ability_cost_reduction (lane T; affects no permanents; amount N > 0; object_filter, no
--     controller term): activated abilities (not mana abilities) of permanents its controller
--     controls matching object_filter cost {N} less; generic mana only, and never below one mana
--     in all ("can't reduce the mana in that cost to less than one mana"). Lane U: without
--     object_filter, every such ability its controller activates, from any zone ("Abilities you
--     activate that aren't mana abilities cost {2} less to activate", Zirda).
--   cant_activate_named (lane V; affects no permanents, no condition; a card_name entry choice):
--     activated abilities of sources with the chosen name can't be activated, mana and loyalty abilities
--     included, from any zone (Phyrexian Revoker).
--   ability_cost_increase (lane V; affects no permanents; amount N > 0, chosen_name 1, no condition):
--     activated abilities (not mana abilities) of sources with the chosen name cost {N} more.
--   cost_increase with chosen_name 1 (lane V): only spells with the chosen name (Anointed Peacekeeper).
--   grant_keyword 'grant_protection' with continuous_argument 'chosen_player' (affects 'self', a player
--   entry choice): "protection from the chosen player" (True-Name Nemesis). add_subtype with
--   continuous_argument 'chosen_type' (affects 'self', a basic_land_type entry choice): "This land is the
--   chosen type"; it gains that type's mana ability (rule 305.6).
-- Lane R: adjust_stats with continuous_operation 'adjust_stats_per_count' (affects 'self', 'attached' or
--   a filter): continuous_power/toughness for each permanent matching object_filter, counted with types
--   already changed ('artifact you_control|enchantment you_control': "for each artifact and/or
--   enchantment you control", 'you_control' meaning this permanent's controller), or with counter_kind
--   instead, for each counter of that kind on this permanent ("for each +1/+1 counter on this Equipment").
-- condition 'your_turn' (lane Q; grant_retrace, grant_escape and cant_cast_spells only): only during
-- its controller's turn.
-- condition 'level' (lane U, level up, rule 711; a leveler's own adjust_stats or grant_keyword,
-- affects 'self'): only while it has condition_count or more level counters, and condition_max or
-- fewer if given ("LEVEL 3-7": 3 and 7; "LEVEL 8+": 8 and NULL). adjust_stats may then use
-- continuous_operation 'set_stats' (its base power and toughness, layer 7b), and grant_keyword
-- 'grant_protection' ('everything', 'instants', colors). Level up N itself is an activated ability
-- row: {N}, sorcery_speed, put_counters 1 'level' on 'self'.
-- affects 'self' is this permanent; otherwise filter names the affected permanents, seen from
-- this permanent ('you_control' is its controller, 'another' leaves it out). condition
-- 'delirium': only while its controller's graveyard has four or more card types.
-- condition 'control': only while its controller controls a permanent matching condition_filter
-- (target filter terms, read from printed characteristics; no tapped, attacking or controller
-- terms): "As long as you control an artifact creature". condition 'hand_at_most': only while its
-- controller has condition_count or fewer cards in hand ("one or fewer": 1).
-- Lane W (replacement effects; they affect no permanents unless said):
--   extra_draws (amount N > 0; condition 'hand_at_most' optional): "if you would draw one or more
--     cards, you draw that many cards plus N instead" (Quantum Riddler): each draw of its controller's
--     (an instruction's draw, or the draw step's) draws N more cards, once per such ability.
--   connive_extra_draw (no amount or condition): "If a creature you control would connive, instead you
--     draw a card, then that creature connives": a connive's draw (card_effects.connive) of its
--     controller's draws one card more (Leader, Super-Genius).
--   play_from_library_top (lane Y; affects no permanents, no condition): its controller may look at the
--     top card of their library any time, and may play lands and cast spells from there (a
--     graveyard_cast_action with that card). A spell cast this way costs life equal to its mana value
--     rather than its mana cost (X is 0); additional costs still apply (Bolas's Citadel).
--   become_creature (lane Y; affects 'self'; continuous_argument, continuous_power, continuous_toughness): it is
--     a creature with those creature types, power and toughness, and has none of its other card types or
--     subtypes. condition 'your_turn_with_loyalty' (this and grant_keyword on 'self'): "During your turn, as
--     long as it has one or more loyalty counters on it" (Kaito).
--   damage_heals (affects 'self', no amount or condition): "If damage would be dealt to it, instead
--     that damage is dealt, but all other damage already dealt to it is healed" (Wolverine).
CREATE TABLE card_static_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    effect TEXT NOT NULL CHECK (effect IN ('adjust_stats', 'grant_keyword', 'extra_land_plays', 'cost_increase',
        'attacks_each_combat', 'doesnt_untap', 'instant_speed_loyalty', 'crew_bonus', 'blocks_only_flying',
        'prevent_damage_to_self', 'play_lands_from_graveyard', 'draw_limit', 'sorcery_speed_casting',
        'add_subtype', 'min_blockers', 'cant_be_blocked_by', 'combat_damage_unpreventable',
        'power_equals_count', 'double_tokens', 'domain_cost_reduction', 'stats_equal_domain',
        'stats_equal_graveyard_types',   -- MTGO cube: with player 'you', only your graveyard (Nethergoyf)
        -- MTGO cube (Kinnan): whenever you tap a permanent matching object_filter for mana, add one mana of any type it
        -- produced
        'extra_produced_mana_when_tapped', 'extra_mana_when_tapped', 'grant_retrace', 'grant_escape',
        'cant_cast_spells', 'ability_cost_reduction', 'grant_graveyard_cast', 'cant_activate_named',
        'ability_cost_increase', 'extra_draws', 'connive_extra_draw', 'damage_heals',
        'spells_cant_be_countered',     -- lane X: player 'you' (Hexing Squelcher)
        'no_forced_discard',            -- lane Y (Tamiyo): opponents can't make you discard or sacrifice
        'blocks_with_spirits',          -- lane Y: this can't block or be blocked by non-Spirit creatures
        'graveyard_spell_reduction',    -- lane Y (Green Goblin): spells you cast from your graveyard cost {amount} less
        'grant_mayhem',                 -- lane Y: nonland cards in your graveyard have mayhem for their mana costs
        'begins_on_battlefield',        -- lane Y (Gemstone Caverns): from the opening hand, not the starting player
        'play_from_library_top',        -- lane Y (Bolas's Citadel)
        -- MTGO cube: spells matching spell_filter (NULL: every one) cost `player` {amount} less, generic mana only;
        -- '..._not_from_hand' only those cast from anywhere but the hand (Bilbo). affinity ('self'): this spell
        -- costs {1} less for each permanent matching object_filter you control. no_legend_rule: for the permanents
        -- matching filter. cast_from_library_top: look at the top card of your library any time, and cast spells
        -- matching spell_filter from there for their costs (Mystic Forge).
        'cost_reduction', 'cost_reduction_not_from_hand', 'affinity', 'no_legend_rule', 'no_max_hand_size',
        'cast_from_library_top',
        -- noncombat damage your sources would deal to creatures opponents control is that many -1/-1 counters instead
        'noncombat_damage_as_counters',
        -- a planeswalker that is a 1/1 Insect creature in addition while it isn't on the battlefield (Grist)
        'insect_off_battlefield',
        -- your creatures with +1/+1 counters have the activated abilities of the creature cards exiled with this (link
        -- 'exiled_with_source'), and any color of mana pays for your creatures' abilities (Agatha's Soul Cauldron)
        'lend_exiled_abilities',
        -- all cards that aren't on the battlefield, spells and permanents are the chosen color too (an entry choice
        -- 'color'; Painter's Servant)
        'paint_everything',
        'become_creature')),            -- lane Y (Kaito)
    affects TEXT CHECK (affects IN ('self', 'attached')),
    filter TEXT,
    continuous_operation TEXT,
    continuous_argument TEXT,
    continuous_power INTEGER,
    continuous_toughness INTEGER,
    amount INTEGER NOT NULL DEFAULT 0,
    spell_filter TEXT,
    player TEXT CHECK (player IN ('you', 'opponent', 'each')),
    condition TEXT CHECK (condition IN ('delirium', 'entered_this_turn', 'control', 'hand_at_most', 'your_turn',
                                        'your_turn_with_loyalty',   -- lane Y
                                        'level', 'linked_card_types',   -- lane W: 'linked_card_types', see condition_count
                                        -- MTGO cube: condition_count or more cards matching condition_filter in
                                        -- your graveyard
                                        'graveyard_matching',
                                        'gained')),   -- MTGO cube: once a gain_ability with key condition_count gave it
    condition_filter TEXT,      -- condition 'control' or 'graveyard_matching': what its controller must control
    condition_count INTEGER,    -- condition 'hand_at_most': the most cards in hand; 'level': the fewest level counters;
                                -- 'linked_card_types' (lane W): the fewest card types among the cards exiled
                                -- with the source (link 'exiled_with_source')
    condition_max INTEGER,      -- lane U, condition 'level': the most level counters (NULL: "LEVEL N+")
    object_filter TEXT,   -- cant_be_blocked_by: the blockers; power_equals_count: what is counted
    mana TEXT,            -- extra_mana_when_tapped (and only it): the additional mana ('{G}')
    -- Lane R, adjust_stats with continuous_operation 'adjust_stats_per_count': count the counters of
    -- this kind on this permanent instead of the permanents matching object_filter.
    -- MTGO cube: 'adjust_stats_per_graveyard_card' counts the cards in your graveyard matching object_filter.
    counter_kind TEXT,
    -- Lane V: 1, only spells (cost_increase) or sources (ability_cost_increase) with the name this
    -- permanent chose as it entered (card_entry_choices kind 'card_name').
    chosen_name INTEGER NOT NULL DEFAULT 0 CHECK (chosen_name IN (0, 1)),
    -- Lane X: 1 on an ability_cost_reduction that may reduce a cost to {0} (no "can't reduce the mana in
    -- that cost to less than one mana"; Mutagen Man).
    no_minimum INTEGER NOT NULL DEFAULT 0 CHECK (no_minimum IN (0, 1)),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_triggers (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    event TEXT NOT NULL CHECK (event IN ('enters', 'leaves_battlefield', 'put_into_graveyard', 'cast',
        'attacks', 'step_begins', 'draws', 'discards', 'plays_land', 'becomes_target', 'creates_tokens',
        'deals_combat_damage', 'attacks_alone', 'sacrificed', 'blocks', 'transforms', 'you_become_target',
        'player_attacks', 'attackers_unblocked', 'put_into_exile', 'gains_life', 'becomes_level',
        'deals_any_combat_damage', 'chapter', 'deals_combat_damage_to_creature', 'becomes_monstrous',
        'dealt_damage', 'spell_becomes_target', 'becomes_tapped', 'cards_into_library',
        'plus_counters_put', 'deals_damage', 'searches_library', 'leaves_graveyard',
        'no_counters')),
    -- no_counters (MTGO cube; subject 'self', with if_source_counter): "When this has no ice counters on it", a state
    -- trigger (rule 603.8): not again while the ability is waiting or on the stack.
    -- MTGO cube. deals_damage (subject 'self'): the permanent deals damage, combat or not; once for all it deals at
    -- the same time, and amount_from 'event_amount' is how much. searches_library (subject 'any'): a player searches
    -- their library. leaves_graveyard (subject 'any'; player: whose graveyard; filter: the card): once for each card.
    -- plus_counters_put (lane Y; subject 'self'): one or more +1/+1 counters were put on it.
    -- cards_into_library (lane Y; subject 'any'): one or more cards were put into a library from anywhere.
    -- becomes_tapped (lane Y): an untapped permanent becomes tapped: as a cost (its own {T}, crew, improvise),
    -- by attacking or by an effect; not one that enters tapped (Magda).
    -- spell_becomes_target (lane X): subject 'any'; a spell becomes the target of a spell or ability
    -- (player: who controls that one); filter on the spell's card, controller its caster (Surrak).
    -- becomes_monstrous (lane T): subject 'self'; its monstrosity instruction made it monstrous.
    -- dealt_damage (lane T): a permanent is dealt damage; once for all the damage it is dealt at the
    -- same time. damage with amount_from 'event_amount' deals "that much damage".
    -- deals_combat_damage_to_creature (lane R): subject 'self', or 'attached' (the creature it
    -- equips); target 'event_object' is the creature dealt the damage.
    subject TEXT NOT NULL DEFAULT 'self' CHECK (subject IN ('self', 'another', 'any', 'attached')),
    filter TEXT,
    player TEXT NOT NULL DEFAULT 'any' CHECK (player IN ('any', 'you', 'opponent')),
    from_zone TEXT CHECK (from_zone IN ('library', 'hand', 'battlefield', 'graveyard', 'exile', 'stack',
                                        'library|graveyard')),
    to_zone TEXT CHECK (to_zone IN ('library', 'hand', 'battlefield', 'graveyard', 'exile', 'stack')),
    step TEXT CHECK (step IN ('upkeep', 'draw', 'main1', 'begin_combat', 'main2', 'end')),
    nth_this_turn INTEGER NOT NULL DEFAULT 0 CHECK (nth_this_turn >= 0),
    -- Only the player's Nth and later this turn (cast, draws, plays_land): 2 is "if it wasn't the first".
    min_nth_this_turn INTEGER NOT NULL DEFAULT 0 CHECK (min_nth_this_turn >= 0),
    -- Lane R: 1, a cast trigger's nth_this_turn counts only noncreature spells (The Fantasticar:
    -- "your fourth noncreature spell each turn"; its filter is 'noncreature' too).
    nth_noncreature INTEGER NOT NULL DEFAULT 0 CHECK (nth_noncreature IN (0, 1)),
    -- 1: not the permanent's own ability; a grant_trigger instruction (amount = this ability_index)
    -- gives it to the controller until end of turn ("Whenever ... this turn, draw a card").
    granted INTEGER NOT NULL DEFAULT 0 CHECK (granted IN (0, 1)),
    -- An intervening "if" (rule 603.4): "if you control eight or more lands". It triggers only if
    -- its controller controls if_controls_count permanents matching if_controls_filter; each of
    -- its effect rows checks it again with condition 'controls_at_least'.
    if_controls_filter TEXT,
    if_controls_count INTEGER NOT NULL DEFAULT 0 CHECK (if_controls_count >= 0),
    -- 1: "Whenever one or more ... die": leaves_battlefield triggers once for everything that
    -- leaves the battlefield at the same time (rule 603.2c). With deals_combat_damage: once for
    -- all the combat damage dealt to players at the same time ("one or more creatures you control
    -- deal combat damage to one or more players").
    once_per_batch INTEGER NOT NULL DEFAULT 0 CHECK (once_per_batch IN (0, 1)),
    -- An intervening "if there are N or more cards in your graveyard" (rule 603.4): it triggers only
    -- then, and each of its effect rows checks it again with condition 'graveyard_at_least'.
    if_graveyard_count INTEGER NOT NULL DEFAULT 0 CHECK (if_graveyard_count >= 0),
    -- 1: a cast trigger about other spells also triggers when the player copies a matching spell
    -- ("Whenever you cast or copy an instant or sorcery spell", magecraft). A copy isn't cast, so
    -- other cast triggers don't see it.
    or_copy INTEGER NOT NULL DEFAULT 0 CHECK (or_copy IN (0, 1)),
    -- 1: a cast trigger about other spells triggers only for "a spell that targets one or more
    -- permanents" as it is cast; change_control with target 'event_targets' then reaches "those
    -- permanents".
    targets_permanent INTEGER NOT NULL DEFAULT 0 CHECK (targets_permanent IN (0, 1)),
    -- A Class's ability from "Level N" on (rule 716): the trigger works only while the Class is
    -- level N or higher. With event 'becomes_level': "When this Class becomes level N".
    class_level INTEGER NOT NULL DEFAULT 0 CHECK (class_level = 0 OR class_level >= 2),
    -- An intervening "if this artifact is tapped" (rule 603.4): a target filter the source permanent
    -- must match as the event happens ('tapped'); each of its effect rows checks it again with
    -- condition 'source_matches'.
    if_source_matches TEXT,
    -- Lane W: "while this creature has a -1/-1 counter on it": it triggers only if the source
    -- permanent has a counter of this kind as the event happens (a trigger condition, not an
    -- intervening if: nothing is checked as it resolves).
    if_source_counter TEXT,
    -- The monarch (rule 724) as the event happens. 'you_attacked' (player_attacks, player
    -- 'opponent'): "whenever an opponent attacks you while you're the monarch": the ability's
    -- controller is the monarch and one or more creatures attack that player (not only their
    -- planeswalkers). 'attacked' (attacks): the creature attacks a player who is the monarch.
    monarch TEXT CHECK (monarch IN ('you_attacked', 'attacked')),
    -- attacks only: it triggers only if at least this many creatures attack in that declaration
    -- ("Whenever equipped creature and at least one other creature attack": subject 'attached', 2).
    min_attackers INTEGER NOT NULL DEFAULT 0 CHECK (min_attackers >= 0),
    -- event 'chapter' (and only it): a Saga's chapter ability (rule 714.2), subject 'self'. It
    -- triggers when lore counters on the Saga go from fewer than this number to at least it. A
    -- Saga enters with a lore counter, gets another as its controller's precombat main phase
    -- begins, and is sacrificed once it has at least its final chapter's number of them and none
    -- of its chapter abilities is waiting or on the stack (rules 714.3-714.4).
    chapter INTEGER NOT NULL DEFAULT 0 CHECK (chapter >= 0),
    -- Lane Q, event 'draws' only: 1 skips the first card a player draws in their own draw step
    -- ("whenever an opponent draws a card except the first one they draw in each of their draw steps").
    except_first_draw_step INTEGER NOT NULL DEFAULT 0 CHECK (except_first_draw_step IN (0, 1)),
    -- Lane R: 1, the ability works only while its card is in its owner's graveyard (event enters,
    -- subject 'another'; Sword of the Meek). Its owner controls it.
    from_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (from_graveyard IN (0, 1)),
    -- Lane R: only if the source permanent's X (its spell's) is at least this: "if it was kicked" for
    -- kicker {X} where X can't be 0 (min_source_x 1). Its targets' 'mv<=x' is that X.
    min_source_x INTEGER NOT NULL DEFAULT 0 CHECK (min_source_x >= 0),
    -- Lane T: 1, "if it was kicked": a card's own cast trigger (the spell was kicked) or its own
    -- enters trigger (the permanent's spell was kicked; offspring, Sowing Mycospawn).
    if_kicked INTEGER NOT NULL DEFAULT 0 CHECK (if_kicked IN (0, 1)),
    -- Lane U: 1, "if you cast it": a permanent's own enters trigger, only when it entered as a spell
    -- that was cast (not put onto the battlefield, and not a copy; Lutri).
    if_cast INTEGER NOT NULL DEFAULT 0 CHECK (if_cast IN (0, 1)),
    -- Lane V: 1, "Do this only once each turn": the permanent's ability triggers at most once each
    -- turn (The Sensational She-Hulk; declining its "you may" still uses that turn's once).
    once_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_each_turn IN (0, 1)),
    -- Lane X: 0, or a key N: the permanent has this ability only once its own gain_ability instruction with
    -- amount N has resolved (harness: "Once harnessed, its ∞ ability is active").
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),
    -- Lane Y: 1, a step_begins trigger only when the player whose step it is controls fewer creatures than
    -- their opponent (who can be targeted; Oath of Druids). oath_reveal checks it again as it resolves.
    if_fewer_creatures INTEGER NOT NULL DEFAULT 0 CHECK (if_fewer_creatures IN (0, 1)),
    -- Lane Y: 1, an intervening "if there are four or more card types among cards in your graveyard"; each of
    -- its effect rows checks it again with condition 'delirium'.
    if_delirium INTEGER NOT NULL DEFAULT 0 CHECK (if_delirium IN (0, 1)),
    -- Lane Y (becomes_target): at most this many times each turn for each permanent that becomes a target (0: no
    -- limit). "Creatures you control have 'Whenever this creature becomes the target ... only twice each turn'".
    object_times_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (object_times_each_turn >= 0),
    -- Lane Y: 1, an enters trigger of the permanent's own "from anywhere other than a graveyard or exile, if it's on
    -- the battlefield and you control 9 or fewer creatures" with its name.
    sticker_goblin INTEGER NOT NULL DEFAULT 0 CHECK (sticker_goblin IN (0, 1)),
    -- Lane Y: 1, an intervening "if you gained life this turn" (which can't stop being true that turn).
    -- Lane Y: 1, an intervening "if you've cast a noncreature spell this turn".
    if_cast_noncreature INTEGER NOT NULL DEFAULT 0 CHECK (if_cast_noncreature IN (0, 1)),
    if_gained_life INTEGER NOT NULL DEFAULT 0 CHECK (if_gained_life IN (0, 1)),
    -- MTGO cube: "Equipped creature has '...'": the equipped creature's ability: its controller is "you" and it is 'self'
    equipped_has INTEGER NOT NULL DEFAULT 0 CHECK (equipped_has IN (0, 1)),
    -- MTGO cube: 1, an intervening "if a card left your graveyard this turn" (which stays true that turn).
    if_card_left_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (if_card_left_graveyard IN (0, 1)),
    -- MTGO cube, becomes_target: 1, only "the target of a spell", not of an ability.
    by_spell INTEGER NOT NULL DEFAULT 0 CHECK (by_spell IN (0, 1)),
    -- MTGO cube: N, an intervening "if you've drawn N or more cards this turn" (its rows repeat it with condition
    -- 'cards_drawn_at_least'). An if_controls_filter with 'another' leaves out the permanent that entered.
    if_cards_drawn INTEGER NOT NULL DEFAULT 0 CHECK (if_cards_drawn >= 0),
    -- Lane Y: 1, "whenever this creature attacks for the first time each turn" (attacks, subject 'self').
    first_attack_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (first_attack_each_turn IN (0, 1)),
    -- deals_combat_damage: 1, "deals combat damage to a player or planeswalker" (0: only to a player).
    or_planeswalker INTEGER NOT NULL DEFAULT 0 CHECK (or_planeswalker IN (0, 1)),
    PRIMARY KEY (card_id, ability_index)
);

-- Each ability is identified by (card_id, event, ability_index).
-- Its effect rows are executed in position order.
--   event : cast, enters, enters_tapped, dies, upkeep, attacks, activated
--           other_creature_dies, other_creature_you_control_enters, land_you_control_enters
--   action: damage, draw, gain_life, destroy, exile (a chosen creature or permanent), adjust_stats, counter, search_library, add_mana
--   amount: how much (damage, cards, life); must be > 0 for those three
--           adjust_stats applies a signed amount to both stats until cleanup
--   target: chosen by the player -> any (player or creature), creature, player, spell
--           worked out by the game -> you, opponent, each_creature, each_opponent
--   search_library: the controller searches their library, chooses zero or one matching card,
--   and shuffles. With no search_type or search_filter any card matches. With target
--   'target_controller' the controller of the previous instruction's target searches instead
--   ("Its controller may search their library"), decides an optional search, and controls a
--   permanent it puts onto the battlefield.
--   search_type: a required card type.
--   search_supertype and search_subtype: additional filters when supplied. search_subtype
--   may list alternatives separated by '|' ('Mountain|Plains').
--   search_filter: further restrictions using the target_filter terms below (no controller or
--   tapped terms), e.g. 'instant mv<=2|sorcery mv<=2'.
--   search_destination: hand by default, battlefield, graveyard (Entomb), exile, or library_top
--   ("then shuffle and put that card on top"). A battlefield search must find only permanents.
--   With exile, then_play may follow: "exile them ... you may cast those cards" (lane P).
--   optional = 1: "you may". The controller chooses, as the instruction resolves, whether to do
--   it (a declined search doesn't shuffle). Not asked when its target has become illegal.
--   search_enters_tapped: 1 to enter tapped, 0 or NULL to enter untapped
--   amount: 0 finds one card; N (2 or more) is "search for up to N cards" and -1 "search for any
--   number of cards": the searcher picks them one at a time and they move together (never to
--   library_top).
--   graveyard actions use explicit graveyard targets. Battlefield returns use
--   amount 0 (untapped) or 1 (tapped). Mill uses a player recipient and a count.
--   grant_temporary_cast uses a graveyard or exile card target. A NULL
--   cast_permission_cost uses the printed cost. Empty text permits a zero cost.
--   cast_permission_exile: 1 exiles the spell instead of putting it anywhere as it leaves the stack
--   (flashback, itself an alternative cost); 2 only instead of putting it into a graveyard ("you may
--   cast it. If it would be put into your graveyard, exile it instead"), and alternative costs work.
--   add_mana adds `mana` (e.g. '{B}{B}{B}') to the controller's pool: target 'you', amount 0.
--   `mana` may list alternatives separated by '|'; the controller picks one as it resolves.
--   discard_random: the player discards `amount` cards at random.
--   discard: the player discards `amount` (or X) cards of their choice; all of them if fewer.
--   discard_chosen: the player (target 'player' or 'opponent') reveals their hand and the
--   controller chooses `amount` cards from it, which that player discards. look_filter limits
--   which cards may be chosen ('nonland'); fewer are chosen only if fewer qualify. With
--   optional 1 it is "you may choose": up to `amount`, and an if_you_did instruction after it
--   happens only if a card was chosen.
--   exile_return_transformed (target 'self', amount 0, or 1 for "under your control", a transforming card's front): exile this
--   permanent, then return it to the battlefield transformed under its owner's control (a new
--   object; a planeswalker back face gets its printed loyalty). Nothing happens if it has left
--   or changed face since the ability was put on the stack.
--   create_token_copy (a chosen creature or permanent target, amount 0): its controller creates a
--   token that is a copy of the target as it is now (rule 707.2); then_gains is part of the copy
--   ("except it has haste"), and then_delayed follows the token.
--   create_emblem (target 'you', a planeswalker's loyalty ability): its controller gets an emblem
--   with the granted card_triggers row whose ability_index is `amount`; it lasts the game.
--   no_maximum_hand_size (target 'you', amount 0, a planeswalker's loyalty ability): an emblem
--   with "You have no maximum hand size."
--   sorceries_as_flash (target 'you', amount 0, until_your_next_turn 1): until its controller's
--   next turn, they may cast sorcery spells as though they had flash.
--   sacrifice_unchosen (a player recipient, amount 0): the player chooses one nonland permanent
--   for each card type in choice_filter ('artifact|creature|enchantment|planeswalker'), each for
--   a different one and as many as they can, then sacrifices their other nonland permanents.
--   transform: this double-faced permanent turns to its other face (target 'self', amount 0;
--   rule 701.28). Nothing happens if it has transformed since the ability was put on the stack.
--   look_hand: the controller looks at the player's hand (amount 0).
--   amount_from 'discarded' (draw, amount 0): as many cards as this ability's earlier discard or
--   discard_chosen instructions discarded ("discard up to two cards, then draw that many").
--   discard_chosen with target 'you' and optional 1: "discard up to `amount` cards" of your choice.
--   exile_graveyard_random (target 'you'): exile `amount` cards at random from your graveyard,
--   together; then_play may follow.
--   exile_library_top: the player (one player recipient) exiles the top `amount` cards of their
--   library, face up and together; with then_play the controller may play them (see then_play).
--   exile_chosen: as discard_chosen, but the chosen cards are exiled.
--   look_library_top: the controller looks at the top card of the player's library (amount 0).
--   look_random_hand: the controller looks at a card at random from the player's hand (amount 0).
--   link (rule 610.3, on exile of a chosen permanent or exile_chosen in a permanent's ability):
--   'until_source_leaves' returns the cards as soon as that permanent leaves the battlefield,
--   and exiles nothing if it has already left; 'exiled_with_source' marks "the exiled card" for a
--   later return_linked instruction (target 'none', amount 0). A permanent returns to the
--   battlefield under its owner's control; a card from a hand goes back to that hand.
--   reflexive_trigger (target 'none', amount N): "When you do, ...": as it resolves, the rows
--   with event 'reflexive' and ability_index N trigger (rule 603.12) and choose their targets as
--   they go on the stack. Its condition, if any, is the reflexive ability's intervening "if"
--   (the 'reflexive' rows check it again). Lane P: after a sacrifice of the same ability (which,
--   optional or not, counts as done for if_you_did only if something was sacrificed), the
--   reflexive rows see the one sacrificed creature as it last existed: amount_from 'event_amount'
--   (damage, draw or gain_life, amount 0) is its power, and condition 'sacrificed_matches' with
--   condition_filter checks it ("If the sacrificed creature was a Hamster": 'Hamster').
--   schedule (target 'none', amount 0): the rows with event 'delayed' and the same ability_index
--   trigger at the beginning of the next `delay_step` ('end', the default, 'upkeep', or
--   'your_next_main': the controller's next main phase); they choose no targets ("Draw a card at
--   the beginning of the next turn's upkeep"). With amount_from 'target_mana_value' it fixes the
--   first target's mana value as X for the delayed rows' amount_x ("add {C} equal to that
--   spell's mana value"; add_mana with amount_x adds its mana X times).
--   exile_self: the instant or sorcery is exiled as it finishes resolving.
--   shuffle_hand_graveyard (players, amount 0): each shuffles their hand and graveyard into their
--   library. exile_hand (players, amount 0): each exiles their hand face down; with link
--   'exiled_with_source' a later return_linked puts the cards back into their owners' hands.
--   extra_turn (one player, amount 0): that player takes an extra turn after this one.
--   grant_trigger (target 'none'): `amount` names a card_triggers row with granted = 1; the
--   controller has that ability until end of turn.
--   remove_counter_or_sacrifice (target 'none', amount 1, counter_kind): fading. Remove a counter
--   of that kind from this permanent; if you can't, sacrifice it.
--   each_permanent (destroy, exile, return_to_hand): every permanent matching target_filter, or
--   every permanent with no filter. Its filter may say 'mv<=x' on a spell with X.
--   put_from_hand: the player may put up to `amount` cards matching choice_filter from their
--   hand onto the battlefield. With 'each_player' both choose (active player first) and the
--   cards enter at the same time.
--   sacrifice: the player sacrifices `amount` permanents matching choice_filter of their choice
--   ("each opponent sacrifices a creature"); all of them if fewer. choice_filter may say 'another'
--   (not the ability's source). With optional 1, a following if_you_did instruction happens only if
--   something was sacrificed (so too for an optional discard).
--   untap_chosen: target 'you'; you untap up to `amount` permanents you control matching
--   choice_filter ("untap up to three lands").
--   tap_chosen_for_damage (MTGO cube; a creature's own attacks trigger, target 'you', amount 0): you may tap any
--   number X of untapped permanents you control matching choice_filter; the creature gets +X/+0 until end of turn
--   and deals X damage to the player or planeswalker it's attacking.
--   return_top_graveyard_creature: target 'you', amount 0. The top creature card of your
--   graveyard goes onto the battlefield.
--   then_gains (a keyword) and then_until_end_of_turn: each card put onto the battlefield by
--   this instruction gains it ("That creature gains haste [until end of turn]").
--   then_delayed = 1: for each card this instruction puts onto the battlefield or exiles, the
--   rows with event 'delayed' and the same ability_index trigger at the beginning of the next
--   end step. Their actions (target 'none', amount 0) are about that object: sacrifice_it and
--   exile_it after a move onto the battlefield, return_it (to the battlefield under its
--   owner's control) after an exile.
--   amount_from 'target_mana_value' (lose_life, amount 0): the amount is the mana value of the
--   first target ("You lose life equal to that card's mana value").
--   amount_from 'half_library' (draw, target 'you', amount 0): half the number of cards in your
--   library as it resolves, rounded up.
--   amount_from 'event_amount' (damage, amount 0, in a deals_combat_damage trigger): the combat
--   damage the event dealt ("it deals that much damage to ...").
--   amount_from 'target_power' (gain_life, amount 0): the first target's power as the spell or
--   ability began to resolve, the first target being a creature ("gains life equal to its power").
--   target 'event_object' ("that creature"): the permanent a triggered ability's event was about
--   (enters, attacks, attacks_alone, deals_combat_damage), with adjust_stats, apply_continuous
--   or put_counters.
--   into_library: the target goes into its owner's library, `amount`th from the top (2: "second
--   from the top").
--   top_to_hand (target 'you'): the top `amount` cards of your library go into your hand,
--   revealed. A later amount_from 'moved_mana_value' (lose_life or gain_life, amount 0) is their
--   total mana value.
--   discard_hand: the player discards their hand (amount 0). Target 'each_player' (only allowed
--   here) discards every hand at once.
--   Library looks (target 'you'; amount = how many of the top cards, or amount_x):
--     scry: each goes on top or on the bottom, in any order.
--     surveil: each goes on top, in any order, or into the graveyard.
--     look_arrange: all go back on top in any order. look_shuffle = 1: "You may shuffle."
--     look_take: look_take of them go to hand (fewer only if fewer qualify), the rest on the
--     bottom. look_filter limits which may go to hand (target_filter terms), look_optional = 1
--     makes it "you may" / "up to", and look_rest is 'bottom' (any order, the default),
--     'bottom_random', or 'graveyard' ("Put the rest into your graveyard").
--   A library look's amount may be amount_from 'count' (amount 0, with count_filter): "the top X
--   cards, where X is the number of lands you control".
--   hand_to_library_top (target 'you', amount N): the player puts N cards from their hand on top
--   of their library in any order (all of them if fewer; no choice with one card in hand).
--   source_to_library_top: puts the activated ability's source on top of its owner's library.
--   counter: counters the target spell. unless_pays ('{3}') lets the spell's controller pay
--   that much as it resolves to keep the spell (they may activate mana abilities first).
--   spell_destination ('library_top', 'hand' or 'exile') is where a spell countered this way
--   goes instead of its owner's graveyard; an uncounterable spell stays where it is.
--   unless_pays_life (3) is the same with life; a player with less life than that can't pay.
--   Target 'self' is the permanent whose ability it is (adjust_stats, apply_continuous,
--   put_counters, double_counters); it does nothing once that object has left the battlefield.
--   Target 'target_controller' is the controller of the previous instruction's chosen target as
--   it was chosen ("Counter target spell. Its controller draws a card.").
--   target_optional: "up to N targets" is N rows that may each be left unchosen. Rows with the same
--   target_group share one word "target" and must name different objects. A spell or ability
--   that chose no targets still resolves.
--   create_token: token_tapped, and token_attacking (which needs token_tapped) for tokens that
--   enter tapped and attacking; they attack only in a combat their controller is attacking in.
--   remove_counters removes up to `amount` counters of `counter_kind`. A stun counter is removed
--   instead of the permanent untapping (rule 122.1d).
--   put_counters puts `amount` counters of `counter_kind` ('+1/+1', '-1/-1' or a lowercase name)
--   on a creature, permanent, 'self' or 'each_creature' (with target_filter, "each creature you
--   control"). double_counters (amount 0) gives each as many more of that kind as it has.
--   Target 'targeting_object' is for a becomes_target trigger (ward): it counters the spell or
--   ability that targeted the trigger's source. A countered ability is removed from the stack.
--   return_to_hand: the target spell, creature or permanent goes to its owner's hand (amount 0).
--   untap_source: untaps the activated ability's source (target 'none').
--   cant_block / cant_be_blocked (amount 0): until end of turn, the recipient creature ('creature',
--   'self') can't block or can't be blocked; with a player recipient, every creature that player
--   controls this turn, including ones that arrive later ("creatures target player controls can't
--   block this turn"); cant_block with 'each_player' is "creatures can't block this turn". These
--   aren't abilities, so losing abilities doesn't end them.
--   amount_x = 1: the amount is the spell's X (amount 0).
--   condition: 'threshold' / 'no_threshold' -- the instruction applies only if its controller
--   has (or doesn't have) seven or more cards in their graveyard as it resolves.
--   target_filter: further restricts a chosen creature, permanent, spell, graveyard or exile
--   target. Alternatives are separated by '|' and match when any one does; the terms of an
--   alternative are separated by single spaces and must all hold. Terms: a card type (creature,
--   artifact, enchantment, land, instant, sorcery), a supertype (basic, legendary, snow), a color
--   (white ... green), any of those prefixed with 'non', a bound such as mv<=3, power>=4,
--   toughness<=2 or power+toughness<=5 (power and toughness bounds fail for noncreatures),
--   you_control / opponent_controls, and tapped / untapped (permanents only). Examples:
--   'nonbasic land', 'artifact|enchantment|creature power>=4'.
--   apply_continuous uses a battlefield recipient. Supply a type, keyword, or
--   WUBRG color string as continuous_argument when the operation needs one.
--   condition 'revolt': only if a permanent left the battlefield under the controller's control
--   this turn. 'library_empty': only if the controller's library has no cards in it.
--   'nth_resolution' / 'not_nth_resolution' (an activated or triggered ability): only if this is
--   (or isn't) the condition_count-th time this ability of this object has resolved this turn,
--   counting this time ("If this is the second time this ability has resolved this turn").
--   win_game (target 'you', amount 0): the controller wins the game.
--   tap / untap (a chosen creature or permanent, amount 0): tap or untap it. tap_or_untap (optional
--   1): "you may tap or untap target creature"; the target's tapped state switches, the only
--   choice that changes anything.
--   Target 'previous_target' ("it") also works with destroy and double_counters, and may have a
--   target_filter that "it" must still match as the instruction resolves ("destroy it if its mana
--   value is 4 or less"). each_permanent may also be dealt damage.
--   remove_counters with counter_kind 'any' (target 'self', amount 1, optional 1): "you may remove a
--   counter from it". Its controller is asked about each kind of counter on it in turn; the first
--   yes removes one of that kind, and a later if_you_did instruction happens only then. A 'discard'
--   with optional 1 likewise counts as done only if a card was discarded.
--   explore (target 'creature', amount 0; rule 701.44): the creature's controller reveals the top
--   card of their library. A land goes to their hand; otherwise the creature gets a +1/+1 counter
--   and they may put the card into their graveyard (asked as a one-card surveil).
--   fight (target 'creature', amount 0, a creature's own ability; rule 701.14): this creature and
--   the target each deal damage equal to their power to the other. Neither deals damage if
--   either has left the battlefield or isn't a creature.
--   amount_from 'colors_spent' (converge, amount 0): the number of colors of mana spent to cast
--   the spell, for an instant's or sorcery's own damage, draw, gain_life or lose_life.
--   condition 'target_mv_at_most_colors_spent' (converge): only if the chosen creature or
--   permanent's mana value is at most the number of colors of mana spent to cast the spell.
--   WUBRG color string as continuous_argument when the operation needs one. add_subtype and
--   set_subtypes take subtypes separated by spaces: add_subtype adds them ("becomes a 4/4
--   Elemental creature" with add_type 'Creature'), set_subtypes replaces every subtype ("becomes
--   a Kithkin Spirit"; only for permanents whose subtypes are all creature types).
--   grant_protection takes 'everything', 'colorless', color letters, 'chosen_color',
--   'chosen_color_or_colorless' or 'opponents' ("protection from each of your opponents"), or
--   (lane U) 'instants' ("protection from instants": instant spells).
--   Keyword 'unblockable' is "can't be blocked" ("It can't be blocked this turn").
--   Target 'ability' (counter only): "target activated or triggered ability" on the stack.
--   Target 'countered_source' (apply_continuous, after a counter of target 'ability' in the same
--   ability): "that permanent", the countered ability's source, if it is still on the
--   battlefield and matches target_filter ("If an ability of an artifact, creature, or
--   planeswalker is countered this way, that permanent loses all abilities").
--   condition 'source_matches' with condition_filter: only if the ability's source permanent,
--   as it is now, matches ("If this creature is a Spirit", 'Spirit').
--   divided = 1 (damage to 'creature', 'permanent' or 'any', a fixed amount or amount_x; a spell's
--   or trigger's only divided row, with no condition, option, group or mode): "N damage divided as
--   you choose among any number of target ..." (rule 601.2d). The targets and each one's share (at
--   least 1, all of it in total) are chosen with the spell or trigger: cost_choice::division or
--   trigger_action::division. With no division there is one target, which may be left unchosen.
--   An illegal target's share isn't dealt.
--   copy_spell (an instant's or sorcery's own row, or a row of its own "when you cast this spell"
--   trigger; target 'you' or 'target_controller'): copy the spell `amount` times, or with
--   amount_from 'storm' once for each spell cast before it this turn, or 'replicate' once for
--   each time its replicate cost was paid (amount 0). A trigger copies the spell as it last
--   existed, even after it has left the stack. The copy's controller may keep or change its
--   targets (rule 707.10c). optional = 1 makes it "may copy", asked of the copy's controller;
--   unless_pays ('{R}{R}') is a cost they may pay first, and only if they do may they copy. The
--   storm keyword and a replicate cost option add their trigger by themselves. A permanent card's
--   own cast trigger may copy it too (amount 1 or more): the copy becomes a token as it resolves
--   (rule 608.3f), which is not "created". Lane U: target 'spell' (a permanent's triggered ability,
--   amount 1): "copy target instant or sorcery spell you control" (Lutri, with target_filter
--   'instant you_control|sorcery you_control'); the copy is its controller's, who may choose new
--   targets. If the target is gone or illegal, nothing is copied.
--   mode on 'triggered' or 'activated' rows: a modal triggered or activated ability ("choose one
--   —", with a card_ability_modes row); see card_ability_modes.
--   condition 'if_you_didnt': the opposite of 'if_you_did' ("If you don't, ...").
--   cast_exiled (target 'you', amount 0, optional 1, after the ability's exile_library_top of one
--   card of yours): "You may cast that card", now, as the ability resolves (rule 608.2g). The
--   player is asked with an optional choice that names the card (cast_object_id): they decline,
--   or cast it (permitted_cast_action; cast_during_resolution) paying its costs, for which they
--   may activate mana abilities. A land can't be cast. Sets if_you_did / if_you_didnt.
--   change_control (a chosen 'creature' or 'permanent', amount 0): "gain control of target
--   artifact", for as long as it stays on the battlefield. With target 'event_targets' in a
--   trigger with targets_permanent: "gain control of those permanents".
--   Lane P: exchange_control is exactly two rows of one ability (and mode), each with a chosen
--   'creature' or 'permanent' target, amount 0, no option or condition: their controllers
--   exchange control of the two (rule 701.12b). Nothing happens if either target is illegal as
--   it resolves or both have the same controller.
--   Lane P: continuous_operation 'set_creature_types' (continuous_argument: creature types
--   separated by spaces) replaces the permanent's creature types and keeps its artifact,
--   enchantment and land types (and a planeswalker card's own subtypes): "becomes a green Elk
--   creature" makes a Food a Food Elk. Target 'previous_target' also works with untap.
--   Lane P: target filter terms 'colored' ("one or more colors") and 'colorless', and keyword
--   terms (flying, haste, trample, vigilance, deathtouch, lifelink, reach, menace,
--   indestructible, hexproof, first_strike, double_strike; a permanent's current keywords):
--   'creature trample|creature haste'.
--   Lane P: emblem_grant_keyword (a planeswalker's loyalty ability, target 'you', amount 0,
--   target_filter one card type and nothing else, continuous_operation 'grant_keyword'): an
--   emblem with "Lands you control have indestructible", a lasting effect on every permanent of
--   that type its controller controls, now and later.
--   attach with target 'created_token' in a triggered ability, after its create_token: "attach
--   this Equipment to it" (optional 1: "you may"; not asked if no token was created).
--   amount_from 'event_amount' (damage or lose_life, amount 0) in a cast trigger is the spell's
--   mana value; in a gains_life trigger, the life gained.
--   top_to_bottom (one player, amount 0): that player's top library card is put on the bottom;
--   with target 'target_controller' and optional 1 the ability's controller decides.
--   exile_library / shuffle_hand_into_library (one player, amount 0): exile all cards from that
--   player's library / that player shuffles their hand into their library.
--   graveyard_retrace (a planeswalker's row, target 'you', amount 0): an emblem with "Instant and
--   sorcery cards in your graveyard have retrace": graveyard_cast_action with a land card among
--   cost_choice::discard_ids, for the card's mana cost.
--   separate_piles (target 'player', amount 0): you separate all permanents that player controls
--   into two piles (a permanent choice of the first pile, purpose 'pile'); that player then
--   sacrifices all permanents in the pile of their choice (an optional choice: yes is the first).
--   gain_level (target 'none', amount N): see card_activated_abilities.level_up.
--   Stage 7 part 4 (mana rocks and artifact abilities):
--   flip_coin (target 'you', amount 0): the controller flips a coin with the game's seeded
--   generator. Later rows of the ability with condition 'lost_flip' or 'won_flip' read it.
--   pay_mana (target 'you', amount 0, mana '{4}'): "you may pay {4}". The controller pays from
--   their mana pool or declines (a mana payment decision; mana abilities may be activated first).
--   Rows with condition 'if_you_did' follow a payment.
--   remove_counters_for_mana (target 'self', counter_kind, mana options): remove every counter of
--   that kind from the source and add one of the mana options for each one removed, chosen one
--   at a time ("Add one mana of any color for each charge counter removed this way").
--   player_protection (target 'you', until_your_next_turn 1): "you gain protection from everything
--   until your next turn": the controller can't be targeted and all damage to them is prevented.
--   amount_from 'source_counters' (draw, lose_life, gain_life; with counter_kind, amount 0): one
--   for each counter of that kind on the source, as it last existed if it has left.
--   Target 'attached' (an Equipment's adjust_stats, apply_continuous or put_counters): "equipped
--   creature", what the source is attached to as the row resolves (as it left, if it has).
--   condition 'no_target_chosen' (a row without a target, in an ability whose targets are all
--   target_optional): only if no target was chosen. "Choose one - draw two cards; or target
--   creature gets -5/-5" is an "up to one target" row and a no_target_chosen row.
--   targets_x = 1 (tap or untap, in an activated ability with {X} in its cost): "untap X target
--   lands": the row has X targets, all different.
--   Lane U: targets_x = 1 with target_optional = 1 on a damage or destroy row of a spell with {X},
--   or of a triggered ability of a permanent with X ({X} in its cost, multikicker or squad): "each of
--   up to X targets", X different targets each of which may be left unchosen. Damage is dealt to
--   them at once, the amount fixed or amount_from 'source_power' ("damage equal to his power").
--   A permanent's triggered abilities read its X: amount_x on create_token_copy (target 'self') is
--   "create that many tokens that are copies of it" (squad).
--   exile_chosen with target 'you' and optional = 1: "you may exile a card from your hand"
--   (imprint, with link 'exiled_with_source' and a mana ability with variable 'imprinted_colors').
--   become_monarch (target 'you', amount 0): the controller becomes the monarch (rule 724). The
--   monarch draws a card at the beginning of their end step, and a creature that deals combat
--   damage to the monarch makes its controller the monarch; both are triggers of the game's own.
--   condition 'monarch': only if the controller is the monarch as it resolves.
--   link 'until_opponent_monarch' (exile of a chosen permanent): "until an opponent becomes the
--   monarch". The card returns to the battlefield under its owner's control when an opponent of
--   the ability's controller becomes the monarch; the source leaving changes nothing.
--   create_linked_token (target 'none', amount 0, token_card_id; a permanent's triggered ability):
--   "the exiled card's owner creates an X/X token, where X is the mana value of the exiled card",
--   for the cards another ability of the permanent exiled with link 'exiled_with_source' that are
--   still in exile. Each owner gets one token (X is the total for several cards), and the link ends.
--   exile_return (a chosen creature or permanent, amount 0): "exile it, then return that card to
--   the battlefield under its owner's control" (a new object; a token doesn't return).
--   condition 'it_returned_to_you' (a 'delayed' row after return_it): only if the card return_it
--   returned is on the battlefield under the controller's control ("If it entered under your
--   control, put a +1/+1 counter on this creature").
--   grant_trigger may be a spell's own instruction ("Whenever ... this turn, ..."), and with
--   target 'previous_target' the granted ability sees only events about that permanent ("Whenever
--   that creature attacks ... this turn").
--   amount_from 'recipient_hand' (damage to a player, amount 0): the number of cards in that
--   player's hand as it resolves.
--   condition 'not_escaped' (a triggered ability of a card with escape): only if the source
--   permanent, still on the battlefield, didn't escape ("sacrifice it unless it escaped").
--   shuffle_it_into_library (target 'none', amount 0; the card's own "put into a graveyard"
--   trigger): its owner shuffles that card into their library. A card that has left the graveyard
--   since stays where it is, but the library is still shuffled (rule 701.24c).
--   return_it_from_graveyard (same triggers; target 'none'): return that card to the battlefield
--   under its owner's control, with `amount` counters of counter_kind if both are given. The
--   persist keyword adds its trigger by itself.
--   owner_shuffles_graveyard (target 'none', amount 0; a triggered ability): the source card's owner
--   shuffles their graveyard into their library ("its owner shuffles their graveyard into their
--   library").
--   amount_from 'discarded_nonland' (create_token, amount 0): one for each nonland card this
--   ability's earlier discard instructions discarded.
--   amount_from 'discarded_card_types' (lane W; create_token or put_counters, amount 0): one for each
--   card type among the cards this ability's earlier discard instructions discarded.
--   play_from_graveyard (target 'you', amount 0): until end of turn, you may play lands and cast
--   spells from your graveyard, paying their costs as usual.
--   exile_instead_of_graveyard (target 'you', amount 0): this turn, a card that would be put into
--   your graveyard from anywhere is exiled instead.
--   Lane O:
--   event_object_damage (one chosen target: any, creature, player or permanent; amount 0; a trigger
--   about a permanent: enters, attacks, attacks_alone or deals_combat_damage): "that creature deals
--   damage equal to its power to any target". The event's object deals it (its deathtouch and
--   lifelink count); one that has left the battlefield deals its last known power, as the ability.
--   vote_exile (target 'none', amount 0, choice_filter 'nonland'): will of the council. Starting with
--   the controller, each player votes for a permanent matching choice_filter that the controller
--   doesn't control (a permanent_choice of purpose 'vote'; it doesn't target). Each permanent with the
--   most votes or tied for most is exiled, together.
--   look_rest 'mill' (look_take): "mill N cards, then you may put a <look_filter> card from among them
--   into your hand". Every card looked at is milled, together; the ones chosen for hand then go there
--   from the graveyard if they are still there. Its amount may be amount_from 'event_amount' in a
--   deals_combat_damage trigger ("mill that many cards").
--   Auras (docs/aura-design.md):
--   enchant (an Aura's one 'cast' row, amount 0; every Aura has exactly one): "Enchant creature"
--   (target 'creature', with an optional target_filter such as 'you_control') or "Enchant creature
--   card in a graveyard" (target 'graveyard_creature'). The Aura spell targets it (rule 303.4a),
--   doesn't resolve if the target is illegal by then, and enters attached to it. An Aura that
--   enchants nothing it legally can is put into its owner's graveyard (rule 704.5m). An Aura's
--   only 'cast' row is this one; its static abilities use affects 'attached'.
--   return_and_attach (an enchantment's own enters trigger, amount 0): Animate Dead (target 'none',
--   on an Aura with "enchant creature card in a graveyard": the card it enchants) or Necromancy
--   (target 'graveyard_creature', on a non-Aura that becomes an Aura). If the source is still on
--   the battlefield, the card returns under the controller's control and the source enchants it.
--   sacrifice_returned (target 'none', amount 0; the card's own leaves_battlefield trigger, with a
--   return_and_attach): "that creature's controller sacrifices it".
--   create_token_attach (an Equipment's enters instruction, target 'you', amount 1,
--   token_card_id): "For Mirrodin!" and living weapon: create the token, then attach this to it.
--   Lane Q (classic spells and creatures):
--   endure (target 'self', amount N, token_card_id of a white Spirit; a permanent's ability; rule
--   701.63): "it endures N". While the permanent is on the battlefield its controller is asked
--   (an optional choice) whether to put N +1/+1 counters on it; otherwise, or on no, they create
--   the token as an N/N.
--   amass (target 'you', amount N, token_card_id of the 0/0 Army token; rule 701.47): if the
--   controller controls no Army creature they create the token; then they choose an Army creature
--   they control (a permanent choice of purpose 'counters' when there are several) and put N
--   +1/+1 counters on it. It becomes the token's other creature types too if it isn't already.
--   amount_from 'count' on a draw or a discard (target 'you', amount 0): "draw X cards, then
--   discard X cards, where X is the number of attacking creatures" (connive, with count_filter).
--   amount_from 'discarded_nonland' on put_counters (amount 0): "put a +1/+1 counter on that
--   creature for each nonland card discarded this way" (connive), after a discard of the ability.
--   then_delayed on create_token: the 'delayed' sacrifice_it rows follow each token it created
--   (mobilize: "Sacrifice them at the beginning of the next end step").
--   amount_from 'over_fewest' (Balance; a sacrifice with a choice_filter, or a discard of any cards, for
--   'each_player', amount 0): each player's amount is how many more matching permanents they
--   control (cards in hand, for the discard) than the player with the fewest.
--   amount_from 'devotion' (a library look, amount 0, count_filter one color such as 'blue'): the
--   controller's devotion to that color (rule 700.5). look_rest 'keep_top' (look_take): the chosen
--   cards stay on top of the library and the rest go on the bottom in a random order. condition
--   'looked_at_library' (after a library look of the same ability): the look was for at least as many
--   cards as the controller's library now has ("If X is greater than or equal to ...").
--   spell_to_library (target 'spell', amount 0): "its owner puts it on their choice of the top or
--   bottom of their library" (Subtlety). The owner is asked (an optional choice: yes is the top).
--   sacrifice_put_unless_pays (target 'you', amount N >= 0; after a put_from_hand of one card for
--   'you' in the same ability): "sacrifice it unless you pay its mana cost reduced by {N}" (Flash). The
--   controller is asked to pay (a mana payment) while the card is still on the battlefield.
-- Lane R (Equipment and attachments):
--   attach_to_source (amount 0): "If it's an Equipment, attach it to this creature": target
--   'previous_target' (the artifact an earlier row gained control of; Thieving Skydiver) or 'none'
--   (the card an earlier put_from_hand of one card in the same ability put onto the battlefield; The
--   Invincible Iron Man). Only onto the source, still a creature; not optional.
--   return_self_attach (target 'none', amount 0; an Equipment card's from_graveyard trigger): its
--   card goes from its owner's graveyard to the battlefield, then is attached to the creature that
--   entered if that is still a creature (Sword of the Meek). May be optional.
--   gain_ability (target 'self', amount N > 0): the permanent has its activated and mana abilities
--   whose `gained` is N from now on (Urza's Saga). A new object starts without them.
--   unattach (target 'none', amount 0; a reconfigure card's activated ability): the source becomes
--   unattached. Its row in card_activated_abilities has condition 'attached'.
--   destroy and exile may target 'event_object' in a deals_combat_damage_to_creature trigger: the
--   creature dealt the damage (Kaldra Compleat).
--   apply_continuous 'adjust_stats_per_count' (continuous_power/toughness per count) counts the
--   permanents matching count_filter, "you" being the affected permanent's controller (Iron Man
--   Armor: "This creature gets +1/+1 for each artifact you control").
--   A filter term 'cost={1}' is an exact printed mana cost without X ('artifact cost={0}|artifact
--   cost={1}': "with mana cost {0} or {1}"; no mana cost counts as {0}).
--   A permanent's own enters trigger with min_source_x may target with 'mv<=x' (creature or
--   permanent): X is the permanent's (its spell's kicker {X}).
-- Lane T (creatures with counters, triggers and small statics):
--   get_energy (target 'you', amount N > 0): "you get {E}{E}": energy counters on the controller
--   (rule 122.1g; Player::energy). pay_energy (target 'you', not optional or conditional: it is a
--   "may" by itself): amount N "you may pay {E}{E}{E}", asked only if the controller has N; amount 0
--   "you may pay any amount of {E}", one question for each {E} until the answer is no. Rows with
--   condition 'if_you_did' follow a payment of at least one {E}. amount_from 'energy_paid' (damage,
--   amount 0, after a pay_energy of any amount in the same ability): "deals that much damage".
--   target 'any' with target_filter 'another' (and no other term; lane T): "any other target", not
--   the ability's source.
--   no_life_gain (amount 0; target 'previous_target', 'player', 'target_opponent' or 'opponent'):
--   the player can't gain life for the rest of the game (Player::cant_gain_life); a 'previous_target'
--   that was a permanent does nothing ("If a player is dealt damage this way, ...").
--   monstrosity (target 'self', amount N > 0, an activated ability's only instruction): "Monstrosity
--   N" (rule 701.37): if the source isn't monstrous, N +1/+1 counters and it becomes monstrous,
--   which triggers 'becomes_monstrous'. amount_from 'plus_sacrificed' (damage of an activated ability
--   that sacrifices a permanent as a cost): the amount plus the sacrificed permanent's mana value.
--   condition 'another_target' (a chosen target or 'previous_target'): backup's "If that's another
--   creature": the target isn't the ability's source.
-- Lane X (one-off pieces):
--   damage_cant_be_prevented (target 'none', amount 0, no option or condition): "Damage can't be
--   prevented this turn": for the rest of the turn no damage is prevented, by shields, protection or
--   "prevent all damage" (Battle::damage_unpreventable_turn).
--   destroy_chosen_random (target 'each_opponent', amount 0, choice_filter): for each opponent, choose a
--   choice_filter permanent that player controls; one of them is destroyed at random (Chaos Defiler).
--   assigns_damage_by_toughness (target 'creature' or 'self', amount 0): it assigns combat damage equal to
--   its toughness rather than its power this turn (Plagon).
--   attacks_player_this_combat ('self', amount 0; a creature's own): it attacks the defending player (not a
--   planeswalker) this combat if able (Ursine Monstrosity).
--   grant_sacrifice_mana (target 'you', amount 0, mana, count_filter): until end of turn the permanents
--   you control matching count_filter as it resolves gain "Sacrifice this permanent: Add <mana>" (Rain of
--   Filth).
--   counter with target 'spell_or_ability': "Counter target spell, activated ability, or triggered
--   ability" (no target_filter, unless_pays or spell_destination).
--   amount_from 'event_counters' (a leaves_battlefield trigger's create_token, with counter_kind): one per
--   such counter its event object had; 'graveyard_card_types' (apply_continuous adjust_stats): once per
--   card type among cards in your graveyard.
--   Filter terms '+1/+1_counter' ("with a +1/+1 counter on it") and 'toughness>power'.
-- Lane Y (rules-heavy cards):
--   oath_reveal (target 'none', amount 0, optional 1; a trigger with if_fewer_creatures): the player whose
--   upkeep it is may reveal cards from the top of their library until a creature card; it goes onto the
--   battlefield and the others into their graveyard, together (Oath of Druids). That player is asked.
--   weld (two consecutive rows, amount 0: target 'permanent', then 'graveyard_card', each with a
--   target_filter): the card must be in the graveyard of the permanent's controller, who sacrifices the
--   permanent and returns the card to the battlefield at the same time (Goblin Welder).
--   keep_cards_exile_rest (target 'you', amount N): search your library and graveyard for N cards, exile
--   the rest and put the chosen ones on top in the order chosen, the first on top (Doomsday).
--   amount_from 'half_life' (lose_life, target 'you', amount 0): half your life, rounded up.
--   amount_from 'one_plus_sacrificed' (search_library, amount 0, condition 'if_you_did', after a sacrifice of
--   one permanent in the same ability): only cards with mana value 1 plus the sacrificed permanent's.
--   search_library with amount_from 'exiled_this_way': up to one card for each permanent the ability's earlier
--   exile exiled (none: no search); with it target 'opponent' may search (an overloaded spell).
--   incubate (target 'you', amount N, or amount_from 'exiled_this_way' after an exile of the same ability: one
--   for each permanent it exiled; token_card_id): create that transforming token (a card_faces row of kind
--   'transform') with N +1/+1 counters on it.
--   additional_combat (target 'none', amount 0; an attack trigger's): after this combat phase there is an
--   additional combat phase (no main phase between them).
--   cast_discarded (target 'you', amount 0, optional 1; after the ability's discard of one card by you): you
--   may cast that card now without paying its mana cost, as the ability resolves (as cast_exiled).
--   condition 'source_counters_at_least' (counter_kind, condition_count): this permanent has that many
--   counters of the kind, or had as it left the battlefield.
--   get_experience (target 'you', amount N): you get N experience counters; amount_from 'experience'
--   (create_token, target 'you', amount 0): one for each you have.
--   exile_own_graveyard (target 'you', amount N, optional 1): "you may exile N cards from your graveyard", offered
--   only with that many there; the player picks them one at a time. 'if_you_did' rows follow it.
--   grant_lasting_trigger (target 'previous_target', amount N): as grant_trigger, but the ability lasts as long as
--   that object exists. return_it_tapped (target 'none', amount 0; its granted trigger's effect): the card that died
--   or was exiled returns to the battlefield tapped under its owner's control. Together they are the end of
--   earthbend (Badgermole Cub).
--   roll_for_red_mana (target 'none', amount 0): roll a 20-sided die: 1-6 adds {R}{R}{R}{R}, 7-14 {R}{R}{R}{R}{R},
--   15-20 {R}{R}{R}{R}{R}{R}, if the trigger's sticker_goblin condition still holds.
--   MTGO cube: extra_land_play (target 'you', amount N): N more land plays this turn. exhume (target 'none'): each
--   player puts a creature card from their graveyard onto the battlefield. split_top_three (target 'none'): look at the
--   top three cards; one to hand, one on the bottom, one exiled, playable this turn. cast_from_own_graveyard (target
--   'none', count_filter: the card types it may have): you may cast such a spell from your graveyard as this resolves,
--   paying its costs. untap_put (target 'none'): untap what this ability's search put onto the battlefield. tap_stun
--   (targets_x, a reflexive ability): tap up to X target creatures and put a stun counter on each. Targets 'event_player'
--   (the player a trigger's event was about) and 'event_attackers' (the creatures attacking a player as a
--   player_attacks ability triggered). Filter terms like 'non-Human' leave out a subtype.
--   phase_out (a creature or permanent target, amount 0): it and what is attached to it phase out (rule 702.26)
--   until its controller's next untap step. Target 'spell_or_permanent' (return_to_hand): "target spell or nonland
--   permanent an opponent controls", with the filter for both.
--   exile_three_cast_one (target 'target_opponent', amount 0): they exile the top card of their library, a random card of
--   their graveyard and one of their hand; you may cast one spell from among them free (Crabomination).
--   exile_copyable (target 'none', amount N): shuffle your library, exile cards from the top until a nonland card, which
--   gains this card's from_exile ability N. cast_copy_of_this (target 'none', amount 0; that ability's): create a copy of
--   the exiled card; you may cast the copy (Q).
--   grist_mill (target 'none', amount 0; right after a create_token): mill a card; if it's an Insect, put a loyalty
--   counter on the source and repeat both rows. A 'delayed' return_it with counter_kind returns the card with one such
--   counter; it may follow a schedule in a granted "when it dies" trigger (Dr. McCoy). grant_trigger may have a chosen
--   'creature' target.
--   unearth (target 'none', amount 0; a stays_in_graveyard ability's effect, with then_gains 'haste' and then_delayed):
--   the card returns to the battlefield, and is exiled if it would leave it. graveyard_choice_to_hand (target 'none',
--   count_filter): you may return a matching card from your graveyard to your hand, chosen now. cast_or_take_searched
--   (target 'none', amount N, after a search into exile): if the spell was kicked (bargained), you may cast the card
--   found free if the spell's mana value is N or less; if it wasn't cast, it goes to your hand (Beseech the Mirror).
--   exile_until_nonland_cast (target 'none', amount 0): each player exiles cards from the top of their library until
--   they exile a nonland card; you may cast any number of those nonland cards without paying their mana costs, one
--   after another as the ability resolves (Etali).
--   poison_event_amount (target 'none', amount 0; a combat damage trigger's): your opponent gets that many poison
--   counters.
--   reveal_two_opponent_chooses (target 'none', amount 0): reveal the top two cards of your library; an opponent
--   chooses one, which goes to your hand, and the other is exiled with a silver counter on it (Karn, Scion of Urza).
--   silver_to_hand (target 'none', amount 0): put a card you own with a silver counter on it from exile into your
--   hand, chosen as it resolves.
--   airbend (a chosen 'creature', 'permanent' or 'spell' target, amount 0): exile it; while it's exiled, its owner may
--   cast it for {2} rather than its mana cost.
--   animate_lands (target 'none', amount 0): all lands you control become 1/1 creatures until end of turn, and are
--   still lands (Life // Death).
--   choose_fighter (a chosen 'creature' target, amount 0), then fighters_fight (a chosen 'creature' target, amount 0):
--   "Target creature you control fights up to one other target creature".
--   pay_one_repeatedly (target 'you', amount N): you may pay {1} up to N times, asked one at a time. 'if_you_did' rows
--   follow a payment, and a reflexive_trigger row's ability has X = the times paid ("choose up to that many").
--   permanent_to_library (a chosen 'permanent' target, amount 0): its owner puts it into their library second from the
--   top or on the bottom, their choice as it resolves (Wan Shi Tong).
--   adapt (target 'self', amount N > 0): if this creature has no +1/+1 counters on it, put N +1/+1 counters on it.
--   exile_hand_or_chosen (target 'none', amount 0; after a choose_fighter row): the opponent reveals their hand; you may
--   exile a nonland card from it or that creature until the source leaves the battlefield (Cloak and Dagger).
--   widow_exile (target 'none', amount 0): the opponent exiles cards from the top of their library until they exile a
--   nonland card. You may put a +1/+1 counter on the source. If you don't, you may cast that card until end of turn, and
--   mana of any type can be spent to cast it (Black Widow).
--   name_card_reveal (target 'none', amount N): choose a nonland card name, then reveal the top N cards of your library.
--   Put all cards with that name into your hand and the rest into your graveyard. The names offered are those of the
--   nonland cards the player owns (Tamiyo, Collector of Tales).
--   copy_trigger (a chosen 'ability' target, amount N): copy target triggered ability you control N times. You may
--   choose new targets for the copies (Mister Fantastic).
--   manifest_dread (target 'none', amount 0): look at the top two cards of your library. Put one onto the battlefield
--   face down as a 2/2 creature and the other into your graveyard. If it's a creature card, its controller may turn it
--   face up any time they have priority for its mana cost (turn_face_up).
--   nantuko_landfall (target 'none', amount 0, a token_card_id): you may pay {1}{G} if the source is attached to a
--   creature you control. If you do, create a token that's a copy of that creature. If you didn't create a token this
--   way, create the row's token (Springheart Nantuko).
--   copy_chosen_token (target 'none', amount 0): create a token that's a copy of a non-Saga token you control,
--   chosen as it resolves (Good King Mog).
--   reveal_top_land (target 'none', amount 0): reveal the top card of your library; if it's a land card, put it
--   onto the battlefield, otherwise into your hand (Nadu).
--   copy_new_tokens (target 'none', amount 0): for each token you control that entered this turn, create a token
--   that's a copy of it (Ocelot Pride).
--   random_permanent_copy (target 'none', amount 0): exile a permanent card from your graveyard at random, then
--   create a tapped token that's a copy of that card; if it was a land card, repeat this (Sin).
--   return_this_card (target 'none', amount 0; a stays_in_graveyard ability's effect): the card returns from
--   your graveyard to the battlefield tapped.
--   emblem_grant_keyword's target_filter may be one subtype ('Ninja'), and its continuous_operation
--   'adjust_stats' ("Ninjas you control get +1/+1").
--   enter_attacking (target 'none', amount 0; a ninjutsu ability's effect): this card goes from your hand to
--   the battlefield tapped and attacking the player or planeswalker the returned creature was attacking.
--   let_controller_draw (target 'target_opponent', optional 1, amount N): that player may have you draw N
--   cards. mill_for_life_loss (target 'opponent', that player, amount 0, counter_kind, condition 'if_you_didnt'):
--   mill as many cards as this permanent has counters of that kind; the player loses life equal to the
--   milled cards' total mana value (Palantír of Orthanc).
--   mill_repeat (MTGO cube; target 'player', amount N): that player mills N cards; if two cards that share a color
--   were milled this way, repeat (Grindstone).
--   note_mana (target 'self', amount 0; an activated ability's): the permanent notes the type of mana spent on this
--   activation, which a mana ability with variable 'noted_mana' then adds (Jeweled Amulet).
--   become_copy with copy_keeps_ability 1: the source becomes the copy for good, "except it has this ability".
--   create_token_attach on a spell (target 'previous_target'; an Aura token): a Role token attached to that creature.
CREATE TABLE card_effects (
    card_id  INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    event    TEXT    NOT NULL,
    action   TEXT    NOT NULL,
    amount   INTEGER NOT NULL DEFAULT 0,
    target   TEXT    NOT NULL DEFAULT 'none',
    ability_index INTEGER NOT NULL DEFAULT 1 CHECK (ability_index > 0),
    search_type TEXT,
    search_supertype TEXT,
    search_subtype TEXT,
    search_destination TEXT CHECK (search_destination IN ('hand', 'battlefield', 'graveyard', 'library_top', 'exile',
                                                                       'exile_face_down')),
    search_enters_tapped INTEGER CHECK (search_enters_tapped IN (0, 1)),
    cast_permission_cost TEXT,
    cast_permission_exile INTEGER CHECK (cast_permission_exile IN (0, 1, 2, 3)),   -- 3: as 2, never exiled (Emry)
    continuous_operation TEXT,
    continuous_argument TEXT,
    continuous_power INTEGER,
    continuous_toughness INTEGER,
    mana TEXT,
    amount_x INTEGER CHECK (amount_x IN (0, 1)),
    condition TEXT CHECK (condition IN ('threshold', 'no_threshold', 'if_you_did', 'kicked', 'not_kicked',
                                        'target_matches', 'delirium', 'no_delirium', 'alternative_paid',
                                        'no_source_counters', 'controls_at_least', 'graveyard_at_least',
                                        'target_card_matches', 'revolt', 'library_empty', 'nth_resolution',
                                        'not_nth_resolution', 'target_mv_at_most_colors_spent', 'source_matches',
                                        'if_you_didnt',
                                        'lost_flip', 'won_flip', 'no_target_chosen',
                                        'monarch', 'it_returned_to_you', 'not_escaped', 'sacrificed_matches',
                                        'looked_at_library', 'another_target', 'source_saddled',
                                        'source_not_saddled', 'source_counters_at_least',   -- lane Y
                                        'city_blessing',            -- lane Y: you have the city's blessing (ascend)
                                        'opponent_lost_life',       -- lane Y: an opponent lost life this turn
                                        'target_was_yours',       -- MTGO cube: you controlled the last chosen target
                                        'cards_drawn_at_least',   -- MTGO cube: you've drawn condition_count this turn
                                        'life_at_most',           -- MTGO cube: your life total is condition_count or less
                                        'exiled_creature',        -- MTGO cube: it exiled a creature card from a graveyard
                                        'discarded_nonland',      -- MTGO cube: this ability's discard took a nonland card
                                        'cast_from_exile', 'not_cast_from_exile',   -- MTGO cube: a spell's own rows
                                        'library_at_most')),   -- lane V: a library has condition_count or fewer cards
    condition_filter TEXT,   -- target_matches: "if it's blue"; controls_at_least: what is counted;
                             -- target_card_matches: what the ability's targeted card (in a graveyard,
                             -- as resolution began) must be, for an instruction after it
                             -- ('another': other than the source)
                             -- source_matches: what the source permanent must be as it resolves
                             -- ("If this creature is a Spirit": 'Spirit')
    condition_count INTEGER NOT NULL DEFAULT 0,   -- controls_at_least, graveyard_at_least: how many;
                                                  -- (not_)nth_resolution: which time
    mode INTEGER CHECK (mode > 0),   -- a modal spell's or ability's mode (card_modes, card_ability_modes)
    target_filter TEXT,
    search_filter TEXT,
    optional INTEGER CHECK (optional IN (0, 1)),
    look_take INTEGER,
    look_filter TEXT,
    look_optional INTEGER CHECK (look_optional IN (0, 1)),
    look_shuffle INTEGER CHECK (look_shuffle IN (0, 1)),
    -- Lane V: 'mill_battlefield' is 'mill' whose picks go onto the battlefield ("Mill seven cards. Then
    -- put a creature card from among them onto the battlefield"; a look_filter of permanent types).
    look_rest TEXT CHECK (look_rest IN ('bottom', 'bottom_random', 'graveyard', 'mill', 'keep_top', 'mill_battlefield',
                                        'hideaway',   -- lane V: look_take 1, exiled face down (hideaway)
                                        -- MTGO cube: the cards taken go onto the battlefield tapped and the rest into the
                                        -- graveyard; or onto the battlefield, the rest on the bottom in a random order
                                        'graveyard_battlefield_tapped', 'random_battlefield')),
    -- Lane Q (Atraxa), an optional look_take into the hand: 1 lets each card taken be of a different
    -- card type ("for each card type, you may put a card of that type ... into your hand").
    look_one_per_type INTEGER CHECK (look_one_per_type IN (0, 1)),
    unless_pays TEXT,
    unless_pays_life INTEGER CHECK (unless_pays_life > 0),
    unless_discards INTEGER CHECK (unless_discards = 1),   -- MTGO cube: counter: "unless its controller discards a card"
    spell_destination TEXT CHECK (spell_destination IN ('library_top', 'hand', 'exile')),
    choice_filter TEXT,
    amount_from TEXT CHECK (amount_from IN ('target_mana_value', 'recipient_artifacts', 'target_power',
                                            'moved_mana_value', 'source_power', 'count', 'half_library',
                                            'colors_spent', 'event_amount', 'discarded', 'storm', 'replicate',
                                            'source_counters',
                                            'recipient_hand', 'discarded_nonland', 'over_fewest', 'devotion',
                                            'energy_paid', 'plus_sacrificed', 'discarded_card_types',
                                            'event_counters', 'graveyard_card_types',   -- lane X
                                            'half_life', 'one_plus_sacrificed', 'experience',
                                            'draws_minus_one',   -- MTGO cube: the cards you've drawn this turn, minus one
                                            -- MTGO cube: the cards in your hand; half X, rounded down; the mana spent to cast
                                            -- the source permanent; the cards the spell returned to your hand
                                            'hand_size', 'half_x', 'mana_spent', 'returned_to_hand',
                                            'exiled_creatures',   -- the creature cards it exiled from graveyards
                                            'graveyard_creatures',   -- the creature cards in your graveyard
                                            'exiled_this_way')),   -- lane Y
    then_gains TEXT,
    then_until_end_of_turn INTEGER CHECK (then_until_end_of_turn IN (0, 1)),
    -- apply_continuous, adjust_stats and grant_trigger: the change lasts "until your next turn"
    -- (until its controller's next turn begins) instead of until end of turn. sorceries_as_flash
    -- needs it.
    until_your_next_turn INTEGER CHECK (until_your_next_turn IN (0, 1)),
    then_delayed INTEGER CHECK (then_delayed IN (0, 1)),
    -- Impulse (exile_library_top, exile_chosen, exile_graveyard_card): each card the instruction
    -- exiles may then be cast ('cast') or also played as a land ('play'), by the controller or, with
    -- then_play_by_owner = 1, by the card's owner. then_play_until: 'end_of_turn' (the default),
    -- 'end_of_your_next_turn' or 'while_exiled'. then_play_free = 1: without paying its mana cost;
    -- then_play_cost_increase N: a spell cast this way costs {N} more. A land is played with one of
    -- the player's land plays; a spell follows its usual timing and may use an alternative cost
    -- (not when free).
    then_play TEXT CHECK (then_play IN ('cast', 'play')),
    -- Lane T: 'your_next_end_step': "until your next end step": the cleanup of the controller's turn
    -- whose end step began after the grant.
    then_play_until TEXT CHECK (then_play_until IN ('end_of_turn', 'end_of_your_next_turn', 'while_exiled',
                                                    'your_next_end_step')),
    then_play_free INTEGER CHECK (then_play_free IN (0, 1)),
    then_play_cost_increase INTEGER CHECK (then_play_cost_increase > 0),
    then_play_by_owner INTEGER CHECK (then_play_by_owner IN (0, 1)),
    -- exile_library_top with then_play: "face down. You may look at and play that card".
    exiled_face_down INTEGER CHECK (exiled_face_down IN (0, 1)),
    counter_kind TEXT,
    token_card_id INTEGER REFERENCES cards(id),
    token_tapped INTEGER CHECK (token_tapped IN (0, 1)),
    token_attacking INTEGER CHECK (token_attacking IN (0, 1)),
    target_optional INTEGER CHECK (target_optional IN (0, 1)),
    target_group INTEGER,
    -- Lane Y: 1, linked_to_battlefield puts only one of the cards, its controller's choice (Emperor of Bones).
    linked_one INTEGER CHECK (linked_one IN (0, 1)),
    -- Lane Y: the chosen targets of the row's target_group have total mana value this or less.
    group_mana_value INTEGER CHECK (group_mana_value >= 0),
    link TEXT,
    delay_step TEXT,
    count_filter TEXT,
    amount_multiplier INTEGER,
    amount_kicked INTEGER CHECK (amount_kicked > 0),
    -- 1: "If that creature would die this turn, exile it instead", for the target creature of a
    -- damage or fight instruction, set up as the instruction resolves.
    exile_if_dies INTEGER CHECK (exile_if_dies IN (0, 1)),
    -- apply_continuous: 'indefinite' lasts as long as the object stays on the battlefield ("it
    -- becomes a Kithkin Spirit"); 'while_source' only while the ability's source permanent
    -- stays there too ("for as long as this creature remains on the battlefield"). NULL: until
    -- end of turn (or until_your_next_turn).
    duration TEXT CHECK (duration IN ('indefinite', 'while_source')),
    -- Subtypes, separated by spaces, that each object this instruction puts onto the battlefield
    -- has in addition to its others for as long as it stays there ("It's a Phyrexian in addition
    -- to its other types").
    then_subtype TEXT,
    divided INTEGER CHECK (divided IN (0, 1)),
    targets_x INTEGER CHECK (targets_x IN (0, 1)),
    any_targets INTEGER CHECK (any_targets IN (0, 1)),   -- MTGO cube: any number of targets (a spell's return_to_hand)
    -- MTGO cube: 1, the graveyard card target was put there this turn (Night Nurse).
    graveyard_this_turn INTEGER CHECK (graveyard_this_turn IN (0, 1)),
    -- add_mana with one fixed output (firebending): "This mana lasts until end of combat." It stays
    -- in its controller's pool, if unspent, as each combat step ends, until combat ends.
    mana_until_end_of_combat INTEGER CHECK (mana_until_end_of_combat IN (0, 1)),
    -- Lane S (create_token_copy, become_copy): "except it's an artifact in addition to its other
    -- types" ('Artifact'), part of the copiable values.
    copy_add_type TEXT,
    -- MTGO cube (an activated ability's become_copy): not until end of turn but for good, "except it has this ability".
    copy_keeps_ability INTEGER CHECK (copy_keeps_ability IN (0, 1)),
    -- Lane S (create_token_copy): "each player other than its controller creates a token that's a
    -- copy of it" instead of the ability's controller.
    copy_for_others INTEGER CHECK (copy_for_others IN (0, 1)),
    -- Lane T (create_token_copy): "a 1/1 token copy of it" (offspring): the copy's power and
    -- toughness, both or neither.
    copy_power INTEGER,
    copy_toughness INTEGER,
    -- Lane T (create_token_copy; eternalize, embalm): copy_no_mana_cost 1, "with no mana cost";
    -- copy_colors (WUBRG letters, with copy_no_mana_cost only), "it's black"; copy_subtype (space
    -- separated), "it's a Zombie" in addition to its other subtypes. With target 'self' on an ability
    -- activated from a graveyard, the copy is of that card (its cost exiled it).
    copy_no_mana_cost INTEGER CHECK (copy_no_mana_cost IN (0, 1)),
    copy_colors TEXT,
    copy_subtype TEXT,
    -- Lane W: 1 on a draw for 'you' that is part of a connive (rule 701.50: "draw X cards, then discard
    -- X cards ..."); a connive_extra_draw static of the drawing player adds a card to it.
    connive INTEGER CHECK (connive IN (0, 1)),
    -- Lane W: "Each of them is a 1/1 ...": the base power and toughness (layer 7b) of what an
    -- instruction that puts cards onto the battlefield (then_subtype's) puts there, for as long as
    -- each stays. Both or neither.
    then_power INTEGER,
    then_toughness INTEGER,
    -- Lane X: 1 on an enchantment creature's return_it_from_graveyard: "It's an enchantment. (It's not a
    -- creature.)": the returned permanent loses the creature type for as long as it stays.
    then_not_creature INTEGER CHECK (then_not_creature IN (0, 1)),
    PRIMARY KEY (card_id, event, ability_index, position)
);

-- Token definitions (rule 111): a cards row with no mana cost, its types, keywords and abilities
-- as for any card, and a row here with its colors ('' for colorless, else letters from WUBRG).
-- A deck can't list one. create_token (amount, target a player, token_card_id) makes them.
-- A card's second face (Stage 6 part 3): a full cards row of its own, never a card by itself.
--   kind: 'adventure' (rule 715: cast from hand as the adventure, then exiled; the creature may
--         be cast from exile) or 'prepare' (while the permanent is prepared, its controller may
--         cast a copy of this spell); 'transform' (a transforming double-faced card's back face,
--         rule 712: no mana cost, up only after transforming) or 'modal' (a modal double-faced
--         card's back face: castable from hand for its own cost, and it can transform too; or a land, played
--         with a land play, whose front may be an instant or sorcery);
--         'split' (lane Y, rule 709: a split card's right half; the card itself is the left half, with both
--         halves' colors and mana value while it isn't a spell. From other zones only the left half is castable).
--   enters_prepared: "This creature enters prepared." (prepare only)
-- A face's name may repeat a real card's ("Lightning Bolt"); the cube catalog never links faces.
CREATE TABLE card_faces (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    face_card_id INTEGER NOT NULL UNIQUE REFERENCES cards(id),
    kind TEXT NOT NULL CHECK (kind IN ('adventure', 'prepare', 'transform', 'modal', 'split')),
    enters_prepared INTEGER NOT NULL DEFAULT 0 CHECK (enters_prepared IN (0, 1)),
    face_colors TEXT   -- transform: the back face's color indicator (it has no mana cost)
);

CREATE TABLE token_cards (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    colors TEXT NOT NULL DEFAULT ''
);

-- "This permanent enters with N counters on it" (rule 614.1c), lands included. counter_kind is
-- '+1/+1', '-1/-1' or a lowercase name ('wish', 'stun', 'mining'). A flying, lifelink, hexproof or
-- indestructible counter gives the permanent that keyword (rule 122.1b), wherever it came from.
CREATE TABLE card_entering_counters (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    counter_kind TEXT NOT NULL,
    amount INTEGER CHECK (amount > 0),
    per_x INTEGER NOT NULL DEFAULT 0 CHECK (per_x IN (0, 1)),   -- "enters with X ... counters": no amount
    -- Sunburst (rule 702.44a), no amount: a counter for each color of mana spent to cast it,
    -- '+1/+1' on a creature and 'charge' on any other permanent spell.
    per_color_spent INTEGER NOT NULL DEFAULT 0 CHECK (per_color_spent IN (0, 1)),
    per_delved_spell INTEGER NOT NULL DEFAULT 0 CHECK (per_delved_spell IN (0, 1)),   -- MTGO cube: for each instant and sorcery card exiled with its delve
    PRIMARY KEY (card_id, counter_kind)
);

-- Keywords: flying, haste, trample, vigilance, deathtouch, reach, defender, menace, lifelink,
-- indestructible, hexproof, shroud, flash, first_strike, double_strike, prowess, battle_cry,
-- exalted (the loader adds the last three's triggers), ravenous and shadow (blocks and is blocked
-- only by creatures with shadow). Ward is a becomes_target trigger written as card_triggers rows.
-- storm (instants and sorceries only): the loader adds "When you cast this spell, copy it for each
-- spell cast before it this turn" (rule 702.40).
-- persist (a permanent): the loader adds "When this permanent is put into a graveyard from the
-- battlefield, if it had no -1/-1 counters on it, return it to the battlefield under its owner's
-- control with a -1/-1 counter on it" (rule 702.79).
-- infect: its damage gives players poison counters and creatures -1/-1 counters (rule 702.90); a
-- player with ten or more poison counters loses.
-- cant_be_countered: "This spell can't be countered."
-- protection_from_colored_spells (a permanent): "protection from spells that are one or more
-- colors"; such a spell can't target it and its damage to it is prevented.
-- flash_sacrifice (a permanent, instead of flash; Necromancy): "You may cast this spell as though
-- it had flash. If you cast it any time a sorcery couldn't have been cast, the controller of the
-- permanent it becomes sacrifices it at the beginning of the next cleanup step." The loader adds
-- the delayed sacrifice (a data row can't name the cleanup step).
-- reconfigure (an Equipment creature, rule 702.151; lane R): while attached to a creature it isn't
-- a creature and has no creature types. Its attach and unattach abilities are rows (an `attach`
-- with filter 'another you_control', and an `unattach` with condition 'attached').
-- devoid (lane T, rule 702.114): its mana cost gives it no colors.
-- cascade (a spell, rule 702.85; lane U): the loader adds its "when you cast this spell" trigger:
-- exile cards from the top of your library until a nonland card with lesser mana value; you may
-- cast it without paying its mana cost (as the trigger resolves); the rest go on the bottom in a
-- random order.
-- improvise (a spell with generic mana in its cost, rule 702.126; lane U): cost_choice::tap_ids
-- names untapped artifacts you control, each paying for {1} of the generic mana.
CREATE TABLE card_keywords (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    keyword TEXT    NOT NULL,
    PRIMARY KEY (card_id, keyword)
);

CREATE TABLE decks (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL UNIQUE
);

--One row per card per deck + how many copies
CREATE TABLE decks_cards (
    deck_id INTEGER NOT NULL REFERENCES decks(id),
    card_id INTEGER NOT NULL REFERENCES cards(id),
    count INTEGER NOT NULL CHECK (count > 0),
    PRIMARY KEY (deck_id, card_id)
);
-- ---------------------------------------------------------------------------
-- Cards: keep each card's rows together.
-- ---------------------------------------------------------------------------

-- Grizzly Bear: {1}{G} Creature 2/2
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (1, 'Grizzly Bear', '{1}{G}', '', 2, 2, NULL);
INSERT INTO card_types VALUES (1, 'Creature');

-- ID 2 belonged to the Lightning Bolt fixture. Lightning Bolt is now the cube card in
-- cube_cards.sql and cube_abilities.sql.

-- Forest: Land, taps for {G}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (3, 'Forest', '', '', NULL, NULL, '{G}');
INSERT INTO card_types VALUES (3, 'Land');
INSERT INTO card_supertypes VALUES (3, 'Basic');
INSERT INTO card_subtypes VALUES (3, 'Forest');

-- Mountain: Land, taps for {R}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (4, 'Mountain', '', '', NULL, NULL, '{R}');
INSERT INTO card_types VALUES (4, 'Land');
INSERT INTO card_supertypes VALUES (4, 'Basic');
INSERT INTO card_subtypes VALUES (4, 'Mountain');

-- Plains, Island and Swamp, so a program that loads the database can build any deck.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (680, 'Plains', '', '', NULL, NULL, '{W}'), (681, 'Island', '', '', NULL, NULL, '{U}'),
    (682, 'Swamp', '', '', NULL, NULL, '{B}');
INSERT INTO card_types VALUES (680, 'Land'), (681, 'Land'), (682, 'Land');
INSERT INTO card_supertypes VALUES (680, 'Basic'), (681, 'Basic'), (682, 'Basic');
INSERT INTO card_subtypes VALUES (680, 'Plains'), (681, 'Island'), (682, 'Swamp');

-- Healing Salve: {W} Instant, gain 3 life
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (5, 'Healing Salve', '{W}', 'You gain 3 life.');
INSERT INTO card_types VALUES (5, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (5, 1, 'cast', 'gain_life', 3, 'you');

-- Divination: {2}{U} Sorcery, draw 2 cards
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (6, 'Divination', '{2}{U}', 'Draw two cards.');
INSERT INTO card_types VALUES (6, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (6, 1, 'cast', 'draw', 2, 'you');

-- (ID 7 was the fixture Infernal Grasp; it is a cube card now, ID 1634.)

-- Tusked Charger: {3}{G}{G} Creature 5/4, trample
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (8, 'Tusked Charger', '{3}{G}{G}', 'Trample', 5, 4);
INSERT INTO card_types VALUES (8, 'Creature');
INSERT INTO card_keywords VALUES (8, 'trample');

-- Mire Adder: {1}{G} Creature 1/1, deathtouch
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (9, 'Mire Adder', '{1}{G}', 'Deathtouch', 1, 1);
INSERT INTO card_types VALUES (9, 'Creature');
INSERT INTO card_keywords VALUES (9, 'deathtouch');

-- Venomhide Brute: {2}{G}{G} Creature 3/3, trample and deathtouch
-- (with both, 1 damage is enough for each blocker, so the rest tramples over)
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (10, 'Venomhide Brute', '{2}{G}{G}', 'Trample, deathtouch', 3, 3);
INSERT INTO card_types VALUES (10, 'Creature');
INSERT INTO card_keywords VALUES (10, 'trample');
INSERT INTO card_keywords VALUES (10, 'deathtouch');

-- ---------------------------------------------------------------------------
-- 'enters' cards: their effects fire when they enter the battlefield.
-- A targeted 'enters' effect asks for its target when the card is cast.
-- ---------------------------------------------------------------------------

-- Ember Whelp: {2}{R} Creature 2/1. When it enters, 2 damage to any target.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (11, 'Ember Whelp', '{2}{R}', 'When this enters, it deals 2 damage to any target.', 2, 1);
INSERT INTO card_types VALUES (11, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (11, 1, 'enters', 'damage', 2, 'any');

-- Curious Sprite: {1}{U} Creature 1/1. When it enters, draw a card.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (12, 'Curious Sprite', '{1}{U}', 'When this enters, draw a card.', 1, 1);
INSERT INTO card_types VALUES (12, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (12, 1, 'enters', 'draw', 1, 'you');

-- Hearth Warden: {2}{W} Creature 2/3. When it enters, gain 3 life.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (13, 'Hearth Warden', '{2}{W}', 'When this enters, you gain 3 life.', 2, 3);
INSERT INTO card_types VALUES (13, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (13, 1, 'enters', 'gain_life', 3, 'you');

-- ---------------------------------------------------------------------------
-- Other triggers: no chosen targets yet (nobody is asked during these), so use
-- you / opponent / each_creature / each_opponent.
-- ---------------------------------------------------------------------------

-- Scholar Owl: {1}{U} Creature 1/1. At the beginning of your upkeep, draw a card.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (14, 'Scholar Owl', '{1}{U}', 'At the beginning of your upkeep, draw a card.', 1, 1);
INSERT INTO card_types VALUES (14, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (14, 1, 'upkeep', 'draw', 1, 'you');

-- Ashen Hound: {1}{R} Creature 2/1. When it dies, 1 damage to each opponent.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (15, 'Ashen Hound', '{1}{R}', 'When this dies, it deals 1 damage to each opponent.', 2, 1);
INSERT INTO card_types VALUES (15, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (15, 1, 'dies', 'damage', 1, 'opponent');

-- Raging Boar: {2}{R} Creature 3/2. Whenever it attacks, 1 damage to each opponent.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (16, 'Raging Boar', '{2}{R}', 'Whenever this attacks, it deals 1 damage to each opponent.', 3, 2);
INSERT INTO card_types VALUES (16, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (16, 1, 'attacks', 'damage', 1, 'opponent');

-- Original fixture for cost payment, priority, and choices during resolution.
INSERT INTO cards (id, name, rules_text)
    VALUES (17, 'Trailmark Crossing',
            '{1}, {T}, Sacrifice Trailmark Crossing: Gain 1 life. Search your library for up to one creature card and put it into your hand. Shuffle your library. Gain 2 life.');
INSERT INTO card_types VALUES (17, 'Land');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (17, 1, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (17, 1, 'activated', 'gain_life', 1, 'you', 1),
           (17, 3, 'activated', 'gain_life', 2, 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, target, ability_index, search_type)
    VALUES (17, 2, 'activated', 'search_library', 'you', 1, 'Creature');

-- Original fixture for a filtered search followed by tapped battlefield entry.
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (18, 'Mossline Survey', '{1}{G}',
            'Search your library for up to one basic Forest card and put it onto the battlefield tapped. Shuffle your library. Gain 2 life.');
INSERT INTO card_types VALUES (18, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, target, search_type,
                          search_supertype, search_subtype, search_destination, search_enters_tapped)
    VALUES (18, 1, 'cast', 'search_library', 'you', 'Land', 'Basic', 'Forest', 'battlefield', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (18, 2, 'cast', 'gain_life', 2, 'you');

-- Original basic Forest that observes whether it entered tapped.
INSERT INTO cards (id, name, rules_text, produces)
    VALUES (19, 'Bellgrove Underpass', 'When this land enters tapped, gain 3 life.', '{G}');
INSERT INTO card_types VALUES (19, 'Land');
INSERT INTO card_supertypes VALUES (19, 'Basic');
INSERT INTO card_subtypes VALUES (19, 'Forest');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (19, 1, 'enters_tapped', 'gain_life', 3, 'you');

-- Original graveyard fixtures for distinct engine actions.
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (20, 'Cairnkeeper''s Call', '{1}{B}',
            'Return a target creature card from a graveyard to the battlefield under your control.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (21, 'Ashvault Seal', '{R}', 'Exile a target card from a graveyard.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (22, 'Emberline Echo', '{2}{R}',
            'Deal 2 damage to any target. You may cast this from your graveyard for {1}{R}. If you do, exile it when it leaves the stack.');
INSERT INTO cards (id, name, produces) VALUES (23, 'Sablemere Hollow', '{B}');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (24, 'Ruin Ledger', '{1}', '{1}, {T}: Put the top two cards of your library into your graveyard.');
INSERT INTO card_types VALUES (20, 'Sorcery'), (21, 'Instant'), (22, 'Instant'), (23, 'Land'), (24, 'Artifact');
INSERT INTO card_supertypes VALUES (23, 'Basic');
INSERT INTO card_subtypes VALUES (23, 'Swamp');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (22, '{1}{R}', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (24, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (20, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature'),
           (21, 1, 'cast', 'exile_graveyard_card', 0, 'graveyard_card'),
           (22, 1, 'cast', 'damage', 2, 'any'),
           (24, 1, 'activated', 'mill', 2, 'you');

-- Original fixtures for temporary casting permissions and layered effects.
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (25, 'Cinder Archive Note', '{R}',
            'Until end of turn, you may cast a target card in a graveyard for its normal mana cost.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (26, 'Vault Dispatch', '{G}',
            'Until end of turn, you may cast a target card in exile for {1}. If you do, exile it when it leaves the stack.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (27, 'Tinbody Weave', '{1}{G}',
            'Until end of turn, a target permanent also becomes a creature, a target permanent becomes green, and a target permanent has base power and toughness 3/2.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (28, 'Quiet Mandate', '{1}', 'A target permanent loses its abilities until end of turn.');
INSERT INTO card_types VALUES (25, 'Instant'), (26, 'Instant'), (27, 'Instant'), (28, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, target, cast_permission_cost, cast_permission_exile)
    VALUES (25, 1, 'cast', 'grant_temporary_cast', 'graveyard_card', NULL, 0),
           (26, 1, 'cast', 'grant_temporary_cast', 'exile_card', '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, target, continuous_operation, continuous_argument)
    VALUES (27, 1, 'cast', 'apply_continuous', 'permanent', 'add_type', 'Creature'),
           (27, 2, 'cast', 'apply_continuous', 'permanent', 'set_colors', 'G'),
           (28, 1, 'cast', 'apply_continuous', 'permanent', 'remove_abilities', NULL);
INSERT INTO card_effects (card_id, position, event, action, target, continuous_operation, continuous_power, continuous_toughness)
    VALUES (27, 3, 'cast', 'apply_continuous', 'permanent', 'set_stats', 3, 2);

-- Original fixtures for replacement effects and battlefield event watchers.
INSERT INTO cards (id, name, rules_text, produces)
    VALUES (29, 'Thornwater Ford', 'Pay 2 life as this land enters, or it enters tapped.', '{G}');
INSERT INTO cards (id, name, rules_text, produces)
    VALUES (30, 'Cinderbank Road', 'This land enters tapped.', '{R}');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (31, 'Drowsing Bell', '{1}', 'Permanents enter tapped.');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (32, 'Rift Gatekeeper', '{1}{G}', 'A creature put onto the battlefield without being cast is exiled instead.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (33, 'Soot Vault Keeper', '{2}{R}', 'Cards headed to an opponent''s graveyard go to exile instead.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (34, 'Meadow Cartographer', '{1}{G}', 'When a land enters under your control, gain 1 life. When another creature enters under your control, gain 1 life.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (35, 'Funeral Ember', '{1}{R}', 'When another creature dies, deal 1 damage to your opponent.', 2, 1);
INSERT INTO card_types VALUES (29, 'Land'), (30, 'Land'), (31, 'Artifact'), (32, 'Creature'),
                             (33, 'Creature'), (34, 'Creature'), (35, 'Creature');
INSERT INTO card_zone_replacements (card_id, position, kind, life)
    VALUES (29, 1, 'pay_life_or_enter_tapped', 2), (30, 1, 'enter_tapped', 0),
           (31, 1, 'permanents_enter_tapped', 0), (32, 1, 'exile_uncast_creature', 0),
           (33, 1, 'exile_opponents_graveyard_cards', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (34, 1, 'land_you_control_enters', 'gain_life', 1, 'you'),
           (34, 1, 'other_creature_you_control_enters', 'gain_life', 1, 'you'),
           (35, 1, 'other_creature_dies', 'damage', 1, 'opponent');

-- Original fixtures for damage prevention and draw replacement.
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (36, 'Watchlight Screen', '{G}', 'A target gets a three-point damage shield until cleanup.'),
           (37, 'Cease the March', '{1}{G}', 'Prevent combat damage for the rest of this turn.'),
           (38, 'Hardlight Lance', '{1}{R}', 'A target takes 2 unpreventable damage.'),
           (39, 'Stillwater Edict', '{R}', 'A target player skips the next card they would draw this turn.'),
           (40, 'Tonic Ration', '{G}', 'Gain 3 life in place of your next draw this turn.'),
           (41, 'Echo Reservoir', '{3}', 'Whenever you would draw a card, draw two in its place.'),
           (43, 'Branched Memorandum', '{1}{G}', 'Draw two cards and then gain 1 life.'),
           (44, 'Final Index', '{4}', 'An attempted draw from your empty library wins the game instead.');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (42, 'Silt Compass', '{1}{G}',
            'While this is in your graveyard, you may mill two cards and return it to hand in place of a draw.', 1, 3);
INSERT INTO card_types VALUES (36, 'Instant'), (37, 'Instant'), (38, 'Instant'), (39, 'Instant'),
                             (40, 'Instant'), (41, 'Artifact'), (42, 'Creature'), (43, 'Sorcery'),
                             (44, 'Artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (36, 1, 'cast', 'prevent_damage', 3, 'any'),
           (37, 1, 'cast', 'prevent_combat_damage', 0, 'none'),
           (38, 1, 'cast', 'damage_unpreventable', 2, 'any'),
           (39, 1, 'cast', 'skip_next_draw', 0, 'player'),
           (40, 1, 'cast', 'replace_next_draw_with_life', 3, 'you'),
           (43, 1, 'cast', 'draw', 2, 'you'),
           (43, 2, 'cast', 'gain_life', 1, 'you');
INSERT INTO card_draw_replacements (card_id, position, kind, amount)
    VALUES (41, 1, 'draw_two', 0), (42, 1, 'mill_and_return', 2), (44, 1, 'win_with_empty_library', 0);


-- Target filter fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (45, 'Quarry Breaker', '{1}{R}', 'Destroy target nonbasic land.', NULL, NULL),
    (46, 'Measured Rebuke', '{U}', 'Counter target creature spell with power or toughness 2 or less.', NULL, NULL),
    (47, 'Hollow Verdict', '{1}{B}',
         'Destroy target nonblack creature an opponent controls with total power and toughness 5 or less.', NULL, NULL),
    (48, 'Relic Sifter', '{W}',
         'Return target artifact card with mana value 1 or less from your graveyard to your hand.', NULL, NULL),
    (49, 'Tether Snare', '{W}', 'Exile target tapped creature.', NULL, NULL),
    (50, 'Cinderhex Imp', '{1}{B/R}', '', 2, 2);
INSERT INTO card_types VALUES (45, 'Sorcery'), (46, 'Instant'), (47, 'Instant'), (48, 'Sorcery'),
                             (49, 'Instant'), (50, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (45, 1, 'cast', 'destroy', 0, 'permanent', 'nonbasic land'),
    (46, 1, 'cast', 'counter', 0, 'spell', 'creature power<=2|creature toughness<=2'),
    (47, 1, 'cast', 'destroy', 0, 'creature', 'nonblack opponent_controls power+toughness<=5'),
    (48, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'artifact mv<=1'),
    (49, 1, 'cast', 'exile', 0, 'creature', 'tapped');


-- Library search fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (51, 'Archive Delve', '{1}{B}', 'Search your library for a card, put it into your hand, then shuffle.', NULL, NULL),
    (52, 'Ossuary Pull', '{B}', 'Search your library for a card, put it into your graveyard, then shuffle.', NULL, NULL),
    (53, 'Stacked Omen', '{U}',
         'Search your library for an instant or sorcery card, then shuffle and put that card on top.', NULL, NULL),
    (54, 'Tinkerer''s Scout', '{2}{U}',
         'When this creature enters, you may search your library for an artifact card with mana value 1 or less, put it into your hand, then shuffle.',
         2, 1),
    (55, 'Quiet Lantern Ward', '{1}{W}', '', NULL, NULL);
INSERT INTO card_types VALUES (51, 'Sorcery'), (52, 'Instant'), (53, 'Instant'), (54, 'Creature'),
                             (55, 'Enchantment');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination, search_filter,
                          optional) VALUES
    (51, 1, 'cast', 'search_library', 0, 'you', NULL, NULL, NULL),
    (52, 1, 'cast', 'search_library', 0, 'you', 'graveyard', NULL, NULL),
    (53, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'instant|sorcery', NULL),
    (54, 1, 'enters', 'search_library', 0, 'you', NULL, 'artifact mv<=1', 1);


-- Library look fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (56, 'Tidewatch Glance', '{U}', 'Scry 2, then draw a card.', NULL, NULL),
    (57, 'Silt Reading', '{U}', 'Surveil 2.', NULL, NULL),
    (58, 'Shuffled Augury', '{U}',
         'Look at the top three cards of your library, then put them back in any order. You may shuffle.', NULL, NULL),
    (59, 'Rootdig Survey', '{1}{G}',
         'Look at the top four cards of your library. You may put a creature or land card from among them into your hand. Put the rest on the bottom of your library in a random order.',
         NULL, NULL),
    (60, 'Archivist''s Cut', '{X}{U}',
         'Look at the top X cards of your library. Put two of them into your hand and the rest on the bottom of your library in any order.',
         NULL, NULL),
    (61, 'Spinning Lens', '{1}', '{T}: Draw a card, then put this artifact on top of its owner''s library.', NULL, NULL);
INSERT INTO card_types VALUES (56, 'Sorcery'), (57, 'Instant'), (58, 'Sorcery'), (59, 'Sorcery'), (60, 'Sorcery'),
                             (61, 'Artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, look_take, look_filter,
                          look_optional, look_shuffle, look_rest) VALUES
    (56, 1, 'cast', 'scry', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (56, 2, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (57, 1, 'cast', 'surveil', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (58, 1, 'cast', 'look_arrange', 3, 'you', NULL, NULL, NULL, NULL, 1, NULL),
    (59, 1, 'cast', 'look_take', 4, 'you', NULL, 1, 'creature|land', 1, NULL, 'bottom_random'),
    (60, 1, 'cast', 'look_take', 0, 'you', 1, 2, NULL, NULL, NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (61, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (61, 1, 'activated', 'draw', 1, 'you', 1),
    (61, 2, 'activated', 'source_to_library_top', 0, 'none', 1);


-- Hand choice fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (62, 'Mindpry Hex', '{B}',
         'Target player reveals their hand. You choose a nonland card from it. That player discards that card.',
         NULL, NULL),
    (63, 'Grim Rummage', '{R}', 'Draw two cards, then discard two cards.', NULL, NULL),
    (64, 'Peering Glimpse', '{U}', 'Look at target player''s hand. Draw a card.', NULL, NULL),
    (65, 'Emptied Mind', '{X}{B}', 'Target player discards X cards.', NULL, NULL),
    (66, 'Ashen Reset', '{2}{R}', 'Each player discards their hand, then draws three cards.', NULL, NULL),
    (67, 'Petty Extortion', '{1}{B}',
         'Target opponent reveals their hand. You choose two instant or sorcery cards from it. That player discards those cards.',
         NULL, NULL);
INSERT INTO card_types VALUES (62, 'Sorcery'), (63, 'Sorcery'), (64, 'Sorcery'), (65, 'Sorcery'), (66, 'Sorcery'),
                             (67, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, look_filter) VALUES
    (62, 1, 'cast', 'discard_chosen', 1, 'player', NULL, 'nonland'),
    (63, 1, 'cast', 'draw', 2, 'you', NULL, NULL),
    (63, 2, 'cast', 'discard', 2, 'you', NULL, NULL),
    (64, 1, 'cast', 'look_hand', 0, 'player', NULL, NULL),
    (64, 2, 'cast', 'draw', 1, 'you', NULL, NULL),
    (65, 1, 'cast', 'discard', 0, 'player', 1, NULL),
    (66, 1, 'cast', 'discard_hand', 0, 'each_player', NULL, NULL),
    (66, 2, 'cast', 'draw', 3, 'each_player', NULL, NULL),
    (67, 1, 'cast', 'discard_chosen', 2, 'target_opponent', NULL, 'instant|sorcery');

-- "You may" fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (68, 'Hesitant Spark', '{R}',
         'You may have this spell deal 2 damage to target creature. You may have this spell deal 1 damage to target player.',
         NULL, NULL),
    (69, 'Tidewatch Familiar', '{1}{U}', 'When this creature enters, you may draw a card.', 1, 1);
INSERT INTO card_types VALUES (68, 'Sorcery'), (69, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional) VALUES
    (68, 1, 'cast', 'damage', 2, 'creature', 1),
    (68, 2, 'cast', 'damage', 1, 'player', 1),
    (69, 1, 'enters', 'draw', 1, 'you', 1);

-- "Each player" and "each opponent" fixtures (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (70, 'Mutual Purge', '{1}{B}', 'Each player discards a card.', NULL, NULL),
    (71, 'Shared Insight', '{U}', 'Each player draws a card.', NULL, NULL),
    (72, 'Grim Tithe', '{1}{B}',
         'Each player loses 2 life, mills two cards, then discards a card at random.', NULL, NULL),
    (73, 'Ember Tide', '{R}', 'Ember Tide deals 1 damage to each player. Each player gains 3 life.', NULL, NULL),
    (74, 'Taxing Whisper', '{B}', 'Each opponent discards a card and loses 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (70, 'Instant'), (71, 'Instant'), (72, 'Sorcery'), (73, 'Instant'), (74, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (70, 1, 'cast', 'discard', 1, 'each_player'),
    (71, 1, 'cast', 'draw', 1, 'each_player'),
    (72, 1, 'cast', 'lose_life', 2, 'each_player'),
    (72, 2, 'cast', 'mill', 2, 'each_player'),
    (72, 3, 'cast', 'discard_random', 1, 'each_player'),
    (73, 1, 'cast', 'damage', 1, 'each_player'),
    (73, 2, 'cast', 'gain_life', 3, 'each_player'),
    (74, 1, 'cast', 'discard', 1, 'each_opponent'),
    (74, 2, 'cast', 'lose_life', 1, 'each_opponent');

-- General trigger fixtures (original cards), using card_triggers.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (75, 'Ember Familiar', '{1}{R}',
         'Whenever you cast a noncreature spell, this creature deals 1 damage to each opponent.', 2, 2),
    (76, 'Second Wind Sprite', '{1}{U}', 'Whenever you draw your second card each turn, you gain 2 life.', 1, 1),
    (77, 'Vigil Banner', '{2}',
         'At the beginning of combat on your turn, you gain 1 life. At the beginning of each opponent''s end step, you gain 2 life.',
         NULL, NULL),
    (78, 'Restless Ghoul', '{1}{B}',
         'When this card is put into a graveyard from anywhere, each opponent loses 2 life.', 2, 1),
    (79, 'Gravemind Scribe', '{2}{B}',
         'Whenever you discard a card, each opponent loses 1 life. Whenever an opponent plays a land, you gain 1 life.',
         1, 3),
    (80, 'Hollow Echo', '{2}{U}', 'When you cast this spell, draw a card. You gain 3 life.', NULL, NULL),
    (81, 'Tidal Sentry', '{2}{W}',
         'Whenever another creature leaves the battlefield, you gain 1 life. Whenever a creature an opponent controls enters, that player loses 1 life.',
         2, 2);
INSERT INTO card_types VALUES (75, 'Creature'), (76, 'Creature'), (77, 'Artifact'), (78, 'Creature'), (79, 'Creature'),
                             (80, 'Sorcery'), (81, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, from_zone, to_zone, step,
                           nth_this_turn) VALUES
    (75, 1, 'cast', 'any', 'noncreature', 'you', NULL, NULL, NULL, 0),
    (76, 1, 'draws', 'any', NULL, 'you', NULL, NULL, NULL, 2),
    (77, 1, 'step_begins', 'any', NULL, 'you', NULL, NULL, 'begin_combat', 0),
    (77, 2, 'step_begins', 'any', NULL, 'opponent', NULL, NULL, 'end', 0),
    (78, 1, 'put_into_graveyard', 'self', NULL, 'any', NULL, NULL, NULL, 0),
    (79, 1, 'discards', 'any', NULL, 'you', NULL, NULL, NULL, 0),
    (79, 2, 'plays_land', 'any', NULL, 'opponent', NULL, NULL, NULL, 0),
    (80, 1, 'cast', 'self', NULL, 'any', NULL, NULL, NULL, 0),
    (81, 1, 'leaves_battlefield', 'another', 'creature', 'any', NULL, NULL, NULL, 0),
    (81, 2, 'enters', 'any', 'creature opponent_controls', 'any', NULL, NULL, NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (75, 1, 'triggered', 'damage', 1, 'each_opponent', 1),
    (76, 1, 'triggered', 'gain_life', 2, 'you', 1),
    (77, 1, 'triggered', 'gain_life', 1, 'you', 1),
    (77, 2, 'triggered', 'gain_life', 2, 'you', 2),
    (78, 1, 'triggered', 'lose_life', 2, 'each_opponent', 1),
    (79, 1, 'triggered', 'lose_life', 1, 'each_opponent', 1),
    (79, 2, 'triggered', 'gain_life', 1, 'you', 2),
    (80, 1, 'triggered', 'draw', 1, 'you', 1),
    (80, 2, 'cast', 'gain_life', 3, 'you', 1),
    (81, 1, 'triggered', 'gain_life', 1, 'you', 1),
    (81, 2, 'triggered', 'lose_life', 1, 'opponent', 2);

-- Counterspell variants and bounce (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (82, 'Toll Ward', '{1}{U}', 'Counter target spell unless its controller pays {2}.'),
    (83, 'Recall Rebuke', '{1}{U}',
         'Counter target spell. If that spell is countered this way, put it on top of its owner''s library instead of into that player''s graveyard.'),
    (84, 'Tidal Refusal', '{U}{U}',
         'Counter target spell. If that spell is countered this way, put it into its owner''s hand instead of into that player''s graveyard.'),
    (85, 'Banishing Toll', '{U}',
         'Counter target noncreature spell unless its controller pays {1}. If that spell is countered this way, exile it instead of putting it into its owner''s graveyard.'),
    (86, 'Wayward Gust', '{U}', 'Return target spell to its owner''s hand.'),
    (87, 'Driftback', '{1}{U}', 'Return target creature to its owner''s hand.');
INSERT INTO card_types VALUES (82, 'Instant'), (83, 'Instant'), (84, 'Instant'), (85, 'Instant'), (86, 'Instant'),
                             (87, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, unless_pays,
                          spell_destination) VALUES
    (82, 1, 'cast', 'counter', 0, 'spell', NULL, '{2}', NULL),
    (83, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, 'library_top'),
    (84, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, 'hand'),
    (85, 1, 'cast', 'counter', 0, 'spell', 'noncreature', '{1}', 'exile'),
    (86, 1, 'cast', 'return_to_hand', 0, 'spell', NULL, NULL, NULL),
    (87, 1, 'cast', 'return_to_hand', 0, 'creature', NULL, NULL, NULL);

-- Sacrifice as a cost (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (88, 'Ritual Pyre', '{1}{R}',
         'As an additional cost to cast this spell, sacrifice a creature. Ritual Pyre deals 3 damage to any target.',
         NULL, NULL),
    (89, 'Offering Altar', '{1}', 'Sacrifice another artifact: You gain 2 life.', NULL, NULL),
    (90, 'Grove Tapper', '{G}', '{T}, Sacrifice a Forest: Add {G}{G}{G}.', 1, 1),
    (91, 'Echoing Crypt', '{1}{B}',
         'Sacrifice a creature, Return this enchantment to its owner''s hand: You gain 3 life. Activate only as a sorcery.',
         NULL, NULL),
    (92, 'Twin Offering', '{U}',
         'As an additional cost to cast this spell, sacrifice a land and sacrifice an artifact. Draw two cards.',
         NULL, NULL);
INSERT INTO card_types VALUES (88, 'Sorcery'), (89, 'Artifact'), (90, 'Creature'), (91, 'Enchantment'), (92, 'Sorcery');
INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES
    (88, 1, 'sacrifice', 'creature'),
    (92, 1, 'sacrifice', 'land'),
    (92, 2, 'sacrifice', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, return_to_hand,
                                      sorcery_speed) VALUES
    (89, 1, 'another', 'artifact', 0, 0),
    (91, 1, 'permanent', 'creature', 1, 1);
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_filter, produces) VALUES (90, 1, 'Forest', '{G}{G}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (88, 1, 'cast', 'damage', 3, 'any', 1),
    (89, 1, 'activated', 'gain_life', 2, 'you', 1),
    (91, 1, 'activated', 'gain_life', 3, 'you', 1),
    (92, 1, 'cast', 'draw', 2, 'you', 1);

-- Choices as a spell resolves: put from hand, sacrifice, untap, and life by mana value
-- (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (93, 'Mutual Display', '{2}{U}',
         'Each player may put an artifact, creature, enchantment, or land card from their hand onto the battlefield.',
         NULL, NULL),
    (94, 'Grim Decree', '{1}{B}', 'Each opponent sacrifices a creature of their choice.', NULL, NULL),
    (95, 'Double Decree', '{3}{B}', 'Each player sacrifices two creatures of their choice.', NULL, NULL),
    (96, 'Lode Refresh', '{U}', 'Untap up to two lands.', NULL, NULL),
    (97, 'Grave Bargain', '{1}{B}',
         'Put target creature card from a graveyard onto the battlefield under your control. You lose life equal to that card''s mana value.',
         NULL, NULL);
INSERT INTO card_types VALUES (93, 'Sorcery'), (94, 'Sorcery'), (95, 'Instant'), (96, 'Instant'), (97, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, amount_from) VALUES
    (93, 1, 'cast', 'put_from_hand', 1, 'each_player', 'artifact|creature|enchantment|land', NULL),
    (94, 1, 'cast', 'sacrifice', 1, 'each_opponent', 'creature', NULL),
    (95, 1, 'cast', 'sacrifice', 2, 'each_player', 'creature', NULL),
    (96, 1, 'cast', 'untap_chosen', 2, 'you', 'land', NULL),
    (97, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', NULL, NULL),
    (97, 2, 'cast', 'lose_life', 0, 'you', NULL, 'target_mana_value');

-- Follow-ups and delayed triggers: haste, "at the beginning of the next end step", and
-- "another target" (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (98, 'Ambush Gate', '{2}{R}',
         '{R}: You may put a creature card from your hand onto the battlefield. That creature gains haste. Sacrifice the creature at the beginning of the next end step.',
         NULL, NULL),
    (99, 'Fleeting Rise', '{1}{B}',
         'Return the top creature card of your graveyard to the battlefield. That creature gains haste until end of turn. Exile it at the beginning of the next end step.',
         NULL, NULL),
    (100, 'Blink Warden', '{1}{W}{W}',
         'When this creature enters, exile another target permanent. Return that card to the battlefield under its owner''s control at the beginning of the next end step.',
         1, 1),
    (101, 'Swift Recall', '{B}',
         'Return target creature card from your graveyard to the battlefield. It gains trample until end of turn.',
         NULL, NULL);
INSERT INTO card_types VALUES (98, 'Enchantment'), (99, 'Instant'), (100, 'Creature'), (101, 'Sorcery');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (98, 1, '{R}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          target_filter, then_gains, then_until_end_of_turn, then_delayed) VALUES
    (98, 1, 'activated', 'put_from_hand', 1, 'you', 1, 'creature', NULL, 'haste', NULL, 1),
    (98, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (99, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 1, NULL, NULL, 'haste', 1, 1),
    (99, 1, 'delayed', 'exile_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (100, 1, 'enters', 'exile', 0, 'permanent', 1, NULL, 'another', NULL, NULL, 1),
    (100, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (101, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1, NULL, NULL, 'trample', 1, NULL);

-- Keywords (original card): every keyword added in Stage 3's first batch, so the loader reads them.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (102, 'Many-Gifted Sentinel', '{4}{W}',
         'Flash. Reach, defender, menace, lifelink, indestructible, hexproof.', 2, 5);
INSERT INTO card_types VALUES (102, 'Creature');
INSERT INTO card_keywords VALUES (102, 'flash'), (102, 'reach'), (102, 'defender'), (102, 'menace'),
                                 (102, 'lifelink'), (102, 'indestructible'), (102, 'hexproof');

-- Ward (original cards): a becomes_target trigger that counters what targeted it unless its
-- controller pays.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (103, 'Warded Sentry', '{1}{U}', 'Ward {2}', 2, 2),
    (104, 'Bloodward Adept', '{1}{B}', 'Ward—Pay 3 life.', 2, 2);
INSERT INTO card_types VALUES (103, 'Creature'), (104, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (103, 1, 'becomes_target', 'self', 'opponent'), (104, 1, 'becomes_target', 'self', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays)
    VALUES (103, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{2}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays_life)
    VALUES (104, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 3);

-- Prowess and 'self' (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (105, 'Ember Adept', '{1}{R}',
         'Prowess. Whenever you cast your second spell each turn, you gain 1 life.', 1, 2),
    (106, 'Swelling Brute', '{2}{G}', '{1}: This creature gets +1/+1 until end of turn.', 2, 2);
INSERT INTO card_types VALUES (105, 'Creature'), (106, 'Creature');
INSERT INTO card_keywords VALUES (105, 'prowess');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (105, 1, 'cast', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (105, 1, 'triggered', 'gain_life', 1, 'you', 1),
           (106, 1, 'activated', 'adjust_stats', 1, 'self', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (106, 1, '{1}', 0);

-- Counters (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (107, 'Seasoned Recruit', '{1}{W}', 'This creature enters with two +1/+1 counters on it.', 0, 0),
    (108, 'Withering Shade', '{1}{B}', 'This creature enters with two -1/-1 counters on it.', 3, 3);
INSERT INTO card_types VALUES (107, 'Creature'), (108, 'Creature');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (107, '+1/+1', 2), (108, '-1/-1', 2);

-- Tokens (original cards). 109 is a token's definition, not a card a deck can hold.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (109, 'Squire', '', '', 1, 1),
    (110, 'Call the Squires', '{1}{W}', 'Create two 1/1 white Squire creature tokens.', NULL, NULL);
INSERT INTO card_types VALUES (109, 'Creature'), (110, 'Sorcery');
INSERT INTO card_subtypes VALUES (109, 'Squire');
INSERT INTO token_cards (card_id, colors) VALUES (109, 'W');
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id)
    VALUES (110, 1, 'cast', 'create_token', 2, 'you', 109);

-- Up-to targets, stun counters, counter costs, "its controller", battle cry and attacking tokens
-- (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (111, 'Twin Blessing', '{W}', 'Put a +1/+1 counter on each of up to two target creatures. You gain 1 life.', NULL, NULL),
    (112, 'Stunning Glare', '{U}', 'Put two stun counters on target creature.', NULL, NULL),
    (113, 'Charge Lantern', '{1}', 'This artifact enters with two charge counters on it. {1}, Remove a charge counter from this artifact: Draw a card. {2}: Remove up to two charge counters from target permanent.', NULL, NULL),
    (114, 'Return Postage', '{U}', 'Return target creature to its owner''s hand. Its controller draws a card.', NULL, NULL),
    (115, 'Rallying Captain', '{1}{W}', 'Battle cry. Whenever this creature attacks, create a 1/1 white Squire creature token that''s tapped and attacking.', 2, 2);
INSERT INTO card_types VALUES (111, 'Instant'), (112, 'Sorcery'), (113, 'Artifact'), (114, 'Instant'), (115, 'Creature');
INSERT INTO card_keywords VALUES (115, 'battle_cry');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (113, 'charge', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (113, 1, '{1}', 'charge', 1), (113, 2, '{2}', NULL, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (115, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          target_optional, target_group, token_card_id, token_tapped, token_attacking) VALUES
    (111, 1, 'cast', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1, NULL, NULL, NULL),
    (111, 2, 'cast', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1, NULL, NULL, NULL),
    (111, 3, 'cast', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (112, 1, 'cast', 'put_counters', 2, 'creature', 1, 'stun', NULL, NULL, NULL, NULL, NULL),
    (113, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (113, 1, 'activated', 'remove_counters', 2, 'permanent', 2, 'charge', NULL, NULL, NULL, NULL, NULL),
    (114, 1, 'cast', 'return_to_hand', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (114, 2, 'cast', 'draw', 1, 'target_controller', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (115, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, NULL, 109, 1, 1);

-- Combat damage triggers, discard and graveyard-exile costs, and amounts read from objects
-- (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (116, 'Raiding Hound', '{1}{R}', 'Whenever this creature deals combat damage to a player, draw a card.', 2, 2),
    (117, 'War Chronicler', '{2}{W}', 'Whenever another creature you control deals combat damage to an opponent, you gain 1 life.', 1, 3),
    (118, 'Pyre Scholar', '{1}{R}', 'Discard a card: Put a +1/+1 counter on this creature. {1}, Exile two cards from your graveyard: Draw a card.', 1, 1),
    (119, 'Reckoning Light', '{W}', 'Exile target creature. Its controller gains life equal to its power.', NULL, NULL),
    (120, 'Oracle of Debts', '{B}{B}', 'At the beginning of your upkeep, put the top two cards of your library into your hand. You lose life equal to their total mana value.', 2, 1);
INSERT INTO card_types VALUES (116, 'Creature'), (117, 'Creature'), (118, 'Creature'), (119, 'Instant'), (120, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, discard_cost, exile_graveyard_cost)
    VALUES (118, 1, '', 1, 0), (118, 2, '{1}', 0, 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, step) VALUES
    (116, 1, 'deals_combat_damage', 'self', NULL, 'any', NULL),
    (117, 1, 'deals_combat_damage', 'another', 'creature you_control', 'opponent', NULL),
    (120, 1, 'step_begins', 'any', NULL, 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_from)
    VALUES
    (116, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL),
    (117, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL),
    (118, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1', NULL),
    (118, 1, 'activated', 'draw', 1, 'you', 2, NULL, NULL),
    (119, 1, 'cast', 'exile', 0, 'creature', 1, NULL, NULL),
    (119, 2, 'cast', 'gain_life', 0, 'target_controller', 1, NULL, 'target_power'),
    (120, 1, 'triggered', 'top_to_hand', 2, 'you', 1, NULL, NULL),
    (120, 2, 'triggered', 'lose_life', 0, 'you', 1, NULL, 'moved_mana_value');

-- Exalted, "that creature", entering tapped unless you control a basic land, and putting a
-- permanent into its owner's library (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (121, 'Lone Champion', '{G}', 'Exalted.', 1, 1),
    (122, 'Ridge Outpost', '', 'This land enters tapped unless you control a basic land. {T}: Add {R}.', NULL, NULL),
    (123, 'Deep Burial', '{1}{W}', 'Put target creature into its owner''s library third from the top.', NULL, NULL),
    (124, 'Drill Sergeant', '{1}{W}', 'Whenever another creature you control attacks, put a +1/+1 counter on that creature.', 1, 1),
    (125, 'Lone Hunter', '{G}', 'Whenever a green creature you control attacks alone, it gains trample until end of turn.', 1, 1);
INSERT INTO card_types VALUES (121, 'Creature'), (122, 'Land'), (123, 'Instant'), (124, 'Creature'), (125, 'Creature');
INSERT INTO card_keywords VALUES (121, 'exalted');
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (122, 1, 'enter_tapped_unless_control_basic');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (122, 1, '{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (124, 1, 'attacks', 'another', 'creature you_control'), (125, 1, 'attacks_alone', 'any', 'green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (123, 1, 'cast', 'into_library', 3, 'creature', 1, NULL),
    (124, 1, 'triggered', 'put_counters', 1, 'event_object', 1, '+1/+1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument)
    VALUES (125, 1, 'triggered', 'apply_continuous', 0, 'event_object', 1, 'grant_keyword', 'trample');

-- Linked exile and delayed triggers (original cards): "until this leaves the battlefield", "the
-- exiled card", "at the beginning of the next turn's upkeep", and looking at cards.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (126, 'Pocket Vault', '{1}{W}',
         'When this artifact enters, exile target nonland permanent an opponent controls until this artifact leaves the battlefield.',
         NULL, NULL),
    (127, 'Hand Warden', '{W}{B}',
         'When this creature enters, target opponent reveals their hand and you choose a nonland card from it. Exile that card. When this creature leaves the battlefield, return the exiled card to its owner''s hand.',
         2, 1),
    (128, 'Seer''s Trinket', '{0}',
         '{T}, Sacrifice this artifact: Look at the top card of target player''s library. Draw a card at the beginning of the next turn''s upkeep.',
         NULL, NULL),
    (129, 'Peeking Charm', '{U}',
         'Look at a card at random in target player''s hand. Draw a card at the beginning of the next end step.', NULL, NULL);
INSERT INTO card_types VALUES (126, 'Artifact'), (127, 'Creature'), (128, 'Artifact'), (129, 'Instant');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (127, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (128, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, look_filter,
                          link, delay_step) VALUES
    (126, 1, 'enters', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', NULL, 'until_source_leaves', NULL),
    (127, 1, 'enters', 'exile_chosen', 1, 'target_opponent', 1, NULL, 'nonland', 'exiled_with_source', NULL),
    (127, 1, 'triggered', 'return_linked', 0, 'none', 2, NULL, NULL, NULL, NULL),
    (128, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL, NULL, NULL, NULL),
    (128, 2, 'activated', 'schedule', 0, 'none', 1, NULL, NULL, NULL, 'upkeep'),
    (128, 1, 'delayed', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (129, 1, 'cast', 'look_random_hand', 0, 'player', 1, NULL, NULL, NULL, NULL),
    (129, 2, 'cast', 'schedule', 0, 'none', 1, NULL, NULL, NULL, NULL),
    (129, 1, 'delayed', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL);


-- Variable amounts (original cards): X life costs, "mana value X or less", X on permanents,
-- amounts from the source's power or a count, and spells that shuffle themselves away.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (130, 'Measured Purge', '{1}{B}',
         'As an additional cost to cast this spell, pay X life. Destroy all creatures with mana value X or less.',
         NULL, NULL),
    (131, 'Seedling Call', '{X}{G}',
         'Search your library for a creature card with mana value X or less, put it onto the battlefield, then shuffle. Shuffle Seedling Call into its owner''s library.',
         NULL, NULL),
    (132, 'Swelling Ooze', '{X}{G}', 'Ravenous', 0, 0),
    (133, 'Pack Caller', '{2}{W}', 'Whenever this creature attacks, create a number of 1/1 white Squire creature tokens equal to its power.', 2, 2),
    (134, 'Blood Reckoner', '{1}{B}',
         '{T}, Sacrifice this creature: Target creature gets -X/-X until end of turn, where X is twice the number of artifacts you control.',
         2, 2),
    (135, 'Sinking Tide', '{X}{U}', 'Put target creature into its owner''s library just beneath the top X cards of that library.', NULL, NULL),
    (136, 'Withering Toll', '{B}', 'As an additional cost to cast this spell, pay X life. All creatures get -X/-X until end of turn.', NULL, NULL),
    (137, 'Charged Golem', '{X}{X}', 'This creature enters with X +1/+1 counters on it.', 0, 0);
INSERT INTO card_types VALUES (130, 'Sorcery'), (131, 'Sorcery'), (132, 'Creature'), (133, 'Creature'), (134, 'Creature'),
    (135, 'Instant'), (136, 'Sorcery'), (137, 'Artifact'), (137, 'Creature');
INSERT INTO card_keywords VALUES (132, 'ravenous');
INSERT INTO card_additional_costs (card_id, position, kind) VALUES (130, 1, 'x_life'), (136, 1, 'x_life');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (137, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (133, 1, 'attacks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (134, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_x,
                          amount_from, count_filter, amount_multiplier, token_card_id, search_type, search_destination) VALUES
    (130, 1, 'cast', 'destroy', 0, 'each_permanent', 1, 'creature mv<=x', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (133, 1, 'triggered', 'create_token', 0, 'you', 1, NULL, NULL, 'source_power', NULL, NULL, 109, NULL, NULL),
    (134, 1, 'activated', 'adjust_stats', 0, 'creature', 1, NULL, NULL, 'count', 'artifact', -2, NULL, NULL, NULL),
    (135, 1, 'cast', 'into_library', 0, 'creature', 1, NULL, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (136, 1, 'cast', 'adjust_stats', 0, 'each_creature', 1, NULL, 1, NULL, NULL, -1, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_filter, search_destination)
VALUES (131, 1, 'cast', 'search_library', 0, 'you', 'Creature', 'mv<=x', 'battlefield'),
       (131, 2, 'cast', 'shuffle_self_into_library', 0, 'none', NULL, NULL, NULL);


-- Mass effects and turns (original cards): returning every permanent, wheels that shuffle hands
-- and graveyards away, exiling a spell as it finishes, extra turns, a delayed trigger with an
-- amount at your next main phase, and hands exiled face down and returned later.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (138, 'Tidal Reversal', '{3}{U}', 'Return all nonland permanents to their owners'' hands.', NULL, NULL),
    (139, 'Second Wind', '{2}{U}',
         'Exile Second Wind. Each player shuffles their hand and graveyard into their library, then draws seven cards.',
         NULL, NULL),
    (140, 'Stolen Hour', '{1}{U}', 'Target player takes an extra turn after this one.', NULL, NULL),
    (141, 'Siphon Denial', '{U}{U}',
         'Counter target spell. At the beginning of your next main phase, add an amount of {C} equal to that spell''s mana value.',
         NULL, NULL),
    (142, 'Vault of Memories', '{4}',
         '{T}, Sacrifice this artifact: Each player exiles all cards from their hand face down and draws seven cards. At the beginning of the next end step, each player discards their hand and returns to their hand each card they exiled this way.',
         NULL, NULL);
INSERT INTO card_types VALUES (138, 'Sorcery'), (139, 'Sorcery'), (140, 'Sorcery'), (141, 'Instant'), (142, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (142, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_x,
                          amount_from, link, delay_step, mana) VALUES
    (138, 1, 'cast', 'return_to_hand', 0, 'each_permanent', 1, 'nonland', NULL, NULL, NULL, NULL, NULL),
    (139, 1, 'cast', 'exile_self', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (139, 2, 'cast', 'shuffle_hand_graveyard', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (139, 3, 'cast', 'draw', 7, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (140, 1, 'cast', 'extra_turn', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (141, 1, 'cast', 'counter', 0, 'spell', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (141, 2, 'cast', 'schedule', 0, 'none', 1, NULL, NULL, 'target_mana_value', NULL, 'your_next_main', NULL),
    (141, 1, 'delayed', 'add_mana', 0, 'you', 1, NULL, 1, NULL, NULL, NULL, '{C}'),
    (142, 1, 'activated', 'exile_hand', 0, 'each_player', 1, NULL, NULL, NULL, 'exiled_with_source', NULL, NULL),
    (142, 2, 'activated', 'draw', 7, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 3, 'activated', 'schedule', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 1, 'delayed', 'discard_hand', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 2, 'delayed', 'return_linked', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL);


-- Sacrifice triggers (original cards): a creature that grows when you sacrifice an artifact, and an
-- altar to sacrifice permanents to.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (143, 'Scrap Collector', '{1}{R}', 'Whenever you sacrifice an artifact, put a +1/+1 counter on this creature.', 2, 2),
    (144, 'Offering Stone', '{1}', '{1}, Sacrifice a permanent: You gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (143, 'Creature'), (144, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (143, 1, 'sacrificed', 'any', 'you', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (144, 1, '{1}', 'permanent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (143, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1'),
    (144, 1, 'activated', 'gain_life', 1, 'you', 1, NULL);


-- Fading and "this turn" triggers (original cards).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (145, 'Waning Idol', '{2}',
         'This artifact enters with two fade counters on it. At the beginning of your upkeep, remove a fade counter from it. If you can''t, sacrifice it.',
         NULL, NULL),
    (146, 'Rallying Banner', '{1}', '{1}: Whenever a creature you control attacks this turn, you gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (145, 'Artifact'), (146, 'Artifact');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (145, 'fade', 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, filter, granted) VALUES
    (145, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, 0),
    (146, 1, 'attacks', 'any', 'any', NULL, 'creature you_control', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (146, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (145, 1, 'triggered', 'remove_counter_or_sacrifice', 1, 'none', 1, 'fade'),
    (146, 1, 'activated', 'grant_trigger', 1, 'none', 1, NULL),
    (146, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL);


-- Static abilities (original cards): an anthem for your other creatures, spells that cost more,
-- an extra land play, a creature that must attack, a delirium bonus, and a trigger for every land
-- after the first.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (147, 'Banner Captain', '{1}{W}', 'Other creatures you control get +1/+1.', 2, 2),
    (148, 'Tax Warden', '{W}', 'Noncreature spells cost {1} more to cast.', 1, 1),
    (149, 'Grove Steward', '{G}', 'You may play an additional land on each of your turns.', NULL, NULL),
    (150, 'Raging Brute', '{2}{R}', 'This creature attacks each combat if able.', 3, 3),
    (151, 'Grave Prowler', '{B}',
         'Delirium — This creature gets +2/+2 and has flying as long as there are four or more card types among cards in your graveyard.',
         1, 1),
    (152, 'Arcane Tollkeeper', '{1}{U}', 'Spells your opponents cast cost {1} more to cast.', NULL, NULL),
    (153, 'Rampant Ground', '{1}{G}',
         'Whenever you play a land, if it wasn''t the first land you played this turn, you gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (147, 'Creature'), (148, 'Creature'), (149, 'Enchantment'), (150, 'Creature'),
    (151, 'Creature'), (152, 'Artifact'), (153, 'Enchantment');
INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, continuous_operation,
                                   continuous_argument, continuous_power, continuous_toughness, amount, spell_filter,
                                   player, condition) VALUES
    (147, 1, 'adjust_stats', NULL, 'another creature you_control', 'adjust_stats', NULL, 1, 1, 0, NULL, NULL, NULL),
    (148, 1, 'cost_increase', NULL, NULL, NULL, NULL, NULL, NULL, 1, 'noncreature', 'each', NULL),
    (149, 1, 'extra_land_plays', NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (150, 1, 'attacks_each_combat', 'self', NULL, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL),
    (151, 1, 'adjust_stats', 'self', NULL, 'adjust_stats', NULL, 2, 2, 0, NULL, NULL, 'delirium'),
    (151, 2, 'grant_keyword', 'self', NULL, 'grant_keyword', 'flying', NULL, NULL, 0, NULL, NULL, 'delirium'),
    (152, 1, 'cost_increase', NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, 'opponent', NULL);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (153, 1, 'plays_land', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (153, 1, 'triggered', 'gain_life', 1, 'you', 1);

-- Alternative costs, evoke and kicker (original cards): pitch and life, a land returned on an
-- opponent's turn, a Swamp condition, a your-turn condition, kicker, evoke for mana, and a
-- graveyard put on the bottom.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (154, 'Tidal Denial', '{2}{U}{U}',
         'You may pay 2 life and exile a blue card from your hand rather than pay this spell''s mana cost. Counter target spell.',
         NULL, NULL),
    (155, 'Swamp Snare', '{3}{B}',
         'If you control a Swamp, you may pay 3 life rather than pay this spell''s mana cost. Destroy target creature.',
         NULL, NULL),
    (156, 'Tidewater Trick', '{1}{U}',
         'If it''s not your turn, you may return a Forest you control to its owner''s hand rather than pay this spell''s mana cost. Draw a card.',
         NULL, NULL),
    (157, 'Kindled Spark', '{R}',
         'Kicker {2}. Kindled Spark deals 1 damage to any target. If this spell was kicked, it deals 3 damage instead and you draw a card.',
         NULL, NULL),
    (158, 'Dawn Herald', '{3}{W}', 'When this creature enters, you gain 3 life. Evoke {W}', 3, 3),
    (159, 'Silt Tide', '{1}{G}',
         'Target player puts all the cards from their graveyard on the bottom of their library in a random order.',
         NULL, NULL),
    (160, 'Quick Ember', '{2}{R}',
         'If it''s your turn, you may pay 2 life rather than pay this spell''s mana cost. Quick Ember deals 2 damage to any target. Flashback {R}',
         NULL, NULL),
    (161, 'Twin Denial', '{3}{U}{U}',
         'You may exile two blue cards from your hand rather than pay this spell''s mana cost. Counter target spell.',
         NULL, NULL);
INSERT INTO card_types VALUES (154, 'Instant'), (155, 'Instant'), (156, 'Instant'), (157, 'Instant'),
    (158, 'Creature'), (159, 'Sorcery'), (160, 'Instant'), (161, 'Instant');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, life, exile_from_hand, exile_filter, return_to_hand,
                               return_filter, condition, condition_filter) VALUES
    (154, 1, 'alternative', '', 2, 1, 'blue', 0, NULL, NULL, NULL),
    (155, 1, 'alternative', '', 3, 0, NULL, 0, NULL, 'control', 'Swamp'),
    (156, 1, 'alternative', '', 0, 0, NULL, 1, 'Forest', 'not_your_turn', NULL),
    (157, 1, 'kicker', '{2}', 0, 0, NULL, 0, NULL, NULL, NULL),
    (158, 1, 'evoke', '{W}', 0, 0, NULL, 0, NULL, NULL, NULL),
    (160, 1, 'alternative', '', 2, 0, NULL, 0, NULL, 'your_turn', NULL),
    (161, 1, 'alternative', '', 0, 2, 'blue', 0, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition) VALUES
    (154, 1, 'cast', 'counter', 0, 'spell', NULL),
    (155, 1, 'cast', 'destroy', 0, 'creature', NULL),
    (156, 1, 'cast', 'draw', 1, 'you', NULL),
    (157, 1, 'cast', 'damage', 1, 'any', NULL),
    (158, 1, 'enters', 'gain_life', 3, 'you', NULL),
    (159, 1, 'cast', 'graveyard_to_bottom', 0, 'player', NULL),
    (160, 1, 'cast', 'damage', 2, 'any', NULL),
    (161, 1, 'cast', 'counter', 0, 'spell', NULL);
-- Fixture cards 162-165, Stage 5 part 3: modal spells. Choose one with different targets, choose
-- three with repeats, escalate with a two-instruction mode, and "if it's blue" (target_matches).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (162, 'Split Decision', '{1}{R}',
         'Choose one — • Split Decision deals 2 damage to target creature. • Destroy target artifact.', NULL, NULL),
    (163, 'Triple Tide', '{3}{U}',
         'Choose three. You may choose the same mode more than once. • Triple Tide deals 1 damage to any target. • You gain 1 life. • Draw a card.',
         NULL, NULL),
    (164, 'Grim Choice', '{B}',
         'Escalate—Discard a card. Choose one or more — • Target opponent loses 2 life and you gain 2 life. • Target creature gets -1/-1 until end of turn. • Draw a card.',
         NULL, NULL),
    (165, 'Azure Snuff', '{R}',
         'Choose one — • Counter target spell if it''s blue. • Destroy target permanent if it''s blue.', NULL, NULL);
INSERT INTO card_types VALUES (162, 'Instant'), (163, 'Instant'), (164, 'Sorcery'), (165, 'Instant');
INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable, escalate_discard) VALUES
    (162, 1, 1, 0, 0), (163, 3, 3, 1, 0), (164, 1, 3, 0, 1), (165, 1, 1, 0, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, condition,
                          condition_filter) VALUES
    (162, 1, 'cast', 'damage', 2, 'creature', NULL, 1, NULL, NULL),
    (162, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2, NULL, NULL),
    (163, 1, 'cast', 'damage', 1, 'any', NULL, 1, NULL, NULL),
    (163, 2, 'cast', 'gain_life', 1, 'you', NULL, 2, NULL, NULL),
    (163, 3, 'cast', 'draw', 1, 'you', NULL, 3, NULL, NULL),
    (164, 1, 'cast', 'lose_life', 2, 'target_opponent', NULL, 1, NULL, NULL),
    (164, 2, 'cast', 'gain_life', 2, 'you', NULL, 1, NULL, NULL),
    (164, 3, 'cast', 'adjust_stats', -1, 'creature', NULL, 2, NULL, NULL),
    (164, 4, 'cast', 'draw', 1, 'you', NULL, 3, NULL, NULL),
    (165, 1, 'cast', 'counter', 0, 'spell', NULL, 1, 'target_matches', 'blue'),
    (165, 2, 'cast', 'destroy', 0, 'permanent', NULL, 2, 'target_matches', 'blue');
-- Fixture cards 166-169, Stage 6 part 1: planeswalkers. Loyalty abilities (+N, 0, -N, -X), a
-- shared "it" target, instant-speed loyalty, damage that reaches a planeswalker, and the delirium
-- and alternative_paid conditions.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces, loyalty) VALUES
    (166, 'Ashen Tactician', '{2}{R}',
         '+1: You gain 2 life. 0: Put a +1/+1 counter on up to one target creature. It gains first strike until end of turn. -2: Ashen Tactician deals 3 damage to target creature. -X: Ashen Tactician deals X damage to any target.',
         NULL, NULL, NULL, 3),
    (167, 'Dawnwatch Sage', '{1}{U}',
         'Flash. As long as Dawnwatch Sage entered this turn, you may activate its loyalty abilities any time you could cast an instant. +1: Draw a card.',
         NULL, NULL, NULL, 2),
    (168, 'Frostbite Shard', '{R}',
         'Frostbite Shard deals 2 damage to target creature or planeswalker. Delirium — It deals 4 damage instead if there are four or more card types among cards in your graveyard.',
         NULL, NULL, NULL, NULL),
    (169, 'Shadow Bargain', '{3}{B}{B}',
         'You may pay {1}{B} rather than pay this spell''s mana cost. If the {1}{B} cost was paid, an opponent draws a card. Exile target creature or planeswalker.',
         NULL, NULL, NULL, NULL);
INSERT INTO card_types VALUES (166, 'Planeswalker'), (167, 'Planeswalker'), (168, 'Instant'), (169, 'Instant');
INSERT INTO card_supertypes VALUES (166, 'Legendary'), (167, 'Legendary');
INSERT INTO card_keywords VALUES (167, 'flash');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty, loyalty_x) VALUES
    (166, 1, 1, 0), (166, 2, 0, 0), (166, 3, -2, 0), (166, 4, 0, 1), (167, 1, 1, 0);
INSERT INTO card_static_abilities (card_id, position, effect, affects, condition)
    VALUES (167, 1, 'instant_speed_loyalty', 'self', 'entered_this_turn');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (169, 1, 'alternative', '{1}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, amount_x, condition, counter_kind, continuous_operation,
                          continuous_argument) VALUES
    (166, 1, 'activated', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (166, 2, 'activated', 'put_counters', 1, 'creature', 2, NULL, 1, NULL, NULL, '+1/+1', NULL, NULL),
    (166, 3, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, NULL, NULL, NULL,
         'grant_keyword', 'first_strike'),
    (166, 4, 'activated', 'damage', 3, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (166, 5, 'activated', 'damage', 0, 'any', 4, NULL, NULL, 1, NULL, NULL, NULL, NULL),
    (167, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (168, 1, 'cast', 'damage', 2, 'permanent', 1, 'creature|planeswalker', NULL, NULL, 'no_delirium', NULL, NULL, NULL),
    (168, 2, 'cast', 'damage', 4, 'previous_target', 1, NULL, NULL, NULL, 'delirium', NULL, NULL, NULL),
    (169, 1, 'cast', 'draw', 1, 'opponent', 1, NULL, NULL, NULL, 'alternative_paid', NULL, NULL, NULL),
    (169, 2, 'cast', 'exile', 0, 'permanent', 1, 'creature|planeswalker', NULL, NULL, NULL, NULL, NULL, NULL);
-- Fixture cards 170-173, Stage 6 part 2: Equipment and Vehicles. Attach and equip, statics and
-- triggers about the equipped creature, crew with a crew bonus, blocks triggers, and the
-- no_source_counters condition.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (170, 'Ironbark Gauntlet', '{1}',
         'Equipped creature gets +2/+1 and has first strike. Whenever equipped creature dies, you gain 2 life. Equip {2}',
         NULL, NULL),
    (171, 'Rattlecart', '{2}',
         'Whenever this Vehicle blocks, you gain 1 life. Crew 3', 3, 3),
    (172, 'Deckhand', '{W}', 'This creature crews Vehicles as though its power were 2 greater.', 1, 1),
    (173, 'Charge Battery', '{1}',
         'This artifact enters with two charge counters on it. {T}, Remove a charge counter from this artifact: Draw a card. Then if there are no charge counters on it, you gain 3 life.',
         NULL, NULL);
INSERT INTO card_types VALUES (170, 'Artifact'), (171, 'Artifact'), (172, 'Creature'), (173, 'Artifact');
INSERT INTO card_subtypes VALUES (170, 'Equipment'), (171, 'Vehicle'), (172, 'Human');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (173, 'charge', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, amount) VALUES
    (170, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 1, 0),
    (170, 2, 'grant_keyword', 'attached', 'grant_keyword', 'first_strike', NULL, NULL, 0),
    (172, 1, 'crew_bonus', 'self', NULL, NULL, NULL, NULL, 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, crew, tap_source,
                                      remove_counter_kind, remove_counter_count) VALUES
    (170, 1, '{2}', 1, 0, 0, NULL, 0),
    (171, 1, '', 0, 3, 0, NULL, 0),
    (173, 1, '', 0, 0, 1, 'charge', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (170, 2, 'leaves_battlefield', 'attached', 'graveyard'),
    (171, 2, 'blocks', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, condition, counter_kind) VALUES
    (170, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL, NULL, NULL),
    (170, 2, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (171, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_type', 'Creature', NULL, NULL),
    (171, 2, 'triggered', 'gain_life', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (173, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (173, 2, 'activated', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, 'no_source_counters', 'charge');
-- Fixture cards 174-181, Stage 6 part 3: adventures and prepare. Faces are cards rows with
-- is_face 1, linked by card_faces. Also blocks_only_flying and an intervening "if you control".
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, is_face) VALUES
    (174, 'Thornwick Courier', '{1}{G}', 'Flying', 2, 2, 0),
    (175, 'Quick Errand', '{G}', 'Quick Errand deals 2 damage to target creature.', NULL, NULL, 1),
    (176, 'Vigil Scholar', '{1}{R}', 'This creature enters prepared. {3}: This creature becomes prepared.', 2, 2, 0),
    (177, 'Spark Lesson', '{R}', 'Spark Lesson deals 2 damage to any target.', NULL, NULL, 1),
    (178, 'Cloudwatch Heron', '{1}{U}', 'Reach. This creature can block only creatures with flying.', 1, 3, 0),
    (179, 'Terrace Sentinel', '{1}{W}',
         'Whenever this creature attacks, if you control three or more lands, put a +1/+1 counter on it.', 2, 2, 0),
    (180, 'Field Tutor', '{2}{G}', 'This creature enters prepared.', 2, 3, 0),
    (181, 'Seed Lesson', '{1}{G}', 'You gain 3 life.', NULL, NULL, 1);
INSERT INTO card_types VALUES (174, 'Creature'), (175, 'Instant'), (176, 'Creature'), (177, 'Instant'),
    (178, 'Creature'), (179, 'Creature'), (180, 'Creature'), (181, 'Sorcery');
INSERT INTO card_subtypes VALUES (174, 'Elf'), (175, 'Adventure'), (176, 'Wizard'), (178, 'Bird'),
    (179, 'Soldier'), (180, 'Druid');
INSERT INTO card_faces (card_id, face_card_id, kind, enters_prepared) VALUES
    (174, 175, 'adventure', 0), (176, 177, 'prepare', 1), (180, 181, 'prepare', 1);
INSERT INTO card_keywords VALUES (174, 'flying'), (178, 'reach');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (178, 1, 'blocks_only_flying', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (176, 1, '{3}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_controls_filter, if_controls_count)
    VALUES (179, 1, 'attacks', 'self', 'land', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          condition, condition_filter, condition_count) VALUES
    (175, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL, 0),
    (176, 1, 'activated', 'prepare', 0, 'self', 1, NULL, NULL, NULL, 0),
    (177, 1, 'cast', 'damage', 2, 'any', 1, NULL, NULL, NULL, 0),
    (179, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1', 'controls_at_least', 'land', 3),
    (181, 1, 'cast', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, 0);
-- Fixture cards 182-185, Stage 6 part 4: transform. A transforming card (182 // 183, the back
-- face green by color indicator) and a modal double-faced card (184 // 185).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, is_face) VALUES
    (182, 'Moonlit Squire', '{1}{W}', '{2}: Transform this creature. Activate only as a sorcery.', 2, 2, 0),
    (183, 'Silver Howler', '',
         'Trample. When this creature transforms into Silver Howler, you gain 3 life. {1}: Transform this creature.',
         4, 4, 1),
    (184, 'Twinned Envoy', '{1}{U}', '{3}: Transform this creature. Activate only as a sorcery.', 1, 3, 0),
    (185, 'Envoy Ascendant', '{3}{U}{U}', 'Flying. Prevent all damage that would be dealt to this creature.', 4, 4, 1);
INSERT INTO card_types VALUES (182, 'Creature'), (183, 'Creature'), (184, 'Creature'), (185, 'Creature');
INSERT INTO card_subtypes VALUES (182, 'Human'), (183, 'Werewolf'), (184, 'Human'), (185, 'Spirit');
INSERT INTO card_keywords VALUES (183, 'trample'), (185, 'flying');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES
    (182, 183, 'transform', 'G'), (184, 185, 'modal', NULL);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (185, 1, 'prevent_damage_to_self', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES
    (182, 1, '{2}', 1), (183, 2, '{1}', 0), (184, 1, '{3}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (183, 1, 'transforms', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (182, 1, 'activated', 'transform', 0, 'self', 1),
    (183, 1, 'triggered', 'gain_life', 3, 'you', 1),
    (183, 2, 'activated', 'transform', 0, 'self', 2),
    (184, 1, 'activated', 'transform', 0, 'self', 1);
-- Fixture cards 186-190, Stage 6 part 5: transforming cards with planeswalker back faces.
-- Ember Apprentice (186 // 187) exiles itself and returns transformed when a condition holds;
-- its back face has an "until your next turn" change, a green-card check after a return, two
-- emblems and a half-library draw. Hound Keeper (188 // 189) returns transformed when one or
-- more other Hounds die (once for them all); its back face grants a trigger until your next
-- turn, has a reflexive trigger, and makes an opponent keep one permanent of each type.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty, is_face) VALUES
    (186, 'Ember Apprentice', '{1}{R}',
         '{T}: Draw a card, then discard a card. If there are three or more cards in your graveyard, exile this creature, then return it to the battlefield transformed under its owner''s control.',
         1, 2, NULL, 0),
    (187, 'Ember Adept', '',
         '+1: Up to one target creature gets -2/-0 until your next turn. -2: Return target instant or sorcery card from your graveyard to your hand. If it''s a green card, add one mana of any color. -3: You get an emblem with "Whenever you cast a spell, target opponent loses 1 life." -5: Draw cards equal to half the number of cards in your library, rounded up. You get an emblem with "You have no maximum hand size."',
         NULL, NULL, 5, 1),
    (188, 'Hound Keeper', '{1}{W}',
         'Whenever one or more other Hounds you control die, you may exile this creature, then return it to the battlefield transformed under its owner''s control.',
         1, 2, NULL, 0),
    (189, 'Hound Marshal', '',
         '+1: Until your next turn, whenever a creature an opponent controls attacks, it gets -1/-0 until end of turn. 0: Create a 1/1 white Hound creature token. When you do, if you control a red permanent other than Hound Marshal, it deals damage equal to the number of creatures you control to any target. -3: Each opponent chooses an artifact, a creature, an enchantment, and a planeswalker from among the nonland permanents they control, then sacrifices the rest.',
         NULL, NULL, 4, 1),
    (190, 'Hound', '', '', 1, 1, NULL, 0);
INSERT INTO card_types VALUES (186, 'Creature'), (187, 'Planeswalker'), (188, 'Creature'), (189, 'Planeswalker'),
    (190, 'Creature');
INSERT INTO card_supertypes VALUES (187, 'Legendary'), (189, 'Legendary');
INSERT INTO card_subtypes VALUES (186, 'Human'), (187, 'Ember'), (188, 'Human'), (189, 'Hound'), (190, 'Hound');
INSERT INTO token_cards (card_id, colors) VALUES (190, 'W');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES (186, 187, 'transform', 'R'),
    (188, 189, 'transform', 'W');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, loyalty) VALUES
    (186, 1, '', 1, NULL), (187, 1, '', 0, 1), (187, 2, '', 0, -2), (187, 3, '', 0, -3), (187, 4, '', 0, -5),
    (189, 1, '', 0, 1), (189, 2, '', 0, 0), (189, 3, '', 0, -3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, to_zone, granted, once_per_batch)
    VALUES
    (187, 5, 'cast', 'any', NULL, 'you', NULL, 1, 0),
    (188, 1, 'leaves_battlefield', 'another', 'creature Hound you_control', 'any', 'graveyard', 0, 1),
    (189, 5, 'attacks', 'any', 'creature opponent_controls', 'any', NULL, 1, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, condition, condition_filter, condition_count, mana, amount_from,
                          count_filter, continuous_operation, continuous_power, continuous_toughness,
                          until_your_next_turn, optional, token_card_id, choice_filter) VALUES
    (186, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (186, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (186, 3, 'activated', 'exile_return_transformed', 0, 'self', 1, NULL, NULL, 'graveyard_at_least', NULL, 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 1, 'activated', 'apply_continuous', 0, 'creature', 1, NULL, 1, NULL, NULL, 0, NULL, NULL, NULL, 'adjust_stats', -2, 0, 1, NULL, NULL, NULL),
    (187, 2, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 2, 'instant|sorcery', NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 3, 'activated', 'add_mana', 0, 'you', 2, NULL, NULL, 'target_card_matches', 'green', 0, '{W}|{U}|{B}|{R}|{G}', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 4, 'activated', 'create_emblem', 5, 'you', 3, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 5, 'triggered', 'lose_life', 1, 'target_opponent', 5, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 6, 'activated', 'draw', 0, 'you', 4, NULL, NULL, NULL, NULL, 0, NULL, 'half_library', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 7, 'activated', 'no_maximum_hand_size', 0, 'you', 4, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (188, 1, 'triggered', 'exile_return_transformed', 0, 'self', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL),
    (189, 1, 'activated', 'grant_trigger', 5, 'none', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (189, 2, 'triggered', 'apply_continuous', 0, 'event_object', 5, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, 'adjust_stats', -1, 0, NULL, NULL, NULL, NULL),
    (189, 3, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 190, NULL),
    (189, 4, 'activated', 'reflexive_trigger', 6, 'none', 2, NULL, NULL, 'controls_at_least', 'red another', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (189, 5, 'reflexive', 'damage', 0, 'any', 6, NULL, NULL, 'controls_at_least', 'red another', 1, NULL, 'count', 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (189, 6, 'activated', 'sacrifice_unchosen', 0, 'each_opponent', 3, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'artifact|creature|enchantment|planeswalker');

-- Fixture cards 200-212, Stage 7 part 2 (lane A): conditions, targeted tap and untap, keyword
-- counters. Grudging Reprisal: revolt and a filtered previous_target. Tally Totem: the Nth
-- resolution of an ability. Lonely Scholar and Guarded Smith (with Quiet Shrine): static
-- conditions on hand size and on what you control. Final Ledger: library_empty and win_game.
-- Shift Gears and Tidal Toggle: tap, untap and tap_or_untap. Rune Engraver: keyword counters.
-- Molting Wurm: removing a counter of a chosen kind. Pondering Scout: an optional discard.
-- Wide Flare: damage to each_permanent. Brass Sentry: an artifact creature.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (200, 'Grudging Reprisal', '{1}{B}',
         'Destroy target creature if it has mana value 1 or less. Revolt — Destroy that creature if it has mana value 3 or less instead if a permanent left the battlefield under your control this turn.',
         NULL, NULL),
    (201, 'Tally Totem', '{1}',
         '{1}: Put a +1/+1 counter on target creature. If this is the second time this ability has resolved this turn, double the number of +1/+1 counters on that creature instead. If it''s the third time, you also gain 3 life. Whenever you cast a spell, you gain 1 life if this is the second time this ability has resolved this turn.',
         NULL, NULL),
    (202, 'Lonely Scholar', '{U}',
         'As long as you have one or fewer cards in hand, Lonely Scholar gets +2/+2 and has flying.', 1, 1),
    (203, 'Guarded Smith', '{1}{W}',
         'As long as you control an artifact creature or a Shrine, Guarded Smith has indestructible.', 2, 2),
    (204, 'Quiet Shrine', '{1}', '', NULL, NULL),
    (205, 'Final Ledger', '{U}', 'Draw two cards. Then if your library has no cards in it, you win the game.',
         NULL, NULL),
    (206, 'Shift Gears', '{1}{U}', 'Tap target creature an opponent controls. Untap target permanent you control.',
         NULL, NULL),
    (207, 'Tidal Toggle', '{U}', 'You may tap or untap target creature.', NULL, NULL),
    (208, 'Rune Engraver', '{2}',
         '{1}: Put a flying counter on target creature. {2}: Put a lifelink counter on target creature. {3}: Put a hexproof counter on target creature. {4}: Put an indestructible counter on target creature.',
         NULL, NULL),
    (209, 'Molting Wurm', '{3}{G}',
         'Molting Wurm enters with a hexproof counter and a +1/+1 counter on it. {T}: You may remove a counter from Molting Wurm. When you do, draw a card.',
         3, 3),
    (210, 'Pondering Scout', '{1}{U}',
         'When Pondering Scout enters, you may discard a card. If you do, draw two cards.', 1, 1),
    (211, 'Wide Flare', '{1}{R}',
         'Wide Flare deals 1 damage to each creature and each planeswalker your opponents control.', NULL, NULL),
    (212, 'Brass Sentry', '{2}', '', 1, 1);
INSERT INTO card_types VALUES (200, 'Instant'), (201, 'Artifact'), (202, 'Creature'), (203, 'Creature'),
    (204, 'Enchantment'), (205, 'Sorcery'), (206, 'Instant'), (207, 'Instant'), (208, 'Artifact'), (209, 'Creature'),
    (210, 'Creature'), (211, 'Sorcery'), (212, 'Artifact'), (212, 'Creature');
INSERT INTO card_subtypes VALUES (202, 'Human'), (203, 'Dwarf'), (204, 'Shrine'), (209, 'Wurm'), (210, 'Elf');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_filter,
                                   condition_count) VALUES
    (202, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'hand_at_most', NULL, 1),
    (202, 2, 'grant_keyword', 'self', 'grant_keyword', 'flying', NULL, NULL, 'hand_at_most', NULL, 1),
    (203, 1, 'grant_keyword', 'self', 'grant_keyword', 'indestructible', NULL, NULL, 'control',
         'artifact creature|Shrine', NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (201, 1, '{1}', 0), (208, 1, '{1}', 0), (208, 2, '{2}', 0), (208, 3, '{3}', 0), (208, 4, '{4}', 0),
    (209, 1, '', 1);
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (209, 'hexproof', 1), (209, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (210, 1, 'enters', 'self', 'any'), (201, 1, 'cast', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          condition, condition_filter, condition_count, counter_kind, optional) VALUES
    (200, 1, 'cast', 'destroy', 0, 'creature', 1, NULL, 'target_matches', 'mv<=1', 0, NULL, NULL),
    (200, 2, 'cast', 'destroy', 0, 'previous_target', 1, 'mv<=3', 'revolt', NULL, 0, NULL, NULL),
    (201, 1, 'activated', 'put_counters', 1, 'creature', 1, NULL, 'not_nth_resolution', NULL, 2, '+1/+1', NULL),
    (201, 2, 'activated', 'double_counters', 0, 'previous_target', 1, NULL, 'nth_resolution', NULL, 2, '+1/+1', NULL),
    (201, 3, 'activated', 'gain_life', 3, 'you', 1, NULL, 'nth_resolution', NULL, 3, NULL, NULL),
    (201, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, 'nth_resolution', NULL, 2, NULL, NULL),
    (205, 1, 'cast', 'draw', 2, 'you', 1, NULL, NULL, NULL, 0, NULL, NULL),
    (205, 2, 'cast', 'win_game', 0, 'you', 1, NULL, 'library_empty', NULL, 0, NULL, NULL),
    (206, 1, 'cast', 'tap', 0, 'creature', 1, 'opponent_controls', NULL, NULL, 0, NULL, NULL),
    (206, 2, 'cast', 'untap', 0, 'permanent', 1, 'you_control', NULL, NULL, 0, NULL, NULL),
    (207, 1, 'cast', 'tap_or_untap', 0, 'creature', 1, NULL, NULL, NULL, 0, NULL, 1),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 1, NULL, NULL, NULL, 0, 'flying', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 2, NULL, NULL, NULL, 0, 'lifelink', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 3, NULL, NULL, NULL, 0, 'hexproof', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 4, NULL, NULL, NULL, 0, 'indestructible', NULL),
    (209, 1, 'activated', 'remove_counters', 1, 'self', 1, NULL, NULL, NULL, 0, 'any', 1),
    (209, 2, 'activated', 'reflexive_trigger', 2, 'none', 1, NULL, 'if_you_did', NULL, 0, NULL, NULL),
    (209, 1, 'reflexive', 'draw', 1, 'you', 2, NULL, NULL, NULL, 0, NULL, NULL),
    (210, 1, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 0, NULL, 1),
    (210, 2, 'triggered', 'draw', 2, 'you', 1, NULL, 'if_you_did', NULL, 0, NULL, NULL),
    (211, 1, 'cast', 'damage', 1, 'each_permanent', 1, 'creature opponent_controls|planeswalker opponent_controls',
         NULL, NULL, 0, NULL, NULL);

-- Original fixture for a search by the target's controller (Path to Exile).
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (191, 'Waystone Banishment', '{W}', 'Exile target creature. Its controller may search their library for a basic land card, put it onto the battlefield tapped, then shuffle.');
INSERT INTO card_types VALUES (191, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (191, 1, 'cast', 'exile', 0, 'creature', NULL, NULL, NULL, NULL, NULL),
    (191, 2, 'cast', 'search_library', 0, 'target_controller', 'Land', 'Basic', 'battlefield', 1, 1);

-- Original fixtures for converge, sunburst, mana abilities that remove counters, explore, fight
-- and "exile it instead" (Stage 7 part 2, lane C): cards 240-248.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (240, 'Chromatic Torrent', '{5}', 'Converge — Chromatic Torrent deals X damage to any target, then you draw X cards and lose X life, where X is the number of colors of mana spent to cast this spell.', NULL, NULL),
    (241, 'Spectral Cleansing', '{X}{W}', 'Converge — Exile target nonland permanent if its mana value is less than or equal to the number of colors of mana spent to cast this spell.', NULL, NULL),
    (242, 'Prism Lattice', '{3}', 'Sunburst
{T}, Remove a charge counter from this artifact: Add {C}{C}.', NULL, NULL),
    (243, 'Chroma Golem', '{4}', 'Sunburst', 0, 0),
    (244, 'Ore Vein', '', 'This land enters with two ore counters on it.
{T}, Remove an ore counter from this land: Add {R}. If there are no ore counters on this land, sacrifice it.', NULL, NULL),
    (245, 'Wayfinder Compass', '{1}', '{1}, {T}: Target creature you control explores. Activate only as a sorcery.', NULL, NULL),
    (246, 'Arena Brute', '{2}{R}', 'When this creature enters, it fights up to one target creature an opponent controls.', 3, 3),
    (247, 'Searing Hold', '{R}', 'Searing Hold deals 2 damage to target creature. If that creature would die this turn, exile it instead.', NULL, NULL),
    (248, 'Pit Grappler', '{3}{R}', '{2}: Pit Grappler fights target creature. If that creature would die this turn, exile it instead.', 4, 4);
INSERT INTO card_types (card_id, type) VALUES
    (240, 'Sorcery'), (241, 'Sorcery'), (242, 'Artifact'), (243, 'Artifact'), (243, 'Creature'), (244, 'Land'),
    (245, 'Artifact'), (246, 'Creature'), (247, 'Instant'), (248, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES
    (243, 'Golem'), (246, 'Ogre'), (248, 'Human'), (248, 'Warrior');
INSERT INTO card_entering_counters (card_id, counter_kind, amount, per_x, per_color_spent) VALUES
    (242, 'charge', NULL, 0, 1),
    (243, '+1/+1', NULL, 0, 1),
    (244, 'ore', 2, 0, 0);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count, sacrifice_if_no_counters) VALUES
    (242, 1, 1, '{C}{C}', 'charge', 1, 0),
    (244, 1, 1, '{R}', 'ore', 1, 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed) VALUES
    (245, 1, '{1}', 1, 1),
    (248, 1, '{2}', 0, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (246, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, condition,
                          target_filter, target_optional, exile_if_dies) VALUES
    (240, 1, 'cast', 'damage', 0, 'any', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (240, 2, 'cast', 'draw', 0, 'you', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (240, 3, 'cast', 'lose_life', 0, 'you', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (241, 1, 'cast', 'exile', 0, 'permanent', 1, NULL, 'target_mv_at_most_colors_spent', 'nonland', NULL, NULL),
    (245, 1, 'activated', 'explore', 0, 'creature', 1, NULL, NULL, 'you_control', NULL, NULL),
    (246, 1, 'triggered', 'fight', 0, 'creature', 1, NULL, NULL, 'opponent_controls', 1, NULL),
    (247, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL, NULL, 1),
    (248, 1, 'activated', 'fight', 0, 'creature', 1, NULL, NULL, NULL, NULL, 1);
-- Fixture cards 300-314, Stage 7 part 3 (lane F): combat restrictions and attack triggers.
-- Warband Herald, Watchtower Sentry and Grim Recruiter: "whenever you attack" and "whenever an
-- opponent attacks" (player_attacks), with an optional discard or sacrifice of another creature
-- before "if you do". Toll Bridge: unblocked attackers (attackers_unblocked). Ridgeback Titan:
-- menace and min_blockers. Greenshun Stalker: cant_be_blocked_by and unpreventable combat damage.
-- Scrap Marshal: power equal to a count. Veilwalker and Veil Lurker: shadow. Spiteful Duelist:
-- "that much damage" (event_amount). Hobbling Snare, Slipstream Step, Rout Horn, Phantom Raider
-- and Panic Bell: "can't block / can't be blocked this turn".
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (300, 'Warband Herald', '{1}{R}', 'Whenever you attack, you may discard a card. If you do, you gain 2 life.', 2, 2),
    (301, 'Watchtower Sentry', '{1}{W}', 'Whenever an opponent attacks, draw a card.', 1, 3),
    (302, 'Toll Bridge', '{2}', 'Whenever one or more creatures an opponent controls attack you and aren''t blocked, you gain 2 life.', NULL, NULL),
    (303, 'Ridgeback Titan', '{4}{R}', 'Menace. This creature can''t be blocked except by three or more creatures.', 4, 4),
    (304, 'Greenshun Stalker', '{2}{B}', 'This creature can''t be blocked by green creatures. Combat damage that would be dealt by creatures you control can''t be prevented.', 3, 2),
    (305, 'Scrap Marshal', '{2}{W}', 'This creature''s power is equal to the number of artifacts you control.', 0, 3),
    (306, 'Veilwalker', '{1}{B}', 'Shadow', 2, 1),
    (307, 'Veil Lurker', '{2}{B}', 'Shadow', 1, 3),
    (308, 'Spiteful Duelist', '{3}{R}', 'Whenever this creature deals combat damage to an opponent, it deals that much damage to target creature that player controls.', 3, 3),
    (309, 'Grim Recruiter', '{1}{B}', 'Whenever you attack, you may sacrifice another creature. If you do, draw a card.', 2, 2),
    (310, 'Hobbling Snare', '{R}', 'Target creature can''t block this turn.', NULL, NULL),
    (311, 'Slipstream Step', '{U}', 'Target creature can''t be blocked this turn.', NULL, NULL),
    (312, 'Rout Horn', '{1}{R}', 'Creatures target player controls can''t block this turn.', NULL, NULL),
    (313, 'Phantom Raider', '{2}{U}', '{U}: This creature can''t be blocked this turn.', 2, 2),
    (314, 'Panic Bell', '{2}{R}', 'Creatures can''t block this turn.', NULL, NULL);
INSERT INTO card_types VALUES (300, 'Creature'), (301, 'Creature'), (302, 'Artifact'), (303, 'Creature'),
    (304, 'Creature'), (305, 'Creature'), (306, 'Creature'), (307, 'Creature'), (308, 'Creature'), (309, 'Creature'),
    (310, 'Instant'), (311, 'Instant'), (312, 'Sorcery'), (313, 'Creature'), (314, 'Sorcery');
INSERT INTO card_keywords VALUES (303, 'menace'), (306, 'shadow'), (307, 'shadow');
INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, amount, object_filter) VALUES
    (303, 1, 'min_blockers', 'self', NULL, 3, NULL),
    (304, 1, 'cant_be_blocked_by', 'self', NULL, 0, 'green'),
    (304, 2, 'combat_damage_unpreventable', NULL, 'creature you_control', 0, NULL),
    (305, 1, 'power_equals_count', 'self', NULL, 0, 'artifact you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (300, 1, 'player_attacks', 'any', 'you'),
    (301, 1, 'player_attacks', 'any', 'opponent'),
    (302, 1, 'attackers_unblocked', 'any', 'opponent'),
    (308, 1, 'deals_combat_damage', 'self', 'opponent'),
    (309, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (313, 1, '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          target_filter, amount_from, choice_filter) VALUES
    (300, 1, 'triggered', 'discard', 1, 'you', 1, 1, NULL, NULL, NULL, NULL),
    (300, 2, 'triggered', 'gain_life', 2, 'you', 1, NULL, 'if_you_did', NULL, NULL, NULL),
    (301, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (302, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (308, 1, 'triggered', 'damage', 0, 'creature', 1, NULL, NULL, 'opponent_controls', 'event_amount', NULL),
    (309, 1, 'triggered', 'sacrifice', 1, 'you', 1, 1, NULL, NULL, NULL, 'another creature'),
    (309, 2, 'triggered', 'draw', 1, 'you', 1, NULL, 'if_you_did', NULL, NULL, NULL),
    (310, 1, 'cast', 'cant_block', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL),
    (311, 1, 'cast', 'cant_be_blocked', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL),
    (312, 1, 'cast', 'cant_block', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL),
    (313, 1, 'activated', 'cant_be_blocked', 0, 'self', 1, NULL, NULL, NULL, NULL, NULL),
    (314, 1, 'cast', 'cant_block', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL);

-- Quick Ember's flashback: an alternative cost applies only when casting from hand.
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (160, '{R}', 1);
UPDATE card_effects SET amount_kicked = 3 WHERE card_id = 157;
-- An instruction only when kicked: Kindled Spark also makes you draw a card if kicked.
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition)
    VALUES (157, 2, 'cast', 'draw', 1, 'you', 'kicked');


-- Fixture cards 220-233, Stage 7 part 2 (lane B): other additional costs (discard, exile from
-- graveyard, life, and a choice between them), sacrifice as an alternative cost, delve, buyback,
-- putting cards from hand on top of the library, the rest of a look into the graveyard, a look
-- whose size is a count, and searches for up to N cards.
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (220, 'Bitter Levy', '{1}{B}',
         'As an additional cost to cast this spell, discard a card or pay 3 life. Destroy target creature.'),
    (221, 'Marrow Toll', '{B}',
         'As an additional cost to cast this spell, sacrifice a creature or exile two cards from your graveyard. Draw a card.'),
    (222, 'Reckless Offering', '{R}',
         'As an additional cost to cast this spell, discard two cards. Reckless Offering deals 4 damage to any target.'),
    (223, 'Dust Offering', '{U}',
         'As an additional cost to cast this spell, exile two cards from your graveyard and pay 2 life. Draw two cards.'),
    (224, 'Quarry Collapse', '{3}{R}',
         'If it''s your turn, you may sacrifice a Mountain rather than pay this spell''s mana cost. Quarry Collapse deals 3 damage to target creature.'),
    (225, 'Tomb Scour', '{5}{U}', 'Delve. Draw three cards.'),
    (226, 'Echoing Jolt', '{R}',
         'Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as it resolves.) Echoing Jolt deals 1 damage to any target.'),
    (227, 'Shuffle Thoughts', '{U}',
         'Draw two cards, then put two cards from your hand on top of your library in any order.'),
    (228, 'Grave Sift', '{1}{G}',
         'Look at the top three cards of your library. You may put a creature card from among them into your hand. Put the rest into your graveyard.'),
    (229, 'Land Survey', '{U}',
         'Look at the top X cards of your library, where X is the number of lands you control. Put one of them into your hand and the rest on the bottom of your library in a random order.'),
    (230, 'Twin Tutor', '{1}{G}',
         'Search your library for up to two creature cards, reveal them, put them into your hand, then shuffle.'),
    (231, 'Twin Planting', '{2}{G}',
         'Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'),
    (232, 'Stash Away', '{U}', 'Put a card from your hand on top of your library. You gain 2 life.'),
    (233, 'Ashen Recall', '{3}{B}', 'Delve. Draw a card. Flashback {2}{B}');
INSERT INTO card_types VALUES (220, 'Instant'), (221, 'Sorcery'), (222, 'Instant'), (223, 'Instant'),
    (224, 'Instant'), (225, 'Sorcery'), (226, 'Instant'), (227, 'Instant'), (228, 'Sorcery'), (229, 'Instant'),
    (230, 'Sorcery'), (231, 'Sorcery'), (232, 'Instant'), (233, 'Sorcery');
INSERT INTO card_additional_costs (card_id, position, kind, filter, amount, choice) VALUES
    (220, 1, 'discard', NULL, 1, 1),
    (220, 2, 'life', NULL, 3, 1),
    (221, 1, 'sacrifice', 'creature', 1, 1),
    (221, 2, 'exile_graveyard', NULL, 2, 1),
    (222, 1, 'discard', NULL, 2, 0),
    (223, 1, 'exile_graveyard', NULL, 2, 0),
    (223, 2, 'life', NULL, 2, 0);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition, sacrifice, sacrifice_filter) VALUES
    (224, 1, 'alternative', '', 'your_turn', 1, 'Mountain'),
    (225, 1, 'delve', '', NULL, 0, NULL),
    (226, 1, 'buyback', '{3}', NULL, 0, NULL),
    (233, 1, 'delve', '', NULL, 0, NULL);
INSERT INTO card_graveyard_casting (card_id, mana_cost) VALUES (233, '{2}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest, amount_from, count_filter, search_type, search_supertype, search_destination,
                          search_enters_tapped) VALUES
    (220, 1, 'cast', 'destroy', 0, 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (221, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (222, 1, 'cast', 'damage', 4, 'any', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (223, 1, 'cast', 'draw', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (224, 1, 'cast', 'damage', 3, 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (225, 1, 'cast', 'draw', 3, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (226, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (227, 1, 'cast', 'draw', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (227, 2, 'cast', 'hand_to_library_top', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (228, 1, 'cast', 'look_take', 3, 'you', 1, 'creature', 1, 'graveyard', NULL, NULL, NULL, NULL, NULL, NULL),
    (229, 1, 'cast', 'look_take', 0, 'you', 1, NULL, NULL, 'bottom_random', 'count', 'land', NULL, NULL, NULL, NULL),
    (230, 1, 'cast', 'search_library', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, 'Creature', NULL, NULL, NULL),
    (231, 1, 'cast', 'search_library', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, 'Land', 'Basic', 'battlefield', 1),
    (232, 1, 'cast', 'hand_to_library_top', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (232, 2, 'cast', 'gain_life', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (233, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
-- Fixture cards 260-266, Stage 7 part 2 (lane D): player-rule statics. Playing lands from your
-- graveyard, a limit on draws for opponents (one) and for each player (two), opponents casting
-- only at sorcery speed, sorceries with flash until your next turn, and "whenever you become the
-- target" (with a spell that can target the same player twice).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (260, 'Rootbound Kiln', '{2}', 'You may play lands from your graveyard.', NULL, NULL),
    (261, 'Hushing Sigil', '{1}{U}', 'Each opponent can''t draw more than one card each turn.', NULL, NULL),
    (262, 'Quiet Carrel', '{2}', 'Each player can''t draw more than two cards each turn.', NULL, NULL),
    (263, 'Hourglass Warden', '{1}{W}', 'Each opponent can cast spells only any time they could cast a sorcery.', 2, 2),
    (264, 'Quickened Study', '{U}',
         'Until your next turn, you may cast sorcery spells as though they had flash.', NULL, NULL),
    (265, 'Watchful Hermit', '{G}',
         'Whenever you become the target of a spell or ability an opponent controls, you gain 1 life.', 1, 3),
    (266, 'Twin Summons', '{1}{R}', 'Target player loses 1 life. Target player loses 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (260, 'Artifact'), (261, 'Enchantment'), (262, 'Artifact'), (263, 'Creature'),
    (264, 'Instant'), (265, 'Creature'), (266, 'Instant');
INSERT INTO card_static_abilities (card_id, position, effect, amount, player) VALUES
    (260, 1, 'play_lands_from_graveyard', 0, NULL),
    (261, 1, 'draw_limit', 1, 'opponent'),
    (262, 1, 'draw_limit', 2, 'each'),
    (263, 1, 'sorcery_speed_casting', 0, 'opponent');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (265, 1, 'you_become_target', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, until_your_next_turn) VALUES
    (264, 1, 'cast', 'sorceries_as_flash', 0, 'you', 1, 1),
    (265, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL),
    (266, 1, 'cast', 'lose_life', 1, 'player', 1, NULL),
    (266, 2, 'cast', 'lose_life', 1, 'player', 1, NULL);
-- Fixture cards 280-287, Stage 7 part 3 (lane E): subtypes in layer 4, lasting durations,
-- creature-land animation, "can't be blocked" and source_matches.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (280, 'Mirefield Shrine', '', 'Each land is a Swamp in addition to its other land types.', NULL, NULL, NULL),
    (281, 'Drifting Bastion', '',
         '{T}: Add {C}. {2}: Until end of turn, this land becomes a 2/2 blue Elemental creature that can''t be blocked. It''s still a land.',
         NULL, NULL, '{C}'),
    (282, 'Ascendant Squire', '{W}',
         '{W}: This creature becomes a Kithkin Knight with base power and toughness 2/2. {2}{W}: If this creature is a Knight, it becomes a Kithkin Knight Paragon with base power and toughness 4/4 and protection from each of your opponents.',
         1, 1, NULL),
    (283, 'Binding Warden', '{1}{U}',
         'When this creature enters, target creature an opponent controls loses all abilities for as long as this creature remains on the battlefield.',
         2, 2, NULL),
    (284, 'Grave Summons', '{2}{B}',
         'Put target creature card from a graveyard onto the battlefield under your control. It''s a Zombie in addition to its other types.',
         NULL, NULL, NULL),
    (285, 'Bog Hex', '{B}', 'Destroy target Swamp.', NULL, NULL, NULL),
    (286, 'Mire Well', '', '{T}: Add {B}. Activate only if you control a Swamp.', NULL, NULL, NULL),
    (287, 'Fenward Idol', '{2}', 'Each Swamp is a Forest in addition to its other land types.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (280, 'Land'), (281, 'Land'), (282, 'Creature'), (283, 'Creature'), (284, 'Sorcery'),
    (285, 'Instant'), (286, 'Land'), (287, 'Artifact');
INSERT INTO card_subtypes VALUES (282, 'Kithkin'), (283, 'Human'), (283, 'Wizard');
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument) VALUES
    (280, 1, 'add_subtype', 'land', 'add_subtype', 'Swamp'),
    (287, 1, 'add_subtype', 'Swamp', 'add_subtype', 'Forest');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (286, 1, '{B}', 'control_subtype', 'Swamp');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES
    (281, 1, '{2}'), (282, 1, '{W}'), (282, 2, '{2}{W}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (283, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness,
                          duration, condition, condition_filter, then_subtype) VALUES
    (281, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_type', 'Creature', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_subtype', 'Elemental', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_colors', 'U', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_stats', NULL, 2, 2, NULL, NULL, NULL, NULL),
    (281, 5, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'grant_keyword', 'unblockable', NULL, NULL, NULL, NULL, NULL, NULL),
    (282, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_subtypes', 'Kithkin Knight', NULL, NULL, 'indefinite', NULL, NULL, NULL),
    (282, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_stats', NULL, 2, 2, 'indefinite', NULL, NULL, NULL),
    (282, 3, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'set_subtypes', 'Kithkin Knight Paragon', NULL, NULL, 'indefinite', 'source_matches', 'Knight', NULL),
    (282, 4, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'set_stats', NULL, 4, 4, 'indefinite', 'source_matches', 'Knight', NULL),
    (282, 5, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'grant_protection', 'opponents', NULL, NULL, 'indefinite', 'source_matches', 'Knight', NULL),
    (283, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'opponent_controls', 'remove_abilities', NULL, NULL, NULL, 'while_source', NULL, NULL, NULL),
    (284, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'Zombie'),
    (285, 1, 'cast', 'destroy', 0, 'permanent', 1, 'Swamp', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

-- Fixture cards 288-289: targeting activated and triggered abilities on the stack, and "that
-- permanent" (target 'countered_source').
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (288, 'Hushing Adept', '{1}{U}',
         'Flash. When this creature enters, counter up to one target activated or triggered ability. If an ability of an artifact or creature is countered this way, that permanent loses all abilities for as long as this creature remains on the battlefield.',
         1, 2),
    (289, 'Quell the Rite', '{U}', 'Counter target activated or triggered ability.', NULL, NULL);
INSERT INTO card_types VALUES (288, 'Creature'), (289, 'Instant');
INSERT INTO card_subtypes VALUES (288, 'Merfolk');
INSERT INTO card_keywords VALUES (288, 'flash');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (288, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, continuous_operation, duration) VALUES
    (288, 1, 'triggered', 'counter', 0, 'ability', 1, NULL, 1, NULL, NULL),
    (288, 2, 'triggered', 'apply_continuous', 0, 'countered_source', 1, 'artifact|creature', NULL, 'remove_abilities',
         'while_source'),
    (289, 1, 'cast', 'counter', 0, 'ability', 1, NULL, NULL, NULL, NULL);
-- Fixture cards 320-326, Stage 7 part 3 (lane G): impulse play and dash.
-- Gutter Prowler (320) exiles the top card of the damaged player's library to cast this turn,
-- and has dash. Ashfall Seer (321) exiles two cards to play this turn and grows whenever cards
-- are exiled from its controller's library or graveyard. Lingering Glimpse (322) lasts until
-- the end of your next turn; Covetous Binder (323) lets the card's owner play it while it stays
-- exiled, for {2} more; Unbound Archive (324) plays it free; Cinder Recall (325) exiles a card
-- from the graveyard to cast.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (320, 'Gutter Prowler', '{R}',
         'Whenever this creature deals combat damage to a player, exile the top card of that player''s library. Until end of turn, you may cast that card. Dash {1}{R}',
         1, 1),
    (321, 'Ashfall Seer', '{1}{R}',
         'Whenever this creature attacks, exile the top two cards of your library. You may play them this turn. Whenever one or more cards are put into exile from your library and/or your graveyard, put a +1/+1 counter on this creature.',
         1, 3),
    (322, 'Lingering Glimpse', '{1}{U}',
         'Exile the top card of your library. Until the end of your next turn, you may play that card.', NULL, NULL),
    (323, 'Covetous Binder', '{2}{W}',
         'When this creature enters, look at target opponent''s hand. You may exile a nonland card from it. For as long as that card remains exiled, its owner may play it. A spell cast this way costs {2} more to cast.',
         2, 1),
    (324, 'Unbound Archive', '{3}',
         '{2}, {T}: Exile the top card of your library. Until end of turn, you may play that card without paying its mana cost.',
         NULL, NULL),
    (325, 'Cinder Recall', '{1}{R}',
         'Exile target instant or sorcery card from your graveyard. Until the end of your next turn, you may cast that card.',
         NULL, NULL);
INSERT INTO card_types VALUES (320, 'Creature'), (321, 'Creature'), (322, 'Sorcery'), (323, 'Creature'),
    (324, 'Artifact'), (325, 'Instant');
INSERT INTO card_subtypes VALUES (320, 'Rogue'), (321, 'Shaman'), (323, 'Cleric');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (320, 1, 'dash', '{1}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (324, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, from_zone, once_per_batch) VALUES
    (320, 1, 'deals_combat_damage', 'self', 'any', NULL, 0),
    (321, 1, 'attacks', 'self', 'any', NULL, 0),
    (321, 2, 'put_into_exile', 'any', 'you', 'library|graveyard', 1),
    (323, 1, 'enters', 'self', 'any', NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, optional,
                          look_filter, counter_kind, then_play, then_play_until, then_play_free,
                          then_play_cost_increase, then_play_by_owner) VALUES
    (320, 1, 'triggered', 'exile_library_top', 1, 'opponent', 1, NULL, NULL, NULL, NULL, 'cast', NULL, NULL, NULL, NULL),
    (321, 1, 'triggered', 'exile_library_top', 2, 'you', 1, NULL, NULL, NULL, NULL, 'play', NULL, NULL, NULL, NULL),
    (321, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL, NULL, NULL),
    (322, 1, 'cast', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, 'play', 'end_of_your_next_turn', NULL, NULL, NULL),
    (323, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (323, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, NULL, 1, 'nonland', NULL, 'play', 'while_exiled', NULL, 2, 1),
    (324, 1, 'activated', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, 'play', NULL, 1, NULL, NULL),
    (325, 1, 'cast', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'instant|sorcery', NULL, NULL, NULL, 'cast', 'end_of_your_next_turn', NULL, NULL, NULL);


-- Cinder Gambler (326): "discard up to two, then draw that many", and an attack trigger with an
-- intervening "if there are four or more cards in your graveyard" that exiles a random one to play.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (326, 'Cinder Gambler', '{1}{R}',
         'When this creature enters, discard up to two cards, then draw that many cards. Whenever this creature attacks, if there are four or more cards in your graveyard, exile a card at random from your graveyard. You may play that card this turn.',
         2, 2);
INSERT INTO card_types VALUES (326, 'Creature');
INSERT INTO card_subtypes VALUES (326, 'Warrior');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_graveyard_count) VALUES
    (326, 1, 'enters', 'self', 0), (326, 2, 'attacks', 'self', 4);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, amount_from,
                          condition, condition_count, then_play) VALUES
    (326, 1, 'triggered', 'discard_chosen', 2, 'you', 1, 1, NULL, NULL, 0, NULL),
    (326, 2, 'triggered', 'draw', 0, 'you', 1, NULL, 'discarded', NULL, 0, NULL),
    (326, 1, 'triggered', 'exile_graveyard_random', 1, 'you', 2, NULL, NULL, 'graveyard_at_least', 4, 'play');
-- Original fixtures for divided damage and copies of spells (Stage 7 part 3, lane H).
-- Spark Fan divides a fixed amount among creatures; Ember Spray divides X among any targets;
-- Shard Hurler's enters trigger divides among creatures and planeswalkers. Echo Jolt lets its
-- target's controller copy it; Toll Echo lets that player pay {1} first. Storm Pellet has storm,
-- Twin Spark replicate (and a divided amount), Mirror Lesson "you may copy this spell". Copy Watcher
-- sees copies ("cast or copy"); Cast Watcher sees only spells cast.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (340, 'Spark Fan', '{1}{R}', 'Spark Fan deals 3 damage divided as you choose among any number of target creatures.', NULL, NULL),
    (341, 'Ember Spray', '{X}{R}', 'Ember Spray deals X damage divided as you choose among any number of targets.', NULL, NULL),
    (342, 'Shard Hurler', '{2}{R}', 'When this creature enters, it deals 2 damage divided as you choose among any number of target creatures and/or planeswalkers.', 2, 2),
    (343, 'Echo Jolt', '{R}', 'Echo Jolt deals 1 damage to any target. Then that player or that permanent''s controller may copy this spell and may choose a new target for that copy.', NULL, NULL),
    (344, 'Toll Echo', '{B}', 'Target player loses 1 life. That player may pay {1}. If they do, they may copy this spell and may choose a new target for that copy.', NULL, NULL),
    (345, 'Storm Pellet', '{R}', 'Storm Pellet deals 1 damage to any target. Storm', NULL, NULL),
    (346, 'Twin Spark', '{R}', 'Replicate {1}. Twin Spark deals 2 damage divided as you choose among any number of target creatures.', NULL, NULL),
    (347, 'Mirror Lesson', '{2}{U}', 'Draw a card. You may copy this spell.', NULL, NULL),
    (348, 'Copy Watcher', '{G}', 'Whenever you cast or copy an instant or sorcery spell, you gain 1 life.', 1, 1),
    (349, 'Cast Watcher', '{G}', 'Whenever you cast an instant or sorcery spell, you gain 1 life.', 1, 1);
INSERT INTO card_types VALUES (340, 'Instant'), (341, 'Sorcery'), (342, 'Creature'), (343, 'Instant'),
    (344, 'Sorcery'), (345, 'Instant'), (346, 'Instant'), (347, 'Sorcery'), (348, 'Creature'), (349, 'Creature');
INSERT INTO card_subtypes VALUES (342, 'Elemental'), (348, 'Elf'), (349, 'Elf');
INSERT INTO card_keywords VALUES (345, 'storm');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (346, 1, 'replicate', '{1}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, or_copy) VALUES
    (348, 1, 'cast', 'any', 'you', 'instant|sorcery', 1),
    (349, 1, 'cast', 'any', 'you', 'instant|sorcery', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_x, divided,
                          optional, unless_pays, ability_index) VALUES
    (340, 1, 'cast', 'damage', 3, 'creature', NULL, NULL, 1, NULL, NULL, 1),
    (341, 1, 'cast', 'damage', 0, 'any', NULL, 1, 1, NULL, NULL, 1),
    (342, 1, 'enters', 'damage', 2, 'permanent', 'creature|planeswalker', NULL, 1, NULL, NULL, 1),
    (343, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, 1),
    (343, 2, 'cast', 'copy_spell', 1, 'target_controller', NULL, NULL, NULL, 1, NULL, 1),
    (344, 1, 'cast', 'lose_life', 1, 'player', NULL, NULL, NULL, NULL, NULL, 1),
    (344, 2, 'cast', 'copy_spell', 1, 'target_controller', NULL, NULL, NULL, 1, '{1}', 1),
    (345, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, 1),
    (346, 1, 'cast', 'damage', 2, 'creature', NULL, NULL, 1, NULL, NULL, 1),
    (347, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1),
    (347, 2, 'cast', 'copy_spell', 1, 'you', NULL, NULL, NULL, 1, NULL, 1),
    (348, 1, 'triggered', 'gain_life', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1),
    (349, 1, 'triggered', 'gain_life', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1);

-- Fixture cards 420-428, Stage 7 part 4 (lane L): spell-count triggers, emblems and planeswalkers.
-- Drill Marshal (420) has a modal triggered ability; Hooked Glaive (421) attaches itself to the
-- token it creates; Tally Giant (422) reads the mana value of the spell cast and Tithe Collector
-- (423) the life gained. Wild Archivist (424) casts the card it exiles as its ability resolves and
-- makes the retrace and "gain control of those permanents" emblems; Tide Reader (425) handles a
-- library's top card, a whole library and two piles. Token Foundry (426) doubles tokens, a copy of
-- Sky Echo (427) becomes a token, and Apprentice Path (428) is a Class.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty) VALUES
    (420, 'Drill Marshal', '{1}{W}', 'Whenever you cast your second spell each turn, choose one — • Create a 1/1 white Squire creature token. • You gain 3 life.', 2, 2, NULL),
    (421, 'Hooked Glaive', '{1}', 'Equipped creature gets +2/+0. Whenever you cast your second spell each turn, create a 1/1 white Squire creature token. You may attach this Equipment to it. Equip {2}', NULL, NULL, NULL),
    (422, 'Tally Giant', '{3}{R}', 'Whenever you cast a noncreature spell, this creature deals damage equal to that spell''s mana value to any target.', 3, 3, NULL),
    (423, 'Tithe Collector', '{1}{B}', 'Whenever you gain life, target opponent loses that much life.', 1, 1, NULL),
    (424, 'Wild Archivist', '{2}{R}', '+1: Exile the top card of your library. You may cast that card. If you don''t, Wild Archivist deals 2 damage to each opponent. 0: Gain control of target artifact. −1: You get an emblem with "Instant and sorcery cards in your graveyard have retrace." −2: You get an emblem with "Whenever you cast a spell that targets one or more permanents, gain control of those permanents."', NULL, NULL, 4),
    (425, 'Tide Reader', '{1}{U}', '+1: Look at the top card of target player''s library. You may put that card on the bottom of that player''s library. 0: Separate all permanents target player controls into two piles. That player sacrifices all permanents in the pile of their choice. −1: Exile all cards from target player''s library, then that player shuffles their hand into their library.', NULL, NULL, 3),
    (426, 'Token Foundry', '{2}', 'If one or more tokens would be created under your control, twice that many of those tokens are created instead. {T}: Create a 1/1 white Squire creature token.', NULL, NULL, NULL),
    (427, 'Sky Echo', '{1}{W}', 'Flying. When you cast this spell, if you''ve cast another spell this turn, copy this spell.', 1, 1, NULL),
    (428, 'Apprentice Path', '{U}', 'When this Class enters, you gain 1 life. {1}: Level 2. When this Class becomes level 2, draw a card. {2}: Level 3. Whenever you cast a spell, you gain 2 life.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (420, 'Creature'), (421, 'Artifact'), (422, 'Creature'), (423, 'Creature'),
    (424, 'Planeswalker'), (425, 'Planeswalker'), (426, 'Artifact'), (427, 'Creature'), (428, 'Enchantment');
INSERT INTO card_subtypes VALUES (420, 'Soldier'), (421, 'Equipment'), (422, 'Giant'), (423, 'Cleric'),
    (427, 'Bird'), (428, 'Class');
INSERT INTO card_keywords VALUES (427, 'flying');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (420, 'triggered', 1, 1, 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness) VALUES
    (421, 1, 'adjust_stats', 'attached', 'adjust_stats', 2, 0),
    (426, 1, 'double_tokens', NULL, NULL, NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed, loyalty, level_up) VALUES
    (421, 1, '{2}', 0, 1, NULL, 0),
    (424, 1, '', 0, 0, 1, 0), (424, 2, '', 0, 0, 0, 0), (424, 3, '', 0, 0, -1, 0), (424, 4, '', 0, 0, -2, 0),
    (425, 1, '', 0, 0, 1, 0), (425, 2, '', 0, 0, 0, 0), (425, 3, '', 0, 0, -1, 0),
    (426, 1, '', 1, 0, NULL, 0),
    (428, 2, '{1}', 0, 1, NULL, 2), (428, 3, '{2}', 0, 1, NULL, 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, nth_this_turn, min_nth_this_turn,
                           granted, targets_permanent, class_level) VALUES
    (420, 1, 'cast', 'any', 'you', NULL, 2, 0, 0, 0, 0),
    (421, 2, 'cast', 'any', 'you', NULL, 2, 0, 0, 0, 0),
    (422, 1, 'cast', 'any', 'you', 'noncreature', 0, 0, 0, 0, 0),
    (423, 1, 'gains_life', 'any', 'you', NULL, 0, 0, 0, 0, 0),
    (424, 5, 'cast', 'any', 'you', NULL, 0, 0, 1, 1, 0),
    (427, 1, 'cast', 'self', 'you', NULL, 0, 2, 0, 0, 0),
    (428, 1, 'enters', 'self', 'any', NULL, 0, 0, 0, 0, 0),
    (428, 4, 'becomes_level', 'self', 'any', NULL, 0, 0, 0, 0, 2),
    (428, 5, 'cast', 'any', 'you', NULL, 0, 0, 0, 0, 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, mode, optional, condition, amount_from) VALUES
    (420, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, 109, 1, NULL, NULL, NULL),
    (420, 2, 'triggered', 'gain_life', 3, 'you', 1, NULL, NULL, 2, NULL, NULL, NULL),
    (421, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL, NULL, NULL, NULL),
    (421, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 109, NULL, NULL, NULL, NULL),
    (421, 2, 'triggered', 'attach', 0, 'created_token', 2, NULL, NULL, NULL, 1, NULL, NULL),
    (422, 1, 'triggered', 'damage', 0, 'any', 1, NULL, NULL, NULL, NULL, NULL, 'event_amount'),
    (423, 1, 'triggered', 'lose_life', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, 'event_amount'),
    (424, 1, 'activated', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 2, 'activated', 'cast_exiled', 0, 'you', 1, NULL, NULL, NULL, 1, NULL, NULL),
    (424, 3, 'activated', 'damage', 2, 'each_opponent', 1, NULL, NULL, NULL, NULL, 'if_you_didnt', NULL),
    (424, 1, 'activated', 'change_control', 0, 'permanent', 2, 'artifact', NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'activated', 'graveyard_retrace', 0, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'activated', 'create_emblem', 5, 'you', 4, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'triggered', 'change_control', 0, 'event_targets', 5, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 2, 'activated', 'top_to_bottom', 0, 'target_controller', 1, NULL, NULL, NULL, 1, NULL, NULL),
    (425, 1, 'activated', 'separate_piles', 0, 'player', 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 1, 'activated', 'exile_library', 0, 'player', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 2, 'activated', 'shuffle_hand_into_library', 0, 'target_controller', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (426, 1, 'activated', 'create_token', 1, 'you', 1, NULL, 109, NULL, NULL, NULL, NULL),
    (427, 1, 'triggered', 'copy_spell', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'activated', 'gain_level', 2, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'activated', 'gain_level', 3, 'none', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'draw', 1, 'you', 4, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'gain_life', 2, 'you', 5, NULL, NULL, NULL, NULL, NULL, NULL);
-- Fixture cards 380-393, Stage 7 part 4 (lane J): mana rocks and artifact abilities. Gambler's Idol
-- flips a coin; Sleeping Dynamo has "you may pay" and an intervening "if this is tapped"; Crumbling
-- Outpost goes when another land is played; Warding Band gives its controller protection from
-- everything and counts its own counters; Prism Battery and Spark Cell turn charge counters into
-- mana; Twinned Relic chooses between a targeted and an untargeted mode and makes mana that can't
-- pay for nonartifact spells; Duelist's Charm sees combat damage and pumps the equipped creature;
-- Cinder Savant adds mana equal to its power once a turn; Trailblazer has exhaust abilities; Echo
-- Lodestone imprints; Flint Opal needs a land card discarded; Tide Lantern untaps X target lands;
-- Brass Cog reads the X of its activation cost.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (380, 'Gambler''s Idol', '{1}',
         'At the beginning of your upkeep, flip a coin. If you lose the flip, this artifact deals 2 damage to you. If you win the flip, you gain 1 life. {T}: Add {C}{C}.',
         NULL, NULL),
    (381, 'Sleeping Dynamo', '{1}',
         'This artifact doesn''t untap during your untap step. At the beginning of your upkeep, you may pay {2}. If you do, untap this artifact. At the beginning of your draw step, if this artifact is tapped, it deals 1 damage to you. {T}: Add {C}{C}.',
         NULL, NULL),
    (382, 'Crumbling Outpost', '', 'When you play another land, sacrifice this land. {T}: Add {C}{C}.', NULL, NULL),
    (383, 'Warding Band', '{2}',
         'When this artifact enters, you gain protection from everything until your next turn. At the beginning of your upkeep, you lose 1 life for each dread counter on this artifact. {T}: Put a dread counter on this artifact, then draw a card for each dread counter on it.',
         NULL, NULL),
    (384, 'Prism Battery', '{2}',
         '{T}: Put a charge counter on this artifact. At the beginning of your first main phase, remove all charge counters from this artifact. Add one mana of any color for each charge counter removed this way.',
         NULL, NULL),
    (385, 'Twinned Relic', '{3}',
         'When this artifact enters, choose one - Draw two cards; or target creature gets -3/-3 until end of turn. {T}: Add {C}{C}. This mana can''t be spent to cast nonartifact spells.',
         NULL, NULL),
    (386, 'Duelist''s Charm', '{2}',
         'Whenever equipped creature deals combat damage, put a charge counter on this Equipment. Remove a charge counter from this Equipment: Equipped creature gets +1/+1 until end of turn. Equip {1}',
         NULL, NULL),
    (387, 'Cinder Savant', '{U}{R}',
         '{0}: Add X mana in any combination of {U} and/or {R}, where X is this creature''s power. Activate only during your turn and only once each turn.',
         2, 3),
    (388, 'Trailblazer', '{1}{G}',
         'Exhaust - {G}, {T}: Add three mana of any one color. Exhaust - {1}: Draw a card.', 2, 2),
    (389, 'Echo Lodestone', '{0}',
         'Imprint - When this artifact enters, you may exile a nonartifact, nonland card from your hand. {T}: Add one mana of any of the exiled card''s colors.',
         NULL, NULL),
    (390, 'Flint Opal', '{0}',
         'If this artifact would enter, you may discard a land card instead. If you do, put this artifact onto the battlefield. If you don''t, put it into its owner''s graveyard. {T}: Add one mana of any color.',
         NULL, NULL),
    (391, 'Tide Lantern', '{1}', '{X}, {T}: Untap X target lands.', NULL, NULL),
    (392, 'Brass Cog', '{1}', '{X}, {T}: You gain X life.', NULL, NULL),
    (393, 'Spark Cell', '{1}',
         '{T}: Put a charge counter on this artifact. At the beginning of your upkeep, remove all charge counters from this artifact. Add {R} for each charge counter removed this way.',
         NULL, NULL);
INSERT INTO card_types VALUES (380, 'Artifact'), (381, 'Artifact'), (382, 'Land'), (383, 'Artifact'), (384, 'Artifact'),
    (385, 'Artifact'), (386, 'Artifact'), (387, 'Creature'), (388, 'Creature'), (389, 'Artifact'), (390, 'Artifact'),
    (391, 'Artifact'), (392, 'Artifact'), (393, 'Artifact');
INSERT INTO card_subtypes VALUES (386, 'Equipment'), (387, 'Wizard'), (388, 'Scout');
UPDATE cards SET produces = '{C}{C}' WHERE id IN (380, 381, 382);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (381, 1, 'doesnt_untap', 'self');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (390, 1, 'discard_land_or_graveyard', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, tap_source, produces, condition, spend_restriction,
                                 variable, exhaust, once_per_turn) VALUES
    (385, 1, '', 1, '{C}{C}', NULL, 'not_nonartifact_spells', NULL, 0, 0),
    (387, 1, '{0}', 0, '{U}|{R}', 'your_turn', 'none', 'source_power', 0, 1),
    (388, 1, '{G}', 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}', NULL, 'none', NULL, 1, 0),
    (389, 1, '', 1, '{W}|{U}|{B}|{R}|{G}', NULL, 'none', 'imprinted_colors', 0, 0),
    (390, 1, '', 1, '{W}|{U}|{B}|{R}|{G}', NULL, 'none', NULL, 0, 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed, remove_counter_kind,
                                      remove_counter_count, exhaust) VALUES
    (383, 3, '', 1, 0, NULL, 0, 0),
    (384, 1, '', 1, 0, NULL, 0, 0),
    (386, 2, '', 0, 0, 'charge', 1, 0),
    (386, 3, '{1}', 0, 1, NULL, 0, 0),
    (388, 2, '{1}', 0, 0, NULL, 0, 1),
    (391, 1, '{X}', 1, 0, NULL, 0, 0),
    (392, 1, '{X}', 1, 0, NULL, 0, 0),
    (393, 1, '', 1, 0, NULL, 0, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, from_zone, if_source_matches) VALUES
    (380, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (381, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (381, 2, 'step_begins', 'any', 'you', 'draw', NULL, 'tapped'),
    (382, 1, 'plays_land', 'another', 'you', NULL, NULL, NULL),
    (383, 1, 'enters', 'self', 'any', NULL, NULL, NULL),
    (383, 2, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (384, 2, 'step_begins', 'any', 'you', 'main1', NULL, NULL),
    (385, 2, 'enters', 'self', 'any', NULL, NULL, NULL),
    (386, 1, 'deals_any_combat_damage', 'attached', 'any', NULL, NULL, NULL),
    (389, 2, 'enters', 'self', 'any', NULL, NULL, NULL),
    (393, 2, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, condition_filter,
                          mana, counter_kind, amount_from, until_your_next_turn, amount_x, targets_x, target_filter) VALUES
    (380, 1, 'triggered', 'flip_coin', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (380, 2, 'triggered', 'damage', 2, 'you', 1, 'lost_flip', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (380, 3, 'triggered', 'gain_life', 1, 'you', 1, 'won_flip', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 1, 'triggered', 'pay_mana', 0, 'you', 1, NULL, NULL, '{2}', NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 2, 'triggered', 'untap_source', 0, 'none', 1, 'if_you_did', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 1, 'triggered', 'damage', 1, 'you', 2, 'source_matches', 'tapped', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (382, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (383, 1, 'triggered', 'player_protection', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (383, 1, 'triggered', 'lose_life', 0, 'you', 2, NULL, NULL, NULL, 'dread', 'source_counters', NULL, NULL, NULL, NULL),
    (383, 1, 'activated', 'put_counters', 1, 'self', 3, NULL, NULL, NULL, 'dread', NULL, NULL, NULL, NULL, NULL),
    (383, 2, 'activated', 'draw', 0, 'you', 3, NULL, NULL, NULL, 'dread', 'source_counters', NULL, NULL, NULL, NULL),
    (384, 1, 'activated', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (384, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 2, NULL, NULL, '{W}|{U}|{B}|{R}|{G}', 'charge', NULL, NULL, NULL, NULL, NULL),
    (385, 2, 'triggered', 'draw', 2, 'you', 2, 'no_target_chosen', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (386, 1, 'triggered', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (386, 1, 'activated', 'attach', 0, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'you_control'),
    (388, 1, 'activated', 'draw', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (391, 1, 'activated', 'untap', 0, 'permanent', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1, 'land'),
    (392, 1, 'activated', 'gain_life', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL),
    (393, 1, 'activated', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (393, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 2, NULL, NULL, '{R}', 'charge', NULL, NULL, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, target_optional) VALUES
    (385, 1, 'triggered', 'apply_continuous', 0, 'creature', 2, 'adjust_stats', -3, -3, 1),
    (386, 1, 'activated', 'apply_continuous', 0, 'attached', 2, 'adjust_stats', 1, 1, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter, link)
    VALUES (389, 1, 'triggered', 'exile_chosen', 1, 'you', 2, 1, 'nonartifact nonland', 'exiled_with_source');
-- Original fixtures for the monarch, linked exile and blink (Stage 7 part 4, lane I).
-- Crown Bearer makes its controller the monarch; Throne Guard punishes attacking the monarch;
-- Court Jailer exiles until an opponent becomes the monarch; Royal Herald checks "if you're the
-- monarch"; Arena Mentor grants a trigger about one creature; Rallying Cry (a sorcery) grants a
-- once-per-damage-step trigger; Vault Warden leaves a token as large as the exiled card (367 is the
-- token); Flicker Adept blinks; Dusk Shepherd exiles until the next end step and checks who got the
-- card back; Fivefold Seal and Landbound Beast use domain; Tidewater Flat is a land with two basic
-- land types.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (360, 'Crown Bearer', '{1}{W}', 'When this creature enters, you become the monarch.', 2, 2),
    (361, 'Throne Guard', '{2}{R}', 'Whenever an opponent attacks you while you''re the monarch, this creature deals damage to that player equal to the number of cards in their hand.', 3, 3),
    (362, 'Court Jailer', '{2}{W}', 'When this creature enters, exile target creature an opponent controls until an opponent becomes the monarch.', 2, 2),
    (363, 'Royal Herald', '{1}{G}', 'Whenever this creature attacks, if you''re the monarch, you gain 2 life.', 2, 2),
    (364, 'Arena Mentor', '{1}{G}', 'At the beginning of combat on your turn, put a +1/+1 counter on target creature. Whenever that creature attacks the monarch this turn, it gains trample until end of turn.', 2, 2),
    (365, 'Rallying Cry', '{R}', 'Whenever one or more creatures you control deal combat damage to one or more players this turn, you gain 3 life.', NULL, NULL),
    (366, 'Vault Warden', '{1}{W}', 'When this creature enters, exile up to one target nonland permanent an opponent controls. When this creature leaves the battlefield, the exiled card''s owner creates an X/X blue Phantom creature token, where X is the mana value of the exiled card.', 2, 2),
    (367, 'Phantom', '', '', 0, 0),
    (368, 'Flicker Adept', '{1}{U}', 'When this creature enters, exile up to one other target permanent, then return that card to the battlefield under its owner''s control.', 1, 1),
    (369, 'Dusk Shepherd', '{1}{W}', 'Whenever this creature attacks, exile up to one other target nonland permanent. At the beginning of the next end step, return that card to the battlefield under its owner''s control. If it entered under your control, put a +1/+1 counter on this creature.', 2, 2),
    (370, 'Fivefold Seal', '{5}{U}', 'This spell costs {1} less to cast for each basic land type among lands you control.', NULL, NULL),
    (371, 'Landbound Beast', '{1}{G}', 'Landbound Beast''s power and toughness are each equal to the number of basic land types among lands you control.', 0, 0),
    (372, 'Tidewater Flat', '', '', NULL, NULL);
INSERT INTO card_types VALUES (360, 'Creature'), (361, 'Creature'), (362, 'Creature'), (363, 'Creature'),
    (364, 'Creature'), (365, 'Sorcery'), (366, 'Creature'), (367, 'Creature'), (368, 'Creature'), (369, 'Creature'),
    (370, 'Enchantment'), (371, 'Creature'), (372, 'Land');
INSERT INTO card_subtypes VALUES (360, 'Human'), (361, 'Giant'), (362, 'Human'), (363, 'Elf'), (364, 'Elf'),
    (366, 'Spirit'), (367, 'Phantom'), (368, 'Wizard'), (369, 'Dog'), (371, 'Beast'), (372, 'Plains'), (372, 'Island');
INSERT INTO token_cards (card_id, colors) VALUES (367, 'U');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES
    (370, 1, 'domain_cost_reduction', 'self'),
    (371, 1, 'stats_equal_domain', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, filter, granted, once_per_batch, monarch) VALUES
    (360, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (361, 1, 'player_attacks', 'any', 'opponent', NULL, NULL, 0, 0, 'you_attacked'),
    (362, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (363, 1, 'attacks', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (364, 1, 'step_begins', 'any', 'you', 'begin_combat', NULL, 0, 0, NULL),
    (364, 2, 'attacks', 'any', 'any', NULL, NULL, 1, 0, 'attacked'),
    (365, 1, 'deals_combat_damage', 'any', 'any', NULL, 'creature you_control', 1, 1, NULL),
    (366, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (366, 2, 'leaves_battlefield', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (368, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (369, 1, 'attacks', 'self', 'any', NULL, NULL, 0, 0, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, condition, amount_from, link, then_delayed, counter_kind, token_card_id,
                          continuous_operation, continuous_argument) VALUES
    (360, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (361, 1, 'triggered', 'damage', 0, 'opponent', 1, NULL, NULL, NULL, 'recipient_hand', NULL, NULL, NULL, NULL, NULL, NULL),
    (362, 1, 'triggered', 'exile', 0, 'creature', 1, 'opponent_controls', NULL, NULL, NULL, 'until_opponent_monarch', NULL, NULL, NULL, NULL, NULL),
    (363, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, 'monarch', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (364, 1, 'triggered', 'put_counters', 1, 'creature', 1, NULL, NULL, NULL, NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL),
    (364, 2, 'triggered', 'grant_trigger', 2, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (364, 1, 'triggered', 'apply_continuous', 0, 'event_object', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'grant_keyword', 'trample'),
    (365, 1, 'cast', 'grant_trigger', 1, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (365, 1, 'triggered', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (366, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', 1, NULL, NULL, 'exiled_with_source', NULL, NULL, NULL, NULL, NULL),
    (366, 1, 'triggered', 'create_linked_token', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 367, NULL, NULL),
    (368, 1, 'triggered', 'exile_return', 0, 'permanent', 1, 'another', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (369, 1, 'triggered', 'exile', 0, 'permanent', 1, 'another nonland', 1, NULL, NULL, NULL, 1, NULL, NULL, NULL, NULL),
    (369, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (369, 2, 'delayed', 'put_counters', 1, 'self', 1, NULL, NULL, 'it_returned_to_you', NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL);
-- Original fixtures for graveyard recursion and finishers (Stage 7 part 4, lane K).
-- Tide Returner has escape and "sacrifice it unless it escaped"; Stubborn Mite persist; Rooted
-- Giant shuffles itself into its owner's library from any graveyard arrival (and gains life when it
-- dies); Plague Fang and Venom Whelp have infect; Iron Returner is shuffled into its owner's library
-- instead of going to a graveyard; Unstoppable Ogre can't be countered; Spellproof Sentry has
-- protection from colored spells; Memory Keeper makes its owner shuffle their graveyard into their
-- library; Scrap Sifter counts the nonland cards it discards and has an ability activated from the
-- graveyard; Grave Opening lets its caster play from the graveyard for the turn and exiles what
-- would go there; Blank Dart is a colorless spell and Thorn Dart a green one.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (400, 'Tide Returner', '{1}{U}', 'When this creature enters, sacrifice it unless it escaped. Whenever this creature enters or attacks, you gain 1 life. Escape—{U}{U}, Exile two other cards from your graveyard.', 3, 3),
    (401, 'Stubborn Mite', '{1}{G}', 'Persist', 2, 2),
    (402, 'Rooted Giant', '{3}{G}', 'When this creature dies, you gain 2 life. When this card is put into a graveyard from anywhere, shuffle it into its owner''s library.', 5, 5),
    (403, 'Plague Fang', '{1}{B}', 'Infect', 2, 2),
    (404, 'Iron Returner', '{4}', 'If this card would be put into a graveyard from anywhere, reveal it and shuffle it into its owner''s library instead.', 4, 4),
    (405, 'Unstoppable Ogre', '{2}{R}', 'This spell can''t be countered.', 3, 3),
    (406, 'Spellproof Sentry', '{1}{W}', 'Protection from spells that are one or more colors', 2, 2),
    (407, 'Memory Keeper', '{2}{U}', 'When this card is put into a graveyard from anywhere, its owner shuffles their graveyard into their library.', 2, 2),
    (408, 'Scrap Sifter', '{1}{R}', 'When this creature enters, discard two cards, then draw two cards. For each nonland card discarded this way, create a 1/1 white Squire creature token. {2}{R}, Exile this card from your graveyard: Create a 1/1 white Squire creature token.', 2, 2),
    (409, 'Grave Opening', '{1}{B}', 'Until end of turn, you may play lands and cast spells from your graveyard. If a card would be put into your graveyard from anywhere this turn, exile that card instead.', NULL, NULL),
    (410, 'Blank Dart', '{2}', 'Blank Dart deals 2 damage to any target.', NULL, NULL),
    (411, 'Venom Whelp', '{2}{B}', 'Infect. When this creature enters, it deals 1 damage to any target.', 1, 1),
    (412, 'Thorn Dart', '{G}', 'Thorn Dart deals 2 damage to target creature.', NULL, NULL);
INSERT INTO card_types VALUES (400, 'Creature'), (401, 'Creature'), (402, 'Creature'), (403, 'Creature'),
    (404, 'Artifact'), (404, 'Creature'), (405, 'Creature'), (406, 'Creature'), (407, 'Creature'),
    (408, 'Creature'), (409, 'Sorcery'), (410, 'Instant'), (411, 'Creature'), (412, 'Instant');
INSERT INTO card_subtypes VALUES (400, 'Elemental'), (401, 'Insect'), (402, 'Treefolk'), (403, 'Snake'),
    (404, 'Golem'), (405, 'Ogre'), (406, 'Soldier'), (407, 'Wizard'), (408, 'Goblin'), (411, 'Snake');
INSERT INTO card_keywords VALUES (401, 'persist'), (403, 'infect'), (411, 'infect'), (405, 'cant_be_countered'),
    (406, 'protection_from_colored_spells');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles) VALUES (400, '{U}{U}', 0, 2);
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (404, 1, 'shuffle_into_library_instead');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard) VALUES (408, 1, '{2}{R}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (400, 1, 'enters', 'self', NULL), (400, 2, 'enters', 'self', NULL), (400, 3, 'attacks', 'self', NULL),
    (402, 1, 'leaves_battlefield', 'self', 'graveyard'), (402, 2, 'put_into_graveyard', 'self', NULL),
    (407, 1, 'put_into_graveyard', 'self', NULL),
    (408, 1, 'enters', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, amount_from,
                          token_card_id) VALUES
    (400, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, 'not_escaped', NULL, NULL),
    (400, 1, 'triggered', 'gain_life', 1, 'you', 2, NULL, NULL, NULL),
    (400, 1, 'triggered', 'gain_life', 1, 'you', 3, NULL, NULL, NULL),
    (402, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL),
    (402, 1, 'triggered', 'shuffle_it_into_library', 0, 'none', 2, NULL, NULL, NULL),
    (407, 1, 'triggered', 'owner_shuffles_graveyard', 0, 'none', 1, NULL, NULL, NULL),
    (408, 1, 'triggered', 'discard', 2, 'you', 1, NULL, NULL, NULL),
    (408, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL, NULL),
    (408, 3, 'triggered', 'create_token', 0, 'you', 1, NULL, 'discarded_nonland', 109),
    (408, 1, 'activated', 'create_token', 1, 'you', 1, NULL, NULL, 109),
    (409, 1, 'cast', 'play_from_graveyard', 0, 'you', 1, NULL, NULL, NULL),
    (409, 2, 'cast', 'exile_instead_of_graveyard', 0, 'you', 1, NULL, NULL, NULL),
    (410, 1, 'cast', 'damage', 2, 'any', 1, NULL, NULL, NULL),
    (411, 1, 'enters', 'damage', 1, 'any', 1, NULL, NULL, NULL),
    (412, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL);

-- Original fixtures for abilities from hand, Lhurgoyfs and voting (Stage 7 part 5, lane O).
-- Mossgate Shrine has a channel ability that costs {1} less for each legendary creature you
-- control; Elder Warden is a legendary creature and Plain Warden isn't. Grave Lurker's power and
-- toughness count card types in all graveyards; Ember Lurker's Lhurgoyfs deal damage equal to
-- their power as they enter; Deep Lurker mills that many cards when it deals combat damage and may
-- take a creature card from among them; Council Verdict exiles the permanents with the most votes.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (480, 'Mossgate Shrine', '', '{T}: Add {G}. Channel — {2}{G}, Discard this card: You gain 4 life. This ability costs {1} less to activate for each legendary creature you control.', NULL, NULL, '{G}'),
    (481, 'Elder Warden', '{1}{W}', '', 2, 2, NULL),
    (482, 'Plain Warden', '{1}{W}', '', 2, 2, NULL),
    (483, 'Grave Lurker', '{1}{G}', 'Grave Lurker''s power is equal to the number of card types among cards in all graveyards and its toughness is equal to that number plus 1.', 0, 1, NULL),
    (484, 'Ember Lurker', '{3}{R}', 'Ember Lurker''s power is equal to the number of card types among cards in all graveyards and its toughness is equal to that number plus 1. Whenever this creature or another Lhurgoyf creature you control enters, that creature deals damage equal to its power to any target.', 0, 1, NULL),
    (485, 'Deep Lurker', '{2}{B}', 'Deathtouch, lifelink. Whenever this creature deals combat damage to a player, you may mill that many cards. If you do, you may put a creature card from among them into your hand.', 2, 3, NULL),
    (486, 'Council Verdict', '{1}{W}{W}', 'Starting with you, each player votes for a nonland permanent you don''t control. Exile each permanent with the most votes or tied for most votes.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (480, 'Land'), (481, 'Creature'), (482, 'Creature'), (483, 'Creature'),
    (484, 'Creature'), (485, 'Creature'), (486, 'Sorcery');
INSERT INTO card_supertypes VALUES (480, 'Legendary'), (481, 'Legendary');
INSERT INTO card_subtypes VALUES (481, 'Human'), (482, 'Human'), (483, 'Lhurgoyf'), (484, 'Lhurgoyf'),
    (485, 'Lhurgoyf');
INSERT INTO card_keywords VALUES (485, 'deathtouch'), (485, 'lifelink');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter) VALUES
    (480, 1, '{2}{G}', 1, 'legendary creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount) VALUES
    (483, 1, 'stats_equal_graveyard_types', 'self', 1),
    (484, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (484, 1, 'enters', 'any', 'Lhurgoyf creature you_control'),
    (485, 1, 'deals_combat_damage', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, look_take,
                          look_filter, look_optional, look_rest, optional, choice_filter) VALUES
    (480, 1, 'activated', 'gain_life', 4, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (484, 1, 'triggered', 'event_object_damage', 0, 'any', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (485, 1, 'triggered', 'look_take', 0, 'you', 1, 'event_amount', 1, 'creature', 1, 'mill', 1, NULL),
    (486, 1, 'cast', 'vote_exile', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, 'nonland');
-- Stage 7 part 5 (lane M): Auras, "For Mirrodin!" and the cleanup-step sacrifice. Fixture cards
-- 440-445 (tests/aura_tests.cpp). 444 is a token.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (440, 'Grave Tether', '{1}{B}', 'Enchant creature card in a graveyard. When this Aura enters, if it''s on the battlefield, return enchanted creature card to the battlefield under your control and attach this Aura to it. When this Aura leaves the battlefield, that creature''s controller sacrifices it. Enchanted creature gets -1/-0.', NULL, NULL),
    (441, 'Binding Glow', '{W}', 'Enchant creature. Enchanted creature gets +2/+2 and has flying.', NULL, NULL),
    (442, 'Night Summons', '{2}{B}', 'You may cast this spell as though it had flash. If you cast it any time a sorcery couldn''t have been cast, the controller of the permanent it becomes sacrifices it at the beginning of the next cleanup step. When this enchantment enters, it becomes an Aura; put target creature card from a graveyard onto the battlefield under your control and attach this to it. When this enchantment leaves the battlefield, that creature''s controller sacrifices it.', NULL, NULL),
    (443, 'Rally Lens', '{1}', 'When this Equipment enters, create a 2/2 red Rebel creature token, then attach this to it. Whenever equipped creature and at least one other creature attack, draw a card. Equip {1}', NULL, NULL),
    (444, 'Rally Rebel', '', '', 2, 2),
    (445, 'Ally Ward', '{U}', 'Enchant creature you control. Enchanted creature has hexproof.', NULL, NULL);
INSERT INTO card_types VALUES (440, 'Enchantment'), (441, 'Enchantment'), (442, 'Enchantment'), (443, 'Artifact'),
    (444, 'Creature'), (445, 'Enchantment');
INSERT INTO card_subtypes VALUES (440, 'Aura'), (441, 'Aura'), (443, 'Equipment'), (444, 'Rebel'), (445, 'Aura');
INSERT INTO card_keywords VALUES (442, 'flash_sacrifice');
INSERT INTO token_cards (card_id, colors) VALUES (444, 'R');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (443, 1, '{1}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_attackers) VALUES
    (440, 1, 'enters', 'self', 0), (440, 2, 'leaves_battlefield', 'self', 0),
    (442, 1, 'enters', 'self', 0), (442, 2, 'leaves_battlefield', 'self', 0),
    (443, 1, 'enters', 'self', 0), (443, 2, 'attacks', 'attached', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (440, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, -1, 0),
    (441, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 2),
    (441, 2, 'grant_keyword', 'attached', 'grant_keyword', 'flying', NULL, NULL),
    (445, 1, 'grant_keyword', 'attached', 'grant_keyword', 'hexproof', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (440, 1, 'cast', 'enchant', 0, 'graveyard_creature', 1, NULL, NULL),
    (440, 1, 'triggered', 'return_and_attach', 0, 'none', 1, NULL, NULL),
    (440, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2, NULL, NULL),
    (441, 1, 'cast', 'enchant', 0, 'creature', 1, NULL, NULL),
    (442, 1, 'triggered', 'return_and_attach', 0, 'graveyard_creature', 1, NULL, NULL),
    (442, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2, NULL, NULL),
    (443, 1, 'triggered', 'create_token_attach', 1, 'you', 1, NULL, 444),
    (443, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL),
    (443, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
    (445, 1, 'cast', 'enchant', 0, 'creature', 1, 'you_control', NULL);
-- Original fixtures for Sagas and modal triggered and activated abilities (Stage 7 part 5, lane N).
-- Tale of Trials and Short Tale are Sagas (the last chapter of Tale of Trials targets); Lore Quill
-- puts lore counters on a permanent; Choosing Raider has a modal attack trigger with a targeted
-- mode; Twofold Herald a "choose one or both" enters trigger (an older trigger event); Mode Engine
-- a modal activated ability; Binding Choice a modal trigger whose modes all need a target;
-- Mirror Lens makes a hasty token copy that is sacrificed at the next end step; Ember Dancer adds
-- mana that lasts until end of combat.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (460, 'Tale of Trials', '{1}{W}', '(As this Saga enters and after your draw step, add a lore counter.) I — You gain 1 life. II — You gain 2 life. III — Tale of Trials deals 2 damage to target creature.', NULL, NULL),
    (461, 'Lore Quill', '{1}', '{0}: Put two lore counters on target permanent.', NULL, NULL),
    (462, 'Choosing Raider', '{1}{R}', 'Whenever this creature attacks, choose one — You gain 2 life; or this creature deals 1 damage to any target.', 2, 2),
    (463, 'Twofold Herald', '{2}{U}', 'When this creature enters, choose one or both — Draw a card; and/or you gain 3 life.', 1, 1),
    (464, 'Mode Engine', '{2}', '{1}: Choose one — You gain 1 life; or Mode Engine deals 1 damage to target player.', NULL, NULL),
    (465, 'Mirror Lens', '{1}', '{T}: Create a token that''s a copy of target nonlegendary creature you control, except it has haste. Sacrifice it at the beginning of the next end step.', NULL, NULL),
    (466, 'Ember Dancer', '{1}{R}', 'Whenever this creature attacks, add {R}{R}. This mana lasts until end of combat.', 1, 1),
    (467, 'Binding Choice', '{2}{W}', 'When this creature enters, choose one — Destroy target creature an opponent controls; or tap target creature an opponent controls.', 2, 2),
    (468, 'Short Tale', '{G}', '(As this Saga enters and after your draw step, add a lore counter.) I — Draw a card. II — You gain 2 life.', NULL, NULL);
INSERT INTO card_types VALUES (460, 'Enchantment'), (461, 'Artifact'), (462, 'Creature'), (463, 'Creature'),
    (464, 'Artifact'), (465, 'Artifact'), (466, 'Creature'), (467, 'Creature'), (468, 'Enchantment');
INSERT INTO card_subtypes VALUES (460, 'Saga'), (462, 'Human'), (462, 'Warrior'), (463, 'Wizard'), (466, 'Human'),
    (467, 'Cleric'), (468, 'Saga');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (461, 1, '{0}', 0), (464, 1, '{1}', 0), (465, 1, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (460, 1, 'chapter', 'self', 1), (460, 2, 'chapter', 'self', 2), (460, 3, 'chapter', 'self', 3),
    (468, 1, 'chapter', 'self', 1), (468, 2, 'chapter', 'self', 2),
    (462, 1, 'attacks', 'self', 0), (466, 1, 'attacks', 'self', 0), (467, 1, 'enters', 'self', 0);
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES
    (462, 'triggered', 1, 1, 1), (463, 'enters', 1, 1, 2), (464, 'activated', 1, 1, 1), (467, 'triggered', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, counter_kind,
                          target_filter, mana, mana_until_end_of_combat, then_gains, then_delayed) VALUES
    (460, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (460, 1, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (460, 1, 'triggered', 'damage', 2, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (468, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (468, 1, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (461, 1, 'activated', 'put_counters', 2, 'permanent', 1, NULL, 'lore', NULL, NULL, NULL, NULL, NULL),
    (462, 1, 'triggered', 'gain_life', 2, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (462, 2, 'triggered', 'damage', 1, 'any', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (463, 1, 'enters', 'draw', 1, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (463, 2, 'enters', 'gain_life', 3, 'you', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (464, 1, 'activated', 'gain_life', 1, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (464, 2, 'activated', 'damage', 1, 'player', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (465, 1, 'activated', 'create_token_copy', 0, 'creature', 1, NULL, NULL, 'nonlegendary you_control', NULL, NULL,
         'haste', 1),
    (465, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (466, 1, 'triggered', 'add_mana', 0, 'you', 1, NULL, NULL, NULL, '{R}{R}', 1, NULL, NULL),
    (467, 1, 'triggered', 'destroy', 0, 'creature', 1, 1, NULL, 'opponent_controls', NULL, NULL, NULL, NULL),
    (467, 2, 'triggered', 'tap', 0, 'creature', 1, 2, NULL, 'opponent_controls', NULL, NULL, NULL, NULL);

-- Original fixtures for the remaining planeswalkers (Stage 7 part 6, lane P). Swap Rune exchanges
-- control of two creatures; Beast Mask changes a creature's creature types; Prism Shot, Hollow
-- Shot and Keen Shot use the 'colored', 'colorless' and keyword filter terms.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (500, 'Swap Rune', '{1}{U}', 'Exchange control of target creature you control and target creature an opponent controls.', NULL, NULL),
    (501, 'Beast Mask', '{G}', 'Target creature becomes a Beast in addition to its other types until end of turn. (It loses its other creature types.)', NULL, NULL),
    (502, 'Prism Shot', '{R}', 'Prism Shot deals 2 damage to target creature that''s one or more colors.', NULL, NULL),
    (503, 'Hollow Shot', '{R}', 'Hollow Shot deals 2 damage to target colorless creature.', NULL, NULL),
    (504, 'Keen Shot', '{R}', 'Keen Shot deals 2 damage to target creature with trample or haste.', NULL, NULL);
INSERT INTO card_types VALUES (500, 'Sorcery'), (501, 'Instant'), (502, 'Instant'), (503, 'Instant'), (504, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (500, 1, 'cast', 'exchange_control', 0, 'creature', 1, 'you_control', NULL, NULL),
    (500, 2, 'cast', 'exchange_control', 0, 'creature', 1, 'opponent_controls', NULL, NULL),
    (501, 1, 'cast', 'apply_continuous', 0, 'creature', 1, NULL, 'set_creature_types', 'Beast'),
    (502, 1, 'cast', 'damage', 2, 'creature', 1, 'colored', NULL, NULL),
    (503, 1, 'cast', 'damage', 2, 'creature', 1, 'colorless', NULL, NULL),
    (504, 1, 'cast', 'damage', 2, 'creature', 1, 'trample|haste', NULL, NULL);
-- Deep Vault: a search for any number of cards, into exile, that may then be cast.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (505, 'Deep Vault', '{2}{U}', 'Search your library for any number of artifact cards, exile them, then shuffle. You may cast those cards this turn.', NULL, NULL);
INSERT INTO card_types VALUES (505, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination,
                          then_play) VALUES
    (505, 1, 'cast', 'search_library', -1, 'you', 'Artifact', 'exile', 'cast');
-- Offering Pyre: a mandatory sacrifice, then "When you do" reading the sacrificed creature.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (506, 'Offering Pyre', '{2}', '{1}: Sacrifice a creature. When you do, Offering Pyre deals X damage to any target, where X is that creature''s power. If the sacrificed creature was a Warrior, you gain X life.', NULL, NULL);
INSERT INTO card_types VALUES (506, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (506, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter, condition,
                          condition_filter, amount_from) VALUES
    (506, 1, 'activated', 'sacrifice', 1, 'you', 1, 'creature', NULL, NULL, NULL),
    (506, 2, 'activated', 'reflexive_trigger', 1, 'none', 1, NULL, 'if_you_did', NULL, NULL),
    (506, 1, 'reflexive', 'damage', 0, 'any', 1, NULL, NULL, NULL, 'event_amount'),
    (506, 2, 'reflexive', 'gain_life', 0, 'you', 1, NULL, 'sacrificed_matches', 'Warrior', 'event_amount');
-- Ember Chanter: a triggered mana ability. Ward Sage: a planeswalker whose emblem gives a keyword.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty) VALUES
    (507, 'Ember Chanter', '{1}{R}', 'Whenever you tap a Mountain for mana, add an additional {R}{R}.', NULL, NULL, NULL),
    (508, 'Ward Sage', '{2}{U}', '−1: You get an emblem with "Artifacts you control have hexproof."', NULL, NULL, 3);
INSERT INTO card_types VALUES (507, 'Enchantment'), (508, 'Planeswalker');
INSERT INTO card_static_abilities (card_id, position, effect, object_filter, mana) VALUES
    (507, 1, 'extra_mana_when_tapped', 'Mountain', '{R}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES (508, 1, '', -1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (508, 1, 'activated', 'emblem_grant_keyword', 0, 'you', 1, 'artifact', 'grant_keyword', 'hexproof');

-- Stage 7 part 6 (lane Q) fixtures: classic spells and creatures (tests/classic_spell_tests.cpp).
-- Retrace Totem: graveyard instants and sorceries have retrace. Escape Hatch: graveyard creature
-- cards have escape (exile two others). Hush Warden: opponents can't cast spells during your turn.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (520, 'Retrace Totem', '{2}', 'Instant and sorcery cards in your graveyard have retrace.', NULL, NULL),
    (521, 'Escape Hatch', '{1}{B}', 'Each creature card in your graveyard has escape. The escape cost is equal to the card''s mana cost plus exile two other cards from your graveyard.', NULL, NULL),
    (522, 'Hush Warden', '{1}{W}', 'Your opponents can''t cast spells during your turn.', 2, 2);
INSERT INTO card_types VALUES (520, 'Artifact'), (521, 'Enchantment'), (522, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, amount, player, condition) VALUES
    (520, 1, 'grant_retrace', 'instant nonland|sorcery nonland', 0, NULL, NULL),
    (521, 1, 'grant_escape', 'creature nonland', 2, NULL, NULL),
    (522, 1, 'cant_cast_spells', NULL, 0, 'opponent', 'your_turn');

-- Stage 7 part 6 (lane R) fixtures: Equipment and attachments (tests/equipment_extra_tests.cpp).
-- Tallying Plate: +1/+0 for each creature you control. Grafting Hook: reconfigure. Waking Totem:
-- gains a mana ability. Tuskbreaker: destroys a creature it deals combat damage to.
-- Trinket Call: an exact mana cost in a search filter.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (540, 'Tallying Plate', '{2}', 'Equipped creature gets +1/+0 for each creature you control. Equip {1}', NULL, NULL),
    (541, 'Grafting Hook', '{1}', 'Equipped creature gets +1/+1. Reconfigure {1}', 1, 1),
    (542, 'Waking Totem', '{1}', '{1}: This artifact gains "{T}: Add {G}."', NULL, NULL),
    (543, 'Tuskbreaker', '{3}{G}', 'Whenever this creature deals combat damage to a creature, destroy that creature.', 3, 3),
    (544, 'Trinket Call', '{U}', 'Search your library for an artifact card with mana cost {1}, reveal it, put it into your hand, then shuffle.', NULL, NULL);
INSERT INTO card_types VALUES (540, 'Artifact'), (541, 'Artifact'), (541, 'Creature'), (542, 'Artifact'),
    (543, 'Creature'), (544, 'Sorcery');
INSERT INTO card_subtypes VALUES (540, 'Equipment'), (541, 'Equipment'), (541, 'Insect'), (543, 'Boar');
INSERT INTO card_keywords VALUES (541, 'reconfigure');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, object_filter) VALUES
    (540, 1, 'adjust_stats', 'attached', 'adjust_stats_per_count', 1, 0, 'creature you_control'),
    (541, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 1, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, condition) VALUES
    (540, 1, '{1}', 1, NULL), (541, 1, '{1}', 1, NULL), (541, 2, '{1}', 1, 'attached'), (542, 1, '{1}', 0, NULL);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, gained) VALUES (542, 2, '{G}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (543, 1, 'deals_combat_damage_to_creature', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_filter, search_destination) VALUES
    (540, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL),
    (541, 1, 'activated', 'attach', 0, 'creature', 1, 'another you_control', NULL, NULL),
    (541, 1, 'activated', 'unattach', 0, 'none', 2, NULL, NULL, NULL),
    (542, 1, 'activated', 'gain_ability', 1, 'self', 1, NULL, NULL, NULL),
    (543, 1, 'triggered', 'destroy', 0, 'event_object', 1, NULL, NULL, NULL),
    (544, 1, 'cast', 'search_library', 0, 'you', 1, NULL, 'artifact cost={1}', 'hand');

-- Stage 7 part 6 (lane S) fixtures: copy effects (tests/copy_token_tests.cpp).
-- Mirror Mimic: enters as a copy of a creature. Grave Mimic: as a copy of a creature card in a
-- graveyard, keeping its name, stats and subtypes, and exiles that card. Copy Lantern: becomes a
-- copy of a creature until end of turn. Swap Image: one creature becomes a copy of another. Echo
-- Beast: a token copy of itself, an artifact too, as it dies. Glade Gate: enters tapped unless you
-- control a Forest or an Island.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (560, 'Mirror Mimic', '{2}{U}', 'You may have this creature enter as a copy of any creature on the battlefield.', 0, 0),
    (561, 'Grave Mimic', '{3}{B}', 'You may have this creature enter as a copy of a creature card in your graveyard, except its name is Grave Mimic and it''s a 3/3 Zombie in addition to its other types. When you do, exile that card.', 3, 3),
    (562, 'Copy Lantern', '{2}', '{1}: This artifact becomes a copy of target creature until end of turn.', NULL, NULL),
    (563, 'Swap Image', '{1}{U}', 'Target creature you control becomes a copy of another target creature until end of turn.', NULL, NULL),
    (564, 'Echo Beast', '{3}{G}', 'When this creature dies, if it''s not a token, create a token that''s a copy of it, except it''s an artifact in addition to its other types.', 3, 3),
    (565, 'Glade Gate', '', 'This land enters tapped unless you control a Forest or an Island. {T}: Add {G}.', NULL, NULL);
INSERT INTO card_types VALUES (560, 'Creature'), (561, 'Creature'), (562, 'Artifact'), (563, 'Instant'),
    (564, 'Creature'), (565, 'Land');
INSERT INTO card_subtypes VALUES (560, 'Shapeshifter'), (561, 'Zombie'), (564, 'Beast');
INSERT INTO card_copy_entries (card_id, copy_from, filter, keep_name, keep_stats, add_own_subtypes, exile_copied) VALUES
    (560, 'battlefield', 'creature', 0, 0, 0, 0),
    (561, 'graveyard', 'creature you_control', 1, 1, 1, 1);
INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (565, 1, 'enter_tapped_unless_control_subtype', 'Forest|Island');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (565, 1, '{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (562, 1, '{1}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone) VALUES
    (564, 1, 'put_into_graveyard', 'self', 'nontoken', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_group, copy_add_type) VALUES
    (562, 1, 'activated', 'become_copy', 0, 'creature', 1, NULL, NULL, NULL),
    (563, 1, 'cast', 'become_copy', 1, 'creature', 1, 'you_control', 1, NULL),
    (563, 2, 'cast', 'become_copy', 0, 'creature', 1, NULL, 1, NULL),
    (564, 1, 'triggered', 'create_token_copy', 0, 'self', 1, NULL, NULL, 'Artifact');

-- Stage 7 part 6 (lane T) fixtures: creatures with counters, triggers and small statics
-- (tests/creature_trigger_tests.cpp).
-- Brood Kicker: kicker {2}; "if it was kicked" on its cast trigger (gain 2 life) and its enters
-- trigger (a 1/1 token copy of it). Backup Squire: a +1/+1 counter on target creature; if that's
-- another creature, it gains flying until end of turn. Void Sprite: devoid.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (580, 'Brood Kicker', '{1}{G}', 'Kicker {2}. When you cast this spell, if it was kicked, you gain 2 life. When this creature enters, if it was kicked, create a 1/1 token copy of it.', 3, 3),
    (581, 'Backup Squire', '{1}{W}', 'When this creature enters, put a +1/+1 counter on target creature. If that''s another creature, it gains flying until end of turn.', 2, 2),
    (582, 'Void Sprite', '{U}', 'Devoid', 1, 1);
INSERT INTO card_types VALUES (580, 'Creature'), (581, 'Creature'), (582, 'Creature');
INSERT INTO card_keywords VALUES (582, 'devoid');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (580, 1, 'kicker', '{2}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (580, 1, 'cast', 'self', 1),
    (580, 2, 'enters', 'self', 1),
    (581, 1, 'enters', 'self', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, condition,
                          continuous_operation, continuous_argument, copy_power, copy_toughness) VALUES
    (580, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (580, 1, 'triggered', 'create_token_copy', 0, 'self', 2, NULL, NULL, NULL, NULL, 1, 1),
    (581, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', NULL, NULL, NULL, NULL, NULL),
    (581, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'another_target', 'grant_keyword',
         'flying', NULL, NULL);
-- Energy (lane T): Charge Cell gives {E}{E} as it enters. Arc Release: "You get {E}, then you may pay
-- any amount of {E}. This deals that much damage to any target." Energy Tap: "You may pay {E}{E}. If
-- you do, draw a card."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (583, 'Charge Cell', '{1}', 'When this artifact enters, you get {E}{E}.', NULL, NULL),
    (584, 'Arc Release', '{R}', 'You get {E}, then you may pay any amount of {E}. This spell deals that much damage to any target.', NULL, NULL),
    (585, 'Energy Tap', '{U}', 'You may pay {E}{E}. If you do, draw a card.', NULL, NULL);
INSERT INTO card_types VALUES (583, 'Artifact'), (584, 'Instant'), (585, 'Sorcery');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (583, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, amount_from) VALUES
    (583, 1, 'triggered', 'get_energy', 2, 'you', 1, NULL, NULL),
    (584, 1, 'cast', 'get_energy', 1, 'you', 1, NULL, NULL),
    (584, 2, 'cast', 'pay_energy', 0, 'you', 1, NULL, NULL),
    (584, 3, 'cast', 'damage', 0, 'any', 1, NULL, 'energy_paid'),
    (585, 1, 'cast', 'pay_energy', 2, 'you', 1, NULL, NULL),
    (585, 2, 'cast', 'draw', 1, 'you', 1, 'if_you_did', NULL);
-- Boast and monstrosity (lane T). Boasting Brute: "Boast — Sacrifice another creature: This creature
-- deals damage equal to 1 plus the sacrificed creature's mana value to any target." Swollen Wurm:
-- "{1}: Monstrosity 2. When this creature becomes monstrous, you gain 3 life."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (586, 'Boasting Brute', '{1}{R}', 'Boast — Sacrifice another creature: This creature deals damage equal to 1 plus the sacrificed creature''s mana value to any target. (Activate only if this creature attacked this turn and only once each turn.)', 2, 2),
    (587, 'Swollen Wurm', '{G}', '{1}: Monstrosity 2. When this creature becomes monstrous, you gain 3 life.', 1, 1);
INSERT INTO card_types VALUES (586, 'Creature'), (587, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter, condition,
                                      once_each_turn) VALUES
    (586, 1, '', 'another', 'creature', 'attacked_this_turn', 1),
    (587, 1, '{1}', 'none', NULL, NULL, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (587, 2, 'becomes_monstrous', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (586, 1, 'activated', 'damage', 1, 'any', 1, 'plus_sacrificed'),
    (587, 1, 'activated', 'monstrosity', 2, 'self', 1, NULL),
    (587, 1, 'triggered', 'gain_life', 3, 'you', 2, NULL);
-- Lane T: Discard Muse: "Whenever you discard one or more cards, you gain 1 life." Delayed Spark:
-- "Exile the top card of your library. You may play that card until your next end step."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (588, 'Discard Muse', '{1}{B}', 'Whenever you discard one or more cards, you gain 1 life.', 1, 1),
    (589, 'Delayed Spark', '{R}', 'Exile the top card of your library. You may play that card until your next end step.', NULL, NULL);
INSERT INTO card_types VALUES (588, 'Creature'), (589, 'Sorcery');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, once_per_batch) VALUES
    (588, 1, 'discards', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play, then_play_until) VALUES
    (588, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL),
    (589, 1, 'cast', 'exile_library_top', 1, 'you', 1, 'play', 'your_next_end_step');
-- Lane T: Tinker's Patron: "Activated abilities of creatures you control cost {2} less to activate.
-- This effect can't reduce the mana in that cost to less than one mana."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (590, 'Tinker''s Patron', '{2}', 'Activated abilities of creatures you control cost {2} less to activate. This effect can''t reduce the mana in that cost to less than one mana.', NULL, NULL);
INSERT INTO card_types VALUES (590, 'Artifact');
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter)
    VALUES (590, 1, 'ability_cost_reduction', 2, 'creature');
-- Lane T: Pain Sponge: "Whenever this creature is dealt damage, it deals that much damage to target
-- opponent." Spiteful Imp: "Whenever another creature you control is dealt damage, target opponent can't gain
-- life for the rest of the game."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (591, 'Pain Sponge', '{1}{G}', 'Whenever this creature is dealt damage, it deals that much damage to target opponent.', 1, 5),
    (592, 'Spiteful Imp', '{B}', 'Whenever another creature you control is dealt damage, target opponent can''t gain life for the rest of the game.', 1, 1);
INSERT INTO card_types VALUES (591, 'Creature'), (592, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (591, 1, 'dealt_damage', 'self', NULL),
    (592, 1, 'dealt_damage', 'another', 'creature you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (591, 1, 'triggered', 'damage', 0, 'target_opponent', 1, 'event_amount'),
    (592, 1, 'triggered', 'no_life_gain', 0, 'target_opponent', 1, NULL);
-- Lane T: Trail Mule: "Whenever this creature attacks while saddled, you gain 2 life. Saddle 2"
-- (checked as the trigger resolves).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (593, 'Trail Mule', '{1}{G}', 'Whenever this creature attacks while saddled, you gain 2 life.
Saddle 2', 2, 2);
INSERT INTO card_types VALUES (593, 'Creature');
INSERT INTO card_subtypes VALUES (593, 'Mount');
INSERT INTO card_activated_abilities (card_id, ability_index, crew, saddle) VALUES (593, 2, 2, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (593, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (593, 1, 'triggered', 'gain_life', 2, 'you', 1, 'source_saddled'),
    (593, 1, 'activated', 'become_saddled', 0, 'self', 2, NULL);
-- Lane T: Embalmed Herald: "{T}: Add {W}{W}. Activate only if you control an artifact creature.
-- Embalm {1}{W} ({1}{W}, Exile this card from your graveyard: Create a token that's a copy of it,
-- except it's a white Zombie with no mana cost.)"
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (594, 'Embalmed Herald', '{2}{G}', '{T}: Add {W}{W}. Activate only if you control an artifact creature.
Embalm {1}{W}', 2, 3);
INSERT INTO card_types VALUES (594, 'Creature');
INSERT INTO card_subtypes VALUES (594, 'Human');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (594, 1, '{W}{W}', 'control_matching', 'artifact creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, from_graveyard)
    VALUES (594, 2, '{1}{W}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, copy_no_mana_cost,
                          copy_colors, copy_subtype)
    VALUES (594, 1, 'activated', 'create_token_copy', 0, 'self', 2, 1, 'W', 'Zombie');

-- Stage 7 part 6 (lane U) fixtures: named keyword mechanics (tests/keyword_mechanic_tests.cpp).
-- Volley Captain: "Multikicker {1}. This creature enters with a +1/+1 counter on it for each time it
-- was kicked. When it enters, it deals 1 damage to each of up to X targets, where X is the number of
-- times it was kicked." Squad Recruiter: "Squad {1}. When this creature enters, create that many
-- tokens that are copies of it." Scrap Sweep: "Destroy up to X target artifacts." Mob Boss: "When
-- this creature enters, choose up to X — • You gain 2 life. • Target opponent loses 2 life."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (600, 'Volley Captain', '{1}{R}', 'Multikicker {1}. This creature enters with a +1/+1 counter on it for each time it was kicked. When it enters, it deals 1 damage to each of up to X targets, where X is the number of times it was kicked.', 1, 1),
    (601, 'Squad Recruiter', '{2}', 'Squad {1}. When this creature enters, create that many tokens that are copies of it.', 1, 1),
    (602, 'Scrap Sweep', '{X}{R}', 'Destroy up to X target artifacts.', NULL, NULL),
    (603, 'Mob Boss', '{X}{B}', 'When this creature enters, choose up to X — • You gain 2 life. • Target opponent loses 2 life.', 2, 2);
INSERT INTO card_types VALUES (600, 'Creature'), (601, 'Artifact'), (601, 'Creature'), (602, 'Sorcery'), (603, 'Creature');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES
    (600, 1, 'multikicker', '{1}'),
    (601, 1, 'squad', '{1}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (600, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (600, 1, 'enters', 'self'),
    (601, 1, 'enters', 'self'),
    (603, 1, 'enters', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max, max_x) VALUES
    (603, 'triggered', 1, 0, 2, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, targets_x, amount_x, mode) VALUES
    (600, 1, 'triggered', 'damage', 1, 'any', 1, NULL, 1, 1, NULL, NULL),
    (601, 1, 'triggered', 'create_token_copy', 0, 'self', 1, NULL, NULL, NULL, 1, NULL),
    (602, 1, 'cast', 'destroy', 0, 'permanent', 1, 'artifact', 1, 1, NULL, NULL),
    (603, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, 1),
    (603, 2, 'triggered', 'lose_life', 2, 'target_opponent', 1, NULL, NULL, NULL, NULL, 2);
-- Lane U: Cascade Herald: "Cascade" (the loader adds its cast trigger).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (604, 'Cascade Herald', '{2}{R}', 'Cascade', 2, 2);
INSERT INTO card_types VALUES (604, 'Creature');
INSERT INTO card_keywords VALUES (604, 'cascade');

-- Lane U: Echo Familiar: "When this creature enters, if you cast it, copy target instant or sorcery
-- spell you control. You may choose new targets for the copy."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (605, 'Echo Familiar', '{1}{U}', 'When this creature enters, if you cast it, copy target instant or sorcery spell you control.', 1, 1);
INSERT INTO card_types VALUES (605, 'Creature');
INSERT INTO card_keywords VALUES (605, 'flash');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_cast) VALUES (605, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (605, 1, 'triggered', 'copy_spell', 1, 'spell', 1, 'instant you_control|sorcery you_control');
-- Lane U: Grave Patron: "Once during each of your turns, you may cast a creature spell with mana
-- value 2 or less from your graveyard."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (606, 'Grave Patron', '{1}{B}', 'Once during each of your turns, you may cast a creature spell with mana value 2 or less from your graveyard.', 2, 2);
INSERT INTO card_types VALUES (606, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition)
    VALUES (606, 1, 'grant_graveyard_cast', 'creature nonland mv<=2', 'your_turn');
-- Lane U: Tinker Savant: "Abilities you activate that aren't mana abilities cost {1} less to
-- activate. This effect can't reduce the mana in that cost to less than one mana."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (607, 'Tinker Savant', '{1}{R}', 'Abilities you activate that aren''t mana abilities cost {1} less to activate.', 1, 1);
INSERT INTO card_types VALUES (607, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (607, 1, 'ability_cost_reduction', 1);

-- Lane U: Ladder Squire: "Level up {1} / LEVEL 2-3: 3/3, protection from red / LEVEL 4+: 5/5".
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (608, 'Ladder Squire', '{W}', 'Level up {1}', 1, 1);
INSERT INTO card_types VALUES (608, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (608, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (608, 1, 'activated', 'put_counters', 1, 'self', 1, 'level');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count, condition_max) VALUES
    (608, 1, 'adjust_stats', 'self', 'set_stats', NULL, 3, 3, 'level', 2, 3),
    (608, 2, 'grant_keyword', 'self', 'grant_protection', 'R', NULL, NULL, 'level', 2, 3),
    (608, 3, 'adjust_stats', 'self', 'set_stats', NULL, 5, 5, 'level', 4, NULL);

-- Lane U: Scrap Colossus: "Improvise" (each artifact tapped while casting it pays for {1}).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (609, 'Scrap Colossus', '{4}{U}', 'Improvise', 5, 5);
INSERT INTO card_types VALUES (609, 'Artifact'), (609, 'Creature');
INSERT INTO card_keywords VALUES (609, 'improvise');

-- Lane U: Blink Courier: "Warp {U}" (cast from your hand for {U}: exiled at the beginning of the
-- next end step; you may cast it from exile on a later turn).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (610, 'Blink Courier', '{2}{U}', 'Warp {U}', 2, 2);
INSERT INTO card_types VALUES (610, 'Creature');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (610, 1, 'warp', '{U}');

-- Lane U: Patient Scheme: "Patient Scheme deals 3 damage to target player. Plot {R}"
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (611, 'Patient Scheme', '{2}{R}', 'Patient Scheme deals 3 damage to target player. Plot {R}');
INSERT INTO card_types VALUES (611, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (611, 1, 'plot', '{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (611, 1, 'cast', 'damage', 3, 'player', 1);

-- Lane U: Sudden Insight: "Draw two cards. Miracle {U}"
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (612, 'Sudden Insight', '{4}{U}', 'Draw two cards. Miracle {U}');
INSERT INTO card_types VALUES (612, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (612, 1, 'miracle', '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (612, 1, 'cast', 'draw', 2, 'you', 1);

-- Lane V (entry choices, rule 614.12): fixture cards 620-623.
-- Chosen Warden: "As this creature enters, choose a player. This creature has protection from the
-- chosen player."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (620, 'Chosen Warden', '{1}{W}', 'As this creature enters, choose a player. This creature has protection from the chosen player.', 2, 2);
INSERT INTO card_types VALUES (620, 'Creature');
INSERT INTO card_entry_choices (card_id, kind) VALUES (620, 'player');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (620, 1, 'grant_keyword', 'self', 'grant_protection', 'chosen_player');

-- Name Lock: "As this artifact enters, choose a nonland card name. Activated abilities of sources
-- with the chosen name can't be activated."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (621, 'Name Lock', '{1}', 'As this artifact enters, choose a nonland card name. Activated abilities of sources with the chosen name can''t be activated.');
INSERT INTO card_types VALUES (621, 'Artifact');
INSERT INTO card_entry_choices (card_id, kind, name_filter) VALUES (621, 'card_name', 'nonland');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (621, 1, 'cant_activate_named');

-- Toll Keeper: "As this creature enters, look at an opponent's hand, then choose any card name.
-- Spells your opponents cast with the chosen name cost {1} more to cast. Activated abilities of
-- sources with the chosen name cost {1} more to activate unless they're mana abilities."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (622, 'Toll Keeper', '{2}{W}', 'As this creature enters, look at an opponent''s hand, then choose any card name. Spells your opponents cast with the chosen name cost {1} more to cast. Activated abilities of sources with the chosen name cost {1} more to activate unless they''re mana abilities.', 2, 2);
INSERT INTO card_types VALUES (622, 'Creature');
INSERT INTO card_entry_choices (card_id, kind, look_opponent_hand) VALUES (622, 'card_name', 1);
INSERT INTO card_static_abilities (card_id, position, effect, amount, player, chosen_name) VALUES
    (622, 1, 'cost_increase', 1, 'opponent', 1),
    (622, 2, 'ability_cost_increase', 1, NULL, 1);

-- Shifting Ground: "As this land enters, choose a basic land type. This land is the chosen type."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (623, 'Shifting Ground', '', 'As this land enters, choose a basic land type. This land is the chosen type.');
INSERT INTO card_types VALUES (623, 'Land');
INSERT INTO card_entry_choices (card_id, kind) VALUES (623, 'basic_land_type');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (623, 1, 'add_subtype', 'self', 'add_subtype', 'chosen_type');

-- Lane V: Grave Harvest: "Mill four cards. Then put a creature card from among them onto the
-- battlefield."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (624, 'Grave Harvest', '{3}{G}', 'Mill four cards. Then put a creature card from among them onto the battlefield.');
INSERT INTO card_types VALUES (624, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter, look_rest)
    VALUES (624, 1, 'cast', 'look_take', 4, 'you', 1, 1, 'creature', 'mill_battlefield');

-- Lane V: Watchful Sentry: "Whenever a creature you control is dealt damage, you may have this
-- creature deal that much damage to any target. Do this only once each turn."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (625, 'Watchful Sentry', '{2}{R}', 'Whenever a creature you control is dealt damage, you may have this creature deal that much damage to any target. Do this only once each turn.', 2, 4);
INSERT INTO card_types VALUES (625, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, once_each_turn)
    VALUES (625, 1, 'dealt_damage', 'any', 'creature you_control', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, optional)
    VALUES (625, 1, 'triggered', 'damage', 0, 'any', 1, 'event_amount', 1);

-- Lane V: Spread the Growth: "Proliferate."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (626, 'Spread the Growth', '{1}{G}', 'Proliferate.');
INSERT INTO card_types VALUES (626, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (626, 1, 'cast', 'proliferate', 0, 'you');

-- Lane V: day and night. Dusk Prowler (daybound) // Midnight Prowler (nightbound).
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (627, 'Dusk Prowler', '{1}{G}', 'Daybound', 2, 2),
    (628, 'Midnight Prowler', '', 'Nightbound', 4, 4);
UPDATE cards SET is_face = 1 WHERE id = 628;
INSERT INTO card_types VALUES (627, 'Creature'), (628, 'Creature');
INSERT INTO card_keywords VALUES (627, 'daybound'), (628, 'nightbound');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES (627, 628, 'transform', 'G');

-- Lane V: Hidden Grotto: "Hideaway 3. {T}: You may play the exiled card without paying its mana cost
-- if a library has five or fewer cards in it."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (629, 'Hidden Grotto', '', 'Hideaway 3 / {T}: You may play the exiled card without paying its mana cost if a library has five or fewer cards in it.');
INSERT INTO card_types VALUES (629, 'Land');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (629, 1, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (629, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_rest,
                          optional, condition, condition_count) VALUES
    (629, 1, 'triggered', 'look_take', 3, 'you', 1, 1, 'hideaway', NULL, NULL, 0),
    (629, 1, 'activated', 'play_hidden', 0, 'you', 1, NULL, NULL, 1, 'library_at_most', 5);

-- Lane W (replacement effects, linked exile and the library): fixture cards 640-659.
-- Toll Diver: "If an opponent would draw a card except the first one they draw in each of their draw
-- steps, instead you create a Squire token."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (640, 'Toll Diver', '{1}{U}', 'If an opponent would draw a card except the first one they draw in each of their draw steps, instead you create a Squire token.', 1, 1);
INSERT INTO card_types VALUES (640, 'Creature');
INSERT INTO card_draw_replacements (card_id, position, kind, amount, opponent, except_first_draw_step, token_card_id)
    VALUES (640, 1, 'create_token', 1, 1, 1, 109);

-- Riddle Owl: "As long as you have one or fewer cards in hand, if you would draw one or more cards,
-- you draw that many cards plus one instead."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (641, 'Riddle Owl', '{2}{U}', 'As long as you have one or fewer cards in hand, if you would draw one or more cards, you draw that many cards plus one instead.', 1, 2);
INSERT INTO card_types VALUES (641, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount, condition, condition_count)
    VALUES (641, 1, 'extra_draws', 1, 'hand_at_most', 1);

-- Scheme Mentor: "If a creature you control would connive, instead you draw a card, then that
-- creature connives. {T}: Target creature you control connives."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (642, 'Scheme Mentor', '{1}{U}', 'If a creature you control would connive, instead you draw a card, then that creature connives. {T}: Target creature you control connives.', 1, 1);
INSERT INTO card_types VALUES (642, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (642, 1, 'connive_extra_draw');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (642, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_filter, counter_kind, connive) VALUES
    (642, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, 1),
    (642, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (642, 3, 'activated', 'put_counters', 0, 'creature', 1, 'discarded_nonland', 'you_control', '+1/+1', NULL);

-- Mending Brute: "If damage would be dealt to this creature, instead that damage is dealt, but all
-- other damage already dealt to it is healed."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (643, 'Mending Brute', '{2}{R}', 'If damage would be dealt to this creature, instead that damage is dealt, but all other damage already dealt to it is healed.', 2, 4);
INSERT INTO card_types VALUES (643, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (643, 1, 'damage_heals', 'self');

-- Relic Warden: "As long as there are two or more card types among cards exiled with this creature,
-- it gets +2/+2. {1}: Exile target card from a graveyard."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (644, 'Relic Warden', '{G}', 'As long as there are two or more card types among cards exiled with this creature, it gets +2/+2. {1}: Exile target card from a graveyard.', 1, 1);
INSERT INTO card_types VALUES (644, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, condition, condition_count)
    VALUES (644, 1, 'adjust_stats', 'self', 'adjust_stats', 2, 2, 'linked_card_types', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (644, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link)
    VALUES (644, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source');

-- Spirit Jar: "{T}: Exile target card from a graveyard. {2}, {T}, Sacrifice this artifact: Put each
-- creature card exiled with this artifact onto the battlefield under your control with a flying
-- counter on it. Each of them is a 1/1 Spirit in addition to its other types."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (645, 'Spirit Jar', '{1}', '{T}: Exile target card from a graveyard. {2}, {T}, Sacrifice this artifact: Put each creature card exiled with this artifact onto the battlefield under your control with a flying counter on it. Each of them is a 1/1 Spirit in addition to its other types.');
INSERT INTO card_types VALUES (645, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice) VALUES
    (645, 1, '', 1, 'none'), (645, 2, '{2}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link, choice_filter,
                          counter_kind, then_subtype, then_power, then_toughness) VALUES
    (645, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source', NULL, NULL, NULL,
         NULL, NULL),
    (645, 1, 'activated', 'linked_to_battlefield', 1, 'none', 2, NULL, 'creature', 'flying', 'Spirit', 1, 1);

-- Coin Press: "Whenever you discard a card, you may exile that card from your graveyard. {T}: Put a
-- card exiled with this artifact into its owner's graveyard. If it's a land card, create a Squire
-- token."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (646, 'Coin Press', '{1}', 'Whenever you discard a card, you may exile that card from your graveyard. {T}: Put a card exiled with this artifact into its owner''s graveyard. If it''s a land card, create a Squire token.');
INSERT INTO card_types VALUES (646, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES (646, 1, 'discards', 'any', 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (646, 2, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, link,
                          token_card_id, condition, condition_filter) VALUES
    (646, 1, 'triggered', 'exile_it_from_graveyard', 0, 'none', 1, 1, 'exiled_with_source', NULL, NULL, NULL),
    (646, 1, 'activated', 'linked_to_graveyard', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL),
    (646, 2, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, 109, 'target_card_matches', 'land');

-- Void Reaper: "If a card would be put into an opponent's graveyard from anywhere, instead exile it
-- with a void counter on it. {T}, Sacrifice this creature: Choose an exiled card an opponent owns with
-- a void counter on it. You may play it this turn without paying its mana cost."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (647, 'Void Reaper', '{B}{B}', 'If a card would be put into an opponent''s graveyard from anywhere, instead exile it with a void counter on it. {T}, Sacrifice this creature: Choose an exiled card an opponent owns with a void counter on it. You may play it this turn without paying its mana cost.', 3, 2);
INSERT INTO card_types VALUES (647, 'Creature');
INSERT INTO card_zone_replacements (card_id, position, kind, exile_counter)
    VALUES (647, 1, 'exile_opponents_graveyard_cards', 'void');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (647, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (647, 1, 'activated', 'play_marked_exiled', 0, 'none', 1, 'void');

-- Eager Start: "If this spell is the first spell you've cast this game, you may cast it without
-- paying its mana cost. Draw a card."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (648, 'Eager Start', '{2}{G}', 'If this spell is the first spell you''ve cast this game, you may cast it without paying its mana cost. Draw a card.');
INSERT INTO card_types VALUES (648, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition)
    VALUES (648, 1, 'alternative', '', 'first_spell_this_game');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (648, 1, 'cast', 'draw', 1, 'you');

-- Sorting Rite: "Draw X cards, then discard X cards. Create a Squire token for each card type among
-- cards discarded this way."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (649, 'Sorting Rite', '{X}{U}', 'Draw X cards, then discard X cards. Create a Squire token for each card type among cards discarded this way.');
INSERT INTO card_types VALUES (649, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_from, token_card_id)
VALUES
    (649, 1, 'cast', 'draw', 0, 'you', 1, NULL, NULL),
    (649, 2, 'cast', 'discard', 0, 'you', 1, NULL, NULL),
    (649, 3, 'cast', 'create_token', 0, 'you', NULL, 'discarded_card_types', 109);

-- Tinker Adept: "Tap an untapped artifact you control: Add {U}. {1}: Shuffle your library."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (650, 'Tinker Adept', '{1}{U}', 'Tap an untapped artifact you control: Add {U}. {1}: Shuffle your library.', 1, 1);
INSERT INTO card_types VALUES (650, 'Creature');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, tap_filter)
    VALUES (650, 1, 0, '{U}', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (650, 2, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (650, 1, 'activated', 'shuffle_library', 0, 'you', 2);
-- Gloom Tide: "Enters with three -1/-1 counters. Whenever one or more permanent cards are put into
-- your graveyard while it has a -1/-1 counter on it, remove a -1/-1 counter from it."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (651, 'Gloom Tide', '{B}', 'Enters with three -1/-1 counters. Whenever one or more permanent cards are put into your graveyard while it has a -1/-1 counter on it, remove a -1/-1 counter from it.', 4, 4);
INSERT INTO card_types VALUES (651, 'Creature');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (651, '-1/-1', 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, once_per_batch, if_source_counter)
    VALUES (651, 1, 'put_into_graveyard', 'any', 'you', 'nontoken creature|nontoken artifact|nontoken land', 1, '-1/-1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (651, 1, 'triggered', 'remove_counters', 1, 'self', 1, '-1/-1');

-- ---------------------------------------------------------------------------
-- Stage 7 part 6, lane X (one-off pieces): fixtures 660-679.
-- ---------------------------------------------------------------------------

-- Bare Spark: "Damage can't be prevented this turn. Bare Spark deals 2 damage to any target."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (660, 'Bare Spark', '{R}', 'Damage can''t be prevented this turn. Bare Spark deals 2 damage to any target.');
INSERT INTO card_types VALUES (660, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (660, 1, 'cast', 'damage_cant_be_prevented', 0, 'none'),
    (660, 2, 'cast', 'damage', 2, 'any');
-- Grudge Totem: "When this creature enters, for each opponent, choose a nonland permanent that player
-- controls. Destroy one of them chosen at random."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (661, 'Grudge Totem', '{3}{B}', 'When this creature enters, for each opponent, choose a nonland permanent that player controls. Destroy one of them chosen at random.', 2, 2);
INSERT INTO card_types VALUES (661, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (661, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter)
    VALUES (661, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 1, 'nonland');
-- Counter Keeper: "Whenever a creature you control with a +1/+1 counter on it leaves the battlefield,
-- create a Squire token for each +1/+1 counter on it."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (662, 'Counter Keeper', '{2}', 'Whenever a creature you control with a +1/+1 counter on it leaves the battlefield, create a Squire token for each +1/+1 counter on it.');
INSERT INTO card_types VALUES (662, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (662, 1, 'leaves_battlefield', 'any', 'creature you_control +1/+1_counter');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, counter_kind,
                          token_card_id)
    VALUES (662, 1, 'triggered', 'create_token', 0, 'you', 1, 'event_counters', '+1/+1', 109);
-- Slim Tinker: "Activated abilities of artifact tokens you control cost {1} less to activate." (down to {0})
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (663, 'Slim Tinker', '{1}{U}', 'Activated abilities of artifact tokens you control cost {1} less to activate.', 1, 1);
INSERT INTO card_types VALUES (663, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter, no_minimum)
    VALUES (663, 1, 'ability_cost_reduction', 1, 'artifact token', 1);
-- Lanky Sage: "When this creature enters, draw a card for each creature you control with toughness
-- greater than its power. {U}: This creature assigns combat damage equal to its toughness rather than
-- its power this turn."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (664, 'Lanky Sage', '{2}{U}', 'When this creature enters, draw a card for each creature you control with toughness greater than its power. {U}: This creature assigns combat damage equal to its toughness rather than its power this turn.', 0, 3);
INSERT INTO card_types VALUES (664, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (664, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (664, 2, '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter)
VALUES
    (664, 1, 'triggered', 'draw', 0, 'you', 1, 'count', 'creature you_control toughness>power'),
    (664, 1, 'activated', 'assigns_damage_by_toughness', 0, 'self', 2, NULL, NULL);
-- Spell Watcher: "Whenever a creature spell you control becomes the target of a spell or ability an
-- opponent controls, draw a card."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (665, 'Spell Watcher', '{1}{U}', 'Whenever a creature spell you control becomes the target of a spell or ability an opponent controls, draw a card.');
INSERT INTO card_types VALUES (665, 'Enchantment');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player)
    VALUES (665, 1, 'spell_becomes_target', 'any', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (665, 1, 'triggered', 'draw', 1, 'you', 1);
-- Stack Snap: "Counter target spell, activated ability, or triggered ability. Its controller draws a card."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (666, 'Stack Snap', '{1}{U}', 'Counter target spell, activated ability, or triggered ability. Its controller draws a card.');
INSERT INTO card_types VALUES (666, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (666, 1, 'cast', 'counter', 0, 'spell_or_ability'),
    (666, 2, 'cast', 'draw', 1, 'target_controller');
-- Lasting Lamb: "When this creature dies, if it was a creature, return it to the battlefield under its
-- owner's control. It's an enchantment. (It's not a creature.)"
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (667, 'Lasting Lamb', '{1}{W}', 'When this creature dies, if it was a creature, return it to the battlefield under its owner''s control. It''s an enchantment. (It''s not a creature.)', 2, 1);
INSERT INTO card_types VALUES (667, 'Enchantment'), (667, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone)
    VALUES (667, 1, 'put_into_graveyard', 'self', 'creature', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_not_creature)
    VALUES (667, 1, 'triggered', 'return_it_from_graveyard', 0, 'none', 1, 1);
-- Hushed Hall: "Spells you control can't be countered."
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (668, 'Hushed Hall', '{1}{G}', 'Spells you control can''t be countered.');
INSERT INTO card_types VALUES (668, 'Enchantment');
INSERT INTO card_static_abilities (card_id, position, effect, player) VALUES (668, 1, 'spells_cant_be_countered', 'you');
-- Grave Brute: "At the beginning of combat on your turn, this creature attacks the defending player this
-- combat if able and gets +1/+1 until end of turn for each card type among cards in your graveyard."
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (669, 'Grave Brute', '{1}{G}', 'At the beginning of combat on your turn, this creature attacks the defending player this combat if able and gets +1/+1 until end of turn for each card type among cards in your graveyard.', 1, 1);
INSERT INTO card_types VALUES (669, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (669, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, amount_from) VALUES
    (669, 1, 'triggered', 'attacks_player_this_combat', 0, 'self', 1, NULL, NULL, NULL, NULL),
    (669, 2, 'triggered', 'apply_continuous', 0, 'self', 1, 'adjust_stats', 1, 1, 'graveyard_card_types');
-- Dormant Lantern: "{3}, {T}: This artifact gains 'At the beginning of your end step, you gain 1 life.'"
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (670, 'Dormant Lantern', '{2}', '{3}, {T}: This artifact gains "At the beginning of your end step, you gain 1 life."');
INSERT INTO card_types VALUES (670, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (670, 1, '{3}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, gained)
    VALUES (670, 2, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (670, 1, 'activated', 'gain_ability', 1, 'self', 1),
    (670, 1, 'triggered', 'gain_life', 1, 'you', 2);
-- Ash Offering: "Until end of turn, artifacts you control gain 'Sacrifice this artifact: Add {R}.'"
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (671, 'Ash Offering', '{R}', 'Until end of turn, artifacts you control gain "Sacrifice this artifact: Add {R}."');
INSERT INTO card_types VALUES (671, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, count_filter)
    VALUES (671, 1, 'cast', 'grant_sacrifice_mana', 0, 'you', '{R}', 'artifact');
-- (lane X fixtures end)
COMMIT;
