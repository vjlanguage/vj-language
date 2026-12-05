# Filesystem temporary-directory `Result` (2026-08-31)

Historical owner map. `stdlib/std/fs.vj::tempDirResult` wraps the checked temporary-directory creator; `tests/misc/testFsTempDirResult.vj` is present. The similarly named effect gates run separate propagation/blocking fixtures and do not establish this fixture's execution or pass status.
