# Filesystem EOF `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::eofResult` wraps `_fs_eof_checked` in `Result`; `scripts/checks/runtime/check_vj_fs_eof_result_vm_native.sh` runs the valid and invalid handle fixtures through VM and native lanes. This record does not establish a result beyond that checker.
