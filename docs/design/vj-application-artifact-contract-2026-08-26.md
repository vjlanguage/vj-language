# Application artifact contract (2026-08-26)

Historical artifact design record. It does not describe the selected C++ product route or current release acceptance.

The retained legacy bytecode artifact path is exercised by `scripts/checks/stages/check_stage12_2_bytecode_artifact.py`. The later C++ product-cutover boundary records that this path is not the ordinary selected product route: `docs/plan/vj-cpp-product-cutover-boundary-audit-2026-10-05.md`.

The later `vjapp` launcher accepts portable bytecode and prepared startup-image entries, validates the manifest and entry digest, then hands off to `vj-server`. Its implementation and focused gate are `include/vj/vjapp_launcher.hpp` and `scripts/checks/stages/check_vj_vjapp_launcher.py`. This historical contract's VJBlog bundle-manifest gate names are absent from the current tree.
