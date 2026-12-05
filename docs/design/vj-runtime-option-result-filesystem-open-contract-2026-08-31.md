# Filesystem open `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::openResult` wraps `_fs_open_checked` in `Result`; `tests/misc/testFsOpenResult.vj` and its invalid-input companion are run in VM and native lanes by `scripts/checks/runtime/check_vj_fs_open_result_vm_native.sh`. This record does not establish a result beyond that checker.
