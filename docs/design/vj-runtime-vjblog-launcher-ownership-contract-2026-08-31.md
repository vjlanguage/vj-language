# VJBlog one-command launcher ownership contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This contract defines the local VJBlog application launcher used by
`scripts/product/vjblog/run_local_full.sh`. It covers development VM startup
and the production-like native artifact path; it does not make the compiler a
runtime dependency of an already-built native launch.

## Ownership and selection

- `run_local_full.sh` is the single coordinator for the API and React client.
- `VJBLOG_RUNTIME_MODE=vm` selects the development VJ host, persistent
  compiler-service, linked artifact, and explicit migration command.
- `VJBLOG_RUNTIME_MODE=native` requires the API artifact, migration artifact,
  and artifact manifest; `auto` selects that native path only when all three
  are valid inputs. Missing native inputs fail closed rather than compiling.
- The development compiler service publishes both the linked `.vjbc` and the
  prepared `.vjimg` for the API entry. The prepared image is selected by
  default after source fingerprints and the preparation contract validate;
  `VJBLOG_STARTUP_IMAGE=0` selects the linked-bytecode comparison lane.
- The coordinator publishes the selected API and frontend loopback ports and
  passes the API URL to Vite through `VJBLOG_API_URL`.

## Migration and lifecycle

The API owns schema readiness by returning the documented status `78` before
its listener is ready. The coordinator alone responds by running the matching
VM or native migration artifact once, then starts the API again. It does not
run migration after a successful ready API.

The coordinator owns both child process IDs. SIGINT/SIGTERM and normal exit
run one cleanup path that terminates the frontend and backend, waits for both,
and leaves their API/frontend ports reusable. A backend/frontend early exit
also stops the remaining child and returns a failure to the caller.

## Evidence

The VM ownership gate is
`scripts/checks/product/vjblog/check_vjblog_fast_launcher.py`. It uses real
VJBlog API and React Vite processes, asserts first-run migration, readiness on
both reported ports, linked-artifact and compiler-service reuse, stale-service
replacement/recovery, launcher-owned SIGTERM shutdown, and release of both
ports. `scripts/checks/product/vjblog/check_vjblog_clean_launcher.py` additionally
asserts prepared-image publication, restore without source/compiler phases,
the real health/posts requests, and graceful shutdown in a staged package.
`scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh`
covers the native API/migration artifacts, compiler-free startup, `/health`,
SIGTERM, and graceful shutdown.
