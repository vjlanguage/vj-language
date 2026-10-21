# Host callable composition qualification

This is an acceptance extension, not a compiler/runtime redesign. The current
shared checked package/runtime already executes all three original diagnostics
in Fast/Safe. No functional product change or implementation research is claimed.

## Scope and purpose

Backend/automation code commonly passes library functions through helpers. Keep
three ordinary service/app package fixtures: a typed local function value for
`std.string.byteLen`, an exported function returning that callable, and a generic
helper taking that callable as an argument. All preserve byte/scalar semantics
for a multibyte string, required output and generic package identity through
source, checked source, program and AOT. Agents can reproduce each independently.
The checks belong in package/runtime acceptance, not a platform or runtime path.

For each case, retain direct private-host and filename-owner-spoof rejection and
an uncalled invalid body rejection. These controls do not prove every decoded
private caller or host mutation boundary. Do not close the complete host or
package contract from these ordinary examples.

## Acceptance and evidence

Each configuration has 12 CLI commands, including strict negative outputs and
checked provider instance identity. Three cases in Fast/Safe require 72 commands.
Existing 40 dependency configurations must pass with the maintained checker.
Product binaries are unchanged; preserve their previous authenticated build and
source identities while authenticating the changed checker independently.

Separately requalify actual single-invocation JIT/trace work and HTTP computation
cancellation/shutdown against those same products. Keep source/program/AOT lanes
and actual target instruction counters separate. Publication alone is not proof
of execution. These checks are correctness evidence, with no Node comparisons or
performance acceptance. Failure of a distinct gate must remain visible and change
the next action rather than being hidden by successful callable examples.
