# Active native service cancellation and shutdown qualification

Test owner: [`component_host_services_test.cpp`](../../tests/doctest/engine/component_host_services_test.cpp), registered as `host-services` in [`build/runtime.zig`](../../build/runtime.zig).

`filesystem-active-cancel` runs on Unix-like targets. `filesystem-active-close`,
`bcrypt-active-cancel`, and `bcrypt-active-close` are skipped in the normal test
run; the bcrypt cases and active-close cases require debugger signaling at
test-only barriers. Their implementation is present, but this checkout contains
no retained acquisition at `docs/plan/evidence/active-host-close-20261019T052432Z`.
Do not count those skipped cases as qualification passes.
