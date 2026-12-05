# Public Server diagnostic inputs

Owner: std.http native lifecycle, checked compiler storage and backendBoot integration. Target: native ARM64 macOS, aarch64-macos.27.2.1...27.2.1-none, ReleaseFast with LLVM. Guarded builds use scripts/maintenance/vj_build.sh and the stable target cache. Retained-evidence budget is 16 MiB; incremental generated-output budget is 4 GiB.

Current qualification is recorded in [the release gate record](../vj-http-server-release-gates-2026-12-05/README.md) and [selected-build.json](../vj-http-server-release-gates-2026-12-05/selected-build.json). Runtime API commit is 77acbb6c; package and pinned build commit is bf279113. This archive retains the diagnostic inputs required to reproduce and audit the owning fixes.

| Retained input family | Observable boundary |
| --- | --- |
| Nullable-record fixtures and source/program logs | Storage admission, contextual wrapping, conditional binding and managed result roots |
| Server lifecycle TCP/SQLite cases | Readiness, sibling and dynamic listeners, observer cancellation, deadline and attached-child cleanup |
| Package source probes and checked artifacts | Synchronous Task forwarding, exactly-once writes, storage lifetime during SIGTERM |
| Replicated bind rollback records | Original diagnostic, all-owner listener/storage cleanup and cancelled-root retirement |
| Native source snapshots and build logs | Exact owner inputs, target/configuration and successful or failed build results |

Failed cases, successful snapshots and probe source variants remain retained. The archive includes runtime input receipts and compiler artifacts; formal product release acceptance is recorded separately from these experiments.
