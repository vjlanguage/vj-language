# C++ UTC date-time host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: two native UTC host operations are implemented. Two checked synchronous hosts preserve the
public formatUtc(int,string)->string and parseUtc(string,string)->int? contract.
Formatting uses UTC calendar conversion, never local timezone. Standard strftime
formatting remains platform-defined; output is bounded to 64 KiB. Empty format
returns an empty string. Invalid timestamp conversion and output-limit failures
are host errors, not fabricated timestamps.

Parsing uses the C++ standard get_time grammar with the classic locale and full
input consumption. Unsupported formats and malformed text return null. Embedded
NUL, timezone conversion, ordinal-day, week-date, and epoch-second directives are rejected rather than truncated or
silently interpreted as UTC. Omitted fields default to 1970-01-01 00:00:00 UTC.
Validate calendar dates and time-of-day before computing Unix seconds; do not
normalize February 30 or treat valid Unix -1 as a parse error. Supported calendar
years are bounded by chrono::year (-32767 through 32767). Present Int64 results
use the existing exact-kind optional scalar representation. Source static
checking and host identities remain separate from execution ownership.

Acceptance includes epoch/pre-epoch, leap dates, invalid calendar/time fields,
trailing bytes, embedded NUL, unsupported formats, invalid ABI, owned output,
and ordinary source round trips. Full application metrics remain Unknown until
the complete representative workload executes under each strategy.

## Calendar conversion mechanism

The [C++ calendar specification](https://eel.is/c++draft/time.cal.ymd) separates
calendar validity from conversion to sys_days. Conversion can normalize invalid
dates, so VJ checks year_month_day::ok before conversion. Exact days from the Unix
epoch, including negative days, then combine with validated hour/minute/second.
This avoids local timezone state and preserves valid Unix -1 without confusing it
with timegm's failure sentinel. Classic get_time is a parsing primitive, not a
complete timestamp validator: ordinal/week fields must be converted explicitly
or rejected. The current implementation rejects those unsupported formats.

## Qualification checkpoint

All five CMake selections pass freshly built native date-time tests. Coverage
includes epoch and pre-epoch -1, leap-century/non-leap-century dates, invalid
calendar and clock fields, full-input rejection, NUL, unsupported date/timezone
representations, formatting, empty format, invalid ABI, and out-of-range time.
Read-only C++ review required correction of ignored ordinal/week fields; the
corrected parser explicitly returns null. Windows/platform parity and locale
format parity beyond this macOS qualification remain unverified.
[Component evidence](../plan/evidence/cpp-datetime-host-2026-09-30.json).

B's ordinary UTC round-trip fixture exposed a separate checked IR bug in primitive
null coalescence. The nonempty branch stored an optional directly into a scalar
slot, and generic presence generation treated boxed optionals as always present.
C++ IR generation now emits checked OPTIONAL_HAS and an OPTIONAL_UNWRAP on the
present branch for supported primitive optionals. It keeps lazy RHS evaluation.
The fixture retains its coalescence expressions; source tests verify valid -1,
invalid-date fallback, present zero/false, absent Int/Bool, and fallback side-effect
counts. They return 42 under B. Allocation failure paths attach instructions to
block ownership before constructing their results. Reference-option coalescence
and Float source execution are not qualified by these tests.
[Source evidence](../plan/evidence/cpp-datetime-source-2026-09-30.json) preserves
initial store-type failure and corrected outputs. Frontend regression passes.
The full VJBlog source graph passes date-time imports and stops at intrinsic.markdown.
All full-application A–E performance metrics remain Unknown. Rust/Cargo were
untouched; no commit or push was performed.
