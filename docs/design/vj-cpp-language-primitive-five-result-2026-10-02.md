# C++ checked aggregate primitive result (2026-10-02)

The checked component CFG defines distinct record and array primitive
opcodes (`23` and `24`) in
`engine/cpp/include/vj/component_scalar_cfg_abi.h`. Admission validates their
operation, layout, operands and result in
`engine/cpp/include/vj/checked_cfg_admission.hpp`; execution is owned by the
checked component aggregate/runtime path, including
`engine/cpp/include/vj/component_aggregate_executor.hpp`.

Maintained coverage includes aggregate admission, baseline cursor execution,
and component product session fixtures. These tests establish the cases they
exercise; they do not establish five independent product strategies or full
language coverage.

The former five-flag correctness matrix and VJ/Node performance tables rely on
the `cpp-language-primitives-2026-10-02` evidence and performance directories,
which are absent from this checkout. The current root product is
`component-runtime`; the old `cpp-solution` flags are not current product
selection. Removed historical measurements are not current performance
qualification. Aggregate copy/allocation costs and broader application
performance require fresh measurements on the selected product.
