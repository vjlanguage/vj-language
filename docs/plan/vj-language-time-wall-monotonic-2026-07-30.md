# VJ Wall-Clock versus Monotonic Time

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-017.1`  
**Status:** Contract defined. Timezone/formatting, randomness, identifiers, and
platform tests remain `VJLANG-LT-017.2`–`017.5`.

## Scope

This contract locks which `std.time` clocks are wall time, which must be
monotonic for elapsed measurement, and which product uses are forbidden.
It does not redefine timezone formatting (`017.2`) or ship a new clock API in
this define step beyond naming the required public monotonic surface.

## Inventory (honest baseline)

| API / symbol | Clock class | Public today | Notes |
|---|---|---|---|
| `std.time.now()` → `_time_now` | Wall | yes | Unix epoch seconds (`time(nullptr)` / equivalent) |
| `std.time.nowMs()` → `_time_nowMs` | Wall | yes | Epoch milliseconds (`gettimeofday` / `FILETIME`) |
| `std.time.sleep(ms)` | Duration wait | yes | Sleeps wall/process time; not a clock read |
| `std.time.year/month/day/hour/...` | Wall calendar | yes | Local civil components from wall clock |
| `std.time.format` / `formatUtc` | Wall format | yes | Owned with `017.2` |
| C `vj_time_nowNs` (`CLOCK_MONOTONIC` / QPC) | Monotonic | **no** public `std.time` export | Exists in `src/stdlib/time_lib.cpp` only |
| Express `time.nowMs()` elapsed | Wall misuse | product debt | Access-log duration currently subtracts wall `nowMs` |

## Definitions

### Wall clock

A clock that tracks civil/UTC epoch time and **may jump** (NTP step, manual
set, leap smearing host behavior). Suitable for:

- timestamps in logs and persisted records
- scheduling absolute deadlines expressed as epoch times
- `format` / `parse` / calendar component APIs

Not suitable alone for:

- measuring elapsed request/frame/tool duration
- timeouts that must not stretch or shrink when the wall clock jumps

### Monotonic clock

A clock that advances only forward relative to a process/boot epoch and is
suitable for elapsed intervals. It has **no** portable epoch meaning and must
not be formatted as a calendar datetime.

Required public surface name (to be exported by a later implement task before
`017.5` claims completion):

| Public name | Return | Semantics |
|---|---|---|
| `std.time.monoNowNs()` | `float` (ns tick as number) | Monotonic nanoseconds since an unspecified origin; differences are elapsed ns |

Rules:

1. `monoNowNs()` must map to `CLOCK_MONOTONIC` on POSIX and
   `QueryPerformanceCounter` scaling on Windows (matching `vj_time_nowNs`).
2. Values from `monoNowNs()` are not comparable across process restarts.
3. Subtracting two `monoNowNs()` samples yields elapsed nanoseconds as a
   non-negative quantity under normal operation (no backward step).
4. `now()` / `nowMs()` must never be documented as monotonic.
5. Product elapsed timing (HTTP duration, frame dt, tool scan duration) must
   use monotonic differences once `monoNowNs` is public; wall subtraction is
   rejected for new first-party code.

## Duration and sleep

1. `sleep(ms)` takes a millisecond **duration**, not an absolute timestamp.
2. Sleep may wake later than requested; it is not a precision timer API.
3. Timeout APIs elsewhere (`std.task.waitFor`) own their own deadline clocks;
   this contract does not redefine them, but recommends monotonic bases for
   relative timeouts.

## Rejected alternatives

1. Treating `nowMs()` deltas as the supported elapsed-time API.
2. Exposing raw `CLOCK_REALTIME` nanoseconds as “monotonic”.
3. Making monotonic values formattable with `strftime` patterns.
4. Silently changing `nowMs()` to monotonic (would break epoch timestamps).

## Relationship to adjacent owners

- Timezone/formatting: `VJLANG-LT-017.2`
- Randomness: `VJLANG-LT-017.3`
- Identifiers: `VJLANG-LT-017.4`
- Tests/platform checks: `VJLANG-LT-017.5`
- Logging timestamps: `VJLANG-LT-016` (wall timestamps; elapsed fields should
  use monotonic once available)

## Verification

`scripts/checks/language/check_vj_time_wall_monotonic_contract.py` verifies the wall/monotonic
split, `monoNowNs` naming, baseline inventory, and rejected alternatives.
