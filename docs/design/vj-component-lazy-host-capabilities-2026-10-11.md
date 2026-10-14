# Component Host Capability Materialization

## Finding

`ComponentHostExecutor::bind` previously captured the complete process
environment and constructed `ComponentProcessEnvironment` for every admitted
program, including programs that declared no environment host operation. The
work included walking and copying the process environment and allocating the
runtime map. It was on the ordinary `vj run` startup path.

## Design

Host capabilities are materialized from the admitted host-signature set. The
environment capability is created only when the program declares at least one
supported environment operation. Environment operations still receive the
same complete snapshot and retain the same validation, mutation, generation,
and lifetime rules. A program without those operations keeps a null capability
and cannot reach the environment execution branch.

The same demand rule now applies to String operation tables. The function index
remains stable, but an operation table is allocated only for functions that
actually contain an admitted String operation. Functions containing only scalar,
aggregate, or host operations do not receive an empty table for every CFG
operation.

Module global state follows the same ownership rule. A program with no admitted
module globals leaves the module owner absent; the scheduler and collector use
the heap and job roots directly in that case. Programs with module globals
retain the typed module layout and collection lease. This removes empty global
word storage, staging, and traversal metadata from programs that cannot access
module state without changing the global operation contract.

The source lowering boundary now keeps semantic admission and executable
discovery separate. Full static checking still covers the complete transitive
module graph, including uncalled bodies. Component lowering starts at the
admitted entry and follows checked call, function-value, and global-initializer
references to form the executable closure. Unreferenced exported helpers are
therefore validated but do not receive execution IR or runtime layouts.

This follows the capability-driven construction used by mature runtimes: the
program's authenticated imports determine which host state is owned. It keeps
startup work proportional to declared capabilities without adding a selector or
a fallback execution path.

## Verification

- Guarded C++ tests passed after the change.
- The representative HTTP cutover passed for source and checked-program lanes.
- The VJ Blog GA gate passed after the change, including clean-machine startup,
  database lifecycle, worker loops, host effects, real HTTP, JWT/security, and
  the Linux client lane.
- The guarded test suite passed after sparse String-table materialization.
- The guarded test suite and VJ Blog GA gate passed after optional module-state
  materialization, including programs with and without module globals.
- The same gates passed after entry-closure lowering; full semantic admission
  remains unchanged while unreachable declarations are excluded from executable
  lowering.

These checks prove semantic preservation. The startup benefit remains unknown
until the replacement generation is eligible for the controlled Node-equivalent
benchmark.
