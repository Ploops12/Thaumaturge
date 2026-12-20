# Thaumaturge — level-one game rules (schema 54)

The creator emits a playable starting build. It does not simulate turns, scene events, later advancement or crafting rolls. Only character, animal, mount and psalm display names are free text. Other inputs are selections, catalog IDs or constrained integers. Names never select a rule.

## Run and verify

See the [desktop guide](../README.md) for Raylib dependencies and controls. From the project root, with CMake 3.25+, a C++20 compiler, pkg-config and JsonCpp:

```sh
cmake -S . -B build
cmake --build build -j4
ctest --test-dir build --output-on-failure
./build/thaumaturge_gui
./build/thaumaturge > hero.json
./build/thaumaturge --validate < hero.json > checked.json
```

For the CLI, prompts go to stderr; stdout contains one JSON document on success. Use
`--variant-attributes` for the optional attribute trade step. On Unix with
Python 3 the tests include 147 legal race/class paths, 90 tier-one choices
and a purchase path, each with a validated reload.

**Recreate earlier characters.** Older saves may encode prose, overrides or
partial effects with no unique equivalent. There is no automatic conversion.
Use `fromJsonValidated` to admit a completed build. It checks the schema,
rebuilds derived data, compares the whole record and applies the creation
rules. `fromJson` also checks the canonical data but permits incomplete
snapshots for editing. Neither is a save format for in-progress combat.

## Embedding the creator

Link `Thaumaturge::Core` and set `setRuleDataDirectory(Thaumaturge_DATA_DIR)`
before accessing any definitions (see [example](../tests/package_consumer/main.cpp)
and its CMakeLists.txt). Ship the installed data directory as a unit.
[game.json](../data/game.json) contains the game-specific presets, creature
profiles, caster sizes, effect variants and visual/audio descriptors.
[thaumaturgy.json](../data/thaumaturgy.json) records the reference tables.
`gameCatalog()` checks the catalogs and their cross-references on first use.

1. Select a legal race/class and initialize with `createCharacter`. Use
   `presetOptions`, `companionOptions` and `makeCompanion` for required choices.
2. Use one `PsalmDefinition` for memorization, cantrips, scroll writing and
   the triggered psalm of an `ItemEnchantment`. Select an aspect, any extra
   aspects and Invocation channels, then delivery. The channel determines
   the qualifying Study skill at design time. Consume the required matching
   talent for each invoked aspect at use, not at design time. Multiple mechanisms
   run in series. This game deliberately overrides simultaneous resolution
   on p. 146: resolve by ascending `stage`, then `sequence` within each stage.
   Both numbers start at 1. The effect's `delivery` names its mechanism;
   removing or reordering a mechanism must not silently retarget its effects.
   Schema 52 and earlier lack explicit bindings and require recreation.
   `availableEffectCosts` lists
   legal additions and the new **total** base Uri at zero extra increments.
3. Append `makeEffect(id, Carrier::Projectile)` (or another selected carrier; implicit only with one mechanism) and set only the parameters supported by that
   variant. Optionally choose one descriptor per group: appearance, form,
   motion, trail and sound. A nonempty `customName` overrides the automatic
   title; it is exported in `custom_name` and copied verbatim to `name`. Otherwise
   titles follow the first effect in release order. Older schema-54 titles
   remain valid when they match the original component-derived name. Call `finalizePsalm` after edits; it derives the name,
   effect summary, mechanical signature and cost. `psalmJson` provides the
   component breakdown. Descriptors change the name and presentation only,
   not legality, price, targeting or uniqueness.
4. Apply class-specific limits, reserve `requiredCantripRanks`, finish traits,
   languages and the 22-point allocation, then purchase basic gear.
   Use `applyStartingScrollPsalm` to write on a plain scroll. Written text
   is not an enchantment. Recalculate encumbrance and call
   `validateCharacterCreation` before exporting. A structurally valid spell
   alone does not confer permission to use it.

## Rules ledger

Page numbers refer to [Rules.pdf](../Rules.pdf). The right column describes
game decisions, not additional claims about the printed rules.

| Pages and rule | Creator behavior and game defaults |
| --- | --- |
| 12–13, 16–53: starting choices | Race and class determine base values and exclusions. Caster size for pricing is Medium for all starting races; the Golem's situational size benefits are not a general size change. Starting Uri expenditure, fatigue and solar reserve are zero. |
| 21, 30, 34, 47, 50, 53, 119: racial interactions | Projection leaves equipment behind. Pariah triggers a hostile greeting on the first settlement entry of a day. Specialized selects a skill and one of two purposes for that skill. Changing the skill clears an incompatible purpose. Ugly overrides Nymph appearance. Gorgon gaze uses the next-action daze check (d20 ≥ 12; lose the action and retry on failure); natural armor adds no unlisted bonuses. Maricora light is continuous at 30 ft; the flash blinds for one turn. |
| 30: Drakari | Choose one Elemental aspect inherited from a dragon parent. Heartfire manifests and controls it without psalms (p. 29). Uri measures equivalent power, not expenditure. Up to 2 is free; every 2 points above that costs one minor fatigue at use. Only one manifestation persists at a time, indefinitely. Extinguished is not a starting condition: theft or destruction of the Heartfire removes both Heartfire and Dragon Bones, reduces Endurance and Strength by five each and causes death in five days. |
| 24, 41, 45, 75, 107: companions | Orcs have 0/10 solar and one guardian. Wood Elf and Wildling beasts are trained; Wildling profiles must match the selected habitat. Each animal after the first needs another 5 Animal Handling for control, not ownership. Sarophu choose a fixed cohort: five Imago or 25 insects. |
| 55–97: class choices | Choosing Warrior establishes martial training. Soulbound weapons use a fixed list. The Prophet selects 3–5 distinct commandments with defined events granting one Favor. Anointed prayer is an exception to ordinary recitation restrictions. Searing Anger is nonverbal while berserking. Magus and Nature Bond still respect racial recitation restrictions. |
| 98–109: traits and skills | Ally, Insane, Missing Limb, Nemesis, Obsessed, Phobia, Quirk and Vow select trigger/action presets. No discretionary roleplay award at creation. Skill specializations, including Craft, Performance and Profession, are closed lists. Creature Study includes Constructs. Alternative synergy sources use the highest applicable bonus, not their sum. |
| 120–130, 181: items and currency | Game override: only items explicitly marked `basic` in the equipment catalog and made of standard material are purchasable. Automatic grants are separate. Racial technology is inspectable only by the corresponding race. Special materials, racial gear, prepared potions, Source and enchantments are retained for `EquipmentPhase::Adventure` but rejected in starting inventory. Saddle bags require a mule (25 resources) or pack horse (40) for cargo, capped at 30 EP. Silver, gold, karkorum and eayu use 4 resources per creation unit, not regional market rates. |
| 129, 132–134, 144–145, 169: scrolls and enchantment | Writing needs an invested rank in each relevant school and literacy or the Nature writing exception. A reader exception does not waive the author's rank. In later play, an enchantment costs 50 resources over the item price. Check the natural-10 Intelligence ceiling and, for ordinary items, the study ceiling. Ordinary charges are 1 through Intelligence; scrolls get one nonrechargeable charge. Storage costs one Uri per charge, separate from the triggered psalm. |
| 132–146: psalm construction | All 14 effect families use priced variants. Each variant lists allowed aspects; `*` explicitly allows any catalog aspect. Size, duration, target and required mechanisms come from the selected variant. Summon uses the profile's highest attribute and is excluded from cantrips. Runes trigger on touch, approach within 5 ft or a broken seal. Sigils signal for one round unless immediate via Source or Blink. Increment fields accept 0–10,000 as an implementation bound. |
| 133–146: payment | Base Uri controls creation eligibility. `psalmPayment` quotes use-time reductions, taking an optional budget of matching talents **after** Invocation requirements. It reports mandatory Invocation separately, applies Multiphasic Casting once and computes Scion extensions. It does not debit inventory. |
| 170: worked examples | Fireblast: 1 heat + 2 push + 2 projectile (80 ft) + 3 area (15 ft) = 8 Uri. Mend and Boop cost 2 each. Tests check these independently of descriptors. |

### Gender

Gender is chosen after race. In this game, Pale Elves (p. 19) and Golems
use Ungendered; the other races use Male or Female. The creator and
validated JSON reader enforce these choices. Older characters with
unspecified or incompatible values need a valid selection.

### Orc guardian presets

All twelve have Power 4 and manifest at will. Each profile defines its own
attributes, action or reaction, target, range, resolution and limit.

| Range | Guardian | Result |
| --- | --- | --- |
| 5 ft | Bastion | Takes an adjacent ally's hit |
| 5 ft | Crusher | Pushes a struck enemy 15 ft |
| 15 ft | Grasp | Grapples until escape or loss of range |
| 15 ft | Warden | Cancels one projectile hit |
| 30 ft | Seeker | Reveals living targets for one turn |
| 60 ft | Watcher | Shares vision for one turn |
| 5 ft | Mirror | Reflects an adjacent ally's hit onto the attacker |
| 5 ft | Ram | Disarms an enemy on hit |
| 15 ft | Anchor | Knocks an enemy prone on a successful grapple |
| 15 ft | Veil | Hides an ally for one turn or until they attack |
| 30 ft | Lantern | Illuminates the area for one turn |
| 60 ft | Herald | Relays the user's voice for one turn |

For exact values and event IDs, use the catalog, not display text. Changes
to mechanical data require retesting saved builds because derived fields
are verified against the installed rules.


## Class paths and crafting plans

- **Classes (pp. 54–97).** Starting grants cost no ability points. Tier II
  (level 5) and III (level 10) are previews, not starting selections.
  Each requires an ability in the preceding tier of that tenet. Choosing Warrior establishes
  martial experience (p. 55); Combat Training is automatic and requires
  no separate background field.
  Honed Edge and Old Foe are tier I purchases. Scions receive Thaumetic
  Battery (p. 95), which stores power from consumed, matching Source.
  They do not begin with a free charge.
- **Saved plans.** The optional `designs` object contains `psalms`,
  `artifices` and/or `alchemy`. Plans do not grant class slots, free
  equipment or a successful check. A binding embeds its own psalm, so
  editing or removing the original does not change the artifice.
  `designJson` recomputes prices, checks and outcomes from typed inputs.
  The validator rejects discrepancies on reload. A Magus may also save
  `memorize_after_rest`, up to five distinct, zero-based indices into
  `designs.psalms` validated under the ordinary memorization rules. These
  do not populate the active memorized list until a short rest in play.
- **Artificing (pp. 147–149).** Budget two hours, implements and three
  talents of each aspect. Endless plans assume an existing enchantment,
  with 1–15 remaining charges (the game’s enchanter Intelligence range,
  not the current artificer’s Intelligence). DC is 30 minus charges and a
  further 5 at an intersection. Small and medium vessels sustain 2 and
  4 Uri without delay. A limited connection (`power_limit_uri`, 1–4)
  reduces the sustained rate to the lesser of supply and vessel. An
  intersection helps the check, not the sustained rate. The game applies the small-vessel recharge steps
  (1, 20, 60 minutes) to the next three Uri above either threshold and
  rejects larger excesses. Perpetual and construct plans add one talent
  per Uri. For perpetual effects the game sets housing thresholds at
  silver through 2 Uri, adamantine through 4, and cyclops eye above 4.
  Higher quality gives advantage. The optional Magus toggle is Selah.
  Constructs require a physical body lasting at least two hours and use
  attunement, contact, or preset conditions (intruder or dawn).
- **Alchemy (pp. 150–152).** One Craft: Alchemy check covers 1–5
  identical doses. The game scales reagent EP by dose, not brewing time.
  Each Source talent replaces one EP. Each rushed step halves its time
  and adds 5 to base DC 15. Choose a result supported by the aspect, delivery
  and effect family. The catalog omits unsupported combinations instead
  of inventing a result for each cell. For example, incendiary grenades
  can release a blinding flash, but cannot grant resistance. The specific
  outcomes and delivery restrictions are game adaptations. Recipes store a base quote for one unrushed dose. At craft time
  `brewQuote` applies the batch, rush and substitution choices from a
  separate `BrewOrder`. Damage uses the brewing roll as the Endurance DC.
  For exposure beyond ten seconds the game sets repeat intervals at
  10 minutes for draughts, 1 minute for oils and 10 seconds otherwise.
  A standard grenade expires before damage repeats. Removed draught
  effects reapply after five seconds. The lab checks the current pack
  against each plan separately, without reserving or consuming supplies.
