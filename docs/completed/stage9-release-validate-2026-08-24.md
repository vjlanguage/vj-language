# Stage 9 Native Release Validation — 2026-08-24

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Candidate commit: `892f2b6f0`

Command: `make release-validate`

Result: `exit_code=0`

Validated target: `release-macos-aarch64` on the current Darwin arm64 host.

Evidence:

- The release policy sequence completed successfully.
- The rebuilt raw release artifact was materialized with the shipped `lib/vj/`
  network-backend layout before the application test.
- The real `vjblog/tests/integration/test_admin_http.sh` flow completed with
  `132 passed, 0 failed`, covering public routes, authentication, session
  cookie/logout, post/category/tag CRUD, associations, media upload/update/
  delete, and dashboard regression.
- The staged unpacked bundle printed `vjlanguage v1.0.0-beta.1` with a clean
  HOME and minimal PATH.
- The staged bundle ran the Hello World and basic `std/math` module-import
  smoke programs successfully from a clean temporary working directory.

This is native-host candidate evidence only. It does not close the deferred
`macos-x86_64` native acceptance, stable-version promotion, external release
workflow, Marketplace, or website-publication gates.
