# Final-goal audit: initializer failure discovery

Date: 2026-10-17 Asia/Singapore. Confirmed open defect; overall RED.
The complete original objective remains active. No Node comparison was run.

## Qualified ownership cleanup remains bounded

The preceding qualified checkpoint is
`docs/plan/vj-final-goal-audit-2026-10-17-product-drive.md`.
Its producer052530c06c1882c6efe082cef1c1eb2001593482d331c244771f66f39403f0c7
passes fresh Fast/Safe suites, CLI78, authority10, promotion6 and services240.
That evidence covers the stated populations, not every initializer or error case.
The duplicate unreachable driver removal remains qualified; it does not establish
complete lifecycle correctness or final-goal completion.

## New counterexample and owning boundary

Evidence: `docs/plan/evidence/product-drive-owner-20261017T144647Z/initializer-failure-probe/`.
The same app.vj contains a global initializer that calls a function executing
assert(false,"INITIALIZER_FAILURE"). Checking succeeds. Ordinary source run,
checked-program run and AOT run all exit0, print MAIN_EFFECT and emit no error.
The expected runtime outcome is a failed initialization, diagnostic and no main
effects. The invalid initial --program build command is separately retained;
the corrected --emit program acquisition supplies actual checked-program evidence.

An entry-control fixture places the same Assert in main: exit1, exact error and
empty stdout. A witness initializer prints INIT_BEGIN before the failed Assert:
output is INIT_BEGIN followed by MAIN_EFFECT, with exit0. This proves the initializer
executed, so the result cannot be attributed to unused global elimination or an
unexecuted assertion. The retained prior producer795652 also executes the same
original app.vj with exit0 and MAIN_EFFECT, proving this defect predates the drive
cleanup. Raw commands, fixture hashes, outputs, traces and producer identities are
retained in disposition.json and individual acquisition records.

The owning code is ComponentProductSession::ensure_initializers. Its completion
callback records a job id but discards FailureKind. It never checks terminal_error,
then marks initialization complete even when the scheduler has reported failure.
The main drive already handles these failure values. The initializer callback
also accepts every terminal job id; its potential child-completion consequence is
an unproven observation, not a second confirmed defect.

Register initializer-terminal-failure-propagation as open. The replacement must
observe its own initializer root, propagate its terminal failure/diagnostic, and
prevent later initializers/main effects. Preserve valid initialization ordering,
root/child lifetimes, canonical globals, GC, tiers and source/program/AOT behavior.
Define invariants and a meaningful regression before implementation. Do not hide
the failure with a source workaround, ignore it as a passing service retry, or
restore another runtime owner.

## Quantitative disposition

G remains one scoped integration pass, one failed lifecycle condition and six
unproven conditions. R4/I4/C12 remain passing within their fresh acquisition scopes.
B moves1 to2 because an additional pre-existing defect is now confirmed, not
because the cleanup caused a measured regression. The historical reset observation
remains open independently. P remains zero accepted and six unknown. All fixed
populations remain unchanged; no effort, duration or overall completion percentage
is estimated. The next confirmed root is initializer terminal failure propagation.
