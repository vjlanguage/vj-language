# Filesystem read-chunk boundary (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::readChunk` returns `Option<string>` and is exercised by `scripts/checks/language/stdlib/check_vj_std_fs_handles.sh`. The current `readChunkResult` API returns `Result<Option<string>, object>`; its named behavioral fixture has no maintained invocation in the checked-in runner set.
