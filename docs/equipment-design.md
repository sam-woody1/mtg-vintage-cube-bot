# Equipment and Vehicles (Stage 6 part 2)

Part 2 adds attaching (Equipment), equip, and Vehicles with crew. Auras, living weapon,
"For Mirrodin!", reconfigure and Equipment that attach themselves from other zones come in later
parts.

## Rules covered

| Rule | What the engine does |
|---|---|
| 301.5 | An Equipment can be attached to a creature. Several Equipment can be attached to one creature; one Equipment is attached to at most one creature. |
| 301.5c | An Equipment that is also a creature can't equip a creature: it becomes unattached. |
| 701.3 | "Attach" moves the Equipment onto the new object. If it can't be attached to that object, it stays where it is. Attaching to the object it is already on does nothing. |
| 702.6 | Equip {N}: "{N}: Attach to target creature you control. Activate only as a sorcery." |
| 704.5n | An Equipment attached to an illegal permanent, or to one that has left the battlefield, becomes unattached as a state-based action. |
| 301.7, 702.122 | A Vehicle is an artifact with printed power and toughness that is not a creature. Crew N: "Tap any number of untapped creatures you control with total power N or more: This Vehicle becomes an artifact creature until end of turn." Summoning-sick creatures may crew. |
| 509.1 | "Whenever ... blocks" triggers when blockers are declared. |

## Data

- `permanent::attached_to`: the object ID it is attached to, or 0. A permanent that changes zones
  is a new object, so it is never attached.
- Effect action `attach`: attach the source to the target creature. The equip ability is an
  ordinary activated ability with `sorcery_speed = 1`, its mana cost, and one `attach` row with
  target `creature` and filter `you_control`. Only an Equipment may have an `attach` row.
- Static abilities with `affects = 'attached'` ("equipped creature gets ... and has ...") affect
  the permanent the source is attached to.
- Triggers with `subject = 'attached'` match an event about the permanent the source is attached
  to ("whenever equipped creature dies"). Leaves-the-battlefield events are raised before the
  object moves, so the Equipment still sees the attachment.
- Trigger event `blocks`: a creature is declared as a blocker.
- `card_activated_abilities.crew` (N > 0): the crew cost. The creatures tapped go in
  `cost_choice::tap_ids`. The ability's rows make the Vehicle a creature
  (`apply_continuous` / `add_type` `Creature` on `self`).
- Static effect `crew_bonus` (amount, affects self): "This creature crews Vehicles as though its
  power were N greater" (the Pilot token).
- Effect condition `no_source_counters` with `counter_kind`: "if there are no charge counters
  on this Vehicle".
- A noncreature card may have power and toughness only if it is a Vehicle.

## Engine

- `attach` checks that the source is still the same object on the battlefield. The target is
  still a creature, or the ability wouldn't resolve. An Equipment that is a creature attaches
  but is unattached by state-based actions straight after, with the same result as rule 301.5c.
- State-based actions unattach an Equipment whose object is gone or is no longer a creature, and
  an Equipment that is a creature.
- Characteristics: an `attached` static adds a layer effect on the attached object.
- `activate_ability` pays crew: the tapped creatures must be distinct, untapped, creatures you
  control, with total power (plus `crew_bonus`) at least N.
- The terminal demo shows what each Equipment is attached to and asks which creatures crew.

## Cards

- Skullclamp, Lightning Greaves, Lavaspur Boots, Smuggler's Copter, Reckoner Bankbuster
  (with the Pilot token) and Stoneforge Mystic.
- Lavaspur Boots' ward {1} is written as the ward trigger on the equipped creature
  (`becomes_target`, subject `attached`, player `opponent`).

## Later parts

- Living weapon and "For Mirrodin!" (Nettlecyst, Kaldra Compleat, Glimmer Lens).
- Attach from other zones and to new tokens: Sword of the Meek, Cori-Steel Cutter, Thieving
  Skydiver, The Invincible Iron Man.
- Umezawa's Jitte (modal activated ability), Lion Sash (reconfigure), Iron Man Armor.
- Esika's Chariot (token copies) and The Fantasticar (becomes a creature on a trigger).
- Auras: Animate Dead and Necromancy.
