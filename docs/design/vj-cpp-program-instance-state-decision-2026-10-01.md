# Historical C++ program-instance decision

<!-- VJ-DOC-SCOPE: historical proposal; reviewed 2026-12-06 -->

The October 2026 decision proposed a cross-strategy `ProgramInstance` for
mutable global state, initialization, and asynchronous lifetime. It belongs to
that backend comparison; it does not describe a current C++ API or establish
that each historical strategy implemented the proposal. No current C++ type
named `ProgramInstance` exists.

The cited five-strategy correctness and performance evidence is absent from
this checkout. Current global identity, initializer, and native-emission owners
are summarized in the [current global-codegen source map](vj-cpp-native-global-codegen-five-result-2026-10-02.md)
and [architecture map](vj-current-architecture-2026-11-09.md).
