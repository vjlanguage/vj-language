# Feedback and cursor promotion within the first product invocation

Status: design recorded before implementation; implemented and under qualification.
Six ordinary CLI mechanism cases, guarded Fast/Safe suites and fresh three-lane
service qualification pass. The scoped promotion defect is closed; complete
five-tier qualification and numeric performance remain unproven.

## Baseline and root

The ordinary synchronous product enables promotion only after publishing the first
entry result. A single CLI run never submits a second entry. A real source fixture
executes4096 helper calls correctly, with53269 checked instructions and zero native
instructions/runs/publications. A second boundary chooses a rooted frame's tier only
once at invocation entry. Moving the enable flag alone cannot promote a long-running
root loop. HTTP additionally gates promotion on eight published responses, creating
a separate application-driven eligibility rule unrelated to function hotness.

## Compared designs

V8's [Sparkplug design](https://v8.dev/blog/sparkplug) shares interpreter-compatible
frames and supports switching at bytecode positions. Its
[optimizing-tier design](https://v8.dev/blog/maglev) separates low-cost baseline
execution from later optimization. VJ already has shared checked layouts, a durable
block/instruction/predecessor cursor, bounded scheduler turns and version-pinned
native code. Use those boundaries rather than reentering a function, priming an
embedding session, adding rooted whole-function eligibility caches or another VM.

## Selected design and invariants

- Semantic/package admission and all module initializers finish before optional
  product promotion is enabled. Product source, ordinary artifacts, AOT packages,
  HTTP and automation then use the same function/work feedback owner. No response
  counter or completed-product result is required to enable that owner.
- The first function invocation still supplies only one feedback sample. Existing
  entry thresholds8/64/256 remain; no eager native compilation is added at admission.
- Supplement call samples with consumed scheduler execution budget: each4096 units
  contributes one hotness sample. Native and checked budget accounting use the same
  units, including borrowed work charged to the current frame. Partial turns carry
  an atomic bounded remainder per function, independent of scheduler quantum size.
- Saturating hotness counters are not literal invocation counts after work sampling.
  Remainders use modulo arithmetic without overflowing on large budgets. Storage is
  one extra atomic remainder per checked function; no new root or code owner exists.
- At existing advance boundaries, rooted frames may select the currently published
  baseline/JIT/trace version without replaying entry, arguments, effects or PHIs.
  The same frame words, initialization flags, live references and cursor survive.
  Existing native resume labels restore cached operands and guard trace suffixes.
- Count an invocation once, then record only consumed budget at its ordinary
  boundary. Revisiting a suspended frame cannot manufacture entry feedback.
- Compilation remains optional bounded background work. Eligibility polling does
  not wait for a future. OOM, unsupported/no-profit regions and unavailable code
  retain typed execution. Function-native entry preparation retains its existing
  owning contract; no new synchronous optimizing compilation is introduced.
- Retired generations cannot consume new feedback or publish/select native versions.
  Existing frames keep checked state and pinned active native versions alive.
- Borrowed callee eligibility/capability proofs stay unchanged. Rooted fallback
  always resumes the existing cursor; no additional whole-function cache is added.
- Cancellation, scheduler fairness, GC/root enumeration, host publication, failure
  and shutdown boundaries do not change. Initializer failure enables no promotion
  and executes no entry. No artifact format or public language API changes.

## Migration and acceptance

Retain pre-repair ordinary CLI source/program/AOT reachability evidence. Implement
common post-initializer enabling, work feedback and cursor refresh; retire the HTTP
response-count rule and post-result rule, with no compatibility switch. Update stale
comments that claimed all first-root execution must stay interpreted.

Verify source/program/AOT ordinary first-invocation helper and root-loop fixtures,
exact outputs, actual native execution of their own function IDs, promotion after
initialization, and background JIT/trace publication where profitable. These are
mechanism correctness probes, not performance benchmarks or score inputs. Keep
source-cold/artifact/AOT evidence separate. No Node comparison is allowed.

Maintain feedback arithmetic/quantum/cold/retirement checks, existing small-quantum
native/trace fallback, managed reference/host-effect/GC tests and generation races.
Run guarded Fast/Safe product/database/GC/scheduler suites and fresh ordinary service
gates. Qualify true work progress rather than embedding warm-up or sleeps. Record
all failed acquisitions and current source/binary identities. If native resume is
incorrect, fix its owning emitter/frame boundary rather than narrowing eligibility.

Placement is common core tier feedback and product admission. Backend and automation
benefit is reachable promotion within one execution; agents gain attributable entry
and work signals. Complexity increases by bounded feedback storage/polling and falls
by deleting application-specific gates. Numeric startup/runtime benefit is unknown;
whole-goal acceptance and all six performance categories remain separate.


## Review qualification additions

Review found that retirement can race with enable after its initial retired check.
Both transitions now use the existing publication mutex; retirement remains final.
A synchronized concurrent test supplements the sequential lifecycle check without
claiming deterministic reproduction of the old interleaving.

The first acquisition oracle could credit duplicate names or global JIT/trace
counters to the wrong function. Diagnostic profiles now bind the checked entry ID
and retain per-function tier attempts, charged instruction budget and actual trace
completion counts. They remain optional, scheduler-thread-owned diagnostics and
cannot influence tier choice. Arrays are allocated with other profile bindings
before publication; construction failure leaves an unpublished reusable owner.
Every case requires its own target ID, positive target JIT work and trace work,
plus authenticated source/package/AOT admission and exact output. The gate retains
its imported helper and identities. These additions establish attribution, not
performance or full five-tier acceptance. Budget counts include dispatch/block
accounting and are not claimed as literal committed language instructions.


The first widened Fast acquisition aborts in the scheduler fixture: standard
assertions elide required bind/prepare side effects under NDEBUG. The maintained
scheduler regression now uses the existing always-on VJ_TEST_REQUIRE contract.
This changes test execution, not scheduler product semantics. Preserve the abort
and require actual release-mode scheduler assertions to run before acceptance.
