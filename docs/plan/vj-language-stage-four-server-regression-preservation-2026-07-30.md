# VJ Stage Four — Server Long-Term Regression Preservation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-028.5`  
**Status:** Durable server product fixture preserved as a long-term regression
owner. Completes `VJLANG-LT-028`.

## Canonical identity

| Role | Path |
|---|---|
| Fixture | `tests/misc/testStageFourServerProduct.vj` |
| Requirements | `docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md` |
| Failure injection | `docs/plan/vj-language-stage-four-server-failure-injection-2026-07-30.md` |
| VM/native + clean env | `scripts/checks/stages/check_vj_stage_four_server_clean_env.sh` |
| Makefile target | `make check-vj-stage-four-server` |
| Aggregate checker | `scripts/checks/stages/check_vj_stage_four_server_regression_contract.py` |

## Preservation rules

1. Do not delete or rename the fixture without updating this owner and the
   Makefile target in the same change.
2. Keep Stage Three/foundation `testServerProductFixture.vj` separate — it is
   not a substitute for this durable Stage Four server.
3. Failure-injection and clean-env checks stay attached to the same fixture.
4. Later Stage Four tasks (`029`–`030`) may extend evidence; they must not
   silently replace this regression identity.

## Entry points

```text
make check-vj-stage-four-server
python3 scripts/checks/stages/check_vj_stage_four_server_regression_contract.py
./scripts/checks/stages/check_vj_stage_four_server_clean_env.sh
```

## Forbidden

1. Moving the only proof to Express or HTTP library demos.
2. Claiming hard-real-time or portable performance from this regression gate.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_server_regression_contract.py
make check-vj-stage-four-server
```
