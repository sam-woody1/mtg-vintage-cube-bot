# Auras

Stage 7 part 5 (lane M). Auras reuse what Equipment already has: a permanent's `attached_to`,
static abilities with `affects = 'attached'`, and the state-based check that unattaches. The new
parts are the Aura spell's target, the graveyard card Animate Dead enchants, and the link between
an Animate Dead or Necromancy and the creature it returned.

## The Aura spell (rule 303.4)

- An Aura has exactly one `card_effects` row with action `enchant`, event `cast`, amount 0, and
  target `creature` (with an optional `target_filter`, such as `you_control`) or
  `graveyard_creature` ("enchant creature card in a graveyard"). It is the only `cast` row an Aura
  has, and only an Aura has one; the loader rejects the rest.
- Because it is a `cast` row, `targets_needed(card, cast)` returns it, so casting, the legal
  action list, the CLI and the replay policy ask for the target with no new code.
- As the spell resolves (`resolve_top`), its target is checked again. If it is illegal the spell
  doesn't resolve and goes to its owner's graveyard (rule 608.3b). Otherwise the permanent enters
  and `attach_resolved_aura` attaches it: `attached_to` for a permanent, `enchanted_card` for a
  card in a graveyard.
- An Aura put onto the battlefield other than by resolving (a blink, a reanimation) has no way to
  choose what it enchants here, so it enchants nothing and is put into the graveyard. No cube card
  does that to an Aura yet.

## Staying attached (rule 704.5m)

`aura_legally_attached` (auras.cpp) is checked with the other state-based actions. An Aura with
`enchanted_card` needs that card to still be a creature card in a graveyard. Otherwise it needs a
permanent it can enchant: a creature (not itself) that matches its enchant filter and has no
protection from it. An Aura that fails goes to its owner's graveyard. `is_aura` reads the printed
subtype, or `became_aura` (Necromancy).

## Animate Dead and Necromancy

- `return_and_attach` is the enchantment's own enters trigger. With target `none` (Animate Dead)
  it returns the card the Aura enchants; with target `graveyard_creature` (Necromancy, not
  printed as an Aura) it returns the target and the enchantment becomes an Aura (`became_aura`).
  Either way the source must still be on the battlefield ("if it's on the battlefield"). The card
  enters under the trigger's controller's control, and the source records it in
  `returned_creature` and attaches to it if it can (an Aura that can't is put into the graveyard,
  and its leaves trigger sacrifices the creature).
- `sacrifice_returned` is the card's own `leaves_battlefield` trigger: the trigger copies
  `returned_creature` from the source as it last existed (`stack_entry::returned_creature`), and
  "that creature's controller sacrifices it" if it is still on the battlefield.
- Keyword `flash_sacrifice` (Necromancy) lets the spell be cast as though it had flash. If it was
  cast when a sorcery couldn't have been (`stack_entry::without_sorcery_timing`), resolution sets
  up a delayed `sacrifice_it` at the next cleanup step: the loader adds that row
  (`delay_step = cleanup`), and `complete_cleanup` fires it. The step then gives priority, as
  rule 514.3a says, before another cleanup step.

## "For Mirrodin!"

`create_token_attach` (an Equipment's enters trigger, target `you`, amount 1, `token_card_id`)
creates the token and attaches the Equipment to it if both are still there. The trigger column
`card_triggers.min_attackers` ("whenever equipped creature and at least one other creature
attack") is for an `attacks` trigger and counts every attacking creature (2 or more).

## Limits

- `is_aura` reads printed subtypes (nothing in the cube changes an enchantment's subtypes).
- Thieving Skydiver, Lion Sash (reconfigure), bestow and the other Equipment-like cards are not
  done: see the plan.
