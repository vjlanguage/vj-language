# Typed product session boundary

Status: current C++ ownership map, rechecked 2026-12-05. The API and fixture
owners below establish implementation boundaries, not full language, workload,
or performance qualification.

## Product session

`ComponentProductSession` owns the admitted component program and job runtime.
Creation publishes the runtime without executing the entry. `execute` runs the
entry once; `submit` accepts later admitted functions only after entry
completion. Operations and close are restricted to the idle owner thread.
Shutdown retires the HTTP coordinator and scheduler before closing the session.

Source and checked-artifact product paths construct this session through the
product runner. The session also provides the checked HTTP-worker handoff API.

## Retained result

`ComponentProductResult` owns its checked type word, result storage, runtime, and
root registration. Typed views traverse checked fields, alternatives, and array
indices; borrowed views remain valid only while the result lives on its owner
thread. It does not expose the old scalar-payload result pair.

## Owners and focused fixtures

- Session lifecycle and entry/submission behavior: [`component_product_session.hpp`](../../engine/cpp/include/vj/component_product_session.hpp)
- Result layout validation and root ownership: [`component_product_result.hpp`](../../engine/cpp/include/vj/component_product_result.hpp)
- Source and artifact construction: [`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp)
- Session, initializer, and managed-result fixtures: [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)

The 2026-10-10 record cited fourteen acquisition directories for fixed-workload,
sanitizer, and result-retention claims. Those directories are absent from this
checkout. No result counts, sanitizer outcomes, workload acceptance, or
performance claim from that record is retained as independently verified
evidence here.
