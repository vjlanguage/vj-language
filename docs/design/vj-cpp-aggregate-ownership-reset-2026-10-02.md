# C++ aggregate ownership decision

The earlier immutable aggregate proposal is implemented for the `ValueStore`
owner: copied values share immutable identities, and updates publish new
versions. The current component runtime has different owners for arrays and
records; its arrays use chunked storage and its record updates publish through
checked frame access. See `vj-cpp-immutable-aggregate-result-2026-10-02.md` for
the source map.

The historical ValueStore benchmark figures and five-product gates do not qualify
those current component owners. The linked benchmark evidence is absent from this
checkout, so this page makes no current product performance or whole-runtime
acceptance claim.
