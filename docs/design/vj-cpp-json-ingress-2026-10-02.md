# C++ checked JSON ingress

The C++ component JSON host implements checked parse and stringify operations.
`ComponentJson` validates the admitted recursive schema and publishes owned
component values. `JsonValueHost` handles the typed `JsonValue` codec.

Current owners and regression tests are listed in
`vj-cpp-json-host-boundary-2026-09-30.md`. The 2026-10-02 application probe
stopped later at a crypto operation that is implemented in the current source;
its old failure is not current application status. The original acquisition
archive is unavailable, so its build counts and probe outputs are historical.
