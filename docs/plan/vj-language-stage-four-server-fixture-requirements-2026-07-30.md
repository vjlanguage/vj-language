# VJ Stage Four — Server Product Fixture Requirements

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-028.1`  
**Status:** Requirements locked for the durable Stage Four server product
fixture. Implementation is `028.2`; failure injection `028.3`; VM/native and
clean-env `028.4`; long-term regression preservation `028.5`.

## Purpose

Define the **smallest complete** durable server product that exercises
configuration, logging shape, networking, database, tasks, and shutdown using
**shipped** public `std.*` surfaces. Web frameworks (Express) are out of scope;
HTTP is not the language identity (`013` / Stage Two deferred matrix).

The existing foundation fixture `tests/misc/testServerProductFixture.vj` remains
a Stage Three smoke shape. Stage Four owns a **separate durable fixture** that
adds real TCP transport and config ingress while staying local and deterministic.

## Product shape (must implement in `028.2`)

One VJ program that:

1. Loads server config from a JSON file (host/port/workers) with optional
   `VJ_SERVER_CONFIG_PORT` env override (compose `std.fs` + `std.json` +
   `std.env`; no `std.config`).
2. Opens an in-memory SQLite database (`std.db`), creates a tiny schema, seeds
   one row.
3. Listens on TCP loopback via `std.socket.listenTcp` (ephemeral port `0` is
   allowed; bind host from config, typically `127.0.0.1`).
4. Admits request work through `std.task` (at least success, not-found, and
   handler-error paths).
5. Serves at least one request over a real TCP accept/read/write/close path
   (line-oriented or fixed small payload — not an HTTP stack).
6. Emits structured log **records** matching the `016` product logging shape
   (in-process sink; `std.log` not shipped).
7. Shuts down by closing tasks, accepted connections, the listener, then the
   database — in that ownership order — and exits `0`.

## Capability matrix

| Capability | Required behavior | Shipped owner | Explicitly deferred |
|---|---|---|---|
| Configuration | JSON file + env port overlay; fail closed on missing required `host` | `015` / `std.fs`+`std.json`+`std.env` | `std.config`, TOML/YAML |
| Logging | Level + logger + message + fields; redact `token`/`password` leaves | `016` contract + in-process sink | Public `std.log` module |
| Networking | `listenTcp` / `acceptTcp` / `readTcp` / `writeTcp` / `close` on loopback | `013` / `std.socket` | HTTP as identity; Express |
| Database | `connect` / `exec` / `query` / `next` / `getInt` / `resultFree` / `close` | `014` / `std.db` SQLite | Postgres/MySQL as L4 ecosystem SPI drivers (not language TODOs); public `DbPool` shipped under LAYER-003.2 |
| Task | `spawn` / `waitFor` / `state` / timeout observation / `close` | `007` / `std.task` | `async`/`await`, channels |
| Shutdown | Close tasks → connections → listener → db; no abandoned handles in happy path | `019` ownership + fixture | Auto-close-on-cancel |

## Observable outputs (for later `029`)

| Signal | Requirement |
|---|---|
| Exit code | `0` on successful run |
| TCP exchange | Client receives a deterministic success payload for the happy path |
| Logs | At least one request-admitted record and one error/redacted record |
| DB | Seeded row readable through the request path |
| Cleanup | All created handles closed; fixture must not leave temp files |

## Failure modes reserved for `028.3`

Requirements only — not implemented in `028.1`:

1. Handler throw becomes an observable error response/log, not process abort
   when caught at the admission boundary.
2. Accept/connect timeout observation without leaking a listener.
3. Partial shutdown after a failed request still closes remaining handles.

## Non-goals

1. Production HTTP server or Express parity.
2. hard-real-time or QPS claims (`026.5` / `027.3`).
3. Multi-host / clean-CI packaging (owned by `028.4` / release lanes).
4. Inventing `std.log` or `std.config` to satisfy this fixture.

## Proposed fixture identity (`028.2`)

| Item | Path |
|---|---|
| Program | `tests/misc/testStageFourServerProduct.vj` |
| Config asset | written under a temp dir by the program or gate |
| Gate (later) | `scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh` |

## Boundary vs foundation server fixture

| Fixture | Role |
|---|---|
| `testServerProductFixture.vj` | Stage Three/foundation: DB + task admission, no TCP listen |
| `testStageFourServerProduct.vj` | Stage Four durable: config + TCP + DB + task + log sink + shutdown |

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_server_fixture_requirements_contract.py
```
