# Borrowed Native Access to Checked Module Globals

## Scope

Allow an admitted borrowed native activation to execute `LOAD_GLOBAL` and
`STORE_GLOBAL` through the existing `ComponentModuleState` owner. This removes
the unconditional scheduler handoff currently installed for those operations.
The native frame does not gain a second global store or a new language-visible
effect path.

## Ownership and invariants

- The checked executable body, function layout, current native cursor, and
  operation index must identify the same global instruction.
- `ComponentModuleState::execute` remains the sole owner of global routing,
  shape validation, initialization checks, and reference publication.
- The activation's `ComponentValueAccess` remains registered to the existing
  frame/root owner. A global reference store publishes into the module root;
  a global reference load publishes into the checked frame.
- The module state and checked frame are borrowed only for the duration of one
  synchronous native helper call. Their existing shared owners outlive that
  call.
- The scheduler remains serialized on the module owner's thread. Collection
  freezes module state only at the existing quiescent collection boundary;
  this helper never allocates or triggers collection.
- Host effects, cancellation polling, native budget accounting, and
  deoptimization remain at their existing scheduler/native boundaries.

## Failure and fallback contract

- Missing module state returns `Handoff`, preserving the current checked
  scheduler path and exact instruction cursor.
- An out-of-range instruction, cursor mismatch, wrong opcode, or operation
  identity mismatch returns `Rejected` with a diagnostic; malformed admitted
  metadata is not repaired or reinterpreted.
- A module-state validation failure returns `Rejected` with the module owner's
  diagnostic. Exceptions are caught at the `noexcept` helper boundary and
  returned as `Exception` through the existing native failure owner.
- Successful reads and writes return `Success`; the native emitter advances
  the cursor once and retains its checked-work budget accounting.

## Migration and acceptance

Replace only the borrowed native frame's unconditional global callback. Keep
the rooted-native callback and `ComponentModuleState` implementation unchanged.
Validate scalar global commits, reference roots across collection, and the
source/program/AOT service lanes. Compare global-op handoffs and typed-slot
counts on the same workload and producer; performance scoring remains separate
from diagnostic tier counts.
