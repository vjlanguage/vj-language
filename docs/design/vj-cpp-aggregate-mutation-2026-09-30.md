# Historical C++ aggregate mutation contract

This 2026 record describes the earlier copy-on-write wrapper representation and
parent writeback proposal. The current `ValueStore` shares immutable aggregate
identities and publishes a new version on update. The current component runtime
has separate array and record owners, described in
`vj-cpp-immutable-aggregate-result-2026-10-02.md`.

The old fixture result and five-strategy acceptance claims are retained only as
dated evidence; they do not describe current aggregate semantics or qualify the
current component runtime.
