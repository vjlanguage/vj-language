# Filesystem read `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::readResult` wraps `_fs_read_checked` in `Result`; the fixture `tests/misc/testFsReadResult.vj` is present. The current similarly named effect checker exercises a different fixture and does not establish this fixture's execution or pass status.
