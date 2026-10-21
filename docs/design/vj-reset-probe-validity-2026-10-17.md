# Reset probe validity at the client close boundary

Status: design recorded before maintained checker changes. This changes evidence
acquisition, not runtime cancellation, SQLite waiting policy or HTTP behavior.

## Baseline and attribution limit

The retained 5753defe historical executable and its checked programs reproduce a
missing-abort observation when a controlled 150ms client delay expires the earlier
pending snapshot. A full HTTP500 response is peeked before sending RST. During the
subsequent acknowledgement wait, all801 sampled main-thread stacks are in the host
loop's kevent wait, not in synchronous SQLite execution. This falsifies the initial
blocking hypothesis for that controlled reproduction. The original failed source
acquisition lacks a pre-reset completion witness, so its exact cause remains
unproven; the historical blocker must not close merely because this symptom matches.

Both retained and current executables may legitimately finish the contended request
after the configured100ms SQLite busy budget. [SQLite](https://www.sqlite.org/c3ref/busy_timeout.html)
describes that bounded waiting policy. [Node's event-loop guidance](https://nodejs.org/learn/asynchronous-work/dont-block-the-event-loop)
continues to support the already implemented worker-only asynchronous database
boundary, but it does not prove this original failure's cause.

## Selected correction and invariants

The checker currently peeks, then parses the trace, writes an evidence record and
sets socket linger before closing. Those operations can expire the snapshot. Keep
its initial check, prepare trace/record first, and recheck the socket directly
before configuring linger and closing. No trace scan or evidence write occurs between a successful final
pending check and the timestamped close. A small unavoidable completion/close race
still exists; the existing post-attempt completion witness remains necessary.

On a readable final check, retain the observed bytes and exact check timestamp.
A matching raw completion event before that timestamp proves an expired probe with
no deliberate RST attempt. It establishes neither cancellation success nor a runtime propagation
failure. Missing/mismatched/untimed witnesses cannot substitute. The reporter keeps
cancel observations unknown for this authenticated no-reset case. Preserve actual
attempt timestamps separately; never label a planned close as an attempted deliberate reset.

Every unsuccessful acquisition retains its inputs, failure and zero validated
cancelled responses. Existing cancellation, error, body/header, side-effect and
shutdown checks remain. No retry-until-pass loop, longer timeout, alternate runtime
selector or synthetic completion metric is added.

Placement is product verification. Backend/automation benefit is trustworthy
lifecycle acceptance; agents can distinguish a completed request from a lost cancel.
Complexity is one final socket check and an explicit no-attempt evidence state. The
fixed G/R/I/C/B/P populations and performance unknowns remain unchanged.

Acceptance: a maintained witness-forgery unit case; controlled historical negative
reproduction; current negative control classified unknown rather than cancellation
success; and fresh ordinary source/program/AOT service acquisitions. No new Node
comparison. The original historical failure remains open unless independently proved.
