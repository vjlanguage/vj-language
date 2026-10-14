# VJ Product Configuration Fixtures

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-015.4`  
**Status:** Product-shaped fixtures implemented on top of `VJLANG-LT-015.1`–
`015.3`. Aggregate docs/diagnostics closure remains `VJLANG-LT-015.5`.

## Product shape

Configuration ingress is composed; there is no `std.config` module:

1. File text via `std.fs.readChecked`
2. Structured decode via `std.json.parseValue`
3. Optional process override via `std.env.get` / `set`
4. Optional fields via `*Default` helpers
5. Required fields via explicit `hasObjectField` + throw

Fixtures cover three product lanes in one matrix:

| Lane | Required | Optional / default | Override |
|---|---|---|---|
| Server | `host` | `port` (8080), `workers` (1) | `VJ_SERVER_CONFIG_PORT` |
| Game | `assetRoot` | `tickRate` (60), `vsync` (true) | none in this fixture |
| Tool | `workDir` | `mode` (`scan`) | missing `workDir` fails closed |

Unknown JSON keys are preserved (server `extraFeature`). Auto-loading
`config.json` from CWD and shell/`envsubst` ingress remain rejected.

## Evidence

- Fixture: `tests/misc/testProductConfigFixtures.vj`
- Gate: `scripts/checks/language/check_vj_product_config_fixtures_vm_native.sh`
- Contract check: `scripts/checks/language/check_vj_product_config_fixtures_contract.py`

## Verification

```bash
python3 scripts/checks/language/check_vj_product_config_fixtures_contract.py
./scripts/checks/language/check_vj_product_config_fixtures_vm_native.sh
```
