> Historical notes for the tabletop creator. For current rules, APIs and save compatibility, see [Game rules](game-rules.md).

# Thaumaturge Character Creator — Implementation Plan and Luna Handoff

**Prepared by:** Astra 6.3 · **Intended executor:** Luna, in a fresh session

**Project root:** `/home/ploops/Projects/Thamaturge` · **Rules authority:** `Rules.pdf`
**Milestone:** Complete, legal, reloadable level-1 character creation; no Raylib frontend yet.

## 1. Mission and completion contract

Finish the existing project as a production-quality C++20 command-line creator backed by a reusable rules/model library that has no terminal or Raylib dependency. The creator must support the full creation-relevant ruleset in `Rules.pdf`, including all 17 races, all nine classes, legal race/class combinations and exceptions, class tenets and creation-time abilities, attributes, traits and required details, skills and specializations, languages and literacy, resources, starting equipment/storage/worn state, companions, and creation-time Thaumaturgy.

The player must be guided through making a legal level-1 character without requiring manual JSON editing. A successful process emits exactly one complete JSON value to stdout. Prompts, progress, warnings, and errors go only to stderr. Failure, invalid completion, and EOF before success emit no partial JSON. The result is versioned, contains all meaningful player choices and rule-derived state, and reloads through shared validation. Legacy migration must preserve known facts and represent absent facts as unknown/legacy-unknown rather than guessing.

The core library is the authority for choice legality, calculations, derived effects, and validation. The CLI is an adapter that asks the core/catalog for available choices and submits selections; hiding an option in a prompt is not sufficient enforcement. A future Raylib client must be able to reuse the same catalog, model, legal-choice APIs, and validators. Do not implement Raylib or gameplay simulation in this milestone. Preserve structured data needed by the future game and label runtime-only behavior as deferred.

The goal is not complete while any creation domain or acceptance gate below lacks current, reproducible evidence. Passing a broad race/class or ability matrix proves only the routes and assertions it actually exercises.

## 2. Instructions for Luna's fresh-session start

Luna should assume it has no access to Astra's hidden reasoning or conversational context. Treat this file as an execution brief, not as evidence. The repository, printed rulebook, and reproducible command output are authoritative.

### 2.1 Establish scope and preserve the workspace

1. Confirm the current directory and read the applicable `AGENTS.md` instructions. Project output should remain tool-like and avoid persona/conversational embellishments.
2. Read this plan, then the newest entries of `docs/implementation-status.md`; inspect relevant rows/appendices in `docs/rules-coverage.md`, `docs/thaumaturgy-creation-audit.md`, and `docs/equipment-purchase-ledger.md` as the chosen task requires.
3. Inspect repository status and local diffs before editing. The git root may be `/home/ploops`, with unrelated personal configuration edits outside this project. Do not clean, reset, stage, commit, publish, or modify unrelated files. Do not discard existing project changes; distinguish them from your own edits.
4. Confirm actual CMake targets, source paths, schema writer/parser maximum, migrations, catalogs, test executable, CLI harness, and build directory. Current likely entry points are listed in §4, but verify them. Schema 51 is a reported checkpoint, not an assumption.
5. Read `Rules.pdf` for the selected task. Confirm printed footer page numbers; PDF viewer/extractor page indices may differ. Include nearby text, tables, explicit exceptions, and cross-references.
6. Run the smallest relevant baseline (build, CTest, and focused acceptance mode where applicable) before changing behavior. Record observed output and distinguish pre-existing problems from regressions. Do not rerun every matrix by habit.

### 2.2 Current live checkpoint to reconcile

The newest recorded slice rechecked the Nymph Nature literacy exception across three creation paths (schema 51): Ranger Nature Bond cantrip, a written psalm on a purchased scroll, and a finite starting enchantment on a purchased item. All three (`--nymph-illiterate-nature-bond`, `--written-scroll=nymph:nature:life`, `--starting-enchantment=nymph:nature`) completed and passed validated JSON reload. The Nymph-specific p. 47 exception permits Nature creation/memorization without literacy; it does not waive invested writing rank, applicable skill cost, starting-item cost/qualification, or enchantment touch. An illiterate Nymph needs no redundant Illiterate trait, and other schools remain literacy-gated. `--wood-elf-illiterate-nature` remains a distinct neighboring control because Wood Elf p. 24 permits memorization/recitation, not writing. Core and CLI found no production defect; no schema change was required.

The preceding integration slice added an exported CMake package `Thaumaturge::Core`, dependency resolution, and a downstream consumer fixture. The installed consumer configures from `find_package`, selects packaged catalogs before the first core API call, and loaded 17 races/nine classes from `/tmp`; the installed CLI independently loaded its 17 race options outside the build tree and returned empty stdout on EOF. The p. 132/139 direct-school authorship rule, Invocation-only writing-menu filter, and p. 169 starting-scroll user-cost exception remain verified checkpoints. Confirm the newest status and live tree before reusing historical counts; no broad race/class/equipment matrix was rerun for the latest Nymph-only slice. These focused results do not close the overall Thaumaturgy or creator milestone.

## 3. Product invariants and source interpretation

### 3.1 Rule authority and ambiguity

When code, catalog text, historical notes, or this plan conflict with the printed rule, follow the PDF and correct implementation/tracking. Do not invent a prohibition, exception, price, quantity, cost equation, starting reserve, possession, training state, or runtime result. For genuine ambiguity, record in `docs/rules-coverage.md` the exact pages, competing readings, affected state/choices, what the implementation does, and why that is not an asserted rule. Keep explicit unknown, legacy-unknown, and GM-adjudicated states distinct.

### 3.2 State and API separation

- Separate player-authored selections from catalog definitions, derived values, and runtime state.
- Separate purchased skill ranks from bonus ranks and preserve their sources.
- Separate item ownership/quantity/storage from whether an item is actually worn, held, or usable in a current scene.
- Separate a starting grant from later acquisition; do not assume a companion is trained, a mount is available, or a reference has resolved if the rules do not say so.
- Separate choice eligibility from use-time skill, cost, concentration, equipment, sphere, or scene constraints.
- Derive cached/summary fields from authoritative state and reject forged/inconsistent state on validated reload.
- Keep terminal types, streams, prompt text, and Raylib types outside the reusable rules core.

### 3.3 CLI and persistence contract

For each successful CLI path, capture stdout/stderr separately, parse stdout as exactly one JSON document, and validate/reload the character through the production core loader. For every failure/EOF path, require nonzero failure where appropriate, empty stdout, and a useful stderr diagnostic. Prompt changes require retry and EOF coverage. JSON must be deterministic and versioned; current-schema malformed/inconsistent state and unsupported future schemas must be rejected. Migrations must have an explicit, tested mapping and must never guess a player's missing choice.

## 4. Repository map and ownership by layer

Confirm names in the live tree before editing. Current likely ownership is:

| Layer | Likely files | Responsibility |
|---|---|---|
| Public model/API | `include/thaumaturge/character.hpp`, `include/thaumaturge/creation.hpp`, `include/thaumaturge/serialization.hpp` | Stable data model, rule operations, validation and persistence interfaces; no CLI dependency. `setRuleDataDirectory` configures catalog JSON before first catalog access. |
| Core implementation | `src/core/character.cpp`, `src/core/creation.cpp`, `src/core/serialization.cpp` | Catalog-backed derived rules, character construction, eligibility, budgets, validators, JSON reload and migrations. |
| CLI adapter | `src/cli/main.cpp` | Guided prompts, retries, stderr diagnostics, orchestration, final validated JSON output. |
| Rule catalogs | `data/races.json`, `classes.json`, `traits.json`, `equipment.json`, `thaumaturgy.json`, `potions.json`, `languages.json` | Stable IDs, source references, choices, descriptive/structured rules. |
| Core evidence | `tests/core_tests.cpp` | Direct legal/illegal/boundary/invariant/migration tests, including derived-data tampering and round trips. |
| Process evidence | `tools/cli_acceptance_sweep.py` | Independent process invocation, input scripts, stdout/stderr contract, JSON parse and validated reload. |
| Coverage/status | `docs/rules-coverage.md`, `docs/implementation-status.md` | Rule-to-layer completion matrix and chronological observed work/results/next action. |
| Domain ledgers | `docs/thaumaturgy-creation-audit.md`, `docs/equipment-purchase-ledger.md` | Detailed page/option/cost/source crosswalks for large domains. |

`CMakeLists.txt` defines `thaumaturge_core` (build-tree alias `Thaumaturge::Core`), `thaumaturge`, and two CTest executables (`thaumaturge_core_tests`, `thaumaturge_rule_data_config_tests`). The core package exports `Thaumaturge::Core`, public headers, and rule JSON data through `find_package(Thaumaturge CONFIG)`; its config resolves the JsonCpp dependency through pkg-config and exposes the packaged catalog directory as `Thaumaturge_DATA_DIR`. The CLI resolves installed data relative to its executable; a non-CLI frontend must call `setRuleDataDirectory(Thaumaturge_DATA_DIR)` before any catalog-backed API. `tests/package_consumer/` is the independent downstream CMake smoke fixture. Confirm target names in the live tree before relying on commands.

## 5. Required vertical-slice workflow

Use this sequence for each issue. Do not begin with a broad rewrite.

### Step A — Define and source the problem

Write a compact investigation record in the relevant domain ledger or working notes:

1. Printed page/section/table and a concise paraphrase of the rule.
2. Explicit exceptions and all relevant cross-references.
3. Legal choices, prohibited states, boundary values, and facts not specified by the source.
4. Affected IDs, character fields, races/classes, and existing interactions.
5. Present behavior independently at catalog, model/API, core validation/calculation, CLI, JSON writer/parser, migration, reload, and evidence layers.
6. A minimal legal example, a source-defined invalid or nearest-boundary example, and any ambiguity case.
7. Exact files/functions and commands expected to prove the change.

### Step B — Implement core-first

Put mechanics and legality in the reusable core. Make catalogs expose all legal stable-ID options and source provenance. Keep UI filtering consistent with, but subordinate to, core validation. Derive output from authoritative selections. If persisted meaning changes, document schema impact and migration behavior before coding. If only regenerated derived JSON changes, explain why the schema does or does not need changing based on the actual compatibility contract.

For migrations, record source schema range, old representation, preserved facts, newly unknown facts, raw-parse behavior, validated-use behavior, and expected reserialization. Test representative old, immediately prior, current, malformed-current, and future versions as relevant.

### Step C — Prove behavior at the right boundaries

- Choice/eligibility change: prove each newly legal option is reachable; prove prohibited options fail in core and validated JSON reload.
- Threshold/cost/budget: prove exact legal boundary and nearest illegal value, retaining independent rules (for example eligibility vs affordability).
- Derived effect: verify exact machine-readable values and source pages survive fresh serialization and validated reload; reject tampering if the field is cached/derived.
- CLI change: test a representative successful path, invalid-input retry, EOF while prompt is active, stderr-only diagnostics, exactly one JSON value on success, and empty stdout on failure.
- Shared behavior change: add focused regressions for affected neighbors. Run broad matrices when the shared change could affect them or at milestone closeout.

Do not add tests or run broad checks merely as ceremony. The original feature request explicitly requires build/test/debug/verification; apply evidence proportional to the edited behavior and report precisely what ran.

### Step D — Update the record only after observing results

Update the specific coverage row(s), domain ledger if applicable, and append a dated status entry with source, gap/finding, changed files/layers, schema rationale, exact commands and results, warnings/failures, limitations, and exactly one actionable next step. Synchronize this plan's current handoff when the next task changes. Run `git diff --check` after documentation/code edits. Never claim a route or matrix passed based on an earlier run or another agent's summary without confirming it is current.

## 6. Detailed execution roadmap for Luna

This is a completion plan, not a rewrite-from-scratch prescription. Most layers already exist. Luna should first establish the live checkpoint, then select one concrete high-impact gap and work vertically through it. Do not spend a turn redoing completed history simply because this plan contains it. Prefer a verified defect or missing legal route over adding descriptive metadata where gameplay-relevant behavior is still incomplete.

### Phase 0 — Cold-start intake and safe baseline

**Inputs:** project instructions, this plan, live repository, `Rules.pdf`, current build, status/coverage/domain ledgers.

1. Confirm the project path and read `AGENTS.md` plus the latest implementation-status entry. Treat this plan as a handoff, not a claim that all listed historical results are still current.
2. Inspect repository status from the actual Git root. Preserve the known unrelated user configuration edits outside this project. Do not reset, clean, stage, commit, or edit them. Identify existing project modifications before touching files.
3. Inspect `CMakeLists.txt`, `include/`, `src/`, `data/`, `tests/`, and `tools/`; record actual target names, public API, schema number, migration endpoints, data loading behavior, and available harness modes. Verify whether the install/data-directory work described in the latest goal is present.
4. Read the newest status and coverage records, then just the domain-ledger sections relevant to the next candidate. Run a baseline build and CTest (and one relevant focused check if needed) to distinguish pre-existing failures from regressions.
5. Do not start implementation until the candidate is grounded in a live mismatch or a documented unverified/partial requirement.

**Exit artifact:** a short working note/status draft naming the current schema, baseline, candidate defect/question, relevant printed pages, affected code/data paths, and exact proof to add. No code change is required in this phase.

### Phase 1 — Choose and prove a bounded source-backed slice

1. Scan `docs/rules-coverage.md` for `Partial`, `Unverified`, weakly evidenced, or ambiguous creation rows. Compare those rows against live code and tests; old next-action text may be stale.
2. Rank candidates in this order: (a) core accepts an illegal state or rejects a legal state; (b) a legal creation option is absent or unreachable; (c) a required starting value/choice is not persisted or does not survive validated reload; (d) migration/output/EOF contract failure; (e) missing source detail/provenance; (f) runtime-only feature beyond this milestone.
3. Before changing code, inspect the exact printed page(s), nearby table/paragraph, footnotes, exceptions, and cross-referenced pages. Confirm footer page numbers rather than relying on PDF indices. Write the rule as a compact invariant and list what the book does *not* specify.
4. Identify at least one rule-legal example and one source-illegal or nearest-boundary example. If the rule is ambiguous, enumerate the competing readings and represent the uncertainty explicitly; do not force a fabricated answer into mechanics.
5. Trace current behavior through every applicable layer: catalog definition, public model/API, core creation/validation, CLI prompt/filter, serialized form, migration, validated reload, and current tests/harness. Mark non-applicable layers rather than assuming they are correct.

**Exit artifact:** a source-backed issue statement and an acceptance mini-matrix (legal case, rejected case/boundary, persistence/reload, CLI contract if affected, adjacent regressions).

### Phase 2 — Implement a core-first correction with stable data ownership

1. Put mechanical legality, budgets, derived rules, and invariants in `thaumaturge_core`. The CLI may guide/filter but cannot be the only enforcement point. Keep terminal streams, prompt text, and Raylib dependencies out of the core.
2. Use stable IDs and catalog definitions for rule options. Persist player-authored selections; derive rule summaries and cached metadata from authoritative selections. Preserve provenance near machine-readable effects when the format supports it.
3. Keep distinct concepts distinct: purchased vs bonus ranks; ownership vs held/worn/equipped; starting grant vs later acquisition; writer qualification vs user cost; availability vs affordability; known vs unknown/adjudicated/legacy-unknown; creation legality vs runtime use.
4. Make the smallest change that closes the invariant. If the player-authored JSON meaning or structure changes, choose an explicit schema/migration path and preserve all known facts. If only derived/catalog output changes, explain why the schema is or is not affected and ensure validated reload regenerates it rather than trusting forged cached values.
5. Extend the public API only where a nonterminal frontend genuinely needs it. Keep it usable without CLI internals; document required initialization order for catalog/data-directory configuration.
6. If implementation reveals a rule ambiguity, stop short of silently encoding one interpretation. Store the unresolved state and its exact source context, or implement only the unambiguous portion.

**Exit artifact:** a focused patch where the core enforces the source rule and the UI offers the same legal choices, with no unrelated cleanup.

### Phase 3 — Add layered regression evidence

For each correction, add or update evidence at the correct boundary:

1. **Core:** direct tests for accepted legal state, rejected illegal state, exact threshold/exception, duplicate/conflict/tampering where relevant.
2. **Catalog/API:** assert complete stable-ID availability and required source/rule fields; a catalog entry alone does not prove that a character can select it legally.
3. **Persistence:** serialize, parse, validate, and reload. Verify authoritative choice fields survive and derived fields are regenerated. Add migration cases only when schema semantics require them.
4. **CLI:** script a complete representative path. Check retries for invalid input, EOF at the changed prompt, stderr prompts/errors, exactly one JSON document on stdout after success, and empty stdout after failure.
5. **Neighbors:** exercise adjacent paths whose rules share code (e.g. Invocation vs direct school access; ordinary enchantment vs enchanted scroll vs written scroll). A passing broad matrix does not replace the targeted assertion.

Do not add tests or run checks as ceremony: each check must prove a stated invariant. However, this milestone expressly requires build/test/debug/verification, so every behavioral patch needs relevant tests and current observed output.

**Exit artifact:** regression names and commands attached to the issue/status entry, with a clear statement of what they do not cover.

### Phase 4 — Complete the creation-domain inventories

Use the coverage matrix as a checklist and domain ledgers as detailed inventories. Work through these domains in priority order, but let a newly discovered high-impact defect preempt page order:

1. **Universal character state and budgets:** level/XP, base attributes and redistribution floors/caps, class tenets and ability points, trait count/conflicts/details, purchased and bonus skill budgets, starting Favor/resources, pain/fatigue/Uri accounting, and explicitly unspecified starting pools. Test exact endpoints and tampering.
2. **Race/class choices and interactions:** for every one of 17 races and nine classes, verify admissions/exceptions, required/optional selections, fixed and variable grants, starting resources/skills/equipment/companions, prerequisites, and derived effects. Prove complete character routes, not merely catalog presence. Cover all legal combinations and explicitly enumerate excluded combinations.
3. **Traits, skills, languages, literacy:** inventory every creation-eligible option; verify duplicate/conflict/detail requirements, specialization/freeform categories, caps and stacking/deduplication, language mode, and speaking/understanding/reading/writing/memorization distinctions.
4. **Equipment and resources:** reconcile every source-defined starting purchase/grant and price against the purchase ledger. Check affordability, quantity, stackability, storage location, weight/capacity, armor, worn/held state, and derived totals. Preserve unknown prices/rule values rather than imputing them.
5. **Companions:** verify each starting-grant route, count/species/cohort/habitat, ownership, external reference or optional stat snapshot, Power semantics, and unresolved GM decisions. Never infer taming, training, mount status, carrying capacity, or stats not given by the source.
6. **Creation-time Thaumaturgy:** finish a page-indexed reconciliation of printed pp. 129–152 plus race/class exceptions using the specialized ledger. Inventory schools/aspects, access, literacy, cantrips, parameters, components/costs, written psalms, scroll users, enchanted starts, Source, natural-10 gates, charge/storage relationships, and GM-final values. Keep authoring, user eligibility, affordability, and runtime expenditure separate.
7. **Output, schemas, and migration:** inventory success and failure behavior at all meaningful prompts; ensure current invalid/future JSON is rejected, supported old JSON migrates without guessing, and installed/non-CLI library use works from outside the build tree.

For each domain, maintain a traceability row with: rule/page; choices/state; source ambiguity; catalog; core invariant; CLI route; JSON/schema; migration; core tests; CLI/reload evidence; status. Label each as `Complete`, `Partial`, `Unverified`, `Ambiguous`, or `Deferred` with a reason and evidence link/command.

### Phase 5 — Final milestone closeout

Do this only after the live matrix has no unsupported creation requirement. On the final edited tree:

1. Build all targets and run CTest. Run Python syntax compilation for the CLI harness.
2. Run focused regressions for every changed/shared path, then complete broad current matrices for all 147 admitted race/class routes, all 88 tier-one choices, and all 120 equipment variants (confirm current harness modes/counts first).
3. Run all 14 EOF/error-path cases, migration coverage, and representative success/failure subprocess captures. Confirm output isolation and validated reload; do not infer them from unit tests alone.
4. If install/data-directory behavior or the public core interface changed, perform an installed CLI run from outside the build tree and an independent core/API data-directory check.
5. Run `git diff --check`; inspect the full project diff and ensure no unrelated workspace files were modified. Read the relevant final source pages once more for each changed rule.
6. Update coverage and domain ledgers to reflect *observed* final evidence. Append a dated status entry with files/layers, schema rationale, commands/results/counts, warnings, limitations, and one next action (or explicit completion statement). Keep this plan's handoff and Suggested Goal synchronized with actual work.

**Exit decision:** declare the milestone complete only when every §8 gate is evidenced. Otherwise leave it active and name the highest-impact remaining gap. Do not call a broad route count exhaustive if it misses option combinations or assertion details.

## 7. Verification commands and evidence policy

First inspect `CMakeLists.txt` and harness `--help`/argument dispatch; use actual current target and mode names. Likely commands are:

```text
cmake --build build -j2
ctest --test-dir build --output-on-failure
python3 -m py_compile tools/cli_acceptance_sweep.py
python3 tools/cli_acceptance_sweep.py --<verified-focused-mode>
python3 tools/cli_acceptance_sweep.py --<verified-closeout-mode>
cmake --install build --prefix /tmp/thaumaturge-install
cmake -S tests/package_consumer -B /tmp/thaumaturge-consumer -DCMAKE_PREFIX_PATH=/tmp/thaumaturge-install
cmake --build /tmp/thaumaturge-consumer -j2
git diff --check
```

Run the installed consumer executable from `/tmp` and record the `17 9` catalog result to prove it does not depend on the source/build working directory. Record exact command, exit/result count, stdout/stderr contract assertion, and validated-reload status. Historical counts are orientation only; rerun final matrices at closeout. Report compiler warnings and pre-existing failures accurately. Always inspect one successful and one failed process with stdout/stderr separated at closeout.

## 8. Acceptance gates — all required before milestone completion

1. All 17 races and nine classes have source-backed catalogs, legal-choice rules, starting state, CLI reachability, JSON persistence, and current evidence for their creation-relevant choices/exceptions.
2. Every tenet, creation-eligible level-1 ability, trait/detail, skill/specialization, language/literacy option, resource allocation, equipment option, companion grant, and creation-time Thaumaturgy route required by `Rules.pdf` is reachable and can be completed legally.
3. The shared core accepts source-legal states and rejects source-illegal or inconsistent states, including exact limits, exceptions, and derived-data tampering; evidence includes validated JSON reload.
4. JSON preserves meaningful creation selections and future-game rule data, distinguishes unknown/adjudicated/legacy facts, and has documented current schema and non-guessing migration behavior.
5. CLI success emits exactly one JSON document on stdout; all prompts/diagnostics are stderr-only; every failure/EOF path leaves stdout empty; invalid answers retry cleanly.
6. Final-tree build, CTest, focused regressions, race/class, tier-one, equipment, EOF/error-path, applicable migration, and process output/reload sweeps pass.
7. Coverage, status, domain ledgers, and live code agree. Every remaining ambiguity or deferred runtime responsibility is explicit, bounded, and not misrepresented as implemented creation behavior.

## 9. Completed Luna packet: p. 169 scroll-user exception (historical instructions)

This bounded packet was completed on 2026-12-17 and is logged in the newest implementation-status, coverage, and Thaumaturgy-audit entries. The source analysis and execution notes below are retained as a reproducible record, not as an instruction to redo it. Reconfirm the checkpoint from live code/evidence if the workspace differs.

### Source question and intended distinction

Re-read printed pp. 129, 132, 144–145, and 169 in context. The current code asserts that p. 169 permits scroll users to use a recorded psalm without the necessary relevant skills. This is distinct from the writer's direct school-rank requirement (p. 132) and from the p. 129 natural-10 Intelligence starting-purchase qualification. Confirm the exact wording and confirm that the exception changes only the user-side skill cost ceiling—not the writer eligibility, p. 129 gate, or any other purchase/affordability rule.

### Live files and implementation to inspect

Inspect `validatePsalmSchoolAccess` and its callers in `src/core/creation.cpp`; starting-purchase metadata in `src/core/serialization.cpp`; starting item/enchantment CLI path in `src/cli/main.cpp`; low-rank scroll and p. 129 boundary tests in `tests/core_tests.cpp`; and `--scroll-skill-cost-exemption` setup/driver/assertions in `tools/cli_acceptance_sweep.py`. Reconcile the corresponding Thaumaturgy/scroll rows and latest history in the two ledgers and this plan. Existing code already contains p. 169-specific fields and a focused harness mode, but this preparation did not verify that route end-to-end.

### Completed execution sequence (record)

1. Confirm repository state, current schema, existing changes, and current CTest/build baseline. Read the relevant source pages and write down: who is the writer vs user, which skill ranks are required for writing, whether skill cost ceiling applies to the user's scroll use, and whether the natural-10 starting-purchase check still applies.
2. Run the focused `--scroll-skill-cost-exemption` mode with separate stdout/stderr capture. If it hangs/fails, diagnose the harness sequence rather than weakening core validation: verify it purchases `enchanted_scroll`, enters “Add an enchantment” at the starting-enchantment menu, selects the intended school/aspect, and answers the correct GM-final cost prompt. Ensure the test's chosen cost is above the user's low school-skill total but within the character's Intelligence and all other source-defined gates.
3. Prove at least: (a) legal scroll-use cost above user skill but within p. 129 threshold and with the required direct writer rank; (b) a cost that exceeds the natural-10 Intelligence threshold is still rejected; (c) an Invocation-only or missing-direct-school-rank writer remains rejected under p. 132; (d) a normal non-scroll enchanted starting item remains subject to its applicable skill ceiling. Ensure tests distinguish scroll *user* from scroll *writer*.
4. For successful CLI creation, assert exactly one JSON document, expected p. 169 eligibility metadata, and `fromJsonValidated` round-trip. For rejected creation, assert empty stdout and stderr reason. Keep schema unchanged unless live analysis shows a player-persisted meaning/shape change; derived eligibility metadata alone may not require migration.
5. Run the focused route and the relevant neighboring existing routes (`--starting-scroll`, Invocation writing/enchantment, relevant starting enchantment and equipment-catalog routes); run build, CTest, harness syntax compilation, and broader matrices if the changed shared validator/harness impacts them. Do not run a looping route indefinitely: capture a bounded failure and fix the prompt driver or implementation, then retry.
6. Update `docs/thaumaturgy-creation-audit.md` if it owns the cost/eligibility matrix, the matching coverage row, append a precise status entry with observed results, and replace the plan's current work packet/goal if the next task changes. Run `git diff --check`.

### Completed exit criteria

The p. 169 exception, p. 132 writing rank, and p. 129 Intelligence gate are independently represented. The focused success/retry route, neighboring routes, tests, and status/coverage entries now have observed results. The full creation milestone remains open.

## 10. Completed Luna packet: reconcile the three scroll/enchantment cost paths

The p. 169 correction exposed duplicated CLI logic: ordinary starting enchantments use `collectStartingEnchantment`, while the dedicated `enchanted_scroll` purchase has its own wizard. Written-scroll authorship is a third path. The path matrix below was completed and verified on 2026-12-17; a subsequent check also removed the invalid Invocation-only school option from that wizard. See the newest status, rules-coverage, and Thaumaturgy-audit entries. This did not close the creator milestone.

### Verified path matrix

| Path | Writer/user rule | Cost ceiling | Proving boundary |
|---|---|---|---|
| Ordinary starting enchanted item | Direct rank and literacy for each aspect school; applicable Invocation selection/rank | Lower applicable Study skill and Intelligence | Legal maximum and nearest skill/Intelligence rejection; Source waiver does not remove p. 129 eligibility. |
| Starting enchanted scroll | Direct rank for every written aspect school; p. 169 exempts future reader from necessary Study skill | Intelligence, not creator Study total | One-rank creator accepted above skill; above-Intelligence cost rejected/retried; p. 129 metadata and validated reload. |
| Written psalm on scroll | Direct rank and writing literacy; Invocation use channel does not substitute for writer's school rank | GM-final component cost is not capped by writer total | Existing high-cost core/process paths; missing-rank and Invocation-only writers rejected; JSON reload. |

### Execution sequence

The investigation sequence below records the expected approach for this task. The source-to-CLI correction, three route tests, reload checks, broader matrices, and ledger updates are complete; do not rerun unless the live workspace contradicts the status record.

1. Start cold from current instructions/status/coverage, inspect local changes and schema 51, and re-read printed pp. 129, 132, 134, 144–146, and 169. Preserve distinctions between starting eligibility, writing rank/literacy, user cost ceiling, Intelligence use/check target, charge storage, Source waiver, and multi-component final cost.
2. Trace each path through catalog/model, core validation/calculation, CLI prompts, derived JSON, migration/reload, and current direct/process assertions. Record actual behavior before edits; this defect arose because a duplicate CLI wizard diverged from shared core.
3. Add only missing legal/nearest-invalid/reload evidence. Preserve the ordinary item's skill ceiling, the enchanted scroll's p. 169 exception and p. 129 Intelligence gate, and written-scroll writer requirements. Keep the p. 144 charge-storage relationship with p. 129 explicitly unresolved.
4. Consolidate duplicated rules code only if it keeps these three semantics distinct. No schema change is expected unless player-authored persisted state changes; verify and document that decision. Successful output must remain exactly one validated JSON document; invalid costs must retry without partial stdout.
5. Run the build, CTest, Python syntax check, focused modes for all affected rows, relevant equipment routes, and `git diff --check`. Run broad matrices when shared validation changes or for final closeout, not as a substitute for path-specific assertions. Append observed evidence and exactly one next action to status.
6. After this packet, choose the highest-impact current `Partial`/`Unverified` creation gap across the full milestone, following §§5–6. Prioritize rule-illegal accepted states, rejected legal characters, missing/unreachable choices, persistence/migration, then output-contract defects over provenance-only refinements.

The verified matrix is one Thaumaturgy slice, not completion of the full milestone. Current next action: inventory remaining creation-relevant gaps across live coverage rows, prioritizing legality, reachable legal choices, persistence/reload, and CLI output/EOF behavior.

## 11. Suggested goal for Luna

> **Goal:** Complete the full, source-backed Thaumaturge level-1 character creator in `/home/ploops/Projects/Thamaturge`, preserving the reusable C++20 rules core and JSON-only CLI contract. In this fresh session, begin with Phase 0 of this plan: read project instructions, newest status/coverage/domain ledgers, inspect the actual project/Git state and schema, and run a baseline before editing. Treat the scroll/enchantment cost-path fixes, Invocation-only authoring-menu correction, race-effect provenance audit, companion snapshot inventory, Magus Linguist boundaries, Nymph Nature cantrip/written-scroll/starting-enchantment routes, configurable rule-data directory, and exported `Thaumaturge::Core` CMake package as completed checkpoints to verify against the live tree—not tasks to redo by default. Then follow Phases 1–5: select the highest-impact remaining `Partial`/`Unverified` creation gap; verify exact printed rule text; trace catalog → public model/core → CLI → JSON/migration → validated reload; implement core-first; add focused legal, illegal/boundary, neighbor, and process evidence; update status and coverage from observed results. Cover every creation-relevant choice and exception for 17 races, nine classes, traits, skills, literacy/languages, resources/equipment, companions, and Thaumaturgy. Keep unspecified facts explicit, do not fabricate mechanics, and preserve stdout/stderr/no-partial-output guarantees. Do not declare completion until all seven acceptance gates in §8 pass on the final tree; otherwise leave the milestone active and identify exactly one highest-impact next slice.**
