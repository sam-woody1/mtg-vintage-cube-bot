# Card faces, part 2: transform (Stage 6 part 4)

This part adds transforming double-faced cards (TDFCs) and modal double-faced cards (MDFCs)
whose face can be up on the battlefield. It builds on `card_faces` from
[card-faces-design.md](card-faces-design.md).

## Rules covered

| Rule | What the engine does |
|---|---|
| 712.8 | In every zone but the stack and the battlefield, a double-faced card has only its front face's characteristics. A transformed permanent has only its back face's. |
| 712.8e | A TDFC's back face has the mana value of its front face. An MDFC's up face has its own mana value (Marvel Super Heroes release notes). |
| 701.28a, c | Transforming turns a double-faced permanent to its other face. It is the same object: counters, damage, attachments, tapped state and summoning sickness stay. Transforming anything else does nothing. |
| 701.28f | A resolving "transform this" whose source has transformed since the ability was put on the stack does nothing. |
| MDFC (712.11, release notes) | Each face of an MDFC can be cast from hand for its own cost. Cast as its back face, it enters with that face up. An MDFC may transform when its other face is a permanent (the Marvel Super Heroes rules change). |
| 603.6 / "transforms into" | Triggers on the face that is now up, with event `transforms`. |

## Data

- `card_faces.kind` gains `transform` and `modal`. The back face is a `cards` row with `is_face 1`,
  as before, but here it may have its own keywords, statics, triggers and activated abilities,
  and it must be a permanent type.
- `card_faces.face_colors`: a TDFC back face's color indicator (it has no mana cost).
- `card::front_mana_value` (loader): a TDFC back face's mana value; `card::mana_value()` uses it.
- Effect action `transform`, target `self`.
- Trigger event `transforms` (subject `self`): "When this creature transforms into X".
- `cost_choice::back_face`: cast an MDFC from hand as its back face.
- Static `prevent_damage_to_self`: "Prevent all damage that would be dealt to this creature."

## Engine

- `permanent::transformed` and `permanent::whole_card`. Transforming a front face swaps `source` to
  the face definition and keeps the whole card. Transforming back, or leaving the battlefield,
  restores it, so a card in any other zone is its front.
- A stack entry for a back-face cast keeps the whole card the same way as an adventure. It
  resolves onto the battlefield transformed.
- The generator splits the card's keywords between faces by looking for each keyword in each
  face's text.

## Cards

- Concealing Curtains // Revealing Eye, Ulvenwald Oddity // Ulvenwald Behemoth (TDFC).
- Monica Rambeau // Photon, Living Light, King T'Challa // Black Panther, Hope Enduring (MDFC).

## Later

- "Exile it, then return it transformed" (Jace, Vryn's Prodigy, Ajani, Tamiyo), sagas that
  transform (Fable, The Legend of Roku), day and night (Reckless Stormseeker, Outland Liberator),
  emblems, and the remaining heroes (Tony Stark, Jennifer Walters, Norman Osborn), Etali and Aang.
