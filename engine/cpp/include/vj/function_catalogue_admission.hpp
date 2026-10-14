#ifndef VJ_CPP_FUNCTION_CATALOGUE_ADMISSION_HPP
#define VJ_CPP_FUNCTION_CATALOGUE_ADMISSION_HPP

#include "vj/component_scalar_cfg_abi.h"
#include "vj/declared_function_record.hpp"

#include <memory>
#include <optional>
#include <cstdint>
#include <span>
#include <string>

namespace vj::engine::cpp {
class ProgramStateLayout;
class ProgramInstance;
[[nodiscard]] std::span<const DeclaredFunctionHandle> program_declaration_records(
    const void* program) noexcept;

// A prepared tail owns all fallible work. Destruction abandons it; commit
// publishes once without allocation, callbacks, execution or compiler jobs.
class PreparedFunctionCatalogue {
public:
    virtual ~PreparedFunctionCatalogue() = default;
    [[nodiscard]] virtual std::span<const std::uint8_t> dispatch_eligibility() const noexcept = 0;
    virtual void commit() noexcept = 0;
};

// Borrowed for the program lifetime. A catalogue owner authenticates immutable
// record/layout authority and grows transactionally, preserving accepted prefixes.
class FunctionCatalogueOwner {
public:
    virtual ~FunctionCatalogueOwner() = default;
    [[nodiscard]] virtual bool matches_catalogue(std::span<const DeclaredFunctionHandle> functions,
        const ProgramStateLayout* layout) const noexcept = 0;
    [[nodiscard]] virtual std::unique_ptr<PreparedFunctionCatalogue> prepare_append(
        std::uint32_t expected_count, std::span<const DeclaredFunctionHandle> functions,
        std::span<const std::string> names, std::string& error,
        std::shared_ptr<const ProgramStateLayout> layout = {}) = 0;
};

// Serialized staging lease. The program must outlive this object. While a
// lease is pending, execution and catalogue mutation are rejected. Destruction
// withdraws the provisional tail; commit publishes once without allocation and
// releases the lease. A committed object may safely outlive a later admission.
class PreparedProgramFunctions {
public:
    virtual ~PreparedProgramFunctions() = default;
    virtual void commit() noexcept = 0;
};

// The scheduler and its program outlive this serialized lease. Preparation
// reserves code, globals, activation and FIFO Task publication together. No
// scheduler mutation is permitted until commit or abandonment. The entry is a
// new zero-argument cell function, never an accepted module initializer.
// The ordered initializer list contains only new synchronous void functions;
// this execution runs them once before its new entry. Accepted lists never replay.
// New materialized String constants require owned roots supplied here or
// already pinned by the scheduler. Roots publish atomically with the new code.
class PreparedSchedulerSubmission {
public:
    virtual ~PreparedSchedulerSubmission() = default;
    virtual void commit() noexcept = 0;
    [[nodiscard]] virtual std::optional<VjValue> task_handle() const noexcept = 0;
};

[[nodiscard]] std::unique_ptr<PreparedSchedulerSubmission> prepare_scheduler_submission(
    void* scheduler, std::shared_ptr<const ProgramStateLayout> layout,
    std::uint32_t expected_count, std::span<const VjCppScalarCfgFunctionView> functions,
    std::span<const VjCppScalarCfgCapture> captures,
    std::span<const std::uint32_t> signatures, std::span<const std::uint32_t> result_types,
    std::span<const char* const> names, std::uint32_t entry, std::string& error,
    std::span<const VjValue> additional_constant_roots = {},
    std::span<const std::uint32_t> initializers = {});

[[nodiscard]] std::unique_ptr<PreparedProgramFunctions> prepare_program_functions(
    void* program, std::uint32_t expected_count,
    std::span<const VjCppScalarCfgFunctionView> functions,
    std::span<const VjCppScalarCfgCapture> captures,
    std::span<const std::uint32_t> signatures,
    std::span<const std::uint32_t> result_types,
    std::span<const char* const> names, std::string& error,
    std::shared_ptr<const ProgramStateLayout> layout = {});

// Authenticates the current instance and stages global and code publication.
// The serialized program, strategy and instance owners outlive the active lease.
[[nodiscard]] std::unique_ptr<PreparedProgramFunctions> prepare_program_revision(
    void* program, ProgramInstance& instance, std::uint32_t value_arena_id,
    std::uint32_t task_arena_id, std::shared_ptr<const ProgramStateLayout> layout,
    std::uint32_t expected_count, std::span<const VjCppScalarCfgFunctionView> functions,
    std::span<const VjCppScalarCfgCapture> captures,
    std::span<const std::uint32_t> signatures, std::span<const std::uint32_t> result_types,
    std::span<const char* const> names, std::string& error);

bool bind_program_function_catalogue_owner(void* program, FunctionCatalogueOwner& owner,
    std::string& error);
}
#endif
