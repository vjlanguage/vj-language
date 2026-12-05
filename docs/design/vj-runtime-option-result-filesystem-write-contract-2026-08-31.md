# Filesystem write `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::writeResult` wraps `_fs_write_checked` in `Result`; the fixture `tests/misc/testFsWriteResult.vj` is present. The current similarly named effect checker exercises a different fixture and does not establish this fixture's execution or pass status.
