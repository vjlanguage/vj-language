# `Option`/`Result` cancellation and fatal outcomes (2026-08-31)

Historical evidence map. `tests/misc/testStdResultCancellationFatalContract.vj` distinguishes `Ok`, `None`, retryable `Err`, rejected fatal Promise, and terminal Task cancellation. `scripts/checks/language/concurrency/check_vj_std_result_cancellation_fatal_vm_native.sh` runs the positive fixture in VM and native lanes and checks invalid async payload rejection in both. Acceptance is limited to those cases.
