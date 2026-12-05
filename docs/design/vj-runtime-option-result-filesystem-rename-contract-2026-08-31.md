# Filesystem rename `Result` (2026-08-31)

Historical owner note. `stdlib/std/fs.vj` defines `renameResult` around `_fs_rename_checked`; the current product `std.fs` intrinsic exports a separate subset. `tests/misc/testFsRenameResult.vj` calls library-only names absent from that intrinsic, so it does not qualify the current product interface.
