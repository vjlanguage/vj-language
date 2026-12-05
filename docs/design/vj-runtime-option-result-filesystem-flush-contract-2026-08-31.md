# Filesystem flush `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::flushResult` wraps the checked flush operation; `scripts/checks/runtime/check_vj_fs_flush_result_vm_native.sh` runs valid and invalid fixtures through VM and native lanes. No result beyond that checker is claimed.
