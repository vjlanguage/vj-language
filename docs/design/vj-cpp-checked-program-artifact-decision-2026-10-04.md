# C++ Checked Program Artifact Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
> **Applicability:** Current artifact routing and admission boundary; historical performance claims are not current qualification.

`vj run entry.vj` uses an adjacent `entry.vjp` when its sidecar manifest
matches; `VJ_RUN_USE_ADJACENT_ARTIFACT=0` disables this handoff. The manifest
binds the entry, checked artifact, reachable source digests, package manifests,
and import-resolution edges. Admission checks the recorded files and replays
resolution against the current package inputs. An invalid or missing manifest
falls through to source checking. Explicit `.vjp` execution goes directly
through the checked-artifact reader.

Owners: [`src/main.cpp`](../../src/main.cpp) writes and validates the package
manifest and selects the adjacent artifact; the checked artifact reader admits
the producer and payload in
[`cpp_product_artifact_reader.cpp`](../../engine/cpp/src/cpp_product_artifact_reader.cpp).

[`check_vj_process_entry_status.py`](../../scripts/checks/product/check_vj_process_entry_status.py)
contains source, explicit-program, adjacent-program, and AOT lanes and checks
the selected execution phases. Run it through
`make check-vj-process-entry-status` with `VJ_ARTIFACT_ROOT` and a new
`VJ_PROCESS_ENTRY_EVIDENCE` directory. The release checker
[`check_vj_run_contract.py`](../../scripts/checks/release/check_vj_run_contract.py)
covers the source-free paired runner, artifact integrity, environment, and exit
status; it does not cover ordinary adjacent-manifest selection.

This source review establishes routing and validation behavior, not a startup
benefit. The dated five-strategy report is retained separately, with its raw
acquisition unavailable and its measurements unverified.
