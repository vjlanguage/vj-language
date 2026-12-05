# Async HTTP continuation ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This record captures the 2026-09 investigation of request/response state across
VM async suspension. At that time the VM HTTP entry promoted borrowed request
data into VM-owned Request and Response objects before invoking an async
handler. The transport owner retained the reply sink through task settlement;
response commits validated the active sink. These were correctness changes,
not performance results.

The focused VM/native route check exercised request headers before and after
`await`, response status/body/header mutation, rejection, and VM allocation
pressure while parked. It observed two VM GC cycles and verified the resumed
response. The native lane passed the same response checks but observed no GC
cycle. These results are scoped to that fixture and build.

The recorded checks did not establish cancellation, HEAD behavior, validated
warm-artifact selection, or a cold-source VJBlog integration. Later maintenance
must verify these against the current HTTP transport and tests before making
acceptance claims. Current async task ownership is mapped in
[`vj-async-activation-tier-contract-2026-09-27.md`](vj-async-activation-tier-contract-2026-09-27.md).
