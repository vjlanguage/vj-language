# Public Server release gates

Owner: std.http native lifecycle and backendBoot package integration. Target: native ARM64 macOS, aarch64-macos.27.2.1...27.2.1-none, ReleaseFast with LLVM. Build command: `scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast -Dllvm=true -j2`. Reuse the stable target cache. The retained-evidence budget is 16 MiB; the ongoing native implementation retains its 4 GiB incremental generated-output budget.

Inputs and failing cases are retained in `../vj-http-server-lifecycle-2026-12-05`. That 16 MiB evidence allocation is reserved for its existing compiler, deadline, callback replay, and worker-bind rollback records. This directory owns the final source/checked-program lifecycle matrix, clean package consumers, paired workload data, source snapshots and selected-build provenance.

Retain failed inputs and successful snapshots until all declared gates pass. Qualification requires bind-ready endpoints, sibling listener isolation, dynamic request-created listeners, observer cancellation, graceful and signal drain, deadline and attached-child cleanup, bind rollback, entrypoint-return liveness, exactly-once writes, and externally observed resource ordering. Every claimed execution-worker mode must pass source and checked-program gates. Source payload consumption and public registry publication are separate acceptance boundaries. No external publication or cache removal is part of this work.

## Qualified native scope

Runtime API commit: `77acbb6c`. Package and pinned build commit: `bf279113`. HTTP audit driver commit: `a6b66f06`. The guarded pinned build exits zero. All 36 retained owner inputs match the pinned commit byte for byte. The full matrix's executable source inputs also match that commit; its build and the pinned rebuild have separate records. The pinned runtime additionally passes four-worker source/program Server matrices, package source/program disconnect and SIGTERM drain, and nullable-record source/program execution.

| Gate | Result |
| --- | --- |
| Server lifecycle, workers 1–4, source and program | 80 cases pass |
| Server lifecycle, default reactor, source and program | 20 cases pass |
| Ordered Router/Application TCP contract | 18 cases per lane pass, including HEAD wire bytes |
| Pure dispatch contract | 27 branches per lane pass |
| Package HTTP and startup failures | Source and program pass |
| Disconnect and in-flight write shutdown | Source and program pass |
| Clean extracted source package consumer | Pass; storage declared independently |
| Legacy `std.http.serve` failed-handler cleanup | Source and program pass |
| Nullable imported record and managed-field copy | Check, source, build and program pass |

HTTP records retain externally measured write counts: short circuit 0, duplicate continuation 1, asynchronous failure still 1, recovery 2, process exit 2. Cleanup occurs once. Deadline cases commit zero rows and complete request cleanup before `closed`; graceful and SIGTERM drain return 201 with one row. Multi-worker bind failure returns a positive error, preserves the original diagnostic, closes the first listener, releases storage once per worker and commits zero rows.

The [selected build and qualification](selected-build.json) names receipts, snapshots and result files. `pinned-CPP-BUILD.json` is a runtime-input receipt; its formal-release and source-provenance acceptance flags remain false. This qualification applies to the implemented contract on native ARM64 macOS, not a formal product release.

## Same-workload comparison

Five alternating pairs used one worker, one keep-alive client, 100 warmups and 500 measured requests per process. Both variants returned identical `a+b` responses; all 2,500 measured responses per variant matched, and all ten processes exited zero.

| Median of run statistics | Bare std.httpRouter | backendBoot |
| --- | ---: | ---: |
| Median latency, ms | 0.0545 | 0.1418 |
| p95 latency, ms | 0.0624 | 0.1786 |
| RSS, KiB | 26,256 | 38,512 |

The package path includes one passthrough middleware and a nested mount. Added median latency is 0.0873 ms in this sequential loopback workload. [Raw samples](overhead/results.json) retain per-run distributions and machine load. Concurrent capacity is not qualified.

## Open release work

Complete Express route grammar and overloads, automatic rejected-Task error middleware, cleanup-failure aggregation, other targets, public registry publication, minimum-toolchain enforcement and representative concurrent capacity require separate acceptance. The package remains experimental version 0.1.0. SSR and built-in rate limiting are outside the first release.
