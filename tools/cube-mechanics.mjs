// Heuristic requirements for the audit, with status at the engine level.
export const mechanics = {
  multiple_faces: ["missing", "Card faces and legal face selection."],
  special_layout: ["review", "Layout-specific play and state rules."],
  digital_only_card: ["review", "The cube includes a verified digital-only card. Review its eligibility and explicit cube rules."],
  special_permanent_type: ["missing", "Planeswalker and battle characteristics and rules."],
  type_and_subtype: ["partial", "Types, supertypes, colors, mana value, power and toughness filter searches and targets; subtypes filter searches; controller and tapped state filter targets. Other type rules are pending."],
  variable_stats: ["missing", "The catalog requires numeric power and toughness."],
  complex_mana_cost: ["missing", "Only fixed generic, colored, and colorless symbols are supported."],
  keyword: ["partial", "Flying, haste, vigilance, trample, and deathtouch hooks exist."],
  keyword_gap: ["missing", "At least one keyword falls outside the five existing hooks."],
  activated_ability: ["partial", "Catalog abilities support fixed mana, tap and sacrifice costs. Other costs and activation restrictions are pending."],
  fixed_mana: ["partial", "Fixed mana production exists. Conditions and costs need review."],
  mana_choice_or_restriction: ["missing", "Mana choices, conditions, or spending restrictions."],
  alternative_or_additional_cost: ["missing", "Alternate and additional costs, reductions, and payment choices."],
  enters_trigger: ["partial", "Self-entry and tapped-entry triggers exist. Battlefield sources can watch lands or other creatures entering under their controller."],
  dies_trigger: ["partial", "Battlefield sources can watch their own death or other creatures dying. Broader event predicates need review."],
  upkeep_trigger: ["partial", "The active player's upkeep triggers exist."],
  attacks_trigger: ["partial", "Self-attack triggers exist. Other combat trigger predicates need review."],
  other_trigger: ["partial", "Battlefield sources can watch some other permanents entering or dying. Additional event types and delayed triggers are pending."],
  conditional: ["review", "Conditional instructions, optional effects, or repetition."],
  modes: ["missing", "Mode choices and mode-specific targets."],
  target: ["partial", "Player, creature, and spell targeting exists. Restrictions and other zones need review."],
  damage: ["partial", "Damage batches support finite shields, combat prevention, and unpreventable damage. Other source and damage-result properties remain open."],
  life: ["partial", "Life gain, direct loss, and optional life payment on entry exist. Other life payments and setting life need review."],
  draw: ["partial", "Draws process one at a time, with supported mandatory and optional replacements. Other restrictions and draw outcomes remain open."],
  counter_spell: ["partial", "An unrestricted counter effect exists. Conditional counters need review."],
  destroy: ["partial", "Creature destruction exists. Other object types and safeguards need review."],
  stats: ["partial", "The battlefield evaluator orders base stat settings, adjustments, and swaps. Characteristic-defining abilities are pending."],
  prevention_or_replacement: ["partial", "Zone replacements, finite and combat-wide damage prevention, and several draw replacements are supported. Other replacement and prevention patterns remain open."],
  static_characteristics: ["partial", "Battlefield layers cover type, color, keyword and printed ability changes, and stats. Source-linked zone replacements exist. Copy, control, text and source-linked layer effects need further work."],
  attachments: ["missing", "Attach, Aura legality, and Equipment."],
  tokens: ["missing", "Token objects and their lifecycle."],
  counters: ["missing", "Counter storage and rules for counter types."],
  zone_movement: ["partial", "Core movement tracks owner, controller, and fresh object IDs. Supported replacements run before simultaneous moves commit. Other zone-changing effects are pending."],
  exile: ["partial", "Exile, immediate return, and temporary grants to cast selected exiled cards exist. Linked and delayed exile effects are pending."],
  graveyard_interaction: ["partial", "Graveyard targeting, return, exile, milling, printed cast permissions, and effect-granted temporary casting exist. Broader graveyard rules are pending."],
  search_and_shuffle: ["partial", "A player searches for any card or one matching type, supertype, subtype and filter terms, moves it to hand, the battlefield, the graveyard or the top of the library, and shuffles. \"You may search\" can be declined. Searches for several cards, other zones or opponents' libraries are pending."],
  library_selection: ["partial", "Scry, surveil, putting the top cards back in any order (with an optional shuffle), and taking some to hand with the rest on the bottom are supported. Revealing to opponents, exiling from the top, and looks of variable size are pending."],
  discard: ["partial", "Discarding as an effect is supported: cards of the player's choice, cards the caster picks from a revealed hand (with a filter), random cards, and whole hands. Looking at a hand is remembered per card. Discard as a cost, \"each player discards\" with a choice, and discard triggers are pending."],
  sacrifice: ["partial", "Activation costs can sacrifice the source or a chosen creature. Sacrifice effects and other selection rules are pending."],
  copy: ["missing", "Copy rules, copied spells, and copiable values."],
  control: ["partial", "A battlefield controller can change. Temporary and ongoing control effects are pending."],
  tap_or_untap_effect: ["missing", "Effects that tap or untap objects. Ordinary untap exists."],
  extra_turn_or_combat: ["missing", "Queued extra turns, phases, or combat steps."],
  combat_keyword_or_restriction: ["partial", "Base combat and multiple blockers exist. Special damage steps and restrictions need review."],
  game_rule_change: ["partial", "An effect can grant permission to cast a selected card from a graveyard or exile until cleanup. Other permissions and rule changes are pending."],
  voting_or_random: ["missing", "Choice or random events beyond deck shuffling."],
};

const supportedKeywords = new Set(["flying", "haste", "vigilance", "trample", "deathtouch"]);
const combatKeywords = new Set(["first strike", "double strike", "reach", "menace", "protection", "defender"]);

const textSignals = {
  activated_ability: /(?:^|\n)[^\n:]{1,130}:\s+\S/iu,
  fixed_mana: /\badd (?:an additional |one |two )?(?:\{[^}]+\})+/iu,
  mana_choice_or_restriction: /\bmana of (?:any|one|that|the chosen)|\bspend this mana\b|\badd\b[^\n.]*\bor (?:\{|\d)|\badd\b[^\n.]*\bfor each\b/iu,
  alternative_or_additional_cost: /\bas an additional cost\b|\brather than pay\b|\bwithout paying\b|\bcosts? .* (?:more|less) to (?:cast|activate)\b|\bpay .*instead\b/iu,
  conditional: /\bif\b|\bunless\b|\byou may\b|\bfor each\b|\brepeat\b|\bas long as\b/iu,
  modes: /\bchoose (?:one|two|three|four|any number|one or both|up to two) (?:—|–|-)/iu,
  target: /\btargets?\b/iu,
  damage: /\bdamage\b/iu,
  life: /\blife\b|lifelink/iu,
  draw: /\b(?:draw|draws) (?:a|an|one|two|three|four|five|seven|that|cards?|\d|x)\b/iu,
  counter_spell: /\bcounter\b[^.\n]*\b(?:spell|ability)\b/iu,
  destroy: /\bdestroy(?:s|ed)?\b/iu,
  stats: /[+−-](?:\d+|[XY])\/[+−-](?:\d+|[XY])|\bbase power\b|\bpower and toughness\b/iu,
  prevention_or_replacement: /\bwould\b[^.\n]*\binstead\b|\bprevent\b|\benters? (?:tapped|with|as)\b|(?:^|\n)as [^,\n]+ enters\b/iu,
  static_characteristics: /\bbecomes? (?:a |an |all |the |black|blue|red|white|green|colorless)|\b(?:loses?|gains?|has|have) all (?:card types|abilities)\b|\bare [^.\n]*(?:in addition to|instead of) their other types\b/iu,
  attachments: /\b(?:attach|attached|equip|enchanted|equipped|reconfigure)\b/iu,
  tokens: /\btokens?\b/iu,
  counters: /\b(?:put|remove|move|with|each|number of|a) [^.\n]*\bcounters?\b|\bcounters? on\b/iu,
  zone_movement: /\breturn\b[^.\n]*\b(?:hands?|battlefield|librar(?:y|ies))\b|\bput\b[^.\n]*\b(?:onto|into|on top of|on the bottom of)\b[^.\n]*\b(?:battlefield|librar(?:y|ies)|hands?|graveyards?)\b|\bexile\b/iu,
  exile: /\bexil(?:e|es|ed|ing)\b/iu,
  graveyard_interaction: /\bgraveyards?\b/iu,
  search_and_shuffle: /\bsearch\b[^.\n]*\blibrar|\bshuffle\b/iu,
  library_selection: /\blibrary\b[^.\n]*\b(?:top|bottom)\b|\b(?:top|bottom)\b[^.\n]*\blibrary\b|\blook at\b|\breveal\b|\bscry\b|\bsurveil\b/iu,
  discard: /\bdiscard(?:s|ed)?\b/iu,
  sacrifice: /\bsacrific(?:e|es|ed|ing)\b/iu,
  copy: /\bcop(?:y|ies|ied)\b/iu,
  control: /\b(?:gains?|exchange) control\b|\bunder\b[^.\n]*\bcontrol\b/iu,
  tap_or_untap_effect: /(?:^|[.:\n])\s*(?:tap|untap)\b|\b(?:tap|untap) (?:it|them|that|all|up to|target)\b/iu,
  extra_turn_or_combat: /\b(?:extra|additional) (?:turn|combat|phase)\b/iu,
  combat_keyword_or_restriction: /\b(?:first strike|double strike|reach|menace|protection)\b|\b(?:can't|can’t|can) (?:attack|block|be blocked)\b|\b(?:attacks|blocks) each combat\b/iu,
  game_rule_change: /\b(?:wins?|loses?) the game\b|\b(?:can't|can’t|cannot) (?:cast|activate|lose|win|gain|draw)\b|\byou may (?:cast|play)\b|\bmaximum hand size\b/iu,
  voting_or_random: /\b(?:at random|flip a coin|roll a|votes?|starting with you)\b/iu,
};

function triggerTag(clause) {
  if (/\benters\b/iu.test(clause)) return "enters_trigger";
  if (/\bdies\b/iu.test(clause)) return "dies_trigger";
  if (/\bbeginning of your upkeep\b/iu.test(clause)) return "upkeep_trigger";
  if (/\battacks\b/iu.test(clause)) return "attacks_trigger";
  return "other_trigger";
}

export function detectMechanics(record, faces) {
  const tags = new Set();
  const keywords = (record.keywords ?? []).map(keyword => keyword.toLowerCase());
  if (keywords.length) tags.add("keyword");
  if (keywords.some(keyword => !supportedKeywords.has(keyword))) tags.add("keyword_gap");
  if (keywords.some(keyword => combatKeywords.has(keyword))) tags.add("combat_keyword_or_restriction");
  if (faces.length > 1) tags.add("multiple_faces");
  if (record.layout !== "normal") tags.add("special_layout");
  // Games describes the chosen printing, so a digital printing alone is
  // insufficient to establish that the Oracle identity is digital-only.
  if (record.name === "Gleemox") tags.add("digital_only_card");
  for (const face of faces) {
    if (/\b(?:Planeswalker|Battle)\b/u.test(face.type_line ?? "")) tags.add("special_permanent_type");
    if (/\b(?:Legendary|Basic|Snow|Kindred)\b|—/u.test(face.type_line ?? "")) tags.add("type_and_subtype");
    if ([face.power, face.toughness].some(stat => stat !== undefined && !/^-?\d+$/u.test(stat))) tags.add("variable_stats");
    const costs = [...(face.mana_cost ?? "").matchAll(/\{([^}]+)\}/gu)].map(match => match[1]);
    if (costs.some(symbol => !/^(?:\d+|[WUBRGC])$/u.test(symbol))) tags.add("complex_mana_cost");
    const text = (face.oracle_text ?? "").replace(/\([^()]*\)/gu, "");
    for (const [tag, pattern] of Object.entries(textSignals))
      if (pattern.test(text)) tags.add(tag);
    for (const match of text.matchAll(/(?:^|\n|\. |— )(?:when(?:ever)?|at the (?:beginning|end)) ([^,.\n]+)/giu))
      tags.add(triggerTag(match[1]));
  }
  return [...tags].sort();
}
