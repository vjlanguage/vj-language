# VJ Language Design-Defect Closure Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-27  
**Status:** Complete (`VLDD-001`..`040` verified)  
**Authority:** This document owns the ordered design-defect closure tasks below.
It does **not** replace:

- `vj-language-grammar-contract-audit.md` (grammar-contract status)
- `vj-product-direction-2026-07-18.md` (strategic priority order)
- `vj-release-distribution-architecture-plan-2026-07-18.md` (portable release)
- `vj-native-platform-product-audit-plan-2026-07-18.md` (native platform release gates)

**Companion artifact:** Cursor canvas
`vjlang-design-defects-audit.canvas.tsx` (audit visualization only; this file is
the executable task authority).

## 1. Why this plan exists

`VJLANG-GRAMMAR-001..045` and the frozen GAP-033/034 residual waves are closed
for their audited scopes. That closure must not be read as “the language is
product-complete.”

Hard `any` shutoff fixed the soft `any → T` assignment hole and migrated
Express/vjblog bags toward `object`. Remaining defects are design / ABI / DX
holes that still undermine trust, native shipping claims, and large-codebase
fixability.

## 2. Rules

1. Select the earliest unchecked `VLDD-*` task in this document. Do not skip.
2. Fix root cause. No compatibility shims, soft reopen of implicit `any → T`,
   or “just document the lie” exits for P0 trust holes.
3. Do not reopen `VJLANG-GRAMMAR-001..045` or frozen GAP-033/034 without a new
   reproduction and a new bounded owner task.
4. Prefer VM + semantic contract first when native ABI work is a separate
   later task; do not claim native product readiness from VM-only evidence.
5. After verification, check the task here, record evidence commands/results,
   then create one independent commit for that task (when the user asks to
   commit).
6. Product-direction release work still outranks opportunistic language
   expansion. Execute `VLDD-*` only when this plan is the selected owner for
   the turn.

## 3. Defect catalogue (source of work)

| ID | Sev | Defect | Maps to task |
| --- | --- | --- | --- |
| D01 | P0 | `object` field → `unknown` reopens soft `any → T` in practice | `VLDD-002` |
| D02 | P0 | `as T` is compile-time only (identity IR) | `VLDD-001` |
| D03 | P1 | No first-class IR/runtime `object` type | `VLDD-005` |
| D04 | P1 | Semantic diagnostics lack path; cross-module lines wrong | `VLDD-003` |
| D05 | P1 | Reserved operators look like language features | `VLDD-006` |
| D06 | P1 | Empty `[]` / `[any]` / `[object]` refinement still brittle | `VLDD-007` |
| D07 | P1 | Interface value / impl→vtable product story incomplete | `VLDD-008` |
| D08 | P2 | Escape analysis / automatic ownership integration absent | Deferred (non-goal) |
| D09 | P1 | C++-primary release graph not single-track | Owned by cpp/native plans |
| D10 | P0 | Native `any`/`object` ABI not product-grade | `VLDD-004` |
| D11 | P1 | Typed errors uneven across VM vs native | `VLDD-009` |
| D12 | P2 | Grammar closed ≠ product-complete (process honesty) | This plan + docs sync |

## 4. Locked contracts (carry forward)

Hard-any option 2 remains locked unless a later task explicitly revises it with
fixtures and docs:

| Rule | Result |
| --- | --- |
| `T → any` | Allowed |
| `any → any` | Allowed |
| Implicit `any → T` (`T ≠ any`) | Forbidden; require `as T` / helper |
| Bare `any` `.` / `?.` / index / field write | Forbidden |
| JSON unions / DB bind `[any]` | Keep where inventory says keep |
| Rows / viewModels | Prefer `object` / `[object]` |
| Soft reopen of implicit `any → T` | Forbidden |
| Object base class / premature `IR_TYPE_OBJECT` without ABI | Not a shortcut for `VLDD-001`/`002` |

## 5. Ordered tasks

### Wave A — Trust (P0)

- [x] **VLDD-001** Runtime-checked `as T` for dynamic sources  
  **Closes:** D02  
  **Goal:** `EXPR_CAST` must validate (or explicitly convert) at runtime when
  the source is `any` / open `object` / `[any]` / `[unknown]`-shaped dynamic
  values. Identity cast is allowed only when the static types already prove
  the cast is a no-op.  
  **Minimum targets:** `any`/`object` → `object`, `int`, `string`, `bool`,
  and array forms used by Express/vjblog (`as [object]`).  
  **Failure mode:** actionable runtime type error, nonzero exit, no silent
  wrong-tag continue.  
  **Verify:**
  - positive: valid dynamic payload + `as T` succeeds on VM
  - negative: wrong tag + `as T` fails at runtime (not only at a later field use)
  - compile fixtures for allowed/forbidden cast shapes remain green  
  **Out of scope for this task:** full native ABI (see `VLDD-004`); schema
  validators beyond tag/shape checks required by the chosen cast set.

- [x] **VLDD-002** Object-field projection policy (close the soft-unknown hole)  
  **Closes:** D01  
  **Goal:** Decide and implement one honest policy; do not leave both
  “hard any” marketing and “unknown fields assign to any T” behavior.  
  **Allowed outcomes (pick one and lock it):**
  1. **Strict bag fields:** open `object` field reads are not implicitly
     assignable to concrete `T`; require `as T` / typed helper / schema.
  2. **Gradual bag fields (documented):** keep `unknown` projection, but
     document it as intentional gradual typing and ensure diagnostics/docs
     never claim hard-any covers bag fields. Prefer tightening common
     Express/vjblog paths with helpers rather than soft `any → T`.  
  **Locked outcome:** 1 (strict bag fields).  
  **Verify:** fixtures covering `let o: object = ...; let x: int = o.n`
  under the chosen policy; Express/vjblog compile under the same policy
  without reintroducing bare `any` member access.

- [x] **VLDD-003** Semantic diagnostics: module path + accurate span  
  **Closes:** D04  
  **Goal:** Every semantic error printed by the CLI includes the owning
  module path (or equivalent stable module id) and the correct source span
  inside that module. Cross-module failures must not attribute dependency
  errors to the importer’s import line unless the error truly is at the
  import site.  
  **Verify:** multi-file fixture where dependency fails; CLI output names
  the dependency file and line; importer-only line is used only for
  import-site errors.

- [x] **VLDD-004** Native dynamic-value ABI for `object`/`any` (product gate)  
  **Closes:** D10 (and unblocks honest native claims for D03)  
  **Goal:** Native/LLVM path has a durable ABI for open bags and dynamic
  values that matches the language contract used by VM Express/vjblog paths.  
  **Coordination:** Align with
  `vj-native-platform-product-audit-plan-2026-07-18.md` and Stage 9 commercial
  readiness notes; do not invent a second dynamic representation that VM and
  native disagree on.  
  **Verify:** at least one native smoke of object field read/write +
  runtime-checked cast from `VLDD-001` on a supported native target.  
  **Claim rule:** until this task is checked, do not claim native product
  readiness for Express/vjblog-class dynamic apps.

### Wave B — Product / DX (P1)

- [x] **VLDD-005** First-class IR/runtime `object` representation decision  
  **Closes:** D03  
  **Goal:** Either introduce a real IR/runtime object type with one ABI
  shared by VM and native, or formally document open bags as a dynamic value
  tag without pretending semantic `TYPE_OBJECT` is a separate machine type.  
  **Depends on:** `VLDD-004` for native honesty; may start design notes in
  parallel but cannot mark complete without ABI evidence.  
  **Verify:** design note in `docs/design/types.md` + IR/runtime evidence or
  an explicit “dynamic-tag only” contract with fixtures.

- [x] **VLDD-006** Reserved-operator product policy  
  **Closes:** D05  
  **Goal:** For each reserved operator (`typeof`, `instanceof`, `new`,
  `delete`, value-level `*`/`&`, general `..` expressions): either schedule
  an executable language contract with fixtures, or keep reserved with loud
  docs and Invalid fixtures that cannot be mistaken for shipped features.  
  **Authority input:** `vj-language-operator-capability-matrix.md`  
  **Verify:** matrix rows and language-reference text agree; no example
  teaches a reserved op as working.

- [x] **VLDD-007** Empty-array / `[any]` / `[object]` refinement pass  
  **Closes:** D06  
  **Goal:** Reduce mechanical annotation tax without reopening soft `any → T`.
  Expected-context adoption for `[]`, clearer `parseArray` return typing or
  required `as [object]` helper, and stable empty-array inference rules.  
  **Verify:** fixtures for annotated vs unannotated empty arrays; Express or
  vjblog slice compiles with fewer forced `as [any]` than the post-shutoff
  baseline (record before/after counts in evidence).

- [x] **VLDD-008** Interface value / impl→vtable product boundary  
  **Closes:** D07  
  **Goal:** Document and implement the minimum sealed product story: what
  interface values can do today, what requires compile-time impl synthesis,
  and what remains explicitly out of product claims. Prefer finishing one
  honest vertical (lookup + call + conversion) over claiming full OO.  
  **Verify:** positive interface call fixtures on VM; docs match behavior;
  unsupported conversions fail with clear diagnostics.

- [x] **VLDD-009** Typed-error ABI parity slice (VM ↔ native)  
  **Closes:** D11  
  **Goal:** One bounded typed-error matrix that behaves the same on VM and
  native for registered error identities used by product paths. Opaque
  external pointers must be documented as non-owning/opaque, not silently
  treated as typed product errors.  
  **Verify:** shared fixtures on VM + native for the bounded matrix.

### Wave C — Honesty / deferrals (P2)

- [x] **VLDD-010** Docs honesty sync  
  **Closes:** D12  
  **Goal:** Update `docs/design/types.md`, language-reference, and any Stage 9
  commercial notes so “grammar contract closed” is never equated with
  “design-defect free.” Link this plan.  
  **Verify:** grep/docs review shows hard-any, cast runtime, diagnostics, and
  native dynamic ABI limits stated where product claims appear.

### Wave D — Residual trust (post-closure)

- [x] **VLDD-011** Runtime-checked `as Struct` for user struct identities  
  **Closes:** residual R01 from the 2026-07-27 post-closure audit  
  **Goal:** `any` / dynamic values cast to a named user `struct` must validate
  runtime struct identity at the `as` site (same id space as typed-catch /
  `vj_user_exception_type_id`). Wrong struct, primitive, or open `object`
  must fail with an actionable cast error — never silently reinterpret fields.  
  **Root cause:** `ir_builder_runtime_type_id_for_semantic` returned `0` for
  `TYPE_STRUCT`, so `translate_cast_expr` skipped `IR_TYPE_IS`.  
  **Verify:**
  - positive: `any = Point{...}; p = a as Point` succeeds (VM + native)
  - negative: `Other` / `int` / open object `as Point` fails at the cast site
  - message: `cast failed: expected struct value`  
  **Out of scope:** vjblog hard-any migration (R02); `json.clone` DX (R04).

- [x] **VLDD-012** Prebuilt-stdlib external-link set is path-derived, not allowlist  
  **Closes:** residual R03  
  **Goal:** When linking against `libvj_stdlib_native.o`, every product module
  under `stdlib/` (and `express/`) is an external link unit. Do not maintain a
  hand-curated std module name list that drifts from NLE. Expand NLE to cover
  product std modules (`math`, `re`, `ws`, …); exclude test-only helpers
  (`fnTestLib`).  
  **Verify:** Express native build still links; importing a product std module
  that is in NLE does not duplicate-symbol; `fnTestLib` is not treated as
  prebuilt-bundle-only.

- [x] **VLDD-013** `json.cloneObject` / remove Express `clone(...) as object` tax  
  **Closes:** residual R04  
  **Goal:** Object-shaped clone returns `object` without a mechanical `as object`
  at Express call sites. Keep runtime honesty; no soft `any → object`.  
  **Verify:** Express `as object` count drops; focused Express request/app tests
  pass on VM (+ native where already gated).

- [x] **VLDD-014** vjblog hard-any typecheck migration  
  **Closes:** residual R02  
  **Goal:** `vj build vjblog/app.vj` analyzes clean under hard-any / strict bags
  (`object?`, field `as T`, DB row helpers). No soft reopen of implicit
  `any → T`.  
  **Verify:** `vj build vjblog/app.vj --emit obj` exit 0 (or documented finite
  residual with owning follow-up); at least one vjblog native smoke if linkable.

- [x] **VLDD-015** Native LLVM ABI for `std.re` (N11)  
  **Closes:** residual native regex gap blocking NLE / path-derived `std.re`  
  **Goal:** Declare and implement handle-based `vj_regex_*` runtime symbols for
  LLVM native (`_regex_new` → `vj_regex_new`, etc.) without renaming
  `vj_regex_compile`. Wire into `libvj_native_link.a`, `declare_runtime_functions`,
  and NLE anchor import.  
  **Verify:** prebuilt and non-prebuilt native builds of `/tmp/re_native.vj`;
  `zig build` rebuilds NLE including `re`.

- [x] **VLDD-016** Express radix route index uses `object` (N13)  
  **Closes:** residual N13  
  **Goal:** `radixTreeNew` / `radixInsert` / `radixSearch` / `routerToRadix`
  take and return `object` (not open `any`). Keep runtime object helpers;
  no soft `any → T`.  
  **Verify:** Express router/radix tests on VM (+ native where already gated);
  `zig build` NLE still links.

- [x] **VLDD-017** vjblog native boot smoke (N12)  
  **Closes:** residual N12  
  **Goal:** Controlled `VJ_ENV=test` + `VJBLOG_ROOT` native exe boot evidence
  beyond “links an executable.”  
  **Verify:** documented smoke command exit 0.

- [x] **VLDD-018** Reduce `std/json` `as [any]` to sole `asArray` site (N14)  
  **Closes:** residual N14  
  **Goal:** Empty `[any]` via annotated collectors; parse/read paths call
  `asArray`; `stringArray` uses `arrayLength`/`arrayGetValue`. Keep one
  intentional runtime-checked `as [any]` inside `asArray`. No soft `any→T`.  
  **Verify:** `rg 'as \[any\]' stdlib/std/json.vj` shows only `asArray`;
  focused JSON tests pass VM + native.

- [x] **VLDD-019** vjblog field-narrow DX helpers on hottest path (N15)  
  **Closes:** residual N15 (finite slice)  
  **Goal:** Prefer `json.objectGetString` / `readObjectText` (or thin
  wrappers) over mechanical `row.field as string` on at least the densest
  viewModel (`users.vj`). Do not reopen soft assignment.  
  **Verify:** users viewModel cast count drops; app still analyzes/builds.

- [x] **VLDD-020** Express object-shaped `any` reduction slice (N16)  
  **Closes:** residual N16 (finite slice)  
  **Goal:** Keep JSON-wire `*Value` as `any`; migrate at least one
  object-shaped surface (template truthiness / locals) away from open
  `any` tax.  
  **Verify:** focused Express template/app tests; no soft reopen.

- [x] **VLDD-021** Param/export name-collision regression fixture (N17)  
  **Closes:** residual N17  
  **Goal:** Fixture where param name equals an export function name keeps
  spelled bool/int ABI (the `enabled` class).  
  **Verify:** native build of fixture exit 0.

- [x] **VLDD-022** Template truthiness `as object` polish (N18)  
  **Closes:** residual N18  
  **Goal:** Remove mechanical `value as object` at template objectKeyCount
  site via honest helper.  
  **Verify:** Express template tests.

- [x] **VLDD-023** Callable recovery residual lock (N19)  
  **Closes:** residual N19  
  **Goal:** Document + fixture that open-object scalar fields stay
  `unknown` (no soft reopen); callable literal recovery remains explicit
  residual.  
  **Verify:** existing object-field forbidden fixture still fails compile.

- [x] **VLDD-024** Escape-analysis D08 deferral lock (N20)  
  **Closes:** residual N20  
  **Goal:** Confirm D08 remains deferred non-goal; VLDD-017 ownership
  index fix is not escape analysis. Record in evidence; no implementation.  
  **Verify:** plan evidence only.

- [x] **VLDD-025** Repair hard-any Express regression fixtures (N22)  
  **Closes:** residual N22  
  **Goal:** `testTemplateRenderer` + `testJsonNodeTypeRegression` pass under
  hard-any (explicit `as bool` / `json.text`, annotated `[string]` roots).  
  **Verify:** both tests exit 0.

- [x] **VLDD-026** vjblog viewModel cast DX batch (N23 finite)  
  **Closes:** residual N23 (finite slice)  
  **Goal:** Migrate densest admin viewModels to `objectGetString*` like
  `users.vj`.  
  **Verify:** contacts/comments/categories/tags cast counts 0; app emit obj 0.

- [x] **VLDD-027** Radix route element via `json.asObject` (N26)  
  **Closes:** residual N26  
  **Goal:** Replace `array.getAt(...) as object` with honest `json.asObject`.  
  **Verify:** radix contracts exit 0; Express `as object` count 0.

- [x] **VLDD-028** `objectStringFields` empty collector (N27)  
  **Closes:** residual N27  
  **Goal:** Annotated `[StringField]` empty return — no `[] as [StringField]`.  
  **Verify:** `rg '\[\] as \[' stdlib/std/json.vj` empty; JSON tests pass.

- [x] **VLDD-029** vjblog template-request helpers `-> object` (N28)  
  **Closes:** residual N28  
  **Goal:** `build*TemplateRequest` / discovery / adminRenderData return
  `object`; drop mechanical `as object` at call sites.  
  **Verify:** `vjblog \) -> any` count 0; app emit obj 0.

- [x] **VLDD-030** Lock intentional Express wire/`any` surfaces (N24/N25)  
  **Closes:** residual N24/N25 as intentional  
  **Goal:** Document that template AST eval + request `*Value` remain `any`
  by product wire contract — not unfinished soft reopen.  
  **Verify:** evidence note only.

- [x] **VLDD-031** Confirm D08 + callable residuals remain locked (N29/N30)  
  **Closes:** residual N29/N30 confirmation  
  **Goal:** No escape-analysis work; callable recovery stays documented.  
  **Verify:** evidence note only.

- [x] **VLDD-032** vjblog public field-narrow batch (N31 finite)  
  **Closes:** residual N31 (finite slice)  
  **Goal:** Migrate hottest public open-object field casts
  (`publishedPageRequestSupport`, `listing`, `archive`) to
  `json.objectGetString*` / `json.asObject`.  
  **Verify:** those three files cast count 0; `vjblog/app.vj --emit obj` exit 0.

- [x] **VLDD-033** vjblog sitemap/posts/staticPages cast batch (N31 rem)  
  **Closes:** residual N31 (next finite slice)  
  **Goal:** Migrate `sitemap`, `admin/handlers/posts`,
  `admin/viewModels/staticPages` to `objectGetString*` / `asObject`.  
  **Verify:** those three files cast count 0; app emit obj exit 0.

- [x] **VLDD-034** vjblog post/user/feed/settings cast batch (N31 rem)  
  **Closes:** residual N31 (next finite slice)  
  **Goal:** Migrate `postPageRequestSupport`, `admin/processes/users`,
  `feed`, `postMetaSupport`, `settings`, `viewModels/posts` to
  `objectGetString*`.  
  **Verify:** those files cast count 0; app emit obj exit 0.

- [x] **VLDD-035** vjblog archive/preview/repo/media cast batch (N31 rem)  
  **Closes:** residual N31 (next finite slice)  
  **Goal:** Migrate archive/preview surfaces, posts repo result unwraps,
  posts process hints, and typed `[string]` media upload collectors.  
  **Verify:** target files cast-free; app emit obj exit 0.

- [x] **VLDD-036** vjblog remaining mechanical `as T` clearance (N31 close)  
  **Closes:** residual N31  
  **Goal:** Clear all remaining vjblog `as string|int|bool|object` sites via
  `objectGet*` / typed collectors / honest `asObject`.  
  **Verify:** `rg` cast count 0; app emit obj exit 0.

- [x] **VLDD-037** typed `[object]` list unwrap (N38)  
  **Closes:** residual N38  
  **Goal:** Eliminate `as [object]` by typed `PublicListResult` at posts repo
  boundary + `json.asObjectArray` / `parseObjectArray` for JSON fixtures.  
  **Verify:** vjblog `as [object]` count 0; app emit obj exit 0; helper fixture.

- [x] **VLDD-038** Express remaining real `as` clearance (N43)  
  **Closes:** residual N43  
  **Goal:** Remove Express `as string` / `as bool` via `json.text` projections
  after kind checks (`isStringValue` / `nodeType == boolean`).  
  **Verify:** Express real `as` count 0; template fixture exit 0.

- [x] **VLDD-039** object-shaped bag `any` clearance (layer-2 intentional surface)  
  **Closes:** residual Class-A template/render bags wrongly typed as `any`  
  **Goal:** Retype always-object template AST/data bags and vjblog render
  `data` to `object` / `[object]`; keep true wire/dynamic JSON as locked
  `any` (request values, error details, `sendJson`, SQL params,
  expression-result truthiness).  
  **Verify:** template fixture exit 0; app emit obj exit 0; no `data: any`
  on Express/vjblog template render bags.

- [x] **VLDD-040** typed object-array getters + json text projection (L06/L12)  
  **Closes:** post-039 DX residuals L06/L12  
  **Goal:** Add `json.objectGetObjectArray` / `readObjectObjectArray`; migrate
  template/radix off `asObjectArray(objectGetArray(...))`; replace
  kind-checked `as string` in `std.json` with `text(...)`. Keep sole
  intentional `as [any]` inside `asArray`.  
  **Verify:** helper fixture; template + radix fixtures; app emit obj exit 0;
  no `as string` in `std.json`; no double-tax call sites in Express.

- Deferred **D08** (escape analysis / automatic ownership): remains an
  explicit non-goal until a new finite owner plan is written. Do not absorb
  it into `VLDD-*` by stealth.

- **D09** (C++ single-track build graph): continue under existing cpp/native
  ownership docs (`cpp-target-truth-table.md`, native platform plan). Tracked
  here only as a dependency note, not a duplicate task checkbox.

## 6. Suggested execution order

```text
VLDD-001  runtime-checked as T
   ↓
VLDD-002  object-field projection policy
   ↓
VLDD-003  diagnostics path/span
   ↓
VLDD-004  native dynamic ABI          ← may parallelize design with VLDD-005
   ↓
VLDD-005  IR/runtime object decision
   ↓
VLDD-006  reserved operators
VLDD-007  empty-array refinement
VLDD-008  interface product boundary
VLDD-009  typed-error parity slice
   ↓
VLDD-010  docs honesty sync
   ↓
VLDD-011  runtime-checked as Struct   ← residual R01
   ↓
VLDD-012  prebuilt stdlib path-derived link set  ← R03
VLDD-013  json.cloneObject / Express as object tax ← R04
VLDD-014  vjblog hard-any typecheck              ← R02
   ↓
VLDD-015  native LLVM ABI for std.re            ← N11
VLDD-016  radix router object ABI               ← N13
VLDD-017  vjblog native smoke                   ← N12
```

Within a single coding turn: one `VLDD-*` task, focused verification, evidence
update, then continue when the user asks to finish remaining tasks (e.g. `/loop`).

## 7. Non-goals

- Reopening soft implicit `any → T`
- Object base-class hierarchy as a workaround for bag typing
- Claiming retired-product or release completion from this plan
- Broader GAP-033/034 escape-analysis / lifecycle automation
- Treating unchecked grammar boxes as the tracker for these defects

## 8. Evidence log

Record completed-task evidence below (command, exit code, notes). Leave blank
until the task is verified.

### VLDD-001

Verified 2026-07-27 on VM after IR lowering emits `IR_TYPE_IS` + `IR_THROW`
for checkable `as T` targets (`object`, `int`, `string`, `bool`, `float`,
`null`, and arrays of those). Implementation: `translate_cast_expr` in
`src/ir/ir_builder.cpp`. Docs: `docs/design/types.md` narrowing section.

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsIntRuntimeReject.vj          # exit 1 — cast failed: expected int
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsObjectRuntimeReject.vj       # exit 1 — cast failed: expected object
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsObjectArrayRuntimeReject.vj  # exit 1 — cast failed: expected [object]
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsIntNarrowContract.vj         # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsObjectNarrowContract.vj      # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsCastNarrowContract.vj        # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyAsObjectArrayRuntimeOk.vj      # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectTypeAnnotationContract.vj   # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyImplicitAssignForbidden.vj     # exit 1 (compile)
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyMemberAccessForbidden.vj       # exit 1 (compile)
```

Note: checkable casts always emit runtime tag validation (including when
semantic recovery refines an `any`-annotated binding toward a concrete kind).
Native ABI product proof remains `VLDD-004`.

### VLDD-002

Verified 2026-07-27. Locked **outcome 1 (strict bag fields)**:

- `type_compatible`: `unknown` as source only for target `any` / `unknown`
- Removed contextual member / `??` adoption of concrete expected types from
  open-object / dynamic left sides (`src/semantic/type_checker.cpp`)
- Literal recovery on open objects may still expose callable field types;
  scalar/bag fields stay `unknown`
- Docs: `docs/design/types.md` object row + narrowing examples
- Express: `stdlib/express/request.vj` empty multi-value query list annotated
  `mut values: [any] = []` so `[unknown]` empty arrays do not falsely require
  soft unknown→string through `array.push`

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectFieldImplicitAssignForbidden.vj  # exit 1 (compile)
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectFieldAsNarrowContract.vj         # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build src/runtime/nativeLinkEntry.vj --emit obj -o /tmp/libvj_stdlib_native.o --no-cache  # exit 0
zig build  # exit 0 (stdlib native bundle)
```

### VLDD-003

Verified 2026-07-27. Dependency semantic failures keep owning module path +
span; CLI prints `path:line:col: message`. Import collapse no longer
re-attributes dependency errors to the importer’s import line.

- `SemanticError.file_path` + `semantic_add_error_at` (`include/vj/semantic_analyzer.hpp`,
  `src/semantic/semantic_analyzer.cpp`)
- `VJModuleDiagnostic` capture on failed module load; import failure re-emits
  cached ERROR-module diagnostics (`src/module/module.cpp`)
- Dedup identical `(path,line,col,message)`; type warnings not promoted to
  fatal semantic errors when copying `TypeError` → `SemanticError`
- CLI/build print path-prefixed diagnostics (`src/main.cpp`, `src/build/build.cpp`)

```bash
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testCrossModuleSemanticDiagPath.vj --emit obj -o /tmp/diag.o --no-cache
# exit 1 — error at .../diagDepTypeMismatch.vj:4:9 (not importer import line)
$VJ_ARTIFACT_ROOT/bin/vj build src/runtime/nativeLinkEntry.vj --emit obj -o /tmp/nle.o --no-cache  # exit 0
zig build  # exit 0
```

### VLDD-004

Verified 2026-07-27 on host native. Shared NaN-box / handle ABI with VM:

- Open `object` bags: native dyn-object handles; field get/set by name
- `any` / `object` share tagged `VjValue` bits on the LLVM i64 ABI
- Runtime-checked `as T` uses `IR_TYPE_IS` → `vj_rt_value_is_type`
- Root fix: INT-tagged legacy `VjDynArray` handles are classified as arrays
  for `IR_TYPE_IS` (must not use `VJ_TAG_ARRAY`, which would mis-cast layout
  as `VjArray`). Uncaught string throws print the message text.

Tightened 2026-07-27 (product gate beyond smoke):

- Express-class native E2E: repeated query + multipart field bags + `object`
  field `as int` on a real native exe
- Root fix for Express native link: prebuilt-bundle whitelist now includes
  `std/object` so folded entry units do not redefine symbols already in
  `libvj_stdlib_native.o`

```bash
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testNativeObjectAnyAbiSmoke.vj -o /tmp/vj_smoke --no-cache && /tmp/vj_smoke  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testObjectFieldAsNarrowContract.vj -o /tmp/vj_obj --no-cache && /tmp/vj_obj  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAnyAsObjectArrayRuntimeOk.vj -o /tmp/vj_arr_ok --no-cache && /tmp/vj_arr_ok  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAnyAsObjectArrayRuntimeReject.vj -o /tmp/vj_arr_bad --no-cache && /tmp/vj_arr_bad  # exit 1 — cast failed: expected [object]
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAnyAsIntRuntimeReject.vj -o /tmp/vj_int_bad --no-cache && /tmp/vj_int_bad  # exit 1 — cast failed: expected int
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAnyAsIntNarrowContract.vj -o /tmp/vj_int_ok --no-cache && /tmp/vj_int_ok  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testNativeExpressObjectAnyE2E.vj -o /tmp/vj_express_e2e --no-cache && /tmp/vj_express_e2e  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/express/testRequest.vj -o /tmp/vj_req --no-cache && /tmp/vj_req  # exit 0
zig build  # exit 0
```

### VLDD-005

Verified 2026-07-27. Locked **dynamic-tag only**: semantic `TYPE_OBJECT` is not
a separate IR/machine type; IR lowers to `IR_TYPE_ANY`; VM/native share the
tagged dynamic-value ABI proven by `VLDD-004`.

- Docs: `docs/design/types.md` §2.4 IR/runtime representation + appendix C
- IR: `src/ir/ir_builder.cpp` TYPE_OBJECT → IR_TYPE_ANY comment lock

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectDynamicTagAbiContract.vj   # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testObjectDynamicTagAbiContract.vj -o /tmp/vj_obj_tag --no-cache && /tmp/vj_obj_tag  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testNativeObjectAnyAbiSmoke.vj -o /tmp/vj_smoke --no-cache && /tmp/vj_smoke  # exit 0
```

### VLDD-006

Verified 2026-07-27. Locked **keep reserved** (no executable schedule in this
plan): matrix `reserved`/`mixed` rows, Invalid fixtures, and language/API docs
agree. FAQ no longer teaches `typeof` as a runtime API.

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypeofExpressionReservedInvalid.vj      # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInstanceofExpressionReservedInvalid.vj  # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDeleteExpressionReservedInvalid.vj      # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testReservedKeywordExpressionInvalid.vj     # exit 1 (new)
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testPointerValueOperatorsReservedInvalid.vj # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDereferenceValueOperatorReservedInvalid.vj # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testRangeReservedInvalid.vj                 # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInclusiveRangeReservedInvalid.vj        # exit 1
```

Docs: `docs/plan/vj-language-operator-capability-matrix.md`,
`docs/reference/language-reference.md`, `docs/reference/api-reference.md`,
`docs/design/grammar.md`, `docs/guides/FAQ.md`.

### VLDD-007

Verified 2026-07-27. Locked empty-array rules:

- Unannotated `[]` → `[unknown]` (infer + check aligned; not `[any]`)
- Expected-context / `[unknown]` collector adopts `[T]` (container refinement)
- Fresh empty + `array.push` refines binding element type
- Express: removed all `[] as [T]` (5 → 0)

Tightened 2026-07-27 (real `as [any]` reduction, not empty-array-only):

- Express query/multipart/template paths now use `json.arrayLength` /
  `json.arrayGetValue` / `json.arrayPushValue` / `json.array()` instead of
  VJ `[any]` casts; Express `as [any]` count **14 → 0**
- `json.asArray` is the owned narrowing helper when a VJ `[any]` handle is
  actually required (mirrors `json.asObject`)

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEmptyArrayRefinementContract.vj  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectFieldImplicitAssignForbidden.vj  # exit 1
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/express/testRequest.vj -o /tmp/vj_req --no-cache && /tmp/vj_req  # exit 0
zig build  # exit 0 (NLE + Express)
# Express counts: [] as [T] 5→0; as [any] 14→0
```

### VLDD-008

Verified 2026-07-27. Locked product boundary in `docs/design/types.md` §10.0:

- `impl` synthesis → interface value + method call (VM + native)
- Interface → `any` allowed; `any` → interface requires `as Interface`
- Non-interface dynamic values fail at the `as` site (IR emits interface
  runtime type id `0x20000000|id` via `IR_TYPE_IS`)
- Soft `any → Interface` fixtures migrated to `as`

Tightened 2026-07-27 (DX): fail message is
`cast failed: expected interface value` (interface type-id space and
`TYPE_INTERFACE` both take this path; no longer the generic
`expected interface or named type` AST fallback).

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInterfaceExecutionContract.vj                 # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testImportedInterfaceRuntimeDispatchContract.vj   # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInterfaceAnyRoundtripContract.vj              # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInterfaceProductBoundaryContract.vj           # exit 1 — cast failed: expected interface value
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testImportedInterfaceRuntimeDispatchContract.vj -o /tmp/vj_iface --no-cache && /tmp/vj_iface  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testInterfaceProductBoundaryContract.vj -o /tmp/vj_iface_msg --no-cache  # then run → exit 1 — expected interface value
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testGenericInterfaceNonNullableConstraintInvalid.vj  # exit 1
```

### VLDD-009

Verified 2026-07-27. Bounded matrix `string`/`int`/`bool` (+ existing
`testTypedCatch*` for float/array/struct) matches on VM and native. Docs:
`docs/design/types.md` typed-errors note — opaque external pointers are
non-owning and not silent product errors.

Tightened 2026-07-27 (coverage): opaque-pointer negative is an explicit
VLDD-009 evidence owner —
`test_native_runtime_async_untyped_external_error_opaque` (unregistered
`void*` rejects without typed-error registry or aggregate roots).

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedErrorAbiParityMatrix.vj   # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testTypedErrorAbiParityMatrix.vj -o /tmp/vj_err --no-cache && /tmp/vj_err  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCatchPrimitiveValuesContract.vj  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testTypedCatchPrimitiveValuesContract.vj -o /tmp/vj_prim --no-cache && /tmp/vj_prim  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCatchUserStructContract.vj  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testTypedCatchUserStructContract.vj -o /tmp/vj_struct --no-cache && /tmp/vj_struct  # exit 0
zig build test-native-runtime-strings  # exit 0 — includes opaque external error negative (322/322)
```

### VLDD-010

Verified 2026-07-27. Honesty links + limits stated in:

- `docs/design/types.md` (overview + VLDD contracts)
- `docs/design/grammar.md`
- `docs/reference/language-reference.md`
- `docs/stages/stage9c-express-commercial-readiness.md`
- `docs/plan/vj-language-grammar-contract-audit.md` sync checkpoint
- `docs/guides/FAQ.md` (no longer teaches reserved `typeof`)

```bash
rg -n 'VLDD-010|design-defect-closure-plan-2026-07-27' \
  docs/design/types.md docs/design/grammar.md \
  docs/reference/language-reference.md \
  docs/stages/stage9c-express-commercial-readiness.md \
  docs/plan/vj-language-grammar-contract-audit.md
```

All `VLDD-001`..`010` checkboxes in this plan are complete.

### VLDD-011

Verified 2026-07-27. User-struct `as Struct` now emits `IR_TYPE_IS` against
`vj_user_exception_type_id(struct_name)` (same space as typed-catch /
`object_new_typed`). Wrong struct or primitive fails at the cast site with
`cast failed: expected struct value` — no silent field reinterpretation.

Root fix: `ir_builder_runtime_type_id_for_semantic` handles `TYPE_STRUCT`;
fail-message branching checks the `0x80000000` struct id space before the
`0x20000000` interface heuristic (FNV hashes can set both lower bits).

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStructAsNarrowContract.vj --no-cache          # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStructAsWrongIdentityReject.vj --no-cache     # exit 1 — expected struct value
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStructAsPrimitiveReject.vj --no-cache         # exit 1 — expected struct value
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testStructAsNarrowContract.vj -o /tmp/vj_struct_ok --no-cache && /tmp/vj_struct_ok  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testStructAsWrongIdentityReject.vj -o /tmp/vj_struct_bad --no-cache  # run → exit 1 — expected struct value
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCatchUserStructContract.vj               # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInterfaceProductBoundaryContract.vj           # exit 1 — expected interface value
```

### VLDD-012

Verified 2026-07-28. Root fix: `ir_import_path_is_prebuilt_bundle` no longer
maintains a hand-curated `prebuilt_std_modules[]` name list. Product modules
under `stdlib/` / `std.*` / Express paths are path-derived (aligned with
`ir_module_path_is_prebuilt_stdlib`); `fnTestLib` is excluded.

NLE expanded with product std imports Express/vjblog need beyond the prior
closure (`array`, `object`, `math`, `dispatch`, `env`, `net`, `ws`, …).
`std.re` stays out of NLE until `vj_regex_*` is declared for LLVM native
(pre-existing native gap — importing `re` into NLE fails with
`_regex_new` unavailable). Path-derived still marks `re` as external-link;
native apps that import `re` remain blocked by that ABI gap, not by allowlist
drift.

```bash
zig build  # exit 0 — rebuilds libvj_stdlib_native.o
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testNativeExpressObjectAnyE2E.vj -o /tmp/e2e --no-cache && /tmp/e2e  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/express/testRequest.vj -o /tmp/req --no-cache && /tmp/req  # exit 0
```

### VLDD-013

Verified 2026-07-28. Added `json.cloneObject(value: any) -> object` (clone +
`nodeType`/`asObject` honesty, empty object on non-object). Replaced all 10
Express `json.clone(...) as object` call sites with `json.cloneObject(...)`.
Remaining Express `as object` is unrelated (`template.vj` `objectKeyCount`).

```bash
zig build  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testApp.vj --no-cache      # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testNativeExpressObjectAnyE2E.vj -o /tmp/e2e --no-cache && /tmp/e2e  # exit 0
rg -n 'json\.clone\([^)]*\) as object' stdlib/express  # no matches
```

### VLDD-014

Verified 2026-07-28. vjblog hard-any migration:

- Repository lookups that can miss return `object?` (not `object` + `null`)
- Open-object field reads narrow with `as string` / `as int` / `as bool` /
  `as [object]` at use sites
- Template callbacks take `any` and narrow inside; immutable `options` fixed
- Native gate: `setViewCacheEnabled` bool ABI was broken because imported call
  sites rebuilt signatures via param-name symbol lookup, colliding with export
  `enabled(app, key)` and typing the `enabled: bool` param as a function
  (`IR_TYPE_FUNCTION` → LLVM `ptr`). Root fix in
  `ir_builder_make_function_type_from_decl`: prefer spelled param types; only
  accept `SYMBOL_VARIABLE` / `SYMBOL_PARAMETER` for name lookup. Also prefer
  already-compiled `IRFunction` types for imported refs.

```bash
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog.o --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/express/testAppSettingsTypedContract.vj -o /tmp/settings --no-cache && /tmp/settings  # exit 0
zig build  # exit 0
```

### VLDD-015

Verified 2026-07-28. Native handle-based `vj_regex_*` ABI for LLVM:

- `src/runtime/vj_native_regex.cpp` + `vj_regex_engine_alias.hpp` (engine
  symbols renamed under `-DVJ_NATIVE_REGEX_ABI` to avoid colliding with
  handle-ABI `vj_regex_test`)
- Wired through `declare_runtime_functions`, `build.zig`, `native_codegen.cpp`,
  and NLE `import re from "std.re"`

```bash
zig build  # exit 0 (NLE includes re)
$VJ_ARTIFACT_ROOT/bin/vj build /tmp/re_native.vj -o /tmp/re_native --no-cache && /tmp/re_native  # exit 0
# non-prebuilt fold path also verified (NLE moved aside) + VM `vj run`
```

### VLDD-016

Verified 2026-07-28. Express radix route index is `object`-typed:

- `stdlib/express/radixRouter.vj`: `radixTreeNew` / `radixInsert` /
  `radixSearch` / `routerToRadix` take/return `object`

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterNativeTreeContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterPrecedenceContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testExactRouterPattern.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/express/testRadixRouterNativeTreeContract.vj -o /tmp/radix_n --no-cache && /tmp/radix_n  # exit 0
zig build  # exit 0
```

### VLDD-017

Verified 2026-07-28. vjblog native exe boots under controlled env.

Root causes fixed (not workarounds):

1. Native `db.execParams` rejected INT-tagged DynArray param handles
   (`vj_native_db.cpp` now uses `vj_rt_value_is_type(..., ARRAY)`).
2. Native route registration appeared hung because
   `native_stored_value_is_root` re-walked every stored root graph on each
   object field mutation; it now uses the existing
   `g_native_stored_value_root_counts` index (O(1)). Handle registries also
   use `unordered_set` for membership.

```bash
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testDbExecParamsArrayContract.vj -o /tmp/db_params --no-cache && /tmp/db_params  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDbExecParamsArrayContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj -o /tmp/vjblog_native --no-cache  # exit 0
ROOT=$(mktemp -d /tmp/vjblog-native-smoke.XXXXXX) && mkdir -p "$ROOT/home" "$ROOT/runtime"
HOME="$ROOT/home" VJ_ENV=test VJBLOG_ROOT="$ROOT/runtime" /tmp/vjblog_native
# exit 0 — prints Root, Prewarmed templates, Skipping app_listen; creates data/vjblog.db
zig build  # exit 0
```

### VLDD-018

Verified 2026-07-28. `std/json` `as [any]` collapsed to sole `asArray` site:

- `emptyAnyArray()` annotated collector; `parseArray` / `readObjectArray*` /
  `getValueAtArrayDefault` route through `asArray`
- `stringArray` uses `arrayLength` / `arrayGetValue` (no materialize cast)

```bash
rg -n ' as \[any\]' stdlib/std/json.vj  # only asArray body
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonAsArrayContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testJsonAsArrayContract.vj -o /tmp/json_arr --no-cache && /tmp/json_arr  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonSiblingExports.vj --no-cache  # exit 0
```

### VLDD-019

Verified 2026-07-28. Finite N15 slice on densest viewModel:

- `vjblog/src/admin/viewModels/users.vj` uses `json.objectGetString` /
  `objectGetStringDefault` — mechanical `as string` count **34 → 0**
- `vj build vjblog/app.vj --emit obj` exit 0

```bash
rg -c ' as (string|int|bool)' vjblog/src/admin/viewModels/users.vj  # 0
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog.o --no-cache  # exit 0
```

### VLDD-020 / VLDD-022

Verified 2026-07-28. Express template object-shaped slice:

- Truthiness: `json.hasObjectValue(value)` (removes `as object`)
- Cache load/get return `object` (not open `any`)

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateLocalsIntegration.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateRenderWithConfigContract.vj --no-cache  # exit 0
rg -n ' as object' stdlib/express --glob '*.vj'  # radix route element only
```

### VLDD-021

Verified 2026-07-28. Param/export name-collision fixture:

- `tests/misc/paramExportNameCollisionHelper.vj` +
  `testParamExportNameCollisionContract.vj`

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testParamExportNameCollisionContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testParamExportNameCollisionContract.vj -o /tmp/pc --no-cache && /tmp/pc  # exit 0
```

### VLDD-023

Verified 2026-07-28. Callable-recovery residual locked in docs; scalar soft
reopen still forbidden:

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testObjectFieldImplicitAssignForbidden.vj --no-cache  # exit 1
# docs/design/types.md notes callable-literal recovery as explicit residual
```

### VLDD-024

Verified 2026-07-28 (documentation lock only). **D08 escape analysis /
automatic ownership remains a deferred non-goal.** VLDD-017’s
`native_stored_value_is_root` O(1) counts-map fix is ownership-index
performance, not escape analysis. No D08 implementation in this plan.

### VLDD-025

Verified 2026-07-28. Express hard-any fixture repair:

- `testJsonNodeTypeRegression.vj`: `json.text(looseText)` for parseLoose any
- `testTemplateRenderer.vj`: evaluateExpression results `as bool`; annotated
  `[string]` includeRoots collectors

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateRenderer.vj --no-cache  # exit 0
```

### VLDD-026

Verified 2026-07-28. Admin viewModel DX batch:

- contacts/comments/categories/tags: `as string|int|bool` **48 → 0**
- Pattern: `json.objectGetString` / `objectGetStringDefault`

```bash
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog.o --no-cache  # exit 0
```

### VLDD-027 / VLDD-028

Verified 2026-07-28.

- Radix: `json.asObject(array.getAt(...))`; Express `as object` = 0
- `objectStringFields`: annotated empty `[StringField]` collector

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterNativeTreeContract.vj --no-cache  # exit 0
rg -n ' as object' stdlib/express --glob '*.vj'  # none
rg -n '\[\] as \[' stdlib/std/json.vj  # none
```

### VLDD-029

Verified 2026-07-28. Template-request helpers return `object`:

- Admin/public surface `build*TemplateRequest` + discovery + adminRenderData
- Removed call-site `as object`; `vjblog \) -> any` = 0

```bash
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog.o --no-cache  # exit 0
```

### VLDD-030 / VLDD-031

Verified 2026-07-28 (lock notes):

- **N24/N25 intentional:** Express template AST/eval and request `*Value`
  APIs remain `-> any` as dynamic wire/eval surfaces. Not unfinished soft
  reopen.
- **N29/N30 locked:** D08 escape analysis stays deferred non-goal; callable
  literal recovery remains documented residual (VLDD-023/024).

### VLDD-032

Verified 2026-07-28. Public field-narrow batch (N31 finite):

- `publishedPageRequestSupport.vj` / `viewModels/listing.vj` /
  `viewModels/archive.vj`: `as string|object` **43 → 0**
- Pattern: `json.objectGetString` / `objectGetStringDefault` / `json.asObject`
- vjblog remaining `as T` sites: **170 → 127**

```bash
rg -c ' as (string|int|bool|object)' \
  vjblog/src/public/publishedPageRequestSupport.vj \
  vjblog/src/public/viewModels/listing.vj \
  vjblog/src/public/viewModels/archive.vj  # none
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog032.o --no-cache  # exit 0
```

### VLDD-033

Verified 2026-07-28. Next N31 slice:

- `sitemap.vj` / `admin/handlers/posts.vj` / `staticPages.vj`: **28 → 0**
- vjblog remaining `as T` sites: **127 → 99**

```bash
rg -c ' as (string|int|bool|object)' \
  vjblog/src/public/viewModels/sitemap.vj \
  vjblog/src/admin/handlers/posts.vj \
  vjblog/src/admin/viewModels/staticPages.vj  # none
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog033.o --no-cache  # exit 0
```

### VLDD-034

Verified 2026-07-28. Next N31 slice:

- `postPageRequestSupport` / `admin/processes/users` / `feed` /
  `postMetaSupport` / `settings` / `viewModels/posts`: **34 → 0**
- vjblog remaining `as T` sites: **99 → 65**

```bash
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog034.o --no-cache  # exit 0
```

### VLDD-035

Verified 2026-07-28. Next N31 slice:

- archive/preview/posts-process/posts-repo/media upload collectors cleared
- Root-cause media: annotate `[string]` collectors (no `getAt as string`)
- Repo unwraps: `objectGetInt` / `objectGetObject`
- vjblog remaining `as T` sites: **65 → ~41**

```bash
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog035.o --no-cache  # exit 0
```

### VLDD-036

Verified 2026-07-28. N31 closed:

- Cleared remaining ~41 mechanical casts across 27 vjblog files
- vjblog `as string|int|bool|object` count: **41 → 0**
- Pattern: `json.objectGet*` / `asObject` / typed collectors

```bash
rg -c ' as (string|int|bool|object)' vjblog --glob '*.vj'  # none
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog036.o --no-cache  # exit 0
```

### VLDD-037

Verified 2026-07-28. N38 closed — typed list unwrap:

- Root cause: open-object Result bags erase `[object]` element types
- Fix: `PublicListResult { status, posts: [object] }` at posts repo boundary
- JSON fixtures: `json.parseObjectArray` / `asObjectArray` (no `as [object]`)
- vjblog `as [object]` count: **8 → 0**

```bash
rg -n ' as \[object\]' vjblog --glob '*.vj'  # none
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog037.o --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonAsObjectArrayContract.vj --no-cache  # exit 0
```

### VLDD-038

Verified 2026-07-28. N43 closed — Express real `as` cleared:

- `errorCore.normalizeErrorDetailsValue`: `json.text` after `isStringValue`
- `template.templateIsTruthy`: `json.text(value) == "true"` after boolean kind
- Express real `as string|bool|object|any` count: **2 → 0**

```bash
rg -n ' as (string|int|bool|object|any)' stdlib/express --glob '*.vj' | rg -v '///|//'  # none
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateRenderer.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog038.o --no-cache  # exit 0
```

### VLDD-039

Verified 2026-07-28. Class-A object-shaped bags closed; wire `any` locked:

- Express template: AST nodes/`data` bags/`merge`/`compose` → `object` /
  `[object]`; evaluate roots → `object`; expression results stay `any`
- Express `viewSupport` render bags → `object`
- vjblog render/`data` bags → `object`; slice rewrite callbacks →
  `func(object)`; empty bags use `json.object()` (not `"{}"`)
- Remaining intentional `any`: request/body/error/`sendJson` wire values,
  template expression truthiness/display, `configValue`, SQL `params`,
  query `parseRecordInt`

```bash
rg -n 'data: any|nodes: \[any\]' stdlib/express --glob '*.vj'  # none
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateRenderer.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog039.o --no-cache  # exit 0
```

### VLDD-040

Verified 2026-07-28. Post-039 DX residuals L06/L12 closed:

- `json.objectGetObjectArray` / `readObjectObjectArray` added
- Express template + radixRouter use typed getters (no
  `asObjectArray(objectGetArray(...))` double tax)
- `std.json` kind-checked `as string` → `text(...)` (sole remaining cast:
  intentional `as [any]` in `asArray`)

```bash
rg -n ' as (string|int|bool|object)' stdlib/std/json.vj | rg -v '///|^\s*//'  # none
rg -n 'asObjectArray\(json\.(objectGetArray|readObjectArray)' stdlib/express --glob '*.vj'  # none
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonAsObjectArrayContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTemplateRenderer.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRadixRouterPrecedenceContract.vj --no-cache  # exit 0
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog040.o --no-cache  # exit 0
```

## 9. Status snapshot (2026-07-28)

| Wave | Tasks | State |
| --- | --- | --- |
| A Trust | `VLDD-001`..`004` | Complete |
| B Product/DX | `VLDD-005`..`009` | Complete |
| C Docs | `VLDD-010` | Complete |
| D Residual | `VLDD-011`..`017` | Complete |
| E Post-017 | `VLDD-018`..`024` | Complete |
| F Post-024 | `VLDD-025`..`031` | Complete |
| G Post-031 / N31 | `VLDD-032`..`036` | Complete |
| H N38 list unwrap | `VLDD-037` | Complete |
| I N43 Express as | `VLDD-038` | Complete |
| J object-bag any | `VLDD-039` | Complete |
| K typed getters | `VLDD-040` | Complete |

**Next exact software task:** none in this plan — `VLDD-001`..`040` verified.
Locked intentional Express/`vjblog` wire `any` is now owned by the follow-on
`docs/plan/vj-jsonvalue-product-plan-2026-07-28.md` (`JV-*`). Deferred D08 and
D09 (other owner) remain non-goals — never soft `any→T`.
