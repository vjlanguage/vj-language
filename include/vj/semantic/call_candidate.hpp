#pragma once

#include <cstddef>
#include <span>

struct Type;
struct TypeChecker;

namespace vj::semantic {

// Inputs contain already known types or callback shape, never an AST body.
struct CallCandidateArgument {
    Type* type;
    bool contextual_callable = false;
    std::size_t callable_arity = 0;
    bool array_literal = false;
    bool array_spread = false;
    std::span<const CallCandidateArgument> elements;
};

enum class CallCandidateStatus { Applicable, Inapplicable, NeedsContext, AllocationFailure };

struct CallCandidateResult {
    CallCandidateStatus status;
    Type* signature = nullptr;
    std::size_t conversion_cost = 0;
    Type* const* generic_arguments = nullptr;
    std::size_t generic_argument_count = 0;
};

// Allocates types in the checked program arena, but publishes no expression
// facts or diagnostics. A candidate's generic bindings are local to this call.
CallCandidateResult probe_call_candidate(TypeChecker* checker, Type* signature,
    std::span<const CallCandidateArgument> arguments,
    std::span<Type* const> explicit_types = {});

enum class CallSelectionStatus { Selected, NoMatch, Ambiguous, NeedsContext, AllocationFailure };
struct CallSelectionResult {
    CallSelectionStatus status;
    std::size_t index = 0; // Valid only for Selected.
};

// An unresolved candidate cannot be silently discarded in favor of a known
// candidate. Equal best costs remain ambiguous regardless of iteration order.
CallSelectionResult select_call_candidate(std::span<const CallCandidateResult> candidates);

} // namespace vj::semantic
