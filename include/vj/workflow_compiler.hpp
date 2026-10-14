#ifndef VJ_WORKFLOW_COMPILER_HPP
#define VJ_WORKFLOW_COMPILER_HPP

#include "vj/workflow.hpp"

#include "vj/ast.hpp"
#include "vj/module.hpp"

#include <stddef.h>

enum VjWorkflowCompileError {
    VJ_WORKFLOW_COMPILE_OK = 0,
    VJ_WORKFLOW_COMPILE_INVALID_ARGUMENT,
    VJ_WORKFLOW_COMPILE_FUNCTION_NOT_FOUND,
    VJ_WORKFLOW_COMPILE_INVALID_FUNCTION_BODY,
    VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
    VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
    VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
    VJ_WORKFLOW_COMPILE_INVALID_COMPENSATION,
    VJ_WORKFLOW_COMPILE_UNPUBLISHED_DURABLE_OPERATION,
    VJ_WORKFLOW_COMPILE_CONDITION_MUST_BE_BRANCH,
    VJ_WORKFLOW_COMPILE_IR_ERROR,
};

struct VjWorkflowCompileResult {
    VjWorkflowCompileError error;
    VjWorkflowIrError ir_error;
    size_t statement_index;
};

struct VjWorkflowCompileContext {
    VJModuleLoader* module_loader;
    const char* source_path;
};

// Lowers the approved workflow source subset from an already parsed VJ program.
// Every emitted operation retains the complete source span of the accepted VJ
// statement in VjWorkflowOperationSpec::source. Together with operation IDs,
// block order, and child-block roles, this is the canonical source-to-IR
// inspection mapping. Unsupported source is rejected rather than approximated.
// The selected function body uses VJ-native workflow statements. Native fan-out
// controls are accepted in this form:
//   foreach item in collectionBinding:
//       activity
//   parallelFor item in collectionBinding limit 4:
//       activity
// `foreach` is sequential; `parallelFor` requires an explicit positive limit.
// In the current source slice, collectionBinding is a declared identifier and
// the current item may be passed as a direct Activity input (for example,
// `process(item)`). The host resolves that input as a primitive value for each
// iteration. Arbitrary collection expressions and object-item serialization
// remain rejected until the data-flow contract is implemented.
// The native control path also accepts an ActivityRef statement
// inside a native control block, for example:
//   parallel:
//       erp.orders.publish
//   parallel: { erp.orders.publish() }
// The complete qualified ActivityRef is preserved as the IR binding. Literal
// arguments (integer, float, boolean, string, or null) are stored in the
// versioned IR and passed to the VM/native adapter. The first runtime-expression
// slice also accepts one ordinary local or finalized-imported VJ helper call as a positional Activity
// argument. Its existing supported literal/input/iteration arguments are
// evaluated by the ordinary VJ compiler path; a preceding EVALUATE operation
// publishes the typed scalar result to the Activity through an
// OPERATION_RESULT reference. Nested scalar local-helper calls are lowered in
// dependency order, with every outer evaluator referencing an earlier result
// in the same block. Member reads, operators as the outer argument, and
// cross-block result references remain rejected until their expression-lifting
// and ownership contracts are closed. Static JSON-safe object/array/typed-struct
// aggregates and explicit generic aggregate results are handled by the bounded
// aggregate evaluator contract.
// An entry-body `let` or `let mut` initialized by an ordinary VJ helper call
// may bind that evaluator result for later Activity arguments or data sinks.
// The binding is source-order, block-local Workflow IR data flow. A mutable
// binding may be directly reassigned with `=` in the same sequential entry
// scope; member/index writes, compound assignment, and structured-scope
// mutation remain rejected until their ownership contracts exist.
// Callable resolution and boolean-result validation remain runtime-adapter
// responsibilities for native ActivityRef bindings.
// Every other statement or call is rejected rather than being interpreted as
// ordinary VJ execution. Semantic registration and VM/native dispatch are
// separate integration steps. Explicit future durable controls receive
// UNPUBLISHED_DURABLE_OPERATION.
VJ_API VjWorkflowIr* vj_workflow_compile_program(const ASTProgram* program,
                                                  const char* function_name,
                                                  size_t function_name_length,
                                                  VjWorkflowCompileResult* out_result);

// Lowers with the loader-owned module graph of the already analyzed source.
// Imported language declarations are read only from finalized ready modules;
// lowering never reparses dependency files or invents host-side schemas.
VJ_API VjWorkflowIr* vj_workflow_compile_program_with_context(
    const ASTProgram* program, const char* function_name, size_t function_name_length,
    const VjWorkflowCompileContext* context, VjWorkflowCompileResult* out_result);

#endif
