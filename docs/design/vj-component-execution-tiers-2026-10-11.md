# Component Execution Tier Ownership

<!-- VJ-DOC-SCOPE: source map; tier mechanisms and behavior are owned by the C++ runtime and tests -->

`ComponentExecutionTiers` is the shared owner for one immutable checked
component program. Runtime admission requests optional native-baseline
publication; a missing or failed native tier leaves typed-slot execution
available. Tier artifacts and frames remain bound to the checked-program
generation they were prepared for.

The owner defines the available tier kinds and publication state in
[`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp).
Frame selection and fallback are implemented in
[`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp).
The owner is requested after admission in
[`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp).
Focused lifecycle, publication, retirement, and trace-boundary assertions live
in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

Trace execution is restricted to authenticated, nonallocating operation plans;
other regions stay on the checked path. Structural and focused test coverage
does not establish broad language coverage, Node.js performance parity, or
portable serialized native images.
