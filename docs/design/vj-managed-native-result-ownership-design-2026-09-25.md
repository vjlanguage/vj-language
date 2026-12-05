# Managed values returned across native calls

The legacy VM exposes managed native-call results through a returned-root table. `vj_vm_call_value` registers aggregate results until the caller releases them with `vj_vm_release_returned_value`; the interpreter regression verifies that a re-entrant native result survives collection and is released afterward. Duplicate values are separate roots and can be released out of order.

The C++ native runtime maintains a separate returned-value table containing value bits and dynamic ownership metadata. Request-scope cleanup removes transient returned roots for request-owned arrays/objects before reclaiming those allocations. Release searches by value bits, so this is not the owner-token scope/adoption design proposed in the original document.

Current owners: [`l5.cpp`](../../src/runtime/l5.cpp), [`vj_native_runtime.cpp`](../../src/runtime/vj_native_runtime.cpp), and [`test_vm.cpp`](../../tests/vm/test_vm.cpp). The former Rust execution-tier map and 2026-09 HTTP root census are historical; cited acquisition artifacts are unavailable. This source inspection does not establish a current leak or validate the proposed owner-token mechanism. The Rust and selected C++ component execution paths are separate scopes.
