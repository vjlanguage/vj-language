# C++ Validation Cost Boundary

Status: C++ observer implemented; five builds, fifteen smoke checks, 155 source
gates, assertion-active frontend and six disabled/enabled probes pass. Three
ordinary diagnostic acquisitions validate 30,000 responses.
No performance improvement is claimed. Rust/Cargo remain unchanged.

## Question and scope

The previous validation timer encloses only `type_check_decl`. The pass also
checks listener effects, special semantic rules, error publication and definite
initialization. Historical parent-minus-child durations do not establish which
of these explains the residual. Add one allocation-free pass-local observer
under the existing explicit semantic-detail profiling switch. Emit one aggregate
record per nonempty valid-input pass after global-scope setup, including
subsequent failed and early-returned passes. Invalid/empty-input returns and
global-scope setup precede the observer and produce no aggregate record. Do not change
language checks, execution admission, source traversal or benchmark workload.

## Ownership and measurement contract

The observer borrows the analyzer/source identity until the pass returns. Its
stack lifetime encloses all timed children; its total excludes the preceding
input checks, global-scope setup and profiling-switch lookup. Child wall durations are disjoint:
listener effects; checker setup; special rules; type checking; diagnostic copy;
C++ definite-initialization visitor; checker cleanup. Count checked declarations,
expressions/statements and initialization body validations. Retain total observer
window and explicit completion/success flags; residual remains uncategorized.
Timer overhead and synchronous output remain part of diagnostic acquisition.
Records are not process CPU attribution or comparative performance scores.

Use the ordinary source product, complete static checking, all nineteen public
routes, validated status/body/headers and graceful shutdown. Preserve full
stderr streams, exact source/product/resource identities and disabled/enabled
correctness. Failed output or missing records invalidates attribution rather
than implying zero cost. New product Node ratios remain unknown until fresh
uninstrumented five-policy qualification; old ratios do not transfer.

## Acceptance

Build the selected native product and assertion-active frontend checks. Compare
ordinary source rejection/initialization fixtures with profiling disabled and
enabled. Acquire three complete ordinary nineteen-route diagnostic lifetimes.
Validate phase sums against observer totals and distinct source/pass records;
inspect incomplete/error records explicitly. Review the owning C++ diff before
qualification. Record observed costs, then select the next design from evidence.

## Observed current owner costs

Each capture records 54 distinct source owners (53 dependencies and the entry),
697 checked declarations, 486 initialization body checks, 14,766 checked
expressions and 3,792 checked statements. All records are complete/successful;
all disjoint child sums fit their containing observer totals.

| Child | Run 1, ms | Run 2, ms | Run 3, ms |
|---|---:|---:|---:|
| Total observer window | 4.235 | 4.652 | 4.294 |
| Listener effects | 1.140 | 1.199 | 1.202 |
| Checker setup | 0.017 | 0.021 | 0.018 |
| Special semantic rules | 0.066 | 0.074 | 0.065 |
| Declaration type checking | 2.486 | 2.775 | 2.485 |
| Diagnostic publication | 0.009 | 0.009 | 0.016 |
| Definite initialization | 0.426 | 0.468 | 0.423 |
| Checker cleanup | 0.001 | 0.000 | 0.003 |
| Unclassified residual | 0.090 | 0.106 | 0.082 |

Values are instrumented wall durations, with microsecond clock resolution and
clock/branch costs retained. Aggregate counters represent work, not unique AST
nodes or proof of duplicate checking. Zero rounded children do not prove absent
work. These results exclude special-rule traversal as the main explanation for
the remaining startup cost. Listener effects and body checking are larger
children within this owner; their complete/static safety obligations remain.
They still do not explain the whole frontend or Node CPU difference.

Next, inspect listener-effect dataflow ownership and the frontend's independent
resolution/type-publication phases before choosing a redesign. Keep source
resolution, complete checking and executable materialization as separate proof
obligations. No validation rule deletion or executable-demand shortcut is
selected from these counts.

[Raw evidence and frozen identities](../plan/evidence/cpp-validation-cost-owner-2026-10-03/README.md) (unavailable).
The disabled-observer native control and fresh five-policy Node qualification
are complete. The exact [five-policy results](vj-cpp-validation-five-policy-results-2026-10-03.md)
validate 13 million responses and pass all 600 individual and 60 interval gates. The previous graph/export generation's
formal scores are historical qualification and are not transferred.

## Disabled-observer retained control

Twenty alternating native predecessor/current pairs validate 4,800,000 responses
with source caching and all observation disabled. The only production change is
the pass-local observer. Startup and end-RSS intervals contain one; there is no
established startup improvement. Small observed CPU/throughput/p95 changes are
preserved, but the observer is startup-only and their runtime mechanism remains
unexplained. Do not interpret them as an architectural performance breakthrough.

| Metric | Retained median (min–max) | Current median (min–max) | Paired current/retained [95%] |
|---|---|---|---|
| timeToReadyMs | 43.213708 (40.914792–44.625041) | 43.295312 (42.049625–44.445541) | 0.997372 [0.981426, 1.026781] |
| timeToAllPathsReadyMs | 51.284771 (48.419875–52.953916) | 51.496813 (50.022459–52.737958) | 0.999639 [0.988482, 1.026309] |
| cpuMsPerValidatedResponse | 0.065875 (0.065250–0.067500) | 0.065375 (0.064833–0.066167) | 0.992419 [0.990484, 0.993691] |
| throughputRequestsPerSecond | 20345.286703 (19847.357007–20532.948945) | 20465.302968 (20270.829971–20697.172617) | 1.006823 [1.004372, 1.008938] |
| rssBytes | 84680704.000000 (83689472.000000–85835776.000000) | 84639744.000000 (83591168.000000–85868544.000000) | 1.000385 [0.994399, 1.004386] |
| p95Ms | 1.557521 (1.544625–1.576375) | 1.547542 (1.532291–1.562209) | 0.992426 [0.990381, 0.996254] |
