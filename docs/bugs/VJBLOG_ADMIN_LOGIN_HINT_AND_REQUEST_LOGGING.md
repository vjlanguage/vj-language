# VJ Blog admin login hint and request logging

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Date

- 2026-07-04

## Symptoms

- Operators tried `admin / dev:admin` and got `401 Unauthorized`.
- The admin login page looked superficially correct, but it did not explain that `dev:` is the local-dev storage prefix rather than part of the literal password.
- Server startup succeeded, but normal route access produced no request logs in the console.

## Root cause

- [The seeded local-dev credential is stored as `dev:<password>` in the database. The verification path in users.vj](../../vjblog/src/db/repositories/users.vj) strips the `dev:` prefix and compares only the suffix, so the real local-dev password is `admin`, not `dev:admin`.
- The app-level request logger is opt-in in VJ Express. app.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/app.vj`) created the blog app without calling `enableLogger(...)`, so dispatches completed silently even when routes were working.

## Fix

- Clarified the login form copy in auth.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/src/admin/handlers/auth.vj`) so the stored `dev:<password>` marker is not confused with the real password.
- Enabled request logging during VJ Blog app construction in app.vj (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/app.vj`).

## Expected behavior

- Local development login uses `admin / admin`.
- `dev:admin` remains an internal storage marker, not a browser-entered password.
- Each request prints through the VJ Express logger once the blog server starts.
