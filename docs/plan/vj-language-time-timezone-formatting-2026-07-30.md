# VJ Timezone and Formatting Behavior

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-017.2`  
**Status:** Contract defined on top of `VJLANG-LT-017.1`. Seeded/crypto
randomness, identifiers, and platform tests remain `VJLANG-LT-017.3`–`017.5`.

## Scope

This contract locks how public `std.time` formats and parses wall-clock
timestamps in local versus UTC zones. It does not add IANA timezone databases,
does not change monotonic clocks, and does not invent a calendar object type.

## Public surface (authoritative)

| API | Zone | Pattern engine | Failure |
|---|---|---|---|
| `format(timestamp, pattern)` | Process local (`localtime`) | `strftime` | Empty string |
| `formatUtc(timestamp, pattern)` | UTC (`gmtime`) | `strftime` | Empty string |
| `parse(timeStr, pattern)` | Process local (`mktime`) | `strptime` (non-Windows) | `-1` |
| `parseUtc(timeStr, pattern)` | UTC interpretation | `strptime` + UTC `mktime` path | `-1` |
| `year/month/day/hour/minute/second` | Process local | n/a | `0` on failure |

Argument order for format/parse is **timestamp/text first, pattern second**,
matching `stdlib/std/time.vj` and VM natives in `vm_stdlib_time.cpp`.

## Timezone model

1. **Local zone** is the process C library zone (`TZ` / system local time).
   VJ does not ship a portable tzdb or `America/Los_Angeles` resolver in this
   wave.
2. **UTC** is fixed civil UTC via `gmtime` / UTC parse helpers.
3. There is no public API to set the process timezone from VJ. Changing `TZ`
   via `std.env.set` is process-global and outside `std.time` ownership.
4. Offset-only helpers that are not exported from `std/time.vj` are not part of
   the product contract even if older C symbols exist (`vj_time_timezone`).
5. Monotonic values from `monoNowNs` (017.1) must not be passed to
   `format` / `formatUtc` / calendar getters.

## Formatting rules

1. Patterns are `strftime` / `strptime` strings. Documented common tokens in
   `std/time.vj` (`%Y`, `%m`, `%d`, `%H`, `%M`, `%S`, `%F`, `%T`, and HTTP-date
   style `%a, %d %b %Y %H:%M:%S GMT` for UTC) are the supported product set.
2. `format` / `formatUtc` take a Unix epoch **second** `int` timestamp
   (`std.time.now()` units), not `nowMs` floats.
3. Successful format returns a non-empty string; failure returns `""`.
4. `formatUtc` for HTTP `Last-Modified` / similar must be paired with
   `parseUtc` using the same pattern for round-trips
   (`tests/stdlib/testFsTimeUtcContract.vj`).
5. Locale-dependent weekday/month names (`%a`, `%b`) follow the process C
   locale; products that need fixed English HTTP dates must not rely on a
   non-C locale being active.

## Parsing rules

1. `parse` interprets the text as local civil time and converts with `mktime`.
2. `parseUtc` interprets the text as UTC civil time.
3. Parse failure returns `-1` (not `0`, which is a valid epoch).
4. On Windows, `parse` / `parseUtc` currently fail closed with `-1` when
   `strptime` is unavailable — that platform gap is explicit debt for `017.5`,
   not permission to invent a second Windows-only format language.
5. Ambiguous DST local times follow host `mktime` / `tm_isdst = -1` behavior;
   VJ does not add a second DST policy.

## Rejected alternatives

1. Embedding IANA timezone IDs as a required `std.time` dependency.
2. Using `nowMs` values directly as `format` timestamps without converting to
   seconds.
3. Treating empty-string format failure as a thrown exception by default.
4. Claiming full ISO-8601 / RFC3339 parsing beyond the admitted `strftime`
   patterns.
5. Formatting monotonic ticks as calendar dates.

## Relationship to adjacent owners

- Wall vs monotonic: `VJLANG-LT-017.1`
- Randomness: `VJLANG-LT-017.3`
- Identifiers: `VJLANG-LT-017.4`
- Platform/Windows parse tests: `VJLANG-LT-017.5`
- Filesystem `lastModified` UTC HTTP dates: existing
  `testFsTimeUtcContract.vj`

## Verification

`scripts/checks/language/check_vj_time_timezone_formatting_contract.py` verifies local/UTC
API split, failure sentinels, pattern engine, and rejected alternatives.
