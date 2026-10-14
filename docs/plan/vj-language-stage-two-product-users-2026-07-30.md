# VJ Stage Two Three Product Users Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-021.2`  
**Status:** Every Stage Two promoted capability (`011`–`020`) has server, game,
and tool evidence through public stdlib only. Naming/editor/formatter/parity
remain `VJLANG-LT-021.3`. Coverage/deferred matrix remains `VJLANG-LT-021.4`.

## Product classes

| Class | Meaning |
|---|---|
| Server | Concurrent request/admission, IO, config, logging, DB/network |
| Game | Frame/resource load, assets, state collections, local services |
| Tool | Compiler/automation scan, CLI conventions, helper processes |

## Matrix

| Capability | Server | Game | Tool | Gate |
|---|---|---|---|---|
| 011 fs/path | `testFsProductFixtures` upload | asset load | tree scan | `check_vj_fs_product_fixtures_vm_native.sh` |
| 012 process | gap-fill echo helper | gap-fill cook echo | gap-fill scan echo | `check_vj_stage_two_product_users_vm_native.sh` |
| 013 network | gap-fill listenTcp | gap-fill listenTcp | gap-fill listenTcp | same gap-fill gate |
| 014 database | `testServerProductFixture` + gap-fill | gap-fill saves | gap-fill symbols | product fixtures + gap-fill |
| 015 serialization/config | product config server | product config game | product config tool | `check_vj_product_config_fixtures_vm_native.sh` |
| 016 logging | product logging server | product logging game | product logging tool | `check_vj_product_logging_examples_vm_native.sh` |
| 017 time/rand/id | gap-fill time+uuid+nanoid | same | same | gap-fill gate |
| 018 collections | typed workloads server | game inventory | tool symbols | `check_vj_collections_product_parity_vm_native.sh` |
| 019 resources | close/resultFree/`*Free` in S/G/T fixtures above | same | same | resource types + product gates |
| 020 CLI | gap-fill exit/diagnostic vocab | same | `testCliCompilerToolFixture` | CLI fixture + gap-fill |
| Shared foundation S/G/T | `testServerProductFixture` | `testGameProductFixture` | `testToolProductFixture` | `check_vj_product_fixtures_vm_native.sh` |

Gap-fill fixture: `tests/misc/testStageTwoPromotedCapabilityUsers.vj`.

## Aggregate command

```bash
./scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh
```

## Acceptance claim (honest)

1. Server, game, and tool shapes use **public** `std.*` modules for promoted
   capabilities — no private duplicate libraries.
2. Domain-heavy fixtures remain authoritative for depth; this task proves the
   three product classes are present for each Stage Two owner.
3. Unshipped surfaces (`std.args`, `std.log`, `std.process.exit`) are not
   claimed; CLI vocabulary and logging examples use the contracted shapes.

## Verification

`scripts/checks/stages/check_vj_stage_two_product_users_contract.py` checks this matrix.
`scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh` runs the aggregate.
