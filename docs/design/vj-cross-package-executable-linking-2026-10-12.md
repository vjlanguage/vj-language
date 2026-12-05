# Cross-package executable linking

Cross-package executable linking is implemented in the C++ checked-program
path. `CheckedProgramTablesLinker::link_closure` relocates admitted package
storage into one executable catalogue. `CheckedLinkedProgramMetadata` owns
package/function identities and authenticated relocations; `CheckedLinkedProgram`
provides the immutable runtime identity-to-slot view. `CheckedLinkedProgramCodec`
persists and restores linked metadata with checked artifacts. Runtime calls
validate imported targets against the closure relocation before entering them.

Owners: `engine/cpp/include/vj/checked_program_tables_linker.hpp`,
`checked_linked_program.hpp`, `checked_linked_program_codec.hpp`,
`checked_component_program.hpp`, and `component_job_frames.hpp`.

The registered `function_values_link_beyond_two_packages` product fixture links
three package bodies, calls a function value from the third package through a
relocation, checks result 44, round-trips linked metadata, rejects malformed
codec inputs, and verifies that package input order does not change relocation.
It is focused linking/runtime evidence; it does not establish every direct,
indirect, closure, async, global, host, GC, lifecycle, or product workflow across
package boundaries.

The former future linker, five-tier migration and acceptance proposal is retired.
The current owner map does not claim full application parity or performance.
