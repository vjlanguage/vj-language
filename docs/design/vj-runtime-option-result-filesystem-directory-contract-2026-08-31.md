# Filesystem directory iteration `Option` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::readDirNext` maps the raw directory-entry result to `Option<string>`; `scripts/checks/language/stdlib/check_vj_std_fs_handles.sh` runs `tests/misc/testStdFsHandles.vj` in VM and native lanes. The check covers successful enumeration and `None` after close; it does not establish distinct end/error outcomes.
