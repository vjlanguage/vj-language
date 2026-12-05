# VJ Artifact Source Identity

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical defect record and current checked-package owner map.

The historical `.vjbc` and `.vjimg` launcher paths are retired; `vj run` rejects those inputs in `src/main.cpp`.

Ordinary source launch may select an adjacent `.vjp`. Its v4 manifest records the canonical entry and module sources, checked artifact digest, package manifests, and resolution edges. Admission verifies source and artifact metadata and SHA-256 digests, then replays the recorded resolution edges before accepting the artifact (`src/main.cpp`; `engine/cpp/src/cpp_product_artifact.cpp`). A rejected sidecar returns to source compilation. Explicit checked-artifact launch has a separate reader path (`engine/cpp/include/vj/cpp_product_runner.h`).

`engine/cpp/tests/resolution_artifact_identity_test.py` checks resolution-manifest changes, dependency retargeting, malformed sidecars, and a valid equal-size artifact replacement with restored timestamps. `scripts/checks/product/check_vj_checked_package_invalidation.sh` checks stale dependency rejection and verifies that explicit program and AOT artifacts remain immutable. These fixtures establish their listed cases; they do not establish startup performance.

The remaining legacy linked-image, prepared-image, bytecode-fingerprint, compiler/runtime identity, serialized-format, and capability-closure sections describe retired product paths. Their dated acceptance results are not current `.vjp` evidence.
