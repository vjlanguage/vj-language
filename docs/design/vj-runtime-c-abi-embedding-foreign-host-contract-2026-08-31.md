# VJ runtime C ABI, C++ embedding, and foreign-host boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current runtime, VM, core-ABI, and Workflow
host-facing surfaces — 2026-08-31

This document closes the C ABI/C++ embedding definition in
`VJ-RUNTIME-SUPERSET-P0-03`. It records the boundary that a foreign host may
call and the ownership rules that keep C++ implementation details out of that
boundary. It does not claim that every internal C++ header is a C source
header or that arbitrary C++ objects can cross the ABI.

## ABI surface

The supported host-facing declarations are the functions in these headers:

- `vj/vj_core_abi.hpp` for the runtime ABI version handshake;
- `vj/runtime.hpp` for the process runtime shell;
- `vj/vm.hpp` for VM creation, bytecode loading, execution, diagnostics, and
  native registration;
- `vj/workflow*.hpp` for Workflow IR, VM/native execution, artifact, digest,
  and durable state-store calls.

Every exported function in those sections has C linkage through an explicit
`extern "C"` declaration. The implementation remains C++20 and is split into
`*_interop.cpp` bridge functions and namespaced implementation functions. The
bridge is the only place where the foreign host observes the ABI; C++ namespace
symbols, templates, lambdas, exceptions, and implementation structs do not
cross it. The ABI version handshake is mandatory for a host that persists or
loads VJ-owned artifacts.

The headers are C-linkage declarations hosted in the C++20 public-header
surface. They are not a promise that C++-only value and Workflow types can be
included by a C compiler. A pure-C host must use a separately generated,
representable declaration set for the narrow opaque/byte-buffer functions it
calls, and must not redeclare a VJ function with C++ linkage.

## Ownership and lifetime

| Object or input | Owner | Boundary rule |
|---|---|---|
| `VjRuntime*` returned by `vj_runtime_init` | Creating host until `vj_runtime_shutdown` | Move-only in `RuntimeGuard`; shutdown exactly once. The runtime shell is process-global and a second init returns the existing owner. |
| `VjVM*` returned by `vj_vm_create*` | Creating host | Destroy with `vj_vm_destroy` exactly once. A VM returned by `vj_runtime_get_vm` is borrowed from `VjRuntime` and must not be destroyed separately. |
| `VjRuntimeConfig`/`VjVMConfig` strings, callback function, and callback context | Host | Remain valid for the lifetime of the runtime/VM that stores them. VJ never frees host memory or calls a callback after the owning VM is destroyed. |
| Bytecode path and input buffer | Host for the call | VJ reads them during the call; the deserialized module owns its decoded data. A host must not pass a null pointer or zero-length buffer as a valid artifact. |
| `VjValue`, GC objects, and native handles | VJ VM/GC domain | Do not retain raw addresses or tagged values across VM destruction, GC boundaries, or foreign threads. Use the documented root/pin and release APIs. |
| C++ view/guard | C++ host | Views borrow; guards own and are move-only. A callback adapter and its `user_data` must outlive the runtime object that stores it. |

The VM is one mutable execution lane. Host callbacks that use a VM-owned
value, stack, task queue, or event loop execute on that VM's owner context;
foreign worker threads must communicate through the explicit task/event or
Workflow callback boundary. A callback must return before its borrowed VJ
arguments become invalid. No callback may throw a C++ exception through a VJ
C ABI function.

## Failure and recovery boundary

Null handles, missing paths, null bytecode, zero-sized bytecode, corrupt
bytecode, a missing entry module, incompatible ABI, and invalid callback
combinations fail with an error result or null/false return. They do not
create a partially owned runtime and do not transfer ownership to the host.
The host must inspect the result before continuing and must destroy any
successfully created owner exactly once.

The C ABI does not hide compilation, source reads, cache writes, native
artifact selection, or VM recreation inside a foreign callback. A production
host that starts a linked artifact uses the existing application-runner
surface; that C++ runner surface is outside the C-linkage claim in this
contract. Development compilation remains in the CLI. A failed run is
returned to the caller rather than being retried through a helper alias or
compatibility shim.

Workflow host callbacks follow the same rule: the callback table and its
context are borrowed, the host owns external resources, and Workflow runtime
or native/VM instances own only their internal state. Host-owned waits,
events, activities, and cancellation are explicit callbacks; no global host
pointer, implicit supervision, or cross-thread callback lifetime is inferred.

## Evidence

The focused gate is
`scripts/checks/runtime/check_vj_c_abi_embedding_foreign_host_contract.py`.
It checks the declarations and bridge ownership anchors, verifies unmangled
symbols in the built runtime libraries, runs the C++20 public-header target,
and runs VM positive/negative embedding checks plus the native-tier runtime
suite. The VM fixture proves both the successful owner lifecycle and the
fail-closed invalid-input paths; the native-tier suite exercises the same
public entry points against the native promotion path.

This contract does not close a stable C source header for every VJ value type,
arbitrary foreign-thread VM access, automatic callback marshalling,
distributed runtime ownership, or binary compatibility across an ABI version
change. Those require separate contracts and evidence.
